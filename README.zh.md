# Openterface KeyCmd — Cardputer-Adv 应用

*语言：**中文** | [English](README.md)*

**KeyCmd** 是跑在 **M5Stack Cardputer-Adv**（ESP32-S3）上的应用，用来控制 **Openterface KeyMod** 这台硬件 KVM 设备。Cardputer 充当 BLE central，走 KeyMod 的 GATT 协议（service `0xFFF0`、write `0xFFF2`、notify `0xFFF1`，CH9329 帧格式），并提供一个小的机身界面。

> **需要 Openterface KeyMod 硬件（Mini 或 Plus）。** KeyCmd 只负责 Cardputer 这一端——插在被控机上的 KeyMod 才会把 BLE 指令变成真正的 USB 键盘 / 鼠标输入。没有 KeyMod，KeyCmd 无法在被控机上打字、移动鼠标，也无法走 SSH。
> 产品页：[openterface.com/keymod](https://openterface.com/keymod)

## 功能

- **HID 直通** —— Cardputer 的键盘/鼠标层经 BLE 转发给 KeyMod；`G0` 侧键切换一个锁存的鼠标层（陀螺仪倾斜移动指针，`Ctrl`/`Opt` = 左键/右键，`z/x/c` + `w/s` 作为备用），双击 `G0` 发送绝对鼠标居中报告。
- **宏引擎** —— 17 个内置演示宏（`hello`、`terminal`、`mute`、`volup`、`voldown`、`mac-lock` / `mac-terminal` / `mac-browser` / `mac-shot`、`win-lock` / `win-terminal` / `win-browser` / `win-shot` / `win-files`、`linux-lock` / `linux-terminal` / `linux-shot`），只做锁屏、打开应用、截图或调音量这类动作——外加 microSD 上的 `/macros/*.txt`（和内置宏一起列出；SD 上同名文件会覆盖内置宏）。通过打字启动应用的宏（`mac-terminal`、`mac-browser`、`win-terminal`、`win-browser`）要求被控机处于英文输入状态：中文输入法激活时，敲出的字母会被组字，回车只是上屏候选（请让被控机保持英文输入；没有切换输入法的宏）。
- **外接 USB 键盘（USB Host，`extkbd` 构建）** —— `m5stack-cardputer-extkbd` 环境把 USB-C 口变成 USB host：经 USB-C OTG 转接头插上 Openterface KeyMod（或任意 USB HID boot 键盘），就可以用手机上的 KeyCmd 网页键盘或真实键盘往 KeyCmd 里打字——WiFi 密码、API Key、SSH 设置。Info 页按 `h` 开关（持久化在 NVS `kmcomp/extKbd`）；host 模式运行期间 USB 串口控制台不可用，关掉会重启以恢复。外接键盘到哪儿都和内置键盘一样用（包括菜单按键；在菜单里没有 KeyMod BLE 链接也能用）。TinyUSB host 栈增加 +32 kB 静态 RAM / +67 kB flash，所以单独出一个镜像，默认环境不变。两个镜像都能装进原厂 1,900,544 B 的 M5Launcher `keycmd` 槽（默认 1,774,048 B，extkbd 1,841,232 B）。详见 `dist/README.md`。
- **WiFi 网页键盘** —— KeyCmd 拿到 WiFi IP 后，一个小的 HTTP 服务器（80 端口，带令牌的地址 `http://<ip>/w/<token>`，显示在 Info 页 `w` 界面）让同一局域网的手机往 Cardputer 当前聚焦的文本输入框里打字或粘贴：WiFi SSID/密码、LLM/STT 字段、Agent 任务、SSH 主机/端口/用户/密码以及 SSH 终端。支持可打印 ASCII 加 Enter/Tab/Backspace/Del/Esc/方向键；在菜单界面或 HID 直通界面绝不注入（和外接键盘相同的文本上下文守卫）。两个环境都内置（+1.2 kB 静态 RAM，+17 kB flash）。菜单——以及 LLM/STT 和 WiFi 配置页——没有 KeyMod 链接也能打开：在扫描界面按 `Fn+Tab`。详见 `dist/README.md`。
- **Info 页** —— 链接/RSSI/USB/电量/固件、绑定数、ECM IP/链路；页脚按键 `s` 绑定、`e` ECM、`-`/`=`/`0` 音量、`p`/`[`/`]` 媒体、`k`/`j` 亮度、`h` ExtKbd（extkbd 构建）、`w` 网页键盘，`z` 深睡 → M5Launcher。`z` 弹出琥珀色确认浮层（`Enter: sleep   Esc: cancel`）；`Enter` 显示 `SLEEPING...`，约 0.35 s 后熄灭背光并深睡 2 s。唤醒是一次深睡复位，所以 M5Launcher 3.1.0 会再次显示 5 s 启动画面：`Enter`/`G0` 进 Launcher 菜单，不按或按别的键则自动重新启动 KeyCmd。两个构建都验证过（到启动画面第一行约 1.06 s，约 6.5 s 回到 KeyCmd，串口 `[boot] Turned on because ... --> 12`）。控制台等价命令：`~sleep [ms]`（默认 2000 ms，200–60000，无确认）。独立构建则只是重启回 KeyCmd。
- **SSH 终端** —— 基于 mbedTLS 的 libssh2 1.11.1，走 KeyMod BLE-Eth 隧道（密码认证、VT100/ANSI 终端、64 行回滚、Opt 滚动/远程模式）。**SSH 档案**（`4 SSH` 页按 `p` 或 `Prof` 行）：最多保存 8 组 主机/端口/用户/密码，每条标注远端 OS 类型（Linux / Windows / macOS / BSD / Other，在 `OS` 行用 Enter 循环切换）；当前档案通过表单直接改，`n` 把表单复制为新档案，`d` `d` 删除；存在 NVS 命名空间 `kmprof`（原有的单表单设置在首次启动时迁入档案 1），当前目标和 OS 标签会交给 Agent 规划器。在 `extkbd` 构建上，WiFi + libssh2 超出可用堆，启动 SSH 时会停掉 WiFi（手机网页键盘暂停），会话结束后恢复。
- **Agent（LLM 规划器）** —— 向兼容 OpenAI 的对话模型索取 JSON 计划（`{"title":"…","steps":[…]}`，步骤包括：HID 打字 / 宏 / 组合键 / SSH 命令 / ping），回复流式返回时实时渲染显示，请求确认后执行步骤。Agent 页的 **Target OS** 行（Auto / macOS / Windows / Linux，存在 NVS `kmcomp/targetOs`）引导规划器和离线回退选择 `mac-*` / `win-*` / `linux-*` 预设；Auto 模式下根据任务推断 OS，默认 macOS。没有凭据时，本地 mock 模拟器 / 规则回退能把 `lock my mac`、`open terminal on windows`、`mute`、`key ctrl+cmd+q` 这类演示任务解析为预设宏或 `{"action":"key","keys":"…"}` 步骤。步骤之间带节奏，打字不会抢在目标界面前面：启动器之后（`mac-terminal`、`mac-browser`、`win-terminal`、`win-browser`、`terminal`、`linux-terminal`，或 `cmd+space` / `win+r` / `ctrl+alt+t` 组合键步骤）Agent 会等约 1.8 s 让新窗口拿到焦点再走下一步，其他步骤间隔 80–250 ms；每次宏运行还会记录 `[macro] done <name> atoms=<n>`，每个间隔记录 `[agent] step N done, next in X ms`。WiFi station 拿到 IP 时请求直接走 HTTP(S) 到端点；否则回退到 USB-CDC 主机桥 `cardputer-keymod/tools/llm_bridge.py`；没有凭据时设备运行本地 mock 模拟器。
- **WiFi 配置** —— `Agent -> WiFi config` 编辑 SSID / 密码并保存到 NVS（`kmcomp/wifiSsid`、`kmcomp/wifiPass`），立即生效，每次开机自动连接（状态行显示 IP / RSSI）。SSID 留空则禁用 WiFi，保留 USB 桥路径。7 MB factory 分区加 4bpp 调色板后台缓冲（局部 tile 刷新，无全屏重绘闪烁）带来的堆空间足够同时跑 BLE + WiFi + 一个 TLS 会话。
- **语音输入（STT）** —— 在 Agent 输入界面选 `Voice input (mic)`（或按 `m`）：Cardputer-Adv 麦克风录制 16 kHz 单声道 PCM。WiFi 已连接时，设备直接把它以 multipart WAV 经 HTTPS 上传到兼容 OpenAI 的 `/audio/transcriptions` 端点（固定 `Content-Length`，短片段补零到 12 s 上限，因为有些网关拒绝 chunked 上传）；没有 WiFi 时以 `<<STTAUD` 块流式发给主机桥。在 4bpp 后台缓冲构建上，先完成 TLS 握手再启动麦克风，并把补齐后的请求体按 4 kB 分块发送、带 5 s TLS 写超时，因此 BLE + WiFi 同时开启时 WiFi STT 也能用（已验证 HTTP 200）；主机桥路径不受影响。转写文本填入 Agent Task 并开始规划。`Enter` 停止录音（12 s 自动停止），`Fn+\``（Esc）取消；mock 模式下使用本地模拟转写，不联网。`Agent -> LLM config` 有原生的 **STT URL / STT Model / STT Key** 字段（存在 NVS）；STT URL 留空则从对话 URL 推导 `/audio/transcriptions`，STT Key 留空则复用对话 API Key，STT Model 默认 `whisper-1`。

## 仓库结构

```
cardputer-keymod/        PlatformIO 固件工程（env：m5stack-cardputer）
  src/                   固件源码（keymod、ssh、term、macros、llm、voice、main）
  lib/                   内置第三方库：M5Cardputer、M5Unified、M5GFX、打过补丁的 libssh2
  platform/espressif32/  改了镜像包地址的 pioarduino platform 副本
  tools/llm_bridge.py    主机侧 LLM/STT 桥（串口 <-> 兼容 OpenAI 的 HTTP/SSE + /audio/transcriptions）
  platformio.ini, boards/, partitions.csv
tools/                   台架 / 测试辅助工具（串口测试架、测试 SSH 服务器、TCP 中继）
launcher/                可选的自定义单槽 4 MB M5Launcher 构建 + 串口上传工具（lc_upload/lc_cmd，官方 Launcher 也能用）
dist/README.md           详细功能说明与硬件验证记录
```

## 构建

依赖：Python 3、PlatformIO（`platformio` CLI 或自带的 `.venv`），以及 PlatformIO 首次构建时下载的工具链包。

```sh
python3 -m venv .venv
.venv/bin/pip install platformio pyserial paramiko

# 构建固件
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer
# 外接 USB 键盘（USB Host）变体 —— 布局相同，+32 kB 静态 RAM：
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer-extkbd
# -> firmware.factory.bin（完整镜像：bootloader + 分区表 + app）
#    firmware.bin        （0x10000 处 7 MB factory 分区的 app 镜像）
# 经 USB 烧写（写入完整镜像 + 7 MB 分区表）：
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer \
  -t upload --upload-port /dev/cu.usbmodem21101
```

构建使用自定义的 7 MB `factory` 分区（`partitions.csv`）用于独立安装：把 `firmware.factory.bin` 烧到 `0x0`（不用 Launcher）。

体积预算（`platformio.ini`，让两个 app 镜像都低于原厂 M5Launcher OTA 槽的 1,900,544 B）：`-DCORE_DEBUG_LEVEL=0` 去掉 Arduino/IDF 的 `log_*` 字符串，`-fno-exceptions` 去掉预编译库的 C++ unwind 表（-69 kB / -82 kB；`-flto` 链接不了，因为 framework 目标文件不是 LTO）。最终镜像：默认 app 1,774,048 B（flash 1,769,059 B）/ extkbd app 1,841,232 B（flash 1,836,231 B）；RAM 98,844 / 130,828 B。KeyCmd 自己的 `Serial.printf` 诊断日志不变。

**配合 M5Launcher（官方 3.1.0 或更新——不需要自定义 Launcher）：** 原厂 Launcher 的 `app0` 槽（1.31 MB）只放 Launcher 本身；安装的应用在空闲 flash 区按需分配到各自的 OTA 槽。把官方 `Launcher-m5stack-cardputer.bin`（3.1.0）烧到 `0x0`，然后把纯 app 镜像装进 Launcher 管理的槽：

```sh
# Launcher 必须停在 "Press the button to enter the Launcher!"
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
# 后续升级复用同一槽：
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

（也可以用 Launcher 的 WUI / SD 卡安装；USB-host 变体用 `dist/keycmd-extkbd-app.bin`。）当前两个镜像都能装进原厂 `keycmd` 槽（0x1D0000 = 1,900,544 B，当初为 1,870,811 B 的镜像创建），所以原地覆盖该槽不需要改分区；Launcher 3.1.0 在将来镜像变大时也会自动扩槽。做 SD/WUI/OTA 更新时，Launcher 文件名用 `KeyCmd.bin` 或 `KeyCmd-<version>.bin`（Launcher 3.1.0 按文件名主干 `keycmd` 匹配才提供“Update this slot”；`keycmd-app.bin` 的主干是 `keycmdapp`，会被装成第二个槽）。验证结果：`keycmd`（`app/ota_0`）建在 `0x170000`，大小 `0x1D0000`（1,856 KB；瘦身后的镜像全新安装是 0x1B0000 / 0x1C0000），剩余空闲 `0x340000..0x800000` = 4.75 MB；KeyCmd 启动后 NVS 设置（WiFi、LLM/STT、SSH、BLE 绑定）都在，重新连上 KeyMod（`bonding done ok=1`），WiFi `got_ip <bench-ip>`。**不要**把合并后的 `keycmd.bin`（factory 镜像）交给 Launcher——用 `keycmd-app.bin`。

**不用拔线回到 Launcher：** 从 KeyCmd 里重启（串口 `reboot`、ExtKbd 的 `h` 开关）是软复位，会跳过 Launcher 启动画面（只在开机或深睡复位时显示）。Info 页 `z` → `Enter` 深睡 2 s，经深睡复位醒来，M5Launcher 3.1.0 的启动画面重新出现 5 s 窗口；`Enter`/`G0` 进入 Launcher 菜单，其他键或超时则自动启动 KeyCmd。串口等价命令 `~sleep [ms]`。两个构建代码相同（独立构建醒来后直接回 KeyCmd）。

`launcher/` 里的自定义构建（单槽 4 MB 混合镜像，自建 Launcher + 官方 2.9.1 bootloader）仍作为可选离线包保留 / 供自建 Launcher 变体使用；见 `launcher/README.md`。

**发布版本 / M5Burner：** 当前构建是 **v1.0.0**（`platformio.ini` 中 `-DKEYCMD_VERSION="1.0.0"`；串口开机横幅打印 `[boot] KeyCmd v1.0.0 (default build)` / `(extkbd build)`）。**已在 M5Burner 发布：** KeyCmd v1.0.0 于 2026-12-31 通过审核公开——<https://burner.m5stack.com/firmware/2138449841549950978>（工具 / Cardputer-Adv，把合并镜像烧到 `0x0`）。公开页写明需要 Openterface KeyMod 硬件（Mini 或 Plus）并链接到 <https://openterface.com/keymod>。M5Burner 发布资料包——版本号、英文/中文描述、版本说明以及 16:9 / 4:3 封面图（`docs/m5burner/make_cover.py`）——在 [`docs/m5burner/M5BURNER.md`](docs/m5burner/M5BURNER.md)。

所有第三方库和 PlatformIO platform 都随仓内置，项目无需从上游仓库拉取即可构建；`cardputer-keymod/platform/espressif32` 里的 platform 副本把包地址改到公开镜像（`dl.espressif.cn` / `gh-proxy.com`）。

## 主机侧工具

- **LLM 桥**（真实端点）：`python3 cardputer-keymod/tools/llm_bridge.py --port <serial-port>`
  （加 `--mock` 用模拟回复，`--no-stream` 关闭 SSE 流；`--stt-url/--stt-model/--stt-key` 可覆盖设备的 STT 配置，`--stt-mock-text` 用于 `--mock`）。
  在 Cardputer 上打开 `Agent -> LLM config`，设置 API URL、模型和 API Key（语音则再加可选的 STT URL / STT 模型 / STT Key）。只有没连 WiFi（或需要 SSE 流）时才需要桥；配好 WiFi 后 LLM 和语音 STT 请求直接从设备发出。语音输入在 `<<STTBEGIN` 中把配置好的 STT 设置发给桥；STT URL 为空时把对话 URL 的 `/chat/completions` 换成 `/audio/transcriptions` 推导，配置的端点必须支持音频模型。
- **台架测试架**（串口控制台 + 按键注入 + 截屏 + LLM 桩）：`python3 tools/cardputer_bench.py ...`
- **BLE + WiFi 回归**（一次跑完，只读）：`.venv/bin/python tools/keycmd_regress.py` —— 复位设备，检查启动（4bpp 后台缓冲、SD 挂载、BLE ready/MTU/绑定、WiFi got_ip、堆），探测 `~mem` / `~wifi stat` / BLE-Eth `I` / `K` / `S` / 无副作用的 HID 轻点，然后跑 3 轮 `~wifi tls` 并验证各轮之间堆没有增长，审计心跳 `txerr=0`，扫描 panic 字符串。选项：`--tls-rounds N`、`--tls-host/--tls-port`、`--no-reset`（只探测正在运行的设备）、`--no-hid`；通过退出 0，原始日志在 `/tmp/keycmd_regress.log`。
- **本地测试 SSH 服务器**（paramiko 假 shell）：`python3 tools/ssh_test_server.py [bind] [port] [user] [pass]`
- **TCP 中继**：`python3 tools/tcp_relay.py <listen_port> <target_host> <target_port>`

## 安全说明

- 仓库里不存任何 API Key、密码、令牌、MAC 地址或内网主机。LLM/STT API Key、WiFi SSID/密码、SSH 主机/用户/密码以及 BLE 配对 PIN 只存在设备 NVS 里，在设备上输入。
- 默认 LLM 配置是 `mock`（无网络凭据）。
- LLM Key 和 STT Key 以 base64 形式放在 `<<LLMREQ>>` / `<<STTBEGIN>>` 串口行里发给主机桥，主机只把它们作为 `Authorization: Bearer` 头转发（经 WiFi 直连时同样作为 Bearer 头发送）。固件侧 WiFi HTTPS 使用 mbedTLS 的 `setInsecure()`（不校验证书）。
- KeyMod 默认 BLE 配对 PIN 是 `000000`（旧版）和 `666666`（当前固件）；应用把可用的那个记在 NVS 里。

## 文档

`dist/README.md` 包含详细功能说明、串口台架控制台参考和硬件验证记录。用户手册双语：英文版 [`docs/keycmd-manual/manual.md`](docs/keycmd-manual/manual.md)（默认）、中文版 [`docs/keycmd-manual/manual.zh.md`](docs/keycmd-manual/manual.zh.md)。两份手册的 38 张图都放在 `docs/keycmd-manual/images/`，用仓库内相对路径引用，在 GitHub 上直接可见。

## Blender 资源与培训视频

- `blender/cardputer_adv/` —— M5Stack Cardputer-Adv 的程序化 Blender 5.3 模型（`build_cardputer_adv.py` → `out/cardputer_adv.blend|.glb` 加渲染图）以及 63.75 s 的英文 KeyCmd 培训视频（`anim/keycmd_training.mp4`，1530 帧，1920×1080，含 Agent 演示和 KeyMod/目标 PC 画中画）。见 `blender/cardputer_adv/README.md`。
- 归档副本（模型、视频、脚本、参考截图以及 docx / pdf / md 格式的中文文档）：Nextcloud `/TxA-Team/Blender/M5Cardputer_KeyCmd`，本地暂存在 `export/M5Cardputer_KeyCmd/`。
