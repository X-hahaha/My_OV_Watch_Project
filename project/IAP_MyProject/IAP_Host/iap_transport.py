# -*- coding: utf-8 -*-
"""链路层：把 BLE（KT6368 透传）或串口包装成统一的"写一帧 / 收一条 ACK"接口。

两个要点：
1. 设备端解析器是逐字节流式状态机（iap.c 的 IAP_Run），所以一帧可以拆成多次
   BLE 写或多次串口写，只要顺序不乱，设备照样能拼回来。这一点用来绕开 BLE MTU 限制。
2. 停止等待（stop-and-wait）：发一帧就等一条 ACK。ACK 里的 seq 永远是
   "设备下一次想要的帧号"，所以这里不按 seq 匹配，按到达顺序交给上层即可。
"""

from __future__ import annotations

import asyncio
import collections
import threading
import time

try:
    from bleak import BleakClient, BleakScanner
    BLE_AVAILABLE = True
except Exception:                                   # 没装 bleak 时只禁用 BLE 链路
    BLE_AVAILABLE = False

try:
    import serial
    from serial.tools import list_ports
    SERIAL_AVAILABLE = True
except Exception:
    SERIAL_AVAILABLE = False

from iap_protocol import AckDecoder

# ---- 调试抓包：设置环境变量 IAP_DEBUG_RAW=<文件路径> 即把原始 TX/RX 字节带时间戳落盘 ----
import os as _os
_RAW_PATH = _os.environ.get("IAP_DEBUG_RAW")
_t0 = time.monotonic()

def raw_log(direction, data, note=""):
    if not _RAW_PATH:
        return
    try:
        with open(_RAW_PATH, "a", encoding="utf-8") as f:
            f.write(f"{time.strftime('%H:%M:%S')} +{time.monotonic()-_t0:8.3f}s {direction} "
                    f"{bytes(data).hex(' ')}{('  ' + note) if note else ''}\n")
    except Exception:
        pass

# KT6368 透传模块的透传特征值。两种常见布局：
#   FFF0 服务 / FFF1 特征值（KT6368A-BLE-2.1 实测，FFF1 = WRITE NO RESPONSE + NOTIFY）
#   FFE0 服务 / FFE1 特征值（HM-10 系）
# 填错也不要紧：连接后会自动挑「能写 + 能 notify」的那个，日志会写明换了哪个。
DEFAULT_UUID = "0000fff1-0000-1000-8000-00805f9b34fb"
DEFAULT_NAME_PREFIX = "KT6368"

# 设备侧超时 ACK 用的保留序号（iap.c: send_ack(UINT16_MAX, STATUS_TIMEOUT)）
SEQ_DEVICE_TIMEOUT = 0xFFFF


class TransportError(RuntimeError):
    """链路异常：连接失败、写失败、断线等。"""


# ---------------------------------------------------------------- 公共基类
class TransportBase:
    """提供 ACK 队列；子类负责 open/write/close。

    序号由设备主导：设备回什么 seq，就说明它下一次想要哪一帧，
    因此队列不按 seq 过滤，按到达顺序原样交给上层。
    """

    def __init__(self, log=None):
        self._decoder = AckDecoder()
        self._lock = threading.Lock()
        self._acks = collections.deque()      # [(seq, status, extra)] 按到达顺序
        self._rx = threading.Event()
        self._log_cb = log

    # 日志（可由上层注入，用于把链路层的异常写进界面）
    def _log(self, msg):
        if self._log_cb:
            self._log_cb(msg)

    # 收到字节 -> 解析出 ACK
    def _on_bytes(self, data):
        raw_log("RX", data)
        for seq, st, extra in self._decoder.feed(bytes(data)):
            raw_log("ACK", b"", note=f"seq={seq} status={st} extra={bytes(extra).hex()}")
            with self._lock:
                self._acks.append((seq, st, extra))
            self._rx.set()

    # 发帧前清掉残留的旧应答，避免把上一轮的重传 ACK 当成本轮的
    def flush(self):
        with self._lock:
            self._acks.clear()

    def wait_ack(self, timeout):
        """取走最早到达的一条 ACK，返回 (seq, status, extra)；timeout 内没有就返回 (None, None, b"")。

        seq 的含义是"设备下一次想要的帧号"：ACK 的 seq 等于发送帧的 seq+1 表示
        本帧收下了，等于发送帧的 seq 表示本帧没收下（或设备还没走到这里）。
        extra 是 status 之后附带的字节（目前只有 END 整包校验失败时会带 8 字节）。
        """
        deadline = time.monotonic() + timeout
        while True:
            with self._lock:
                if self._acks:
                    return self._acks.popleft()
            left = deadline - time.monotonic()
            if left <= 0:
                return None, None, b""
            self._rx.wait(min(left, 0.05))
            self._rx.clear()

    # 子类实现
    def open(self):
        raise NotImplementedError

    def write(self, data: bytes):
        raise NotImplementedError

    def close(self):
        pass

    @property
    def is_connected(self) -> bool:
        return False


