**KeyCmd** 是跑在 **M5Stack Cardputer-Adv** 上的固件应用：Cardputer 通过蓝牙（BLE）控制 **Openterface KeyMod**，把 Cardputer 变成一台便携的 KVM 控制端——键盘鼠标直通被控主机，还能跑宏、开 SSH 终端、连 WiFi 调用大模型（LLM）自动规划并执行操作，支持语音输入。

*语言：**中文** | [English](manual.md)*

![KeyCmd 主界面：HID 透传](images/cardputer-keycmd-launcher.webp)

*图 0：KeyCmd 主界面（实机截屏）。顶部是状态栏，中间大字 HID PASSTHROUGH 表示按键会直接发给被控主机。*

本文按“从零到用起来”的顺序写：**先装固件（第 2 节，手把手）→ 连 KeyMod → 认识页面 → 不用拇指键盘的两种输入方式（第 5 节：手机网页键盘 / USB 外接键盘）→ 打字和鼠标 → 宏 / 状态 / SSH / AI 与语音 → 升级与排查**。每一步都配了图：标着**实机截图**的是真机画面（截屏里个人 SSID、内网地址已打码），标着**示意图**的是按真机界面和串口输出重绘的流程图，方便对照。

> **2026-12-30 更新**：新增两种不用拇指键盘的打字方式，输 WiFi 密码 / API Key / SSH 密码 / 长任务不用再一个个戳小键盘——**手机网页键盘**（Cardputer 连上 WiFi 后，手机浏览器打开它屏幕上的网址，默认固件就有）和 **USB 外接键盘**（KeyMod 经 OTG 转接头反向插到 Cardputer 当 USB 键盘，需装 `extkbd` 版固件）。同时菜单不再要求先连上 KeyMod，没有链接也能 `Fn+Tab` 进菜单配 WiFi / LLM。详见第 5 节。**SSH 页同日新增“档案”管理**：最多保存 8 组 主机/端口/用户/密码，每条标注目标 OS 类型（Linux / Windows / macOS / BSD / Other），见 9.2 节。 **同日发布 v1.0.0**：串口开机横幅会打印 `[boot] KeyCmd v1.0.0 (default build)`（extkbd 版为 `extkbd build`）；M5Burner 上传用合并镜像 `dist/KeyCmd-v1.0.0-factory.bin`（即 `dist/keycmd.bin`），M5Launcher 用 `dist/KeyCmd-1.0.0.bin`（即 `dist/keycmd-app.bin`）。**同日再补一个 M5Launcher 入口**：INFO 页按 `z` → `Enter`，深睡 2 秒后唤醒直接进入 M5Launcher 启动画面（5 秒内按 `Enter`/`G0` 进 Launcher 菜单，不按则自动回到 KeyCmd），见 8.1 节。

---

## 1. 硬件准备

### 1.1 三件硬件怎么连

![整体连接：Cardputer-Adv、KeyMod 与被控主机](images/keycmd-manual-01-hardware.webp)

*图 1-1：整体连接示意。Cardputer-Adv 通过 BLE 连 KeyMod；KeyMod 插在被控主机的 USB 口上，对主机来说它就是一副 USB 键鼠（也提供 BLE-Eth 隧道供 SSH 使用）。*

| 设备 | 作用 | 说明 |
| --- | --- | --- |
| M5Stack Cardputer-Adv | 控制端 | ESP32-S3，带屏幕、键盘、陀螺仪、麦克风、microSD 卡槽；运行 KeyCmd 固件 |
| Openterface KeyMod | 桥接器 | 插在被控主机 USB 口上；SSH 功能要求 KeyMod 固件支持 BLE-Eth 隧道（新版固件已支持） |
| 被控主机 | 被控制的电脑 | Windows / Linux / macOS 都可以做键盘鼠标目标；SSH 目标需要开着 sshd |
| 电脑（安装时用） | 烧录 / 可选的 USB 桥 | 一根 **USB-C 数据线**连到 Cardputer；安装固件和 USB 桥接 LLM/STT 时用 |
| 手机（可选） | 网页键盘 / 手机端 KeyCmd App | 和 Cardputer 在同一 WiFi 局域网，用浏览器打开 Cardputer 屏幕上的网址即可（见 5.1 节）；也可装 KeyCmd App 连 KeyMod |
| USB-C OTG 转接头（可选） | USB 外接键盘 | C 公 → A 母，把 KeyMod 反向插到 Cardputer 的 USB-C 口当 USB 键盘（见 5.2 节） |

**动手前对照一遍**：① Cardputer-Adv 有电、能开机；② KeyMod 能插到被控主机 USB 口上；③ 有一根能传数据的 USB-C 线；④ 电脑上装好 Python 3。

### 1.2 按键名词：先认识这 8 个键

![按键位置速查](images/keycmd-manual-02-keys.webp)

*图 1-2：Cardputer-Adv 常用按键与 Fn 层方向键。组合键都是“先按住前面的修饰键，再按最后的键”。*

