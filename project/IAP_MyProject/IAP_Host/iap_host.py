# -*- coding: utf-8 -*-
"""OV-Watch IAP 上位机（图形界面 + 命令行）。

对应 Boot 工程：D:\\embed_project\\01_watch\\software\\my_project\\project\\IAP_MyProject
                （BOOT/iap.c 的 IAP v1 协议；App 工程的 "OV+IAP" 命令）

常用：
    python iap_host.py                  打开图形界面
    python iap_host.py --selftest       本地模拟自测（不需要硬件、不需要 bleak）
    python iap_host.py --bin app.bin --ble --name KT6368 --trigger
    python iap_host.py --bin app.bin --serial COM7 --trigger
"""

from __future__ import annotations

import argparse
import json
import os
import queue
import sys
import threading
import time
import traceback
import tkinter as tk
from tkinter import filedialog, messagebox, scrolledtext, ttk

from iap_engine import FlashSession, ImageMismatch, TransferError, request_iap
from iap_protocol import (
    APP_ADDR, APP_MAX_LEN, analyze_image, crc32, frame_count, pad_image, status_text,
)
from iap_transport import (
    BLE_AVAILABLE, DEFAULT_NAME_PREFIX, DEFAULT_UUID, SERIAL_AVAILABLE,
    BleTransport, SerialTransport, TransportError, inspect_ble, list_serial_ports,
    scan_ble_devices,
)

CONFIG_NAME = "iap_host_config.json"
CONFIG_VER = 3          # 版本号变了就丢弃旧配置里的调参项，避免旧值压住新默认值


def load_firmware(path):
    """读 .bin 或 .hex，返回 (已 4 字节对齐的镜像, meta)。

    meta: kind('bin'/'hex')、raw_len、notes(给用户看的提示)、info(hex 统计)
    HEX 解析失败会抛 ValueError（消息可直接展示）。
    """
    with open(path, "rb") as f:
        raw = f.read()
    if not raw:
        raise ValueError("文件是空的")

    meta = {"path": path, "kind": "bin", "raw_len": len(raw), "notes": [], "info": None}
    if path.lower().endswith(".hex"):
        from iap_hex import HexError, hex_notes, hex_to_image
        try:
            image, info = hex_to_image(raw.decode("utf-8", "replace"))
        except HexError as e:
            raise ValueError(str(e))
        meta.update(kind="hex", raw_len=len(image), info=info, notes=hex_notes(info))
        return pad_image(image), meta

    return pad_image(raw), meta


