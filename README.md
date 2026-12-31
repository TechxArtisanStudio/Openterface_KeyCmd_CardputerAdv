# Openterface KeyCmd — Cardputer-Adv app

*Languages: **English** | [中文](README.zh.md)*

**KeyCmd** turns an **M5Stack Cardputer-Adv** (ESP32-S3) into a pocket KVM console
for an **Openterface KeyMod**: the Cardputer talks Bluetooth LE to the KeyMod
plugged into the target host, so the host only sees a plain USB keyboard and
mouse — no software, drivers or network on the target.

> **Requires Openterface KeyMod hardware (Mini or Plus).** KeyCmd is only the
> Cardputer side of the link; without a KeyMod it cannot type, move the mouse or
> tunnel SSH. Product page: [openterface.com/keymod](https://openterface.com/keymod)

![KeyCmd main screen: HID passthrough](docs/keycmd-manual/images/cardputer-keycmd-launcher.webp)

**New here? Use the user manual — every step has a figure:**
[English](docs/keycmd-manual/manual.md) · [中文](docs/keycmd-manual/manual.zh.md)

## What it does

- **HID passthrough** — Cardputer keyboard relays to the target; `G0` toggles a
  gyro mouse layer (manual §6).
- **Macros** — 17 built-in (lock, terminal, browser, screenshot, volume) plus
  `/macros/*.txt` from microSD (manual §7).
- **Two ways to type without the thumb keyboard** — phone web keyboard over
  WiFi (default build) and a USB external keyboard (USB-host `extkbd` build)
  (manual §5).
- **SSH terminal** — over the KeyMod BLE-Eth tunnel, with up to 8 saved
  profiles tagged by target OS type (manual §9).
- **Agent + voice** — an OpenAI-compatible LLM plans and runs HID, macro and SSH
  steps; the microphone feeds speech-to-text (manual §10).
- **Back to M5Launcher** — Info tab `z` deep-sleeps for 2 s and wakes into the
  M5Launcher bootscreen, no cable needed (manual §8.1).

## Install

| Route | How |
| --- | --- |
| **M5Burner** (easiest) | Flash KeyCmd v1.0.0 at `0x0` from <https://burner.m5stack.com/firmware/2138449841549950978> |
| **M5Launcher** (official 3.1.0+) | Flash the stock `Launcher-m5stack-cardputer.bin` at `0x0`, then install the app-only image into a Launcher slot: `.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware` (manual §2.2, [`launcher/README.md`](launcher/README.md)) |
| **Standalone** | Flash the merged image `dist/KeyCmd-v1.0.0-factory.bin` at `0x0` — no Launcher needed (manual §2.3) |

Use `dist/keycmd-app.bin` with the Launcher (`keycmd-extkbd-app.bin` for the
USB-host variant); never feed the merged factory image to it. Both app images
are v1.0.0 and fit the stock Launcher `keycmd` slot. See
[`dist/README.md`](dist/README.md) for the images and details.

## Build

Requires Python 3 and PlatformIO; all third-party libraries and the ESP32
platform are vendored, so no upstream downloads are needed.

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

The serial boot banner prints `[boot] KeyCmd v1.0.0 (default build)` or
`(extkbd build)`. The custom single-slot 4 MB Launcher build in `launcher/` is
optional — see [`launcher/README.md`](launcher/README.md).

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

- `cardputer-keymod/tools/llm_bridge.py --port <serial-port>` — LLM/STT bridge
  for when WiFi is not connected (`--mock` for simulated replies).
- `tools/cardputer_bench.py` — serial console, key injection, screenshots, LLM stub.
- `tools/keycmd_regress.py` — read-only BLE + WiFi + heap regression run.
- `tools/ssh_test_server.py`, `tools/tcp_relay.py` — local test SSH server and TCP relay.

## M5Burner

KeyCmd v1.0.0 is published on M5Burner (approved 2026-12-31):
<https://burner.m5stack.com/firmware/2138449841549950978> — category *Tools*,
device *Cardputer-Adv*, merged image flashed at `0x0`. The listing states that
Openterface KeyMod hardware is required and links to the product page.

## Security notes

No API keys, passwords, tokens, MAC addresses or internal hosts are stored in
this repository. LLM/STT keys, WiFi credentials, SSH settings and BLE pairing
PINs live only in the device's NVS and are entered on the device. The default
LLM configuration is `mock` (no network credentials); KeyMod default BLE pairing
PINs are `666666` (current firmware) and `000000` (legacy).

## Documentation

| Document | What it covers |
| --- | --- |
| [User manual (EN)](docs/keycmd-manual/manual.md) / [中文](docs/keycmd-manual/manual.zh.md) | Install, pairing, pages, typing, SSH, Agent, upgrade, FAQ — with figures |
| [`dist/README.md`](dist/README.md) | Feature notes, serial bench console reference, hardware verification log |
| [`launcher/README.md`](launcher/README.md) / [中文](launcher/README.zh.md) | M5Launcher install routes, custom build, patches |
