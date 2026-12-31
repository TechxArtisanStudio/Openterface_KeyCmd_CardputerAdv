# Openterface KeyCmd — Cardputer-Adv app

*Languages: **English** | [中文](README.zh.md)*

![KeyCmd — a pocket KVM console for any target PC](docs/m5burner/cover-16x9.png)

**KeyCmd** turns an **M5Stack Cardputer-Adv** (ESP32-S3) into a pocket KVM console
for an **Openterface KeyMod**: the Cardputer talks Bluetooth LE to the KeyMod
plugged into the target host, so the host only sees a plain USB keyboard and
mouse — no software, drivers or network on the target.

> **Requires Openterface KeyMod hardware (Mini or Plus).** KeyCmd is only the
> Cardputer side of the link; without a KeyMod it cannot type, move the mouse or
> tunnel SSH. Product page: [openterface.com/keymod](https://openterface.com/keymod)

**New here? Start with the user manual — every step has a figure:**
[English](docs/keycmd-manual/manual.md) · [中文](docs/keycmd-manual/manual.zh.md)

## What it does

- **HID passthrough** — Cardputer keyboard relays to the target; `G0` toggles a
  gyro mouse layer (manual §6).
- **Macros** — 17 built-in (lock, terminal, browser, screenshot, volume) plus
  `/macros/*.txt` from microSD (manual §7).
- **Phone web keyboard & USB external keyboard** — the default build serves a
  web keyboard over WiFi; the `extkbd` build accepts a USB keyboard (manual §5).
- **SSH terminal** — over the KeyMod BLE-Eth tunnel, with up to 8 saved
  profiles tagged by target OS type (manual §9).
- **Agent + voice** — an OpenAI-compatible LLM plans and runs HID, macro and SSH
  steps; the microphone feeds speech-to-text (manual §10).
- **Back to M5Launcher** — Info tab `z` deep-sleeps for 2 s and wakes into the
  M5Launcher bootscreen, no cable needed (manual §8.1).

## Install

| Route | How |
| --- | --- |
| **M5Burner** (easiest) | Flash v1.0.0 at `0x0` from <https://burner.m5stack.com/firmware/2138449841549950978> (*Tools* / *Cardputer-Adv*, published 2026-12-31) |
| **M5Launcher** (official 3.1.0+) | Flash the stock `Launcher-m5stack-cardputer.bin` at `0x0`, then install the app-only image into a Launcher slot: `.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware` (manual §2.2, [`launcher/README.md`](launcher/README.md)) |
| **Standalone** | Flash the merged image `dist/KeyCmd-v1.0.0-factory.bin` at `0x0` — no Launcher needed (manual §2.3) |

Launcher users take `dist/keycmd-app.bin` (`keycmd-extkbd-app.bin` for the
USB-host variant) — never the merged factory image. Both are v1.0.0 and fit
the stock `keycmd` slot; see [`dist/README.md`](dist/README.md).
KeyCmd is also in the Launcher online catalog (OTA menu → `KeyCmd`), so a
device already running M5Launcher can install it without a cable.

Both the browser flash and the M5Burner 3.0.0 desktop app were verified on
hardware at `0x0` (the desktop app's legacy catalog does not list KeyCmd yet,
so use the browser). A `0x0` write clears NVS: WiFi, LLM/STT and SSH
credentials must be re-entered afterwards — on the device, or without the
keyboard over the USB serial console (manual §10.3, §9.2, §12).

## Build

Needs Python 3 and PlatformIO; libraries and the ESP32 platform are vendored,
so builds work offline.

```sh
python3 -m venv .venv
.venv/bin/pip install platformio pyserial paramiko

# default build (BLE only) and USB-host variant
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer-extkbd
# -> firmware.factory.bin (full image: bootloader + partition table + app)
#    firmware.bin        (app image for the 7 MB factory partition at 0x10000)

# flash over USB
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer \
  -t upload --upload-port /dev/cu.usbmodem21101
```

The boot banner prints `[boot] KeyCmd v1.0.0 (default build)` or
`(extkbd build)`. The optional custom 4 MB Launcher build in `launcher/` has
its own guide: [`launcher/README.md`](launcher/README.md).

## Repository layout

```
cardputer-keymod/        PlatformIO firmware (envs: m5stack-cardputer, m5stack-cardputer-extkbd)
  src/                   keymod, ssh, sshprof, extkbd, term, macros, llm, voice, main
  lib/                   vendored libs: M5Cardputer, M5Unified, M5GFX, patched libssh2, usbhost_min
  tools/llm_bridge.py    host-side LLM/STT bridge (USB serial <-> OpenAI-compatible HTTP/SSE)
tools/                   bench / test helpers (serial harness, test SSH server, TCP relay)
launcher/                optional custom 4 MB Launcher build + serial upload tools
dist/                    release images (v1.0.0) and the detailed feature / verification notes
docs/keycmd-manual/      bilingual user manual and its figures
```

## Host tools

`tools/` holds bench helpers — `cardputer_bench.py` (serial console, key
injection, screenshots, LLM stub), `keycmd_regress.py` (read-only BLE/WiFi/heap
regression), `ssh_test_server.py` and `tcp_relay.py`. `llm_bridge.py --port
<serial-port>` bridges LLM/STT over serial when WiFi is off (`--mock` for
simulated replies).

## Security notes

No API keys, passwords, tokens, MAC addresses or internal hosts are stored in
this repository — LLM/STT keys, WiFi credentials, SSH settings and BLE pairing
PINs live only in device NVS. The default LLM config is `mock` (no network
credentials); default KeyMod BLE pairing PIN is `666666` (current firmware) or
`000000` (legacy).

## More docs

- [`dist/README.md`](dist/README.md) — feature notes, serial bench console, hardware verification log
- [`launcher/README.md`](launcher/README.md) — M5Launcher routes, custom build, patches