# ================================================================ 图形界面
class App:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.q = queue.Queue()
        self.abort = threading.Event()
        self.worker = None
        self.image = None
        self.image_path = ""
        self.raw_size = 0
        self.ble_devices = {}
        self.running = False
        self._t0 = None
        self.cfg_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), CONFIG_NAME)
        self._cfg_dropped = False

        root.title("OV-Watch IAP 上位机  ·  IAP v1")
        root.geometry("980x720")
        root.minsize(920, 660)
        try:
            ttk.Style().theme_use("vista")
        except Exception:
            pass
        try:
            ttk.Style().configure(".", font=("Microsoft YaHei UI", 10))
        except Exception:
            pass

        self._build()
        self._load_config()
        self._on_kind()
        self._refresh_ports()
        root.after(70, self._poll)
        root.protocol("WM_DELETE_WINDOW", self._on_close)

    # ---------------------------------------------------------- 布局
    def _build(self):
        self.root.columnconfigure(0, weight=1)
        self.root.rowconfigure(0, weight=1)
        outer = ttk.Frame(self.root, padding=10)
        outer.grid(row=0, column=0, sticky="nsew")
        outer.columnconfigure(0, weight=1)

        # ---- 1. 连接
        lf1 = ttk.LabelFrame(outer, text=" 1 · 连接设备 ", padding=(8, 6))
        lf1.grid(row=0, column=0, sticky="ew")
        lf1.columnconfigure(0, weight=1)

        kind_row = ttk.Frame(lf1)
        kind_row.grid(row=0, column=0, sticky="w")
        self.kind = tk.StringVar(value="ble")
        ttk.Radiobutton(kind_row, text="BLE 透传（KT6368）", value="ble",
                        variable=self.kind, command=self._on_kind).grid(row=0, column=0, padx=(0, 18))
        ttk.Radiobutton(kind_row, text="串口（USB-TTL 接 PA9/PA10）", value="serial",
                        variable=self.kind, command=self._on_kind).grid(row=0, column=1)

        self.ble_box = ttk.Frame(lf1)
        self.ble_box.grid(row=1, column=0, sticky="ew", pady=(6, 0))
        self.ble_box.columnconfigure(1, weight=1)

        ttk.Label(self.ble_box, text="设备").grid(row=0, column=0, sticky="w")
        self.var_dev = tk.StringVar()
        self.cb_dev = ttk.Combobox(self.ble_box, textvariable=self.var_dev, state="readonly", width=42)
        self.cb_dev.grid(row=0, column=1, sticky="ew", padx=(6, 6))
        self.btn_scan = ttk.Button(self.ble_box, text="扫描 BLE", width=10, command=self._scan_ble)
        self.btn_scan.grid(row=0, column=2, padx=(0, 12))
        ttk.Label(self.ble_box, text="名称前缀").grid(row=0, column=3, sticky="w")
        self.var_name = tk.StringVar(value=DEFAULT_NAME_PREFIX)
        ttk.Entry(self.ble_box, textvariable=self.var_name, width=12).grid(row=0, column=4, padx=(6, 0))

        ttk.Label(self.ble_box, text="透传 UUID").grid(row=1, column=0, sticky="w", pady=(6, 0))
        self.var_uuid = tk.StringVar(value=DEFAULT_UUID)
        ent_uuid = ttk.Entry(self.ble_box, textvariable=self.var_uuid)
        ent_uuid.grid(row=1, column=1, columnspan=3, sticky="ew", padx=(6, 6), pady=(6, 0))
        ttk.Label(self.ble_box, text="留空=自动识别", foreground="#666").grid(row=1, column=4, sticky="w",
                                                                              pady=(6, 0))
        self.ser_box = ttk.Frame(lf1)
        self.ser_box.grid(row=2, column=0, sticky="ew", pady=(6, 0))
        self.ser_box.columnconfigure(1, weight=1)
        ttk.Label(self.ser_box, text="串口").grid(row=0, column=0, sticky="w")
        self.var_port = tk.StringVar()
        self.cb_port = ttk.Combobox(self.ser_box, textvariable=self.var_port, state="readonly", width=34)
        self.cb_port.grid(row=0, column=1, sticky="w", padx=(6, 6))
        self.btn_port = ttk.Button(self.ser_box, text="刷新串口", width=10, command=self._refresh_ports)
        self.btn_port.grid(row=0, column=2, padx=(0, 12))
        ttk.Label(self.ser_box, text="波特率").grid(row=0, column=3, sticky="w")
        self.var_baud = tk.StringVar(value="115200")
        ttk.Entry(self.ser_box, textvariable=self.var_baud, width=10).grid(row=0, column=4, padx=(6, 0))
        ttk.Label(self.ser_box, text="（Boot 侧 USART1 固定 115200 8N1）", foreground="#666").grid(
            row=0, column=5, padx=(8, 0))

        # ---- 2. 固件
        lf2 = ttk.LabelFrame(outer, text=" 2 · 选择 App 固件（.bin） ", padding=(8, 6))
        lf2.grid(row=1, column=0, sticky="ew", pady=(8, 0))
        lf2.columnconfigure(1, weight=1)

        ttk.Button(lf2, text="选择 .bin", width=10, command=self._pick_bin).grid(row=0, column=0)
        self.var_path = tk.StringVar()
        ttk.Entry(lf2, textvariable=self.var_path, state="readonly").grid(row=0, column=1, sticky="ew", padx=(6, 0))

        self.lbl_info = ttk.Label(lf2, text="尚未选择固件（.bin 或 .hex，均按 App 区 0x0800C000 处理）",
                                  foreground="#444")
        self.lbl_info.grid(row=1, column=0, columnspan=2, sticky="w", pady=(6, 0))

        self.lbl_warn = ttk.Label(lf2, text="", foreground="#b00", wraplength=900, justify="left")
        self.lbl_warn.grid(row=2, column=0, columnspan=2, sticky="w")

        # ---- 3. 参数
        lf3 = ttk.LabelFrame(outer, text=" 3 · 传输参数 ", padding=(8, 6))
        lf3.grid(row=2, column=0, sticky="ew", pady=(8, 0))

        row = ttk.Frame(lf3)
        row.grid(row=0, column=0, sticky="w")

        ttk.Label(row, text="分块大小").pack(side="left")
        self.var_chunk = tk.StringVar(value="500")
        cb_chunk = ttk.Combobox(row, textvariable=self.var_chunk, width=7,
                                values=("128", "256", "500", "512", "1024"))
        cb_chunk.pack(side="left", padx=(4, 14))

        ttk.Label(row, text="重传次数").pack(side="left")
        self.var_retries = tk.StringVar(value="8")
        ttk.Spinbox(row, textvariable=self.var_retries, from_=1, to=20, width=5).pack(side="left", padx=(4, 14))

        ttk.Label(row, text="BEGIN 超时(s)").pack(side="left")
        self.var_tbegin = tk.StringVar(value="20")
        ttk.Entry(row, textvariable=self.var_tbegin, width=6).pack(side="left", padx=(4, 14))

        ttk.Label(row, text="DATA 超时(s)").pack(side="left")
        self.var_tdata = tk.StringVar(value="1.5")
        ttk.Entry(row, textvariable=self.var_tdata, width=6).pack(side="left", padx=(4, 14))

        ttk.Label(row, text="END 超时(s)").pack(side="left")
        self.var_tend = tk.StringVar(value="3")
        ttk.Entry(row, textvariable=self.var_tend, width=6).pack(side="left", padx=(4, 14))

        ttk.Label(row, text="BLE 单包(B)").pack(side="left")
        self.var_wsize = tk.StringVar(value="509")
        ttk.Entry(row, textvariable=self.var_wsize, width=6).pack(side="left", padx=(4, 0))

        self.var_auto = tk.BooleanVar(value=True)
        ttk.Checkbutton(lf3, text='自动进入升级：先向 App 发送 "OV+IAP" 并等待其复位重连',
                        variable=self.var_auto).grid(row=1, column=0, sticky="w", pady=(6, 0))

        # ---- 4. 操作 + 进度
        lf4 = ttk.LabelFrame(outer, text=" 4 · 升级 ", padding=(8, 6))
        lf4.grid(row=3, column=0, sticky="ew", pady=(8, 0))
        lf4.columnconfigure(0, weight=1)

        btn_row = ttk.Frame(lf4)
        btn_row.grid(row=0, column=0, sticky="ew")
        self.btn_start = ttk.Button(btn_row, text="开始升级", width=12, command=self._start)
        self.btn_start.pack(side="left")
        self.btn_stop = ttk.Button(btn_row, text="停止", width=8, command=self._stop, state="disabled")
        self.btn_stop.pack(side="left", padx=(8, 0))
        self.lbl_state = ttk.Label(btn_row, text="就绪", foreground="#333")
        self.lbl_state.pack(side="left", padx=(16, 0))

        self.pb = ttk.Progressbar(lf4, maximum=100, value=0)
        self.pb.grid(row=1, column=0, sticky="ew", pady=(6, 0))
        self.lbl_detail = ttk.Label(lf4, text="—", foreground="#444")
        self.lbl_detail.grid(row=2, column=0, sticky="w")

        # ---- 5. 日志
        lf5 = ttk.LabelFrame(outer, text=" 日志 ", padding=(6, 4))
        lf5.grid(row=4, column=0, sticky="nsew", pady=(8, 0))
        outer.rowconfigure(4, weight=1)
        lf5.columnconfigure(0, weight=1)
        lf5.rowconfigure(0, weight=1)

        self.txt = scrolledtext.ScrolledText(lf5, height=13, wrap="word", state="disabled",
                                             font=("Microsoft YaHei UI", 9))
        self.txt.grid(row=0, column=0, sticky="nsew")
        bottom = ttk.Frame(lf5)
        bottom.grid(row=1, column=0, sticky="e")
        ttk.Button(bottom, text="清空日志", width=10, command=self._clear_log).pack(side="right", pady=(4, 0))

    # ---------------------------------------------------------- 交互
    def _on_kind(self):
        if self.kind.get() == "ble":
            self.ser_box.grid_remove()
            self.ble_box.grid(row=1, column=0, sticky="ew", pady=(6, 0))
        else:
            self.ble_box.grid_remove()
            self.ser_box.grid(row=1, column=0, sticky="ew", pady=(6, 0))

    def _pick_bin(self):
        init_dir = os.path.dirname(self.image_path) if self.image_path else "D:\\"
        path = filedialog.askopenfilename(
            title="选择 App 固件（.bin 或 .hex）",
            initialdir=init_dir,
            filetypes=[("固件 bin/hex", "*.bin *.hex"), ("Bin 固件", "*.bin"),
                       ("Intel HEX", "*.hex"), ("所有文件", "*.*")])
        if path:
            self._load_path(path)

    def _load_path(self, path):
        """载入 bin/hex（供选择框和自测调用），失败返回 False。"""
        try:
            image, meta = load_firmware(path)
        except Exception as e:
            messagebox.showerror("读取失败", str(e))
            self._log(f"读取失败：{e}")
            return False

        self.image_path = path
        self.raw_size = meta["raw_len"]
        self.image = image
        self.var_path.set(path)

        if meta["kind"] == "hex":
            info = meta["info"]
            self._log(f"HEX→BIN：{info['records']} 条记录，"
                      f"0x{info['start']:08X}~0x{info['end']:08X}，有效范围 {info['size']} 字节")
            for note in meta["notes"]:
                self._log("  · " + note)
        else:
            self._log(f"已载入 bin：{path}")

        crc = crc32(self.image)
        frames = frame_count(len(self.image), self._chunk_value())
        tag = "HEX→BIN" if meta["kind"] == "hex" else "BIN"
        self.lbl_info.configure(
            text=f"[{tag}] 原始 {meta['raw_len']} B → 对齐后 {len(self.image)} B"
                 f"（{len(self.image) / 1024:.1f} KB，占 App 区 {len(self.image) * 100.0 / APP_MAX_LEN:.1f}%）"
                 f"   CRC32 = 0x{crc:08X}   {frames} 帧")

        warns = analyze_image(self.image)
        if warns:
            self.lbl_warn.configure(text="⚠ " + "；".join(warns), foreground="#b00")
        else:
            self.lbl_warn.configure(text="✔ 向量表检查通过（SP 在 RAM、PC 落在 App 区）", foreground="#0a6")

        self._log(f"镜像 {len(self.image)} 字节，CRC32=0x{crc:08X}")
        return True

    def _chunk_value(self) -> int:
        try:
            v = int(self.var_chunk.get())
            return v if 4 <= v <= 1024 and v % 4 == 0 else 500
        except Exception:
            return 500

    def _refresh_ports(self):
        if not SERIAL_AVAILABLE:
            self.cb_port["values"] = ()
            self._log("未安装 pyserial，串口链路不可用（pip install pyserial）")
            return
        ports = list_serial_ports()
        self.cb_port["values"] = ports
        if ports and not self.var_port.get():
            self.var_port.set(ports[0])

    def _scan_ble(self):
        if not BLE_AVAILABLE:
            messagebox.showwarning("缺少依赖", "未安装 bleak，无法扫描 BLE。\n请执行：pip install -r requirements.txt")
            return
        self.btn_scan.configure(state="disabled")
        self._log("扫描 BLE 设备中（约 5 秒）…")

        def work():
            try:
                devs = scan_ble_devices(5.0)
                self.q.put(("devices", devs))
            except Exception as e:
                self.q.put(("log", f"扫描失败：{e}"))
            finally:
                self.q.put(("scan_done",))

        threading.Thread(target=work, daemon=True).start()

    def _fill_devices(self, devs):
        self.ble_devices = {}
        values = []
        for name, addr in devs:
            disp = f"{name}  [{addr}]"
            self.ble_devices[disp] = addr
            values.append(disp)
        self.cb_dev["values"] = values
        prefix = self.var_name.get().strip()
        matched = [v for v in values if v.startswith(prefix)]
        if matched:
            self.var_dev.set(matched[0])
        elif values:
            self.var_dev.set(values[0])
        self._log(f"扫描完成，共 {len(values)} 个设备")

    # ---------------------------------------------------------- 参数收集
    def _collect(self):
        if not self.image or not self.image_path:
            messagebox.showwarning("提示", "请先选择 App 的 .bin 固件")
            return None

        kind = self.kind.get()
        piece = {"kind": kind, "bin": self.image_path,
                 "raw": self.raw_size, "image": self.image}

        if kind == "ble":
            if not BLE_AVAILABLE:
                messagebox.showerror("缺少依赖", "未安装 bleak。\n请执行：pip install -r requirements.txt")
                return None
            disp = self.var_dev.get()
            if not disp:
                messagebox.showwarning("提示", "请先扫描并选择一个 BLE 设备")
                return None
            piece["address"] = self.ble_devices.get(disp) or None
            piece["name"] = self.var_name.get().strip() or DEFAULT_NAME_PREFIX
            # 留空 = 让 BleTransport 自动挑选支持 write+notify 的特征值
            piece["uuid"] = self.var_uuid.get().strip() or None
            try:
                piece["write_size"] = max(20, int(self.var_wsize.get()))
            except Exception:
                messagebox.showwarning("提示", "BLE 单包大小需要是整数")
                return None
        else:
            if not SERIAL_AVAILABLE:
                messagebox.showerror("缺少依赖", "未安装 pyserial。\n请执行：pip install -r requirements.txt")
                return None
            port = self.var_port.get().split(" - ")[0].strip()
            if not port:
                messagebox.showwarning("提示", "请选择串口")
                return None
            piece["port"] = port
            try:
                piece["baud"] = int(self.var_baud.get())
            except Exception:
                messagebox.showwarning("提示", "波特率需要是整数")
                return None

        try:
            chunk = int(self.var_chunk.get())
            retries = int(self.var_retries.get())
            t_begin = float(self.var_tbegin.get())
            t_data = float(self.var_tdata.get())
            t_end = float(self.var_tend.get())
        except Exception:
            messagebox.showwarning("提示", "分块/重传/超时参数需要是数字")
            return None

        if chunk < 4 or chunk > 1024 or chunk % 4:
            messagebox.showwarning("提示", "分块大小必须是 4 的倍数且在 4~1024 之间（设备按字写入）")
            return None
        if retries < 1 or t_begin <= 0 or t_data <= 0 or t_end <= 0:
            messagebox.showwarning("提示", "重传次数与超时时间必须为正数")
            return None
        # 硬约束：设备空闲 30s 就退出 IAP 循环，上位机的最坏重试窗口必须比它小，
        # 否则会出现"上位机还在重传、设备已经走人"，最后只能收到 TIMEOUT。
        if retries * t_data > 25:
            messagebox.showwarning(
                "参数不合理",
                f"重传次数 × DATA 超时 = {retries * t_data:g}s，已接近或超过设备侧 30s 空闲超时。\n"
                "一旦连续丢帧，上位机还在重传时设备就已经退出 IAP 循环了。\n"
                "建议改成 8 × 1.5s（=12s）。"
            )
            return None

        piece.update(chunk=chunk, retries=retries, t_begin=t_begin, t_data=t_data, t_end=t_end,
                     auto_iap=bool(self.var_auto.get()))
        return piece

    # ---------------------------------------------------------- 起停
    def _start(self):
        if self.running:
            return
        piece = self._collect()
        if piece is None:
            return

        self._save_config()
        self.abort.clear()
        self._t0 = None
        self.pb["value"] = 0
        self.lbl_state.configure(text="运行中…", foreground="#1a6")
        self.lbl_detail.configure(text="准备中")
        self._set_running(True)
        self._log("=" * 66)
        self._log(f"开始升级：{os.path.basename(piece['bin'])}  →  "
                  f"{'BLE' if piece['kind'] == 'ble' else piece.get('port')}")
        self.worker = threading.Thread(target=self._worker, args=(piece,), daemon=True)
        self.worker.start()

    def _stop(self):
        if self.running:
            self.abort.set()
            self._log("已请求停止，等当前这一帧结束后退出…")

    def _set_running(self, running: bool):
        self.running = running
        self.btn_start.configure(state="disabled" if running else "normal")
        self.btn_stop.configure(state="normal" if running else "disabled")
        self.btn_scan.configure(state="disabled" if running else "normal")
        self.btn_port.configure(state="disabled" if running else "normal")

    # ---------------------------------------------------------- 工作线程
    def _log_thread(self, msg):
        self.q.put(("log", msg))

    def _on_progress_thread(self, sent, total, done, frames):
        now = time.monotonic()
        if self._t0 is None and sent > 0:
            self._t0 = now
        rate = 0.0
        if self._t0 is not None:
            rate = sent / max(1e-6, now - self._t0)
        self.q.put(("progress", sent, total, done, frames, rate))

    def _worker(self, piece):
        tr = None
        try:
            if piece["kind"] == "ble":
                tr = BleTransport(name_prefix=piece["name"], address=piece["address"],
                                  uuid=piece["uuid"], write_size=piece["write_size"],
                                  log=self._log_thread)
            else:
                tr = SerialTransport(piece["port"], piece["baud"], log=self._log_thread)

            self._log_thread("正在连接设备…")
            tr.open()
            self._log_thread("连接成功")

            if piece["auto_iap"]:
                request_iap(tr, log=self._log_thread)

            sess = FlashSession(tr, piece["image"], chunk=piece["chunk"], retries=piece["retries"],
                                t_begin=piece["t_begin"], t_data=piece["t_data"], t_end=piece["t_end"],
                                log=self._log_thread, on_progress=self._on_progress_thread,
                                abort=self.abort)
            sess.run()
            self.q.put(("done", True, "升级成功，设备已跳转到新 App"))
        except TransferError as e:
            self.q.put(("done", False, str(e)))
        except TransportError as e:
            self.q.put(("done", False, f"链路错误：{e}"))
        except Exception as e:
            self.q.put(("log", "未预期异常：\n" + traceback.format_exc()))
            self.q.put(("done", False, f"未预期异常：{e}"))
        finally:
            if tr is not None:
                try:
                    tr.close()
                except Exception:
                    pass

    # ---------------------------------------------------------- 事件循环
    def _poll(self):
        try:
            for _ in range(300):
                self._handle(self.q.get_nowait())
        except queue.Empty:
            pass
        self.root.after(70, self._poll)

    def _handle(self, ev):
        tag = ev[0]
        if tag == "log":
            self._log(ev[1])
        elif tag == "progress":
            _, sent, total, done, frames, rate = ev
            pct = sent * 100.0 / total if total else 0.0
            self.pb["value"] = pct
            remain = (total - sent) / rate if rate > 0 else 0
            self.lbl_state.configure(text=f"{pct:.1f}%")
            self.lbl_detail.configure(
                text=f"已传 {sent}/{total} 字节（{sent / 1024:.1f}/{total / 1024:.1f} KB）  "
                     f"帧 {done}/{frames}   {rate / 1024:.1f} KB/s   剩余约 {remain:.1f}s")
        elif tag == "devices":
            self._fill_devices(ev[1])
        elif tag == "scan_done":
            self.btn_scan.configure(state="normal")
        elif tag == "done":
            ok, msg = ev[1], ev[2]
            self._set_running(False)
            if ok:
                self.pb["value"] = 100
                self.lbl_state.configure(text="完成 ✔", foreground="#1a6")
                self._log("✔ " + msg)
                messagebox.showinfo("升级完成", msg)
            else:
                self.lbl_state.configure(text="失败 ✘", foreground="#b00")
                self._log("✘ " + msg)
                messagebox.showerror("升级失败", msg)

    # ---------------------------------------------------------- 杂项
    def _log(self, msg):
        ts = time.strftime("%H:%M:%S")
        self.txt.configure(state="normal")
        for line in str(msg).splitlines() or [""]:
            self.txt.insert("end", f"[{ts}] {line}\n")
        self.txt.see("end")
        self.txt.configure(state="disabled")

    def _clear_log(self):
        self.txt.configure(state="normal")
        self.txt.delete("1.0", "end")
        self.txt.configure(state="disabled")

    def _load_config(self):
        try:
            with open(self.cfg_path, "r", encoding="utf-8") as f:
                cfg = json.load(f)
        except Exception:
            return
        cfg_ver = cfg.get("cfg_ver")
        # 调参项（分块/重传/超时/UUID/单包）只在配置版本一致时才恢复；
        # 否则旧配置会把代码里的新默认值全部压掉 —— 曾经就是这样让 retries=5/t_data=3 生效的。
        tuning = (("uuid", self.var_uuid), ("chunk", self.var_chunk),
                  ("retries", self.var_retries), ("t_begin", self.var_tbegin),
                  ("t_data", self.var_tdata), ("t_end", self.var_tend),
                  ("write_size", self.var_wsize))
        if cfg_ver == CONFIG_VER:
            for key, var in tuning:
                if key in cfg:
                    var.set(str(cfg[key]))
        else:
            self._cfg_dropped = True
        for key, var in (("kind", self.kind), ("name", self.var_name), ("baud", self.var_baud)):
            if key in cfg:
                var.set(str(cfg[key]))
        if "auto_iap" in cfg:
            self.var_auto.set(bool(cfg["auto_iap"]))
        if cfg.get("last_bin") and os.path.exists(cfg["last_bin"]):
            self.image_path = cfg["last_bin"]
            try:
                image, meta = load_firmware(self.image_path)
                self.raw_size = meta["raw_len"]
                self.image = image
                self.var_path.set(self.image_path)
                self.lbl_info.configure(
                    text=f"原始 {meta['raw_len']} B → 对齐后 {len(self.image)} B   "
                         f"CRC32 = 0x{crc32(self.image):08X}")
                warns = analyze_image(self.image)
                if warns:
                    self.lbl_warn.configure(text="⚠ " + "；".join(warns), foreground="#b00")
                else:
                    self.lbl_warn.configure(text="✔ 向量表检查通过", foreground="#0a6")
            except Exception:
                self.image = None
        if self._cfg_dropped:
            self._log("配置已更新：旧的调参项（分块/重传/超时/UUID/单包）不再沿用，改用新默认值")
        self._on_kind()

    def _save_config(self):
        cfg = {
            "cfg_ver": CONFIG_VER,
            "kind": self.kind.get(), "name": self.var_name.get(), "uuid": self.var_uuid.get(),
            "baud": self.var_baud.get(), "chunk": self.var_chunk.get(),
            "retries": self.var_retries.get(), "t_begin": self.var_tbegin.get(),
            "t_data": self.var_tdata.get(), "t_end": self.var_tend.get(),
            "write_size": self.var_wsize.get(), "auto_iap": bool(self.var_auto.get()),
            "last_bin": self.image_path,
        }
        try:
            with open(self.cfg_path, "w", encoding="utf-8") as f:
                json.dump(cfg, f, ensure_ascii=False, indent=2)
        except Exception:
            pass

    def _on_close(self):
        if self.running:
            if not messagebox.askyesno("仍在升级", "升级还没结束，确定退出吗？\n（退出后设备会停在 IAP 等待状态，30 秒后自动退出）"):
                return
            self.abort.set()
            time.sleep(0.2)
        self._save_config()
        self.root.destroy()


