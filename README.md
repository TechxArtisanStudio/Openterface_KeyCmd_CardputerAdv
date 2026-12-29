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
- **Macro engine** — 17 built-in demo macros (`hello`, `terminal`, `mute`,
  `volup`, `voldown`, `mac-lock` / `mac-terminal` / `mac-browser` / `mac-shot`,
  `win-lock` / `win-terminal` / `win-browser` / `win-shot` / `win-files`,
  `linux-lock` / `linux-terminal` / `linux-shot`) that only lock, open, grab a
  screenshot or adjust volume — plus `/macros/*.txt` from microSD (listed
  together with the built-ins; an SD file with the same name overrides the
  built-in). Typed launchers (`mac-terminal`, `mac-browser`, `win-terminal`,
  `win-browser`) need an English input source on the target: with a Chinese
  IME active the typed letters are composed and Enter only commits a candidate
  (keep the target in English input; there is no input-source-switch macro).
- **Info tab** — link/RSSI/USB/battery/firmware, bond count, ECM IP/link.
- **SSH terminal** — libssh2 1.11.1 on mbedTLS over the KeyMod BLE-Eth tunnel
  (password auth, VT100/ANSI terminal, 64-line scrollback, Opt scroll/remote
  mode).
- **Agent (LLM planner)** — asks an OpenAI-compatible chat model for a JSON
  plan (`{"title":"…","steps":[…]}`, steps: HID type / macro / key combo /
  SSH command / ping), shows a live rendered view while the reply streams, asks
  for approval and executes the steps. A **Target OS** row on the Agent page
  (Auto / macOS / Windows / Linux, saved in NVS as `kmcomp/targetOs`) steers
  the planner and the offline fallback to the `mac-*` / `win-*` / `linux-*`
  presets; in Auto mode the OS is inferred from the task and defaults to macOS.
  Without credentials the local mock simulator / rule fallback resolves demo
  tasks such as `lock my mac`, `open terminal on windows`, `mute` or
  `key ctrl+cmd+q` to a preset macro or `{"action":"key","keys":"…"}` step.
  Steps are paced so typing never races the target UI: after a launcher
  (`mac-terminal`, `mac-browser`, `win-terminal`, `win-browser`, `terminal`,
  `linux-terminal`, or a `cmd+space` / `win+r` / `ctrl+alt+t` key step) the
  agent waits ~1.8 s for the new window to take focus before the next step,
  other steps are 80–250 ms apart; each macro run also logs
  `[macro] done <name> atoms=<n>` and each gap
  `[agent] step N done, next in X ms`. When the WiFi station has an IP the request goes
  directly to the endpoint over HTTP(S); otherwise it falls back to the
  USB-CDC host bridge `cardputer-keymod/tools/llm_bridge.py`; without
  credentials the device runs a local mock simulator.
- **WiFi config** — `Agent -> WiFi config` edits SSID / password and saves them
  to NVS (`kmcomp/wifiSsid`, `kmcomp/wifiPass`), applied immediately and
  auto-connected on every boot (status line shows IP / RSSI). An empty SSID
  disables WiFi and keeps the USB bridge path. The 7 MB factory partition +
  the 4bpp palette back buffer (partial tile refresh, no full-screen repaint
  flicker) leave enough heap for BLE + WiFi + one TLS session at once.
- **Voice input (STT)** — on the Agent Input screen pick `Voice input (mic)`
  (or press `m`): the Cardputer-Adv microphone records 16 kHz mono PCM. With
  WiFi connected it is uploaded straight from the device to the
  OpenAI-compatible `/audio/transcriptions` endpoint over HTTPS as a multipart
  WAV (fixed `Content-Length`, short clips zero-padded to the 12 s max because
  some gateways reject chunked uploads); without WiFi it streams to the host
  bridge as `<<STTAUD` blocks. On the 4bpp back-buffer build the TLS handshake
  is completed before the mic is started and the padded body is sent in 4 kB
  chunks with a 5 s TLS write timeout, so WiFi STT works again with BLE + WiFi
  up (verified HTTP 200); the host bridge path is unaffected. The transcript
  fills the Agent Task and starts
  planning. `Enter` stops recording (12 s auto-stop), `Fn+\`` (Esc) cancels;
  in mock mode a local mock transcript is used without any network.
  `Agent -> LLM config` has native **STT URL / STT Model / STT Key** fields
  (stored in NVS); leave STT URL empty to derive `/audio/transcriptions` from
  the chat URL, leave STT Key empty to reuse the chat API key, and STT Model
  defaults to `whisper-1`.

## Repository layout

