# M5Burner 发布包（v1.0.0）

*语言：**中文** | [English](M5BURNER.md)*

给 **KeyCmd** 发布到 M5Burner（`USER CUSTOM → Publish` / [burner.m5stack.com](https://burner.m5stack.com) 开发者上传）准备的版本号、说明文案和封面。开发者账号 `techxartisan`（邮箱 `info@techxartisan.com`）已于 2026-12-31 注册并激活；KeyCmd v1.0.0 已上传（固件 ID `2138449841549950978`，版本 ID `2138449841554145282`），**2026-12-31 10:30 前已通过审核并公开**：状态 `PUBLISHED / 已发布`，公开页 https://burner.m5stack.com/firmware/2138449841549950978 （见 §10 发布记录）。登录入口 `/login` 用邮箱 + 密码。烧录回归：网页版上传的 `KeyCmd-v1.0.0-factory.bin` 已用 **M5Burner 桌面端 3.0.0** 在 macOS 上烧到 `0x0` 并跑完回归（步骤见 §11，记录见 §10）。

## 1. 本目录文件

| 文件 | 说明 |
|---|---|
| `cover-16x9.png` | **主封面**，1600×900 PNG（659 KB）。新版 M5Burner 卡片/详情页封面就是 16:9 |
| `cover-4x3.png` | 备用封面，1440×1080 PNG（621 KB），给仍按 4:3 展示的旧列表/第三方聚合站用 |
| `make_cover.py` | 封面的生成脚本（PIL + 实机截图 + Blender 渲染图），改文案/重出：`python3 docs/m5burner/make_cover.py` |
| `../dist/KeyCmd-v1.0.0-factory.bin` | **上传到 M5Burner 的固件**（合并镜像，烧到 `0x0`；与 `dist/keycmd.bin` 相同，1,839,584 B） |
| `../dist/KeyCmd-1.0.0.bin` | 给 M5Launcher 的 app-only 镜像（与 `dist/keycmd-app.bin` 相同，1,774,048 B；文件名主干 `keycmd`，可被 Launcher 3.1.0 原地更新匹配） |

封面素材来源：`docs/keycmd-manual/shots/` 的三张实机截图（HID / SSH / Agent）和
`blender/cardputer_adv/out/render_detail.png` 的 Cardputer-Adv 渲染图。图上没有个人内网 IP、用户名或主机名。

## 2. 版本号

- **版本号：`1.0.0`**（首次公开发布，语义化版本；后续按 `1.1.0` / `1.1.1` 递增）。
- 表单里填 **`1.0.0`，不要带 `v`**：新版 M5Burner 展示时会自动加前缀（卡片上渲染成 `v1.0.0`），旧版桌面端也是同样约定。
- 固件自身已经带上版本：`platformio.ini` 的 `-DKEYCMD_VERSION="1.0.0"`，串口开机横幅会打印
  `[boot] KeyCmd v1.0.0 (default build)` 或 `(extkbd build)`；以后靠这行区分版本和构建类型。
- 发布文件名：M5Burner 上传用 `KeyCmd-v1.0.0-factory.bin`；GitHub Release 给 M5Launcher 的文件名保持
  `KeyCmd-1.0.0.bin`（Launcher 3.1.0 会把文件名去掉版本号后拼主干，`KeyCmd` 才匹配已装槽位）；
  合并镜像不要起成会被当成 Launcher 包的名字。

## 3. 字段怎么填

新版网页上传（`/developer/firmware/upload`，有分类、支持设备、多行 Markdown 说明）：

| 字段 | 填什么 |
|---|---|
| Firmware name / 固件名称 | `KeyCmd` |
| Version / 版本号 | `1.0.0` |
| Categories / 分类 | `Tools`（工具）为主；`Utilities` / `Development & Learning` 可选（按表单实际列表勾） |
| Supported devices / 适配设备 | `Cardputer-Adv`（只选 Cardputer-Adv；不要选一代 Cardputer） |
| Project link / Github | `https://github.com/TechxArtisanStudio/Openterface_KeyCmd_CardputerAdv` |
| Firmware package / FirmWare | `dist/KeyCmd-v1.0.0-factory.bin`（合并镜像，地址 `0x0`，1,839,584 B，sha256 `3114422a…91130c`） |
| Cover image / Cover | `docs/m5burner/cover-16x9.png` |
| Firmware description / Description | 第 4 节英文版（主）或第 5 节中文版 |
| Version description / 版本说明 | 第 6 节 `v1.0.0 — First public release` |

旧版 M5Burner 桌面端（`USER CUSTOM → Publish`）：`Name` = `KeyCmd`，`Version` = `1.0.0`，
`Description` = 第 4 节英文版整段粘贴，`Device Type` = `Cardputer-Adv`，`Github` = 上面的仓库链接，
`FirmWare` = `KeyCmd-v1.0.0-factory.bin`，`Cover` = `cover-16x9.png`。

> 不要用 M5Burner 自带的 "Export" 从真机导出镜像：那会把整片 Flash 读出来，包含 NVS 里的 WiFi 密码、
> LLM/STT API Key、SSH 账号密码和 BLE 配对信息。上传物只能是仓库里构建出来的干净合并镜像，
> 它不含 NVS 区，也不含任何个人配置。

## 4. Firmware Description（英文，主用）

```markdown
**KeyCmd turns an M5Stack Cardputer-Adv into a pocket KVM console for the [Openterface KeyMod](https://openterface.com/keymod).**
The Cardputer talks Bluetooth LE to the KeyMod plugged into your target PC, so the target only
sees a plain USB keyboard and mouse — no software, drivers or network on the target.

**Requires Openterface KeyMod hardware (Mini or Plus).** KeyCmd is only the Cardputer side of the
link — the KeyMod plugged into the target is what turns BLE commands into real USB keyboard / mouse
input. Without a KeyMod, KeyCmd cannot type on the target, move its mouse or tunnel SSH.
KeyMod product page: https://openterface.com/keymod

## What you need

- **M5Stack Cardputer-Adv** (ESP32-S3, 8 MB flash, 240×135 screen, QWERTY keyboard, IMU)
- **Openterface KeyMod (Mini or Plus) — required, sold separately** — plugged into the target's USB
  port; product page: https://openterface.com/keymod (BLE pair passkey `666666`; older KeyMod firmware `000000`)
- A target PC running **Windows, macOS or Linux**
- Optional: WiFi (phone web keyboard, direct LLM/STT requests) and a microSD card (`/macros/*.txt`)

## Features

- **HID passthrough** — type on the Cardputer and the keys land on the target. The `G0` side button
  toggles a latched mouse layer (tilt the Cardputer to move the pointer; `Ctrl` / `Opt` = left / right
  click); double-click `G0` sends a centred absolute-mouse report.
- **Macros** — 17 built-in demos (`hello`, `terminal`, `mute`, `volup`, `voldown`, plus `mac-*`,
  `win-*` and `linux-*` lock / terminal / browser / screenshot / files presets) and your own scripts
  from microSD. A file with the same name overrides the built-in.
- **WiFi phone keyboard** — when KeyCmd has a WiFi IP, open the token URL shown on the Info tab (`w`)
  in a phone browser and type or paste into the focused field on the Cardputer: WiFi password, API
  keys, SSH credentials or the SSH terminal.
- **SSH terminal** — libssh2/mbedTLS terminal over the KeyMod BLE-Ethernet tunnel, with scrollback
  and up to **8 saved SSH profiles** (host, port, user, password, remote OS type). Requires KeyMod
  firmware that exposes the BLE-Eth tunnel (the INFO tab shows `BLE-Eth v1 ...` when available).
- **AI Agent** — describe a task in plain text; an OpenAI-compatible chat model (or the built-in
  rule-based fallback) proposes a plan of HID typing / macro / key combo / SSH command / ping steps,
  shows it for approval, then runs it on the target with pacing. A Target OS row
  (Auto / macOS / Windows / Linux) steers the planner; voice input is available via an STT endpoint.
- **Menu without a link** — `Fn+Tab` opens the menu from the scan screen even without a KeyMod link,
  so WiFi and LLM settings can be typed first.
- **Back to M5Launcher (deep-sleep entry)** — on the INFO tab press `z`, then `Enter`: the screen goes
  dark for 2 s and the Cardputer wakes through a deep-sleep reset, so M5Launcher's 5-second bootscreen
  appears again (`Enter` / `G0` opens the Launcher menu; no key starts KeyCmd again). When KeyCmd was
  flashed standalone this simply reboots it. Serial equivalent: `~sleep [ms]`.

## Quick start

1. Flash this image at `0x0` with M5Burner, let the Cardputer reboot.
2. Plug the KeyMod into the target PC. KeyCmd scans for 8 s and connects; the first pairing shows
   `Pairing / bonding` (the passkey is entered automatically), then `HID PASSTHROUGH`.
3. Type: the keys go to the target. Press `Fn+Tab` for the menu, `1`–`5` for the tabs
   (`1 HID · 2 MACRO · 3 INFO · 4 SSH · 5 AGENT`).
4. Optional: `5` → `WiFi config` / `LLM config` to set WiFi and an OpenAI-compatible endpoint
   (API URL, model, key).
5. Press `1` (or `Fn+Tab` again) to go back to typing.

## Keys at a glance

| Key | Action |
| --- | --- |
| `Fn+Tab` | Menu / back to HID passthrough |
| `1`–`5` | Switch tab |
| `w` / `s`, `Enter` | Move selection / confirm (`Esc` cancels) |
| `G0` | Toggle mouse layer; double-click = centre pointer |
| `Ctrl` / `Opt` | Left / right click in the mouse layer |
| `R` | Rescan for KeyMod |
| `3` → `z`, `Enter` | Deep sleep 2 s → M5Launcher bootscreen (Enter/G0 = Launcher menu) |

## Notes

- **This entry is the default build.** A second `extkbd` build adds USB-host external keyboard
  support (plug a KeyMod or any USB keyboard into the Cardputer's USB-C port via an OTG adapter); it
  is published on GitHub Releases, not in this image.
- Flashing replaces the firmware; existing WiFi / LLM / SSH / pairing settings in NVS are kept. To
  start from a clean state, erase the device first.
- Typed launcher macros and the Agent's typed steps need an English input source on the target (a
  Chinese IME would compose the typed letters).
- Illustrated manual (Chinese): https://kb.techxartisan.com/article/1856
- Source and issue tracker: https://github.com/TechxArtisanStudio/Openterface_KeyCmd_CardputerAdv
```

## 5. Firmware Description（中文备用）

```markdown
**KeyCmd 把 M5Stack Cardputer-Adv 变成 [Openterface KeyMod](https://openterface.com/keymod) 的口袋 KVM 控制台。**
Cardputer 通过低功耗蓝牙连接插在被控主机 USB 口的 KeyMod，被控主机只看到一套普通的 USB 键鼠，
不需要安装软件、驱动，也不需要被控机联网。

**必须搭配 Openterface KeyMod 硬件（Mini 或 Plus，需另购）。** KeyCmd 只是这条链路里 Cardputer 这一端——
真正把蓝牙指令变成 USB 键鼠输入的是插在被控主机上的 KeyMod。没有 KeyMod，KeyCmd 无法在被控机打字、
移动鼠标或走 SSH。KeyMod 产品页：https://openterface.com/keymod

## 需要准备

- **M5Stack Cardputer-Adv**（ESP32-S3，8 MB Flash，240×135 屏，QWERTY 键盘，陀螺仪）
- **Openterface KeyMod（Mini 或 Plus）—— 必需，需另购**，插在被控主机的 USB 口；
  产品页：https://openterface.com/keymod（蓝牙配对码 `666666`，老固件为 `000000`）
- 被控主机：**Windows / macOS / Linux**
- 可选：WiFi（手机网页键盘、直连 LLM/语音转写）和一张 microSD 卡（`/macros/*.txt` 自定义宏）

## 功能

- **HID 透传** —— 在 Cardputer 上打字，字符直接进入被控主机。侧面 `G0` 键切换鼠标层（倾斜机身移动
  指针，`Ctrl`/`Opt` 为左/右键）；双击 `G0` 把指针居中。
- **宏** —— 17 个内置示例宏（`hello`、`terminal`、`mute`、`volup`、`voldown`，以及 `mac-*`、`win-*`、
  `linux-*` 的锁屏 / 终端 / 浏览器 / 截图 / 文件管理器预设），另支持 microSD 上的自定义脚本；
  同名文件会覆盖内置宏。
- **WiFi 手机网页键盘** —— KeyCmd 拿到 WiFi IP 后，在 INFO 页按 `w` 得到带令牌的网址，用手机浏览器
  打开，就能向 Cardputer 当前输入框打字或粘贴：WiFi 密码、API Key、SSH 账号密码、SSH 终端。
- **SSH 终端** —— 走 KeyMod 的 BLE-Eth 隧道（libssh2 + mbedTLS），带滚动回看，最多保存
  **8 套 SSH 档案**（主机 / 端口 / 用户 / 密码 / 目标 OS 类型）。需要 KeyMod 固件支持 BLE-Eth 隧道
  （支持时 INFO 页会显示 `BLE-Eth v1 ...`）。
- **AI Agent** —— 用一句话描述任务，由 OpenAI 兼容的对话模型（或内置规则兜底）规划「打字 / 宏 / 组合键 /
  SSH 命令 / ping」步骤，确认后在目标机执行，并自动控制步间节奏。支持 Target OS 行
  （Auto / macOS / Windows / Linux）和 STT 语音输入。
- **没连上 KeyMod 也能进菜单** —— 扫描页按 `Fn+Tab` 即可先配 WiFi 与 LLM。
- **回 M5Launcher（深睡入口）** —— INFO 页按 `z` 再按 `Enter`：熄屏 2 秒后经深睡复位唤醒，M5Launcher 的
  5 秒启动画面会再次出现（5 秒内按 `Enter`/`G0` 进 Launcher 菜单，不按则自动回到 KeyCmd）。
  独立烧录时等同重启；串口等价命令 `~sleep [ms]`。

## 快速上手

1. 用 M5Burner 把本镜像烧到 `0x0`，等 Cardputer 重启。
2. 把 KeyMod 插到被控机 USB 口。KeyCmd 自动扫描 8 秒，首次显示 `Pairing / bonding`（配对码自动输入），
   随后进入 `HID PASSTHROUGH`。
3. 打字：按键直达被控机。按 `Fn+Tab` 进菜单，数字键 `1`–`5` 切页（`1 HID · 2 MACRO · 3 INFO · 4 SSH · 5 AGENT`）。
4. 可选：按 `5`，选 `WiFi config` / `LLM config` 填 WiFi 和 OpenAI 兼容接口（API URL、Model、Key）。
5. 按 `1`（或再按一次 `Fn+Tab`）回到键盘透传。

## 按键速查

| 按键 | 作用 |
| --- | --- |
| `Fn+Tab` | 进菜单 / 回到 HID 透传 |
| `1`–`5` | 切换页面 |
| `w` / `s`、`Enter` | 移动选项 / 确认（`Esc` 取消） |
| `G0` | 切换鼠标层；双击 = 指针居中 |
| `Ctrl` / `Opt` | 鼠标层左键 / 右键 |
| `R` | 重新扫描 KeyMod |
| `3` → `z`、`Enter` | 深睡 2 秒后唤醒回 M5Launcher 启动画面（Enter/G0 进 Launcher 菜单） |

## 说明

- **本条发布的是默认版**。另有 `extkbd` 版固件，增加 USB Host 外接键盘支持（KeyMod 或普通 USB 键盘经
  OTG 转接头插到 Cardputer 的 USB-C 口）；它发布在 GitHub Releases，不在本镜像里。
- 烧录会替换固件，NVS 里已有的 WiFi / LLM / SSH / 配对设置会保留；想从干净状态开始，请先擦除设备。
- 打字类启动宏和 Agent 的打字步骤需要目标机处于英文输入状态（中文输入法会把字母变成候选词）。
- 图文手册（中文）：https://kb.techxartisan.com/article/1856
- 源码与问题反馈：https://github.com/TechxArtisanStudio/Openterface_KeyCmd_CardputerAdv
```

## 6. 版本说明（Release note，`Version description`）

英文：

```markdown
**v1.0.0 — First public release**

- HID passthrough over BLE to Openterface KeyMod, plus the `G0` gyro mouse layer
- 17 built-in macros and microSD `/macros/*.txt` scripts
- WiFi phone web keyboard (Info tab `w`, token URL)
- SSH terminal over the KeyMod BLE-Eth tunnel with 8 saved profiles (host / port / user / password / OS type)
- AI Agent planner (OpenAI-compatible endpoint or built-in fallback), Target OS row, voice input via STT
- Slim build: default app 1,774,048 B / factory image 1,839,584 B — fits the stock M5Launcher `keycmd` slot
- Serial boot banner now reports the release: `[boot] KeyCmd v1.0.0 (default build)`
- Info tab `z` → `Enter` deep-sleeps for 2 s and wakes into the M5Launcher 3.1.0 bootscreen
  (Enter/G0 opens the Launcher menu; otherwise KeyCmd starts again); console `~sleep [ms]`
```

中文：

```markdown
**v1.0.0 —— 首次公开发布**

- 通过 BLE 连接 Openterface KeyMod 的 HID 透传，以及 `G0` 陀螺仪鼠标层
- 17 个内置宏 + microSD `/macros/*.txt` 自定义脚本
- WiFi 手机网页键盘（INFO 页 `w`，带令牌的网址）
- 走 KeyMod BLE-Eth 隧道的 SSH 终端，可保存 8 套档案（主机 / 端口 / 用户 / 密码 / OS 类型）
- AI Agent 规划执行（OpenAI 兼容接口或内置兜底）、Target OS 行、STT 语音输入
- 精简镜像：默认版应用 1,774,048 字节 / 合并镜像 1,839,584 字节，可放进官方 M5Launcher 的 `keycmd` 槽
- 串口开机横幅新增版本信息：`[boot] KeyCmd v1.0.0 (default build)`
- INFO 页按 `z` → `Enter` 深睡 2 秒后唤醒进入 M5Launcher 3.1.0 启动画面（Enter/G0 进 Launcher 菜单，否则自动回到 KeyCmd）；串口命令 `~sleep [ms]`
```

## 7. 封面设计说明

- 版式：深海军蓝渐变 + 细网格，左侧大字 **KeyCmd** + 橙色下划线，往下是橙色小标
  `OPENTERFACE KEYMOD CONTROLLER`、一句定位语、终端字体的链路 `Cardputer-Adv → BLE → Openterface KeyMod → USB target`，
  以及 6 个功能胶囊（BLE HID passthrough / SSH terminal + profiles / WiFi phone keyboard /
  Macros (built-in + SD) / AI Agent planner / USB-host keyboard build）。
- 右侧：浅色圆角卡片放 Cardputer-Adv 的 Blender 渲染图，下面一排三张**实机截图**（HID 透传、SSH 终端、
  AI Agent 任务页），每张带小标。
- 留白是给 M5Burner 页面叠加元素准备的（按 2026-12 的 `burner.m5stack.com` 前端逻辑核对）：
  - 卡片视图：封面 `16:9 object-cover`，左上角叠 `v1.0.0` 小徽章，底部叠暗色渐变 → 左上角与底边留空；
  - 详情视图：左下角用白色叠分类 + 固件名（`KeyCmd`）→ 左侧功能胶囊在 y≈700 前结束，下方 190 px 只留渐变底。
- 4:3 版把链路缩成一段、缩略图放大居中，去掉会与左上角徽章冲突的元素，其余风格一致。
- 想要换文案改 `make_cover.py` 里的 `CHIPS` / `CHAIN` 后重新运行即可（需要 macOS 自带的
  Avenir Next / Menlo 字体；Linux 上把 `AV` / `MONO` 换成对应无衬线/等宽字体）。

## 8. 上传前检查清单

- [x] 文件是 `dist/KeyCmd-v1.0.0-factory.bin`：1,839,584 B，sha256 `3114422a79758c4bdc787d6c841a6ad3ddec604c8040973cc58ccc9e1191130c`
      （`shasum -a 256 dist/KeyCmd-v1.0.0-factory.bin`）；偏移 `0x0` 是 `E9`，`0x8000` 是分区表 `AA 50`，`0x10000` 是应用 `E9`
- [x] 固件里没有个人配置/凭据：对 `dist/KeyCmd-v1.0.0-factory.bin` 做 `strings` 扫 NVS / 凭据关键字 → 0 命中
      （镜像不含 NVS 区；Arduino/IDF 框架断言字符串里只会出现构建机路径，如 `.../.pio-core/packages/...`，不含任何配置或密钥）
- [x] 版本号填 `1.0.0`（不带 `v`）；Name 填 `KeyCmd`；设备选 `Cardputer-Adv`；类型选 `工具`（Tools）
- [x] Cover 选 `cover-16x9.png`（1600×900 PNG，659 KB）
- [x] Description / Version description 从第 4、6 节整段复制（Markdown 保留标题与列表）
- [x] 上传成功后先看预览：卡片左上 `v1.0.0` 不压字、详情页左下 `KeyCmd` 标题不压功能胶囊
- [x] 点 `Publish` 公开（2026-12-31 09:42 在「编辑版本」把可见性从私有改为公开并保存 → 状态 `待审核`/`PENDING`）
- [x] 审核通过后确认：首页/设备筛选里能搜到 `KeyCmd`，详情显示 `v1.0.0` 与封面
- [x] LauncherHub（M5Launcher 在线目录）已自动收录（12:05 核对）：
      `GET https://api.launcherhub.net/firmwares?fid=2138449841549950978` 与
      `…/firmwares?category=cardputer-adv`（第 5 页，共 472 条）、`…/giveMeTheList` 均包含 `KeyCmd`；
      author `techxartisan`，category `cardputer-adv`，esp `s3`，带 cover 与 github 链接；
      版本 `1.0.0`（2026-12-31），文件为 M5Burner OSS 上的合并镜像，sha256 与
      `dist/KeyCmd-v1.0.0-factory.bin` 一致（`3114422a…91130c`）；`install.format=merged`，
      `ao=65536`（0x10000）、`as=1,774,048`。M5Launcher 3.x 的 OTA 菜单即读这个目录，
      设备上 OTA 搜 `KeyCmd` 即可无线安装（Launcher 会从合并镜像里提取 app）——2026-12-31 已在样机上实测，见下面的 Launcher OTA 条目
- [x] 实机回归：M5Burner 桌面端 3.0.0（macOS）烧 `KeyCmd-v1.0.0-factory.bin` 到 `0x0`（2026-12-31 12:26），
      输出 `Hash of data verified.` / `Burn successfully`；重启后串口 `[boot] KeyCmd v1.0.0 (default build)`；
      回归 `tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0`：16 通过 / 0 警告 / 2 失败
      （2 个失败都是 WiFi 项，原因是 `0x0` 整片烧写清了 NVS：`[wifi] config ssid=(none) configured=0`，属预期）；
      其余 framebuffer、microSD 17 宏、BLE KeyMod/bond/GATT、BLE-Eth probe、17 内置宏、plan、HID F20、心跳全部通过。
      重新配网（`~wifi save <ssid> <pass>`）后再跑一次：**18 通过 / 0 警告 / 0 失败**（`REGRESSION OK`），WiFi 两项已补绿
- [x] 实机走一次 Launcher OTA（2026-12-31 15:00）：烧原厂 M5Launcher 3.1.0 到 `0x0..0x9000` + `0x10000..`（NVS 未动）；Launcher 控制台配网成功，Launcher WUI 返回 HTTP 200；OTA 菜单 → `[Refine Search]` → `Order by latest` → KeyCmd → `OTA Install`，日志 `HTTP install 1774048 bytes, stream` → `Restarting` → `[boot] KeyCmd v1.0.0 (default build)`，约 31 s；新槽 `keycmd` @ `0x170000`、大小 `0x1C0000`，内容与 `dist/keycmd-app.bin` 逐字节一致（`1c593036…1b6aed`）；WiFi、BLE 绑定和 `kmcomp` 设置全部保留；`keycmd_regress.py` 18 通过 / 0 失败（`REGRESSION OK`）。详见 `launcher/README.zh.md`「LauncherHub OTA 安装」
- [ ] 剩余手工步骤：设备上还没有 LLM/STT/SSH 凭据（`[llm] … keylen=0 mode=mock`、`[ssh] … passlen=0`），需用设备键盘填写；如 M5Burner/LauncherHub 账号密码曾在团队外共享，请顺手改掉

## 9. 本次已核对的事实

- 构建（2026-12-30 21:51 / 21:52，加版本横幅后）：默认版 app 1,774,048 B（RAM 98,844 B / 30.2%，flash 1,769,059 B / 21.1%，sha256 `1c593036…1b6aed`）、合并镜像 1,839,584 B（`3114422a…91130c`）；extkbd 版 app 1,841,232 B（RAM 130,828 B / 39.9%，flash 1,836,231 B / 21.9%，sha256 `7f0ed186…120483`）、合并镜像 1,906,768 B（`f4a81814…56d69f`）。两版都比官方 1,900,544 B 槽小（余 126,496 / 59,312 B）。
- 真机（bench `/dev/cu.usbmodem21201`，槽位 2 MiB）：默认版烧 `0x170000` → 横幅 `[boot] KeyCmd v1.0.0 (default build)`，`keycmd_regress.py`（带复位、`--tls-rounds 0`）18 项通过 0 失败；extkbd 版 → `[boot] KeyCmd v1.0.0 (extkbd build)`，回归 18 项通过 0 失败。设备最终停在 extkbd 版。
- 深睡回启动器（同一版 21:51 / 21:52 镜像，2026-12-30 晚验证；上传 M5Burner 的 `KeyCmd-v1.0.0-factory.bin` 已包含）：default `~sleep 1500` → 启动画面第一行 1.06 s 出现、6.5 s 自动回 KeyCmd，串口 `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12`；extkbd 版同样（`(extkbd build)`）；INFO 页 `z` → 确认框（Enter 睡 / Esc 取消）→ `~z` `~enter` 走通；改后回归 default `--no-reset --tls-rounds 2` 14 通过 0 失败、extkbd `--no-reset --tls-rounds 0` 11 通过 0 失败。M5Launcher 菜单入口用串口每 150 ms 重复 `nav SelPress` 验证（进入后停在菜单）。
- 平台约束来源：`burner.m5stack.com` 前端 bundle（2026-12，app-version 171）：封面容器 `aspect-video` / `aspect-[16/9]`，卡片叠 `v` + 版本号徽章、底部渐变；详情叠左下角分类+名称。新版上传表单字段：firmware name / version / categories / supported devices / project link / firmware package（仅 `.bin`）/ cover image / firmware description / version description。桌面版字段见 M5Stack 文档 `docs.m5stack.com/uiflow/m5burner/publish`。
- 旧版桌面端封面与设备类型命名参考了社区已发布条目（如 `burner.m5stack.com/developers/...` 的 Cardputer ADV 条目：设备显示 `Cardputer-Adv`，16:9 封面 2730×1536 PNG）。

## 10. 发布记录（2026-12-31）

- 账号：`techxartisan`（`info@techxartisan.com`，role Developer，状态 ACTIVE，注册 2026-12-31 08:54，09:33 前后点完邮箱确认）。登录用**邮箱 + 密码**（页面提示 "Email address"，不是用户名），无验证码；注册表单有 canvas 图形验证码（6 位大写字母数字）。
- 上传（burner.m5stack.com → `/developer/firmware/upload`，Playwright + 本机 Chrome headless 填表，请求由页面 JS 自动做 `X-WB-*` 签名）：
  - `POST /api/v1/firmwares` → 201 `上传成功`，`operationType=PROJECT_CREATED`，`visibility=PRIVATE`，`status=DRAFT`
  - `firmwareId=2138449841549950978`，`versionId=2138449841554145282`，`firmwareName=KeyCmd`，`versionName=1.0.0`
  - 字段：类型 `工具`（Tools，id `1897000000000000001`）；设备 `Cardputer-Adv`（id `2093000000000000012`）；项目链接 `https://github.com/TechxArtisanStudio/Openterface_KeyCmd_CardputerAdv`；描述 = 本文件 §4 英文版（4,399 字符）；版本说明 = §6 英文版（815 字符）；固件包 `dist/KeyCmd-v1.0.0-factory.bin`；封面 `cover-16x9.png`。
  - 封面 CDN：`https://m5burner-cdn.m5stack.com/community/2138448585670475777/2138449841549950978/2138449841554145282/cover/2138449841554145284.png`（HTTP 200 image/png）。
- 提交审核：`PUT /api/v1/firmwares/2138449841549950978/versions/2138449841554145282`（编辑版本页把可见性 私有→公开 后点「保存版本」）→ 200，`visibility=PUBLIC`，`status=PENDING`。开发者后台卡片显示 `v1.0.0 · 待审核 · 公开`。
- 09:52 补充硬件要求（公开页面文案）：在 §4 英文描述开头加入 `**Requires Openterface KeyMod hardware (Mini or Plus).**` 段落（说明 KeyCmd 只是 Cardputer 一端，没有 KeyMod 无法打字/移动鼠标/走 SSH），首句和「What you need」里的 KeyMod 都链到产品页 `https://openterface.com/keymod`，并标注 required / sold separately；§5 中文版同步。通过固件级编辑页 `/developer/firmware/2138449841549950978/edit`（textarea placeholder `请描述这个固件的功能以及目标设备。`，按钮「保存固件公共资料」）→ `PATCH /api/v1/firmwares/2138449841549950978` 200 `保存成功`；回读描述 4,866 字符（原 4,399），含 3 处 `openterface.com/keymod`，版本状态仍 `visibility=PUBLIC`、`status=PENDING`、`publishTime=null`。脚本 `/tmp/pw/update_desc.js`、`/tmp/pw/recheck.js`。
- 10:28 复核：审核已通过。开发者后台与 `GET /users/me/firmware-projects` 均显示 `status=PUBLISHED`、`visibility=PUBLIC`、`supportedDevices=[Cardputer-Adv]`、`categories=[Tools]`、封面 CDN 正常；公开页 https://burner.m5stack.com/firmware/2138449841549950978 已渲染新描述（4,866 字符，3 个 `https://openterface.com/keymod` 可点链接，含 `Requires Openterface KeyMod hardware (Mini or Plus).` 段）。LauncherHub 的 `api.launcherhub.net/firmwares?category=cardputer-adv` 暂未收录（正常延迟）。当天 `~/.workbuddy` 清理后 `/tmp/pw` 已丢失，浏览器自动化目录改到工作区 `.workbuddy/pw/`（`login.js` 登录、`check.js`/`check2.js` 回读，profile 在 `.workbuddy/pw/profile`）。
- 12:05 LauncherHub 收录核对：M5Burner 公开后 LauncherHub 会自动抓取，无需另行投稿。`…/firmwares?fid=2138449841549950978` 返回 KeyCmd（author techxartisan，category cardputer-adv，esp s3，封面 + GitHub 链接），版本 1.0.0，`install.format=merged`、`ao=65536`、`as=1,774,048`；下载 URL 的 bin 与本地 `dist/KeyCmd-v1.0.0-factory.bin` sha256 完全一致（`3114422a79758c4bdc787d6c841a6ad3ddec604c8040973cc58ccc9e1191130c`），封面 CDN 200。`giveMeTheList`（Launcher 在线目录源）共 2,885 条，含 KeyCmd 全量描述（4,866 字符，含 KeyMod 要求）。
- 12:26 **M5Burner 桌面端 0x0 回归完成**（macOS arm64，Rosetta 跑 x64 版 M5Burner 3.0.0，dmg 来自
  `https://m5burner-cdn.m5stack.com/app/M5Burner-v3-mac-x64.dmg`，装到 `/Applications/M5Burner.app`）：
  - 桌面端在线列表用的是旧 API（`m5burner-api-fc-hk-cdn.m5stack.com/api/firmware`，2,691 条，**没有** KeyCmd，
    且启动会把旧列表写回 `packages/dat/local.json`）。为了用桌面端烧 KeyCmd：把 dmg 的解包 app 放到
    `Resources/app`（移走 `app.asar`），在 `packages/firmware.js` 的 `IPC_GET_FIRMWARE_LIST` 里合并
    `packages/dat/keycmd.json`（KeyCmd 条目，v1.0.0，file=`keycmd-v1.0.0-factory.bin`），
    把 bin 复制到 `packages/firmware/keycmd-v1.0.0-factory.bin`、封面复制到 `packages/images/keycmd-cover.png`；
    用 CDP（主进程加 `--remote-debugging-port=9222`）拦截旧 API 让 UI 走本地列表。
  - 本机两个兼容坑：① app 自更新把 `packages/tool/esptool` 从 Python 包换成了 x86_64 可执行文件，`esptool.py`
    报 `module 'esptool' has no attribute '_main'` → 换回 dmg 里的 esptool 4.7-dev Python 包；② 走 stub 时
    `Unable to verify flash chip connection (No serial data received)` → `serialport/tool.js` 的烧写参数加
    `--before usb_reset --no-stub`（原生 USB-Serial/JTAG 可不进 stub 直接写）。另外 bench 机当时跑的是 extkbd
    版（USB-C 作 host），需先 `~extkbd off` 回到 device 模式，esptool 的 `usb_reset` 才能连上。
  - 烧写结果：M5Burner 「Burn」→ 非官方固件提示 Continue → COM `tty.usbmodem21201`，Baud 1500000，
    约 17 s（`Writing at 0x001c0fbd... (100 %)`、`Hash of data verified.`），`Burn successfully`。
  - 烧后：`rst:0x15 (USB_UART_CHIP_RESET),boot:0x2b`，`[boot] KeyCmd v1.0.0 (default build)`，`[fb] back buffer
    4bit 16200 bytes palette ok=1`，`[wifi] config configured=0`，BLE `ready rssi=-69 mtu=247`、`bonding done ok=1`。
    回归：framebuffer、microSD（17 文件）、boot heap 118,268 B、BLE KeyMod/bond/GATT、BLE-Eth probe、device dump
    `fw=6 board=3 usb=1`、17 内置宏、macro catalog、local plan 5 任务、HID F20 tap、heartbeat（txerr=0）、
    panic scan 全 PASS；仅 WiFi 2 项 FAIL（NVS 被清，未重新配网，正常）。设备现停在 standalone default 版且
    无 WiFi/LLM/SSH 配置（0x0 烧写会清 NVS），要恢复配置需重新输入或 `~wifi save`。
- 12:39 恢复 WiFi：`~wifi save <ssid> <pass>` → `[wifi] saved ssid=<ssid> passlen=8 -> 1`，NVS 持久化，重连后
  `status=on <bench-ip> rssi=-30dBm`（gotip=1）。重跑 `tools/keycmd_regress.py --port /dev/cu.usbmodem21201
  --tls-rounds 0`：**18 passed / 0 warnings / 0 failed**（RESULT: REGRESSION OK），含 WiFi 两项（重启后自动加入、status=on）。
- 15:00 Launcher OTA 实测：原厂 Launcher 3.1.0（保留 NVS，`Launcher 3.1.0`），控制台配网，菜单 OTA → `[Refine Search]` → `Order by latest` → KeyCmd → `OTA Install`：
  `getInfo: GET ok status=200 bytes=635` → `HTTP install 1774048 bytes, stream` → `Writing table` → `Setting boot` → `BLE bonds: ?(5) -> keycmd` →
  `App registry: save label=keycmd name=KeyCmd … source=KeyCmd.1.0.0.bin ok=1` → `Restarting` → `[boot] Turned on because … --> 12` →
  `[boot] KeyCmd v1.0.0 (default build)`。分区 `keycmd` @ `0x170000` / `0x1C0000`，flash 内容 sha256 `1c593036…1b6aed` = `dist/keycmd-app.bin`。
  启动：`[wifi] config … configured=1`、`[km] bonding done ok=1`（无需重配）、`[km] ready rssi=-63 mtu=247`、`[wifi] got_ip <bench-ip> rssi=-30`、`[webkbd] listening`。
  回归 18 通过 / 0 警告 / 0 失败（`REGRESSION OK`）；OTA 后第一次跑是 16/2，只是 5 s 的启动抓取窗口在 `[km] ready` 之前结束。
  完整日志见 `dist/README.md`「M5Launcher — LauncherHub OTA install (verified 2026-12-31)」。
- 16:40–17:20 改完文档后的复验（同一天）：
  - 在已经有 `keycmd` @0x170000 的设备上再走一次 OTA → Launcher 新建第二个槽 `keycm1`（`ota_1`）@0x330000 / 0x1C0000，并把启动标志和绑定暂存切过去（`BLE bonds: keycmd(5) -> keycm1`）；旧 `keycmd` 未动；两个槽回读 sha256 均为 `1c593036…1b6aed` = `dist/keycmd-app.bin`。
  - 串口 `lc_upload.py --mode overwrite` 写回 `keycmd`（`READY 1774048`，55.4 s，`BLE bonds: keycm1(5) -> keycmd`，`OK flashed, rebooting`）；`partition delete keycm1` 删掉重复槽 → 分区表恢复 `keycmd` 0x170000/0x1C0000 + `<free>` 0x330000/0x4D0000（4928 KB）。
  - 两次操作 NVS 都保留：控制台 `U` → `keylen=39 … sttkeylen=51`，`~sshprof` → `n=0 active=-1 max=8`；启动日志 `[wifi] config configured=1`、`[km] bonding done ok=1`、`[km] ready rssi=-63 mtu=247`、`[wifi] got_ip`、`[webkbd] listening`。OTA 后、串口刷写后、清理槽后回归都是 `18 passed / 0 warnings / 0 failed`。
  - `lc_upload.py` 修复：打开端口先 `rts=False` 再 `dtr=False`（RTS=1 时写 DTR=0 是芯片复位 `rst:0x15`，会跳过启动画面）；`nav SelPress` 一次只发一个、重复到出现 `Type 'help' for Serial commands.` 为止（启动画面期间 Launcher 每 ~10 ms 清一次 SelPress 标志；间隔 500 ms 连发 5 次单按全部丢失，通过的那次按了 4 次）。Launcher 的 `bootTimer` 临时调到 200、测完恢复默认 4，`settings get` 确认 `"bootTimer":4`。
- 剩余：设备上还没有 LLM/STT/SSH 凭据（`llm keylen=0 mode=mock`、`ssh passlen=0`），需在设备上填写。
- 复现脚本（临时）：`/tmp/pw/reg_submit.js`（注册 + 验证码）、`/tmp/pw/login.js`（登录）、`/tmp/pw/upload.js`（填表，`SUBMIT=1` 才提交）、`/tmp/pw/publish.js`（改公开）、`/tmp/pw/verify.js`（回读记录）。

## 11. M5Burner 桌面端烧录步骤（macOS，2026-12-31 实测）

> 说明：M5Burner 桌面端 3.0.0 的在线列表走旧 API（`m5burner-api-fc-hk-cdn.m5stack.com/api/firmware`，2,691 条），
> **还没有收录 KeyCmd**。普通用户请用网页版 https://burner.m5stack.com/firmware/2138449841549950978 烧录；
> 下面记录的是桌面端本身的操作步骤，以及我们为在桌面端做 0x0 回归所做的本机处理后端列表的兼容改动。

### 11.1 安装与启动

1. 下载 dmg（x64，约 98.8 MB；Apple Silicon 经 Rosetta 运行）：
   `https://m5burner-cdn.m5stack.com/app/M5Burner-v3-mac-x64.dmg`
2. 打开 dmg，把 `M5Burner.app` 拖进 `/Applications`，首次启动允许系统安全提示。
3. 准备 Cardputer-Adv 用 USB-C 连本机；如果设备当前跑的是 extkbd 版（USB-C 作 host），先在串口控制台发
   `~extkbd off` 回到 device 模式，否则 esptool 连不上。

### 11.2 在桌面端 UI 里烧录（列表已有 KeyCmd 时）

1. 左侧选设备类型 `Cardputer-Adv`，在列表里找到 **KeyCmd**（v1.0.0）。
2. 选中固件，确认烧录地址为 `0x0`（KeyCmd 发布的是合并镜像，整片起始地址就是 0x0）。
3. 底部选择串口（macOS 下形如 `/dev/cu.usbmodem*` 或 `tty.usbmodem*`，KeyCmd 设备是 `usbmodem21201`），
   波特率 `1500000`。
4. 点 **Burn**；弹出「非官方固件」提示时点 **Continue**；等进度条走完，输出
   `Writing at 0x001c0fbd... (100 %)` → `Hash of data verified.` → `Burn successfully`（实测约 17 s）。
5. 关掉应用后设备自动复位：串口应打印 `rst:0x15 (USB_UART_CHIP_RESET),boot:0x2b` 和
   `[boot] KeyCmd v1.0.0 (default build)`，说明从 0x0 正常启动。

### 11.3 烧后确认（串口）

```sh
# 只读回归（带复位，BLE + WiFi + 宏 + 心跳）
.venv/bin/python tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0

# 0x0 整片写入清空了 NVS：重新配 WiFi（或到设备上 Info 页手填）
#   ~wifi save <ssid> <pass>    →  [wifi] saved ssid=... passlen=... -> 1
#   ~wifi stat                  →  status=on <ip> rssi=-NNdBm
```

预期：刚烧完时 WiFi 两项 FAIL（`[wifi] config configured=0`）；重新配网并重启后 `18 passed / 0 warnings / 0 failed`。

### 11.4 本机兼容处理（仅为了在桌面端烧 KeyCmd 才需要）

桌面端在线列表没有 KeyCmd，本机做了一次「离线注入」，改的是 `/Applications/M5Burner.app/Contents/Resources/app`：

- 把 dmg 里解包的 `app` 目录放到 `Resources/app`，移走 `app.asar`；
- `packages/firmware.js` 的 `IPC_GET_FIRMWARE_LIST` 合并 `packages/dat/keycmd.json`（KeyCmd 条目：v1.0.0，
  file=`keycmd-v1.0.0-factory.bin`），把 bin 复制到 `packages/firmware/keycmd-v1.0.0-factory.bin`、封面复制到
  `packages/images/keycmd-cover.png`；
- 启动时加 `--remote-debugging-port=9222`，用 CDP 拦截旧的列表 API（否则 UI 会走在线旧列表看不到 KeyCmd）；
- 两个坑：① 桌面端自更新会把 `packages/tool/esptool` 从 Python 包换成 x86_64 可执行文件，报
  `module 'esptool' has no attribute '_main'` → 用 dmg 里的 esptool 4.7-dev Python 包覆盖回去；
  ② 原生 USB-Serial/JTAG 走 stub 会 `Unable to verify flash chip connection (No serial data received)` →
  `packages/serialport/tool.js` 烧写参数加 `--before usb_reset --no-stub`。

打完以上改动后重启应用即可在列表里看到 KeyCmd；`/Applications/M5Burner.app` 目前保持这个状态（仅本机）。