# ================================================================ 命令行
def _rec_hex(typ, addr, payload):
    body = bytes([len(payload) & 0xFF, (addr >> 8) & 0xFF, addr & 0xFF, typ]) + payload
    chk = (0x100 - (sum(body) & 0xFF)) & 0xFF
    return ":" + body.hex().upper() + "%02X" % chk


def image_to_hex(image, base=APP_ADDR, stride=16):
    """把镜像写成 Intel HEX（自测用；也方便手工核对）。"""
    lines, ext = [], None
    for off in range(0, len(image), stride):
        addr = base + off
        hi = addr >> 16
        if hi != ext:
            lines.append(_rec_hex(0x04, 0, bytes([(hi >> 8) & 0xFF, hi & 0xFF])))
            ext = hi
        lines.append(_rec_hex(0x00, addr & 0xFFFF, image[off:off + stride]))
    lines.append(":00000001FF")
    return "\n".join(lines)


def run_selftest():
    """本地模拟自测：用复刻的 Boot 状态机跑完整流程，验证上位机协议实现。"""
    from iap_hex import hex_notes, hex_to_image
    from iap_protocol import (
        STATUS_IMGCRCERR, STATUS_SEQERR, STATUS_SUCCESS, TYPE_BEGIN, TYPE_DATA, TYPE_END,
        begin_payload, build_frame,
    )
    from iap_sim import LoopTransport, SimDevice

    print("== 本地模拟自测（无需硬件）==")
    quiet = lambda _m: None

    for chunk in (256, 512, 1024):
        raw = os.urandom(120 * 1024 + 3)          # 故意不按 4 字节对齐
        image = pad_image(raw)
        dev = SimDevice(drop_ack=0.02)            # 2% 的 ACK 丢失，顺带验证 SEQERR 处理
        tr = LoopTransport(dev)
        FlashSession(tr, image, chunk=chunk, retries=8, log=quiet).run()
        assert bytes(dev.image[:len(image)]) == image, f"chunk={chunk} 写入数据不一致"
        print(f"  chunk={chunk:4d}  通过：写入 {dev.total} 字节，设备回 ACK {dev.ack_count} 个")

    # 设备主导序号：ACK 的 seq 永远是"设备下一次想要的帧号"
    #   BEGIN 成功 -> seq=0；发 seq=5 会被拒 -> (0, SEQERR)；补发 seq=0 成功 -> (1, 0)
    image = pad_image(os.urandom(6 * 256))
    dev = SimDevice()
    tr = LoopTransport(dev)
    tr.write(build_frame(TYPE_BEGIN, 0, begin_payload(len(image), crc32(image), 256)))
    assert tr.wait_ack(1.0)[:2] == (0, STATUS_SUCCESS), "模拟设备没接受 BEGIN"
    tr.flush()
    tr.write(build_frame(TYPE_DATA, 5, image[5 * 256:6 * 256]))
    got = tr.wait_ack(1.0)
    assert got[:2] == (0, STATUS_SEQERR), f"序号提示应为 (0, {STATUS_SEQERR})，实际 {got}"
    tr.write(build_frame(TYPE_DATA, 0, image[0:256]))
    got = tr.wait_ack(1.0)
    assert got[:2] == (1, STATUS_SUCCESS), f"第 0 帧成功后应回 (1, 0)，实际 {got}"
    print("  序号语义  通过：设备回报期望 seq=0，收下第 0 帧后回报 seq=1")

    # END 时发现漏块：故意跳过第 1 帧就发 END，设备应回 (1, SEQERR)，上位机据此补传
    image = pad_image(os.urandom(3 * 256))
    dev = SimDevice()
    tr = LoopTransport(dev)
    tr.write(build_frame(TYPE_BEGIN, 0, begin_payload(len(image), crc32(image), 256)))
    tr.wait_ack(1.0)
    tr.write(build_frame(TYPE_DATA, 0, image[0:256]))
    assert tr.wait_ack(1.0)[:2] == (1, STATUS_SUCCESS)
    tr.write(build_frame(TYPE_DATA, 2, image[512:768]))          # 跳过第 1 帧
    assert tr.wait_ack(1.0)[:2] == (1, STATUS_SEQERR)
    tr.write(build_frame(TYPE_END, 3, b""))
    got = tr.wait_ack(1.0)
    assert got[:2] == (1, STATUS_SEQERR), f"END 漏块应回 (1, SEQERR)，实际 {got}"
    tr.write(build_frame(TYPE_DATA, 1, image[256:512]))
    assert tr.wait_ack(1.0)[:2] == (2, STATUS_SUCCESS)
    tr.write(build_frame(TYPE_END, 2, b""))
    print("  END 补块  通过：漏一帧时设备要求补第 1 帧，补完即可 END")

    # 5 与 9 的分工：整包 CRC 错（9）必须带证据，且不能被当成"END 帧坏了"去重发
    image = pad_image(os.urandom(4 * 256))
    dev = SimDevice()
    dev.corrupt_flash = True                 # END 之前故意写坏 1 个字节（模拟数据写错）
    tr = LoopTransport(dev)
    try:
        FlashSession(tr, image, chunk=256, retries=2, auto_restart=False, log=quiet).run()
        raise AssertionError("整包 CRC 错本应抛 ImageMismatch")
    except ImageMismatch as e:
        assert e.got == len(image), f"got 应为 {len(image)}，实际 {e.got}"
        assert e.dev_crc != crc32(image), "设备 CRC 不该与镜像相同"
        assert "内容不对" in str(e), f"应判定为内容错而不是缺块：{e}"
        print(f"  整包 CRC  通过：回 IMGCRCERR，got={e.got}/{len(image)}，"
              f"设备 CRC 0x{e.dev_crc:08X} ≠ 镜像 0x{crc32(image):08X}")

    # 自动整包重来：同样写坏一次字节，auto_restart 打开后应自己擦除重传并成功
    dev = SimDevice()
    dev.corrupt_flash = True
    tr = LoopTransport(dev)
    logs = []
    FlashSession(tr, image, chunk=256, retries=3, log=logs.append).run()
    assert bytes(dev.image[:len(image)]) == image, "整包重来后数据不一致"
    assert any("自动整包重来" in m for m in logs), "日志里没有整包重来的提示"
    print("  自动重来  通过：整包错后自动擦除重传一次并成功")

    # 断链测试：所有 ACK 都丢，应当给出明确的失败原因而不是卡死
    dev = SimDevice(drop_ack=1.0)
    tr = LoopTransport(dev)
    try:
        FlashSession(tr, pad_image(b"\x00" * 4096), chunk=256, retries=2,
                     t_data=0.05, t_begin=0.05, stall_window=1.0, log=quiet).run()
        raise AssertionError("断链测试本应失败")
    except TransferError:
        print("  断链测试  通过：ACK 全丢时按预期报错退出")

    # 静默失效测试：对应现场"99.2% 卡死"的那种故障 ——
    # 连接对象一直报 is_connected=True，但写进去的字节一个都到不了设备，
    # 直到 reconnect() 才恢复。要求：3s 内判定、自动重连、按探测帧给的 seq 续传。
    class _DeadLink(LoopTransport):
        """写到一定字节后静默失效（不抛异常、也到不了设备）。"""

        def __init__(self, device, die_after):
            super().__init__(device, quiet)
            self.die_after = die_after
            self.written = 0
            self.dead = False
            self.relinks = 0

        def write(self, data: bytes):
            if self.dead:
                return                        # 写进空气：既不报错也不到设备
            self.written += len(data)
            if self.written > self.die_after:
                self.dead = True
                return
            super().write(data)

        def reconnect(self, timeout=10.0):
            self.relinks += 1
            self.dead = False
            self.die_after = 10 ** 18         # 只坏这一次，重连后链路恢复

    # 静默失效：发到第 40 帧左右链路死掉（is_connected 仍然是 True）
    image = pad_image(os.urandom(256 * 128))          # 128 帧 × 256B
    dev = SimDevice()
    tr = _DeadLink(dev, die_after=256 * 40)
    logs = []
    FlashSession(tr, image, chunk=256, retries=4, t_data=0.15,
                 stall_window=3.0, log=logs.append).run()
    assert bytes(dev.image[:len(image)]) == image, "静默断链后自动续传的数据不一致"
    assert tr.relinks >= 1, "静默断链没有触发自动重连"
    assert any("重连" in m for m in logs), "日志里没有重连记录"
    print(f"  静默断链  通过：第 {256 * 40 // 256} 帧处链路静默失效，"
          f"重连 {tr.relinks} 次后按探测到的 seq 续传完成（{dev.got} 字节）")

    # HEX 往返
    image = pad_image(os.urandom(96 * 1024))
    text = image_to_hex(image)
    back, info = hex_to_image(text)
    assert bytes(back) == image, "HEX 往返后数据不一致"
    print(f"  HEX 往返  通过：{info['records']} 条记录，{info['size']} 字节")

    # 真实工程文件交叉校验（存在才做）
    proj = r"D:\embed_project\01_watch\software\my_project\project\my_project\build\Debug"
    hexp, binp = os.path.join(proj, "my_project.hex"), os.path.join(proj, "my_project.bin")
    if os.path.exists(hexp) and os.path.exists(binp):
        with open(hexp, "r", encoding="utf-8", errors="replace") as f:
            hx, hinfo = hex_to_image(f.read())
        with open(binp, "rb") as f:
            bn = pad_image(f.read())
        ok = pad_image(hx) == bn
        print(f"  真实工程  校验 {'通过' if ok else '不一致'}：HEX {len(hx)} B，bin {len(bn)} B")
        if not ok:
            raise AssertionError("真实 HEX 与 bin 不一致")

    print("== 自测全部通过 ==")


