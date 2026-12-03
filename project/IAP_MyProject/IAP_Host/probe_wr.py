# -*- coding: utf-8 -*-
"""无硬件判别实验：拥塞后 write-without-response(WNR) vs write-with-response(WR)。
模块对两者一视同仁(都转UART)。若仅WNR丢/WR通 -> 丢在主机WNR路径；
若两者都丢 -> 模块/空中。设备需已手动置于 IAP(Boot started=0, 不写Flash)。
用法: python probe_wr.py
"""
import time
from iap_protocol import build_frame, TYPE_DATA, TYPE_END
from iap_transport import BleTransport

ST = {0: "SUCCESS", 2: "SEQERR", 3: "LENERR", 5: "CRCERR", 6: "FRAMETYPEERR"}
ADDR = "00:3E:AB:56:4E:D4"


def send(tr, frame, timeout=1.5):
    tr.flush()
    try:
        tr.write(frame)
    except Exception as e:
        return f"写异常({type(e).__name__})"
    seq, st, _ = tr.wait_ack(timeout)
    return "无应答(丢)" if seq is None else f"ACK {ST.get(st, st)}"


def main():
    log = lambda s: print(s, flush=True)
    tr = BleTransport(address=ADDR, log=log)
    tr.open()
    tr.flush()
    log("灌 300 个 509B 大包制造拥塞…")
    for _ in range(300):
        tr.flush()
        tr.write(build_frame(TYPE_DATA, 0, b"\x00" * 500))
        tr.wait_ack(0.6)
    log("拥塞完成，开始判别：")
    for mode, label in [(False, "WNR(without-response)"), (True, "WR(with-response)")]:
        tr._resp_mode = mode
        log(f"--- {label} ---")
        for i in range(3):
            log(f"  9B  #{i+1}: " + send(tr, build_frame(TYPE_END, 0, b"")))
            time.sleep(0.15)
        log(f"  509B 对照: " + send(tr, build_frame(TYPE_DATA, 0, b"\x00" * 500)))
    tr.close()


if __name__ == "__main__":
    main()