# ---------------------------------------------------------------- BLE 透传
def _can_write(c):
    return "write" in c.properties or "write-without-response" in c.properties


def _can_notify(c):
    return "notify" in c.properties or "indicate" in c.properties


class BleTransport(TransportBase):
    """基于 bleak 的 BLE 链路（异步库，内部起一个事件循环线程，对外保持同步调用）。

    参数：
        name_prefix  扫描时的设备名前缀（KT6368 模块默认就是 "KT6368"）
        address      已知地址时优先按地址重连（复位重连更可靠）
        uuid         透传特征值（读写、通知同一个）
        write_size   单次 BLE 写的最大字节数，超过就自动分片
                     默认 509 = MTU 512 下的最大 ATT 载荷（512-3）。配合 508 的分块，
                     一帧正好一个 ATT 包：链路层对单个 ATT 包是整包投递的，
                     不会出现"半帧卡住设备状态机"的情况。MTU 较小的机器上会自动降。
    """

    def __init__(self, name_prefix=DEFAULT_NAME_PREFIX, address=None,
                 uuid=DEFAULT_UUID, write_size=509, write_gap=0.012,
                 scan_timeout=5.0, scan_rounds=3, log=None):
        super().__init__(log)
        self.name_prefix = name_prefix or ""
        self.address = address
        self.uuid = uuid
        self.notify_uuid = uuid
        self.write_size = max(20, int(write_size))
        self.write_gap = float(write_gap)
        self.scan_timeout = scan_timeout
        self.scan_rounds = max(1, int(scan_rounds))
        self.loop = None
        self.thread = None
        self.client = None
        self.device = None
        self._resp_mode = None            # None=未探测；True/False=已确认可用的写方式

    # ---------- 事件循环 ----------
    def open(self):
        if not BLE_AVAILABLE:
            raise TransportError("未安装 bleak，无法使用 BLE。请执行：pip install -r requirements.txt")
        self.loop = asyncio.new_event_loop()
        self.thread = threading.Thread(target=self._loop_runner, name="ble-loop", daemon=True)
        self.thread.start()
        self._call(self._connect(), timeout=40)

    def _loop_runner(self):
        asyncio.set_event_loop(self.loop)
        self.loop.run_forever()

    def _call(self, coro, timeout=10):
        fut = asyncio.run_coroutine_threadsafe(coro, self.loop)
        return fut.result(timeout)

    # ---------- 扫描 / 连接 ----------
    async def _find_device(self):
        """多扫几轮再放弃：KT6368 的广播间隔偏长，一轮扫描经常漏掉。

        先按地址精确匹配；没匹配上再按名称前缀兜底（并顺手修正地址）。
        """
        for rnd in range(1, self.scan_rounds + 1):
            pairs = await _discover_pairs(self.scan_timeout)
            self._log(f"扫描第 {rnd}/{self.scan_rounds} 轮：看到 {len(pairs)} 个设备")
            if self.address:
                for dev, _name in pairs:
                    if (dev.address or "").upper() == self.address.upper():
                        self._log(f"按地址找到了 {self.address}")
                        return dev
            for dev, name in pairs:
                if self.name_prefix and name.lower().startswith(self.name_prefix.lower()):
                    if self.address:
                        self._log(f"⚠ 地址 {self.address} 没扫到，但发现同名设备 {name} [{dev.address}]，改用它")
                    self.address = dev.address
                    return dev
            if rnd < self.scan_rounds:
                await asyncio.sleep(0.4)
        return None

    async def _connect(self):
        client = None
        try:
            dev = await self._find_device()
            if dev is None:
                if not self.address:
                    raise TransportError(
                        f"连续 {self.scan_rounds} 轮都没扫到名称以 {self.name_prefix} 开头的设备。\n"
                        "模块可能没上电、被手机连着，或者广播间隔太长（多等几秒再点一次）"
                    )
                self._log(f"扫描里一直没看到 {self.address}，改用地址直连（Windows 对缓存过的设备仍可连）…")
            self.device = dev
            target = dev if dev is not None else self.address
            client = BleakClient(target, disconnected_callback=self._on_disconnect, timeout=12)
            await client.connect()
            self.client = client
            if dev is not None:
                self.address = dev.address
            uuid, notify_uuid = await self._resolve_chars(client)   # 指定的 UUID 不存在时自动挑
            self.uuid = uuid
            self.notify_uuid = notify_uuid
            await client.start_notify(notify_uuid, self._on_notify)
            # 协商好 MTU 后再按 MTU 定单包大小，省掉"发大了失败再二分"的摸索
            try:
                mtu = getattr(client, "mtu_size", None)
                if isinstance(mtu, int) and 23 <= mtu <= 517:
                    self.write_size = max(20, min(self.write_size, mtu - 3))
                    self._log(f"BLE MTU={mtu}，单包按 {self.write_size} 字节发")
            except Exception:
                pass
            # 重连后清掉上一轮的残留字节/ACK，避免串到新会话
            self._decoder.buf.clear()
            with self._lock:
                self._acks.clear()
            self._log(f"BLE 已连接：{(dev.name if dev else '') or '?'} "
                      f"[{self.address}]，写 {uuid} / 通知 {notify_uuid}")
        except Exception as e:
            # 关键：失败要把连接断掉，否则模块被占着不再广播，下一次连扫描都扫不到
            if client is not None:
                try:
                    await client.disconnect()
                except Exception:
                    pass
            self.client = None
            if isinstance(e, TransportError):
                raise
            raise TransportError(self._ble_error_hint(e))

    def _ble_error_hint(self, e):
        msg = str(e)
        if "not found" in msg.lower() or "找不到" in msg:
            return (f"连接失败：{msg}\n"
                    "模块可能正被手机/电脑的蓝牙列表占着（已配对会自动重连），"
                    "或者上一次异常退出没释放连接。给模块断电重启（或按板子复位键）后再试")
        return (f"连接失败：{msg}\n"
                "排查：① 模块是否上电（BLE_EN 是否拉高）；② 是否被手机连着；"
                "③ 蓝牙适配器是否正常（可先跑 --bleinfo 验证）")

    async def _resolve_chars(self, client):
        """确认透传用的特征值：先按界面填的 UUID 找，找不到就自动挑。

        模块型号、固件版本不同，透传 UUID 不一定都是 FFE1；硬编码报
        BleakCharacteristicNotFoundError 基本就是这个原因。有的模块把"写"和
        "通知"拆成两个特征值，所以这里分别找，不要求同一个。
        """
        chars = [c for s in client.services for c in s.characteristics]
        if not chars:                       # Windows 偶尔服务发现慢半拍，等一下再读
            await asyncio.sleep(1.5)
            chars = [c for s in client.services for c in s.characteristics]
        want = (self.uuid or "").lower()
        for c in chars:
            if c.uuid.lower() == want:
                return c.uuid, c.uuid

        both = [c for c in chars if _can_write(c) and _can_notify(c)]
        if both:
            c = both[0]
            self._log(f"⚠ 指定的特征值 {self.uuid} 在设备上不存在，自动改用 {c.uuid}"
                      f"（服务 {c.service_uuid}，同时支持读写与通知）")
            return c.uuid, c.uuid

        writes = [c for c in chars if _can_write(c)]
        notifies = [c for c in chars if _can_notify(c)]
        if writes and notifies:
            self._log(f"⚠ 指定的特征值 {self.uuid} 不存在；该模块把读写与通知拆开了，"
                      f"自动改用 写={writes[0].uuid} / 通知={notifies[0].uuid}")
            return writes[0].uuid, notifies[0].uuid

        raise TransportError(
            "设备上没有可用的透传特征值（需要能写 + 能 notify），无法透传。设备实际提供：\n"
            + describe_services(client)
            + "\n把上面支持 write 与 notify 的 UUID 填进界面的“特征值”再连；"
              "也可以先跑 `python iap_host.py --bleinfo --address <地址>` 看完整服务列表"
        )

    def _on_notify(self, _char, data):
        self._on_bytes(data)

    def _on_disconnect(self, _client):
        self._log("BLE 连接已断开")

    # ---------- 发送 ----------
    def write(self, data: bytes):
        if self.client is None or not self.client.is_connected:
            raise TransportError("BLE 未连接或已断开")
        off = 0
        while off < len(data):
            n = min(self.write_size, len(data) - off)
            self._write_piece(bytes(data[off:off + n]))
            off += n
            # 包间留一点空档：WRITE NO RESPONSE 没有回执，连着猛灌会把模块的
            # 接收缓冲顶穿，丢掉的字节既没 ACK 也不会报错，表现就是"该帧无应答"
            if off < len(data) and self.write_gap > 0:
                time.sleep(self.write_gap)

    def _write_piece(self, chunk: bytes):
        modes = [self._resp_mode] if self._resp_mode is not None else [False, True]
        last_err = None
        for response in modes:
            try:
                self._call(self.client.write_gatt_char(self.uuid, chunk, response=response), 6)
                self._resp_mode = response
                return
            except Exception as e:                 # 换一种写方式再试
                last_err = e
        # 两种写方式都失败：多半是单包超过 MTU，缩小分片后重发
        if len(chunk) > 20:
            new_size = max(20, len(chunk) // 2)
            if new_size < self.write_size:
                self.write_size = new_size
                self._log(f"BLE 单包过大，自动降到 {new_size} 字节")
            mid = len(chunk) // 2
            self._write_piece(chunk[:mid])
            self._write_piece(chunk[mid:])
            return
        raise TransportError(f"BLE 写失败（单包已降到 {len(chunk)} 字节）：{last_err}")

    # ---------- 断线 / 重连（升级前发 OV+IAP 后模块会被断电重启）----------
    def wait_disconnect(self, timeout=6.0) -> bool:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.client is None or not self.client.is_connected:
                return True
            time.sleep(0.1)
        return self.client is None or not self.client.is_connected

    async def _drop_client(self):
        """把现有连接彻底释放掉。模块是单中心设备，旧连接不放开会挡住新连接。"""
        c = self.client
        self.client = None
        if c is None:
            return
        try:
            await c.disconnect()
        except Exception:
            pass

    def reconnect(self, timeout=25.0):
        """重连：先释放旧连接，再按地址找，找不到再按名称前缀扫描。"""
        deadline = time.monotonic() + timeout
        last_err = None
        try:
            self._call(self._drop_client(), timeout=8)
        except Exception:
            pass
        while time.monotonic() < deadline:
            try:
                self._call(self._connect(), timeout=15)
                return
            except Exception as e:
                last_err = e
                time.sleep(0.6)
        raise TransportError(f"设备复位后 BLE 重连失败：{last_err}")

    def close(self):
        try:
            if self.client is not None and self.client.is_connected:
                fut = asyncio.run_coroutine_threadsafe(self.client.disconnect(), self.loop)
                fut.result(5)
        except Exception:
            pass
        try:
            if self.loop is not None:
                self.loop.call_soon_threadsafe(self.loop.stop)
        except Exception:
            pass

    @property
    def is_connected(self):
        return self.client is not None and self.client.is_connected


# ---------------------------------------------------------------- 串口
class SerialTransport(TransportBase):
    """USB-TTL 直接接 PA9/PA10（旁路 BLE 模块时使用），或调试时用串口抓包。"""

    def __init__(self, port, baud=115200, log=None):
        super().__init__(log)
        self.port = port
        self.baud = int(baud)
        self.ser = None
        self._running = False
        self._reader = None

    def open(self):
        if not SERIAL_AVAILABLE:
            raise TransportError("未安装 pyserial。请执行：pip install -r requirements.txt")
        try:
            self.ser = serial.Serial(self.port, self.baud, timeout=0.05)
        except Exception as e:
            raise TransportError(f"打开串口 {self.port} 失败：{e}")
        self._running = True
        self._reader = threading.Thread(target=self._read_loop, name="serial-rx", daemon=True)
        self._reader.start()
        self._log(f"串口已打开：{self.port} @ {self.baud}bps")

    def _read_loop(self):
        while self._running:
            try:
                n = self.ser.in_waiting
                data = self.ser.read(n if n else 1)
            except Exception:
                break
            if data:
                self._on_bytes(data)

    def write(self, data: bytes):
        if self.ser is None or not self.ser.is_open:
            raise TransportError("串口未打开")
        try:
            self.ser.write(data)
        except Exception as e:
            raise TransportError(f"串口写失败：{e}")

    def close(self):
        self._running = False
        try:
            if self.ser is not None and self.ser.is_open:
                self.ser.close()
        except Exception:
            pass

    def reconnect(self, timeout=10.0):
        """串口断开（比如 USB-TTL 被拔/模块没电）后就地重开端口。"""
        self.close()
        time.sleep(0.4)
        self.open()

    @property
    def is_connected(self):
        return self.ser is not None and self.ser.is_open


# ---------------------------------------------------------------- 枚举辅助
async def _discover_pairs(timeout):
    """扫描一次，返回 [(BLEDevice, 显示名)]。

    bleak 3.x 支持 return_adv=True，此时设备名可能只在广播数据里，
    需要从 adv.local_name 兜底，否则会显示成 "?"。
    """
    try:
        res = await BleakScanner.discover(timeout=timeout, return_adv=True)
    except TypeError:                                  # 老版本 bleak 不认这个参数
        res = await BleakScanner.discover(timeout=timeout)

    pairs = []
    if isinstance(res, dict):                          # bleak >= 0.19 且 return_adv=True
        for dev, adv in res.values():
            local = getattr(adv, "local_name", None) if adv is not None else None
            pairs.append((dev, dev.name or local or "?"))
    else:
        for dev in res:
            pairs.append((dev, dev.name or "?"))
    return pairs


def describe_services(client):
    """把设备上报的服务/特征值整理成文本（报错和体检都靠它）。"""
    lines = []
    for s in client.services:
        lines.append(f"  service {s.uuid}")
        for c in s.characteristics:
            lines.append(f"    char {c.uuid}  [{', '.join(c.properties)}]")
    return "\n".join(lines) if lines else "  （设备没有报告任何服务：可能刚连上还没完成服务发现，重试一次）"


def inspect_ble(address=None, name_prefix=DEFAULT_NAME_PREFIX, timeout=6.0, rounds=3):
    """连一次目标设备并把服务/特征值全打出来，用来排查透传 UUID 不对的问题。

    扫描找不到时（模块已配对/已被系统连着就不再广播），直接用地址连。
    """
    if not BLE_AVAILABLE:
        raise TransportError("未安装 bleak，无法扫描 BLE")

    async def _run():
        dev = None
        for rnd in range(1, rounds + 1):
            pairs = await _discover_pairs(timeout)
            print(f"  扫描第 {rnd}/{rounds} 轮：{len(pairs)} 个设备")
            if address:
                for d, _n in pairs:
                    if (d.address or "").upper() == address.upper():
                        dev = d
                        break
            else:
                for d, n in pairs:
                    if n.lower().startswith(name_prefix.lower()):
                        dev = d
                        break
            if dev is not None:
                break

        target = dev if dev is not None else address
        if target is None:
            raise TransportError(f"没扫描到名称以 {name_prefix} 开头的设备")

        print(f"  连接 {'扫描到的设备' if dev else '地址直连'} {address or (dev.address if dev else '')} …")
        client = BleakClient(target, timeout=15)
        try:
            await client.connect()
        except Exception as e:
            raise TransportError(
                f"连不上（{e}）。模块可能正被手机/电脑占用，或已断电。"
                "把它断电重启（或按板子复位键），确认手机蓝牙列表能搜到后再试"
            )
        try:
            return (dev or target), describe_services(client)
        finally:
            try:
                await client.disconnect()
            except Exception:
                pass

    return asyncio.run(_run())


def scan_ble_devices(timeout=5.0):
    """返回 [(name, address)]，供界面下拉框使用。"""
    if not BLE_AVAILABLE:
        raise TransportError("未安装 bleak，无法扫描 BLE")

    async def _run():
        pairs = await _discover_pairs(timeout)
        return [(name, dev.address) for dev, name in pairs]

    return asyncio.run(_run())


def list_serial_ports():
    """返回 ['COM7 - USB-SERIAL CH340', ...]，供界面下拉框使用。"""
    if not SERIAL_AVAILABLE:
        return []
    return [f"{p.device} - {p.description}" for p in list_ports.comports()]
