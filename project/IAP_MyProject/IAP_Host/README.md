# OV-Watch IAP 上位机

针对 Boot 工程 `D:\embed_project\01_watch\software\my_project\project\IAP_MyProject` 写的 PC 端升级工具，
协议就是 `BOOT/iap.c` 里的 **IAP v1**（停止等待 + 分块 + ACK/重传 + CRC32 整包校验）。

图形界面用 Python + tkinter，链路支持两种：

- **BLE 透传**：通过板载 KT6368 模块（透传特征值 `0000fff1-0000-1000-8000-00805f9b34fb`，服务 `fff0`），和板子的 USART1 是同一路
- **串口**：USB-TTL 直接接 PA9/PA10（绕过 BLE 模块时用，或用来并线抓包）

---

## 1. 目录结构

| 文件 | 作用 |
| --- | --- |
| `iap_host.py` | 主程序：图形界面 + 命令行入口 |
| `iap_protocol.py` | 协议层：组帧、CRC16/CRC32、ACK 解析、镜像体检 |
| `iap_transport.py` | 链路层：BLE（bleak）/ 串口（pyserial）统一成"写一帧、等一个 ACK" |
| `iap_engine.py` | 升级流程：BEGIN → DATA 循环 → END，含重传与序号重对齐 |
| `iap_hex.py` | Intel HEX → App 区 bin（丢弃 Boot 区、补空洞、校验记录） |
| `iap_sim.py` | Boot 端状态机的 PC 复刻，用于无硬件自测 |
| `启动上位机.bat` | 双击启动（自动切到脚本目录、检查 Python） |
| `iap_host_config.json` | 运行后自动生成的参数记忆文件 |

---

## 2. 运行

**固件格式**：`.bin` 和 `.hex` 都能直接选，HEX 会在本地转成 bin 再发（只取 0x0800C000 之后的部分）。

**图形界面**

```
双击 启动上位机.bat
或  python iap_host.py
```

**命令行**

```bat
python iap_host.py --bin app.bin --ble --name KT6368 --trigger
python iap_host.py --bin app.hex --serial COM7 --trigger
```

**无硬件自测**（验证协议实现，不连设备）

```bat
python iap_host.py --selftest
```

### HEX 转换规则（`iap_hex.py`）

- 支持记录类型 00/01/02/04，03/05 起始地址记录忽略；每行都做校验和检查，坏行直接报错
- 只取落在 `0x0800C000` 之后的数据：如果 hex 是"整个 FLASH 一起导出"（含 Boot 区），Boot 部分丢弃并提示丢弃了多少字节
- 记录之间的空洞按 **0x00** 补（objcopy 生成 bin 的习惯），所以转换结果和你工程 `build/` 里的 bin 逐字节一致
- 超过 `0x08080000` 直接报错；结果仍会走一遍向量表检查（SP/PC）

实测：`Debug\my_project.hex` 转出来和 `Debug\my_project.bin` 完全一致（446024 B，CRC32=0x8FB8A9B7）。

依赖（只装需要的就行）：`pip install -r requirements.txt`（`bleak` + `pyserial`）。
本机已用 Python 3.14 + bleak 3.1 + pyserial 3.5 验证过自测与 BLE 扫描。

---

## 3. 升级流程（与固件逐步对应）

1. **进入 IAP**
   - 上位机发 ASCII `OV+IAP` → App 的 `MessageSendTask.c::iap_func()`
   - App 擦 Sector2、写 `meta{magic="OVIA", boot_req=1}`、`NVIC_SystemReset()`
   - 复位后 `main.c` 判断 `boot_req==1` → `IAP_Mode()` → `IAP_Run()`，屏幕显示 `IAP wait begin`
   - 因为 KT6368 由 `BLE_EN` 引脚供电，复位瞬间模块断电，**BLE 一定掉线**，上位机自动等待重连
   - 如果设备已经在 Boot（或按 Key1 从 `Firmware Error!` 界面进入），这个命令发过去也没影响，上位机会在 6 秒后继续

2. **BEGIN（擦除）**
   - 帧：`total u32 | crc32 u32 | chunk u16`
   - 设备校验参数 → `HAL_FLASH_Unlock()` → 擦 Sector3~7（约 3~8 秒）→ 回 ACK
   - 这时还没开始传数据，超时给到 20 秒（默认）

