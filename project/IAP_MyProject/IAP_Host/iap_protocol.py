# -*- coding: utf-8 -*-
"""IAP v1 协议层，与 Boot 工程 BOOT/iap.c 严格一一对应。

帧格式（所有多字节字段均为小端）：
    0xAA 0x55 | type u8 | seq u16 | len u16 | payload[len] | crc16 u16
    crc16 = CRC-16/CCITT-FALSE（init 0xFFFF，poly 0x1021，MSB first，无反射、无末异或）
            计算范围是 type..payload（不含同步字 AA 55）

帧类型：
    0x01 BEGIN  payload = total u32 | crc32 u32 | chunk u16       （len 必须等于 10）
    0x02 DATA   payload = 固件原始字节，长度必须是 4 的倍数
    0x03 END    payload 被设备忽略（上位机填 0x00 到整块，规避 KT6368 攒小包不吐）
    0x81 ACK    payload = status u16（设备 -> 上位机）

说明：设备端 Flash 按"字"（4 字节）写入，因此镜像要补齐到 4 字节整数倍，
      且每一帧长度也必须是 4 的倍数（否则设备回 STATUS_LENERR）。

seq 语义（设备主导，两侧一致）：ACK 里的 seq 永远是"设备下一次想要的帧号"。
      DATA 第 n 帧成功 -> n+1；序号不对 -> 设备当前期望的帧号 + SEQERR；
      END 时的 seq 必须等于总帧数；0xFFFF 为设备 10 秒超时退出的专用 seq。
"""

from __future__ import annotations

import struct
import zlib

# ---------------------------------------------------------------- 帧常量
SYNC = b"\xAA\x55"
SYNC1 = 0xAA
SYNC2 = 0x55

TYPE_BEGIN = 0x01
TYPE_DATA = 0x02
TYPE_END = 0x03
TYPE_ACK = 0x81

IAP_MAX_CHUNK = 1024          # 与 iap.h 中的 IAP_MAX_CHUNK 一致

# ---------------------------------------------------------------- Flash 布局
# 取自 BOOT/boot.h：
#   META_ADDR      0x08008000  Sector 2（16KB，存 BootMeta）
#   APP_ADDR       0x0800C000  Sector 3 起始
#   FLASH_HIGH_ADDR 0x08080000 512KB FLASH 末尾
APP_ADDR = 0x0800C000
META_ADDR = 0x08008000
FLASH_HIGH_ADDR = 0x08080000
APP_MAX_LEN = FLASH_HIGH_ADDR - APP_ADDR        # 0x74000 = 464 KB
BOOT_MAGIC = 0x4F564941                          # "OVIA"

RAM_START = 0x20000000
RAM_END = 0x20020000                             # STM32F411 128KB SRAM

# ---------------------------------------------------------------- 状态码
# 与 iap.c 顶部的 STATUS_* 定义一致
STATUS_SUCCESS = 0
STATUS_CHUNKERR = 1
STATUS_SEQERR = 2
STATUS_LENERR = 3
STATUS_PROGRAMERR = 4
STATUS_CRCERR = 5
STATUS_FRAMETYPEERR = 6
STATUS_ERASEERR = 7
STATUS_TIMEOUT = 8
STATUS_IMGCRCERR = 9        # END 帧收到了，但整包 CRC32 与 BEGIN 声明的不一致

STATUS_NAMES = {
    STATUS_SUCCESS: "SUCCESS",
    STATUS_CHUNKERR: "CHUNKERR",
    STATUS_SEQERR: "SEQERR",
    STATUS_LENERR: "LENERR",
    STATUS_PROGRAMERR: "PROGRAMERR",
    STATUS_CRCERR: "FRAMECRC",
    STATUS_FRAMETYPEERR: "FRAMETYPEERR",
    STATUS_ERASEERR: "ERASEERR",
    STATUS_TIMEOUT: "TIMEOUT",
    STATUS_IMGCRCERR: "IMGCRCERR",
}

STATUS_HINTS = {
    STATUS_CHUNKERR: "BEGIN 参数非法：chunk 为 0/超过 1024，或总长非法",
    STATUS_SEQERR: "序号不匹配：ACK 带回的 seq 就是设备想要的那一帧，按它重新对齐即可",
    STATUS_LENERR: "数据长度非法：帧长不是 4 的倍数，或超出声明总长",
    STATUS_PROGRAMERR: "Flash 写入失败（编程出错，可能是电压/扇区未擦干净）",
    STATUS_CRCERR: "帧 CRC16 校验失败：这一帧在链路上被改坏了，设备没处理它",
    STATUS_FRAMETYPEERR: "帧类型错误：设备不在升级状态，或类型/长度不对",
    STATUS_ERASEERR: "Flash 擦除失败",
    STATUS_TIMEOUT: "设备侧超时：Boot 连续 10 秒没收到新数据，已退出升级循环",
    STATUS_IMGCRCERR: "整包校验失败：END 帧是好的，但设备读回的 Flash 内容 CRC32 不对（数据写错了）",
}


