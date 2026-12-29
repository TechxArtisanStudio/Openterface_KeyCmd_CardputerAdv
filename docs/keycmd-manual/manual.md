**KeyCmd** 是跑在 **M5Stack Cardputer-Adv** 上的固件应用：Cardputer 通过蓝牙（BLE）控制 **Openterface KeyMod**，把 Cardputer 变成一台便携的 KVM 控制端——键盘鼠标直通被控主机，还能跑宏、开 SSH 终端、连 WiFi 调用大模型（LLM）自动规划并执行操作，支持语音输入。

![KeyCmd 主界面：HID 透传](/media/2026/12/cardputer-keycmd-launcher.webp)

*图 0：KeyCmd 主界面（实机截屏）。顶部是状态栏，中间大字 HID PASSTHROUGH 表示按键会直接发给被控主机。*

本文按“从零到用起来”的顺序写：**先装固件（第 2 节，手把手）→ 连 KeyMod → 认识页面 → 打字和鼠标 → 宏 / 状态 / SSH / AI 与语音 → 升级与排查**。每一步都配了图：标着**实机截图**的是真机画面（截屏里个人 SSID、内网地址已打码），标着**示意图**的是按真机界面和串口输出重绘的流程图，方便对照。

---

## 1. 硬件准备

### 1.1 三件硬件怎么连

![整体连接：Cardputer-Adv、KeyMod 与被控主机](/media/2026/12/keycmd-manual-01-hardware.webp)

*图 1-1：整体连接示意。Cardputer-Adv 通过 BLE 连 KeyMod；KeyMod 插在被控主机的 USB 口上，对主机来说它就是一副 USB 键鼠（也提供 BLE-Eth 隧道供 SSH 使用）。*

| 设备 | 作用 | 说明 |
| --- | --- | --- |
| M5Stack Cardputer-Adv | 控制端 | ESP32-S3，带屏幕、键盘、陀螺仪、麦克风、microSD 卡槽；运行 KeyCmd 固件 |
| Openterface KeyMod | 桥接器 | 插在被控主机 USB 口上；SSH 功能要求 KeyMod 固件支持 BLE-Eth 隧道（新版固件已支持） |
| 被控主机 | 被控制的电脑 | Windows / Linux / macOS 都可以做键盘鼠标目标；SSH 目标需要开着 sshd |
| 电脑（安装时用） | 烧录 / 可选的 USB 桥 | 一根 **USB-C 数据线**连到 Cardputer；安装固件和 USB 桥接 LLM/STT 时用 |

**动手前对照一遍**：① Cardputer-Adv 有电、能开机；② KeyMod 能插到被控主机 USB 口上；③ 有一根能传数据的 USB-C 线；④ 电脑上装好 Python 3。

### 1.2 按键名词：先认识这 8 个键

![按键位置速查](/media/2026/12/keycmd-manual-02-keys.webp)

*图 1-2：Cardputer-Adv 常用按键与 Fn 层方向键。组合键都是“先按住前面的修饰键，再按最后的键”。*

