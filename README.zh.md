# Openterface KeyCmd — Cardputer-Adv 应用

*语言：**中文** | [English](README.md)*

**KeyCmd** 把 **M5Stack Cardputer-Adv**（ESP32-S3）变成 **Openterface KeyMod** 的口袋 KVM 控制台：Cardputer 通过低功耗蓝牙连接插在被控主机上的 KeyMod，被控主机只看到一套普通的 USB 键鼠——不需要安装软件、驱动，也不需要被控机联网。

> **需要 Openterface KeyMod 硬件（Mini 或 Plus）。** KeyCmd 只负责 Cardputer 这一端；没有 KeyMod 就无法打字、移动鼠标或走 SSH。产品页：[openterface.com/keymod](https://openterface.com/keymod)

![KeyCmd 主界面：HID 透传](docs/keycmd-manual/images/cardputer-keycmd-launcher.webp)

**第一次用？请看用户手册——每一步都配了图：**
[English](docs/keycmd-manual/manual.md) · [中文](docs/keycmd-manual/manual.zh.md)

## 能做什么

- **HID 直通** —— Cardputer 键盘直发给被控机；`G0` 切换陀螺仪鼠标层（手册 §6）。
- **宏** —— 17 个内置宏（锁屏、终端、浏览器、截图、音量），外加 microSD 上的 `/macros/*.txt`（手册 §7）。
- **不用拇指键盘的两种输入方式** —— WiFi 手机网页键盘（默认固件）和 USB 外接键盘（USB-host `extkbd` 固件）（手册 §5）。
- **SSH 终端** —— 走 KeyMod BLE-Eth 隧道，最多 8 组档案并按目标 OS 类型标注（手册 §9）。
- **Agent + 语音** —— 兼容 OpenAI 的 LLM 规划并执行 HID、宏和 SSH 步骤；支持麦克风语音转写（手册 §10）。
- **回到 M5Launcher** —— Info 页按 `z` 深睡 2 秒后唤醒进入 M5Launcher 启动画面，不用拔线（手册 §8.1）。

## 安装

| 方式 | 做法 |
| --- | --- |
| **M5Burner**（最简单） | 从 <https://burner.m5stack.com/firmware/2138449841549950978> 把 KeyCmd v1.0.0 烧到 `0x0` |
| **M5Launcher**（官方 3.1.0+） | 先把原厂 `Launcher-m5stack-cardputer.bin` 烧到 `0x0`，再把纯 app 镜像装进 Launcher 槽：`.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware`（手册 §2.2，[`launcher/README.zh.md`](launcher/README.zh.md)） |
| **独立运行** | 把合并镜像 `dist/KeyCmd-v1.0.0-factory.bin` 烧到 `0x0`，不需要 Launcher（手册 §2.3） |

配合 Launcher 请用 `dist/keycmd-app.bin`（USB-host 变体用 `keycmd-extkbd-app.bin`）；不要把合并的 factory 镜像交给 Launcher。两个 app 镜像都是 v1.0.0，都能装进原厂 Launcher 的 `keycmd` 槽。镜像说明与细节见 [`dist/README.md`](dist/README.md)。

## 构建

需要 Python 3 和 PlatformIO；第三方库和 ESP32 platform 都已随仓内置，构建时无需联网下载。

```sh
python3 -m venv .venv
.venv/bin/pip install platformio pyserial paramiko

# 默认构建（仅 BLE）和 USB-host 变体
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer-extkbd
# -> firmware.factory.bin（完整镜像：bootloader + 分区表 + app）
#    firmware.bin        （0x10000 处 7 MB factory 分区的 app 镜像）

# 经 USB 烧写
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer \
  -t upload --upload-port /dev/cu.usbmodem21101
```

串口开机横幅会打印 `[boot] KeyCmd v1.0.0 (default build)` 或 `(extkbd build)`。`launcher/` 里的自定义单槽 4 MB Launcher 构建是可选项——见 [`launcher/README.zh.md`](launcher/README.zh.md)。

## 仓库结构

```
cardputer-keymod/        PlatformIO 固件（env：m5stack-cardputer、m5stack-cardputer-extkbd）
  src/                   keymod、ssh、sshprof、extkbd、term、macros、llm、voice、main
  lib/                   内置第三方库：M5Cardputer、M5Unified、M5GFX、打过补丁的 libssh2、usbhost_min
  tools/llm_bridge.py    主机侧 LLM/STT 桥（USB 串口 <-> 兼容 OpenAI 的 HTTP/SSE）
tools/                   台架 / 测试辅助工具（串口测试架、测试 SSH 服务器、TCP 中继）
launcher/                可选的自定义 4 MB Launcher 构建 + 串口上传工具
dist/                    发布镜像（v1.0.0）以及详细功能 / 验证记录
docs/keycmd-manual/      双语用户手册及其图片
```

## 主机侧工具

- `cardputer-keymod/tools/llm_bridge.py --port <serial-port>` —— 未连 WiFi 时用的 LLM/STT 桥（`--mock` 用模拟回复）。
- `tools/cardputer_bench.py` —— 串口控制台、按键注入、截屏、LLM 桩。
- `tools/keycmd_regress.py` —— 只读的 BLE + WiFi + 堆回归测试。
- `tools/ssh_test_server.py`、`tools/tcp_relay.py` —— 本地测试 SSH 服务器和 TCP 中继。

## M5Burner

KeyCmd v1.0.0 已在 M5Burner 公开发布（2026-12-31 通过审核）：<https://burner.m5stack.com/firmware/2138449841549950978> —— 分类 *工具*，设备 *Cardputer-Adv*，合并镜像烧到 `0x0`。公开页写明需要 Openterface KeyMod 硬件并链接到产品页。

## 安全说明

仓库里不存任何 API Key、密码、令牌、MAC 地址或内网主机。LLM/STT Key、WiFi 凭据、SSH 设置和 BLE 配对 PIN 只存在设备 NVS 里，在设备上输入。默认 LLM 配置是 `mock`（无网络凭据）；KeyMod 默认 BLE 配对 PIN 是 `666666`（当前固件）和 `000000`（旧版）。

## 文档

| 文档 | 内容 |
| --- | --- |
| [用户手册（EN）](docs/keycmd-manual/manual.md) / [中文](docs/keycmd-manual/manual.zh.md) | 安装、配对、页面、输入方式、SSH、Agent、升级、FAQ，配图 |
| [`dist/README.md`](dist/README.md) | 功能说明、串口台架控制台参考、硬件验证记录 |
| [`launcher/README.md`](launcher/README.md) / [中文](launcher/README.zh.md) | M5Launcher 安装方式、自定义构建、补丁 |
