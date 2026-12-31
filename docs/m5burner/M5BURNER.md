# M5Burner release package (v1.0.0)

*Languages: **English** | [中文](M5BURNER.zh.md)*

Version number, description copy and covers prepared for publishing **KeyCmd** to M5Burner
(`USER CUSTOM → Publish` / developer upload at [burner.m5stack.com](https://burner.m5stack.com)).
The developer account `techxartisan` (email `info@techxartisan.com`) was registered and activated on
2026-12-31; KeyCmd v1.0.0 is uploaded (firmware ID `2138449841549950978`, version ID
`2138449841554145282`) and **approved and public before 10:30 on 2026-12-31**: status `PUBLISHED`,
public page https://burner.m5stack.com/firmware/2138449841549950978 (see the §10 publishing record).
Login at `/login` uses email + password. Flash regression: the uploaded
`KeyCmd-v1.0.0-factory.bin` was flashed at `0x0` with the **M5Burner 3.0.0 desktop app** on macOS and
passed the regression (steps in §11, record in §10).

## 1. Files in this directory

| File | Notes |
|---|---|
| `cover-16x9.png` | **Primary cover**, 1600×900 PNG (659 KB). The new M5Burner card / detail cover is 16:9 |
| `cover-4x3.png` | Backup cover, 1440×1080 PNG (621 KB), for old lists / third-party aggregators still showing 4:3 |
| `make_cover.py` | Cover generator (PIL + real-device screenshots + Blender render); edit the copy and regenerate: `python3 docs/m5burner/make_cover.py` |
| `../dist/KeyCmd-v1.0.0-factory.bin` | **Firmware uploaded to M5Burner** (merged image, flash at `0x0`; identical to `dist/keycmd.bin`, 1,839,584 B) |
| `../dist/KeyCmd-1.0.0.bin` | App-only image for M5Launcher (identical to `dist/keycmd-app.bin`, 1,774,048 B; stem `keycmd`, so Launcher 3.1.0 in-place update matching works) |

Cover assets: three real-device screenshots from `docs/keycmd-manual/shots/` (HID / SSH / Agent) and
the Cardputer-Adv render `blender/cardputer_adv/out/render_detail.png`. No personal LAN IPs,
usernames or hostnames appear on the cover.

## 2. Version number

- **Version: `1.0.0`** (first public release, semantic versioning; later `1.1.0` / `1.1.1`).
- Enter **`1.0.0` without `v`** in the form: the new M5Burner adds the prefix automatically (rendered
  as `v1.0.0` on the card); the old desktop app follows the same convention.
- The firmware reports its own version: `platformio.ini` sets `-DKEYCMD_VERSION="1.0.0"`, and the
  serial boot banner prints `[boot] KeyCmd v1.0.0 (default build)` or `(extkbd build)`; use this line
  to tell versions and build types apart later.
- Release file names: `KeyCmd-v1.0.0-factory.bin` for the M5Burner upload; the GitHub Release file
  for M5Launcher stays `KeyCmd-1.0.0.bin` (Launcher 3.1.0 strips the version from the name and joins
  it with the slot stem — `KeyCmd` is what matches the installed slot); do not name the merged image
  in a way that could be taken for a Launcher package.

## 3. Field values

New web upload (`/developer/firmware/upload`, with categories, supported devices and a multiline
Markdown description):

| Field | Value |
|---|---|
| Firmware name / 固件名称 | `KeyCmd` |
| Version / 版本号 | `1.0.0` |
| Categories / 分类 | `Tools` (工具) mainly; `Utilities` / `Development & Learning` optional (tick what the form lists) |
| Supported devices / 适配设备 | `Cardputer-Adv` (only Cardputer-Adv; do not tick the first-gen Cardputer) |
| Project link / Github | `https://github.com/TechxArtisanStudio/Openterface_KeyCmd_CardputerAdv` |
| Firmware package / FirmWare | `dist/KeyCmd-v1.0.0-factory.bin` (merged image, address `0x0`, 1,839,584 B, sha256 `3114422a…91130c`) |
| Cover image / Cover | `docs/m5burner/cover-16x9.png` |
| Firmware description / Description | §4 English version (primary) or §5 Chinese version |
| Version description / 版本说明 | §6 `v1.0.0 — First public release` |

Old M5Burner desktop app (`USER CUSTOM → Publish`): `Name` = `KeyCmd`, `Version` = `1.0.0`,
`Description` = paste the whole §4 English text, `Device Type` = `Cardputer-Adv`, `Github` = the
repository link above, `FirmWare` = `KeyCmd-v1.0.0-factory.bin`, `Cover` = `cover-16x9.png`.

> Do not use M5Burner's built-in "Export" to dump an image from a real device: it reads the whole
> flash, including the WiFi password, LLM/STT API keys, SSH credentials and BLE pairing info in NVS.
> Upload only the clean merged image built from the repository — it contains no NVS region and no
> personal configuration.

## 4. Firmware Description (English, primary)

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

## 5. Firmware Description (Chinese backup)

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

## 6. Version description (Release note)

English:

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

Chinese:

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

## 7. Cover design notes

- Layout: deep navy gradient + fine grid, large **KeyCmd** + orange underline on the left, orange
  kicker `OPENTERFACE KEYMOD CONTROLLER`, a positioning line, the terminal-font chain
  `Cardputer-Adv → BLE → Openterface KeyMod → USB target`, and 6 feature pills (BLE HID passthrough /
  SSH terminal + profiles / WiFi phone keyboard / Macros (built-in + SD) / AI Agent planner /
  USB-host keyboard build).
- Right side: a light rounded card with the Cardputer-Adv Blender render; below it a row of three
  **real-device screenshots** (HID passthrough, SSH terminal, AI Agent task page), each with a small
  caption.
- Whitespace is reserved for the elements M5Burner overlays on the page (checked against the
  2026-12 `burner.m5stack.com` frontend logic):
  - Card view: cover `16:9 object-cover`, a small `v1.0.0` badge overlaid top-left, dark gradient
    overlaid at the bottom → keep the top-left corner and bottom edge clear;
  - Detail view: category + firmware name (`KeyCmd`) overlaid in white bottom-left → the left
    feature pills end before y≈700, and the lower 190 px carry only the gradient.
- The 4:3 version collapses the chain into one segment, enlarges and centres the thumbnails, and
  drops elements that would clash with the top-left badge; the rest of the style is the same.
- To change the copy, edit `CHIPS` / `CHAIN` in `make_cover.py` and rerun (needs the macOS-bundled
  Avenir Next / Menlo fonts; on Linux swap `AV` / `MONO` for equivalent sans-serif / monospace fonts).

## 8. Pre-upload checklist

- [x] File is `dist/KeyCmd-v1.0.0-factory.bin`: 1,839,584 B, sha256 `3114422a79758c4bdc787d6c841a6ad3ddec604c8040973cc58ccc9e1191130c`
      (`shasum -a 256 dist/KeyCmd-v1.0.0-factory.bin`); offset `0x0` is `E9`, `0x8000` is the partition table `AA 50`, `0x10000` is the app `E9`
- [x] No personal configuration / credentials in the firmware: a `strings dist/KeyCmd-v1.0.0-factory.bin` scan for
      NVS / credential markers returns 0 hits (the image has no NVS region; only build-machine paths inside
      Arduino/IDF framework assertion strings, e.g. `.../.pio-core/packages/...`, with no configuration or keys)
- [x] Version entered as `1.0.0` (no `v`); Name `KeyCmd`; device `Cardputer-Adv`; category `Tools`
- [x] Cover `cover-16x9.png` (1600×900 PNG, 659 KB)
- [x] Description / Version description copied verbatim from §4 and §6 (Markdown headings and lists kept)
- [x] After upload, check the preview: the card top-left `v1.0.0` does not cover text, and the detail-page bottom-left `KeyCmd` title does not collide with the feature pills
- [x] Clicked `Publish` (2026-12-31 09:42, changed visibility private → public on the Edit version page and saved → status `PENDING`)
- [x] Confirmed after approval: `KeyCmd` is searchable on the home page / device filter, detail shows `v1.0.0` and the cover
- [x] LauncherHub (M5Launcher online catalog) auto-indexed (checked 12:05):
      `GET https://api.launcherhub.net/firmwares?fid=2138449841549950978` and
      `…/firmwares?category=cardputer-adv` (page 5 of 472), `…/giveMeTheList` all contain `KeyCmd`;
      author `techxartisan`, category `cardputer-adv`, esp `s3`, with cover and github link;
      version `1.0.0` (2026-12-31), file is the merged image on M5Burner OSS, sha256 matches
      `dist/KeyCmd-v1.0.0-factory.bin` (`3114422a…91130c`); `install.format=merged`,
      `ao=65536` (0x10000), `as=1,774,048`. The M5Launcher 3.x OTA menu reads this catalog, so
      searching `KeyCmd` on the device installs it over the air (Launcher extracts the app from the merged image) — exercised on the bench device 2026-12-31, see the Launcher OTA item below
- [x] Hardware regression: M5Burner desktop app 3.0.0 (macOS) flashed `KeyCmd-v1.0.0-factory.bin` at `0x0` (2026-12-31 12:26),
      output `Hash of data verified.` / `Burn successfully`; after reboot serial prints `[boot] KeyCmd v1.0.0 (default build)`;
      `tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0`: 16 passed / 0 warnings / 2 failed
      (both failures were WiFi items because the `0x0` whole-flash write cleared NVS: `[wifi] config ssid=(none) configured=0`, expected);
      everything else passed: framebuffer, microSD 17 macros, BLE KeyMod/bond/GATT, BLE-Eth probe, 17 built-in macros, plan, HID F20, heartbeat.
      Re-entered WiFi (`~wifi save <ssid> <pass>`) and re-ran: **18 passed / 0 warnings / 0 failed** (`REGRESSION OK`), both WiFi items now green
- [x] Launcher OTA on a real device (2026-12-31 15:00): official M5Launcher 3.1.0 flashed to `0x0..0x9000` + `0x10000..` (NVS untouched); WiFi joined from the Launcher console and the Launcher WUI answered HTTP 200; OTA menu → `[Refine Search]` → `Order by latest` → KeyCmd → `OTA Install` printed `HTTP install 1774048 bytes, stream` → `Restarting` → `[boot] KeyCmd v1.0.0 (default build)` in ~31 s; new slot `keycmd` @ `0x170000`, size `0x1C0000`, byte-identical to `dist/keycmd-app.bin` (`1c593036…1b6aed`); WiFi, BLE bond and `kmcomp` settings preserved; `keycmd_regress.py` 18 passed / 0 failed (`REGRESSION OK`). Details in `launcher/README.md` §"LauncherHub OTA install"
- [ ] Remaining manual step: LLM/STT/SSH credentials are not set on the device (`[llm] … keylen=0 mode=mock`, `[ssh] … passlen=0`); fill them in with the device keyboard, and rotate the M5Burner/LauncherHub account password if it was shared outside the team

## 9. Facts verified this time

- Builds (2026-12-30 21:51 / 21:52, after adding the version banner): default app 1,774,048 B (RAM 98,844 B / 30.2%, flash 1,769,059 B / 21.1%, sha256 `1c593036…1b6aed`), merged image 1,839,584 B (`3114422a…91130c`); extkbd app 1,841,232 B (RAM 130,828 B / 39.9%, flash 1,836,231 B / 21.9%, sha256 `7f0ed186…120483`), merged image 1,906,768 B (`f4a81814…56d69f`). Both are smaller than the official 1,900,544 B slot (headroom 126,496 / 59,312 B).
- Real device (bench `/dev/cu.usbmodem21201`, 2 MiB slot): default build flashed to `0x170000` → banner `[boot] KeyCmd v1.0.0 (default build)`, `keycmd_regress.py` (with reset, `--tls-rounds 0`) 18 passed 0 failed; extkbd build → `[boot] KeyCmd v1.0.0 (extkbd build)`, regression 18 passed 0 failed. The device ended on the extkbd build.
- Deep sleep back to launcher (same 21:51 / 21:52 images, verified on the evening of 2026-12-30; the uploaded `KeyCmd-v1.0.0-factory.bin` already includes it): default `~sleep 1500` → first line of the bootscreen appears at 1.06 s, auto-returns to KeyCmd at 6.5 s, serial `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12`; extkbd build same (`(extkbd build)`); INFO tab `z` → confirm dialog (Enter sleeps / Esc cancels) → `~z` `~enter` works; post-change regression default `--no-reset --tls-rounds 2` 14 passed 0 failed, extkbd `--no-reset --tls-rounds 0` 11 passed 0 failed. M5Launcher menu entry verified by sending serial `nav SelPress` every 150 ms (stays in the menu once entered).
- Platform constraints source: the `burner.m5stack.com` frontend bundle (2026-12, app-version 171): cover container `aspect-video` / `aspect-[16/9]`, card overlays a `v` + version badge and a bottom gradient; detail overlays category + name bottom-left. New upload form fields: firmware name / version / categories / supported devices / project link / firmware package (`.bin` only) / cover image / firmware description / version description. Desktop app fields: M5Stack docs `docs.m5stack.com/uiflow/m5burner/publish`.
- Old desktop app cover and device-type naming referenced already-published community entries (e.g. Cardputer ADV entries on `burner.m5stack.com/developers/...`: device shown as `Cardputer-Adv`, 16:9 cover 2730×1536 PNG).

## 10. Publishing record (2026-12-31)

- Account: `techxartisan` (`info@techxartisan.com`, role Developer, status ACTIVE, registered 2026-12-31 08:54, email confirmation clicked around 09:33). Login uses **email + password** (the page says "Email address", not username), no captcha; the registration form has a canvas captcha (6 uppercase alphanumerics).
- Upload (burner.m5stack.com → `/developer/firmware/upload`, Playwright + local Chrome headless filling the form; requests are signed by page JS with `X-WB-*`):
  - `POST /api/v1/firmwares` → 201 upload succeeded (`上传成功`), `operationType=PROJECT_CREATED`, `visibility=PRIVATE`, `status=DRAFT`
  - `firmwareId=2138449841549950978`, `versionId=2138449841554145282`, `firmwareName=KeyCmd`, `versionName=1.0.0`
  - Fields: category Tools (`工具`, id `1897000000000000001`); device `Cardputer-Adv` (id `2093000000000000012`); project link `https://github.com/TechxArtisanStudio/Openterface_KeyCmd_CardputerAdv`; description = §4 English version (4,399 chars); version note = §6 English version (815 chars); package `dist/KeyCmd-v1.0.0-factory.bin`; cover `cover-16x9.png`.
  - Cover CDN: `https://m5burner-cdn.m5stack.com/community/2138448585670475777/2138449841549950978/2138449841554145282/cover/2138449841554145284.png` (HTTP 200 image/png).
- Submitted for review: `PUT /api/v1/firmwares/2138449841549950978/versions/2138449841554145282` (changed visibility private → public on the Edit version page, clicked Save version) → 200, `visibility=PUBLIC`, `status=PENDING`. The developer dashboard card shows `v1.0.0 · 待审核 · 公开`.
- 09:52 added the hardware requirement (public page copy): prepended the `**Requires Openterface KeyMod hardware (Mini or Plus).**` paragraph to the §4 English description (explaining KeyCmd is only the Cardputer side; without a KeyMod it cannot type, move the mouse or tunnel SSH), linked both the first sentence and the KeyMod item under "What you need" to the product page `https://openterface.com/keymod`, and marked it required / sold separately; §5 Chinese synced. Done via the firmware-level edit page `/developer/firmware/2138449841549950978/edit` (textarea placeholder `请描述这个固件的功能以及目标设备。`, button 「保存固件公共资料」) → `PATCH /api/v1/firmwares/2138449841549950978` 200 `保存成功`; readback description 4,866 chars (was 4,399), 3 occurrences of `openterface.com/keymod`, version still `visibility=PUBLIC`, `status=PENDING`, `publishTime=null`. Scripts `/tmp/pw/update_desc.js`, `/tmp/pw/recheck.js`.
- 10:28 recheck: approved. Developer dashboard and `GET /users/me/firmware-projects` both show `status=PUBLISHED`, `visibility=PUBLIC`, `supportedDevices=[Cardputer-Adv]`, `categories=[Tools]`, cover CDN OK; the public page https://burner.m5stack.com/firmware/2138449841549950978 renders the new description (4,866 chars, 3 clickable `https://openterface.com/keymod` links, with the `Requires Openterface KeyMod hardware (Mini or Plus).` paragraph). LauncherHub's `api.launcherhub.net/firmwares?category=cardputer-adv` did not list it yet (normal delay). After `~/.workbuddy` was cleaned up that day, `/tmp/pw` was lost; the browser automation directory moved to the workspace `.workbuddy/pw/` (`login.js` to log in, `check.js`/`check2.js` to read back, profile in `.workbuddy/pw/profile`).
- 12:05 LauncherHub check: after M5Burner publication LauncherHub indexes the entry automatically, no separate submission needed. `…/firmwares?fid=2138449841549950978` returns KeyCmd (author techxartisan, category cardputer-adv, esp s3, cover + GitHub link), version 1.0.0, `install.format=merged`, `ao=65536`, `as=1,774,048`; the download URL's bin matches the local `dist/KeyCmd-v1.0.0-factory.bin` sha256 exactly (`3114422a79758c4bdc787d6c841a6ad3ddec604c8040973cc58ccc9e1191130c`), cover CDN 200. `giveMeTheList` (the Launcher online catalog source) has 2,885 entries, including the full KeyCmd description (4,866 chars, with the KeyMod requirement).
- 12:26 **M5Burner desktop 0x0 regression complete** (macOS arm64, x64 M5Burner 3.0.0 run under Rosetta, dmg from
  `https://m5burner-cdn.m5stack.com/app/M5Burner-v3-mac-x64.dmg`, installed to `/Applications/M5Burner.app`):
  - The desktop app's online list uses the legacy API (`m5burner-api-fc-hk-cdn.m5stack.com/api/firmware`, 2,691 entries,
    **no** KeyCmd, and on start it writes that legacy list back to `packages/dat/local.json`). To flash KeyCmd with the
    desktop app: put the unpacked `app` from the dmg into `Resources/app` (move `app.asar` away), make
    `IPC_GET_FIRMWARE_LIST` in `packages/firmware.js` merge `packages/dat/keycmd.json` (the KeyCmd entry, v1.0.0,
    file=`keycmd-v1.0.0-factory.bin`), copy the bin to `packages/firmware/keycmd-v1.0.0-factory.bin` and the cover to
    `packages/images/keycmd-cover.png`; use CDP (main process started with `--remote-debugging-port=9222`) to block the
    legacy API so the UI uses the local list.
  - Two local compatibility traps: ① the app's self-update replaced `packages/tool/esptool` (a Python package) with an
    x86_64 executable, so `esptool.py` reported `module 'esptool' has no attribute '_main'` → restored the esptool 4.7-dev
    Python package from the dmg; ② going through the stub gave `Unable to verify flash chip connection (No serial data
    received)` → added `--before usb_reset --no-stub` to the burn args in `serialport/tool.js` (native USB-Serial/JTAG can be
    written directly without the stub). Also, the bench device was running the extkbd build (USB-C as host) at the time,
    so `~extkbd off` was needed first to return to device mode before esptool's `usb_reset` could connect.
  - Burn result: M5Burner "Burn" → unofficial-firmware prompt "Continue" → COM `tty.usbmodem21201`, baud 1500000,
    about 17 s (`Writing at 0x001c0fbd... (100 %)`, `Hash of data verified.`), `Burn successfully`.
  - After burning: `rst:0x15 (USB_UART_CHIP_RESET),boot:0x2b`, `[boot] KeyCmd v1.0.0 (default build)`, `[fb] back buffer
    4bit 16200 bytes palette ok=1`, `[wifi] config configured=0`, BLE `ready rssi=-69 mtu=247`, `bonding done ok=1`.
    Regression: framebuffer, microSD (17 files), boot heap 118,268 B, BLE KeyMod/bond/GATT, BLE-Eth probe, device dump
    `fw=6 board=3 usb=1`, 17 built-in macros, macro catalog, local plan for 5 tasks, HID F20 tap, heartbeat (txerr=0),
    panic scan all PASS; only 2 WiFi items FAIL (NVS cleared, WiFi not yet configured — expected). The device now runs the
    standalone default build with no WiFi/LLM/SSH configuration (a 0x0 write clears NVS); to restore configuration, re-enter
    it or use `~wifi save`.
- 12:39 WiFi restored: `~wifi save <ssid> <pass>` → `[wifi] saved ssid=<ssid> passlen=8 -> 1`, persisted in NVS, after
  reconnecting `status=on <bench-ip> rssi=-30dBm` (gotip=1). Re-ran `tools/keycmd_regress.py --port /dev/cu.usbmodem21201
  --tls-rounds 0`: **18 passed / 0 warnings / 0 failed** (RESULT: REGRESSION OK), including both WiFi items (auto-join after reboot, status=on).
- 15:00 Launcher OTA verified: official Launcher 3.1.0 (NVS preserved, `Launcher 3.1.0`), WiFi from the console, menu OTA → `[Refine Search]` → `Order by latest` → KeyCmd → `OTA Install`:
  `getInfo: GET ok status=200 bytes=635` → `HTTP install 1774048 bytes, stream` → `Writing table` → `Setting boot` → `BLE bonds: ?(5) -> keycmd` →
  `App registry: save label=keycmd name=KeyCmd … source=KeyCmd.1.0.0.bin ok=1` → `Restarting` → `[boot] Turned on because … --> 12` →
  `[boot] KeyCmd v1.0.0 (default build)`. Partition `keycmd` @ `0x170000` / `0x1C0000`, flash content sha256 `1c593036…1b6aed` = `dist/keycmd-app.bin`.
  Boot: `[wifi] config … configured=1`, `[km] bonding done ok=1` (no re-pair), `[km] ready rssi=-63 mtu=247`, `[wifi] got_ip <bench-ip> rssi=-30`, `[webkbd] listening`.
  Regression 18 passed / 0 warnings / 0 failed (`REGRESSION OK`); a first run right after the OTA was 16/2 only because the 5 s boot capture ended before `[km] ready`.
  Full log in `dist/README.md` §"M5Launcher — LauncherHub OTA install (verified 2026-12-31)".
- 16:40–17:20 re-verification after the doc changes (same day):
  - OTA installed again on the device that already had `keycmd` @0x170000 → Launcher created a second slot `keycm1` (`ota_1`) @0x330000 / 0x1C0000 and switched boot + bond stash (`BLE bonds: keycmd(5) -> keycm1`); old `keycmd` untouched; readback of both slots sha256 `1c593036…1b6aed` = `dist/keycmd-app.bin`.
  - Serial `lc_upload.py --mode overwrite` wrote into `keycmd` (`READY 1774048`, 55.4 s, `BLE bonds: keycm1(5) -> keycmd`, `OK flashed, rebooting`); `partition delete keycm1` removed the duplicate slot → table `keycmd` 0x170000/0x1C0000 + `<free>` 0x330000/0x4D0000 (4928 KB).
  - NVS preserved through both: console `U` → `keylen=39 … sttkeylen=51`, `~sshprof` → `n=0 active=-1 max=8`; boot log `[wifi] config configured=1`, `[km] bonding done ok=1`, `[km] ready rssi=-63 mtu=247`, `[wifi] got_ip`, `[webkbd] listening`. Regression `18 passed / 0 warnings / 0 failed` after OTA, after serial flash and after the slot cleanup.
  - `lc_upload.py` fixes: open port with `rts=False` then `dtr=False` (DTR=0 with RTS=1 is a chip reset, `rst:0x15`, that skips the bootscreen); `nav SelPress` repeated one press at a time until `Type 'help' for Serial commands.` (the Launcher wipes the SelPress flag every ~10 ms while the bootscreen is up; 5 single presses 500 ms apart were all lost, the passing run needed 4). Launcher `bootTimer` temporarily set to 200 and restored to 4 (default); `settings get` confirms `"bootTimer":4`.
- Remaining: LLM/STT/SSH credentials are not on the device yet (`llm keylen=0 mode=mock`, `ssh passlen=0`); enter them on the device.
- Reproduction scripts (temporary): `/tmp/pw/reg_submit.js` (register + captcha), `/tmp/pw/login.js` (login), `/tmp/pw/upload.js` (fill the form, submits only when `SUBMIT=1`), `/tmp/pw/publish.js` (make public), `/tmp/pw/verify.js` (read back the record).

## 11. M5Burner desktop app flashing steps (macOS, verified 2026-12-31)

> Note: the M5Burner 3.0.0 desktop app's online list uses the legacy API (`m5burner-api-fc-hk-cdn.m5stack.com/api/firmware`,
> 2,691 entries) and **does not list KeyCmd yet**. Regular users should flash from the web page
> https://burner.m5stack.com/firmware/2138449841549950978. What follows records the desktop app's own steps, plus the local
> backend-list compatibility changes we made to run the 0x0 regression in the desktop app.