- `Fn`：功能键。`Fn+Tab` 在 **菜单 ↔ HID 透传**之间切换；方向键在 Fn 层：`Fn+;` 左、`Fn+,` 下、`Fn+.` 右、`Fn+/` 上。
- `Opt`：Option 键。SSH 终端里当滚动修饰键；鼠标层里相当于鼠标右键。
- `Esc`：键盘最上排的反引号键（` 键），文中写作 `Fn+Esc` 时表示按住 Fn 再按它，用来取消 / 关闭 / 返回。
- `Ctrl`：鼠标模式下 = 左键；`Fn+Ctrl` 按住 = 临时鼠标层。
- `G0`：机身侧面的按键，用来开/关鼠标模式；快速双击让指针归中。
- `Tab`、`Enter`、`Backspace`（键盘上标着 Del）：常规用法；编辑文本时 `Backspace` 删除字符。

### 1.3 主界面与顶部状态栏

![主界面与顶部状态栏标注](/media/2026/12/keycmd-manual-03-statusbar.webp)

*图 1-3：主界面标注图（实机截屏）。编号 1-6 对应图中说明。*

| 位置 | 显示 | 含义 |
| --- | --- | --- |
| ① 左上 | `KM -55dB` + 绿点 | KeyMod 连接状态与信号强度；未连上时显示 `Scanning`、`Connecting`、`Pairing` 等；绿点 = 链路就绪 |
| ② 顶部 | `USB:ON  FW6` | KeyMod 上报的被控主机 USB 状态和 KeyMod 固件版本 |
| ③ 右上 | `100%` | Cardputer 电量，低于 20% 会变红；旁边绿点表示连接就绪 |
| ④ 中央 | `HID PASSTHROUGH` | 当前页面标题：HID 透传（按键会发给被控主机） |
| ⑤ 标题下 | `TX idle` | 键盘发送状态（空闲 / 正在发送） |
| ⑥ 底部 | 提示条 | 当前页面的快捷操作提示，例如 `Fn+Tab: menu` |

---

## 2. 安装固件（手把手）

这一节每一步都给出**要输入的命令**、**应该看到的画面**和**失败时怎么办**。安装只做一次，之后升级见第 10 节。

> **2026-12-29 更新（已实机验证）**：装 KeyCmd **不需要**再魔改 M5Launcher。官方 M5Launcher 3.1.0 的 `app0`（1.31 MB）只装 Launcher 自己，安装的 App 由 Launcher 在空闲区自动新建 OTA 槽；实测 KeyCmd 被装到 `0x170000`（1.86 MB），装完还剩 4.75 MB 可放其他 App，WiFi / LLM / SSH / 蓝牙配对全部保留。本文方式 A 已改写为官方 Launcher 路线；之前那套自编 4 MB 单槽混合镜像降为可选方案（见 2.2 末尾）。

### 2.0 先选路线：带 M5Launcher 还是独立运行

![两条安装路线对比](/media/2026/12/keycmd-manual-04-install-choose-official.webp)

*图 2-1：两条安装路线。想保留 M5Launcher 菜单、和其他 Cardputer App 共存，选方式 A（官方 M5Launcher 3.1.0）；只跑 KeyCmd、图省事，选方式 B。*

| | 方式 A：带 M5Launcher（推荐） | 方式 B：独立运行 |
| --- | --- | --- |
| 适合谁 | 想从 Launcher 菜单启动 KeyCmd，或还要装别的 App | 这台机器只跑 KeyCmd |
| 第一步烧什么 | 官方 `Launcher-m5stack-cardputer.bin`（3.1.0）到 `0x0` | `dist/keycmd.bin`（7 MB factory 合并镜像）到 `0x0` |
| 第二步 | 用 `lc_upload.py` 把 `dist/keycmd-app.bin` 装进 Launcher 自动建的 `keycmd` 槽（`0x170000`）；也可以用 Launcher 的 WUI 网页或 SD 卡安装 | 没有第二步，重启即用 |
| 开机行为 | 上电出现 Launcher 启动画面 5 秒：按键进菜单，不按自动进 KeyCmd | 上电直接进 KeyCmd |
| 升级方式 | 重新上电后 `lc_upload.py --mode overwrite`（同一个槽原位替换） | 重新把合并镜像烧到 `0x0` |
| 占用空间 | Launcher 1.31 MB + KeyCmd 槽 1.86 MB（对齐后 1.9 MB），剩余约 4.75 MB | 独占 7 MB `factory` 分区 |

![两种分区布局对比](/media/2026/12/keycmd-manual-08-partitions-official.webp)

*图 2-2：两种布局的闪存在 8 MB 内怎么分。两种布局的 `nvs` 都在 `0x9000`（20 KB），所以切换/升级只要不擦 NVS，WiFi、API Key、SSH 账号和配对信息都保留。*

> **两条路线的铁律**：方式 A 装好后，**不要**再把方式 B 的合并镜像写到 `0x0`——那会覆盖分区表，Launcher 和 KeyCmd 槽一起被清掉，要从方式 A 第一步重来；反过来，想把方式 B 换成方式 A，也需要先按 2.2 第 1 步重烧官方 Launcher。

### 2.1 装前准备：接线、装工具、找串口

![安装前准备：接线、工具与串口](/media/2026/12/keycmd-manual-05-install-prepare.webp)

*图 2-3：安装前准备。电脑装好 esptool 和 pyserial，USB-C 数据线连到 Cardputer，记下串口名。*

**第 1 步：接线。** 用 USB-C 数据线把 Cardputer-Adv 连到电脑（要能传数据，不是纯充电线）。此时 KeyMod 不用连，被控主机也不用连。

**第 2 步：安装烧录/串口工具。** 在电脑终端执行：

```sh
python3 -m pip install esptool pyserial
```

- 如果提示找不到 `python3`，把 `python3` 换成 `python` 或 `py`。
- 工作区里已经有 `.venv` 的话，也可以直接用 `.venv/bin/python` 代替 `python3`。
- 本文命令里的 `<PORT>` / `<串口>` 都要替换成你电脑上的真实串口名。

**第 3 步：找到串口。**

- macOS：`ls /dev/cu.usbmodem*`，Cardputer 通常是 `/dev/cu.usbmodem21101` 这样的名字（注意不要选到电脑自带的蓝牙 modem）。
- Linux：`ls /dev/ttyACM*`，通常是 `/dev/ttyACM0`。
- Windows：打开“设备管理器”，看“端口 (COM 和 LPT)”里的 `COMx`。

不确定是哪一个？拔掉 Cardputer 再插上，重新执行一次命令，新出现的那个就是它。

**第 4 步：连不上时（可选）。** ESP32-S3 的 USB-Serial/JTAG 一般能自动进入下载模式；如果 esptool 一直停在 `Connecting...`，按住机身的 `G0` 键再插 USB（或按一下复位），进入下载模式后松开，再重新执行烧录命令。

**（可选）从源码编译 KeyCmd。** 不用现成镜像的话：

```sh
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer
```

编译产物在 `cardputer-keymod/.pio/build/m5stack-cardputer/`：`firmware.bin`（应用，1,860,368 字节，即 `dist/keycmd-app.bin`）、`firmware.factory.bin`（合并镜像，1,925,904 字节，即 `dist/keycmd.bin`）。

**方式 A 还需要一个文件：官方 M5Launcher 3.1.0 的 Cardputer 镜像** `Launcher-m5stack-cardputer.bin`（1,386,928 字节，sha256 `5f3f74c8…ecb25a`）。从 M5Launcher 的 GitHub Release（标签 `3.1.0`）下载，或把文件名改好后放到工作区根目录，下面命令假设它叫 `Launcher-3.1.0-cardputer.bin`。

### 2.2 方式 A：官方 M5Launcher 3.1.0（手把手 5 步）

![方式 A 安装步骤](/media/2026/12/keycmd-manual-06-install-steps-A-official.webp)

*图 2-4：方式 A 全流程（官方 M5Launcher 3.1.0）。前 5 步完成安装，第 6 步是以后升级用的命令。*

**第 1 步：把官方 M5Launcher 3.1.0 烧到 `0x0`。**

全新设备（或不在乎机器里旧配置）直接整包写入：

```sh
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 Launcher-3.1.0-cardputer.bin
```

- 成功时最后会看到 `Hash of data verified.` 和 `Hard resetting via RTS pin...`。
- 如果卡在 `Connecting...`：按 2.1 第 4 步进入下载模式再试。
- **想保留设备里已有的 KeyCmd 设置（WiFi、API Key、SSH、蓝牙配对）**：不要整包写。官方合并镜像在 `0x9000..0x10000`（NVS 和 otadata）是 `0xFF`，整包写会把 NVS 擦空。改为分两段写（实测这样从自编 4 MB 布局切到官方 3.1.0，NVS 17 项 KeyCmd 配置全部保留）：

```sh
python3 - <<'PY'
d = open('Launcher-3.1.0-cardputer.bin', 'rb').read()
open('launcher_head.bin', 'wb').write(d[:0x9000])      # bootloader + 分区表
open('launcher_app.bin',  'wb').write(d[0x10000:])     # Launcher 应用
PY
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 launcher_head.bin 0x10000 launcher_app.bin
```

**第 2 步：重新上电，确认看到 Launcher 启动画面。**

拔插一次 USB-C（或关开电源开关），屏幕会出现并循环打印：

```
Press the button to enter the Launcher!
```

![Launcher 启动画面与 5 秒窗口](/media/2026/12/keycmd-manual-07-launcher-boot.webp)

*图 2-5：Launcher 启动画面示意（按实机串口输出重绘）与 5 秒窗口。只有重新上电才会出现；从 KeyCmd 里重启不会经过它。*

**第 3 步：另开一个终端，用上传脚本把 KeyCmd 装进 Launcher 自动新建的槽。**

```sh
python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
```

- **必须用 app-only 的 `dist/keycmd-app.bin`（1,860,368 字节，和 `firmware.bin` 相同）**；不要用 `dist/keycmd.bin`（7 MB factory 合并镜像带自己的 bootloader 和分区表，是方式 B 专用）。
- 串口不是默认的 `/dev/cu.usbmodem21101` 时，在命令末尾加 `--port <PORT>`（Windows 写 `--port COMx`）。
- **时机很重要**：脚本启动后会等待最多 6 秒的 `Press the button to enter the Launcher!` 启动画面。如果设备已经进入 KeyCmd 或已经过了 5 秒，脚本会打印 `bootscreen seen: False` 然后等不到回应。正确做法是：**先重新上电，屏幕一出现启动画面就立刻运行这条命令**；错过了就再重新上电一次。
- 脚本会自动做这几件事：等启动画面 → 发送 `nav SelPress` 进入菜单（暂停 5 秒自动启动）→ 发 `flash firmware KeyCmd 1860368` → 收到 `READY` 后等 3 秒（实测立刻发或只等 1.5 秒都会丢数据、报 `ERR Stream read timeout`）→ 按 2048 字节/块上传、每块等 `ACK` → 设备回 `OK flashed, rebooting` 并自动重启。官方 3.1.0 实测约 1 分钟（默认每块间隔 40 ms）。
- **另一种装法（不用串口脚本）**：在 Launcher 菜单里选 `WUI` 用浏览器上传，或把 `dist/keycmd-app.bin` 拷到 SD 卡从 Launcher 的 OTA / SD 菜单安装。两种方式选的文件都是同一个 `keycmd-app.bin`（本次未实测 WUI 和 SD 卡，无 SD 卡可插；原理相同）。
- 上传前请关闭占用这个串口的其他程序（串口监视器、另一个脚本等），否则串口会打不开或收不到 `ACK`。

**第 4 步：等脚本结束，设备自动重启进入 KeyCmd。**

终端最后看到 `device: OK flashed, rebooting` 和 `result: OK` 就表示写入成功。Launcher 此时已把分区表改成：`keycmd` 槽在 `0x170000`、大小 `0x1D0000`（1856 KB），并标成 `<-- BOOT`。以后每次上电，不按任何键，5 秒后也会自动进入 KeyCmd。

**第 5 步：验证屏幕。** 屏幕出现 `HID PASSTHROUGH` 主界面就成功了；如果 KeyMod 还没配对，会先显示 `Select KeyMod` 或 `Pairing / bonding`，按第 3 节配对后自动回到主界面。

**第 6 步（以后升级用）：先重新上电让启动画面出现，再覆盖写同一个槽。**

```sh
python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

