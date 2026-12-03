# -*- coding: utf-8 -*-
"""决定性实验：Boot 模式下不同尺寸帧的到达率。
设备刚进 Boot 时 started=0，对任何非 BEGIN 帧回 SUCCESS(0) 且不写 Flash，安全。
依次发 len=0,4,8,...,500 的 DATA 帧（整帧 9..509B），记录是否收到 ACK。
用法: python probe_sizes.py
"""
import time

from iap_protocol import build_frame, TYPE_DATA, TYPE_END
from iap_transport import BleTransport

STATUS_TEXT = {0: "SUCCESS", 2: "SEQERR", 3: "LENERR", 5: "CRCERR", 6: "FRAMETYPEERR"}
ADDR = "00:3E:AB:56:4E:D4"


def main():
    log = lambda s: print(s, flush=True)
    tr = BleTransport(address=ADDR, log=log)
    tr.open()
    log(f"已连接 write_size={tr.write_size}")

    # 设备已由用户手动置于 IAP（Boot started=0），直接测，不再触发/重连
    tr.flush()

    sizes = [0, 4, 8, 12, 16, 20, 24, 32, 48, 64, 100, 200, 300, 400, 500]
    log("len  整帧B  结果")
    for ln in sizes:
        frame = build_frame(TYPE_DATA, 0, b"\x00" * ln)
        tr.flush()
        tr.write(frame)
        seq, st, _ = tr.wait_ack(1.2)
        res = "无应答(丢)" if seq is None else f"ACK seq={seq} {STATUS_TEXT.get(st, st)}"
        log(f"{ln:4d} {len(frame):5d}  {res}")
        time.sleep(0.15)

    log("裸END(9B) 重复3次:")
    for i in range(3):
        tr.flush()
        tr.write(build_frame(TYPE_END, 0, b""))
        seq, st, _ = tr.wait_ack(1.2)
        log(f"  #{i+1}: " + ("无应答(丢)" if seq is None else f"ACK seq={seq} {STATUS_TEXT.get(st, st)}"))
        time.sleep(0.15)

    # 阶段B：灌大包制造通知拥塞（started=0 不写Flash），再测小包是否才丢
    log("=== 阶段B：灌 300 个 509B 大包制造拥塞 ===")
    ok = to = 0
    for i in range(300):
        tr.flush()
        tr.write(build_frame(TYPE_DATA, 0, b"\x00" * 500))
        seq, st, _ = tr.wait_ack(0.6)
        if seq is None:
            to += 1
        else:
            ok += 1
    log(f"灌包完成: 有应答 {ok} / 无应答 {to}")
    log("拥塞后再测裸END(9B) 5次:")
    for i in range(5):
        tr.flush()
        tr.write(build_frame(TYPE_END, 0, b""))
        seq, st, _ = tr.wait_ack(1.5)
        log(f"  #{i+1}: " + ("无应答(丢)" if seq is None else f"ACK seq={seq} {STATUS_TEXT.get(st, st)}"))
        time.sleep(0.15)
    log("拥塞后再测 509B 大包 3次（对照）:")
    for i in range(3):
        tr.flush()
        tr.write(build_frame(TYPE_DATA, 0, b"\x00" * 500))
        seq, st, _ = tr.wait_ack(1.5)
        log(f"  #{i+1}: " + ("无应答(丢)" if seq is None else f"ACK seq={seq} {STATUS_TEXT.get(st, st)}"))
        time.sleep(0.15)
    log("大包冲刷后再测裸9B 3次（验证flush模型）:")
    for i in range(3):
        tr.flush()
        tr.write(build_frame(TYPE_END, 0, b""))
        seq, st, _ = tr.wait_ack(1.5)
        log(f"  #{i+1}: " + ("无应答(丢)" if seq is None else f"ACK seq={seq} {STATUS_TEXT.get(st, st)}"))
        time.sleep(0.15)

    tr.close()


if __name__ == "__main__":
    main()