- `Fn`：功能键。`Fn+Tab` 在 **菜单 ↔ HID 透传**之间切换；方向键在 Fn 层：`Fn+;` 左、`Fn+,` 下、`Fn+.` 右、`Fn+/` 上。
- `Opt`：Option 键。SSH 终端里当滚动修饰键；鼠标层里相当于鼠标右键。
- `Esc`：键盘最上排的反引号键（` 键），文中写作 `Fn+Esc` 时表示按住 Fn 再按它，用来取消 / 关闭 / 返回。
- `Ctrl`：鼠标模式下 = 左键；`Fn+Ctrl` 按住 = 临时鼠标层。
- `G0`：机身侧面的按键，用来开/关鼠标模式；快速双击让指针归中。
- `Tab`、`Enter`、`Backspace`（键盘上标着 Del）：常规用法；编辑文本时 `Backspace` 删除字符。

### 1.3 主界面与顶部状态栏

![主界面与顶部状态栏标注](images/keycmd-manual-03-statusbar.webp)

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

这一节每一步都给出**要输入的命令**、**应该看到的画面**和**失败时怎么办**。安装只做一次，之后升级见第 11 节。

> **2026-12-29 更新（已实机验证）**：装 KeyCmd **不需要**再魔改 M5Launcher。官方 M5Launcher 3.1.0 的 `app0`（1.31 MB）只装 Launcher 自己，安装的 App 由 Launcher 在空闲区自动新建 OTA 槽；实测 KeyCmd 被装到 `0x170000`（当时镜像 1.86 MB；现在默认版 1.76 MB），装完还剩 4 MB 以上可放其他 App，WiFi / LLM / SSH / 蓝牙配对全部保留。本文方式 A 已改写为官方 Launcher 路线；之前那套自编 4 MB 单槽混合镜像降为可选方案（见 2.2 末尾）。

### 2.0 先选路线：带 M5Launcher 还是独立运行

![两条安装路线对比](images/keycmd-manual-04-install-choose-official.webp)

*图 2-1：两条安装路线。想保留 M5Launcher 菜单、和其他 Cardputer App 共存，选方式 A（官方 M5Launcher 3.1.0）；只跑 KeyCmd、图省事，选方式 B。*

| | 方式 A：带 M5Launcher（推荐） | 方式 B：独立运行 |
| --- | --- | --- |
| 适合谁 | 想从 Launcher 菜单启动 KeyCmd，或还要装别的 App | 这台机器只跑 KeyCmd |
| 第一步烧什么 | 官方 `Launcher-m5stack-cardputer.bin`（3.1.0）到 `0x0` | `dist/keycmd.bin`（7 MB factory 合并镜像）到 `0x0` |
| 第二步 | 用 `lc_upload.py` 把 `dist/keycmd-app.bin` 装进 Launcher 自动建的 `keycmd` 槽（`0x170000`）；也可以从 Launcher 的 OTA 菜单在线安装，或用它的 WUI 网页、SD 卡安装 | 没有第二步，重启即用 |
| 开机行为 | 上电出现 Launcher 启动画面 5 秒：按键进菜单，不按自动进 KeyCmd | 上电直接进 KeyCmd |
| 升级方式 | 重新上电后 `lc_upload.py --mode overwrite`（同一个槽原位替换） | 重新把合并镜像烧到 `0x0` |
| 占用空间 | Launcher 1.31 MB + KeyCmd 槽 1.75 MB（默认版按 64 KB 对齐为 0x1C0000；旧槽 0x1D0000 也能原位覆盖），剩余约 4.8 MB | 独占 7 MB `factory` 分区 |

![两种分区布局对比](images/keycmd-manual-08-partitions-official.webp)

*图 2-2：两种布局的闪存在 8 MB 内怎么分。两种布局的 `nvs` 都在 `0x9000`（20 KB），所以切换/升级只要不擦 NVS，WiFi、API Key、SSH 账号和配对信息都保留。*

> **两条路线的铁律**：方式 A 装好后，**不要**再把方式 B 的合并镜像写到 `0x0`——那会覆盖分区表，Launcher 和 KeyCmd 槽一起被清掉，要从方式 A 第一步重来；反过来，想把方式 B 换成方式 A，也需要先按 2.2 第 1 步重烧官方 Launcher。

> **2026-12-30 更新：两套镜像都已压进官方 Launcher 槽，按需选一套**
> - **默认版**：`keycmd.bin`（合并镜像 1,839,584 字节，sha256 `3114422a…91130c`）/ `keycmd-app.bin`（应用 1,774,048 字节，sha256 `1c593036…1b6aed`）——带手机网页键盘和 SSH 档案，**不带** USB Host 外接键盘（INFO 页显示 `ExtKbd n/a (extkbd build)`）。
> - **extkbd 版**：`keycmd-extkbd.bin`（1,906,768 字节，sha256 `f4a81814…56d69f`）/ `keycmd-extkbd-app.bin`（应用 1,841,232 字节，sha256 `7f0ed186…120483`）——在默认版基础上多了 USB 外接键盘，静态 RAM 多约 32 KB。
>
> 两个 app 镜像都小于官方 Launcher 的 `keycmd` 槽（`0x1D0000` = 1,900,544 字节）：默认版余 126,496 字节，extkbd 版余 59,312 字节。镜像变小的原因只是编译选项（`-DCORE_DEBUG_LEVEL=0` 去掉底层日志字符串、`-fno-exceptions` 去掉 C++ 异常展开表），功能、界面和 KeyCmd 自己的串口日志都不变。
>
> 两套都带手机网页键盘。只用网页键盘就按下面的步骤刷默认版；要用 USB 外接键盘就刷 extkbd 版——方式 B 直接烧 `dist/keycmd-extkbd.bin`，方式 A 直接把 `dist/keycmd-extkbd-app.bin` 装进 Launcher 槽即可（已能放进官方槽，不再需要手动改分区表）。

### 2.1 装前准备：接线、装工具、找串口

![安装前准备：接线、工具与串口](images/keycmd-manual-05-install-prepare.webp)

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

编译产物在 `cardputer-keymod/.pio/build/m5stack-cardputer/`：`firmware.bin`（应用，1,774,048 字节，即 `dist/keycmd-app.bin`）、`firmware.factory.bin`（合并镜像，1,839,584 字节，即 `dist/keycmd.bin`）。

要编译带 USB 外接键盘的 extkbd 版，把环境名换成 `m5stack-cardputer-extkbd`：

```sh
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer-extkbd
```

产物在 `cardputer-keymod/.pio/build/m5stack-cardputer-extkbd/`：`firmware.bin`（应用，1,841,232 字节，即 `dist/keycmd-extkbd-app.bin`）、`firmware.factory.bin`（合并镜像，1,906,768 字节，即 `dist/keycmd-extkbd.bin`）。

**方式 A 还需要一个文件：官方 M5Launcher 3.1.0 的 Cardputer 镜像** `Launcher-m5stack-cardputer.bin`（1,386,928 字节，sha256 `5f3f74c8…ecb25a`）。从 M5Launcher 的 GitHub Release（标签 `3.1.0`）下载，或把文件名改好后放到工作区根目录，下面命令假设它叫 `Launcher-3.1.0-cardputer.bin`。

### 2.2 方式 A：官方 M5Launcher 3.1.0（手把手 5 步）

![方式 A 安装步骤](images/keycmd-manual-06-install-steps-A-official.webp)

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

![Launcher 启动画面与 5 秒窗口](images/keycmd-manual-07-launcher-boot.webp)

*图 2-5：Launcher 启动画面示意（按实机串口输出重绘）与 5 秒窗口。只有重新上电、或在 KeyCmd 的 INFO 页按 `z` → `Enter` 深睡唤醒（见 8.1 节）时才会出现；从 KeyCmd 里重启不会经过它。*

**第 3 步：另开一个终端，用上传脚本把 KeyCmd 装进 Launcher 自动新建的槽。**

```sh
python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
```

- **必须用 app-only 的 `dist/keycmd-app.bin`（1,774,048 字节，和 `firmware.bin` 相同）**；不要用 `dist/keycmd.bin`（7 MB factory 合并镜像带自己的 bootloader 和分区表，是方式 B 专用）。
- 串口不是默认的 `/dev/cu.usbmodem21101` 时，在命令末尾加 `--port <PORT>`（Windows 写 `--port COMx`）。
- **时机很重要**：脚本启动后先以不复位芯片的方式打开串口，再等待最多 9 秒的 `Press the button to enter the Launcher!` 启动画面。如果设备已经进入 KeyCmd 或 5 秒已过，脚本会打印 `could not enter the Launcher menu …` 后退出。正确做法是：**先重新上电（或在 KeyCmd 控制台发 `~sleep 1500`），屏幕一出现启动画面就立刻运行这条命令**；错过了就再重新上电一次。
- 脚本会自动做这几件事：等启动画面 → 发 `nav SelPress` 进入菜单（暂停 5 秒自动启动）→ 发 `flash firmware KeyCmd 1774048` → 收到 `READY` 后等 3 秒（实测立刻发或只等 1.5 秒都会丢数据、报 `ERR Stream read timeout`）→ 按 2048 字节/块上传、每块等 `ACK` → 设备回 `OK flashed, rebooting` 并自动重启。官方 3.1.0、默认每块间隔 40 ms 实测约 1 分钟（1,774,048 B 用时 55.4 s）。启动画面上单次 `nav SelPress` 可能被丢掉（Launcher 在那里每隔几毫秒就清一次按键标志），所以脚本一次只发一个按键、重复到 Launcher 打印 `Type 'help' for Serial commands.` 为止；样机上按了 4 次才进菜单。自己写脚本打开串口也要同样处理：先把 RTS 拉低再拉低 DTR（在 RTS 仍有效时写 `dtr=False` 是 ESP32-S3 USB-Serial/JTAG 口的一次复位脉冲，会跳过启动画面）。
- **完全不用线（LauncherHub OTA）**：KeyCmd v1.0.0 已在 Launcher 在线目录里。先让 Launcher 连上 WiFi（在它的串口控制台发 `wifi connect <SSID> <密码>`，返回 `OK connected …`），然后在 Launcher 菜单里选 `OTA` → `[Refine Search]` → `Order by latest` → `KeyCmd` → `OTA Install`。Launcher 会无线下载 `KeyCmd.1.0.0.bin`（1,774,048 B），约半分钟启动 KeyCmd。2026-12-31 实机验证（官方 3.1.0）：在干净的 Launcher 上，OTA 安装会建 `keycmd` 槽，地址 `0x170000`、大小 `0x1C0000`（1792 KB）。**如果设备上已经有 `keycmd` 槽，OTA 安装不会原位更新它**：Launcher 会另建一个槽（`keycm1`，子类型 `ota_1`，本次在 `0x330000`，同样是 `0x1C0000`），并把启动标志和 BLE 绑定暂存切过去（`Setting boot`、`BLE bonds: keycmd(5) -> keycm1`），旧槽原样保留；两个槽的内容都与 `dist/keycmd-app.bin` 逐字节一致。之后再走串口 `--mode overwrite`，会写回 `keycmd` 槽并把启动标志和绑定暂存切回来（`BLE bonds: keycm1(5) -> keycmd`）。多余的槽请到 Launcher 的应用菜单删除，或在 Launcher 控制台发 `partition delete keycm1`（删后分区表为 `keycmd` @0x170000、`<free>` @0x330000，4928 KB）。两次验证中 NVS 设置（WiFi、LLM/STT Key、SSH 档案）、BLE 配对和槽内容（与 `dist/keycmd-app.bin` 逐字节一致）全部保留。OTA 列表默认按下载量排序（约 470 项），用 `[Refine Search]` → `Order by latest` 比翻列表快。
- **另一种装法（不用串口脚本）**：在 Launcher 菜单里选 `WUI` 用浏览器上传，或把镜像拷到 SD 卡从 Launcher 的 SD 菜单安装。两个注意点：① 文件用 app-only 镜像，不要用合并镜像；② 建议把文件命名为 `KeyCmd.bin` 或 `KeyCmd-<版本号>.bin`——Launcher 3.1.0 是按去掉版本号后的文件名主干（`keycmd`）来提示「更新到此槽」的，`keycmd-app.bin` 的主干是 `keycmdapp`，会被当成新固件另开一个槽（旧槽还在，需手动删）。`WUI` 页面已在实机上打开过（HTTP 200，登录 `admin` / `launcher`）；通过它浏览器上传和 SD 卡安装未实测（无 SD 卡可插；原理相同）。
- 上传前请关闭占用这个串口的其他程序（串口监视器、另一个脚本等），否则串口会打不开或收不到 `ACK`。

**第 4 步：等脚本结束，设备自动重启进入 KeyCmd。**

终端最后看到 `device: OK flashed, rebooting` 和 `result: OK` 就表示写入成功。Launcher 此时已把分区表改成：`keycmd` 槽在 `0x170000`，大小按 64 KB 对齐（全新安装现在的默认版是 `0x1C0000` = 1792 KB；如果是在已有槽上原位覆盖，就沿用原大小，例如旧大镜像留下的 `0x1D0000` = 1856 KB），并标成 `<-- BOOT`。以后每次上电，不按任何键，5 秒后也会自动进入 KeyCmd。

**第 5 步：验证屏幕。** 屏幕出现 `HID PASSTHROUGH` 主界面就成功了；如果 KeyMod 还没配对，会先显示 `Select KeyMod` 或 `Pairing / bonding`，按第 3 节配对后自动回到主界面。

**第 6 步（以后升级用）：先重新上电让启动画面出现，再覆盖写同一个槽。**

```sh
python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

`--mode overwrite` 只替换已有的 `keycmd` 槽，不会新增槽位，也不会动 NVS 里的 WiFi / API Key / 配对信息。实测升级后分区表仍只有一个 `keycmd` 槽（地址 `0x170000` 不变），KeyCmd 重启后 `bonding done ok=1` 无需重配、WiFi 自动 `got_ip`。如果设备之前是从 OTA 新建的 `keycm1` 槽启动的，同一条命令会写进 `keycmd` 槽并把启动标志和 BLE 绑定暂存切回 `keycmd`（`BLE bonds: keycm1(5) -> keycmd`），事后把多余的 `keycm1` 删掉即可（Launcher 应用菜单，或在 Launcher 控制台发 `partition delete keycm1`）。如果以后某个新镜像比旧槽大，Launcher 3.1.0 的 `overwrite` 会自动把旧槽删掉、按 64 KB 对齐在原位置重建一个更大的槽（后面有 4.7 MB 空闲区，本次 1,774,048 / 1,841,232 字节的镜像都不需要触发这条路径）。

> **方式 A 常见卡点**
> - `bootscreen seen: False`：设备当时不在启动画面。重新拔插 USB-C，看到启动画面后立即运行脚本。
> - `bootscreen seen: False` / `could not enter the Launcher menu`：设备当时不在启动画面，或自动启动计时器在按键生效前就到点了。重新插拔 USB-C（或在 KeyCmd 控制台发 `~sleep 1500`），启动画面一出现立刻重跑脚本。
> - `device: ERR Stream read timeout`：收到 `READY` 后第一块数据发得太早，被丢掉了（0 秒、1.5 秒都复现过）。请用最新版 `launcher/tools/lc_upload.py`（收到 `READY` 后默认等 3 秒再发第一块）；如果仍出现，加 `--start-delay-ms 4000` 重试。
> - 一直等 `READY` 或 `ACK` 超时：串口被其他程序占用，或线材接触不良；关掉其他串口程序、换根数据线，重新上电再跑。如果只传了约 20 KB 就超时、随后设备启动进了 KeyCmd，说明 Launcher 当时还停在启动画面、5 秒自动启动触发了（`nav SelPress` 被丢掉）；新版脚本会重发按键直到菜单横幅出现——重跑一次即可，或者改用上面的 OTA 方式。
> - 传到一半断了：重新上电再跑同一条命令即可；如果 `--mode firmware` 提示槽已存在或没有空间，就改用 `--mode overwrite`。
> - 装完想确认槽位：在 Launcher 启动画面/菜单时执行 `python3 launcher/tools/lc_cmd.py "partitions"`。全新安装现在的默认版应看到 `keycmd ... offset=0x170000 size=0x1C0000 (1792Kb) <-- BOOT`、`<free> offset=0x330000 ...`；在旧槽上原位覆盖则仍是 `size=0x1D0000 (1856Kb)`、`<free> offset=0x340000 size=0x4C0000 (4864Kb)`（图 2-7 是 2026-12-29 旧镜像安装时的输出，槽大小以实际为准）。
> - 以前装过自编 4 MB 单槽版（`dist/m5launcher-cardputer-4mb.bin`）：按 2.2 第 1 步的「分两段写」重烧官方 Launcher 3.1.0 即可切回官方布局，然后照第 2–5 步安装 KeyCmd；NVS 设置会保留（旧槽位残留数据在空闲区里，Launcher 会自动忽略）。自编版仍保留在 `launcher/` 作为离线/自编构建变体，原理见另一篇文章《给 M5Launcher 换一张 4 MB 大槽》。

### 2.3 方式 B：独立运行（手把手 2 步）

![方式 B 安装步骤](images/keycmd-manual-09-install-steps-B.webp)

*图 2-6：方式 B 全流程。一步烧写、重启直达；右侧是烧录成功的终端输出节选。*

**第 1 步：把合并镜像写到 `0x0`。**

```sh
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 dist/keycmd.bin
```

- `dist/keycmd.bin` 就是 `firmware.factory.bin`，1,839,584 字节（bootloader + 分区表 + boot_app0 + 应用），sha256 `3114422a…91130c`。 M5Burner 条目上传的是同一个文件的发布命名版 `dist/KeyCmd-v1.0.0-factory.bin`（详见 `docs/m5burner/M5BURNER.md`）。
- 也可以从源码直接编译上传：`PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer -t upload`。
- 成功时同样会看到 `Hash of data verified.` 和复位提示。