`--mode overwrite` 只替换已有的 `keycmd` 槽，不会新增槽位，也不会动 NVS 里的 WiFi / API Key / 配对信息。实测升级后分区表仍只有一个 `keycmd` 槽（地址 `0x170000` 不变），KeyCmd 重启后 `bonding done ok=1` 无需重配、WiFi 自动 `got_ip`。

> **方式 A 常见卡点**
> - `bootscreen seen: False`：设备当时不在启动画面。重新拔插 USB-C，看到启动画面后立即运行脚本。
> - `device: ERR Stream read timeout`：收到 `READY` 后第一块数据发得太早，被丢掉了（0 秒、1.5 秒都复现过）。请用最新版 `launcher/tools/lc_upload.py`（收到 `READY` 后默认等 3 秒再发第一块）；如果仍出现，加 `--start-delay-ms 4000` 重试。
> - 一直等 `READY` 或 `ACK` 超时：串口被其他程序占用，或线材接触不良；关掉其他串口程序、换根数据线，重新上电再跑。
> - 传到一半断了：重新上电再跑同一条命令即可；如果 `--mode firmware` 提示槽已存在或没有空间，就改用 `--mode overwrite`。
> - 装完想确认槽位：在 Launcher 启动画面/菜单时执行 `python3 launcher/tools/lc_cmd.py "partitions"`，应看到图 2-7 中的 `keycmd ... offset=0x170000 size=0x1D0000 (1856Kb) <-- BOOT` 和 `<free> offset=0x340000 size=0x4C0000 (4864Kb)`。
> - 以前装过自编 4 MB 单槽版（`dist/m5launcher-cardputer-4mb.bin`）：按 2.2 第 1 步的「分两段写」重烧官方 Launcher 3.1.0 即可切回官方布局，然后照第 2–5 步安装 KeyCmd；NVS 设置会保留（旧槽位残留数据在空闲区里，Launcher 会自动忽略）。自编版仍保留在 `launcher/` 作为离线/自编构建变体，原理见另一篇文章《给 M5Launcher 换一张 4 MB 大槽》。

### 2.3 方式 B：独立运行（手把手 2 步）

![方式 B 安装步骤](/media/2026/12/keycmd-manual-09-install-steps-B.webp)

*图 2-6：方式 B 全流程。一步烧写、重启直达；右侧是烧录成功的终端输出节选。*

**第 1 步：把合并镜像写到 `0x0`。**

```sh
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 dist/keycmd.bin
```

- `dist/keycmd.bin` 就是 `firmware.factory.bin`，1,925,904 字节（bootloader + 分区表 + boot_app0 + 应用），sha256 `bb949f23…582a7f`。
- 也可以从源码直接编译上传：`PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer -t upload`。
- 成功时同样会看到 `Hash of data verified.` 和复位提示。

**第 2 步：重启，直接进入 KeyCmd。** 没有 Launcher 菜单，也不用等 5 秒：上电后屏幕先显示 `Select KeyMod` 扫描，或直接出现 `HID PASSTHROUGH`（已配对时约 2 秒回连）。

**想换回 M5Launcher？** 先按 2.2 第 1 步把官方 Launcher 3.1.0 烧到 `0x0`（想保留 WiFi / 配对等设置就用「分两段写」，不要整包覆盖），再按 2.2 第 2–5 步安装 KeyCmd。NVS 里的配置会自动沿用。

### 2.4 安装成功的标志：终端输出对照

![安装成功的终端输出](/media/2026/12/keycmd-manual-10-terminal-verify-official.webp)

*图 2-7：安装与验证输出示例（实机输出节选，耗时因机器而异）。上半部分 `lc_cmd.py "partitions"` 需要在 Launcher 启动画面或菜单时执行；下半部分是 `lc_upload.py` 的典型输出（官方 3.1.0 实测约 1 分钟）。*

**对照检查清单（方式 A）**：

- [ ] `lc_upload.py` 打印 `device: READY 1860368` → 数据全部发完 → `device: OK flashed, rebooting` → `result: OK`。
- [ ] `partitions` 输出里有 `keycmd  type=app subtype=ota_0  offset=0x170000  size=0x1D0000 (1856Kb)  <-- BOOT`、`<free> offset=0x340000 size=0x4C0000 (4864Kb)`，`Flash size: 8Mb, free total: 4864Kb`。
- [ ] 重启后屏幕显示 `HID PASSTHROUGH`（或正在扫描/配对），顶栏显示 `KM` 和绿点。
- [ ] 串口日志（115200）出现 `[km] bonding done ok=1`、`[km] ready rssi=... mtu=247`；WiFi 配置后出现 `[wifi] got_ip ...`。

**方式 B** 的检查更简单：`esptool` 打印 `Hash of data verified.`，重启后屏幕直接出现 KeyCmd 主界面或扫描页即可。

### 2.5 首次开机之后：5 步进入工作状态

1. **等它连上 KeyMod**：上电自动扫描 8 秒内找到 KeyMod；首次会显示 `Pairing / bonding`，配对码由 Cardputer 自动输入，等几秒进入 `HID PASSTHROUGH`。
2. **试一下键盘**：在 Cardputer 上打几个字，看被控主机是否收到（连的是哪台主机由 KeyMod 的 USB 决定）。
3. **进菜单看看**：按 `Fn+Tab`，顶部出现 `1 HID  2 MACRO  3 INFO  4 SSH  5 AGENT` 标签栏（见第 4 节）。
4. **（可选）配 WiFi 和 LLM**：按 `5` 进 AGENT → 选 `WiFi config` 填 SSID/密码 → 选 `LLM config` 填 API URL / Model / Key（见 9.3、9.4）。
5. **回到键盘透传**：按 `1`（或再按一次 `Fn+Tab`）回到 HID，开始正常使用。

