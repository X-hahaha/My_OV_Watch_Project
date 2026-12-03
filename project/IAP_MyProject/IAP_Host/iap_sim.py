# -*- coding: utf-8 -*-
"""本地模拟设备：把 Boot 端 IAP_Run() 的状态机在 PC 上复刻一份。

用途：
    1. 没接硬件时先验证上位机协议实现（python iap_host.py --selftest）；
    2. 改完代码后回归，确认分块/重传/ACK 逻辑没被改坏。

device.feed(bytes) 接收上位机写下来的字节流，解析成帧后按 iap.c 的规则回 ACK，
ACK 通过 sink 回调直接送进 LoopTransport 的解码器。
"""

from __future__ import annotations

import random
import struct

from iap_protocol import (
    APP_MAX_LEN, IAP_MAX_CHUNK, STATUS_CHUNKERR, STATUS_CRCERR,
    STATUS_FRAMETYPEERR, STATUS_IMGCRCERR, STATUS_LENERR, STATUS_PROGRAMERR,
    STATUS_SEQERR, STATUS_SUCCESS, TYPE_ACK, TYPE_BEGIN, TYPE_DATA, TYPE_END,
    build_frame, crc16, crc32,
)
from iap_transport import TransportBase


class SimDevice:
    """行为对齐 iap.c：BEGIN 擦全片、DATA 按序号写、END 校验整包 CRC32。"""

    def __init__(self, drop_ack=0.0, verbose=False):
        self.image = bytearray(b"\xFF") * APP_MAX_LEN   # 模拟 464KB App 区
        self.drop_ack = float(drop_ack)
        self.verbose = verbose
        self.rng = random.Random(20261201)

        # 解析状态机
        self.state = 0            # 0=SYNC1 1=SYNC2 2=HDR 3=PAYLOAD 4=CRC
        self.hdr = bytearray()
        self.plen = 0
        self.payload = bytearray()
        self.crcb = bytearray()

        # 会话状态
        self.started = False
        self.total = 0
        self.img_crc = 0
        self.cursor = 0
        self.got = 0
        self.expect_seq = 0

        self.sink = None          # 回调：ACK 字节流交给链路
        self.ack_count = 0
        self.corrupt_flash = False   # 自测用：END 校验前故意写坏一个字节

    # ---------------- 对外 ----------------
    def feed(self, data: bytes):
        for b in data:
            self._step(b)

    # ---------------- 解析 ----------------
    def _step(self, b):
        if self.state == 0:
            if b == 0xAA:
                self.state = 1
        elif self.state == 1:
            if b == 0x55:
                self.state = 2
                self.hdr.clear()
            else:
                self.state = 0
        elif self.state == 2:
            self.hdr.append(b)
            if len(self.hdr) == 5:
                self.plen = struct.unpack_from("<H", self.hdr, 3)[0]
                if self.plen > IAP_MAX_CHUNK:
                    self.state = 0
                else:
                    self.payload.clear()
                    self.crcb.clear()
                    self.state = 3 if self.plen else 4
        elif self.state == 3:
            self.payload.append(b)
            if len(self.payload) == self.plen:
                self.state = 4
                self.crcb.clear()
        elif self.state == 4:
            self.crcb.append(b)
            if len(self.crcb) == 2:
                body = bytes(self.hdr) + bytes(self.payload)
                rx = struct.unpack_from("<H", self.crcb, 0)[0]
                seq = struct.unpack_from("<H", self.hdr, 1)[0]
                if crc16(body) == rx:
                    self._handle_frame()
                else:
                    self._ack(seq, STATUS_CRCERR)
                self.state = 0

    def _handle_frame(self):
        typ = self.hdr[0]
        seq = struct.unpack_from("<H", self.hdr, 1)[0]
        ln = struct.unpack_from("<H", self.hdr, 3)[0]

        if typ == TYPE_BEGIN and ln == 10:
            total, img_crc, chunk = struct.unpack("<IIH", bytes(self.payload))
            if chunk == 0 or chunk > IAP_MAX_CHUNK or total == 0 or total > 0x74000 or chunk % 4:
                self._ack(self.expect_seq, STATUS_CHUNKERR)
                return
            self.image[:] = b"\xFF" * APP_MAX_LEN          # 擦除 Sector3~7
            self.total, self.img_crc = total, img_crc
            self.cursor = self.got = 0
            self.expect_seq = 0
            self.started = True
            self._ack(self.expect_seq, STATUS_SUCCESS)      # seq=0：请从第 0 帧开始
            return

        if typ == TYPE_DATA and self.started:
            if seq != self.expect_seq:
                self._ack(self.expect_seq, STATUS_SEQERR)   # 直接告诉上位机我要哪一帧
                return
            if ln == 0 or (ln & 3) or self.got + ln > self.total:
                self._ack(self.expect_seq, STATUS_LENERR)
                return
            if self.cursor + ln > APP_MAX_LEN:
                self._ack(self.expect_seq, STATUS_PROGRAMERR)
                return
            self.image[self.cursor:self.cursor + ln] = bytes(self.payload)
            self.cursor += ln
            self.got += ln
            self.expect_seq += 1
            self._ack(self.expect_seq, STATUS_SUCCESS)      # seq 前进一格：下一帧要它
            return

        if typ == TYPE_END and self.started:
            if seq != self.expect_seq:
                self._ack(self.expect_seq, STATUS_SEQERR)
                return
            if self.corrupt_flash:                  # 模拟"Flash 内容被写错"
                self.image[0] ^= 0xFF
                self.corrupt_flash = False
            real = crc32(bytes(self.image[:self.total]))
            if real == self.img_crc:
                self._ack(self.expect_seq, STATUS_SUCCESS)
            else:                                    # 带上证据：已写字节数 + 设备算出的 CRC32
                self._ack(self.expect_seq, STATUS_IMGCRCERR,
                          struct.pack("<II", self.got, real))
            return

        self._ack(self.expect_seq, STATUS_FRAMETYPEERR)

    def _ack(self, seq, status, extra=b""):
        if self.drop_ack and self.rng.random() < self.drop_ack:
            return                                    # 模拟 ACK 在链路丢失
        self.ack_count += 1
        if self.sink:
            payload = struct.pack("<H", status) + extra
            self.sink(build_frame(TYPE_ACK, seq, payload))


class LoopTransport(TransportBase):
    """把上位机的 write() 直接喂给 SimDevice，实现零延迟本地回环。"""

    def __init__(self, device: SimDevice, log=None):
        super().__init__(log)
        self.device = device
        device.sink = self._on_bytes        # 设备的 ACK 字节流直接进解码器

    def open(self):
        pass

    def close(self):
        pass

    def write(self, data: bytes):
        self.device.feed(data)

    @property
    def is_connected(self):
        return True