**第 2 步：重启，直接进入 KeyCmd。** 没有 Launcher 菜单，也不用等 5 秒：上电后屏幕先显示 `Select KeyMod` 扫描，或直接出现 `HID PASSTHROUGH`（已配对时约 2 秒回连）。

**想换回 M5Launcher？** 先按 2.2 第 1 步把官方 Launcher 3.1.0 烧到 `0x0`（想保留 WiFi / 配对等设置就用「分两段写」，不要整包覆盖），再按 2.2 第 2–5 步安装 KeyCmd。NVS 里的配置会自动沿用。

### 2.4 安装成功的标志：终端输出对照

![安装成功的终端输出](images/keycmd-manual-10-terminal-verify-official.webp)

*图 2-7：安装与验证输出示例（实机输出节选，耗时因机器而异）。上半部分 `lc_cmd.py "partitions"` 需要在 Launcher 启动画面或菜单时执行；下半部分是 `lc_upload.py` 的典型输出（官方 3.1.0 实测约 1 分钟）。*

**对照检查清单（方式 A）**：

- [ ] `lc_upload.py` 打印 `device: READY 1774048` → 数据全部发完 → `device: OK flashed, rebooting` → `result: OK`。
- [ ] `partitions` 输出里有 `keycmd  type=app subtype=ota_0  offset=0x170000  size=0x1C0000 (1792Kb)  <-- BOOT`（全新安装；原位覆盖旧的 `0x1D0000 (1856Kb)` 槽时沿用原大小），`Flash size: 8Mb`，后面跟着一段 `<free>` 空闲区（约 4.8 MB）。
- [ ] 重启后屏幕显示 `HID PASSTHROUGH`（或正在扫描/配对），顶栏显示 `KM` 和绿点。
- [ ] 串口日志（115200）出现 `[km] bonding done ok=1`、`[km] ready rssi=... mtu=247`；WiFi 配置后出现 `[wifi] got_ip ...`。

**方式 B** 的检查更简单：`esptool` 打印 `Hash of data verified.`，重启后屏幕直接出现 KeyCmd 主界面或扫描页即可。

### 2.5 首次开机之后：5 步进入工作状态

1. **等它连上 KeyMod**：上电自动扫描 8 秒内找到 KeyMod；首次会显示 `Pairing / bonding`，配对码由 Cardputer 自动输入，等几秒进入 `HID PASSTHROUGH`。
2. **试一下键盘**：在 Cardputer 上打几个字，看被控主机是否收到（连的是哪台主机由 KeyMod 的 USB 决定）。
3. **进菜单看看**：按 `Fn+Tab`，顶部出现 `1 HID  2 MACRO  3 INFO  4 SSH  5 AGENT` 标签栏（见第 4 节）。
4. **（可选）配 WiFi 和 LLM**：按 `5` 进 AGENT → 选 `WiFi config` 填 SSID/密码 → 选 `LLM config` 填 API URL / Model / Key（见 10.3、10.4）。
5. **回到键盘透传**：按 `1`（或再按一次 `Fn+Tab`）回到 HID，开始正常使用。

---

## 3. 连接 KeyMod（蓝牙）

![连接 KeyMod 的流程](images/keycmd-manual-11-ble-flow.webp)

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
- 配对总失败：KeyMod 配对槽可能满了或有残留旧配对，先在 KeyMod 端清除配对，再在串口控制台执行 `~forget` 后重新扫描（见第 12 节）。
- 如果串口日志出现 `[km] security timeout`：说明 15 秒内安全握手未完成，KeyCmd 会断开并回到扫描；重新上电或按 `R` 再试一次。
- 之前一直能连、现在 Cardputer 却扫不到 KeyMod（而手机能连上）？先确认没开 ExtKbd：INFO 页若显示 `ExtKbd ON ...`（或开机在倒计时 `ExtKbd kbd=0 BLE in Ns`），说明 BLE 扫描已停、要留给手机 App，Cardputer 扫不到是正常的；在 INFO 页按 `h` 关掉并重启即可（见 5.2 节）。

---

## 4. 五个页面与基本操作

![五个页面地图](images/keycmd-manual-12-tabs-map.webp)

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

> **菜单不需要先连上 KeyMod**（2026-12-30 起）：在 `Select KeyMod` 扫描页按 `Fn+Tab` 也能直接进菜单（底栏提示 `Fn+Tab:menu`），可以先配 WiFi / LLM；后台自动扫描和回连照常进行，连上后仍停在当前页面。ExtKbd 模式下没有 KeyMod 链接也能用菜单（见 5.2 节）。

> **重要**：菜单模式下按键只给 KeyCmd 界面用，**不会**发给被控主机；想打字给目标机，先按 `1` 回到 HID 透传。

---

## 5. 不用拇指键盘：手机网页键盘与 USB 外接键盘

Cardputer-Adv 的拇指键盘小巧，但遇到 **WiFi 密码、API Key、SSH 密码、长任务** 时就很折磨：大小写、符号要切 Fn 层，屏幕上还看不出输对没有。**2026-12-30 新增**两种把文字送进 KeyCmd 的方式——它们和机身键盘走同一条输入通道，**只会往当前打开的文本框里填字符**，不会误触菜单热键：

| | 5.1 手机网页键盘 | 5.2 USB 外接键盘（USB Host） |
| --- | --- | --- |
| 怎么打字 | 手机浏览器打开 Cardputer 屏幕上的网址，打字 / 粘贴 | KeyMod 经 OTG 转接头反向插到 Cardputer 的 USB-C 口，用手机 KeyCmd App 或普通 USB 键盘打字 |
| 需要什么 | Cardputer 已连 WiFi + 同一局域网的手机 | USB-C OTG 转接头 + `extkbd` 版固件 |
| 能输入到哪 | 文本框：WiFi / LLM / STT 配置、Agent 任务、SSH 账号与终端、本地回显终端 | 同左，另外菜单按键也与机身键盘完全等价 |
| 限制 | 仅可打印 ASCII；字段有长度上限 | 开启期间 USB-C 串口消失、BLE 不扫描 KeyMod |
| 固件 | 默认版和 extkbd 版都带 | 只有 `dist/keycmd-extkbd*.bin` 带 |

> **顺带修掉一个老坑：菜单不再要求先连上 KeyMod。** 开机扫描时在 `Select KeyMod` 画面直接按 `Fn+Tab` 就能进菜单（屏幕底栏提示 `w/s:sel Ent:conn R:scan Fn+Tab:menu`），可以先把 WiFi / LLM 配好；后台的自动扫描与回连照常进行，连上后也不会把你踢出当前页面。以前“没连 KeyMod 就进不了 LLM config”的情况没有了。

### 5.1 手机网页键盘（WiFi，默认固件就有）

![Web keyboard 页实机截图](images/keycmd-manual-shot-webkbd.webp)

*图 5-1：INFO 页按 `w` 打开的网页键盘页（实机截屏，IP 已打码）。大号绿字是 Cardputer 的 IP，黄字是本次开机的路径 `/w/<token>`，下面依次是端口与计数、当前聚焦的文本框。*

**先看四步全流程（图 5-2）**：进菜单 → INFO 页按 `w` → 抄下屏幕上的网址 → 手机打开网址、先在 Cardputer 上选好文本框，再在手机上发送。

![手机网页键盘四步流程](images/keycmd-manual-24-webkbd-steps-v2.webp)

*图 5-2：手机网页键盘四步流程（实机截屏 + 编号提示，顺着 ①→②→③→④ 的箭头看）。① 扫描页底栏最后一项 `Fn+Tab:menu` 进菜单（没连 KeyMod 也行）；② 按 `3` 切到 INFO 页，底栏第三行开头的 `h:ext w:web kbd` 表示按 `w`；③ 屏幕显示 IP 与本次开机的 `/w/<token>`（IP 已打码）；④ 手机浏览器打开该网址，先在 Cardputer 上按 `Enter` 进入文本框再发送。*

**第 1 步：让 KeyCmd 连上 WiFi。** 网页键盘要从手机上访问 Cardputer，前提是它已经联网：`Fn+Tab` 进菜单 → 按 `5` 到 AGENT → `w`/`s` 选 `WiFi config` → `Enter` → 填 SSID / Password → `[ Save & connect ]`（详见 10.4 节）。**注意：第一次配 WiFi 时网页键盘还用不了（它自己依赖 WiFi）**，这一步请用机身键盘，或者先做 5.2 节的 USB 外接键盘。

**第 2 步：在 Cardputer 上打开网页键盘页**（对照图 5-2 的 ①→②）。`Fn+Tab` 进菜单 → 按 `3` 切到 INFO 页 → 按 **`w`**。屏幕显示（图 5-1）：

- 大号绿色 IP（例如 `192.168.x.y`）和大号琥珀色路径 `/w/<token>`。**token 是每次开机用 `esp_random()` 随机生成的 6 位十六进制**，重启后就会变，以屏幕为准。
- `port 80  typed N  queued Q  req R`：已键入字符总数 / 待注入队列 / 请求数。
- `field: <字段名> (长度)` 或 `field: none - open a text field`：当前有没有文本框处于编辑状态。
- 底栏 `w/Esc: back  phone types into KeyCmd`：再按 `w` 或 `Esc` 返回 INFO 页。

> WiFi 还没连上时，这一页会显示 `WiFi: off` 或 `WiFi: connecting...`，并提示先去做 WiFi config；服务器没起来则显示红字 `web kbd server NOT listening`。

**第 3 步：手机打开同一局域网内的网址。** 在手机浏览器输入 `http://<IP>/w/<token>`（例如 `http://192.168.20.50/w/7ce042`，照屏幕上的抄）。页面从上到下是：

- **状态条**：`<字段名> · N chars · Q queued`，每 1.5 秒自动刷新；没聚焦文本框时显示 `no text field focused on the Cardputer`，连不上显示 `connection lost`。
- **单行输入框**（提示语 `type or paste here`，可粘贴，也可调用手机密码管理器自动填充）+ **`Send`** 和 **`Send + Enter`** 两个按钮。在输入框里按手机键盘的回车等于点 `Send`（只发文字，不发 Enter 键）。
- **一排特殊键**：`Esc`、`Tab`、`⌫`（Backspace）、`Del`、`←` `↑` `↓` `→`、`Enter`（宽按钮）。
- 底部一行提示：先在 Cardputer 上打开文本框，只接受可打印 ASCII。

![手机网页键盘页界面标注](images/keycmd-manual-25-webkbd-phone-annotated.webp)

*图 5-3：手机网页键盘页标注（用固件内嵌 HTML 页面渲染；状态条以聚焦 `API Key` 为例）。① 状态条 `<字段名> · N chars · Q queued`，每 1.5 秒刷新；② 单行输入框，可粘贴、可调起手机密码管理器；③ `Send` 只发文字，`Send + Enter` 发完再按一次完成键；④ 特殊键一排 `Esc` / `Tab` / `Backspace` / `Del` / 方向键 / `Enter`；⑤ 发送日志与页脚提示。*

**第 4 步：先在 Cardputer 上打开目标文本框，再在手机上输入。** 例如 `5` AGENT → `s` 选 `LLM config` → `Enter` → 选 `API Key` → `Enter` 进入编辑（光标 `_` 出现）。此时 Cardputer 的网页键盘页会变成 `field: API Key (0)`，手机状态条也会显示 `API Key`。在手机上打完点 `Send`，字符立刻出现在 Cardputer 的输入框里；`Send + Enter` 等于打完再按一下完成键。`⌫`、方向键、`Esc`（取消还原）、`Enter`（完成保存）都点手机上的按钮即可。

