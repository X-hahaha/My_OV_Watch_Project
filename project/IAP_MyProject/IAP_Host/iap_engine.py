# -*- coding: utf-8 -*-
"""升级流程：BEGIN -> DATA（停止等待）-> END。

每一步都对应 Boot 端 BOOT/iap.c 的 handle_frame()：
    BEGIN：设备校验参数 -> 擦除 Sector3~7 -> 回 ACK（擦除要几秒，超时给足）
    DATA ：设备校验序号/长度 -> 按字写入 -> 回 ACK
    END  ：设备校验序号 -> 对整片 App 区算 CRC32 比对 -> 写元数据 -> 跳转 App

序号语义（设备主导，两侧一致）：
    设备每条 ACK 里的 seq 都是"它下一次想要的帧号" expect_seq：
        BEGIN 成功      -> seq = 0        （请从第 0 帧开始）
        DATA  第 n 帧成功 -> seq = n + 1   （第 n 帧收下了）
        DATA  序号不对    -> seq = 设备当前期望的那个帧号 + SEQERR
        END   序号不对    -> seq = 设备当前期望的那个帧号 + SEQERR
    上位机因此不自维护序号：发完一帧，把 ACK 的 seq 当作下一帧的 seq 直接发出去。

两种 CRC 错误必须分开看（这是状态码 5 与 9 的分工）：
    5 FRAMECRC  帧 CRC16 错 —— 这一帧在链路上被改坏了，设备根本没处理，重发该帧即可
    9 IMGCRCERR END 帧是好的，但设备读回 Flash 算出的 CRC32 与 BEGIN 声明的不一致
                —— 是"数据写错了"，重发 END 永远不可能成功（设备每次读的都是同一片错数据），
                   ACK 会额外带回 got（实际写入字节数）和 crc32（设备算出的值）：
                   got 少了说明丢块，got 够了但 CRC 不同说明内容写错。
    所以碰到 9 时不再重发 END，而是（默认）自动整包重来一次：重新 BEGIN 擦除 + 全量重传。
"""

from __future__ import annotations

import struct
import time

from iap_protocol import (
    APP_MAX_LEN, STATUS_CRCERR, STATUS_IMGCRCERR, STATUS_SEQERR, STATUS_SUCCESS,
    TYPE_BEGIN, TYPE_DATA, TYPE_END,
    begin_payload, build_frame, crc32, status_text,
)

# 设备侧超时退出升级时用的保留序号（iap.c: send_ack(UINT16_MAX, STATUS_TIMEOUT)）
SEQ_DEVICE_TIMEOUT = 0xFFFF


class TransferError(RuntimeError):
    """升级失败（可读原因已写在消息里）。"""


class ImageMismatch(TransferError):
    """END 阶段整包 CRC32 不一致（数据写错了，不是 END 帧坏了）。"""

    def __init__(self, message, got=None, dev_crc=None):
        super().__init__(message)
        self.got = got
        self.dev_crc = dev_crc