---

## 3. 连接 KeyMod（蓝牙）

![连接 KeyMod 的流程](/media/2026/12/keycmd-manual-11-ble-flow.webp)

*图 3-1：从上电到 ready 的完整流程（实机截图 + 流程图）。已配对时走绿色快路径，约 2 秒；首次连接多经过一次 Pairing / bonding。*

### 3.1 自动连接 / 手动选择

1. **自动**：开机后 KeyMod 自动扫描 8 秒一轮，优先自动连接上次配对过的 KeyMod（列表里带 `saved` 标记的设备）。如果已配对，扫描到它的广播就会立刻发起连接，不用手动操作。
2. **手动**（首次、换 KeyMod、或自动没连上时）：在 `Select KeyMod` 画面用 `w`/`s` 移动 `>` 选中目标，按 `Enter` 连接；按 `R` 重新扫描。列表右侧显示信号强度（`-70 dB` 以内比较稳，绿色；更弱显示琥珀色）。
3. 连接过程屏幕依次显示：`Connecting...` →（首次）`Pairing / bonding` → `Setting up GATT` → 进入 `HID PASSTHROUGH`。

### 3.2 首次配对

1. 选中 KeyMod 按 `Enter` 后，屏幕显示 `Pairing / bonding` 和 `passkey 666666 (legacy pairing)`（老固件默认 `000000`）。
2. KeyMod 屏幕只显示配对码、不接受输入，配对码由 Cardputer 这边自动输入：先试记住的 PIN，失败自动换另一个再试（`666666` / `000000`）。
3. 耐心等几秒（阶段超时约 15 秒）；成功后自动进入 GATT 发现并出现主界面，PIN 记入 NVS，以后不用再配。

### 3.3 已配对回连

配过一次以后，每次开机自动扫描并加密回连，通常 2 秒左右完成：跳过 Pairing，直接 `Connecting...` → `Setting up GATT` → `HID PASSTHROUGH`。串口日志会打印 `[km] connect -> 0`、`[km] bonding done ok=1`、`[km] discovered tx=1 rx=1`、`[km] ready ...`。

### 3.4 连不上时按顺序检查

- KeyMod 是否通电、插好？Cardputer 离它是否太远（看列表里的 dB 值）。
- 按 `R` 重新扫描一轮（约 8 秒）。
- 列表里设备名可能是 `KeyMod`、`KeyMod xxxx` 或 `BLEdev xxxx`，别只看名字；优先选带 `saved` 或信号最强的。
- 换过 KeyMod 或删过配对：在列表里手动选中它按 `Enter` 重新配对。
- 配对总失败：KeyMod 配对槽可能满了或有残留旧配对，先在 KeyMod 端清除配对，再在串口控制台执行 `~forget` 后重新扫描（见第 11 节）。
- 如果串口日志出现 `[km] security timeout`：说明 15 秒内安全握手未完成，KeyCmd 会断开并回到扫描；重新上电或按 `R` 再试一次。

---

## 4. 五个页面与基本操作

![五个页面地图](/media/2026/12/keycmd-manual-12-tabs-map.webp)

*图 4-1：五个页面总览（实机截屏缩略图）+ 切换口诀。*

**手把手切换一次**：

1. 在 `HID PASSTHROUGH` 画面按 `Fn+Tab`，进入菜单模式，顶部出现标签栏：`1 HID  2 MACRO  3 INFO  4 SSH  5 AGENT`。
2. 直接按数字键换页：`1` HID / `2` MACRO / `3` INFO / `4` SSH / `5` AGENT；也可以按 `w`/`s` 移动选中项再按 `Enter`（标签栏页面里数字键是直达）。
3. 想回到打字透传：按 `1`，或再按一次 `Fn+Tab`。

| 键 | 页面 | 用途 |
| --- | --- | --- |
| `1` | HID | 回到键盘鼠标透传 |
| `2` | MACRO | 运行宏脚本 |
| `3` | INFO | 设备状态、BLE-Eth 能力、媒体键 |
| `4` | SSH | 通过 KeyMod BLE-Eth 隧道连 SSH 终端 |
| `5` | AGENT | AI 规划执行 + 语音输入 + WiFi/LLM 配置 |

> **重要**：菜单模式下按键只给 KeyCmd 界面用，**不会**发给被控主机；想打字给目标机，先按 `1` 回到 HID 透传。

---

## 5. HID 透传与鼠标

### 5.1 键盘直通

在 `HID PASSTHROUGH` 画面下（见图 1-3），在 Cardputer 上按键，输入会经蓝牙发给 KeyMod，由其模拟成 USB 键盘发给被控主机。`Ctrl`、`Opt`、`Fn`、`Shift` 等组合键按 Cardputer 键位生效。**验证方法**：连好 KeyMod 后，把光标放到被控主机的文本编辑器里，在 Cardputer 上打一句话，能出现就说明链路通了。

### 5.2 鼠标控制（三种方式）

![鼠标控制的三种方式](/media/2026/12/keycmd-manual-13-mouse-modes.webp)

*图 5-1：三种进入鼠标层的方式和各自适用场景。*

**方式 ①：按一下 `G0` 锁存鼠标模式**

1. 按一下机身侧面的 `G0` 键，屏幕出现 `MOUSE LAYER` 大字（实机截图见下方图注）。
2. 倾斜机身，陀螺仪带着指针移动。
3. `Ctrl` = 左键，`Opt` = 右键；`z`/`x`/`c` = 左 / 右 / 中键；`w`/`s` = 滚轮上 / 下。
4. 再按一下 `G0` 退出；按 `Fn+Tab` 回菜单也会退出。

**方式 ②：快速双击 `G0` 让指针归中**

- 快速按两下 `G0`，发送绝对鼠标报告，把指针吸到被控屏幕正中央（对 Windows 有效；macOS 会忽略绝对鼠标报告，这是系统行为）。不会改变鼠标模式开关状态。

**方式 ③：按住 `Fn+Ctrl`（或按住 `Opt`）的临时鼠标层**

- 按住期间：`;` `,` `.` `/`（即 Fn 层的方向键）移动指针，倾斜机身也能移动；`z`/`x`/`c` 点击；`w`/`s` 滚轮。
- 松开按键立即恢复普通打字，不用切换模式，适合临时挪一下指针。

![鼠标层实机画面](/media/2026/12/keycmd-manual-shot-mouse-layer.webp)

*图 5-2：鼠标模式实机截屏：顶部显示 `KM -55dB`，大字 `MOUSE LAYER`，下方提示 `Ctrl:L  Opt:R  z/x/c:left/mid/right  w/s:wheel`。*