def run_cli(args):
    image, meta = load_firmware(args.bin)
    if meta["kind"] == "hex":
        info = meta["info"]
        print(f"HEX→BIN：{info['records']} 条记录，0x{info['start']:08X}~0x{info['end']:08X}，"
              f"有效范围 {info['size']} 字节")
        for note in meta["notes"]:
            print("  · " + note)
    warns = analyze_image(image)
    print(f"镜像 {meta['raw_len']} B → 对齐 {len(image)} B，CRC32=0x{crc32(image):08X}")
    for w in warns:
        print("⚠ " + w)

    if args.serial:
        tr = SerialTransport(args.serial, args.baud)
    else:
        tr = BleTransport(name_prefix=args.name, address=args.address,
                          uuid=args.uuid, write_size=args.write_size)

    tr.open()
    try:
        if args.trigger:
            request_iap(tr)
        FlashSession(tr, image, chunk=args.chunk, retries=args.retries).run()
    finally:
        tr.close()


def run_gui():
    root = tk.Tk()
    App(root)
    root.mainloop()


def main(argv=None):
    ap = argparse.ArgumentParser(description="OV-Watch IAP 上位机（IAP v1）")
    ap.add_argument("--bin", help="App 固件路径（.bin 或 .hex）")
    ap.add_argument("--ble", action="store_true", help="走 BLE（KT6368 透传）")
    ap.add_argument("--serial", metavar="COMx", help="走串口，例如 COM7")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--name", default=DEFAULT_NAME_PREFIX, help="BLE 设备名前缀")
    ap.add_argument("--address", default=None, help="BLE 设备地址（可选，优先按地址连）")
    ap.add_argument("--uuid", default=DEFAULT_UUID)
    ap.add_argument("--write-size", type=int, default=509, dest="write_size")
    ap.add_argument("--chunk", type=int, default=500,
                    help="分块字节数（4 的倍数，≤1024）。默认 500：9+500=509，正好一个 ATT 包")
    ap.add_argument("--retries", type=int, default=8)
    ap.add_argument("--trigger", action="store_true", help='先发 "OV+IAP" 让 App 进入升级模式')
    ap.add_argument("--selftest", action="store_true", help="本地模拟自测")
    ap.add_argument("--bleinfo", action="store_true",
                    help="只连一次设备并打印它的服务/特征值（配合 --address 或 --name），排查透传 UUID")
    args = ap.parse_args(argv)

    if args.bleinfo:
        dev, dump = inspect_ble(args.address, args.name)
        print(f"设备：{dev.name or '?'} [{dev.address}]")
        print(dump)
        print("\n把上面同时支持 write 与 notify 的那个 UUID 填进界面的“特征值”；"
              "留空或不填时上位机会自动挑。")
        return 0
    if args.selftest:
        run_selftest()
        return 0
    if not args.bin:
        run_gui()
        return 0

    if not os.path.exists(args.bin):
        print(f"文件不存在：{args.bin}")
        return 2
    if args.chunk < 4 or args.chunk > 1024 or args.chunk % 4:
        print("--chunk 必须是 4 的倍数且在 4~1024 之间")
        return 2
    run_cli(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
