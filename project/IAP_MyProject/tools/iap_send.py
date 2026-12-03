#!/usr/bin/env python3
"""IAP v1 sender over BLE (KT6368 transparent). Stop-and-wait chunk + ACK + retry.

Usage:  python iap_send.py <app.bin> [name_prefix]
Requires: pip install bleak   (PC BLE adapter)

Frame: AA 55 | type u8 | seq u16 | len u16 | payload | crc16 u16 (LE, CCITT-FALSE)
types: 1 BEGIN{total u32, crc32 u32, chunk u16}, 2 DATA{raw}, 3 END, 0x81 ACK{status u16}
"""
import asyncio
import struct
import sys
import zlib

from bleak import BleakClient, BleakScanner

WRITE_UUID = "0000ffe1-0000-1000-8000-00805f9b34fb"
NOTIFY_UUID = WRITE_UUID
CHUNK = 512


def crc16(data: bytes) -> int:
    c = 0xFFFF
    for b in data:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def frame(typ: int, seq: int, payload: bytes) -> bytes:
    body = struct.pack("<BHH", typ, seq, len(payload)) + payload
    return b"\xAA\x55" + body + struct.pack("<H", crc16(body))


class AckWaiter:
    def __init__(self):
        self.buf = bytearray()
        self.events = {}
        self.status = {}

    def feed(self, data: bytes):
        self.buf += data
        while True:
            i = self.buf.find(b"\xAA\x55")
            if i < 0:
                self.buf.clear()
                return
            if i:
                del self.buf[:i]
            if len(self.buf) < 7:
                return
            typ, seq, ln = struct.unpack_from("<BHH", self.buf, 2)
            if ln > 1024:
                del self.buf[:2]
                continue
            end = 7 + ln + 2
            if len(self.buf) < end:
                return
            payload = bytes(self.buf[7:7 + ln])
            rx = struct.unpack_from("<H", self.buf, 7 + ln)[0]
            body = bytes(self.buf[2:7 + ln])
            del self.buf[:end]
            if crc16(body) != rx or typ != 0x81:
                continue
            st = struct.unpack("<H", payload)[0] if ln >= 2 else 0xFFFF
            self.status[seq] = st
            ev = self.events.get(seq)
            if ev:
                ev.set()

    async def wait(self, seq: int, timeout: float) -> int:
        ev = self.events.setdefault(seq, asyncio.Event())
        ev.clear()
        try:
            await asyncio.wait_for(ev.wait(), timeout)
        except asyncio.TimeoutError:
            return -1
        return self.status.get(seq, -1)


async def main():
    path = sys.argv[1]
    prefix = sys.argv[2] if len(sys.argv) > 2 else "KT6368"
    data = open(path, "rb").read()
    if len(data) % 4:
        data += b"\xFF" * (4 - len(data) % 4)
    total = len(data)
    img_crc = zlib.crc32(data) & 0xFFFFFFFF
    print(f"image {total} bytes crc32={img_crc:08x}")

    dev = await BleakScanner.find_device_by_filter(lambda d, ad: (d.name or "").startswith(prefix))
    if not dev:
        print("device not found:", prefix)
        return
    waiter = AckWaiter()
    async with BleakClient(dev) as client:
        await client.start_notify(NOTIFY_UUID, lambda _, d: waiter.feed(d))

        async def send(typ, seq, payload, timeout, tries=3):
            f = frame(typ, seq, payload)
            for _ in range(tries):
                await client.write_gatt_char(WRITE_UUID, f, response=False)
                st = await waiter.wait(seq, timeout)
                if st == 0:
                    return True
                if st > 0:
                    print(f"NAK seq={seq} status={st}")
            return False

        if not await send(1, 0, struct.pack("<IIH", total, img_crc, CHUNK), 8.0):
            print("BEGIN failed")
            return
        print("BEGIN ok, erasing done; sending data")
        seq = 0
        for off in range(0, total, CHUNK):
            blk = data[off:off + CHUNK]
            if not await send(2, seq, blk, 2.0):
                print(f"DATA seq={seq} failed")
                return
            seq += 1
            if seq % 64 == 0:
                print(f"  {off + len(blk)}/{total}")
        if not await send(3, seq, b"", 8.0):
            print("END failed (crc?)")
            return
        print("IAP success, device rebooting to new App")


if __name__ == "__main__":
    asyncio.run(main())