### 5.3 灵敏度与方向（进阶）

在串口控制台输入以下命令（写入 NVS，重启仍生效）：

```text
~gyro sens <1-100>     设置灵敏度（默认 14 像素/度）
~gyro inv x            翻转 X 轴方向
~gyro inv y            翻转 Y 轴方向
```

---

## 6. MACRO：宏

![宏流程与语法](/media/2026/12/keycmd-manual-14-macro-flow.webp)

*图 6-1：宏的加载、选择、运行、维护流程，以及示例脚本和常用语法。*

**手把手运行一次内置宏**：

1. 按 `Fn+Tab` 进菜单，再按 `2` 切到 `MACRO` 页。
2. 用 `w`/`s` 移动选中项（内置 17 个演示宏，见下表）。
3. 按 `Enter` 运行，屏幕显示进度条逐步执行。
4. 想中止按 `x`；按 `l` 重新加载脚本；按 `t` 运行自检。

**内置 17 个演示宏**（都只做锁屏、打开应用、截图、调音量这类安全操作，不会删除或关闭任何东西）：

| 平台 | 宏名 | 作用 |
| --- | --- | --- |
| 通用 | `hello` | 打字 `Hello from KeyCmd!` 并回车 |
| 通用 | `terminal` | 打开 Linux 桌面终端并执行 `uname -a` |
| 通用 | `mute` / `volup` / `voldown` | 静音 / 音量加 / 音量减 |
| macOS | `mac-lock` | 锁屏（Ctrl+Cmd+Q） |
| macOS | `mac-terminal` | 用 Spotlight 打开 Terminal |
| macOS | `mac-browser` | 用 Spotlight 打开 Safari |
| macOS | `mac-shot` | 全屏截图到桌面（Cmd+Shift+3） |
| Windows | `win-lock` | 锁屏（Win+L） |
| Windows | `win-terminal` | 用 Win+R 运行 `cmd` |
| Windows | `win-browser` | 用 Win+R 运行 `msedge` |
| Windows | `win-shot` | 截图工具（Win+Shift+S） |
| Windows | `win-files` | 打开资源管理器（Win+E） |
| Linux | `linux-lock` | 锁屏（Super+L） |
| Linux | `linux-terminal` | 打开终端（Ctrl+Alt+T） |
| Linux | `linux-shot` | 截图（PrtSc） |

> **输入法提示**：打字类宏（`mac-terminal`、`mac-browser`、`win-terminal`、`win-browser`）需要在目标机处于**英文输入源**时运行（一般默认就是英文，保持不变即可）。中文输入法开着时，`type` 发出的字母会被输入法当成拼音组字，后面的 `key enter` 只是确认候选词，应用不会启动。遇到这种情况请先在目标机上手动切到 ABC/英文输入法（Windows 切到英文键盘）再重试；固件只发送按键码，不提供切换输入法的宏，以免把原本英文的输入源切走。纯组合键宏（锁屏、截图、媒体键）不受输入法影响。

**用自己的脚本**：把 FAT32 格式的 microSD 卡插入 Cardputer，在卡上建 `/macros/` 目录，把脚本存成 `*.txt`（例如 `/macros/hello.txt`），按 `l` 重新加载后就会出现在列表里。SD 里的宏和内置宏会**一起列出**（SD 优先）；同名宏（如 `/macros/mac-lock.txt`）会覆盖内置宏，显示名去掉 `.txt` 后缀。

**宏语法**（每行一条，`#` 开头是注释）：

```text
# 示例：打开终端并输入命令
key ctrl+alt+t
delay 800
type echo hello from keycmd
key enter
```

| 语法 | 作用 |
| --- | --- |
| `type <文本>` | 输入 ASCII 文本 |
| `key <组合>` | 按一个键：`key enter`、`key ctrl+alt+t`、`key shift+f5` |
| `down <修饰键>` / `up <修饰键>` | 按住 / 松开 Ctrl、Shift、Alt、GUI |
| `delay <毫秒>` | 等待 |
| `mouse move <dx> <dy>` | 相对移动鼠标 |
| `mouse click left\|right\|middle` | 点击一次（也可 `mouse down` / `mouse up`） |
| `wheel <n>` | 滚轮滚动（正数向上，负数向下） |
| `media <名称>` | 媒体键：`volup`、`voldown`、`mute`、`playpause`、`next`、`prev`、`stop`、`brightup`、`brightdown` 等 |

---

## 7. INFO：状态与媒体键

![INFO 页标注](/media/2026/12/keycmd-manual-15-info-annotated.webp)

*图 7-1：INFO 页实机截屏与编号说明。*

| 编号 | 显示 | 说明 |
| --- | --- | --- |
| ① | `KeyMod fw6  USB:ON  LED:0/0/0` | KeyMod 上报的固件版本、被控 USB 状态、LED 状态 |
| ② | `BLE-Eth v1 c2 f246 [Tun SSH Ack Win]` | BLE-Eth 能力四元组：版本、最大连接数、最大分片、四项能力标志；SSH 依赖它，缺少时升级 KeyMod 固件 |
| ③ | `Saved target 192.168.20.2:22 OFF` | 保存的默认 SSH 目标与端口，后面的 OFF 是当前状态 |
| ④ | `BLE bond : 1 / 8 slot(s) used` | 已占用的 BLE 配对槽位 / 总数；按 `s` 重新查询 |
| ⑤ | `ECM IP : press e to query` | 按 `e` 查询 BLE-Eth 网络链路信息 |
| ⑥ | 底部提示行 | 媒体键：`-`/`=` 音量减/加，`0` 静音，`p` 播放/暂停，`[`/`]` 上一曲/下一曲，`k`/`j` 亮度加/减 |

按 `1`–`5` 可直接切到其他页面；菜单模式下按这些媒体键只影响被控主机，不会改变 Cardputer 自己的音量。

---

## 8. SSH：通过 KeyMod 的 BLE-Eth 隧道连终端

![SSH 流程与终端操作](/media/2026/12/keycmd-manual-16-ssh-flow.webp)

*图 8-1：SSH 连接流程、终端键位速查，以及本地回显终端实机截图。*

**前提**：KeyMod 固件支持 BLE-Eth 隧道（否则提示 `SSH unavailable — KeyMod fw lacks BLE-Eth tunnel (reply 0xD0). Update KeyMod firmware for SSH.`）；被控主机（或可达的网络）开着 sshd。只支持密码认证，不支持密钥登录。

### 8.1 填写连接信息

![SSH 表单实机截图](/media/2026/12/keycmd-manual-shot-ssh-form.webp)

*图 8-2：SSH 页实机截图：4 个字段 + 2 个按钮，底部是按键提示。*

1. 按 `Fn+Tab` 进菜单，再按 `4` 切到 `SSH` 页。
2. 用 `w`/`s` 选择字段，按 `Enter` 进入编辑：
   - **Host / Port / User / Pass**：默认 `192.168.20.2`、`22`、`root`，密码为空；填好后自动保存到 NVS，下次开机还在。
   - 编辑时：`Enter` 完成，`Fn+Esc` 取消并还原，`Backspace` 删除字符。