**能输入到哪些地方**（与 5.2 共用同一份“文本上下文”清单，以 `field:` 显示的为准）：

| 位置 | `field:` 显示 |
| --- | --- |
| Agent → WiFi config → 编辑 SSID / Password | `WiFi SSID` / `WiFi password` |
| Agent → LLM config → 6 个字段 | `API URL` / `Model` / `API Key` / `STT URL` / `STT Model` / `STT Key` |
| Agent → Task 编辑 | `Agent task` |
| SSH → 编辑 Host / Port / User / Pass | `SSH host` / `SSH port` / `SSH user` / `SSH password`（`Prof` 与 `OS` 行是列表/循环切换，不是文本框） |
| SSH 已连接（`SSH:CONNECTED`）的终端 | `SSH terminal` |
| SSH 页按 `o` 打开的本地回显终端 | `SSH local shell` |

**规则与边界**：

- **只有聚焦在文本框时才接收**。没有打开任何文本框时服务器直接拒绝，手机日志显示 `not sent: focus a text field on the Cardputer first`，队列同时清空。所以在 HID 透传页、菜单导航页上，手机发来的字符**不会**触发 `h`、`r` 之类热键，也不会转发给被控主机。
- **仅可打印 ASCII**：中文等非 ASCII 字符被丢弃并计数（手机日志 `sent N char(s) (M skipped)`）；`\n` 当 Enter、`\t` 当 Tab。单次最多 200 字符。
- 各字段有自己的长度上限（SSID 32、WiFi 密码 63、LLM/STT 字段 120、Agent task 90），超出的部分进不了字段。
- **每个 URL 都必须带 token**：token 不对返回 `403`；每次重启 token 都会变，看 Cardputer 屏幕上的最新值。
- 局域网明文 HTTP（堆内存不够同时跑 BLE + WiFi + TLS 服务端），不要在不可信的公共网络上用；最多 3 个并发连接，空闲 12 秒自动断开。服务器随 WiFi 拿到 IP 自启、掉线即停，同一次开机内重连 WiFi 后 token 不变。
- 串口日志前缀是 `[webkbd]`，台架命令见第 12 节。

> **验证状态（2026-12-30，实机）**：默认版固件在 Cardputer-Adv 上已验证——开机自动联网启动服务（`~webkbd` → `running=1 ip=… token=…`）；同局域网 `GET /w/<token>` 返回 200（页面 3,815 字节），`GET /s/<token>` 返回 `{"ctx":"","len":0,"q":0,"ch":0}`，错误 token 返回 403；在完全没连 KeyMod 的情况下 `Fn+Tab` 进菜单 → `5` AGENT → `LLM config` → 编辑 `API URL`，从网页发 `ABC` 后字段长度 43 → 46，`Esc` 取消后还原为 43。**尚未实测**：真机手机浏览器实际打字、密码管理器自动填充、用网页键盘填 WiFi 密码（需要你手机上走一遍）。

### 5.2 USB 外接键盘（USB Host 模式，extkbd 版固件）

**思路**：把方向反过来。KeyMod 平时是插在被控主机上的 USB 键鼠；现在经 **USB-C OTG 转接头**（C 公 → A 母，对应 KeyMod Plus 的 USB-A 插头）插到 Cardputer-Adv 自己的 USB-C 口上，Cardputer 的 ESP32-S3 作为 **USB Host** 把 KeyMod 枚举成一副标准 USB HID 键盘。于是手机 KeyCmd App（经 BLE 连 KeyMod）或任何普通 USB 键盘打出来的字，就输入到 Cardputer 上的 KeyCmd 里。**KeyMod 固件不用改。**

![USB 外接键盘接线示意与 INFO 页标注](images/keycmd-manual-26-extkbd-wiring-v2.webp)

*图 5-4：USB 外接键盘接线与 INFO 页标注。上方为接线流程：手机 KeyCmd App →BLE→ KeyMod（USB-A 公头）→OTG 转接头（C 公 → A 母）→ Cardputer-Adv 的 USB-C（Host）；下方为 INFO 页实机截屏（内网地址已打码）：① `Fn+Tab` 进菜单后按 `3` 切到 INFO；② `ExtKbd` 状态行（图中为关闭状态 `ExtKbd OFF h:toggle USB host`）；③ 底栏第三行 `h:ext w:web kbd z:sleep->launcher` —— `h` 开关 USB 外接键盘，`w` 进 5.1 节的网页键盘页，`z` 深睡 2 秒后唤醒到 M5Launcher 启动画面（见 8.1 节）。*

> **固件选择（重要）**：外接键盘要刷单独的 `extkbd` 版固件（编译环境 `m5stack-cardputer-extkbd`，`-DKEYCMD_EXT_KBD=1`）。默认版固件不含 USB Host 协议栈，INFO 页显示 `ExtKbd n/a (extkbd build)`，按 `h` 无效；默认版仍带 5.1 的网页键盘。
>
> - **方式 B（独立版）**：把 `dist/keycmd-extkbd.bin` 烧到 `0x0` 即可（1,906,768 字节，sha256 `f4a81814…56d69f`）。
> - **方式 A（M5Launcher）**：直接把 `dist/keycmd-extkbd-app.bin`（1,841,232 字节，sha256 `7f0ed186…120483`）装进 Launcher 槽即可——它比官方 `keycmd` 槽（`0x1D0000` = 1,900,544 字节）小 **59,312 字节**，装法同 2.2 节，把命令里的文件名换成 `dist/keycmd-extkbd-app.bin`、`--name` 仍可用 `KeyCmd`（装进同一个槽；想和默认版并存就换一个 `--name`，例如 `KeyCmdX`，避免都简写成同一个槽名 `keycmd`）。<br>历史说明：在精简编译选项之前，extkbd 镜像曾达 1,970,928 / 1,984,608 字节，装不进 1.9 MB 槽，当时需要把分区表里的 `keycmd` 槽改大为 `0x200000` 再用 esptool 写入；现在不需要了，直接走 Launcher 即可。

**第 1 步：接好线，打开开关**（对照图 5-4 下方 ①②③）。`Fn+Tab` 进菜单 → `3` INFO → 按 **`h`**。INFO 页那一行会随状态变化（图 5-5）：

| 屏幕显示 | 含义 |
| --- | --- |
| `ExtKbd n/a (extkbd build)` | 当前是默认版固件，用不了外接键盘，去刷 extkbd 版 |
| `ExtKbd OFF h:toggle USB host` | extkbd 版，Host 模式关闭（正常状态） |
| `ExtKbd ON  kbd=0 keys=0 h:off`（琥珀色） | Host 已启动，还没枚举到 USB 键盘（查转接头 / 线） |
| `ExtKbd ON  kbd=1 keys=N h:off`（绿色） | 已枚举到 USB 键盘，`kbd=1`；`keys` 是收到的按键数 |
| `ExtKbd kbd=0 BLE in 11s h:off`（琥珀色） | 开机时 `pref=1` 自动进入 Host，12 秒内没等到 USB 键盘就自动回退（见下） |

![ExtKbd 状态行对照与 12 秒回退时间线](images/keycmd-manual-27-extkbd-states.webp)

*图 5-5：INFO 页 `ExtKbd` 状态行 5 种状态（按屏幕原样配色重绘）与含义；底部是开机 `pref=1` 自动进入 Host 时的 12 秒回退时间线——`0–12 s` 内枚举到键盘就变绿，`12 s` 仍无键盘就清 `pref=0` 并重启回 BLE + 串口模式。*

- 按 `h` 打开时：保存 `pref=1` 到 NVS、**停止 BLE 扫描并断开 KeyMod**（KeyMod 的 BLE 此时要留给手机的 KeyCmd App）、启动 USB Host、切到没有 KeyMod 链接也能用的 INFO 菜单页。
- 再按一次 `h`：保存 `pref=0` 并**自动重启**，回到正常的 BLE + USB 串口模式（USB Host 没法不重启就把 USB-C 口还给串口）。

**第 2 步：用手机 KeyCmd App 连 KeyMod，然后打字。** 手机连上 KeyMod 后，先在菜单里打开目标文本框（`5` AGENT → `s` 选 `LLM config` → `Enter` → 选 `API Key` → `Enter`），再用手机打字。外接键盘是一副完整键盘：字母数字符号、`Enter`、`Esc`、`Backspace`、`Tab`、`Del`、空格、方向键都能用；`Ctrl` / `Shift` / `Alt` 与机身键盘相同，右 `Alt` 相当于 `Opt`；`Win`/`Cmd`（GUI）相当于机身键盘的 `Fn`——所以 **`GUI+Tab` 就是 `Fn+Tab`**，在菜单 ↔ HID 透传之间切换（ExtKbd 开着且没有 KeyMod 链接时就在菜单内切换）。在菜单导航页上用它和机身键盘完全等价：`5` Agent、`w`/`s` 选择、`Enter` 打开/编辑。

**开机自动进入与 12 秒自动回退（防“锁死”）**：`pref=1` 时每次开机都会自动进 Host 模式。如果此时 USB-C 口上并没有 USB 键盘（比如 KeyMod 还插在电脑上），BLE 不扫描、USB 串口也消失，两边都够不着。所以加了保护：**开机自动启动后 12 秒内没有枚举到任何 USB 键盘，就把 `pref` 清回 0 并重启回 BLE + USB 串口模式**，这 12 秒屏幕显示琥珀色倒计时。一旦枚举到过键盘（`kbd=1`），之后拔掉也不回退；**手动按 `h` 打开的不触发自动回退**。

**限制与注意事项**：

- Host 模式期间 USB-C 口就是 Host 口：**USB-C 串口控制台、`llm_bridge.py` 串口兜底、esptool 刷机都不可用**（要用请先在 INFO 页按 `h` 关掉，或把 USB-C 插回电脑）。按 `h` 关掉会重启；实测从 Host 模式热重启后，USB-Serial-JTAG 串口要**把 USB-C 物理拔插一次**才会重新枚举。
- 开着 ExtKbd 时 Cardputer 自己扫不到 KeyMod 是**正常**的：KeyMod 的 BLE 中心槽只有 1 个，要留给手机 App。
- HID 透传页上外接键盘的按键会被丢弃（不会转发给 KeyMod）；想给被控主机打字请用机身键盘，或让手机 KeyCmd App 直接连 KeyMod。
- **别在 INFO 页盲打**：那里 `h` 就是 ExtKbd 开关（会重启），`w` 开网页键盘页，`z` 弹深睡确认框（再按 `Enter` 就深睡），`s`/`e`/`q` 等字母是命令。只有进入文本框编辑后，字母才会作为文字输入。
- 代价：extkbd 版静态 RAM 多约 32 KB（98 KB → 130 KB）、Flash 多约 67 KB，BLE + WiFi + TLS 同时用时的堆余量更小（串口 `~extkbd` 可看 `heap=` / `max=`）；只接管以 boot 协议枚举的 HID 键盘接口。