class FlashSession:
    # 三个超时的取值受一条硬约束限制：retries × t_data 必须小于设备侧空闲超时（IAP_IDLE_TIMEOUT_MS=30s）。
    # 否则"上位机还在重传、设备已经退出 IAP 循环"，剩下的重传全部打在空处，必然以 TIMEOUT 收尾。
    # 默认 8 × 1.5s = 12s，留足余量。
    #
    # chunk 为什么是 500：一帧的字节数是 9 + payload（2 同步 + 1 type + 2 seq + 2 len + 2 crc）。
    # MTU 协商到 512 后，一个 ATT 写最多 509 字节，所以 payload 最多取 500 —— 这样**一帧正好一个
    # ATT 包**。意义在于：链路层对单个 ATT 包是整包投递的，要么整帧到、要么整帧不到；
    # 一旦一帧被拆成多个包，尾包丢了就会留下"半帧"，设备状态机会卡在 S_PAYLOAD 里，
    # 把后续所有字节（连探测帧一起）当成这帧的载荷吃掉，再也不回 ACK —— 那是固件侧没法自愈的。
    # 代价是 446,024 不是 500 的整数倍，尾部要补 476 字节 0x00（补完 446,500 = 500×893 帧）。
    #
    # stall_window 为什么是 3：实测这条 BLE 链路会在某个时刻"静默失效"——连接对象还报 is_connected，
    # 但 write-without-response 写进去的字节一个都到不了设备（断开瞬间才把积压吐出来）。
    # 设备自己空闲 30s 就退出 IAP，所以必须远早于 30s 判定，留出重连 + 续传的时间。3s 足够。
    def __init__(self, transport, image: bytes, chunk=500, retries=8,
                 t_begin=20.0, t_data=1.5, t_end=3.0, auto_restart=True,
                 stall_window=3.0, log=None, on_progress=None, abort=None):
        self.transport = transport
        self.image = image
        self.chunk = int(chunk)
        self.retries = int(retries)
        self.t_begin = float(t_begin)
        self.t_data = float(t_data)
        self.t_end = float(t_end)
        self.auto_restart = bool(auto_restart)     # END 整包错时自动整包重来一次
        self.stall_window = float(stall_window)    # 单帧连续无应答最多耗多久（秒）
        self._log_cb = log or print
        self._on_progress = on_progress
        self._abort = abort

    # ---------- 工具 ----------
    def log(self, msg):
        self._log_cb(msg)

    def _check_abort(self):
        if self._abort is not None and self._abort.is_set():
            raise TransferError(
                "已手动中止。设备仍停在 IAP 等待状态，30 秒收不到数据会自动退出并回到 Boot 失败界面；"
                "要重来请重新点“开始升级”（会从 BEGIN 重新擦除）"
            )

    def _progress(self, seq, total, frames):
        if self._on_progress:
            done = min(seq, frames)
            self._on_progress(min(seq * self.chunk, total), total, done, frames)

    def _exchange(self, typ, seq, payload, timeout, label):
        """发一帧，返回 (ack_seq, status, extra)；超时返回 (None, None, b"")。"""
        from iap_transport import raw_log
        self.transport.flush()                 # 丢掉上一轮残留的应答
        frame = build_frame(typ, seq, payload)
        raw_log("TX", frame, note=f"{label} seq={seq} len={len(payload)}")
        self.transport.write(frame)
        rseq, st, extra = self.transport.wait_ack(timeout)
        if rseq is None:
            raw_log("TO", b"", note=f"{label} seq={seq} 无应答 {timeout:g}s")
            self.log(f"  {label} seq={seq} 无应答（{timeout:g}s 超时）")
            return None, None, b""
        raw_log("USE", b"", note=f"{label} 消费 ACK seq={rseq} status={st}")
        if rseq == SEQ_DEVICE_TIMEOUT:
            raise TransferError(
                f"设备侧已超时退出升级（{status_text(st)}）：Boot 连续 30 秒没收到数据，已退出升级循环。\n"
                "此时的 Boot 已经不再解析任何帧，重发是无效的。排查：① 链路是否断开/距离过远；"
                "② 是否改过设备侧 IAP_IDLE_TIMEOUT_MS 却比上位机 retries×t_data 还小；"
                "③ 板上 Boot 是否还是老版本（老版本的 10 秒超时几乎来不及重传）。\n"
                "处理后重新按键进 IAP，再点“开始升级”（会从 BEGIN 重新擦除）"
            )
        return rseq, st, extra

    # ---------- 探测 ----------
    def _probe(self):
        """发一条副作用为零的探测帧，看设备还活着吗、它现在要哪一帧。

        做法：发 DATA 帧但 seq=0、载荷为 chunk+1 字节的 0x00。设备处理 DATA 时先比序号，
        序号不符只会回 SEQERR(expect_seq)，绝不会写 Flash；就算序号歪打正着等于 0，
        chunk 是 4 的倍数、chunk+1 必然不是，也会被判 LENERR，同样不写 Flash。所以它是安全的。

        载荷为什么不能为空：9 字节裸小包会被 KT6368 的攒包缓冲扣住、不往 UART 吐
        （END 必现无应答的根因）。填到与 DATA 相当的整帧尺寸，模块才随到随吐。

        返回值：
            None        连探测帧都没人应答 —— 写方向彻底不通，不是设备慢
            seq 值      设备当前真正想要的帧号
        附带价值：只要探测帧能到，设备的 30 秒空闲计时就会被重置，
        所以它同时是个"别让设备走人"的保活包。
        """
        try:
            self.transport.flush()
            from iap_transport import raw_log
            pf = build_frame(TYPE_DATA, 0, b"\x00" * (self.chunk + 1))
            raw_log("TX", pf, note="PROBE seq=0")
            self.transport.write(pf)
            rseq, st, _ = self.transport.wait_ack(max(1.2, self.t_data))
        except Exception as e:
            self.log(f"  ⚠ 探测帧发送失败：{e}")
            return None
        if rseq is None:
            return None
        if rseq == SEQ_DEVICE_TIMEOUT:
            raise TransferError(
                "设备侧已超时退出升级（Boot 连续 30 秒没收到数据）。重新按键进 IAP 后再试"
            )
        self.log(f"  ⓘ 探测有应答：设备还在，它当前要 seq={rseq}（{status_text(st)}）")
        return rseq

    # ---------- 断链自愈 ----------
    def _relink(self, why):
        """就地重连一次。返回 True 表示重新连上了（还要再发探测帧确认写方向）。

        为什么不能只看 transport.is_connected：
        现场实测 WinRT 侧连接对象仍然是 connected，但真正写进 GATT 的字节
        一个都没到设备（上位机断开的那一刻才把积压吐出来）。所以判定"写方向死掉"
        的唯一可靠证据是**探测帧也没有应答**，而不是 is_connected 的返回值。
        """
        rc = getattr(self.transport, "reconnect", None)
        if rc is None:
            self.log(f"  ⚠ {why}；当前链路不支持自动重连，只能中止")
            return False
        self.log(f"  ⟳ {why} → 立即重连（设备仍在 IAP，还剩约 30s 空窗）")
        try:
            rc(timeout=12.0)
        except Exception as e:
            self.log(f"  ✗ 重连失败：{e}")
            return False
        self.log("  ✓ 已重连，发探测帧确认设备还在、并取回它当前要的帧号")
        return True

    # ---------- ① BEGIN ----------
    def _begin(self, payload):
        for attempt in range(1, self.retries + 1):
            self._check_abort()
            rseq, st, _ = self._exchange(TYPE_BEGIN, 0, payload, self.t_begin, "BEGIN")
            if rseq is None:
                continue
            if st == STATUS_SUCCESS:
                if rseq != 0:
                    self.log(f"  设备擦除完成后要求的起始帧是 seq={rseq}，从该帧开始传")
                return rseq
            if st in (STATUS_SEQERR, STATUS_CRCERR):
                self.log(f"  BEGIN 第 {attempt}/{self.retries} 次未成功（{status_text(st)}），重发")
                continue
            raise TransferError(f"BEGIN 失败：{status_text(st)}")
        raise TransferError(
            f"BEGIN 重试 {self.retries} 次仍失败：设备没有进入 IAP 等待状态。\n"
            "排查方向：① 设备是否已进 Boot（先发 OV+IAP 或手动复位）；② 串口/BLE 是否选对；"
            "③ BLE 是否需要重连"
        )

    # ---------- ② DATA ----------
    def _data(self, seq, frames):
        """从 seq 开始逐帧发送，返回退出时的 seq（正常情况下等于 frames）。"""
        total = len(self.image)
        stalls = resyncs = 0
        stall_since = None
        t_start = time.monotonic()

        while seq < frames:
            self._check_abort()
            blk = self.image[seq * self.chunk:(seq + 1) * self.chunk]
            rseq, st, _ = self._exchange(TYPE_DATA, seq, blk, self.t_data, "DATA")

            if rseq is None:                         # 没应答：先探一下，再决定是重发、重连还是前进
                if stall_since is None:
                    stall_since = time.monotonic()
                stalls += 1

                # 第 1 步：连接对象都说断了，没什么可等的，立刻重连
                if not self.transport.is_connected:
                    if self._relink(f"seq={seq} 无应答，且连接已断"):
                        p = self._probe()
                        if p is not None:
                            seq, stalls, stall_since = p, 0, None
                            self._progress(seq, total, frames)
                            continue

                # 第 2 步：连着两次没应答就用探测帧验证写方向
                elif stalls >= 2:
                    p = self._probe()
                    if p is None:
                        # 探测帧也无声：写方向已经死了（is_connected 仍可能是 True）
                        if self._relink("探测帧同样无应答，判定写方向已死"):
                            p = self._probe()
                            if p is not None:
                                seq, stalls, stall_since = p, 0, None
                                self._progress(seq, total, frames)
                                continue
                    elif p == seq + 1:
                        # ACK 丢了但数据其实已经写进去，直接前进，不必再发
                        self.log(f"  第 {seq} 帧其实已被设备收下（ACK 丢了），直接前进到 seq={p}")
                        seq, stalls, stall_since = p, 0, None
                        self._progress(seq, total, frames)
                        continue
                    elif p != seq:
                        self.log(f"  探测显示设备要 seq={p}，按它重新对齐")
                        seq, stalls, stall_since = p, 0, None
                        continue

                if time.monotonic() - stall_since > self.stall_window:
                    raise TransferError(
                        f"DATA seq={seq} 连续 {self.stall_window:g}s 收不到应答，"
                        "已尝试重连并重发探测帧，仍然不通。\n"
                        "说明写方向确实死了（模块/链路），不是设备处理慢。\n"
                        "排查：① 模块是否被别的设备占着/距离过远；② 换串口链路排除 BLE；"
                        "③ 重连后重新升级（设备仍在 IAP，30s 无数据会自己退出）"
                    )
                continue

            if st == STATUS_SUCCESS:
                if rseq == seq + 1:                  # 正常：本帧收下，设备要下一帧
                    seq, stalls, stall_since = rseq, 0, None
                elif rseq > seq:                     # 设备比我们走得远（之前收过的块）
                    self.log(f"  设备已前进到 seq={rseq}（本帧 seq={seq}），直接跟上")
                    seq, stalls, stall_since, resyncs = rseq, 0, None, resyncs + 1
                elif rseq == seq:                    # 序号没前进：多半是重复的旧应答
                    stalls += 1
                    self.log(f"  seq={seq} 的应答没有前进（可能是重复 ACK），重发本帧")
                    if stalls > self.retries:
                        raise TransferError(f"DATA seq={seq} 反复收到不前进的应答，链路异常，请重连后重试")
                    continue
                else:                                # 设备退回去了：还缺前面的块
                    self.log(f"  设备退回到 seq={rseq}，从那里补传")
                    seq, stalls, stall_since, resyncs = rseq, 0, None, resyncs + 1

            elif st == STATUS_SEQERR:                # 设备说"我要的是 rseq"
                if rseq == seq:
                    stalls += 1
                    if stalls > self.retries:
                        raise TransferError(f"DATA seq={seq} 反复序号错，链路异常，请重连后重试")
                    continue
                self.log(f"  设备要求 seq={rseq}（本帧 seq={seq}），按它重新对齐")
                seq, stalls, stall_since, resyncs = rseq, 0, None, resyncs + 1

            elif st == STATUS_CRCERR:                # 帧 CRC16 错：设备没处理，重发这一帧
                stalls += 1
                self.log(f"  seq={seq} 帧 CRC 错，第 {stalls}/{self.retries} 次重发")
                if stalls > self.retries:
                    raise TransferError(f"DATA seq={seq} 连续 {stalls} 次帧校验失败，链路质量太差")
                continue

            else:
                raise TransferError(f"DATA 失败（seq={seq}）：{status_text(st)}")

            if resyncs > frames + 64:
                raise TransferError("与设备的序号反复对不上，链路在持续丢帧，请重新连接后再升级")

            self._progress(seq, total, frames)
            if seq % 32 == 0 or seq >= frames:
                sent = min(seq * self.chunk, total)
                el = max(1e-6, time.monotonic() - t_start)
                self.log(f"  进度 {sent}/{total} ({sent * 100.0 / total:5.1f}%)  "
                         f"{sent / el / 1024:.1f} KB/s")

        return seq

    # ---------- ③ END ----------
    def _end(self, seq, frames, img_crc, total):
        """返回 True 表示成功；返回 int 表示设备还差该帧，需要回到 DATA。

        END 载荷填 0x00 到整块（设备端 END 分支只查 type/started/seq，完全忽略 payload，
        填充协议合法）。目的是让 END 的空中形态与 DATA 完全一致：整帧 chunk+9 字节。
        KT6368 透传模块有攒包缓冲，9 字节裸 END 小包会被攒住不往 UART 吐，
        实测每次升级都必现"END 无应答"；填成整块后与 DATA 同等待遇，随到随吐。
        """
        end_pad = b"\x00" * self.chunk
        timeouts = crc_errs = 0
        for attempt in range(1, self.retries + 1):
            self._check_abort()
            rseq, st, extra = self._exchange(TYPE_END, seq, end_pad, self.t_end, "END")
            if rseq is None:
                timeouts += 1
                continue

            if st == STATUS_SUCCESS:
                return True

            if st == STATUS_SEQERR:
                if rseq < frames:
                    self.log(f"  设备说还差第 {rseq} 帧，回到 DATA 补传")
                    return rseq
                if rseq == frames:
                    self.log("  END 的 seq 必须等于总帧数，按设备要求重发 END")
                    seq = rseq
                    continue
                raise TransferError(f"设备要求的 END 序号 {rseq} 超过总帧数 {frames}，协议异常")

            if st == STATUS_CRCERR:                  # END 帧自己坏了：重发这一帧
                crc_errs += 1
                self.log(f"  END 第 {attempt}/{self.retries} 次帧 CRC 错，重发 END")
                continue

            if st == STATUS_IMGCRCERR:               # 数据写错了：重发 END 没意义
                got = dev_crc = None
                if len(extra) >= 8:
                    got, dev_crc = struct.unpack("<II", extra[:8])
                raise ImageMismatch(
                    self._mismatch_text(got, dev_crc, img_crc, total), got=got, dev_crc=dev_crc
                )

            raise TransferError(f"END 失败：{status_text(st)}")

        if timeouts and not crc_errs:
            raise TransferError(
                f"END 连续 {timeouts} 次无应答（注意：不是帧 CRC 错，设备从未回过任何状态码）。\n"
                "END 已填充为整块尺寸仍无应答时排查：① 设备屏幕是否停在 IAP receiving"
                "（停在 receiving = END 没到设备，问题在 BLE 写方向/模块攒包）；"
                "② 改用串口链路对比，排除 KT6368；③ 缩短 BLE 距离、排除模块被其他设备占用"
            )
        raise TransferError(
            f"END 重试 {self.retries} 次仍失败（无应答 {timeouts} 次、帧 CRC16 错 {crc_errs} 次），"
            "链路质量太差。\n建议改用串口方式、缩短 BLE 距离后重试"
        )

    @staticmethod
    def _mismatch_text(got, dev_crc, img_crc, total):
        if got is None or dev_crc is None:
            body = "设备回报整包 CRC32 不一致（ACK 里没带回 got/crc32，可能是老固件）"
        elif got != total:
            body = (f"设备只写进 {got}/{total} 字节（差 {total - got} 字节，有块没写进去），"
                    f"设备算出 CRC32=0x{dev_crc:08X}，镜像 0x{img_crc:08X}")
        else:
            body = (f"设备写满 {total} 字节，但内容不对（字节数对、写进去的数据错）："
                    f"设备算出 CRC32=0x{dev_crc:08X}，镜像 0x{img_crc:08X}")
        return ("END 整包校验失败：" + body +
                "。这不是 END 帧传坏，重发 END 不可能成功，需要整包重来")

    # ---------- 主流程 ----------
    def run(self):
        total = len(self.image)
        if total == 0:
            raise TransferError("固件为空")
        if total > APP_MAX_LEN:
            raise TransferError(f"固件 {total} 字节超过 App 区上限 {APP_MAX_LEN} 字节（464 KB）")
        if total % 4:
            raise TransferError("内部错误：镜像未按 4 字节对齐（应先 pad_image）")
        if self.chunk < 4 or self.chunk > 1024 or self.chunk % 4:
            raise TransferError("分块大小必须是 4 的倍数且在 4~1024 之间")

        # 末帧不留半块：尾部补 0x00 到 chunk 的整数倍。
        # 446024 = 512×871 + 72，原方案最后一帧只有 72 字节，是全流程里唯一的短帧；
        # 补成整块后每帧长度一致，把"短帧"这个变量彻底去掉。
        # 多写的那点 0x00 落在已擦除区，App 运行不受影响（Boot 的 App_Valid 按 meta.app_len 校验，
        # 而 meta 里的长度就是补完后的长度，二者同源）。
        pad = (-total) % self.chunk
        if pad:
            if total + pad > APP_MAX_LEN:
                raise TransferError(f"补齐末帧需要 {pad} 字节，会超过 App 区上限")
            self.image = bytes(self.image) + b"\x00" * pad
            total = len(self.image)
            self.log(f"末尾补 {pad} 字节 0x00，使最后一帧也是整块（不影响 App 运行）")

        img_crc = crc32(self.image)
        frames = total // self.chunk
        begin = begin_payload(total, img_crc, self.chunk)
        self.log(f"镜像 {total} 字节（{total / 1024:.1f} KB），CRC32=0x{img_crc:08X}")
        self.log(f"分块 {self.chunk} 字节，共 {frames} 帧，停止等待式传输（序号由设备主导）")

        restarts = 0
        while True:
            self._progress(0, total, frames)
            self.log("① BEGIN：设备擦除 App 区（Sector3~7，约 3~8 秒），请稍候…")
            seq = self._begin(begin)
            self.log("   擦除完成，开始传输固件")

            try:
                while True:                     # ② DATA 与 ③ END 可能在"END 发现漏块"时来回切
                    seq = self._data(seq, frames)
                    self.log("③ END：设备端校验整包 CRC32 并写入元数据…")
                    res = self._end(seq, frames, img_crc, total)
                    if res is True:
                        break
                    seq = res
            except ImageMismatch as e:
                if not self.auto_restart or restarts >= 1:
                    raise
                restarts += 1
                self.log(f"⚠ {e}")
                self.log("   自动整包重来：重新 BEGIN（擦除 Sector3~7）并把镜像完整重传一次")
                continue
            break

        self._progress(frames, total, frames)
        self.log("✅ 升级成功：设备已跳转到新 App")