3. 选 `Connect` 按 `Enter`，或直接在页面按 `c` 发起连接。
4. 本地回显测试：在 SSH 页按 `o`，不需要 KeyMod，进入纯本地终端自测（见图 8-1 左下）。

> 密码是明文保存在设备 NVS 里的（ESP32 常见做法），请妥善保管设备。

### 8.2 连接与终端操作

1. 发起连接后，顶部状态依次显示：`SSH:tunnel…` → `SSH:handshake` → `SSH:auth` → `SSH:opening` → `SSH:CONNECTED`。
2. 终端屏幕 40 列 × 15 行，支持 VT100/ANSI（16 色、光标、清屏、备用屏幕等，`vim`/`htop` 可运行）；256 色/真彩色自动映射到最近的颜色；主屏幕历史保留最近 128 行。
3. 普通按键直接发给远端 shell；`Ctrl+]` 隐藏终端视图但保持会话；`Fn+Esc` 取消连接 / 关闭并返回表单。
4. **滚动回看**：`Opt+↑/↓` 或 `Opt+w/s` 逐行滚动，`Opt+←/→` 或 `Opt+a/d` 翻页，`Opt+Enter` 回到最新（有新输出也会自动回到底部）；回看时右侧有琥珀色滚动条。
5. **Opt 模式切换**：默认 `scroll`（Opt 当滚动键用）；在终端视图按 `Fn+Opt` 切到 `remote` 模式，此时 Opt 作为 Alt 键发给远端（如 `Opt+方向键`、`Opt+Enter`），顶栏显示 `O>R`；重启恢复为 `scroll`。

### 8.3 本地回显自测

在 SSH 页按 `o` 进入本地回显终端（不需要 KeyMod），可输入以下命令后按 `Enter`：

| 命令 | 作用 |
| --- | --- |
| `help` | 显示帮助 |
| `status` | 查看终端状态 |
| `clear` | 清屏 |
| `echo <text>` | 回显一行文本 |

按 `Fn+Esc` 关闭并返回 SSH 表单。

---

## 9. AGENT：AI 规划执行 + 语音输入 + 配置

### 9.1 它怎么工作

![Agent 流程](/media/2026/12/keycmd-manual-17-agent-flow.webp)

*图 9-1：Agent 从输入任务到执行汇总的流程，以及步骤类型和容错机制。*

你给出一个任务（打字或说话）→ 大模型返回一份 JSON 计划（标题 + 若干步骤）→ 你在 Plan 页确认 → KeyCmd 逐步执行 → 显示每步状态和结果汇总 `Summary: N/M OK`。步骤类型有五种：

| 类型 | 作用 |
| --- | --- |
| `type` | 用 HID 键盘直接打字 |
| `macro` | 运行一个宏（见第 6 节） |
| `key` | 按一个快捷键组合，如 `ctrl+cmd+q`、`win+l`、`alt+tab` |
| `ssh` | 在已连接的 SSH shell 里执行命令（未连接会报错跳过） |
| `ping` | 网络探测 |

> **输入法提示**：`type` / `key` 步骤发送的是 HID 键码，目标机开着中文输入法时 `type` 的字母会被输入法截获（例如在 Spotlight 里输入 `Terminal` 后回车只是选词，不会打开应用）。锁屏、截图、`key` 组合键不受影响；需要打字启动应用时请先切到英文输入源，或改用已连接的 `ssh` 步骤执行 `open -a Terminal`。

Agent 输入页有一行 **`Target OS`**（`Auto` / `macOS` / `Windows` / `Linux`，保存在 NVS）：选中它按 `Enter` 循环切换并立即保存。固定为某个系统后，规划器和离线规则都会优先选对应的 `mac-*` / `win-*` / `linux-*` 预设；`Auto` 模式根据任务文字推断（出现 mac/macos、windows、linux/ubuntu 等字样），都没提到时默认按 macOS 处理。例如选 `Auto` 时说 `lock my mac` → `mac-lock`，说 `open terminal on windows` → `win-terminal`，选 `Windows` 后说 `lock the screen` → `win-lock`。

**步骤节奏**：打开应用的步骤（`mac-terminal`、`mac-browser`、`win-terminal`、`win-browser`、`terminal`、`linux-terminal`，或 `cmd+space`、`win+r`、`ctrl+alt+t` 这类 `key` 步骤）执行完后，Agent 会等约 1.8 秒让新窗口弹出并拿到键盘焦点，再执行下一步打字；其余步骤之间间隔 80–250 ms。所以「打开终端 → 输入命令 → 回车」这类计划不会再把命令的前几个字符打到 Spotlight 或上一个窗口里（否则会看到命令缺了开头、回车没反应）。注意 `mac-terminal` 只是激活 Terminal 应用当前最前面的窗口，不会新建窗口。

**长命令不会被截断**：`type` 步骤的文字会完整打完（模型给的单行文本上限约 300 字符；超过 160 字符时自动拆成连续的多个 `type` 步骤，按 160 字符一段、拆点避开空格）。规划提示也要求 shell 命令后补一个 `{"action":"key","keys":"enter"}` 步骤。如果终端里回车后只出现 `quote>` / `>` 提示符，说明命令行有未闭合的引号（多半是输入法把引号/字母改掉了），不是回车没发出去。

模型回复出错或连不上时，会退回本地规则规划器（页面标注 `local fallback`），不会卡死；按 `v` 可看具体错误。没配 API Key（本地模拟器）时，演示类任务（锁屏、开终端/浏览器、截图、静音、音量、`key <组合键>`）也会直接映射到对应内置宏或 `key` 步骤，可以先不联网体验。

### 9.2 手把手发第一个任务

![Agent 任务输入实机截图](/media/2026/12/keycmd-manual-shot-agent-task.webp)

*图 9-2：Agent 输入页实机截图：选中 Task 按 `Enter` 后直接打字，光标 `_` 会显示在文字后。*

1. 按 `Fn+Tab` 进菜单，再按 `5` 切到 `AGENT` 页。
2. （可选）用 `w`/`s` 选 `Target OS`，按 `Enter` 切到目标电脑的系统（`Auto` / `macOS` / `Windows` / `Linux`）。
3. 用 `w`/`s` 选 `Task`，按 `Enter` 进入编辑，输入任务文字（ASCII，最多 90 字符；如 `lock my mac`、`open terminal on windows`、`take a screenshot`），按 `Enter` 完成；`Fn+Esc` 取消并还原，`Backspace` 删除。
4. 按 `p`（或选 `Plan with LLM` 按 `Enter`）开始规划。规划中全屏实时显示模型返回的内容（边收边把 JSON 渲染成 `[plan] 标题 + 步骤`；USB 桥模式下逐字流式，WiFi 直连模式收完整回复后一次显示）。
5. **Plan 页**：显示来源（`LLM mock` / `LLM <模型名>` / `local fallback`）和最多 8 条步骤。按 `Enter` 或 `y` 批准执行，按 `n` 取消回输入页。
6. **执行与完成**：逐步显示状态；完成后显示 `Summary: N/M OK` 和模型总结，失败步骤标出原因。
7. 在 Plan / Running / Done / 各页面按 `v` 可打开大模型原始回复查看器（`w`/`s` 滚动，`Fn+Esc` 返回）；完成后按 `Enter` 开始新任务，按 `c` 进入 LLM 配置。