> **验证状态（2026-12-30，实机 + 台架）**：已验证——extkbd 版固件能正常启动（`~extkbd` → `hw=1`）；用台架注入 USB HID 报告验证了完整输入链路（`GUI+Tab` 进菜单 → `5` Agent → 进 LLM config 编辑 API URL → 输入 `abC -=` → `Backspace` → `Esc` 取消）；`~extkbd on` 能保存 `pref=1`、停 BLE、启动 Host 并让 USB-C 串口消失（符合预期），此时 WiFi 网页键盘仍可访问；12 秒无键盘自动回退实测生效（`pref` 清回 0 并重启回 BLE 模式，BLE 重新连上 KeyMod，串口物理拔插一次后恢复）。**尚未实测**：KeyMod 经 OTG 转接头在真实硬件上的枚举（INFO 页应变成绿色 `ExtKbd ON  kbd=1`）以及手机 App 经它向 KeyCmd 打字——这条路径等实际接上转接头后再补验证记录。

### 5.3 两种方式怎么选

- **只想把 WiFi 密码 / API Key / SSH 密码 / 长任务粘贴进去，手边只有手机**：用 **5.1 手机网页键盘**。不需要额外硬件，默认固件就有；前提是 Cardputer 已经连上 WiFi（第一次配 WiFi 本身还得靠机身键盘或外接键盘）。
- **要按菜单键、终端命令，或现场没有 WiFi**：用 **5.2 USB 外接键盘**。代价是 OTG 转接头 + `extkbd` 版固件，而且开启期间没有 USB 串口。
- **两个可以同时用**（extkbd 版固件）：Host 模式不影响 WiFi，网页键盘的 `/w/<token>` 照常工作；但两个入口都在 INFO 页——`w` 开网页键盘页，`h` 开关 ExtKbd，按键前先看清屏幕在哪个页面。

---

## 6. HID 透传与鼠标

### 6.1 键盘直通

在 `HID PASSTHROUGH` 画面下（见图 1-3），在 Cardputer 上按键，输入会经蓝牙发给 KeyMod，由其模拟成 USB 键盘发给被控主机。`Ctrl`、`Opt`、`Fn`、`Shift` 等组合键按 Cardputer 键位生效。**验证方法**：连好 KeyMod 后，把光标放到被控主机的文本编辑器里，在 Cardputer 上打一句话，能出现就说明链路通了。

### 6.2 鼠标控制（三种方式）

![鼠标控制的三种方式](images/keycmd-manual-13-mouse-modes.webp)

*图 6-1：三种进入鼠标层的方式和各自适用场景。*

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

![鼠标层实机画面](images/keycmd-manual-shot-mouse-layer.webp)

*图 6-2：鼠标模式实机截屏：顶部显示 `KM -55dB`，大字 `MOUSE LAYER`，下方提示 `Ctrl:L  Opt:R  z/x/c:left/mid/right  w/s:wheel`。*

### 6.3 灵敏度与方向（进阶）

在串口控制台输入以下命令（写入 NVS，重启仍生效）：

```text
~gyro sens <1-100>     设置灵敏度（默认 14 像素/度）
~gyro inv x            翻转 X 轴方向
~gyro inv y            翻转 Y 轴方向
```

---

## 7. MACRO：宏

![宏流程与语法](images/keycmd-manual-14-macro-flow.webp)

*图 7-1：宏的加载、选择、运行、维护流程，以及示例脚本和常用语法。*

**手把手运行一次内置宏**：

1. 按 `Fn+Tab` 进菜单，再按 `2` 切到 `MACRO` 页。
2. 用 `w`/`s` 移动选中项（内置两个宏：`hello`、`terminal`）。
3. 按 `Enter` 运行，屏幕显示进度条逐步执行。
4. 想中止按 `x`；按 `l` 重新加载脚本；按 `t` 运行自检。

**用自己的脚本**：把 FAT32 格式的 microSD 卡插入 Cardputer，在卡上建 `/macros/` 目录，把脚本存成 `*.txt`（例如 `/macros/hello.txt`），按 `l` 重新加载后就会出现在列表里。无卡时只用内置宏。（注：microSD 读取路径已实现，但尚未在样机上插卡实测。）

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

## 8. INFO：状态、媒体键与回 M5Launcher

![INFO 页标注](images/keycmd-manual-15-info-annotated-v2.webp)

*图 8-1：INFO 页实机截屏与编号说明。*

| 编号 | 显示 | 说明 |
| --- | --- | --- |
| ① | `KeyMod fw6  USB:ON  LED:0/0/0` | KeyMod 上报的固件版本、被控 USB 状态、LED 状态 |
| ② | `BLE-Eth v1 c2 f246 [Tun SSH Ack Win]` | BLE-Eth 能力四元组：版本、最大连接数、最大分片、四项能力标志；SSH 依赖它，缺少时升级 KeyMod 固件 |
| ③ | `Saved target 192.168.20.2:22 OFF` | 保存的默认 SSH 目标与端口，后面的 OFF 是当前状态 |
| ④ | `BLE bond : 1 / 8 slot(s) used` | 已占用的 BLE 配对槽位 / 总数；按 `s` 重新查询 |
| ⑤ | `ECM IP : press e to query` | 按 `e` 查询 BLE-Eth 网络链路信息 |
| ⑥ | 底部三行提示 | 第一行：`s` 查配对槽位、`e` 查 BLE-Eth 信息、`-`/`=` 音量减/加、`0` 静音；第二行：`p` 播放/暂停、`[`/`]` 上一曲/下一曲、`k`/`j` 亮度加/减；第三行：`h:ext` 开关 USB 外接键盘（extkbd 版）、`w:web kbd` 打开手机网页键盘页、`z:sleep->launcher` 深睡 2 秒后唤醒回 M5Launcher 启动画面（见 8.1 节） |
| ⑦ | `ExtKbd OFF h:toggle USB host` | 外接键盘（USB Host）状态行：`OFF` 未开；`ON kbd=1 keys=N` 已枚举到 USB 键盘；`ON kbd=0` 还没枚举到；开机倒计时 `ExtKbd kbd=0 BLE in Ns`；默认版固件显示 `ExtKbd n/a (extkbd build)`（见 5.2 节） |
| ⑧ | `Web keyboard (phone browser)` | 按 `w` 后整页显示的网页键盘页：大号 IP 与 `/w/<token>`、请求计数、当前聚焦文本框；再按 `w` 或 `Esc` 返回（见 5.1 节） |
| ⑨ | `Sleep -> M5Launcher` 确认框 | 按 `z` 后弹出的琥珀色边框确认框：`2 s black, then the Launcher bootscreen appears.`、`Enter: sleep   Esc: cancel`，底栏 `deep sleep 2 s -> wake into Launcher`；按 `Enter` 执行深睡，`Fn+Esc` 或其他任意键取消（见 8.1 节） |

按 `1`–`5` 可直接切到其他页面；菜单模式下按这些媒体键只影响被控主机，不会改变 Cardputer 自己的音量。`h` 只在 extkbd 版固件生效；`w` 打开的网页键盘页和 `z` 深睡回启动器在两种固件里都有。

### 8.1 回 M5Launcher：深睡入口（2026-12-30 新增）

![回 M5Launcher：Info 页深睡入口](images/keycmd-manual-32-sleep-launcher.webp)

*图 8-2：Info 页按 `z` → `Enter`，深睡 2 秒后唤醒，经过 M5Launcher 启动画面进入 Launcher 菜单或自动回到 KeyCmd。① 确认框为实机截屏；② 深睡屏与 ③ 启动画面按屏幕文字和串口输出重绘（非实拍）；底部为 `~sleep 1500` 实测串口日志。*

**为什么需要它**：M5Launcher 的启动画面只在**上电**或**深睡唤醒**（启动原因 12，`ESP_RST_DEEPSLEEP`）时由 Launcher 的启动钩子显示；从 KeyCmd 里普通重启（串口 `reboot`、按 `h` 开关 ExtKbd 触发的重启）是软复位，Launcher 不会出现，直接回到 KeyCmd（见 11 节与 FAQ）。想进 Launcher 菜单装别的 App 或切换 App 时，以前只能拔插 USB-C 重新上电；现在在 INFO 页按两下键就行。

**操作（两种固件都有）**：

1. `Fn+Tab` 进菜单 → 按 `3` 切到 INFO 页。
2. 按 `z`，屏幕弹出琥珀色确认框 `Sleep -> M5Launcher`（图 8-2 ①）。按 `Enter` 执行；按 `Fn+Esc`（或其他任意键）取消，回到 INFO 页。
3. 按 `Enter` 后屏幕显示 `SLEEPING...`，约 0.35 秒后背光关掉（看起来全黑），2 秒后定时器到点自动唤醒。串口先打印 `[sleep] 2000 ms -> deep sleep; wake is a deep-sleep reset (M5Launcher bootscreen)`；深睡期间 USB 串口断开，唤醒后重新枚举。
4. 唤醒是一次**深睡复位**：方式 A（带 M5Launcher）会先经过 Launcher 启动画面（图 8-2 ③）。启动画面这 5 秒内按什么键，结果不同：

| 启动画面 5 秒内 | 结果 |
| --- | --- |
| 按 `Enter` 或 `G0`（机身侧键） | 进入 **Launcher 菜单**：`w`/`s` 选 App、`Enter` 启动，也可以在这里升级 KeyCmd 或安装其他 App |
| 按数字键 `1`–`9` | 直接启动对应槽位的 App（装了多个 App 时） |
| 按其他键 | 只装了一个 App（通常只有 KeyCmd）就直接启动它；装了多个 App 会弹出 App 选择列表 |
| 什么都不按 | 5 秒后自动启动当前启动项，也就是 keycmd 槽里的 KeyCmd |

**方式 B（独立版）**没有 Launcher，唤醒后直接回到 KeyCmd，效果等同一次重启。

**实测（2026-12-30，M5Launcher 3.1.0，default 与 extkbd 两种固件）**：

| 项目 | 结果 |
| --- | --- |
| 触发深睡 → 串口 `[sleep] ...` | 立即打印（`~sleep 1500` 时为 `1500 ms`） |
| 唤醒 → 启动画面第一行 `Press the button to enter the Launcher!` | 约 1.06 s（`~sleep 1500` 实测） |
| 启动画面窗口 | 5 s（`bootTimer` 默认 4）；窗口内每 ~0.5 s 重复打印一次 `Press the button to enter the Launcher!` |
| 不按键 → 回到 KeyCmd | 约 6.5 s；串口出现 `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12` 和 `[boot] KeyCmd v1.0.0 (default build)`（extkbd 版为 `(extkbd build)`） |
| 进入 Launcher 菜单 | 台架验证：从第一行启动画面出现起每 ~150 ms 发一次串口 `nav SelPress`，进入菜单并停在菜单（可见 `Type 'help' for Serial commands.`、`Backing: Folder = /`），不会 5 秒后自动启动；真机按 `Enter`/`G0` 走同一条 `SelPress` 路径（`check(SelPress)`），尚未由人手实按 |
| 配置与回连 | NVS 不丢（WiFi / LLM / SSH 档案 / 配对）；唤醒后 KeyMod 自动回连（`[km] bonding done ok=1`） |

**注意**：

- `z` 只在菜单的 INFO 页生效；HID 透传页按 `z` 只是把字母 `z` 发给被控主机。
- 深睡时背光关掉、面板保持最后一帧，所以看起来全黑；唤醒后亮度恢复正常（70）。
- USB-C 串口在深睡时消失、唤醒后重新枚举：电脑上的串口工具 / `lc_upload.py` / 台架脚本需要重新打开串口（macOS 上设备名可能变化，以 `ls /dev/cu.usbmodem*` 为准）。
- 台架脚本想在启动画面进 Launcher 菜单：串口 `nav SelPress` 是电平触发、Launcher 的输入任务约每 75 ms 清一次标志，单发一次或快发往往无效；需按上表的方式重复发。真机直接按 `Enter` 或 `G0`。
- 串口控制台有等价命令 `~sleep [ms]`（默认 2000 ms，范围 200–60000），不弹确认框，直接深睡；台架测试用 `~sleep 1500` 之类缩短黑屏时间，见第 12 节。