3. **DATA（逐块传输）**
   - 每帧 `chunk` 字节原始数据，**长度必须是 4 的倍数**（设备按字 `HAL_FLASH_Program` 写入）
   - 序号由设备给：每收到一条 ACK，ACK 里的 seq 就是"设备下一次想要的帧号"，
     上位机直接拿它当下一帧的 seq 发出去（正常情况就是 +1）
   - 超时/帧 CRC 错 → 重发同一帧；重传上限默认 8 次，单帧超时 1.5 s
   - 设备回 SEQERR 时带的 seq 同样是它想要的帧号，上位机按它重新对齐（见第 4 节）

4. **END（校验）**
   - 设备对整片 App 区重新算 `crc32(0x0800C000, total)`，与 BEGIN 里的 CRC32 比对
   - 一致 → `meta_update()` 写 `app_len/app_crc` → `HAL_FLASH_Lock()` → 回 ACK → `Boot_JumpToApp()`
   - 不一致 → 回 `IMGCRCERR(9)`，并在 ACK 里带回 `got`（实际写入字节数）和 `crc32`（设备算出的值）。
     这时**重发 END 不可能成功**（设备每次读的都是同一片错数据），上位机不会重试 END，
     而是自动整包重来一次（重新 BEGIN 擦除 + 全量重传）；再失败才报错退出
   - 上位机看到 SUCCESS 就是升级成功，设备已经进新 App

---

## 4. 协议速查

```
0xAA 0x55 | type u8 | seq u16 | len u16 | payload[len] | crc16 u16      （全部小端）
crc16 = CRC-16/CCITT-FALSE（init 0xFFFF, poly 0x1021），范围 type..payload
```

| type | 方向 | payload |
| --- | --- | --- |
| 0x01 BEGIN | 上位机→设备 | `total u32, crc32 u32, chunk u16`（len=10） |
| 0x02 DATA | 上位机→设备 | 固件字节，4 字节对齐 |
| 0x03 END | 上位机→设备 | 空 |
| 0x81 ACK | 设备→上位机 | `status u16`，整包校验失败时再跟 `got u32, crc32 u32`（len=10） |

| status | 名称 | 含义 |
| --- | --- | --- |
| 0 | SUCCESS | 成功 |
| 1 | CHUNKERR | BEGIN 参数非法（chunk 0 或 >1024，总长非法） |
| 2 | SEQERR | 序号不匹配；ACK 带回的 seq 就是设备想要的那一帧 |
| 3 | LENERR | 帧长非 4 倍数，或超出声明总长 |
| 4 | PROGRAMERR | Flash 写入失败 |
| 5 | FRAMECRC | 帧 CRC16 不匹配（这一帧在链路上被改坏，设备没处理），ACK 回显该帧 seq |
| 6 | FRAMETYPEERR | 设备不认识该帧 / 不在升级状态 |
| 7 | ERASEERR | 擦除失败 |
| 8 | TIMEOUT | 设备 30 秒没收到数据，已退出升级循环（seq 固定 0xFFFF） |
| 9 | IMGCRCERR | END 帧是好的，但设备读回的 Flash 内容 CRC32 不对（数据写错了），ACK 附带 got/crc32 |

约束（来自 `iap.c` / `boot.h`）：

- `chunk ∈ [4, 1024]` 且为 4 的倍数；镜像末尾补 `0xFF` 到 4 字节整数倍
- `total ≤ 0x74000`（464 KB），即 `0x0800C000 ~ 0x08080000`
- `META_ADDR = 0x08008000`（Sector2），`BOOT_MAGIC = 0x4F564941`
- App 工程链接脚本 `linker/STM32F411CEU6_APP.ld`：`FLASH ORIGIN = 0x0800C000, LENGTH = 0x74000`

### 序号语义：设备主导（对应 `iap.c::handle_frame()`）

设备不去猜上位机想干什么，它只在 ACK 里说一件事：**我下一次想要第几帧**。

| 场景 | 设备回的 ACK |
| --- | --- |
| BEGIN 成功（擦除完成） | `seq = 0`，SUCCESS |
| DATA 第 n 帧写成功 | `seq = n + 1`，SUCCESS |
| DATA 序号不是它要的 | `seq = expect_seq`，SEQERR（这一帧什么都不做） |
| END 序号不是它要的 | `seq = expect_seq`，SEQERR（让上位机回去补块） |
| END 整包 CRC32 通过 | `seq = expect_seq`，SUCCESS → 跳 App |
| END 帧自己传坏 | `seq = 收到帧的 seq`，FRAMECRC（重发 END 即可） |
| END 整包 CRC32 不通过 | `seq = expect_seq`，IMGCRCERR + `got/crc32`（重发 END 无意义，整包重来） |
| 连续 30 秒没数据（`IAP_IDLE_TIMEOUT_MS`） | `seq = 0xFFFF`，TIMEOUT，设备退出 IAP 循环 |