### 9.3 LLM / STT 配置（Agent → LLM config）

![Agent 联网路径与 6 个配置字段](/media/2026/12/keycmd-manual-18-agent-config.webp)

*图 9-3：WiFi 直连与 USB 桥接两条路径，以及 LLM config 的 6 个字段说明。*

![LLM config 实机截图](/media/2026/12/keycmd-manual-shot-llm-config.webp)

*图 9-4：LLM config 页实机截图（API 地址里的内网主机已打码，Key 显示为星号）。*

**手把手配置一次**：

1. 在 Agent 输入页选 `LLM config` 按 `Enter`（或完成后按 `c`）。
2. 用 `w`/`s` 选字段，按 `Enter` 进入编辑，输入后按 `Enter` 完成；`Fn+Esc` 取消并还原，`Backspace` 删除字符。
3. 六个字段的含义：

| 字段 | 填什么 |
| --- | --- |
| API URL | OpenAI 兼容的 `chat/completions` 地址，如 `https://…/v1/chat/completions`。保持 `mock` 则用本地模拟、不联网 |
| Model | 模型名，如 `deepseek-…`、`gpt-…` |
| API Key | 对话模型的 API Key（显示为星号） |
| STT URL | 语音转写地址；留空显示 `(auto)`，自动把 API URL 的 `/chat/completions` 换成 `/audio/transcriptions` |
| STT Model | 语音转写模型；留空默认 `whisper-1`（也可填该服务商支持的模型，如 `FunAudioLLM/SenseVoiceSmall`） |
| STT Key | 语音转写 API Key；留空显示 `(use API Key)`，复用对话 API Key |

4. 用 `w`/`s` 移到 `[ Save & back ]` 按 `Enter` 保存到 NVS 并返回；保存后右下角来源会从 `mock` 变成 `endpoint`。

### 9.4 WiFi 配置（Agent → WiFi config）

![WiFi config 实机截图](/media/2026/12/keycmd-manual-shot-wifi-config.webp)

*图 9-5：WiFi config 页实机截图（SSID 与 IP 已打码）。*

1. 在 Agent 输入页用 `w`/`s` 选 `WiFi config` 按 `Enter`（该行会直接显示当前状态：IP、`connecting`、`off` 或 `not set`）。
2. 用 `w`/`s` 选 `SSID` 或 `Password` 按 `Enter` 编辑，输入后按 `Enter` 完成；`Fn+Esc` 取消并还原。
3. 选 `[ Save & connect ]` 按 `Enter`，立即保存并连接；屏幕上的 `status:` 行会显示实时状态（如 `on <IP> rssi=-NNdBm`、`connecting`、`off`）。
4. 保存后立即生效，以后每次开机自动连接；**SSID 留空保存 = 关闭 WiFi**，规划/语音改走 USB 桥接。

**两种联网路径**（见图 9-3）：

- **WiFi 直连（优先）**：Cardputer 连上 WiFi 并有 IP 后，规划和语音都由设备直接发 HTTPS 请求，不需要电脑。
- **USB 桥接（兜底）**：WiFi 未配置或关闭时，通过 USB-C 线连电脑，在电脑上运行：

```sh
python3 cardputer-keymod/tools/llm_bridge.py --port /dev/cu.usbmodem21101
# 加 --mock 为模拟回复；加 --no-stream 关闭流式
```

电脑上的桥负责真正发请求；只有 USB 桥接模式有逐字流式输出。

### 9.5 语音输入

![语音输入流程](/media/2026/12/keycmd-manual-19-voice-flow.webp)

*图 9-6：语音输入从录音到自动规划的完整流程与出错处理。*

1. 在 Agent 输入页选 `Voice input (mic)` 按 `Enter`，或直接按 `m` 开始录音。
2. 屏幕显示红色 `Listening... (mic)`、已录时长（`X.Xs / 12s`）和音量电平条；对着 Cardputer 麦克风清楚说话（麦克风增益已调高，正常距离即可）。
3. 按 `Enter`（或 `m`）停止；最长 12 秒会自动停止；`Fn+Esc` 取消。
4. 显示 `Transcribing...`，几秒后识别文本自动填入 `Task` 字段并直接开始规划；识别为空或失败会回到输入页并提示。
5. 录音底部 / 转写底部会标明走 `wifi` 还是 `usb`（主机桥）。
6. 若提示 HTTP 401 或 `Token is invalid`，说明 STT Key 失效，到 `LLM config` 重新填写 STT Key。

---

## 10. 固件升级与恢复

![固件升级与恢复](/media/2026/12/keycmd-manual-20-upgrade-official.webp)

*图 10-1：两种安装方式各自的升级步骤与注意事项。*

**方式 A（带 M5Launcher）升级**：本机实测（官方 3.1.0）：

1. 重新上电（拔插 USB-C）让 Launcher 启动画面出现（或者从 Launcher 菜单进入，若看到应用列表可直接在 WUI/SD 里选新固件）。
2. 运行覆盖上传命令（启动画面一出现就立刻执行；脚本会自己按键进菜单）：
   ```sh
   python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
   ```
3. 看到 `device: OK flashed, rebooting` 后自动重启回 KeyCmd。Launcher 3.1.0 也支持在应用列表里对同名固件做「更新到此槽」，效果相同（复用同一个 `keycmd` 槽，不新建槽位）。

**方式 B（独立版）升级**：重新把新的 `dist/keycmd.bin` 烧到 `0x0`（或 `pio run -t upload`），重启直接进入 KeyCmd。

**恢复与注意**：

- **配置保留**：两种升级都不擦 `nvs`（0x9000，20 KB），WiFi、LLM/STT 配置、SSH 账号、配对 PIN、BLE 配对都还在。实测官方 Launcher 安装/升级后 NVS 里 `kmcomp` 17 项配置原样保留，Launcher 只追加了自己的 `l_apps/keycmd`、`l_bonds/owner=keycmd`、`launcher/last_app` 记录。
- **忘记 KeyMod 配对**：在串口控制台输入 `~forget`（或清除 KeyMod 端配对后重新扫描）。
- **不推荐**用 esptool 直接写 `keycmd` 槽（地址由 Launcher 动态分配，当前在 `0x170000`）：会绕过 Launcher 的槽位登记和蓝牙配对保管，日常请用 `lc_upload.py`（或 WUI / SD 安装）。
- **切到独立版**：把 `dist/keycmd.bin` 整包写到 `0x0` 会覆盖分区表，Launcher 布局和 `keycmd` 槽都会消失（NVS 设置保留，但回方式 A 要重烧官方 Launcher 并重装 KeyCmd）。