---

## 9. SSH：通过 KeyMod 的 BLE-Eth 隧道连终端

![SSH 流程与终端操作](images/keycmd-manual-16-ssh-flow.webp)

*图 9-1：SSH 连接流程、终端键位速查，以及本地回显终端实机截图。*

**前提**：KeyMod 固件支持 BLE-Eth 隧道（否则提示 `SSH unavailable — KeyMod fw lacks BLE-Eth tunnel (reply 0xD0). Update KeyMod firmware for SSH.`）；被控主机（或可达的网络）开着 sshd。只支持密码认证，不支持密钥登录。

### 9.1 填写连接信息（表单有 7 行）

![SSH 表单标注：Prof 与 OS 行](images/keycmd-manual-28-sshprof-form-annotated.webp)

*图 9-2：SSH 表单界面标注（实机截屏，演示档案 10.0.0.x）。① 顶部状态 `ready`；② `Prof` 行 = 当前正在编辑的档案；③ `Host / Port / User / Pass` 四个文本框；④ `OS` 行 = 目标系统类型（按 Enter 循环）；⑤ `Connect` 行 = 一键连接；⑥ 底栏按键提示随选中行变化。*

1. 按 `Fn+Tab` 进菜单，再按 `4` 切到 `SSH` 页。表单从上到下是 **`Prof / Host / Port / User / Pass / OS` 六行 + `Connect` 行**；第一行 `Prof` 显示“当前档案序号/总数 用户名@主机”。
2. 用 `w`/`s` 选择行，`Enter` 按行做不同的事：
   - **Host / Port / User / Pass**：进入编辑（`Enter` 完成，`Fn+Esc` 取消并还原，`Backspace` 删字符）。改动在按 `Enter` 确认后写回当前档案并保存到 NVS，下次开机还在。
   - **OS**：不进入编辑，而是每按一次 `Enter` 循环切换目标系统类型：`Linux → Windows → macOS → BSD → Other → Linux`，绿色显示当前值。
   - **Prof**：打开档案列表（见 9.2 节）；**Connect**：直接连接。
   - 默认值：Host `192.168.20.2`、Port `22`、User `root`、Pass 为空、OS `Linux`。
3. 选 `Connect` 按 `Enter`，或直接在页面按 `c` 发起连接。
4. 本地回显测试：在 SSH 页按 `o`，不需要 KeyMod，进入纯本地终端自测（见图 9-1 左下）；注意它会先关闭已有的 SSH 会话。
5. 密码又长又复杂时别用拇指键盘硬戳：按第 5 节用手机网页键盘（`field:` 显示 `SSH password`）或 USB 外接键盘来填——`Prof` 和 `OS` 两行不是文本框，用机身键盘切就行。

> 密码是明文保存在设备 NVS 里的（ESP32 常见做法），请妥善保管设备。

### 9.2 SSH 档案：多组账号 + 目标 OS 类型（2026-12-30 新增）

一台 Cardputer 常常要连好几台机器：家里的 Mac mini、机房的 Linux 服务器、Windows 主机、路由器……以前 SSH 页只能存一套账号，换一台就要重填一遍。现在 SSH 页可以**保存最多 8 条档案**，每条包含 `Host / Port / User / Pass` 和**目标 OS 类型**，用 `p`（或 `Prof` 行）打开列表一键切换、直接连接；原来的单条配置在升级后自动变成第 1 条档案，不用重填。

**先看四步全流程（图 9-3）**：进 SSH 页 → `p` 打开档案列表 → `w/s` 选档案、`Enter` 连接 → 需要改就 `e` 回表单，`OS` 行 `Enter` 切换系统类型。

![SSH 档案四步流程](images/keycmd-manual-29-sshprof-steps.webp)

*图 9-3：SSH 档案四步流程（实机截屏 + 编号提示，顺着 ①→②→③→④ 的箭头看；截图为演示档案 10.0.0.x）。① 按 `4` 进 SSH 页，`w/s` 选到 `Prof` 行；② 按 `p`（或 `Enter`）打开 `SSH profiles` 列表；③ `w/s` 选档案，`Enter` 或 `c` 直接连接它；④ `e` 载入表单编辑，选中 `OS` 行按 `Enter` 切换目标系统类型（图中 Linux → Windows）。*

#### 档案列表（按 `p` 打开）

![SSH 档案列表标注](images/keycmd-manual-30-sshprof-list-annotated.webp)

*图 9-4：SSH 档案列表界面标注。① 标题 `SSH profiles 7/8` = 已存 7 条 / 上限 8 条；② 右上角 `p/Esc:back` 返回表单；③ 每行 `序号 user@host[:port]`（端口 22 省略）；④ 右侧绿字 = 目标 OS 类型；⑤ `>` 高亮行是光标所在；⑥ 底栏按键提示（删除前会变琥珀色 `Press d again: delete #N`）。*

| 按键 | 在哪里 | 作用 |
| --- | --- | --- |
| `w` / `s` | 表单 / 列表 | 移动光标；列表里循环选择，超过 6 条自动翻页 |
| `Enter` | 表单 | `Prof` 行开列表 · `OS` 行切换系统类型 · `Host/Port/User/Pass` 进入编辑 · `Connect` 行连接 |
| `Enter` 或 `c` | 列表 | 选中并连接该档案（同时设为当前档案，切到终端视图） |
| `e` | 列表 | 把选中档案载入表单并设为当前（回表单页面，可继续改） |
| `n` | 列表 | 把当前表单复制成一条**新档案**（表单此时显示新档案，可改完再连）；满 8 条提示 `Profiles full (8)` |
| `d` 连按两次 | 列表 | 3 秒内按两次才删除选中档案：第一次底栏提示 `Press d again: delete #N`，第二次删除并显示 `Deleted #N` |
| `p` / `Esc` | 表单 / 列表 | 表单打开列表；列表里返回表单 |
| `c` | 表单 | 用当前档案直接连接（等同选中 `Connect` 行按 `Enter`） |
| `o` | 表单 | 本地回显自测（不需要 KeyMod，但会先关闭已有 SSH 会话） |

> 列表里选中某条档案按 `Enter`/`c`，同时会把它设为“当前档案”并写回表单（`Prof` 行、Host/Port/User/Pass/OS 全部换成它）——所以连接过的档案下次直接按 `c` 就能重连。

#### 目标 OS 类型（Linux / Windows / macOS / BSD / Other）

- 在表单的 `OS` 行按 `Enter` 循环：`Linux → Windows → macOS → BSD → Other → Linux`；列表右侧的绿字标签就是它（NVS 里存 `linux / win / mac / bsd / other`）。
- 它的作用是**告诉 Agent 规划器这台机器是什么系统**：当前档案的 `用户@主机:端口 (OS: 标签)` 会随连接一起作为提示发给模型，让 `ssh` 步骤按对应系统的语法写命令（例如 macOS 用 `pbcopy`、Windows 用 PowerShell/cmd 语法）。**手工在终端里输入命令不受它影响**，也不影响能不能连上。
- 旧版保存的那一条 SSH 配置在首次升级后自动成为第 1 条档案，OS 默认 `linux`，按实际系统改一下即可（比如 Mac mini 改成 `macOS`）。

#### 存在哪、什么时候保存

- 档案存在设备 NVS 的 `kmprof` 命名空间（每条一套 `host/port/user/pass/os`；字符串截 40 字符，端口非法回退 22），**重启不丢**，和 WiFi / LLM 设置保存在同一块 NVS 分区。原来的单条表单（`kmcomp` 里的 `sshHost/sshPort/sshUser/sshPass`）继续同步保存当前档案的值。
- **改了立刻存**：字段按 `Enter` 确认、`OS` 行切换、在列表里选中档案、`n` 新建，都会立刻写回并打印 `[sshprof] update …` / `[sshprof] add …`；没有单独的“保存”按钮。编辑到一半按 `Fn+Esc` 取消则还原原值，档案不变。
- 密码和其它设置一样**明文存在 NVS**，界面上一律显示 `******`，只有进入编辑时才看得到输入；档案只保存在这台 Cardputer 上，不会随 WiFi / LLM 请求上传。
- 串口调试：第 12 节的 `~sshprof` 系列命令可打印档案清单（只显示密码长度）、添加 / 选中 / 删除 / 改 OS / 清空。想免键盘写入 SSH 凭据，用 `~sshprof add <host> <port> <user> <pass|-> [linux|win|mac|bsd|other]` 再加 `~sshprof sel <i>`：新建的是正式档案，开机时当前档案会覆盖表单（单字母 `H <host> <port> <user> [pass]` 命令只改表单里的值）。

#### extkbd 版固件：连接 SSH 时 WiFi 会自动“让路”

![档案按键、OS 类型与 extkbd 的 WiFi 让路](images/keycmd-manual-31-sshprof-keys-os-extkbd.webp)

*图 9-5：左：表单 / 列表的按键速查与存储说明；右上：5 种目标 OS 标签与对应 id；右下：extkbd 版连接 SSH 时 WiFi 自动让路的时间线（申请会话失败 → 停 WiFi → 等 ~2 秒重试 → 连接成功 → 会话结束自动恢复 WiFi）。*

extkbd 版固件多了 USB Host 协议栈（静态 RAM 多占约 33 KB），开着 WiFi 时堆只剩约 37 KB，而 libssh2 建立会话要 ~36 KB 堆，直接申请会失败。所以 extkbd 版在按 `c`（或 `Enter` 连接）时如果 `libssh2` 申请失败，会**自动停掉 WiFi**（手机网页键盘暂停）、等最多约 2.5 秒让驱动和网页服务器释放缓冲区，再重试一次——实测这样就能连上，连接期间日志显示 `[ssh] session_init ok: free=68880 maxblock=28660 (wifi dropped)`。会话结束（`o` 关闭、远端 `exit`、断开）时自动恢复 WiFi，网页键盘重新监听（`/w/<token>` 可能换成新值，看 INFO 页）。**默认版固件堆余量够（约 67 KB），不需要让路，WiFi 网页键盘和 SSH 可以同时用。** 两个版本都失败时状态栏报 `Low RAM for SSH`。

> **验证状态（2026-12-30，实机 + 台架）**：已验证——首次升级自动迁移旧表单为第 1 条档案（`n=1 active=0`，密码长度保留）；加到 8 条成功、第 9 条提示 `Profiles full (8)`；列表滚动 / 选中 / `e` 载入 / `n` 复制 / `d` 两次删除 / 改 `OS` 循环 / 编辑 Host 时 `Esc` 取消不改档均通过；硬复位后档案和当前档案保持（`[sshprof] load n=1 active=0`）；默认版实机连 `<user>@192.168.20.2`（macOS zsh）成功，OS 标签已随 Agent 提示下发；extkbd 版实测“停 WiFi → 重试 → Connected → 关闭后自动恢复 WiFi 并重新监听网页键盘”。**尚未实测**：真实手指在机身上操作列表（目前用台架按键注入验证），以及 Agent 在 Windows / BSD 目标上生成 `ssh` 命令的端到端效果。

### 9.3 连接与终端操作