def status_text(code: int) -> str:
    """把状态码翻成可读的中文说明。"""
    name = STATUS_NAMES.get(code)
    hint = STATUS_HINTS.get(code)
    if name and hint:
        return f"{name}（{code}）：{hint}"
    if name:
        return f"{name}（{code}）"
    return f"未知状态码 {code}"


# ---------------------------------------------------------------- CRC
def _make_crc16_table() -> list:
    tbl = []
    for i in range(256):
        c = i << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if (c & 0x8000) else (c << 1) & 0xFFFF
        tbl.append(c)
    return tbl


_CRC16_TABLE = _make_crc16_table()


def crc16(data: bytes) -> int:
    """CRC-16/CCITT-FALSE，与 iap.c 里的 crc16() 一致。"""
    c = 0xFFFF
    tbl = _CRC16_TABLE
    for b in data:
        c = ((c << 8) & 0xFFFF) ^ tbl[((c >> 8) ^ b) & 0xFF]
    return c


def crc32(data: bytes) -> int:
    """标准 CRC-32（poly 0xEDB88320，反射，初值/末异或 0xFFFFFFFF），与 iap.c 的 crc32() 一致。"""
    return zlib.crc32(data) & 0xFFFFFFFF


# ---------------------------------------------------------------- 组帧
def build_frame(typ: int, seq: int, payload: bytes = b"") -> bytes:
    """按协议拼一整帧。"""
    body = struct.pack("<BHH", typ, seq & 0xFFFF, len(payload)) + payload
    return SYNC + body + struct.pack("<H", crc16(body))


def begin_payload(total: int, image_crc: int, chunk: int) -> bytes:
    return struct.pack("<IIH", total, image_crc & 0xFFFFFFFF, chunk)


def pad_image(data: bytes) -> bytes:
    """把镜像补到 4 字节整数倍（补 0xFF，与 Flash 擦除后的空闲值一致）。"""
    rest = len(data) % 4
    return data + b"\xFF" * (4 - rest) if rest else data


def frame_count(total: int, chunk: int) -> int:
    return (total + chunk - 1) // chunk


def analyze_image(raw: bytes) -> list:
    """升级前做一次本地体检：向量表是否像一份链接在 App 区的固件。

    返回警告列表，空列表表示没发现明显问题（不代表固件逻辑正确）。
    """
    warns = []
    if len(raw) < 8:
        return ["文件不足 8 字节，不是有效的固件镜像"]
    sp, pc = struct.unpack_from("<II", raw, 0)
    if not (RAM_START <= sp <= RAM_END) or (sp & 0x7):
        warns.append(
            f"向量表首字 SP=0x{sp:08X} 不在 RAM(0x20000000~0x20020000) 或未按 8 字节对齐，"
            "这可能不是一份 Cortex-M 固件"
        )
    if (pc & 1) == 0 or not (APP_ADDR <= pc < FLASH_HIGH_ADDR):
        warns.append(
            f"复位向量 PC=0x{pc:08X} 不在 App 区(0x{APP_ADDR:08X}~0x{FLASH_HIGH_ADDR:08X})。"
            "请确认选的是 App 工程（链接基址 0x0800C000）生成的 bin，不是 Boot 的 bin"
        )
    if len(raw) > APP_MAX_LEN:
        warns.append(f"文件 {len(raw)} 字节，超过 App 区上限 {APP_MAX_LEN} 字节（464 KB）")
    return warns


# ---------------------------------------------------------------- ACK 解析
class AckDecoder:
    """把收到的字节流（BLE 通知 / 串口）还原成 (seq, status, extra) 序列。

    ACK 的 payload 是 status u16，后面可能再跟 8 字节附加证据
    （仅 END 整包校验失败时：got u32 + 设备算出的 crc32 u32）。
    extra 是 status 之后的所有字节（没带就是空 bytes），由上层按状态码自行解释。
    """

    def __init__(self) -> None:
        self.buf = bytearray()

    def feed(self, data: bytes):
        self.buf += data
        out = []
        while True:
            i = self.buf.find(SYNC)
            if i < 0:
                # 没有同步头：只保留可能是半个同步头的最后一个字节
                if len(self.buf) > 4096:
                    del self.buf[: len(self.buf) - 1]
                return out
            if i:
                del self.buf[:i]
            if len(self.buf) < 7:
                return out
            typ = self.buf[2]
            seq, ln = struct.unpack_from("<HH", self.buf, 3)
            if ln > IAP_MAX_CHUNK:
                del self.buf[:2]          # 假同步头，跳过继续找
                continue
            end = 7 + ln + 2
            if len(self.buf) < end:
                return out
            body = bytes(self.buf[2:7 + ln])
            rx_crc = struct.unpack_from("<H", self.buf, 7 + ln)[0]
            if typ != TYPE_ACK or crc16(body) != rx_crc:
                del self.buf[:2]
                continue
            status = struct.unpack_from("<H", self.buf, 7)[0] if ln >= 2 else 0xFFFF
            extra = bytes(self.buf[9:7 + ln]) if ln > 2 else b""
            out.append((seq, status, extra))
            del self.buf[:end]
        return out