上位机因此不再自己数帧：发完一帧，把 ACK 的 seq 当成下一次要发的帧号。

- ACK 的 seq = 本帧 seq + 1 → 本帧确实写进 Flash 了，继续
- ACK 的 seq = 本帧 seq → 没前进（重复的旧应答或掉包），重发本帧
- ACK 的 seq > 本帧 seq + 1 → 中间那些块设备早就收下了（例如 ACK 丢过一次），直接跟上
- ACK 的 seq < 本帧 seq → 设备还缺前面的块，退回去补传（镜像全在内存里，重发不花额外时间）

对应实现：`iap_transport.py::wait_ack(timeout)` 按到达顺序取 ACK，不做 seq 过滤；
`iap_engine.py` 的 `_data()` / `_end()` 直接用 `ack_seq` 覆盖 `seq`。
END 时若设备说"还差第 k 帧"，`run()` 会退回 DATA 阶段补完再重发 END。

### 两种 CRC 错必须分开处理

`iap.c` 里有两个"CRC 失败"，语义完全不同，所以用了两个状态码：

| 状态码 | 谁报的 | 含义 | 上位机怎么处理 |
| --- | --- | --- | --- |
| 5 FRAMECRC | `IAP_Run()` 解析层 | 这一帧的 CRC16 没对上，帧被链路改坏，`handle_frame()` 没执行 | 原帧重发（不看 ACK 里的 seq） |
| 9 IMGCRCERR | `handle_frame()` END 分支 | 帧是好的，设备读回 Flash 算出的 CRC32 与 BEGIN 声明不符 | 不重发 END，报"数据写错"并自动整包重来一次 |

9 的 ACK 会多带 8 字节证据：`got u32`（设备实际写进去的字节数）、`crc32 u32`（设备自己算的）。上位机据此区分：

- `got != total` → 有块没写进 Flash（少了 `total - got` 字节）
- `got == total` 但 CRC 不同 → 字节数对、内容错（写错了数据）

在这两种情况下重发 END 都是白费力气：设备读的永远是同一片 Flash，算出的永远是同一个错 CRC。

改动前的老固件（`min(seq, expect_seq)` 版本）与本版**不兼容**：老固件成功时回的是"上位机发的 seq"，
新上位机会把它当成"没前进"而重发。刷 Boot 时必须两侧成对更新。

---

## 5. 参数怎么定

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| 分块大小 | 500 | 一帧 = `9 + 分块` 字节，500 时正好 509 = MTU 512 下的最大 ATT 载荷，**一帧一个 BLE 包**。见 5.1 |
| 重传次数 | 8 | 单帧重传上限，超过就判定链路断了 |
| BEGIN 超时 | 20 s | 要覆盖擦 5 个扇区的时间 |
| DATA 超时 | 1.5 s | 单帧往返时间；与重传次数相乘必须 < 25 s（见下） |
| END 超时 | 3 s | 设备要算 464KB 的 CRC32 再写元数据（实测几十毫秒），8 × 3 s 仍在 30 s 内 |
| 单帧卡死判定 | 3 s | 3 s 内既无 ACK、探测帧也无声 → 立即重连并续传。见 5.2 |
| BLE 单包 | 509 B | = MTU − 3，连上后按实际 MTU 自动下调；单包过大还会自动二分重发 |
| 整包失败自动重来 | 1 次 | END 回 IMGCRCERR 时自动擦除并全量重传一遍（`FlashSession(auto_restart=False)` 可关） |

### 5.1 为什么分块是 500 而不是 512/1024

一帧的字节数 = `2(同步) + 1(type) + 2(seq) + 2(len) + 分块 + 2(CRC) = 9 + 分块`。
MTU 协商到 512 后一个 ATT 写最多 509 字节，所以**分块≤500 才能保证一帧一个 ATT 包**。

这不是抠字节，是有实际后果的：链路层对单个 ATT 包是整包投递的（要么整包到、要么整包不到），
但一旦一帧被拆成几个包，**尾包丢了就会留下"半帧"**——设备的接收状态机按帧头里的 `len` 收字节，
会卡在 `S_PAYLOAD` 里，把后面所有字节（包括探测帧）都当成这一帧的载荷吃掉，从此不再回任何 ACK，
而且它自己不报错、串口也不报 ORE，看起来就是"设备活着但没反应"。分块=500 从根上避免这件事。