1. 发起连接后，顶部状态依次显示：`SSH:tunnel…` → `SSH:handshake` → `SSH:auth` → `SSH:opening` → `SSH:CONNECTED`。
2. 终端屏幕 40 列 × 15 行，支持 VT100/ANSI（16 色、光标、清屏、备用屏幕等，`vim`/`htop` 可运行）；256 色/真彩色自动映射到最近的颜色；主屏幕历史保留最近 128 行。
3. 普通按键直接发给远端 shell；`Ctrl+]` 隐藏终端视图但保持会话；`Fn+Esc` 取消连接 / 关闭并返回表单。
4. **滚动回看**：`Opt+↑/↓` 或 `Opt+w/s` 逐行滚动，`Opt+←/→` 或 `Opt+a/d` 翻页，`Opt+Enter` 回到最新（有新输出也会自动回到底部）；回看时右侧有琥珀色滚动条。
5. **Opt 模式切换**：默认 `scroll`（Opt 当滚动键用）；在终端视图按 `Fn+Opt` 切到 `remote` 模式，此时 Opt 作为 Alt 键发给远端（如 `Opt+方向键`、`Opt+Enter`），顶栏显示 `O>R`；重启恢复为 `scroll`。

### 9.4 本地回显自测

在 SSH 页按 `o` 进入本地回显终端（不需要 KeyMod），可输入以下命令后按 `Enter`：

| 命令 | 作用 |
| --- | --- |
| `help` | 显示帮助 |
| `status` | 查看终端状态 |
| `clear` | 清屏 |
| `echo <text>` | 回显一行文本 |

按 `Fn+Esc` 关闭并返回 SSH 表单。

---

## 10. AGENT：AI 规划执行 + 语音输入 + 配置

### 10.1 它怎么工作

![Agent 流程](images/keycmd-manual-17-agent-flow.webp)

*图 10-1：Agent 从输入任务到执行汇总的流程，以及四种步骤类型和容错机制。*

你给出一个任务（打字或说话）→ 大模型返回一份 JSON 计划（标题 + 若干步骤）→ 你在 Plan 页确认 → KeyCmd 逐步执行 → 显示每步状态和结果汇总 `Summary: N/M OK`。步骤类型有四种：

| 类型 | 作用 |
| --- | --- |
| `type` | 用 HID 键盘直接打字 |
| `macro` | 运行一个宏（见第 7 节） |
| `ssh` | 在已连接的 SSH shell 里执行命令（未连接会报错跳过） |
| `ping` | 网络探测 |

模型回复出错或连不上时，会退回本地规则规划器（页面标注 `local fallback`），不会卡死；按 `v` 可看具体错误。

### 10.2 手把手发第一个任务

![Agent 任务输入实机截图](images/keycmd-manual-shot-agent-task.webp)

*图 10-2：Agent 输入页实机截图：选中 Task 按 `Enter` 后直接打字，光标 `_` 会显示在文字后。*

1. 按 `Fn+Tab` 进菜单，再按 `5` 切到 `AGENT` 页。
2. 用 `w`/`s` 选 `Task`，按 `Enter` 进入编辑，输入任务文字（ASCII，最多 90 字符；如 `open terminal`），按 `Enter` 完成；`Fn+Esc` 取消并还原，`Backspace` 删除。任务较长时可以用第 5 节的手机网页键盘或外接键盘输入。
3. 按 `p`（或选 `Plan with LLM` 按 `Enter`）开始规划。规划中全屏实时显示模型返回的内容（边收边把 JSON 渲染成 `[plan] 标题 + 步骤`；USB 桥模式下逐字流式，WiFi 直连模式收完整回复后一次显示）。
4. **Plan 页**：显示来源（`LLM mock` / `LLM <模型名>` / `local fallback`）和最多 8 条步骤。按 `Enter` 或 `y` 批准执行，按 `n` 取消回输入页。
5. **执行与完成**：逐步显示状态；完成后显示 `Summary: N/M OK` 和模型总结，失败步骤标出原因。
6. 在 Plan / Running / Done / 各页面按 `v` 可打开大模型原始回复查看器（`w`/`s` 滚动，`Fn+Esc` 返回）；完成后按 `Enter` 开始新任务，按 `c` 进入 LLM 配置。

### 10.3 LLM / STT 配置（Agent → LLM config）

![Agent 联网路径与 6 个配置字段](images/keycmd-manual-18-agent-config.webp)

*图 10-3：WiFi 直连与 USB 桥接两条路径，以及 LLM config 的 6 个字段说明。*

![LLM config 实机截图](images/keycmd-manual-shot-llm-config.webp)

*图 10-4：LLM config 页实机截图（API 地址里的内网主机已打码，Key 显示为星号）。*

**手把手配置一次**：

1. 在 Agent 输入页选 `LLM config` 按 `Enter`（或完成后按 `c`）。
2. 用 `w`/`s` 选字段，按 `Enter` 进入编辑，输入后按 `Enter` 完成；`Fn+Esc` 取消并还原，`Backspace` 删除字符。API Key、STT Key 这类长字符串建议用第 5 节的手机网页键盘粘贴，或外接键盘输入。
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

> **不想用键盘（串口控制台）**：`L <url> <model> <key>` 一行把对话模型三个字段写入 NVS，`Z <stturl|-> <sttmodel> <sttkey|->` 写入 STT 三个字段（`-` 表示留空）。整行一次发送；`U` 可回读（只显示密钥长度，不打印密钥）。见第 12 节。

### 10.4 WiFi 配置（Agent → WiFi config）

![WiFi config 实机截图](images/keycmd-manual-shot-wifi-config.webp)

*图 10-5：WiFi config 页实机截图（SSID 与 IP 已打码）。*

1. 在 Agent 输入页用 `w`/`s` 选 `WiFi config` 按 `Enter`（该行会直接显示当前状态：IP、`connecting`、`off` 或 `not set`）。
2. 用 `w`/`s` 选 `SSID` 或 `Password` 按 `Enter` 编辑，输入后按 `Enter` 完成；`Fn+Esc` 取消并还原。**注意**：第一次填 WiFi 时网页键盘还用不了（它自己依赖 WiFi），请用机身键盘，或先按 5.2 节接 USB 外接键盘；WiFi 连上之后，再改密码就可以用 5.1 节的网页键盘粘贴了。
3. 选 `[ Save & connect ]` 按 `Enter`，立即保存并连接；屏幕上的 `status:` 行会显示实时状态（如 `on <IP> rssi=-NNdBm`、`connecting`、`off`）。
4. 保存后立即生效，以后每次开机自动连接；**SSID 留空保存 = 关闭 WiFi**，规划/语音改走 USB 桥接。

**两种联网路径**（见图 10-3）：

- **WiFi 直连（优先）**：Cardputer 连上 WiFi 并有 IP 后，规划和语音都由设备直接发 HTTPS 请求，不需要电脑。
- **USB 桥接（兜底）**：WiFi 未配置或关闭时，通过 USB-C 线连电脑，在电脑上运行：

```sh
python3 cardputer-keymod/tools/llm_bridge.py --port /dev/cu.usbmodem21101
# 加 --mock 为模拟回复；加 --no-stream 关闭流式
```

电脑上的桥负责真正发请求；只有 USB 桥接模式有逐字流式输出。

### 10.5 语音输入

![语音输入流程](images/keycmd-manual-19-voice-flow.webp)

*图 10-6：语音输入从录音到自动规划的完整流程与出错处理。*

1. 在 Agent 输入页选 `Voice input (mic)` 按 `Enter`，或直接按 `m` 开始录音。
2. 屏幕显示红色 `Listening... (mic)`、已录时长（`X.Xs / 12s`）和音量电平条；对着 Cardputer 麦克风清楚说话（麦克风增益已调高，正常距离即可）。
3. 按 `Enter`（或 `m`）停止；最长 12 秒会自动停止；`Fn+Esc` 取消。
4. 显示 `Transcribing...`，几秒后识别文本自动填入 `Task` 字段并直接开始规划；识别为空或失败会回到输入页并提示。
5. 录音底部 / 转写底部会标明走 `wifi` 还是 `usb`（主机桥）。
6. 若提示 HTTP 401 或 `Token is invalid`，说明 STT Key 失效，到 `LLM config` 重新填写 STT Key。

---

## 11. 固件升级与恢复

![固件升级与恢复](images/keycmd-manual-20-upgrade-official.webp)

*图 11-1：两种安装方式各自的升级步骤与注意事项。*

**方式 A（带 M5Launcher）升级**：本机实测（官方 3.1.0）：

1. 重新上电（拔插 USB-C）让 Launcher 启动画面出现（或者在 KeyCmd 的 INFO 页按 `z` → `Enter` 深睡唤醒回启动画面，见 8.1 节；若看到应用列表可直接在 WUI/SD 里选新固件）。
2. 运行覆盖上传命令（启动画面一出现就立刻执行；脚本会自己按键进菜单）：
   ```sh
   python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
   ```
3. 看到 `device: OK flashed, rebooting` 后自动重启回 KeyCmd。Launcher 3.1.0 也支持在应用列表里对同名固件做「更新到此槽」，效果相同（复用同一个 `keycmd` 槽，不新建槽位）。
4. 装的是 extkbd 版就把命令里的文件名换成 `dist/keycmd-extkbd-app.bin`（同样 `--mode overwrite`；它现在也放得进官方 1.9 MB 槽，和默认版共用同一个 `keycmd` 槽，切换时直接覆盖即可）。

**方式 B（独立版）升级**：重新把新的 `dist/keycmd.bin` 烧到 `0x0`（或 `pio run -t upload`），重启直接进入 KeyCmd；extkbd 版对应 `dist/keycmd-extkbd.bin`。两个版本可以随刷随换，NVS（0x9000）里的设置都保留。

**恢复与注意**：

- **配置保留**：两种升级都不擦 `nvs`（0x9000，20 KB），WiFi、LLM/STT 配置、SSH 账号、配对 PIN、BLE 配对都还在。实测官方 Launcher 安装/升级后 NVS 里 `kmcomp` 17 项配置原样保留，Launcher 只追加了自己的 `l_apps/keycmd`、`l_bonds/owner=keycmd`、`launcher/last_app` 记录。
- **忘记 KeyMod 配对**：在串口控制台输入 `~forget`（或清除 KeyMod 端配对后重新扫描）。
- **外接键盘开关**：存在 NVS 的 `kmcomp/extKbd`（`pref=1` 开机自动进 Host 模式，12 秒内没枚举到 USB 键盘会自动清回 0 并重启回 BLE 模式，见 5.2 节）。
- **不推荐**用 esptool 直接写 `keycmd` 槽（地址由 Launcher 动态分配，当前在 `0x170000`）：会绕过 Launcher 的槽位登记和蓝牙配对保管，日常请用 `lc_upload.py`（或 WUI / SD 安装）。两个版本的 app-only 镜像现在都放得进 Launcher 默认槽，装/换版本都走 Launcher 即可。
- **切到独立版**：把 `dist/keycmd.bin` 整包写到 `0x0` 会覆盖分区表，Launcher 布局和 `keycmd` 槽都会消失（NVS 设置保留，但回方式 A 要重烧官方 Launcher 并重装 KeyCmd）。

---

## 12. 高级：串口控制台（调试 / 截图 / 脚本注入）

![串口控制台示例](images/keycmd-manual-23-serial-console.webp)

*图 12-1：串口控制台的实际输出（`~mem`）和常用命令；用任意串口工具打开 Cardputer 的 USB-C 虚拟串口，115200 8N1，普通使用可以忽略。*