### 11.1 Install and launch

1. Download the dmg (x64, ~98.8 MB; runs under Rosetta on Apple Silicon):
   `https://m5burner-cdn.m5stack.com/app/M5Burner-v3-mac-x64.dmg`
2. Open the dmg, drag `M5Burner.app` into `/Applications`, and allow the system security prompt on first launch.
3. Connect the Cardputer-Adv to this machine over USB-C. If the device currently runs the extkbd build (USB-C as host),
   first send `~extkbd off` on the serial console to return to device mode — otherwise esptool cannot connect.

### 11.2 Flashing in the desktop UI (once KeyCmd is in the list)

1. Pick device type `Cardputer-Adv` on the left and find **KeyCmd** (v1.0.0) in the list.
2. Select the firmware and confirm the flash address is `0x0` (KeyCmd ships as a merged image; the whole image starts at 0x0).
3. At the bottom pick the serial port (on macOS `/dev/cu.usbmodem*` or `tty.usbmodem*`; for a KeyCmd device it is
   `usbmodem21201`) and baud `1500000`.
4. Click **Burn**; click **Continue** on the "unofficial firmware" prompt; wait for the progress bar to finish — the log shows
   `Writing at 0x001c0fbd... (100 %)` → `Hash of data verified.` → `Burn successfully` (about 17 s in our test).