超过 500 也行（256/512/1024 都还能选），但那就回到"一帧多包"，上面那种半帧风险重新出现。

### 5.2 单帧 3 秒判定 + 自动重连续传

实测这条 BLE 链路出现过"静默失效"：连接对象一直报 `is_connected = True`，
但 `write-without-response` 写进去的字节一个都到不了设备，只有断开的那一刻才把积压吐出来。
这种状态靠"连接状态"是查不出来的，唯一可靠的证据是**探测帧也没有应答**。

所以现在的处理顺序是：

1. 单帧无应答且 `is_connected == False` → 立刻重连，重连后发探测帧取回设备的 `seq` 续传
2. 连续 2 次无应答 → 发探测帧；探测也没人应答 → 判定写方向已死，**立即重连**再探一次
3. 从第一次无应答算起超过 3 s 仍不通 → 才判定失败（此时设备还有约 27 s 才自己退出 IAP）

关键点：重连后不重新 BEGIN（那会擦掉已写入的 445KB），而是用探测帧问出设备"当前要第几帧"，
从那一帧接着传。所以中途断一次只损失几秒。

**一条必须遵守的硬约束**：`重传次数 × DATA 超时` 要明显小于设备侧的 `IAP_IDLE_TIMEOUT_MS`（30 s）。
默认 8 × 1.5 s = 12 s，留了一倍余量。把 DATA 超时调大到 5 s、重传还留 8 次，最坏窗口就是 40 s，
一旦连续丢帧，上位机还在重传，设备早已退出 IAP 循环，最后只能收到一条 `TIMEOUT(8)`——
这不是链路问题，是两侧参数没配平。界面里超过 25 s 会直接拦下来。

---

## 6. 常见问题

**扫描不到 KT6368**
- 模块一次只允许一个中心设备连接，先断开手机上的连接/APP
- 设备名可能读不到（Windows 广播里没带名字），下拉框里会显示 `? [地址]`，按地址选即可
- 换用"串口"方式排除 BLE 因素

**连上报 `Characteristic 0000ffe1-... was not found!`**
- 说明你填的特征值那块板子上没有。按顺序排查：
  1. **UUID 型号对不上**（最常见）：KT6368 有两套常见布局
     - `fff0` 服务 / `fff1` 特征值（WRITE NO RESPONSE + NOTIFY）← **KT6368A-BLE-2.1 实测是这套**
     - `ffe0` 服务 / `ffe1` 特征值（HM-10 系）
     界面填 `0000fff1-0000-1000-8000-00805f9b34fb`，或者**直接留空**让它自动挑
  2. **连错设备**：Windows 广播常常读不到名字，一堆 `? [地址]` 里很容易选错。
     跑 `python iap_host.py --bleinfo --address <地址>` 就能看清楚它到底有哪些服务
  3. **模块没有透传服务**：模块还没配置成透传，或正被手机占着
- `--bleinfo` 只连接、打印 service/characteristic，然后断开，不动 Flash，安全

**连上但 BEGIN 一直超时**
- 设备没在 IAP 模式：检查屏幕是否显示 `IAP wait begin`；没有就按 Key1，或勾上"自动进入升级"
- 模块波特率不是 115200（Boot 侧 USART1 固定 115200 8N1）

**传输特别慢**
- BLE 每包都在等 ACK，吞吐取决于模块；把分块加到 1024 通常能快一倍
- 串口方式下若误接成 9600，会慢到无法接受

**进度到 100% 之后反而报 `TIMEOUT(8)`**
- 这不是"没传完"，是**收尾时设备已经走人**。典型现场：末尾几帧连续"无应答"，上位机重传若干次，
设备那边 30 s 内没等到任何字节，自己退出 IAP 循环，随后的 END 发到一个不再解析帧的 Boot 上
- 见上一节的硬约束：`重传次数 × DATA 超时` 必须 < 25 s
- 若确认参数没问题还出现，说明链路在成片丢包（WRITE NO RESPONSE 没有回执，丢了也不报错）。
  处理：把分块降到 256、缩短距离、改用串口链路
- 这条一旦出现，本次传输的数据作废，必须重新按键进 IAP、重新 BEGIN（设备会重擦 Sector3~7）

