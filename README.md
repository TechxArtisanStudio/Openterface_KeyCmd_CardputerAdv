# Openterface KeyCmd — Cardputer-Adv app

**KeyCmd** is the app running on an **M5Stack Cardputer-Adv** (ESP32-S3) that
controls an **Openterface KeyMod** (the hardware KVM device). The Cardputer
acts as a BLE central that speaks the KeyMod GATT protocol (service `0xFFF0`,
write `0xFFF2`, notify `0xFFF1`, CH9329 framing) and exposes a small on-device
UI.

## Features

- **HID passthrough** — Cardputer keyboard/mouse layer relays to the KeyMod
  over BLE; `G0` side button toggles a latched mouse layer (gyro tilt moves the
  pointer, `Ctrl`/`Opt` = left/right click, `z/x/c` + `w/s` fallback),
  double-click `G0` sends an absolute-mouse centre report.
- **Macro engine** — built-in macros plus `/macros/*.txt` from microSD.
- **Info tab** — link/RSSI/USB/battery/firmware, bond count, ECM IP/link.
- **SSH terminal** — libssh2 1.11.1 on mbedTLS over the KeyMod BLE-Eth tunnel
  (password auth, VT100/ANSI terminal, 128-line scrollback, Opt scroll/remote
  mode).
- **Agent (LLM planner)** — asks an OpenAI-compatible chat model for a JSON
  plan (`{"title":"…","steps":[…]}`, steps: HID type / macro / SSH command /
  ping), shows a live rendered view while the reply streams, asks for approval
  and executes the steps. Requests go over USB-CDC serial to the host bridge
  `cardputer-keymod/tools/llm_bridge.py` (the ESP32 links no WiFi stack to fit
  the M5Launcher app partition); without credentials the device runs a local
  mock simulator.
- **Voice input (STT)** — on the Agent Input screen pick `Voice input (mic)`
  (or press `m`): the Cardputer-Adv microphone records 16 kHz mono
  PCM, streams it to the host bridge as `<<STTAUD` blocks, and the bridge
  posts a WAV to an OpenAI-compatible `/audio/transcriptions` endpoint. The
  transcript fills the Agent Task and starts planning. `Enter` stops
  recording (12 s auto-stop), `Fn+\`` (Esc) cancels; in mock mode a local mock
  transcript is used without any network. `Agent -> LLM config` has native
  **STT URL / STT Model / STT Key** fields (stored in NVS and sent to the
  bridge per voice session); leave STT URL empty to derive
  `/audio/transcriptions` from the chat URL, leave STT Key empty to reuse the
  chat API key, and STT Model defaults to `whisper-1`.

## Repository layout

```
cardputer-keymod/        PlatformIO firmware project (env: m5stack-cardputer)
  src/                   firmware sources (keymod, ssh, term, macros, llm, voice, main)
  lib/                   vendored libs: M5Cardputer, M5Unified, M5GFX, patched libssh2
  platform/espressif32/  pioarduino platform copy with mirror package URLs
  tools/llm_bridge.py    host-side LLM/STT bridge (serial <-> OpenAI-compatible HTTP/SSE + /audio/transcriptions)
  platformio.ini, boards/, partitions.csv
tools/                   bench / test helpers (serial harness, test SSH server, TCP relay)
dist/README.md           detailed feature notes and hardware verification log
```

## Build

Requirements: Python 3, PlatformIO (`platformio` CLI or the bundled `.venv`),
and the toolchain packages PlatformIO downloads on first build.

```sh
python3 -m venv .venv
.venv/bin/pip install platformio pyserial paramiko

# Build firmware
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer
# -> cardputer-keymod/.pio/build/m5stack-cardputer/firmware.bin
```

The firmware image is a plain application `.bin` for
[bmorcelli M5Launcher](https://github.com/bmorcelli/M5Stick-Launcher): copy it
to the Launcher microSD app slot, or flash over USB with
`pio run -d cardputer-keymod -e m5stack-cardputer -t upload --upload-port <port>`.

All third-party libraries and the PlatformIO platform are vendored so the
project builds without fetching from upstream registries; the platform copy in
`cardputer-keymod/platform/espressif32` rewrites package URLs to public mirrors
(`dl.espressif.cn` / `gh-proxy.com`).

## Host tools

- **LLM bridge** (real endpoint): `python3 cardputer-keymod/tools/llm_bridge.py --port <serial-port>`
  (add `--mock` for simulated replies, `--no-stream` to disable SSE streaming;
  `--stt-url/--stt-model/--stt-key` optionally override the device's STT
  config, `--stt-mock-text` for `--mock`).
  On the Cardputer open `Agent -> LLM config` and set API URL, model and API
  key (plus optional STT URL / STT model / STT key for voice). Voice input
  sends the configured STT settings to the bridge in `<<STTBEGIN`; an empty
  STT URL is derived from the chat URL by replacing `/chat/completions` with
  `/audio/transcriptions`, and the configured endpoint must serve an audio
  model.
- **Bench harness** (serial console + key injection + screenshots + LLM stub):
  `python3 tools/cardputer_bench.py ...`
- **Local test SSH server** (paramiko fake shell): `python3 tools/ssh_test_server.py [bind] [port] [user] [pass]`
- **TCP relay**: `python3 tools/tcp_relay.py <listen_port> <target_host> <target_port>`

## Security notes

- No API keys, passwords, tokens, MAC addresses or internal hosts are stored in
  this repository. The LLM/STT API keys, SSH host/user/password and the BLE
  pairing PIN live only in the device's NVS and are entered on the device.
- The default LLM configuration is `mock` (no network credentials).
- The LLM key and STT key are sent to the host bridge inside base64
  `<<LLMREQ>>` / `<<STTBEGIN>>` serial lines and only forwarded as an
  `Authorization: Bearer` header by the host.
- KeyMod default BLE pairing PINs are `000000` (legacy) and `666666` (current
  firmware); the app remembers the working one in NVS.

## Documentation

`dist/README.md` contains the detailed feature notes, serial bench console
reference and the hardware verification log.