常用命令：

| 命令 | 作用 |
| --- | --- |
| `i` / `j` / `U` | 打印连接配对信息 / SSH 状态 / LLM 与 STT 配置模式（`U` 不打印密钥） |
| `R` | 断开并重新扫描 KeyMod |
| `b` / `S` / `D` | 运行内置 `hello` 宏 / 打印 SD 状态与宏列表 / 重新挂载 SD 卡 |
| `L <url> <model> <key>` / `Z <stturl\|-> <sttmodel> <sttkey\|->` | 从串口一行直接写 LLM / STT 配置到 NVS——不用在设备上一个个敲长 API Key（`-` 表示该 STT 字段留空；2026-12-31 实机验证）。`U` 可回读已存值，只显示密钥长度 |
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
| `~webkbd` | 网页键盘服务器状态：`running ip port token url ctx len queued chars keys req rej heap max`；`~webkbd type <文本>` 与 `~webkbd key enter\|esc\|bs\|tab\|del\|up\|down\|left\|right` 走与手机网页相同的注入路径（没有聚焦文本框会被拒绝）；`~webkbd clear` 清空队列 |
| `~extkbd` | 外接键盘状态：`pref started enum mounted sim hw reports keys queued heap max`；`~extkbd on\|off` 等同 INFO 页按 `h`（`on` 会启动 USB Host 并让 USB-C 串口消失）；`~extkbd sim on\|off` 只开输入通路不启动 Host，方便台架测试；`~xreport <mods> [k0..k5]` 注入一条 USB HID boot 报告模拟外接键盘（如 `~xreport 08 2B` = GUI+Tab、`~xreport 00 22` = `5`、`~xreport 00` 全部释放） |
| `~sshprof` | SSH 档案：`~sshprof` 打印 `n active max view sel os` 与每条 `i user@host:port os=… passlen=…`（`*` 标当前档案，不打印密码）；`~sshprof add <host> <port> <user> <pass\|-> [linux\|win\|mac\|bsd\|other]` 新增；`~sshprof sel <i>` 选中并设为当前；`~sshprof os <i> <os>` 改目标 OS；`~sshprof del <i>` 删除；`~sshprof clear` 清空 |
| `~sleep` | 深睡后在指定毫秒唤醒，不弹确认框：`~sleep` 用默认 2000 ms，`~sleep <ms>` 范围 200–60000。先打印 `[sleep] <ms> ms -> deep sleep; wake is a deep-sleep reset (M5Launcher bootscreen)`，随后 USB 串口断开、唤醒后重新枚举。等同 INFO 页按 `z` → `Enter`：方式 A 唤醒后经过 M5Launcher 启动画面 5 秒（见 8.1 节），方式 B 直接回到 KeyCmd |

> 主机写串口时建议以 `dtr=False, rts=False` 打开端口；`~shot` 会把当前页面渲染后通过串口回传帧缓冲。
> ExtKbd Host 模式期间 USB-C 口是 Host，串口不存在，上面这些命令也就用不了——先按 `h` 关掉 ExtKbd（会重启）再连串口。

---

## 13. 常见问题（FAQ）

![常见问题排查卡](images/keycmd-manual-21-troubleshoot.webp)

*图 13-1：按症状查答案的排查卡；更详细的解释见下方文字。*

**打字没反应 / 按键变成在选菜单？** 你在菜单模式。按 `1`（或 `Fn+Tab`）回到 HID 透传；再确认顶栏是 `KM -xxdB` 且绿点已亮。

**没连 KeyMod 就进不了菜单、改不了 WiFi 和 LLM 配置？** 已修复：在 `Select KeyMod` 扫描页按 `Fn+Tab` 就能直接进菜单（底栏 `Fn+Tab:menu`），不需要 KeyMod 链接；自动扫描在后台继续。

**输 WiFi 密码、API Key、SSH 密码太痛苦？** 用第 5 节的两种方式：手机网页键盘（INFO 页按 `w`，手机打开 `http://<IP>/w/<token>`，默认固件就有）或 USB 外接键盘（INFO 页按 `h`，需 extkbd 版固件）。

**手机网页打不开 / 显示 `no text field focused` / 返回 403？** 对号入座：① 打不开——手机和 Cardputer 要在同一局域网，且 Cardputer 已拿到 IP（网页键盘页显示 `WiFi: off` / `connecting...` 说明还没联网；`web kbd server NOT listening` 说明服务没起来，看串口 `[webkbd]`）；② `no text field focused`——先到 Cardputer 上按 `Enter` 进入某个文本框的编辑状态（`field:` 不再是 `none`）；③ 403——URL 里的 token 不对，它每次重启都会变，以 Cardputer 屏幕上 `/w/<token>` 为准。

**开了 ExtKbd 后电脑上找不到串口 / 手机能连 KeyMod 但 Cardputer 连不上 / 网页键盘还能用吗？** 都是 Host 模式的正常现象：USB-C 口变成了 Host，所以串口、刷机、`llm_bridge.py` 串口模式都不可用；BLE 扫描停下是为了把 KeyMod 的 BLE 让给手机 App，所以 Cardputer 自己扫不到 KeyMod；WiFi 网页键盘不受影响。恢复方法：INFO 页按 `h`（保存 `pref=0` 并重启）；如果开机自动进了 Host 但 12 秒内没枚举到 USB 键盘，它会自动清 `pref` 并重启回 BLE 模式；重启后电脑上仍看不到串口的话，把 USB-C 拔下来等 1 秒再插回去即可。

**外接键盘按了没反应？** 先看 INFO 页的 `ExtKbd` 那一行：`n/a (extkbd build)` = 刷的是默认版固件，要换 extkbd 版；`ON kbd=0` = 还没枚举到键盘（查 OTG 转接头接触，以及键盘是否为 boot 协议 HID 键盘）；`ON kbd=1` 但仍无输入 = 确认已在 Cardputer 上按 `Enter` 进入了文本框编辑（导航页上字母是热键，`h` 还会重启），或者当前在 HID 透传页（外接键盘的键不会转发给 KeyMod）。

**扫描不到 KeyMod？** 确认 KeyMod 已插好通电、在附近；按 `R` 重扫约 8 秒。设备名可能是 `KeyMod`、`KeyMod xxxx` 或 `BLEdev xxxx`。

**配对总是失败？** 新老 KeyMod 固件的默认 PIN 是 `666666` 和 `000000`，KeyCmd 会自动都试一遍；如果 KeyMod 配对槽已满或有残留旧配对，先在 KeyMod 端清除，再串口 `~forget` 后重试。

**SSH 账号能存几套？换一台机器要重填吗？** SSH 页能存最多 8 条档案（主机 / 端口 / 用户 / 密码 + 目标 OS 类型），按 `p` 打开列表，`w/s` 选、`Enter` 或 `c` 直接连，`e` 回表单改，`n` 复制新建，`d` 连按两次删；具体见 9.2 节。旧版保存的那一套会自动变成第 1 条档案。从 extkbd 版连 SSH 时手机网页键盘会暂停几秒到会话结束（WiFi 自动让路，结束后自动恢复），默认版不受影响。

**SSH 提示 `no BLE-Eth` 或 `0xD0`？** KeyMod 固件不支持 BLE-Eth 隧道，需要升级 KeyMod 固件。也可以先在 SSH 页按 `o` 做本地回显测试，确认 Cardputer 终端本身正常。

**Agent 显示 `mock` 或 `local fallback`？** 默认 `URL=mock` 是本地模拟器，不会真正调用模型；去 `LLM config` 填真实 API URL / Model / API Key 并保存。请求失败（401/超时等）会退回本地规则规划，在 Plan 页按 `v` 能看到错误信息。

**语音识别不出来？** 离麦克风近一些，单次最长 12 秒；看底栏是 `wifi` 还是 `usb`（usb 模式需要电脑运行 `llm_bridge.py`）；401/`Token is invalid` 就更新 STT Key。

**看不到 M5Launcher 启动画面 / 想回 Launcher 菜单？** 启动画面只在**重新上电**（插拔 USB-C / 关开电源）或**深睡唤醒**时出现：在 KeyCmd 里 `Fn+Tab` → `3` INFO → 按 `z` → `Enter`（或串口 `~sleep`），屏幕黑 2 秒后唤醒进入 Launcher 启动画面；5 秒内按 `Enter`/`G0` 进 Launcher 菜单，不按则自动回到 KeyCmd（见 8.1 节）。从 KeyCmd 里普通重启或串口 `reboot` 是软复位，不经过 Launcher，直接回到 KeyCmd；独立版（方式 B）没有 Launcher，深睡唤醒后也是直接回 KeyCmd。另外别把独立版 7 MB 镜像写到 `0x0`（会覆盖分区表，Launcher 和 KeyCmd 槽一起消失）。

**鼠标指针不动 / 方向不对？** 需要进入鼠标层（按 `G0`，或按住 `Fn+Ctrl` / `Opt`）并倾斜机身；方向不对用 `~gyro inv x` / `~gyro inv y` 翻转；双击 `G0` 归中在 macOS 上无效（系统忽略绝对鼠标报告），Windows 上生效。

**设置会丢吗？安全吗？** WiFi、LLM/STT 配置、SSH 账号、配对 PIN、蓝牙配对都在 NVS，重启不丢，更换固件保持同一 NVS 分区也不丢。但 API Key、WiFi 密码、SSH 密码都是**明文存在设备 NVS** 里，HTTPS 也不做证书校验，请妥善保管设备，不要在公共网络使用敏感 Key。

**还是不行？** 用串口工具以 115200 打开 USB-C 串口看日志：`[km]` 蓝牙、`[wifi]` 网络、`[llm]` 模型、`[webkbd]` 网页键盘、`[extkbd]` 外接键盘、`[boot]` 启动；或输入 `~mem`、`~wifi`、`~webkbd`、`~extkbd`、`U`、`i`、`g` 查看状态。

---

## 14. 一页速查表

![一页速查卡](images/keycmd-manual-22-cheatsheet.webp)

*图 14-1：一页速查卡（建议截图保存）。*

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
| SSH 档案（最多 8 条） | SSH 页 `p` 开列表：`w/s` 选，`Enter`/`c` 连接，`e` 回表单改，`n` 复制新建，`d` 连按两次删除；表单 `OS` 行 `Enter` 循环 Linux/Windows/macOS/BSD/Other |
| Agent | `p` 规划，`m` 语音，`Enter/y` 批准，`n` 取消，`v` 看回复，`c` 配置 |
| 媒体键（Info 页） | `-`/`=` 音量，`0` 静音，`p` 播放，`[`/`]` 上下曲，`k`/`j` 亮度 |
| 回 M5Launcher 启动画面 | `3` INFO → `z` → `Enter`（深睡 2 秒后唤醒）；启动画面 5 秒内按 `Enter`/`G0` 进 Launcher 菜单，不按则自动回到 KeyCmd（见 8.1 节） |
| 手机网页键盘 | `Fn+Tab` → `3` INFO → `w`；手机浏览器打开屏幕上的 `http://<IP>/w/<token>`；先在 Cardputer 上 `Enter` 打开文本框 |
| USB 外接键盘开关 | `3` INFO → `h`（extkbd 版固件；打开后 USB-C 串口消失，再按一次保存并重启） |
| 外接键盘上的 `Fn` / `Opt` | `Win`/`Cmd`（GUI）= `Fn`（`GUI+Tab` 切换菜单 ↔ 透传）；右 `Alt` = `Opt`；方向键直接按 |