def request_iap(transport, log=None, wait=6.0, reconnect_timeout=25.0):
    """让正在运行的 App 进入升级模式。

    对应 App 工程 USER/Tasks/MessageSendTask.c 的命令表：ASCII "OV+IAP" ->
    iap_func()：擦 Sector2、写 meta{boot_req=1}、NVIC_SystemReset()。
    Boot 上电后 main.c 判断 boot_req==1 就进 IAP_Mode()。
    """
    log = log or print
    log('发送升级命令 "OV+IAP"（App 收到后会擦元数据并复位）…')
    # 尾部补零到 20 字节：裸 6 字节小包与裸 END 一样有丢失风险；App 用 strcmp 匹配、
    # 遇 \0 即止，补零不影响识别，且 20B 小于 App 的 25B DMA 缓冲、走 IDLE 事件最干净。
    transport.write(b"OV+IAP" + b"\x00" * 14)

    if hasattr(transport, "wait_disconnect"):
        if transport.wait_disconnect(wait):
            log("设备已复位，BLE 断开，等待 KT6368 重新广播…")
            deadline = reconnect_timeout
        else:
            log(f"⚠ {wait:g} 秒内没检测到断开：设备可能本来就在 Boot 模式，"
                "或 Windows 还没上报断链（模块由 BLE_EN 供电，复位后必然会重启）")
            deadline = min(reconnect_timeout, 8.0)
        log("正在重连…")
        try:
            transport.reconnect(deadline)
            log("BLE 重连成功，设备此时应停在 Boot 的 IAP 等待状态")
        except Exception as e:
            if getattr(transport, "is_connected", False):
                log(f"⚠ 重连未成功（{e}），但原连接仍可用，继续尝试升级")
            else:
                raise
    else:
        time.sleep(1.5)
        log("已等待 1.5s，MCU 应已完成复位并进入 Boot 的 IAP 等待状态")