**某一帧反复「无应答」，一直重发也过不去**
- 上位机现在会在连续 2 次无应答后自动发一条**探测帧**（DATA + seq=0 + 空载荷）。
设备对它的处理是先比序号，不写 Flash，所以绝对安全；它有三种结果，直接指向不同病因：
  - 日志 `ⓘ 探测有应答：设备还在，它当前要 seq=N`，且 `N = 本帧seq + 1`
    → **数据其实早写进去了，只是那条 ACK 丢了**。上位机会直接前进，不用重传
  - 日志 `ⓘ 探测有应答：设备还在，它当前要 seq=N`，且 `N = 本帧seq`
    → 设备在等着，但这一帧的字节没送到（写方向丢包），继续重发是对的
  - 日志 `ⓘ 探测帧也没有应答` → 判定写方向已死，**立刻重连**，重连后再探一次：
    - 探测有应答 → 直接按设备报的 `seq` 续传，不重新 BEGIN（已写入的块不会丢）
    - 重连后还是没应答 → 才判定失败
- 探测帧同时是保活包：它能让设备的 30 秒空闲计时不断被重置，所以只要有应答，
就不存在"重试还没完设备先走了"
- 从第一次无应答算起 **3 s 仍不通**才判定失败；典型成功日志是
`⟳ 探测帧同样无应答，判定写方向已死 → 立即重连` → `✓ 已重连…` → `ⓘ 探测有应答…` → 继续传

**改过默认参数，界面里却没生效**
- 界面会把参数存进同目录的 `iap_host_config.json`，下次启动覆盖回来。
现在配置带版本号（`cfg_ver`），版本不匹配时**旧的调参项（分块/重传/超时/UUID/单包）会被丢弃**，
启动日志会写一句"配置已更新"。想强制回到默认值，直接删掉这个 json 也行

**END 阶段校验失败**
- 看日志报的是哪个状态码：
  - `FRAMECRC(5)` → END 帧在链路上被改坏，上位机会自动重发这一帧，通常自己就好了；反复出现说明链路太差
  - `IMGCRCERR(9)` → 数据写错了，日志会写清"设备只写进 X/Y 字节"或"写满但内容不对 + 两个 CRC 值"。
    上位机会自动整包重来一次；如果重来后还失败，多半是镜像本身被改过（重新导出 bin/hex 再试）

**中途点了停止**
- 设备停在 IAP 等待状态，30 秒收不到数据会自己退出（回到 Boot 的失败界面），重新按键进 IAP 再升级即可

---

## 7. 已知限制

- 只写 **App 区**（Sector3~7），Boot 和 META 区不动；Boot 自身只能用 ST-Link 烧
- 传输前会把镜像尾部补 `0x00` 到分块大小的整数倍（默认 500 时：446,024 B 补 476 B 成 446,500 B，
  共 893 帧）。补进去的字节写在已擦除区，App 运行不受影响（Boot 的 `App_Valid` 按 meta 里的长度校验，长度同源）
- 固件支持 **.bin 和 .hex**（HEX 在本地转换，只取 App 区）。选错成 Boot 的固件时，界面会用红色提示"复位向量不在 App 区"
- **中途断线可以自动续传**（重连后发探测帧问出设备当前要的 `seq`，从那一帧接着传）；
  但**手动停止/设备超时退出后不能续**：设备已退出 IAP 循环，重新进 IAP 只能从 BEGIN 全擦
- 如果之后改了 `iap.c` 的帧格式/状态码，`iap_protocol.py` 和 `iap_sim.py` 要一起改
- 序号语义是"设备主导"，**Boot 与上位机必须成对更新**：新 Boot 配新上位机，
  只刷一边（比如只刷 Boot 不换上位机）会卡在"应答不前进"或者序号错，传输走不下去

---

## 8. 想改哪里

| 需求 | 改哪 |
| --- | --- |
| 换透传 UUID / 特征值 | 界面里直接改，或 `iap_transport.py::DEFAULT_UUID` |
| 换模块名（不是 KT6368） | 界面"名称前缀"，或 `DEFAULT_NAME_PREFIX` |
| 改默认分块/超时 | 界面里改一次，自动存到 `iap_host_config.json` |
| 改协议常量 | `iap_protocol.py` 顶部（与 `iap.h` 一一对应） |
| 只保留命令行版本 | 删掉 `iap_host.py` 里的 GUI 部分，保留 `run_cli()` |