5. After closing the app the device resets: serial should print `rst:0x15 (USB_UART_CHIP_RESET),boot:0x2b` and
   `[boot] KeyCmd v1.0.0 (default build)`, confirming it booted from 0x0.

### 11.3 Post-flash checks (serial)

```sh
# read-only regression (with reset: BLE + WiFi + macros + heartbeat)
.venv/bin/python tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0

# a 0x0 whole-flash write clears NVS: configure WiFi again (or fill it on the device Info tab)
#   ~wifi save <ssid> <pass>    →  [wifi] saved ssid=... passlen=... -> 1
#   ~wifi stat                  →  status=on <ip> rssi=-NNdBm
```

Expected: right after a 0x0 flash the two WiFi items FAIL (`[wifi] config configured=0`); after re-configuring WiFi and
rebooting, `18 passed / 0 warnings / 0 failed`.

### 11.4 Local compatibility work (only needed to flash KeyCmd from the desktop app)

The desktop app's online list has no KeyCmd, so we injected it locally in `/Applications/M5Burner.app/Contents/Resources/app`:

- put the unpacked `app` directory from the dmg into `Resources/app` and move `app.asar` away;
- make `IPC_GET_FIRMWARE_LIST` in `packages/firmware.js` merge `packages/dat/keycmd.json` (KeyCmd entry: v1.0.0,
  file=`keycmd-v1.0.0-factory.bin`); copy the bin to `packages/firmware/keycmd-v1.0.0-factory.bin` and the cover to
  `packages/images/keycmd-cover.png`;
- start with `--remote-debugging-port=9222` and block the legacy list API via CDP (otherwise the UI loads the legacy online
  list and never shows KeyCmd);
- two traps: ① the app's self-update swaps `packages/tool/esptool` from a Python package to an x86_64 executable, causing
  `module 'esptool' has no attribute '_main'` → overwrite it with the esptool 4.7-dev Python package from the dmg;
  ② on native USB-Serial/JTAG the stub fails with `Unable to verify flash chip connection (No serial data received)` →
  add `--before usb_reset --no-stub` to the burn args in `packages/serialport/tool.js`.

Restart the app after these changes and KeyCmd appears in the list; `/Applications/M5Burner.app` is left in this state on this machine only.