---

## 11. 高级：串口控制台（调试 / 截图 / 脚本注入）

![串口控制台示例](/media/2026/12/keycmd-manual-23-serial-console.webp)

*图 11-1：串口控制台的实际输出（`~mem`）和常用命令；用任意串口工具打开 Cardputer 的 USB-C 虚拟串口，115200 8N1，普通使用可以忽略。*

常用命令：

| 命令 | 作用 |
| --- | --- |
| `i` / `j` / `U` | 打印连接配对信息 / SSH 状态 / LLM 与 STT 配置模式（`U` 不打印密钥） |
| `R` | 断开并重新扫描 KeyMod |
| `b` / `L` / `S` | 运行内置 `hello` 宏 / 重新加载宏 / 打印 SD 状态与宏列表 |
| `o` | 离线终端自测（等同 SSH 页按 `o`） |
| `M` | 切换 SSH 的 Opt 模式（等同 `Fn+Opt`） |
| `~mem` | 打印内存 / 堆信息 |
| `~shot` | 导出当前屏幕帧缓冲；配合 `python3 tools/cardputer_bench.py shot out.png` 存成 PNG |
| `~wifi` | 查看 WiFi 状态；`~wifi off` 关闭；`~wifi save <ssid> <pass>` 保存并连接 |
| `~forget` | 清除本机与 KeyMod 的蓝牙配对 |
| `~gyro sens <1-100>` / `~gyro inv x\|y` | 调整陀螺仪鼠标灵敏度 / 翻转轴 |
| `~<按键>` | 模拟按键，如 `~enter`、`~fn+tab`、`~g0` |
| `a` / `f` / `v` / `d` / `p` / `m` | 测试按键、音量 ±、静音、播放、指针 +60px |
| `H <host> <port> <user> [pass]` / `=` / `A` `B` `G` `E` `g` | 写入 SSH 目标 / 向已连 SSH 会话输入一行 / Agent 规划、批准与状态测试 |

> 主机写串口时建议以 `dtr=False, rts=False` 打开端口；`~shot` 会把当前页面渲染后通过串口回传帧缓冲。

---

## 12. 常见问题（FAQ）

![常见问题排查卡](/media/2026/12/keycmd-manual-21-troubleshoot.webp)

*图 12-1：按症状查答案的排查卡；更详细的解释见下方文字。*

**打字没反应 / 按键变成在选菜单？** 你在菜单模式。按 `1`（或 `Fn+Tab`）回到 HID 透传；再确认顶栏是 `KM -xxdB` 且绿点已亮。

**扫描不到 KeyMod？** 确认 KeyMod 已插好通电、在附近；按 `R` 重扫约 8 秒。设备名可能是 `KeyMod`、`KeyMod xxxx` 或 `BLEdev xxxx`。

**配对总是失败？** 新老 KeyMod 固件的默认 PIN 是 `666666` 和 `000000`，KeyCmd 会自动都试一遍；如果 KeyMod 配对槽已满或有残留旧配对，先在 KeyMod 端清除，再串口 `~forget` 后重试。

**SSH 提示 `no BLE-Eth` 或 `0xD0`？** KeyMod 固件不支持 BLE-Eth 隧道，需要升级 KeyMod 固件。也可以先在 SSH 页按 `o` 做本地回显测试，确认 Cardputer 终端本身正常。

**Agent 显示 `mock` 或 `local fallback`？** 默认 `URL=mock` 是本地模拟器，不会真正调用模型；去 `LLM config` 填真实 API URL / Model / API Key 并保存。请求失败（401/超时等）会退回本地规则规划，在 Plan 页按 `v` 能看到错误信息。

**语音识别不出来？** 离麦克风近一些，单次最长 12 秒；看底栏是 `wifi` 还是 `usb`（usb 模式需要电脑运行 `llm_bridge.py`）；401/`Token is invalid` 就更新 STT Key。

**看不到 M5Launcher 启动画面？** Launcher 画面只在**重新上电**（插拔 USB-C / 关开电源）时出现 5 秒；在 KeyCmd 里重启或串口 `reboot` 都会直接回到 KeyCmd。另外别把独立版 7 MB 镜像写到 `0x0`（会覆盖分区表，Launcher 和 KeyCmd 槽一起消失）。

**鼠标指针不动 / 方向不对？** 需要进入鼠标层（按 `G0`，或按住 `Fn+Ctrl` / `Opt`）并倾斜机身；方向不对用 `~gyro inv x` / `~gyro inv y` 翻转；双击 `G0` 归中在 macOS 上无效（系统忽略绝对鼠标报告），Windows 上生效。

**设置会丢吗？安全吗？** WiFi、LLM/STT 配置、SSH 账号、配对 PIN、蓝牙配对都在 NVS，重启不丢，更换固件保持同一 NVS 分区也不丢。但 API Key、WiFi 密码、SSH 密码都是**明文存在设备 NVS** 里，HTTPS 也不做证书校验，请妥善保管设备，不要在公共网络使用敏感 Key。

**还是不行？** 用串口工具以 115200 打开 USB-C 串口看日志：`[km]` 蓝牙、`[wifi]` 网络、`[llm]` 模型、`[boot]` 启动；或输入 `~mem`、`~wifi`、`U`、`i`、`g` 查看状态。

---

## 13. 一页速查表

![一页速查卡](/media/2026/12/keycmd-manual-22-cheatsheet.webp)

*图 13-1：一页速查卡（建议截图保存）。*

| 场景 | 按键 |
| --- | --- |
| 菜单 <-> HID 透传 | `Fn+Tab` |
| 切到各页 | `1` HID / `2` 宏 / `3` 信息 / `4` SSH / `5` Agent |
| 菜单上下选择 | `w` / `s`（或方向键） |
| 确认 / 进入编辑 / 完成 | `Enter` |
| 取消编辑 / 关闭 | `Fn+Esc` |
| 鼠标模式（锁存） | 按一下 `G0`；退出再按 `G0` |
| 指针归中 | 快速双击 `G0` |
| 临时鼠标层 | 按住 `Fn+Ctrl` 或 `Opt` |
| 鼠标模式下点击 | `Ctrl` 左键、`Opt` 右键、`z/x/c` 左/右/中、`w/s` 滚轮 |
| 宏 | `w`/`s` 选，`Enter` 运行，`x` 中止，`l` 重载，`t` 自检 |
| SSH 连接 / 本地测试 | `c` / `o`；终端里 `Ctrl+]` 隐藏，`Fn+Esc` 关闭，`Fn+Opt` 切 scroll/remote |
| Agent | `p` 规划，`m` 语音，`Enter/y` 批准，`n` 取消，`v` 看回复，`c` 配置 |
| 媒体键（Info 页） | `-`/`=` 音量，`0` 静音，`p` 播放，`[`/`]` 上下曲，`k`/`j` 亮度 |
