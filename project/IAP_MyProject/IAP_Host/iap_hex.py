# -*- coding: utf-8 -*-
"""Intel HEX -> App 区镜像（bin）。

只关心落在 App 区（0x0800C000 起）的数据：
    - 0x0800C000 之前的记录（Boot 区）直接丢弃并计数，便于"整个 FLASH 一起导出的 hex"
    - 空洞补 0x00（与 objcopy 生成的 bin 一致，升级后 CRC32 也和 bin 一致）
    - 超过 0x08080000 的记录直接报错，避免把镜像撑爆 App 区

支持记录类型：00 数据、01 结束、02 扩展段地址、03/05 起始地址（忽略）、04 扩展线性地址。
"""

from __future__ import annotations

from iap_protocol import APP_ADDR, APP_MAX_LEN, FLASH_HIGH_ADDR


class HexError(RuntimeError):
    """HEX 内容不合法或与 App 区不匹配。"""


def hex_to_image(text: str, base: int = APP_ADDR):
    """把 Intel HEX 文本转成"从 base 开始的连续镜像"。

    返回 (image, info)：
        image  字节串（从 base 开始，空洞为 0xFF，未做 4 字节补齐）
        info   dict(records, start, end, size, skipped_below, gap)
    """
    segments = []          # [(addr, bytes)]
    ext = 0                # 扩展地址基址
    records = 0

    for lineno, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line:
            continue
        if not line.startswith(":"):
            raise HexError(f"第 {lineno} 行不是合法记录（应以 ':' 开头）")
        try:
            body = bytes.fromhex(line[1:])
        except ValueError:
            raise HexError(f"第 {lineno} 行含非法十六进制字符")
        if len(body) < 5:
            raise HexError(f"第 {lineno} 行长度不足，无法构成记录")

        ln = body[0]
        addr = int.from_bytes(body[1:3], "big")
        typ = body[3]
        payload = body[4:4 + ln]
        if len(payload) != ln or len(body) != 5 + ln:
            raise HexError(f"第 {lineno} 行长度字段({ln})与实际字节数不符")
        if sum(body) & 0xFF:
            raise HexError(f"第 {lineno} 行校验和错误，文件可能被截断或改过")

        records += 1
        if typ == 0x00:
            segments.append((ext + addr, payload))
        elif typ == 0x01:
            break
        elif typ == 0x02:
            ext = int.from_bytes(payload, "big") << 4
        elif typ == 0x04:
            ext = int.from_bytes(payload, "big") << 16
        elif typ in (0x03, 0x05):
            continue                                   # 起始地址记录，对镜像无意义
        else:
            raise HexError(f"第 {lineno} 行是未知记录类型 0x{typ:02X}")

    if not segments:
        raise HexError("HEX 里没有任何数据记录")

    low = min(a for a, _ in segments)
    high = max(a + len(b) for a, b in segments)
    if high > FLASH_HIGH_ADDR:
        raise HexError(f"HEX 数据上界 0x{high:08X} 超出 Flash 末尾 0x{FLASH_HIGH_ADDR:08X}")

    skipped = sum(len(b) for a, b in segments if a < base)
    kept = [(a, b) for a, b in segments if a + len(b) > base]
    if not kept:
        raise HexError(
            f"HEX 里没有落在 App 区（0x{base:08X} 起）的数据。\n"
            "如果这是 Boot 的 hex，请选 App 工程生成的固件（链接基址 0x0800C000）"
        )

    start = max(base, min(a for a, _ in kept))
    end = max(a + len(b) for a, b in kept)
    size = end - base
    if size > APP_MAX_LEN:
        raise HexError(f"镜像 {size} 字节超过 App 区上限 {APP_MAX_LEN} 字节（464 KB）")

    image = bytearray(b"\x00" * size)     # 空洞按 objcopy 习惯补 0x00（与 build 出的 bin 一致）
    for a, b in kept:
        lo = max(a, base)
        hi = min(a + len(b), end)
        image[lo - base:hi - base] = b[lo - a:hi - a]

    gap = size - sum(min(a + len(b), end) - max(a, base) for a, b in kept)
    info = {
        "records": records,
        "start": start,
        "end": end,
        "size": size,
        "skipped_below": skipped,
        "gap": max(0, gap),
    }
    return bytes(image), info


def hex_notes(info) -> list:
    """把 info 翻译成给用户看的提示（可能为空）。"""
    notes = []
    if info["skipped_below"]:
        notes.append(f"已丢弃 0x{APP_ADDR:08X} 之前的 {info['skipped_below']} 字节（Boot 区不写入）")
    if info["start"] != APP_ADDR:
        notes.append(f"HEX 的第一段数据在 0x{info['start']:08X}，前面用 0xFF 补齐到 0x{APP_ADDR:08X}")
    if info["gap"]:
        notes.append(f"镜像内部有 {info['gap']} 字节空洞，已按 bin 习惯补 0x00")
    return notes