```
cardputer-keymod/        PlatformIO firmware project (env: m5stack-cardputer)
  src/                   firmware sources (keymod, ssh, term, macros, llm, voice, main)
  lib/                   vendored libs: M5Cardputer, M5Unified, M5GFX, patched libssh2
  platform/espressif32/  pioarduino platform copy with mirror package URLs
  tools/llm_bridge.py    host-side LLM/STT bridge (serial <-> OpenAI-compatible HTTP/SSE + /audio/transcriptions)
  platformio.ini, boards/, partitions.csv
tools/                   bench / test helpers (serial harness, test SSH server, TCP relay)
launcher/                optional custom single-slot 4 MB M5Launcher build + serial upload tools (lc_upload/lc_cmd for official Launcher too)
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
# -> firmware.factory.bin (full image: bootloader + partition table + app)
#    firmware.bin        (app image for the 7 MB factory partition at 0x10000)
# Flash over USB (writes the full image + 7 MB partition table):
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer \
  -t upload --upload-port /dev/cu.usbmodem21101
```

The build uses a custom 7 MB `factory` partition (`partitions.csv`) for a
standalone install: flash `firmware.factory.bin` at `0x0` (no Launcher).

**With M5Launcher (verified 2026-12-29, official 3.1.0 — no custom Launcher needed):**
the stock Launcher's `app0` slot (1.31 MB) only holds the Launcher itself;
installed apps get their own OTA slots created on demand in the free flash
area. Flash the official `Launcher-m5stack-cardputer.bin` (3.1.0) at `0x0`,
then install the app-only image into a Launcher-managed slot:

```sh
# Launcher must be sitting at "Press the button to enter the Launcher!"
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
# later upgrades reuse the same slot:
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

(Or use the Launcher's WUI / SD-card install with the same `keycmd-app.bin`.)
Verified result: `keycmd` (`app/ota_0`) created at `0x170000`, size `0x1D0000`
(1,856 KB), remaining free space `0x340000..0x800000` = 4.75 MB; KeyCmd boots
with its NVS settings (WiFi, LLM/STT, SSH, BLE bonds) intact and reconnects to
KeyMod with `bonding done ok=1`, WiFi `got_ip <bench-ip>`. Do **not** feed
the merged `keycmd.bin` (factory image) to the Launcher — use `keycmd-app.bin`.

The custom build in `launcher/` (single-slot 4 MB hybrid, self-built Launcher
+ official 2.9.1 bootloader) remains available as an optional offline bundle /
for self-built Launcher variants; see `launcher/README.md`.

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
  key (plus optional STT URL / STT model / STT key for voice). The bridge is
  only needed when WiFi is not connected (or for SSE streaming); with WiFi
  configured, LLM and voice STT requests go directly from the device. Voice
  input sends the configured STT settings to the bridge in `<<STTBEGIN`; an
  empty STT URL is derived from the chat URL by replacing
  `/chat/completions` with `/audio/transcriptions`, and the configured
  endpoint must serve an audio model.
- **Bench harness** (serial console + key injection + screenshots + LLM stub):
  `python3 tools/cardputer_bench.py ...`
- **BLE + WiFi regression** (one-shot, read-only):
  `.venv/bin/python tools/keycmd_regress.py` — resets the device, checks boot
  (4bpp back buffer, SD mount, BLE ready/MTU/bonding, WiFi got_ip, heap),
  probes `~mem` / `~wifi stat` / BLE-Eth `I` / `K` / `S` / inert HID tap, then
  runs 3 `~wifi tls` rounds and verifies heap is flat across rounds, audits
  heartbeats for `txerr=0`, scans for panic strings. Options: `--tls-rounds N`,
  `--tls-host/--tls-port`, `--no-reset` (probe the running device only),
  `--no-hid`; exits 0 on pass, raw log at `/tmp/keycmd_regress.log`.
- **Local test SSH server** (paramiko fake shell): `python3 tools/ssh_test_server.py [bind] [port] [user] [pass]`
- **TCP relay**: `python3 tools/tcp_relay.py <listen_port> <target_host> <target_port>`

## Security notes

- No API keys, passwords, tokens, MAC addresses or internal hosts are stored in
  this repository. The LLM/STT API keys, WiFi SSID/password, SSH
  host/user/password and the BLE pairing PIN live only in the device's NVS and
  are entered on the device.
- The default LLM configuration is `mock` (no network credentials).
- The LLM key and STT key are sent to the host bridge inside base64
  `<<LLMREQ>>` / `<<STTBEGIN>>` serial lines and only forwarded as an
  `Authorization: Bearer` header by the host (same when sent directly over
  WiFi as the Bearer header). WiFi HTTPS uses mbedTLS with `setInsecure()`
  (no certificate verification) on the firmware side.
- KeyMod default BLE pairing PINs are `000000` (legacy) and `666666` (current
  firmware); the app remembers the working one in NVS.

## Documentation

`dist/README.md` contains the detailed feature notes, serial bench console
reference and the hardware verification log.
