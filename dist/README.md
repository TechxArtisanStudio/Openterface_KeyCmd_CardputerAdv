# KeyCmd — M5Stack Cardputer-Adv (BLE + WiFi, 7 MB factory image)

ESP32-S3 firmware for the Cardputer-Adv. Built with PlatformIO (arduino-esp32
core 4.0.0 / NimBLE) in `../cardputer-keymod` and shipped in two layouts:

- **Standalone:** custom 7 MB `factory` partition (`partitions.csv`: `nvs`
  0x9000/0x5000, `phy_init` 0xe000/0x1000, `factory` 0x10000/0x700000), flash
  `keycmd.bin` at `0x0`.
- **M5Launcher (verified with official 3.1.0, 2026-12-29; both images now fit
  the stock slot, 2026-12-30):** flash the stock
  `Launcher-m5stack-cardputer.bin` at `0x0` and install the app-only
  `keycmd-app.bin` (or `keycmd-extkbd-app.bin`) into a Launcher-managed OTA
  slot (the stock Launcher creates `keycmd` `app/ota_0` at `0x170000`, size
  `0x1D0000` = 1,900,544 B, leaving 4.75 MB free). The slim build
  (`CORE_DEBUG_LEVEL=0`, `-fno-exceptions`) puts the default app at
  1,774,048 B (-126,496 B under the stock slot) and extkbd at 1,841,232 B
  (-59,312 B), so both install/overwrite in place on any Launcher 3.0/3.1
  layout without growing the slot. No custom Launcher is needed. The optional
  custom 4 MB-slot hybrid in `../launcher/` (for self-built Launcher variants)
  is kept as an offline bundle.

The UI renders every frame into a static 4bpp palette back buffer (16,200 B
BSS, 16-colour hardware palette) and only pushes dirty 8x8 tiles to the panel,
leaving heap for BLE + WiFi + one TLS session at the same time. Do **not**
switch back to direct draw (`KEYCMD_NO_BACKBUF=1`): repainting the panel every
frame makes the screen flicker continuously.

- `keycmd.bin` — build artifact from `../cardputer-keymod`, not
  tracked in git (build it locally). It is the **merged factory image**
  (`firmware.factory.bin`: bootloader + partition table + boot_app0 + app),
  build of 2026-12-30 21:52 (slim, v1.0.0) is 1,839,584 B, sha256
  `3114422a79758c4bdc787d6c841a6ad3ddec604c8040973cc58ccc9e1191130c`
  (app `firmware.bin` 1,774,048 B, sha256
  `1c59303664ac09b6db7bc3ad09adfd9c862b9f4576dd7eda09e72d5b901b6aed`;
  static RAM 98,844 B / 30.2%; flash image 1,769,059 B / 21.1% of 8 MB;
  includes the WiFi web keyboard, SSH profiles, the menu reachable without
  a KeyMod link and the Info-tab `z` deep-sleep entry back to M5Launcher,
  see "WiFi web keyboard" and "Back to M5Launcher" below).
  For standalone USB flashing only — **do not** feed it to M5Launcher.
- `keycmd-app.bin` — app-only image (`firmware.bin`, 1,774,048 B, sha256
  `1c593036…1b6aed`), the file to install into M5Launcher (WUI / SD card /
  serial upload; slot address is chosen by the Launcher, `0x170000` under
  official 3.1.0). It fits the stock `keycmd` slot (`0x1D0000` = 1,900,544 B)
  with 126,496 B to spare, so it upgrades in place on the old slot too; a
  fresh install gets an aligned `0x1C0000` slot. Not tracked in git.
- `keycmd-extkbd.bin` / `keycmd-extkbd-app.bin` — the same two images built
  from the `m5stack-cardputer-extkbd` env (External USB keyboard / USB Host
  mode, `-DKEYCMD_EXT_KBD=1`): factory image 1,906,768 B, sha256
  `f4a818142463f2375433e9c81efa29a0e7c0b99ed266744025f0b0e41e56d69f`; app-only
  image 1,841,232 B, sha256
  `7f0ed1868de9aaa9aae188b7c36ea51fca6bc36d5f290898d5da0e7264120483`
  (static RAM 130,828 B / 39.9%, flash image 1,836,231 B / 21.9%). Same
  install rules: factory at `0x0` or app-only into a Launcher slot — it now
  fits the stock 1,900,544 B `keycmd` slot with 59,312 B to spare (fresh
  install aligns to `0x1D0000`). The bench Cardputer's `keycmd` slot is
  2 MiB (`0x170000..0x370000`, see "External USB keyboard" below) and this
  image is flashed at `0x170000`.
- `KeyCmd-v1.0.0-factory.bin` — the v1.0.0 merged factory image under the
  release file name (identical to `keycmd.bin`, 1,839,584 B, sha256
  `3114422a…91130c`): this is the file to upload to M5Burner / web flashers
  (flashed at `0x0`). It is published on M5Burner as **KeyCmd v1.0.0** (public
  since 2026-12-31): <https://burner.m5stack.com/firmware/2138449841549950978>
  — the listing notes that Openterface KeyMod (Mini or Plus) hardware is
  required and links to <https://openterface.com/keymod>. See
  `../docs/m5burner/M5BURNER.md`.
- `KeyCmd-1.0.0.bin` — the v1.0.0 app-only image under the M5Launcher release
  name (identical to `keycmd-app.bin`, 1,774,048 B, sha256
  `1c593036…1b6aed`). The stem `keycmd` lets Launcher 3.1.0 match it to an
  installed `KeyCmd` slot for in-place updates.
- `m5launcher-cardputer-4mb.bin` — optional custom hybrid M5Launcher image
  (1,591,504 B, sha256 `0f5f0af0…b85e9d`), flash at `0x0`. Not tracked in
  git; rebuilt by `../launcher/tools/make_hybrid.py`.
- `README.md` — this file.

## Install
Build `cardputer-keymod` (see the repository root `README.md`) and flash over
USB — the full image at `0x0`:

```sh
# either PlatformIO
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer \
  -t upload --upload-port /dev/cu.usbmodem21101
# or esptool with the merged image
esptool.py --chip esp32s3 write_flash 0x0 cardputer-keymod/.pio/build/m5stack-cardputer/firmware.factory.bin
```

The first flash replaces the partition table, so any stock M5Launcher layout
is replaced by the 7 MB `factory` layout. WiFi credentials and all other
settings are entered on the device and stored in NVS.

**With M5Launcher (recommended, verified with official 3.1.0):**
1. Flash the official `Launcher-m5stack-cardputer.bin` (release 3.1.0) at
   `0x0` with esptool. To keep existing settings, write only the bootloader +
   partition table (`0x0..0x9000`) and the app (`0x10000..`); the NVS region
   `0x9000..0xE000` is untouched.
2. While the Launcher shows `Press the button to enter the Launcher!`, install
   the app-only image (also works from the Launcher's WUI or SD card menu):

```sh
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
# upgrade later (reuses the same slot):
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

The official Launcher creates `keycmd` (`app/ota_0`) at `0x170000`; the old
1,870,811 B image got size `0x1D0000` (1,856 KB aligned), leaving
`0x340000..0x800000` = 4.75 MB free for other apps. The current slim images
fit that same 1,900,544 B slot (default 1,774,048 B, extkbd 1,841,232 B), so
`--mode overwrite` keeps `0x1D0000`; a fresh install of the slim images gets
`0x1C0000` (default) / `0x1D0000` (extkbd) with even more free space. On
Launcher 3.1.0 `--mode overwrite` also grows the slot automatically if a
future image ever gets bigger. `lc_upload.py` pauses 3 s after `READY` before
streaming: on official 3.1.0 a first chunk sent immediately (or after 1.5 s)
was lost and the device replied `ERR Stream read timeout`; 3 s works reliably.

The optional custom 4 MB-slot hybrid from `../launcher/`
(`m5launcher-cardputer-4mb.bin`) is only needed for self-built Launcher
variants; KeyCmd then lands at `0x420000` in the same way. See
`../launcher/README.md`.

## Screens
Tabs: **1** HID, **2** Macro, **3** Info, **4** SSH, **5** Agent.
`Fn+Tab` toggles the menu ↔ HID passthrough. The menu also opens **without a
KeyMod link**: `Fn+Tab` on the scan screen (footer `w/s:sel Ent:conn R:scan
Fn+Tab:menu`) enters the local menu in any state — WiFi / LLM / STT / SSH
settings and the Agent tab are typed on the Cardputer itself, and a KeyMod
appearing in the background never kicks the user out of an open menu (the link
is still used for HID passthrough once `Fn+Tab` is pressed again; the menu
itself needs no link). `Fn+Tab` inside the menu with no link returns to the
scan screen. Top bar: link state, RSSI, USB,
battery, and a per-tab status label (on the SSH terminal view: `SSH:tunnel…`,
`SSH:handshake`, `SSH:auth`, `SSH:opening`, `SSH:CONNECTED`, `SSH:closed`,
`SSH:no BLE-Eth`, `SSH:error`).

## P0 — BLE / HID / status (verified on hardware 2026-12-25)
- BLE central (NimBLE) against KeyMod GATT: service `0xFFF0`, write `0xFFF2`
  (no-response), notify `0xFFF1`.
- Scan → auto-connect: saved KeyMod first (NVS namespace `kmcomp`), else nearest
  (RSSI-sorted list) once the 8 s scan completes. `w/s` select, `Enter` connect,
  `R` rescan, `r` in scan idle = rescan.
- Legacy pairing / bonding. The KeyMod unit on the bench uses the old default
  passkey **000000**; newer firmware uses **666666**. The app tries the saved
  PIN first and on an authentication failure automatically retries once with the
  other value, then remembers the working one in NVS (`kmcomp/pin`). Bond is
  stored both sides; later boots reconnect encrypted in ~2 s.
- CH9329 frames over BLE: `57 AB 00 <cmd> <len> <payload> <sum8>`.
  - `0x02` keyboard report (8 B), `0x03` media (`01`/`02`/`03`), `0x05` relative mouse (5 B)
  - `0x01` info, `0x22 03` bond count, `0x23 00` ECM IP (`0xA3`, 21 B),
    `0x23 03` ECM link, `0x24` NET_PING.
  - **Note:** the Mac-attached KeyMod (<keymod-mac-1>) and the bench unit
    (<keymod-mac-2>, fw v6) both answer tunnel/ECM commands with `D0`
    (unsupported) — see P1.
- HID passthrough: Cardputer keys → KeyMod. **Press the `G0` side button** to
  toggle a latched mouse mode (`MOUSE LAYER` screen; press `G0` again to exit;
  `Fn+Tab` to the menu also clears it). **Double-click `G0`** sends an absolute
  mouse report (CH9329 cmd `0x04`) that snaps the pointer to the centre of the
  target screen (`[hid] g0 double: abs centre ok|fail`) without changing the
  mouse-mode latch. In mouse mode tilt the Cardputer to
  move the pointer; **`Ctrl` = left click, `Opt` = right click**, and
  `z/x/c` = left/right/middle plus `w/s` = wheel still work. (`Fn+Ctrl` is the
  movement chord, so it does not click while latched; in the momentary layer
  `Ctrl`/`Opt` stay modifiers/activator.) Alternatively hold `Fn+Ctrl` +
  arrow keys (`; , . /`) — or `Opt` — for
  a momentary mouse layer (the arrow keys are already on the Fn layer, so
  `Opt+Fn+arrow` was an awkward 3-key chord; it still works as a fallback);
  in the same layer the BMI270 gyroscope moves the pointer relatively —
  **tilt the Cardputer** (landscape frame: yaw about the screen's vertical axis
  `gy` = X, pitch about the device width axis `gx` = Y, twist around the screen
  normal `gz` ignored; 2.5 °/s deadzone, 25 ms velocity smoothing, 14 px/°
  default, first 120 ms of the chord ignored; **tilt direction tuned per user
  feedback**: tilt right -> pointer right (reversed), tilt top edge towards
  you -> pointer down (original); `~gyro inv x` / `inv y` toggle the opposite
  per axis). In the momentary layer hold
  `Opt` for `z/x/c` clicks and `w/s` wheel; in the G0-latched mouse mode
  `Ctrl`/`Opt` are left/right click. Media keys in Info tab:
  `- =` vol, `0` mute, `p` play/pause, `[ ]` prev/next, `k/j` brightness.
- Info tab shows link/RSSI/USB/battery/FW, bond count, ECM IP and link state.

## P0 — Macro engine (self-test passes; SD card replay pending)
- `src/macros.*`: loads `/macros/*.txt` from microSD if mounted, else built-in
  `hello` + `terminal`. Grammar in `src/macros.h`: `type`, `key <combo>`,
  `down/up <mod>`, `delay <ms>`, `mouse move/click/down/up`, `wheel <n>`,
  `media <name>`.
- Self-test runs at boot: `[macro] selftest ok (ok atoms=19 badline=1 abort=1)`.
- **SD card hardware blocker (2026-12-26):** no card is inserted on the bench and
  no card/card reader is available on the host (`/Volumes` has none). Serial `S`
  -> `sd=0 files=2` (built-in `hello`, `terminal`); serial `D` (`Macros.remount()`,
  also `SD.end()` + `SPI.begin` + `SD.begin`) logs `GO_IDLE_STATE failed` /
  `f_mount failed: (3) The physical drive cannot work` -> `sd=0`. Macro engine
  self-test passes (`atoms=19 badline=1 abort=1`), and the `/macros/*.txt`
  load/execute path is implemented (`MacroEngine::refresh()` + `startFile()`),
  but real-card load and target-host typing from SD remain unverified until a
  FAT32 card with `/macros/*.txt` is inserted; then press `D` (serial) or `L` in
  the Macro tab.

## P1 — SSH terminal over KeyMod BLE-Eth tunnel
- Tunnel layer in `src/keymod.cpp`: `0x10` CONNECT (`0x90` resp → conn id /
  status), `0x11` DATA `[flags,seq,conn_id,payload]` (FIRST 0x40 / MORE 0x80 /
  count in low nibble, 180-byte fragments, ≤1440 B messages, write-with-response),
  1600 B reassembly buffer → 4 KB ring for `tunnelRead()`, `0x91` ACK demux,
  `0x12`/`0x92` disconnect, `0xD2` remote close. A `0xD0` reply while a tunnel
  connect is pending is latched as `tunnelUnsupported()`.
- SSH client `src/ssh.cpp` (singleton `SSH`): vendored **libssh2 1.11.1** on the
  framework's **mbedTLS 4.1** (`lib/libssh2`, shim headers, `esp_random` RNG,
  ECDH shared secret reimplemented via `mbedtls_ecp_mul`, 3DES disabled,
  **password auth only**). Non-blocking state machine
  `Idle → Connecting (tunnel 0x10) → Handshake → Auth → Opening (channel + PTY
  40×15 xterm + shell) → Connected → Closed`, with `Unsupported` and `Error`
  terminal states. libssh2 send/recv callbacks are wired directly to
  `KM.tunnelSend()` / `KM.tunnelRead()` (recv returns `-EAGAIN` when the tunnel
  is empty, 0 on EOF).
- Terminal `src/term.cpp`: 40×15 cells at 6×8 px, VT100/ANSI subset (CR/LF/BS/
  TAB, CSI A/B/C/D/G/d/H/f, J/K/L/M/P/@, scroll region, alt screen), UTF-8
  box-drawing fallback.
  - **Colours**: 16-entry ANSI palette (SGR 30-37 / 90-97 fg, 40-47 / 100-107
    bg, 39/49 default, 0 reset, 22 normal, 7/27 inverse; bold 1 renders as the
    bright fg). 256-colour (`38;5;n` / `48;5;n`) and truecolour
    (`38;2;r;g;b`) are mapped to the nearest palette entry. DECSC/DECRC and
    CSI s/u save/restore colours too.
  - **Scrollback**: primary-screen lines that scroll off the top go into a
    128-line ring buffer (`Terminal::SB_LINES`); the alternate screen (vim,
    htop) never feeds history. In the terminal view `Opt+Up/Down` or
    `Opt+w/s` scroll one line, `Opt+Left/Right` or `Opt+a/d` scroll one page,
    `Opt+Enter` jumps back to the live screen; new output also snaps back. A
    thin amber scrollbar is drawn on the right edge while scrolled back and
    the cursor is hidden.
  - **Opt mode toggle (`Fn+Opt`)**: scroll mode is ON by default (Opt is the
    scroll modifier). `Fn+Opt` in the terminal view flips it to remote mode:
    Opt+arrows/wasd no longer scroll, and Opt is forwarded to the shell as
    the xterm Alt modifier (`Opt+Up/Down/Left/Right` -> `ESC[1;3A..D`,
    `Opt+Enter` -> `ESC CR`, `Opt+Tab` -> `ESC TAB`, `Opt+BS` -> `ESC DEL`,
    `Opt+<char>` -> `ESC <char>`). A short toast (`Opt: scroll` /
    `Opt: remote`) confirms the toggle, the top bar shows `O>R` while in
    remote mode, and the offline echo view is unaffected (its Opt scroll
    always works). Mode resets to scroll on reboot.
  - Self-test hooks: `term.viewChar(row,col)` / `term.viewAttr(row,col)`
    return the visible cell respecting the scroll offset (packed attr =
    fg | bg<<4, default 0x07).
- SSH tab (`src/main.cpp`):
  - Setup form: **Prof / Host / Port / User / Pass / OS** + the `Connect
    host:port` row (`w/s` select, `Enter` edit/cycle/open, `c` connect, `o`
    local echo test, `p` open the profile list). Host defaults to
    `192.168.20.2` (port `22`, user `<user>`, OS `linux`); it is fixed and
    no longer follows the ECM info reply.
  - **SSH profiles (`src/sshprof.h/.cpp`, 2026-12-30):** up to **8** saved
    `{host, port, user, pass, os}` entries (`SshProfileStore SshProf`, NVS
    namespace `kmprof`: `init`, `n`, `a` active index, `h<i>` `p<i>` `u<i>`
    `s<i>` `o<i>`; strings clamped to 40 chars, invalid port → `22`).
    - First boot (no `kmprof/init`) **migrates** the old single form
      (`kmcomp/sshHost/sshPort/sshUser/sshPass`) into profile #1, logged as
      `[sshprof] migrated …`.
    - The form always edits the *active* profile in place; every confirmed
      edit / OS cycle calls `sshSyncActiveFromForm()` → `SshProf.update()` +
      `[ssh] prefs save …`. `sshStartConnect()` uses the active profile's OS
      label for the Agent planner hint (`LLM.sshHint = user@host:port (OS:
      …)`).
    - Profile list (`p`, or `Enter` on the `Prof` row; `w/s` wrap, 6 rows
      visible + scroll): each row `>i user@host[:port]` with the OS label
      right-aligned in green, header `SSH profiles n/8`, footer
      `w/s:sel Ent:conn e:edit n:new d:del`. `Enter`/`c` select + connect
      (`sshProfUse(i, true)`), `e` load/activate into the form, `n` duplicate
      the current form as a new profile (`Profiles full (8)` when at
      capacity), `d` twice within 3 s deletes (`Press d again: delete #N` →
      `Deleted #N`), `p`/`Esc` back to the form.
    - OS row cycles `linux → win → mac → bsd → other` (labels `Linux`,
      `Windows`, `macOS`, `BSD`, `Other`; `SshProfileStore::normOs()` accepts
      `win`/`windows`, `mac`/`macos`, `bsd`, `other`, default `linux`).
  - **NVS persistence**: the form is saved to NVS namespace `kmcomp` (same
    namespace as the pairing PIN) under `sshHost` / `sshPort` / `sshUser` /
    `sshPass` / `sshOs` whenever a field edit is confirmed with `Enter` and
    right before connecting, and loaded at boot (`[ssh] prefs load ...` in the
    log). A saved host different from the factory default marks the host as
    user-edited; saved default or legacy ECM-host values are migrated to the
    `192.168.20.2` default. Values are validated on load
    (IPv4, port 1-65535, 1-40 chars). The password is stored in plain text in
    NVS (normal for ESP32 NVS); serial `Q` restores the defaults.
  - **Heap fallback for the `extkbd` build (`ssh.cpp`, 2026-12-30):**
    `libssh2_session_init()` needs ~36 kB heap (two 16 kB packet buffers +
    session state). The default build has ~67 kB free with WiFi up, so it
    connects directly. The `extkbd` build has ~33 kB less free RAM (TinyUSB
    host static buffers), so with WiFi up the init fails. `startSsh()` then
    stops WiFi (`WIFI.disconnect()`, the phone web keyboard pauses), waits up
    to ~2.5 s for the driver/web server to release their buffers, and retries;
    `cleanup()` restores WiFi (`WIFI.connect()`) when the SSH session ends.
    Log: `[ssh] session_init failed: free=… maxblock=…; stopping WiFi and
    retrying` → `[ssh] session_init ok: free=68880 maxblock=28660 (wifi
    dropped)` → on close `[ssh] restoring WiFi after SSH (heap=…)`. If even
    the retry fails the error is `Low RAM for SSH`.
  - Terminal view: live VT100 rendering; keys go to the shell (`Enter` → CR,
    `BS` → 0x7F, `Tab`, `Esc`, arrows); `Ctrl+]` hides the view, keeps the
    session; `Fn+\`` (Cardputer Esc) cancels/closes and returns.
  - Connecting/handshake/auth/opening overlay with state text + animated dots.
  - If KeyMod answers `0xD0`: explicit box **“SSH unavailable — KeyMod fw lacks
    BLE-Eth tunnel (reply 0xD0). Update KeyMod firmware for SSH.”**, `o` still
    offers the local echo test.
  - **Local echo test** (no KeyMod needed): line editor in the terminal — printable
    keys echo, `BS` deletes, `Enter` runs `help` / `status` / `clear` /
    `echo <text>`, default echoes the line.
- Boot self-test logs supported algorithms, e.g.
  `[ssh] kex(12): ecdh-sha2-nistp256/384/521 diffie-hellman-group-exchange-sha256 group16/18-sha512 group14-sha256/sha1`,
  `[ssh] hostkey(12): ecdsa-sha2-nistp256/384/521 rsa-sha2-512/256`,
  `[ssh] crypt(8): chacha20-poly1305@openssh.com aes256/192/128-ctr aes*-cbc …`,
  `[ssh] mac(11): hmac-sha2-256/512/sha1 …`, `[ssh] selftest ok init=0`.
- **Verified on bench:** `0xD0` → `state=No BLE-Eth`, `unsupported=1`;
  offline echo self-test `echo hi` + backspace → cursor `(2,7)`.
- **Verified on bench (term, 2026-12-26):** serial `k` feeds an SGR test
  pattern and dumps cell attributes: `rgybmcw` -> 01 02 03 04 05 06 07,
  bold `RGYBMCW` -> 09 0A 0B 0C 0D 0E 0F, inverse `inv` -> 70, red bg `bg41`
  -> 17, 256-colour 208 -> 09 (nearest bright red), truecolour 0;255;0 -> 02.
  Serial `l` feeds 40 numbered lines: `hist=36`, scroll offsets 0 -> 5 -> 0 ->
  10, top line when scrolled back `line 22`, live top `line 27`; the coloured
  terminal rendered on screen for the rest of the session without a crash.
- **Verified on bench (prefs, 2026-12-26):** serial `V` writes
  `10.0.0.5:2222 bench` (passlen 5) -> reboot -> `[ssh] prefs load
  host=10.0.0.5 port=2222 user=bench passlen=5 touched=1`; serial `Q` saves
  defaults -> reboot -> `host=192.168.20.2 port=22 user=root passlen=0`.
- **Verified on bench (Opt mode, 2026-12-26):** serial `M`/`j` round-trip
  `optmode=scroll` -> `optmode=remote` -> `optmode=scroll`; offline scroll and
  echo self-tests still pass after the change.
- **Fixed during E2E bring-up (libssh2 mbedTLS 4.1 port, `lib/libssh2/src/mbedtls.c/.h`):**
  * cipher direction was inverted (`encrypt=1` is the local/outbound cipher)
    and every `crypt()` call reset the context (CTR counter / CBC chaining
    restarted per block, PKCS#7 padding enabled) — now the cipher is one
    continuous stream per connection with `MBEDTLS_PADDING_NONE`;
  * mbedTLS 4.x rejects `mbedtls_md_setup(..., hmac=1)` (returns
    `PSA_ERROR_INVALID_ARGUMENT`, surfaced as `LIBSSH2_ERROR_MAC_FAILURE -52`
    on the first encrypted packet) — HMAC is now implemented in software
    (RFC 2104 ipad/opad over two plain `mbedtls_md` contexts).
- **Verified on bench — real E2E SSH over KeyMod BLE-Eth (2026-12-26 12:06):**
  KeyMod `<keymod-mac-1>` (INFO features 0x0F) -> tunnel CONNECT
  `<host-ip>:2222` (host-side relay; the default target at the time) ->
  response  `90 02 00 00` status 0 -> KEX with `tools/ssh_test_server.py` (paramiko,
  password `bench`/`pw123`, port 2222):
  `[ssh] handshake ok hostkey_sha256=39442ee1fb8020c7` (cipher `aes256-ctr`,
  MAC `hmac-sha2-256`), `authenticated user=bench`, server log `auth
  user='bench' pass-ok=True`, `channel request kind=session`, `pty term='xterm'
  40x15`, `shell request`, `[ssh] shell open` / `state=Connected`.
  Typed commands through the live channel with serial `=` helper:
  server received `uname`, `echo hello tunnel`, `exit`; `rx=200 tx=24` after
  two commands; on `exit` -> `[ssh] state=Closed err=remote closed (exit 0)`
  `rx=214 tx=29`, `[tun] disconnect resp id=0 status=0x00`, `q` -> `open=0`;
  server logged `connection closed`. UI/serial report states Connecting,
  Connected, Closed, Error, Unsupported (`0xD0`) with clear messages.
- Serial bench helpers added for this test: `H <host> <port> <user> [pass]`
  writes SSH target prefs to NVS, `= <text>` types one line into the live SSH
  channel (as if typed on the keyboard).
- **Verified on bench — SSH profiles (2026-12-30, extkbd + default builds):**
  - Migration: first boot after flashing produced profile 1/1
    `<user>@192.168.20.2:22 os=linux passlen=8 active=0` from the old
    `kmcomp` form.
  - Form shows `Prof 1/1 <user>@192.168.20.2` (`OS` row reads `macOS`
    after `~sshprof os 0 mac`); list `p` shows `SSH profiles 1/8` with the OS
    column right-aligned.
  - `~sshprof add 10.0.0.5 2222 bench pw123 linux`, `10.0.0.6 22 admin secret
    win`, … up to 8: adds OK, 9th → `Profiles full (8)` (list scrolls through
    rows 3–8 showing BSD / macOS / Other / Linux / Windows).
  - List keys: `w/s` wrap selection, `e` loads the profile into the form and
    activates it, `Enter`/`c` connects, `n` duplicates the form as a new
    profile, `d` then `d` deletes (`Press d again: delete #N` → `Deleted #N`),
    `p`/`Esc` back. Editing `User` (`s`×2, Enter, `x`, Enter → `adminx`)
    updated the active profile in NVS; cycling `OS` win→mac→bsd saved
    `[sshprof] update 0 … os=…`; `Esc` while editing Host restores the old
    value and leaves the profile untouched.
  - Persistence: hard reset → `[sshprof] load n=1 active=0`,
    `[ssh] prefs load host=192.168.20.2 port=22 user=<user> passlen=8
    os=mac`.
  - Default build live SSH to `<user>@192.168.20.2` (macOS zsh):
    `session_init ok: free=67116 maxblock=31732` → handshake → authenticated
    → shell open → `state=Connected`.
  - extkbd build with WiFi up: `session_init failed: free=37504 maxblock=28660;
    stopping WiFi and retrying` → `session_init ok: free=68880 maxblock=28660
    (wifi dropped)` → handshake → authenticated → shell open → Connected;
    `Ctrl+]` hides the view, `o` (local echo) closes the session →
    `[ssh] restoring WiFi after SSH (heap=69644)` → WiFi re-associates,
    `[webkbd] listening http://<bench-ip>/w/<token>` again. Without the
    fallback (WiFi on, extkbd) the init failed with `free=36840
    maxblock=27636`.

## P2 — Agent panel (LLM planner + host bridge + mock simulator)
- Chain: task -> LLM plan (structured JSON steps) -> user approval -> execute
  over HID (type / macro) or SSH (ssh cmd; fails cleanly if not connected) or
  NET_PING -> per-step status -> execution summary (+ LLM summary).
- `src/llm.h/cpp`: OpenAI-compatible chat-completions client. NVS namespace
  `kmcomp` keys `llmUrl` / `llmModel` / `llmKey` (persisted; verified across
  reboot: serial `W` then reset -> boot logs `[llm] config url=... mode=bridge`).
- Transport: WiFi-first with USB-CDC bridge fallback. When the WiFi station has
  an IP (`WIFI.gotIp()`), `LlmClient::chat()` POSTs the OpenAI request directly
  over HTTP(S) with `src/http.cpp` (`HttpConn` on `NetworkClient` /
  `NetworkClientSecure` with `setInsecure()`, `setNoDelay(true)`,
  `Content-Length` request body; 45 s timeout, 12 KB reply cap) and logs
  `[llm] wifi post <host> status=… body=… ms=… heap=… max=… err=…`. Otherwise
  it falls back to USB-CDC serial to `cardputer-keymod/tools/llm_bridge.py`:
  `<<LLMREQ <id> <b64(url)> <b64(key)> <openai_request_json>` ->
  `<<LLMRESP <id> OK|ERR <b64(response)>`. The host script performs the real
  HTTP(S) POST (Bearer key) to any OpenAI-compatible endpoint. The firmware
  calls `Serial.setRxBufferSize(8192)` so replies larger than the default
  USB-CDC RX buffer are not dropped. (Streaming SSE is only implemented on the
  bridge path; WiFi replies are parsed from the complete JSON response.)
- Mock mode (default `url=mock`, no credentials): builds a simulated
  chat-completion JSON envelope locally and runs it through the same
  chat-content extractor and step parser as a real reply (source `LLM mock`).
- Agent UI: Input view has Task / Plan with LLM / Voice input (mic) / LLM
  config rows (`w/s`, `Enter`, `p` plan, `m` voice, `1-5` tabs). Config form
  edits API URL / Model / API Key / STT URL / STT Model / STT Key
  (`w/s` select, `Enter` edit/save, masked API/STT keys, Save & back, NVS
  save on commit; empty STT URL shows `(auto)`, empty STT Key shows
  `(use API Key)`, STT Model defaults to `whisper-1`, required-field errors
  shown inline, `Fn+`` restores the pre-edit value).
  Plan view shows source (`LLM mock` / `LLM <model>` / `local fallback`) and up
  to 8 steps (type / run / ssh / ping), plus the LLM plan title on the bottom
  line when the reply provides one; approve with `Enter`/`y`, cancel with
  `n`/Fn+`. Done/Error shows the last 4 steps, `Summary: N/M OK[, K failed
  (reason)]` and the LLM summary line. On bridge/endpoint errors the planner
  falls back to the local rule parser with source `local fallback` and logs
  the LLM error. Planner schema: the prompt asks for
  `{"title":"<short ASCII title>","steps":[...]}`; a bare JSON array (older
  format) and a single step object are still accepted, with no title shown.
  On Plan / Running / Done / Error, `v` opens the LLM reply viewer: wrapped
  38x8 full-screen text with a readable `[plan] <title>` section and numbered
  step lines (`1. type  "echo hello"`, `2. macro hello`, `3. ssh   uname -a`,
  `4. ping  192.168.20.2`), then `[summary]` (raw summary reply) and
  `[llm error]` (last error, red) sections, `w/s` or arrow keys scroll, Fn+`
  (Esc) / `v` / `Enter` returns, footer shows the visible line range. The plan
  JSON itself is never shown raw: a tolerant renderer reads `title` and each
  step object (also on partially streamed JSON) and formats them as readable
  lines; a legacy bare array renders `[plan]` + steps, and a non-JSON prose
  reply falls back to showing that text. `LlmClient` keeps `lastPlanRaw` /
  `lastPlanTitle` / `lastPlanLabels` / `lastSummaryRaw` and logs raw replies as
  `[llm] raw plan|summary (N bytes): …` plus `[llm] plan title: …`; a new plan
  clears the previous raw summary and error so the viewer never shows stale
  text.
  Live token streaming: the host bridge (`tools/llm_bridge.py` or the bench
  harness) requests `"stream": true` from the OpenAI-compatible endpoint and
  forwards each SSE content delta as `<<LLMTOK <id> <b64(text)>` before the
  aggregated `<<LLMRESP <id> OK …>>`. While planning, the Agent tab shows a
  live full-screen view (`Agent: planning...`, source on the right): the
  same tolerant renderer turns the incoming JSON into `[plan] <title>` plus
  step lines as the tokens arrive (partial strings/objects are shown as soon
  as they are decodable), tail-following the last 8 lines with a blinking
  cursor, footer `stream <N>B <chunks> tok` plus a spinner; until the first
  renderable JSON arrives it shows `Waiting for first token...` / `Rendering
  plan...`. Repaints are
  throttled to ~20 Hz (`[agent] stream draw #n <bytes>`) and the final
  `[agent] stream done: N draw(s), M token chunk(s), K raw bytes` is logged;
  serial logs also show `[llm] first token after <ms> ms` and
  `[llm] stream: N chunk(s), K bytes, first token in <ms> ms`. The view then
  switches to the normal Plan page (parsed title + steps). Old bridges that
  never emit `<<LLMTOK` still work (0 chunks, no live view); `llm_bridge.py
  --no-stream` disables upstream streaming.
- Verified over serial + local fake OpenAI-compatible endpoint (2026-12-26):
  * Mock: `A` -> `[llm] plan ok via LLM mock: 3 step(s)` (type `llm mock ok`,
    run `hello`, ping); `B` -> all 3 steps state=2, `done: Summary: 3/3 OK`,
    `llm summary: Mock LLM summary: Summary: 3/3 OK`.
  * Bridge HTTP: `W` (url `http://127.0.0.1:8080/v1/chat/completions`, model
    `bench-model`, key `sk-bench`) -> `A` emitted `<<LLMREQ`, harness POSTed to
    the local OpenAI-compatible HTTP stub -> `[llm] plan ok via LLM
    bench-model: 3 step(s)` (type `bridge http ok`, run `hello`, ping); `B`
    executed all 3 steps and the summary call returned `Bridge HTTP summary:
    3 steps completed.`; stub logged 2 requests with `Bearer sk-bench` and
    `model=bench-model`.
  * Error path: HTTP 401 -> `LLM plan failed: HTTP 401: simulated auth failure
    -> local fallback`, plan generated via local rules.
  * `tools/llm_bridge.py` self-tested via pty in `--mock` and real-HTTP modes.
- Agent `ssh <cmd>` step: writes the command to an already connected SSH shell
  (same `SSH.write` path verified with serial `=` in the E2E test above);
  fails cleanly with `SSH not connected` when no session is up.
- Usage: `python3 cardputer-keymod/tools/llm_bridge.py --port
  /dev/cu.usbmodem21101` (real HTTP) or add `--mock`; on the Cardputer open
  Agent -> LLM config, set API URL (`http(s)://.../v1/chat/completions`), Model,
  API Key (or keep `mock` for local simulation), Save & back, then Plan.
- Voice input (STT):
  * `src/voice.h/cpp` (`VoiceClient`, global `VOICE`) captures 16 kHz mono
    S16LE from the Cardputer-Adv ES8311 mic via M5Unified
    (`Speaker.end()` → `Mic.begin()`, `Mic.record()` 320-sample = 20 ms
    blocks; `Mic.end()` frees the I2S DMA/capture task on stop/cancel/error
    so the heap stays intact for libssh2). Lazy init: `VOICE.begin()` runs
    on first `start()` (boot heap/max block unchanged at ~103 KB / 61 KB;
    after voice ~100 KB / 55 KB). Max recording 12 s (192,000 samples),
    auto-stops.
  * Native STT config on the device: `Agent -> LLM config` now has six fields
    — API URL / Model / API Key and **STT URL / STT Model / STT Key** —
    persisted in NVS (`kmcomp` keys `sttUrl` / `sttModel` / `sttKey`, defaults
    `""` / `whisper-1` / `""`; `Y` restores mock defaults; serial `Z` writes
    STT config for bench). Product flow: `sttUrl` empty → derive from the chat
    URL; `sttKey` empty → reuse the chat API key; `sttModel` empty →
    `whisper-1`. `agentStartVoice()` resolves `sttUrl || LLM.url` and
    `sttKey || LLM.key` and passes the model to `VOICE.start()`.
  * Serial STT protocol (USB-CDC to the host bridge):
    `<<STTBEGIN <id> <b64(url)> <b64(key)> <rate> <b64(model)>>` →
    `<<STTAUD <id> <b64(pcm_chunk)>>` (20 ms blocks, no leading newline) →
    `<<STTEND <id>>` (or `<<STTCANCEL <id>>`) → host replies
    `<<STTRESP <id> OK|ERR <b64(text)>>`. The 4-field legacy begin line
    (without model) from older firmware is still accepted.
  * `tools/llm_bridge.py` accumulates the PCM, wraps it in a 16-bit mono WAV
    (`make_wav`), resolves the STT URL with `derive_stt_url` (idempotent:
    replaces a trailing `/chat/completions` or `/completions` with
    `/audio/transcriptions`, leaves an explicit `/audio/transcriptions` or
    `/v1` base intact), and POSTs multipart `file=speech.wav`, `model`,
    `response_format=json` with `Authorization: Bearer <key>`. CLI flags
    `--stt-url` / `--stt-model` / `--stt-key` (default now empty = use device
    session values) override what the device sends; `--stt-mock-text` is the
    `--mock` transcript. Logs `[bridge] stt begin … model=… url=…`,
    `[bridge] stt <id> X.XXs N bytes model=… -> OK|ERR`. Empty transcripts
    return `empty transcript (no speech detected)`.
  * Agent UI: Input row `Voice input (mic)` (amber) or `m` starts recording;
    Recording view shows red `Listening... (mic)`, elapsed `X.Xs / 12s`, a
    24-segment level meter (`peak >> 8`, decayed), help
    `Streamed to host STT bridge, then auto-planned. Enter: stop  Fn+\`: cancel`
    and footer `rec N.NkB  mic 16kHz mono  Enter:stop`. `Enter` (or `m`) stops
    → Transcribing view (spinner, `sent N.NkB audio (N.Ns)`, `Waiting for host
    STT reply...`) → transcript fills Task (newlines flattened, 90 char clamp)
    and auto-plans through the normal LLM path; empty/error returns to Input
    with a message. `Fn+\`` (Esc) cancels. Mock mode (`url=mock`) returns
    `"Voice mock: ping the network"` locally without serial STT.
  * Bridge protocol docstring in `llm_bridge.py` and bench harness updated;
    `tools/cardputer_bench.py` includes an STT stub (`stt_text`, collects
    `<<STTBEGIN/<<STTAUD/<<STTEND`, records url/model/keylen, writes
    `/tmp/keycmd_voice_last.wav`, replies `<<STTRESP`, logs
    `[bench] stt <id> <dur>s <bytes> peak=… rms=… model=… -> OK|ERR`). Set
    `Bench.stt_live = True` to transcribe for real via `llm_bridge.do_stt`
    using the device-sent config instead of the canned transcript.
  * STT provider notes: SiliconFlow `FunAudioLLM/SenseVoiceSmall` on
    `https://api.siliconflow.cn/v1/audio/transcriptions` is free (real-name
    account required) and accepts the bridge's `response_format=json` field,
    returning `{"text": ...}` — verified end-to-end on device. The bench's
    LLM gateway only serves `chat` and `image` models (HTTP 404 for whisper
    names), so STT needs its own endpoint configured on the device (or
    `--stt-url/--stt-model/--stt-key`). Alternative free tiers: Groq
    `whisper-large-v3-turbo` (`https://api.groq.com/openai/v1/audio/transcriptions`,
    free key, 20 RPM / 2000 RPD); OVH anonymous endpoint is rate-limited
    per IP (got HTTP 429 from the bench egress).
- Pending: real external LLM endpoint credentials (none on bench) and physical
  keyboard interaction on the Agent/Config screens.

## P2 — WiFi config + Agent/STT over WiFi (verified 2026-12-28)
- Coexistence design (no PSRAM, 512 KB SRAM): 7 MB `factory` partition
  (`partitions.csv`) + raw ESP-IDF `esp_wifi_init()` with a
  tuned `wifi_init_config_t` (static_rx=2, dynamic_rx=8, tx_buf_type=1,
  dynamic_tx=8, cache_tx=2, AMPDU/AMSDU/RX-BA off, mgmt_sbuf=6, nvs off, csi
  off), `WIFI_STORAGE_RAM`, `esp_wifi_set_ps(WIFI_PS_NONE)` (no modem sleep so
  small TLS writes do not wait for a beacon). Measured (final 4bpp palette
  build, 2026-12-29, after the STT heap trim): boot heap 222.9 KB after M5
  init → 131.5 KB after BLE begin → 89.0 KB after `esp_wifi_init` → 85.4 KB
  boot done → 78.5 KB BLE ready → ~78.1 KB after joining the AP (`max` block
  36.8 KB; ~75–76 KB / max 32.7–34.8 KB once menu tabs re-render). TLS
  handshake (`~wifi tls api.siliconflow.cn 443 ok=1 ms=662 heap=33220
  max=14324`) works alongside BLE + WiFi; after `stop()` heap returns to
  ~72.2 KB.
  `~wifi off` returns to ~118 KB heap / 36.8 KB max block.
  NOTE: the first coexistence build used `KEYCMD_NO_BACKBUF=1` (direct draw)
  to save RAM; that was reverted on 2026-12-29 because it made the display
  flicker — see the 2026-12-29 entry at the end of this file.
- `src/wifi.h/cpp` (`WifiClient WIFI`): NVS namespace `kmcomp` keys
  `wifiSsid` / `wifiPass`; `begin()` loads NVS and auto-connects on boot;
  event-driven STA with reconnect backoff (cap 100 s); `loop()` retries;
  `connectAndSave()`, `clearConfig()`, `statusText()`, `rssi()`, `ipText()`;
  free helpers `wifiMemLog()`, `wifiStatLog()`, `wifiTcpTest()`,
  `wifiTlsProbe()`. Logs `[wifi] STA_START -> connect`, `associated heap=…`,
  `got_ip <ip> rssi=… heap=… max=… min=…`, `disconnected reason=… count=…`.
- Agent UI: Input screen now has 5 rows — Task / Plan with LLM / Voice input
  (mic) / LLM config (…) / **WiFi config** (shows IP, `connecting`, `off` or
  `not set`); footer `w/s Enter:ok p:plan m:mic 1-5:tabs`. `WiFi config` page
  (`AgentPhase::WifiConfig`): SSID, masked Password, live status
  (`status: on <ip> rssi=-NNdBm`), `[ Save & connect ]`, `w/s` select, `Enter`
  edit / save / start edit, `Fn+\`` cancel restores the pre-edit snapshot;
  saving an empty SSID clears WiFi (disables STA, USB bridge fallback).
- Voice over WiFi (`src/voice.h/cpp`): when `WIFI.gotIp()` and the URL is
  http(s), audio goes straight from the device to `/audio/transcriptions`
  (derived from the chat URL or explicit STT URL) over TLS — no host bridge.
  Details:
  * **Fixed `Content-Length`, no chunked encoding**: SiliconFlow's gateway
    answers `Transfer-Encoding: chunked` request bodies with an empty HTTP 500
    (verified from the host: identical body 200 with Content-Length, 500 with
    chunked, for both placeholder and exact WAV sizes). The request is built
    for the full 12 s (`MAX_MS`) of audio with exact WAV header sizes and the
    remainder after the user stops is zero-padded; `finish()` logs
    `pad=<bytes>`.
  * **Mic capture**: M5Unified's `record()` is asynchronous — it queues one of
    two caller buffers and returns immediately; the capture task fills it and
    calls the release callback. `VoiceClient` double-buffers `_pcm[2][320]`
    with `setBufferReleaseCallback`, waits for a ready block, copies it out
    and re-arms immediately. Blocks are staged 4 x 20 ms (2.56 KB) per TLS
    write; the first two blocks after enabling the codec are discarded
    (startup pop). Without this the loop read stale buffers and dropped
    samples (garbled audio → empty transcript).
  * **Recording screen partial repaint**: a full direct-draw frame takes
    ~38 ms, which stalled capture; while recording only the elapsed time,
    level meter and byte counter are repainted (`drawRecordingDynamic()`).
  * **Mic gain**: vendored M5Unified Cardputer-Adv ES8311 capture profile
    raised from ADC volume `0xBF` (0 dB) to `0xDF` (+16 dB) — speech RMS went
    from ~60 to ~300–500 (no clipping, peak ~1.9 k of 32.7 k after the
    startup-pop discard).
  * Logs: `[voice] start … transport=wifi url=… clen=…`, `[voice] stop
    samples=… blocks=… micMs=… httpMs=…`, `[voice] wifi stt resp ok=1
    status=200 body=… pad=… ms=… heap=… max=…`, `[voice] transcript (N
    bytes): …`. Recording footer shows `wifi` / `usb`; Transcribing shows
    `Waiting for WiFi STT reply...` vs `host STT reply...`.
- End-to-end verification (bench, host LLM gateway
  `http://<llm-host>:3065/v1/chat/completions` + SiliconFlow STT):
  * AP `<test-ap>`: boot auto-connect from NVS → `got_ip <bench-ip>
    rssi=-32 heap=87.9k max=36.8k`; `~wifi tcp <bench-ip> 18080 OK ms=402`.
  * Voice over WiFi HTTPS: TLS connect ~0.7–1.1 s, recording 2.66 s captured
    133 blocks (no drops), `stop … httpMs=137`, STT reply
    `status=200 body=98 ms=2181`, transcript `Ting the network and run.` /
    `Ping the network and run hello.` (two runs), then LLM over WiFi
    `[llm] wifi post <llm-host>:3065 status=200 ms=1344` → plan 3 steps
    (`NET_PING 192.168.20.2`, `Macro: terminal`, `HID type …`), UI Plan screen
    shown.
  * LLM over WiFi without host bridge: serial `A` → `plan ok via LLM
    deepseek-v4.1-flash`, 3 steps, `U` shows `mode=wifi … wifi=1`.
  * USB bridge fallback (`~wifi off`): `transport=bridge`, 3.38 s audio via
    `<<STTAUD`, bench `stt_live` transcribed `Ping the network and run hello.`
    and planning continued normally.
  * Heap after a WiFi voice session: `heap=79.7–82.4 KB`, `max=36.8 KB`
    (TLS session buffers are freed after each request; BLE link stayed ready
    throughout). During the TLS session `max` drops to ~14–32 KB and min free
    heap to ~3.5 KB; heap-hungry operations started while a TLS session is
    open can fail until it closes.
  * 2026-12-29 (4bpp palette build, after the STT heap trim): STT over WiFi
    works again alongside BLE + WiFi. The 4bpp back buffer had left the heap
    ~0.5 kB short of the second 16.4 kB TLS buffer when the mic was opened
    first; `start()` now completes the TLS handshake + multipart preamble
    *before* starting the mic (~6.8 kB), and ~5.5 kB of duplicate static
    buffers were removed. On device: `[http] POST api.siliconflow.cn:443
    (tls) connect ms=699 heap=34192 max=14324`, `[voice] start … transport=wifi
    … clen=384360`, `[voice] wifi stt resp ok=1 status=200 body=68` (silent
    room → `text:""` → "Empty transcript", expected); USB bridge path still
    emits `<<STTBEGIN` + `<<STTAUD` x118 + `<<STTCANCEL`.
- Bench serial helpers: `~wifi` / `~wifi stat` (state + config), `~wifi off`,
  `~wifi join`, `~wifi clear`, `~wifi save <ssid> <pass>` (NVS + connect),
  `~wifi <ssid> <pass>` (RAM only), `~wifi tcp <ip> <port>`,
  `~wifi tls <host> <port>`, `~stturl <url>` (override STT URL in RAM only),
  `~mem` (heap log + wifi stats).

## M5Launcher — official 3.1.0 install (verified 2026-12-29)

> Note: this section measured the 2026-12-29 image (1,860,368 B, slot
> `0x1D0000`). The v1.0.0 images are smaller (default 1,774,048 B → fresh slot
> `0x1C0000`; extkbd 1,841,232 B → fresh slot `0x1D0000`); the 2026-12-31 OTA
> section below has the current numbers.

- Flashed official `Launcher-m5stack-cardputer.bin` (release 3.1.0, 1,386,928 B,
  sha256 `5f3f74c8…ecb25a`) as `0x0..0x9000` + `0x10000..` so the NVS region
  (`0x9000..0xE000`) stayed untouched. Serial: `Launcher 3.1.0`; default table
  `app0` 0x10000/0x150000 + `coredump` 0x160000/0x10000 + free 0x170000..0x800000
  (6720 KB).
- `lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware` (fast pace,
  then default `--pace-ms 40` during the upgrade test): Launcher created
  `keycmd` `app/ota_0` @ `0x170000`, size `0x1D0000`, `<-- BOOT`, free
  `0x340000..0x800000` (4864 KB = 4.75 MB). Slot content byte-identical to
  `dist/keycmd-app.bin` (`dffe3ee8…495b43b`). `otadata` entry same encoding as
  the old custom layout.
- NVS after install: all 17 `kmcomp` items unchanged (WiFi, LLM/STT, SSH);
  Launcher added `l_apps/keycmd`, `l_apps/n_keycmd`, `l_apps/p_keycmd`,
  `l_bonds/owner=keycmd`, `launcher/last_app=KeyCmd`.
- KeyCmd boot after install: `[km] ready rssi=-58 mtu=247`, `bonding done ok=1`
  (no re-pair), WiFi `got_ip <bench-ip> rssi=-32`, heap ~88 KB, `frames`
  incrementing with `txerr=0`; `~shot` captured the HID screen
  (`KM -53dB USB:ON FW6`, `HID PASSTHROUGH`).
- Upgrade test: invalidated the slot (erased first 8 KB at `0x170000`) so the
  Launcher booted, then `--mode overwrite` at default pace (57.5 s): reused
  the single `keycmd` slot at `0x170000` (no duplicate), content matches again,
  KeyCmd rebooted with bond (`bonding done ok=1`) + WiFi `got_ip` intact.
- Host fix: `lc_upload.py` now waits `--start-delay-ms 3000` after `READY`
  before sending the first chunk. With 0 ms or 1.5 s the upload failed with
  `ERR Stream read timeout` (first chunk lost); 3.0 s works reliably.
  Official 3.1.0 handled the 57.5 s upload without a watchdog reset (unlike
  the locally built Launcher, where patch 0002 is still needed).
- Not exercised: SD-card install (no SD card inserted; mount reported
  `Failed to mount SDCARD`), and app switching through the on-screen menu
  (needs a physical power-on reset to reach the bootscreen). Launcher WUI was
  exercised on 2026-12-31 (see next section).
- Earlier custom 4 MB build details below remain valid as an optional variant.

## M5Launcher — LauncherHub OTA install (verified 2026-12-31)

- Flashed the same official 3.1.0 image (`sha256 5f3f74c8…ecb25a`) again as
  `0x0..0x9000` + `0x10000..` (`Hash of data verified.`); NVS region
  `0x9000..0xE000` backed up before (`sha256 4ff5ba1f…f9879`) and unchanged.
  Console `version` → `Launcher 3.1.0`; `partitions` = default table
  (`app0` 0x10000/0x150000, `coredump` 0x160000/0x10000, free
  0x170000..0x800000), no KeyCmd slot — a clean Launcher.
- WiFi from the Launcher console: `wifi connect <ssid> <pass>` →
  `OK connected to <ssid>, ip=<bench-ip>`. Launcher WUI also started:
  `Configuring Webserver ... Access: http://launcher.local IP <bench-ip>
  Usr: admin Pwd: launcher`, `GET http://<bench-ip>/` → HTTP 200.
- KeyCmd v1.0.0 installed entirely through the on-device OTA menu, driven by
  the Launcher serial console (one persistent pyserial session, `dtr=False,
  rts=False`, commands sent after `Type 'help' for Serial commands.` and
  synchronized on log lines `getInfo: GET ok status=200 bytes=…`):
  bootscreen `nav SelPress` → menu (no SD: first entry `OTA`) → `OTA`
  (downloads list, 472 items) → `[Refine Search]` → `Order by latest` → KeyCmd
  is index 3 → `SelPress` → detail `getInfo: GET ok status=200 bytes=635` →
  `SelPress` → `OTA Install`.
- Install log: `Display Red Stripe: Installing FW` /
  `HTTP install 1774048 bytes, stream` → `Writing table` → `Setting boot` →
  `BLE bonds: ?(5) -> keycmd` →
  `App registry: save label=keycmd name=KeyCmd fat= spiffs= appNum=35787186 source=KeyCmd.1.0.0.bin ok=1`
  → `Restarting` → `rst:0xc (RTC_SW_CPU_RST),boot:0x2b` →
  `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12`
  → `[boot] KeyCmd v1.0.0 (default build)`; ~31 s from `OTA Install` to the
  KeyCmd banner.
- Partition table after install: `keycmd type=app subtype=0x10 offset=0x00170000
  size=0x001C0000 (1792K)` (1,774,048 B aligned to 64 KB; layout identical to
  the serial install, one block smaller than the old 0x1D0000 slot).
- Flash at `0x170000` (1,774,048 B) sha256 `1c593036…1b6aed` = byte-identical
  to `dist/keycmd-app.bin` (`SLOT_MATCH=YES`).
- Post-OTA KeyCmd boot: `[wifi] config ssid=<ssid> passlen=8 configured=1`,
  `[ssh] prefs load host=<bench-ip> port=22 user=root passlen=0 os=linux
  touched=0`, `[sshprof] load n=1 active=0`, `[llm] config url=mock
  model=mock-model keylen=0 mode=mock`, `[macro] sd mount ok`, `[macro]
  selftest ok … files=17 sd=1`, `[km] bonding done ok=1`, `[km] ready
  rssi=-63 mtu=247 noRsp=1`, `[wifi] got_ip <bench-ip> rssi=-30`,
  `[webkbd] listening http://<bench-ip>/w/…`. NVS, BLE bond and WiFi all
  survived the Launcher install without re-pairing or re-entering WiFi.
- `tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0`:
  **18 passed / 0 warnings / 0 failed** (`REGRESSION OK`). The very first run
  after the OTA was 16/2 because the 5 s boot capture ended before `[km] ready`
  (BLE came up a few seconds later right after the bond-stash swap); a re-run
  captured 11 s and passed all 18.
- Launcher-side quirks seen: `wifi connect` in the first second after the menu
  appears can return `ERR wrong password` (retry connects); the console prints
  `saveConfigs: failed to open config.conf for writing` / `write failed
  (written=0)` but `Settings stored in NVS successfully` and the config is
  really persisted; `esp_core_dump_flash: Incorrect size of core dump image` on
  boot is benign.
- Still not exercised: SD-card install; launching apps from the Launcher app
  menu by hand (covered functionally by the Launcher booting `keycmd` right
  after OTA; the deep-sleep → bootscreen → Launcher menu handoff was verified
  2026-12-30).
- Re-run on 2026-12-31 later the same day (device now already running KeyCmd
  v1.0.0 from `keycmd` @0x170000): the OTA install created a **second** slot
  `keycm1` (`app/ota_1`) @0x330000, size 0x1C0000 — `Setting boot`,
  `BLE bonds: keycmd(5) -> keycm1`, `App registry: save label=keycm1
  name=KeyCmd fat= spiffs= appNum=35787186 source=KeyCmd.1.0.0.bin ok=1`,
  `Restarting`; the old `keycmd` slot was left untouched. Flash readback of
  both slots = `dist/keycmd-app.bin` (sha256 `1c593036…1b6aed`). So the
  menu-driven OTA flow does not update an existing `keycmd` slot in place.
  One extra `nav SelPress` was needed after the manifest (`getInfo … bytes=635`)
  to actually start the install (`Display Red Stripe: Installing FW` /
  `HTTP install 1774048 bytes, stream`, ~10 s of log lines to reboot).
- Serial `--mode overwrite` afterwards (`lc_upload.py`, 1,774,048 B, `READY
  1774048`, 55.4 s at default 40 ms pace): wrote into `keycmd`, `BLE bonds:
  keycm1(5) -> keycmd`, `App registry: save label=keycmd name=KeyCmd …
  appNum=7be8cf15 source=KeyCmd ok=1`, `OK flashed, rebooting`; `keycmd`
  readback sha256 = dist; boot log: `[boot] KeyCmd v1.0.0 (default build)`,
  `[llm] config … keylen=39 … sttkeylen=51`, `[wifi] config ssid=<ssid>
  passlen=8 configured=1`, `[ssh] prefs load … passlen=0`,
  `[sshprof] load n=0 active=-1`, `[km] bonding done ok=1`, `[km] ready
  rssi=-63 mtu=247 noRsp=1`, `[wifi] got_ip …`, `[webkbd] listening …`;
  console `U` → `keylen=39 … sttkeylen=51`, `~sshprof` → `n=0 active=-1
  max=8`; regression 18/18.
- Extra slot removed with Launcher console `partition delete keycm1` (`OK
  partition deleted`; app list then shows only `keycmd`): table back to
  `keycmd` 0x170000/0x1C0000 + `<free>` 0x330000/0x4D0000 (4928 KB); KeyCmd
  rebooted (`[boot] KeyCmd v1.0.0 (default build)`) and regression 18/18
  again.
- Uploader flakiness — root cause in the Launcher source: while the bootscreen
  is up `LongPress` is true, so `taskInputHandler()` calls `resetGlobals()`
  every ~10 ms and wipes the `SelPress` that `nav SelPress` sets; the
  bootscreen loop sees the flag only if its `check(SelPress)` polls inside
  that short window. Bench: 5 single presses 500 ms apart all lost, bootscreen
  kept printing and the 5 s auto-boot rebooted into KeyCmd ~20 KB into the
  upload (the partial write had touched `keycmd`, which was not the boot slot
  at that moment). Fixed in `lc_upload.py`: one press at a time, wait for its
  `OK nav SelPress` echo and up to 250 ms for the `Type 'help' for Serial
  commands.` banner, then repeat (4 presses in the passing run). Workaround
  used before the fix: raise `bootTimer` with `settings set <json>` from
  `settings get` (only `"bootTimer"`: 4 → 200, bootscreen holds ≈201 s) and
  send `flash overwrite KeyCmd 1774048` straight from the bootscreen
  (`READY 1774048`, 55.7 s, `OK flashed, rebooting`); `settings set` with the
  saved JSON restored `"bootTimer":4` afterwards (`OK settings loaded`,
  verified with `settings get`).
- Port open order matters: pyserial asserts DTR and RTS on open; writing
  `dtr=False` while RTS is still `True` is a chip-reset pulse on the
  ESP32-S3 USB-Serial/JTAG port (`rst:0x15 USB_UART_CHIP_RESET`) that boots
  the selected app and skips the bootscreen. `lc_upload.py` / `lc_cmd.py` now
  write `rts=False` first, then `dtr=False`; the KeyCmd console probes use
  the same order.

## M5Launcher ecosystem fit — slim images fit the stock slot (2026-12-30)

Goal: install and update KeyCmd through stock M5Launcher on any 3.0/3.1 layout,
including the old 0x1D0000 (1,900,544 B) `keycmd` slot created for the
1,870,811 B image, without editing partition tables.

- Launcher source review (tags `3.0.0` and `3.1.0`, `partition_table_model.cpp`,
  `partition_install_layout.cpp`, `app_registry.cpp`): OTA app slots are
  aligned up to 64 KB (`LAUNCHER_APP_PARTITION_ALIGNMENT = 0x10000`), which is
  where 0x1D0000 came from. A fresh install of the pre-slim images would have
  been given 0x1E0000 (default, 1,914,224 B) / 0x1F0000 (extkbd, 1,984,608 B)
  in the 6.7 MB free region, so fresh installs never needed a custom layout.
  On 3.1.0 both the SD/WUI/OTA update path (`launcherSelectUpdateLayout`) and
  the serial `flash overwrite` path grow an undersized slot: the old slot is
  removed and re-created at the 64 KB-aligned size (with a compaction fallback),
  so even the larger images would upgrade in place. 3.0.0 grows the serial
  overwrite slot too but has no filename-based in-place update (it installs a
  second slot; delete the old one from the app menu).
- Filename matching for "Update this slot" on 3.1.0 (`launcherAppSourceStem`):
  non-version alphanumeric tokens are joined, so `keycmd-app.bin` becomes stem
  `keycmdapp` and does **not** match a slot installed as `KeyCmd` (`keycmd`).
  Release/install the Launcher image as `KeyCmd.bin` or `KeyCmd-<ver>.bin`
  (stem `keycmd`); `dist/keycmd-app.bin` is only a local artifact name.
- Slim build flags in `cardputer-keymod/platformio.ini`:
  `CORE_DEBUG_LEVEL 3→0` drops the Arduino/IDF `log_*` strings (default app
  1,914,224 → 1,844,688 B, -69,536 B); adding `-fno-exceptions` drops the
  precompiled libs' C++ unwind tables (extkbd 1,912,912 → 1,841,232 B,
  -82,064 B; `-fno-stack-protector` made no difference). RAM also dropped
  256 B (98,844 / 130,828 B). Final app images: **default 1,774,048 B**
  (fits the stock slot with 126,496 B spare; fresh-install aligned size
  0x1C0000), **extkbd 1,841,232 B** (59,312 B spare; aligned 0x1D0000).
  KeyCmd's own diagnostics use `Serial.printf` and are unchanged; the sketch
  does not throw/catch and compiled cleanly without exceptions.
- Verified on the bench Cardputer 2026-12-30 (slot already 2 MiB from the
  earlier edit, so the fit was checked by size/alignment arithmetic):
  - default slim app flashed at 0x170000: boot OK, `~mem` heap=69548
    largest=31732 (WiFi up), `~webkbd` running at <bench-ip>, `~sshprof`
    n=1 active=0 os=mac, `~extkbd` hw=0; `tools/keycmd_regress.py --no-reset
    --tls-rounds 2 --tls-host api.siliconflow.cn --tls-port 443` → 14 passed,
    0 failed (TLS handshake ~625 ms, heap flat across rounds).
  - extkbd slim app flashed at 0x170000: `~extkbd` hw=1 pref=0, WiFi up
    heap=39720 max=29684, `~webkbd` listening; regression `--tls-rounds 0` →
    11 passed, 0 failed.
- Not verified on hardware: a fresh stock-3.1.0 install / in-place overwrite
  of the slim images into a 0x1D0000 slot — reaching the Launcher bootscreen
  needs a physical power cycle. The fit is guaranteed by the 64 KB alignment
  arithmetic above; the Launcher's setter paths were read from the 3.1.0
  source only (serial `flash firmware` / `overwrite` counter: earlier
  1,870,811 B image, same slot, verified 2026-12-29).

## M5Launcher — custom single-slot 4 MB build + BLE reconnect fix (verified 2026-12-29)
- **BLE bonded-reconnect fix** (`src/keymod.cpp` / `keymod.h`): on a bonded
  reconnect the KeyMod (peripheral firmware `APP/peripheral.c`) sends a Slave
  Security Request ~400 ms after connect; if the central also calls
  `ble_gap_security_initiate` immediately, the controller finishes encryption
  with the stored LTK but NimBLE never raises `BLE_GAP_EVENT_ENC_CHANGE`, so
  `onAuthenticationComplete` never fires and KeyCmd sat in `Bonding` until its
  15 s timeout (`fail("pairing timeout")`, `reason=0x16`). Fix:
  * wait `KMD_SEC_DELAY = 700 ms` after connect before calling
    `secureConnection()` (let the peripheral initiate first);
  * in `Bonding`, poll `ble_gap_conn_find(_connHandle, &d)` and treat
    `d.sec_state.encrypted` as a successful auth restore when no auth callback
    arrived;
  * log `[km] security timeout` on the timeout path.
  Verified on fresh NVS and across resets: `[km] bonding done ok=1` ~1 s after
  connect, `[km] discovered tx=1 rx=1`, `[km] ready rssi=-57 mtu=247 noRsp=1`,
  WiFi `got_ip <bench-ip> rssi=-32`, heartbeat frames incrementing,
  `txerr=0`, heap ~87 KB free / 36.8 KB largest block.
- **Custom M5Launcher** (`../launcher/`): upstream M5Launcher 2.9.1 bootloader
  keeps the "Press the button to enter the Launcher!" bootscreen on power-on /
  deep-sleep reset and boots the selected app directly on other resets. Our
  patched Launcher app (upstream `d32bf1f`, built as `Launcher dev`) uses
  `custom_8Mb_4mb.csv`: `nvs` 20 KB, `otadata` 8 KB, `app0 app/test` 4 MB at
  `0x10000` (Launcher itself), `coredump` 64 KB at `0x410000`; free
  `0x420000..0x800000`.
  * Hybrid image `launcher_hybrid_4mb.bin` 1,591,504 B, sha256
    `0f5f0af0827ea811ad725113505293013f3917f2bc57996ece9d23efb9b85e9d`
    (bootloader from `Launcher-2.9.1-cardputer.bin` + custom table + patched
    app `firmware.bin` 1,525,968 B), reproducible with
    `launcher/tools/make_hybrid.py`.
  * Launcher patches: `LauncherFlashWriteGuard` in
    `partition_table_model.cpp` (ESP-IDF 6.x `CONFIG_SPI_FLASH_DANGEROUS_WRITE_ABORTS`
    aborts partition-table rewrites at `0x8000` because the region is outside
    the running app; the guard swaps in an `os_func` copy with
    `region_protected = nullptr`); `vTaskDelay(1)` after each serial upload
    ACK in `serial_console.cpp` (task watchdog tripped during a 1.86 MB
    upload); board env pointed at the 4 MB CSV.
  * Installed KeyCmd over the Launcher serial console
    (`flash firmware KeyCmd 1860368`, 2048-byte chunks, per-chunk ACK):
    Launcher created `keycmd` `app/ota_0` at `0x420000`, 1,900,544 B
    (1,856 KB), marked BOOT; free `<free>` at `0x5F0000`, 2,112 KB; `version`
    → `Launcher dev`.
  * Boot verification: power-on bootscreen → 5 s timeout / `SelPress` →
    Launcher menu / auto-boot selected app; Launcher `reboot` or direct boot
    shows `[boot] Turned on because … --> 12` and KeyCmd starts with BLE
    connected + WiFi associated. Launcher serial console works at 115200 with
    DTR/RTS not asserted (`nav SelPress` enters the menu, disarms the timer).
  * Launcher BLE bonds: live `nimble_bond` records are stashed by the Launcher
    in `l_bonds` keyed by app label on `launcherBootAppByLabel`. Installing
    via the serial console keeps the stash in sync; direct `esptool
    write_flash 0x420000` bypasses it. KeyCmd's `kmcomp` NVS settings survive
    the Launcher install (NVS partition unchanged).
- Note: KeyCmd's own serial console (`handleSerialConsole()` key commands)
  did not receive host writes over USB-Serial/JTAG in this session (only
  `[hb]`/log output was seen; DTR/RTS combinations tried); bench operations
  were done via esptool NVS backup/restore instead. Not a Launcher issue — the
  Launcher console receives input fine on the same port.
- Note: the 4 MB Launcher's `app0` slot is Launcher itself; KeyCmd lives in
  the `keycmd` OTA slot. Flashing the standalone 7 MB `firmware.factory.bin`
  at `0x0` overwrites the partition table and removes the Launcher layout.

## External USB keyboard — USB Host mode (`extkbd` build, implemented 2026-12-30, simulation path + host start verified on hardware 2026-12-30; KeyMod OTG enumeration pending)

Reverse the KeyMod direction: plug KeyMod into the Cardputer-Adv USB-C port
through a USB-C OTG adapter (C male → A female for KeyMod Plus, whose target
plug is USB-A) and it enumerates as a standard USB HID boot keyboard to the
ESP32-S3 USB-OTG host. The phone's KeyCmd keyboard (BLE or wired to KeyMod) or
a normal USB keyboard then types into KeyCmd itself: WiFi password, LLM/STT API
keys, SSH host/user/password, Agent task, etc. KeyMod firmware is unchanged.

Build: `pio run -d cardputer-keymod -e m5stack-cardputer-extkbd`
(`-DKEYCMD_EXT_KBD=1`). It is a separate image on purpose: the TinyUSB host
stack costs static RAM 98,844 → 130,828 B (+32.0 kB) and flash 1,769,059 →
1,836,231 B (+67.1 kB; app image 1,841,232 B). With the slim build flags
(2026-12-30, `CORE_DEBUG_LEVEL=0` + `-fno-exceptions`, see the root README)
both app images now fit the stock 1,900,544 B M5Launcher `keycmd` slot:
extkbd with 59,312 B to spare, default (1,774,048 B) with 126,496 B. Before
the slim flags they were 1,984,608 / 1,914,224 B (84,064 / 13,680 B over the
slot), which is why the bench Cardputer's slot was enlarged to 2 MiB earlier
(historical note further below). `lib/usbhost_min/` is an unmodified copy of just the
Arduino USB library's USB Host HID keyboard subset (`USBHostHID.*`,
`USBHostHIDKeyboard.*`, `USBHostHIDKeyboardDecode.*`, `keyboardLayout/en_US`)
and `platformio.ini` sets `lib_ignore = USB`: PlatformIO links every object of
a used library, so the framework USB library alone pulled in all device classes
(Audio/MIDI/MSC/Vendor/NCM/HID) and every host class (~6.7 kB extra). The
default env does not reference `usbhost_min` (its `ExtKbd` stubs are linked) and
shows `ExtKbd n/a (extkbd build)` on the Info tab. (`platformio.ini` also adds
`-I…/libraries/FS/src` so the framework USB library's `USBHostMSC.cpp` finds
`FS.h` when someone links it.)

Toggle: Info tab `h` (NVS `kmcomp/extKbd`, survives reboot).
- OFF → ON: saves the pref, stops the BLE scan and disconnects KeyMod (its
  single central slot has to stay free for the phone's KeyCmd app, which drives
  KeyMod as the Cardputer's USB keyboard), registers the keyboard handler and
  calls `USBHost.begin()` immediately (`[extkbd] on start=1 hw=1 heap=…`),
  switches the menu to the Info tab.
- ON → OFF: saves the pref and calls `ESP.restart()` (host mode cannot hand the
  USB-C port back to the CDC/JTAG console without a reboot).
- Pref ON at boot: the host stack starts at the end of `setup()`
  (`[extkbd] auto-start heap=… max=… hw=1`, `[extkbd] started=1 heap=…`), BLE
  scanning is stopped and the menu is shown with no KeyMod link
  (`localMenu = true`, Info tab); auto-connect and the scan screen are
  suppressed while ExtKbd is active.

Keys: every boot-keyboard character goes through the core US layout table
(Shift / Caps Lock / Num Lock honoured); Enter, Esc, Backspace, Tab, Del,
Space and arrows map to the same `KeysState` fields the Cardputer matrix
keyboard uses — `extkbd.cpp` queue → `extKbdOverlay()` in `main.cpp` →
`handleKeys()` → `newChar()/newChars()/newFlag()/newHidKey()`, one event per two
loop ticks so repeated characters/keys are never mistaken for a held key.
Modifiers: Ctrl/Shift/Alt as on the Cardputer, Right-Alt = Opt (mouse layer /
SSH scroll), GUI (Win/Cmd) = Fn (GUI+Tab toggles the menu ↔ HID passthrough; in
the passthrough screen external keys are dropped so they are never relayed to
KeyMod; with ExtKbd on and no KeyMod link GUI+Tab stays in the menu).
The external keyboard is a full keyboard, exactly like the built-in matrix
keyboard: outside text inputs its characters are the same menu keys (`5` Agent
tab, `s`/`w` selection, Enter to open/edit, `h` ExtKbd toggle on the Info tab —
which reboots the Cardputer, so do not type blindly on the Info tab, `w` web
keyboard page, …). Characters inside a focused text field are appended to that
field (same `activeTextCtx()` contexts as the web keyboard; the web keyboard
itself still drops input while no field has focus).

Limits:
- While host mode runs the USB-C port is a host: the USB-CDC / USB-Serial-JTAG
  console (bench harness, `llm_bridge.py` serial fallback, USB flashing) is
  unavailable and `[hb]` heartbeats are suppressed. Turn ExtKbd off (Info tab
  `h` or `~extkbd off`) to reboot back into console mode.
- RAM: the 32 kB static cost is always present in the extkbd image; starting
  the host stack adds the 8 kB `usbhTuh` worker task stack plus TinyUSB host
  buffers, which is why it starts last. BLE + WiFi + TLS headroom is smaller in
  this image; check `[extkbd] started=1 heap=… max=…`. With WiFi up only
  ~37–39 kB heap is free (~27–30 kB largest block), which is not enough for a
  libssh2 session (~36 kB): `startSsh()` therefore stops WiFi, waits for the
  buffers and retries, and restores WiFi when the session ends (see the
  "Heap fallback" bullet in the SSH section; the phone web keyboard pauses
  while such an SSH session is open and resumes with a new `/w/<token>` once
  it closes).
- Only HID interfaces that enumerate as boot-protocol keyboard are claimed
  (KeyMod's keyboard interface qualifies).
- Install on the bench Cardputer (2026-12-30, MAC `b8:1f:3f:71:fc:a0`): the
  app image at that time (1,970,288 B, later 1,984,608 B with the SSH profile
  feature) was over the stock `keycmd` slot
  (`0x170000`, size `0x1D0000`), so the partition table at `0x8000` was edited
  and rewritten: `keycmd` size `0x1D0000 → 0x200000` (`0x170000..0x370000`,
  MD5 entry at `0xA0` recomputed; the first attempt put the digest over the
  `0xEBEB` magic and boot-looped with `partition 5 invalid magic 0xf56d` —
  the MD5 digest lives in bytes `0xB0..0xBF`). Nothing was lost: `0x340000 ..
  0x3F0000` was erased (all `0xFF`). `dist/keycmd-extkbd-app.bin` was then
  flashed at `0x170000` (esptool hash verified) and the device boots it
  directly (`~extkbd` → `hw=1`). Full 8 MB flash backup before the change:
  `/tmp/cardputer_full_backup.bin` (transient), old/new partition table:
  `/tmp/part_backup.bin`, `/tmp/part_new.bin`.
- Verified on hardware with the bench simulator (`~extkbd sim on`, no USB host,
  serial console alive): `~xreport 08 2B` (GUI+Tab) from the scan screen with
  the BLE link parked (`~km off`) opens the menu on the Info tab showing
  `ExtKbd SIM keys=2`; `~xreport 00 22` (`5`) switches to the Agent tab;
  `s` ×4 + Enter opens `LLM / STT config (NVS)`; Enter on API URL starts the
  edit (`~webkbd` shows `ctx=API URL len=43`); `~xreport 00 04/05`, `02 06`,
  `00 2C`, `00 2D`, `00 2E` typed `abC -=` (`len=49`, screenshot confirms);
  Backspace → 48; Esc cancels (`ctx=-`). `~extkbd on` then saved `pref=1`,
  stopped the BLE scan and started the real host stack: the USB-C serial
  device vanished (expected) while the WiFi web keyboard kept answering at
  `<bench-ip>` (`/s/<token>` → `{"ctx":"","len":0,"q":0,"ch":0}`).
- Still pending: KeyMod over the C→A OTG adapter must enumerate as a boot
  keyboard (`ExtKbd ON kbd=N` on the Info tab) and the phone's KeyCmd app
  must type into KeyCmd through it.

Bench console hooks (serial console stays alive, no USB host needed):
- `~extkbd` → `[extkbd] pref=… started=… mounted=… sim=… hw=… reports=… keys=… queued=… heap=… max=…`
- `~extkbd sim on|off|clear` — enable/disable the external-keyboard input path
  without starting USB Host, or drop queued events.
- `~extkbd on|off` — same as the Info-tab toggle (on starts the real host and
  loses the serial console; off reboots when the host is running).
- `~xreport <mods> [k0 .. k5]` — hex boot report; e.g. `~xreport 02 04` =
  Shift+a → `A`, `~xreport 00 28` = Enter, `~xreport 01 06` = Ctrl+c,
  `~xreport 00` = all released; prints
  `[extkbd] xreport mods=.. k=.. queued=<new events>`.

## WiFi web keyboard — phone browser types into KeyCmd (implemented 2026-12-30, step 1-2 verified on hardware 2026-12-30)

Second way to get passwords, API keys, SSH credentials and long Agent tasks into
KeyCmd without the Cardputer thumb keyboard (the first is the `extkbd` USB Host
mode above; both share the same injection path). KeyCmd runs a tiny HTTP server
on the WiFi station IP it already uses for direct LLM/STT calls; a phone on the
same LAN opens the page and types or pastes into the focused text field.

Use:
1. KeyCmd must be on WiFi: Agent tab (`5`) → `w` selects "WiFi config" → Enter →
   edit SSID / Password (Enter saves the field) → `s` to "Save & connect" → Enter.
   The menu is reachable without a KeyMod link: `Fn+Tab` on the scan screen.
2. Info tab (`3`) → `w` opens the web-keyboard page on the Cardputer screen:
   big `192.168.x.y`, big `/w/<token>` (6 random hex digits, generated per boot
   with `esp_random()`), `port 80 typed N queued Q req R` and the currently
   focused field name (`field: none - open a text field` otherwise). `w` or Esc
   closes it.
3. On the phone (same WiFi) type `http://192.168.x.y/w/<token>`. Page: status
   pill (focused field · chars · queued), single-line input (paste and password
   manager autofill work; `enterkeyhint=send`), **Send** / **Send + Enter**, and
   special keys Esc, Tab, Backspace, Del, ← ↑ ↓ →, Enter. Printable ASCII only:
   `\n` becomes Enter, `\t` Tab, other bytes are dropped and counted in the
   reply (`sent N char(s) (M skipped)`). The status pill polls `/s/<token>`
   every 1.5 s; each response shows the device-side field length (fields have
   their own limits: SSID 32, password 63, LLM/STT fields ≤ 120, Agent task 90).
4. Open the target field on the Cardputer first (same contexts as the ext-Kbd
   guard): WiFi SSID/password edit, API URL / Model / API Key / STT URL / STT
   Model / STT Key edit, Agent task edit, SSH host / port / user / password edit,
   the SSH terminal (`Connected`) and the local echo shell. While nothing is
   focused the server answers `focus a text field on the Cardputer first` and the
   overlay clears its queue, so text can never leak into another field or fire
   menu hotkeys; on the HID passthrough screen web input is never relayed to
   KeyMod.

Endpoints (all need the token as `/w/<tok>`, `/s/<tok>`, `/t/<tok>`, `/k/<tok>`;
wrong token → 403 + close; `/` shows a hint to look at the Cardputer screen):
- `GET /w/<tok>` — the HTML page (embedded in `webkbd.cpp`, 3.8 kB, no external
  assets, `@@TOKEN@@` substituted at send time).
- `GET /s/<tok>` → `{"ctx":"WiFi password","len":12,"q":0,"ch":345}`.
- `POST /t/<tok>` body = text → `{"ok":1,"accepted":N,"dropped":M,"q":Q}`;
  refused (`ok:0`) when no text field is focused; body limit 200 chars.
- `POST /k/<tok>?k=enter|esc|bs|tab|del|up|down|left|right` → same JSON shape.

Implementation:
- `cardputer-keymod/src/webkbd.h/.cpp`: `NetworkServer`/`NetworkClient` on port
  80 (Arduino core `Network` library, already linked for `http.cpp`), up to 3
  keep-alive clients (browser reuses the polling connection; lwIP `TCP_MSL` is
  60 s and only 16 sockets, so one-shot `Connection: close` polling would fill
  the socket table), 1.2 kB rx buffer per client (heap), 12 s idle timeout, 224
  event ring, `char → HID usage` US-layout table. Server starts automatically
  when `WIFI.gotIp()` and stops (closes clients) when the link drops; token and
  counters survive a WiFi reconnect within one boot.
- `main.cpp`: `activeTextCtx()` (shared with `extKbdOverlay()`), `webKbdOverlay()`
  called from `handleKeys()` right after `extKbdOverlay()` — one queued event
  per two loop ticks merged into `cur` (`cur.word` char, `cur.hid` usage,
  `Shift` for shifted characters, Enter/Esc/Backspace/Tab/Del/arrows flags), so
  every field handler and the SSH terminal consume it through the existing
  `newChar()/newChars()/newFlag()` path. `WebKbd::setContextProvider(activeTextCtx)`
  in `setup()`; `WebKbd::loop()` in `loop()` after `WIFI.loop()`.
- Layout: Info tab footer line 2 is now `[:prev ]:next k/j:br h:ext w:web kbd`
  (the `1-5:tabs` hint was dropped — the tab bar already shows the numbers);
  `w` opens the Info "web keyboard" screen (`webKbdView`, closed by `w`/Esc,
  also reset when entering HID passthrough or toggling ExtKbd). (Superseded:
  when the deep-sleep entry was added the footer was re-flowed into three
  lines — see "Back to M5Launcher" below.)
- Cost (default env vs the pre-webkbd build): static RAM 96,924 → 98,092 B
  (+1,168 B: 224-event ring 896 B + server/status), flash 1,840,163 → 1,857,511 B
  (+17.3 kB: page + core `NetworkServer` + `NetworkClient` server-side helpers).
  The `extkbd` env went from 129,100 → 130,284 B static RAM and 1,915,891 →
  1,933,363 B flash; both images in `dist/` include the feature. Final images
  after the `usbhost_min` subset (see the extkbd section): default 98,076 B /
  1,857,411 B, `extkbd` 130,076 B / 1,926,619 B. Heap: ~1.2 kB
  per connected client + lwIP socket buffers; server state is tiny, created only
  while WiFi has an IP.
- Security: link-local plain HTTP (no TLS — the heap cannot take a server
  handshake alongside BLE + WiFi), token = 24 random bits required in every URL,
  and typed data is only delivered into a focused text field.

Limits / verification status (2026-12-30 on the bench Cardputer-Adv, MAC
`b8:1f:3f:71:fc:a0`, default image flashed at `0x170000`):
- Verified: boot connects WiFi (`<bench-ip>`, rssi -34) and the server
  starts by itself — `~webkbd` → `running=1 ip=<bench-ip> port=80
  token=<token> url=http://<bench-ip>/w/<token> … heap=72552 max=31732`;
  from the same LAN `GET /w/<tok>` 200 3,815 B (0.22 s), `GET /s/<tok>` 200
  `{"ctx":"","len":0,"q":0,"ch":0}` (25 ms), wrong token 403, `/w` without
  token 404, `/` 200 hint page. Token changes on every boot.
- Verified without any KeyMod link (`~km off`, `[hb] st=idle`): scan screen →
  `~fn+tab` → menu (Info) → `5` Agent → `s`×4 → Enter → "LLM / STT config
  (NVS)" → Enter on API URL → edit mode, `~webkbd` shows `ctx=API URL len=43`;
  `~webkbd type ABC` → `accepted=3 dropped=0 queued=3`, `~webkbd` → `len=46`;
  Esc cancels and restores `len=43` (screenshot-verified). The phone page itself
  was layout-checked in a 390 px viewport; real-phone typing, password-manager
  autofill and WiFi-password entry (step 3) are still to be tested.
- Only ASCII; non-ASCII paste (CJK etc.) is skipped and reported.
- HTTP requests are handled one at a time in `loop()`; `sendAll()` can block up
  to ~1.5 s only if the phone stops reading a TCP window, normal requests take
  a few ms. WiFi + BLE + TLS still need ~33 kB heap for a TLS session; the
  server's allocations are small (1.2 kB/client) but check `heap=`/`max=` after
  enabling WiFi.

Bench hooks (no phone / no WiFi needed):
- `~webkbd` → `[webkbd] running=… ip=… port=80 token=… url=… ctx=<field|-> len=… queued=… chars=… keys=… req=… rej=… heap=… max=…`
- `~webkbd type <text>` — same path as `POST /t/<token>` (refused unless a text
  field is focused; prints accepted/dropped/queued).
- `~webkbd key enter|esc|bs|tab|del|up|down|left|right` — same as `POST /k`.
- `~webkbd clear` — drop queued events.

## Back to M5Launcher — Info-tab deep-sleep entry (implemented 2026-12-30, verified on hardware 2026-12-30)
M5Launcher 3.1.0 only shows its bootscreen (and the 5 s `Press the button to
enter the Launcher!` window) on a power-on or **deep-sleep reset**
(`[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12`);
a soft reboot from KeyCmd (`reboot`, the ExtKbd `h` toggle) skips it. Since a
deep-sleep wake also identifies as reason 12 to the Launcher bootloader hook,
the app now has an in-firmware way back to the Launcher without unplugging
USB-C.

- UI: `Fn+Tab` → `3` INFO → `z` opens an amber confirm overlay
  (`Sleep -> M5Launcher` / `2 s black, then the Launcher bootscreen appears.` /
  `Enter: sleep   Esc: cancel`, footer `deep sleep 2 s -> wake into Launcher`).
  `Enter` calls `deepSleepToLauncher(KEYCMD_SLEEP_WAKE_MS)`: draws
  `SLEEPING...` plus the two outcome hints, pushes the frame, waits 350 ms,
  sets brightness 0, prints `[sleep] <ms> ms -> deep sleep; wake is a
  deep-sleep reset (M5Launcher bootscreen)` and calls
  `esp_sleep_enable_timer_wakeup(ms * 1000)` + `esp_deep_sleep_start()`.
  `Esc` or any other key cancels back to the Info page. No NVS is written.
  Same code in both builds (`KEYCMD_EXT_KBD` is not involved); a standalone
  build simply reboots back into KeyCmd on wake because there is no Launcher.
- Serial: `~sleep` / `~sleep <ms>` (default `KEYCMD_SLEEP_WAKE_MS` = 2000,
  accepted 200–60000 ms) runs the same function without the confirm overlay.
- Info tab footer (`drawInfoTab()`) is now three lines:
  `s:bonds e:ECM -/=:vol 0:mute` / `p:play [:prev ]:next k/j:br` /
  `h:ext w:web kbd z:sleep->launcher` (the old two-line layout put `p:play`
  at the end of line 1 and `h:ext w:web kbd` at the end of line 2).
- Info confirm overlay keys (`handleLocalMenuKeys()`): `newHidKey(0x28)` (Enter)
  sleeps; `esc` or any `newChars()` cancels. In the Info case `newChar('z')`
  sets `sleepConfirm`. Cost: code size only, RAM unchanged (98,844 B default /
  130,828 B extkbd); images 1,769,059 B / 1,836,231 B flash (apps 1,774,048 B
  / 1,841,232 B).

Verified on hardware (bench Cardputer, M5Launcher 3.1.0, `keycmd` slot 2 MiB
at `0x170000`):
- `~sleep 1500` (default build): pre-sleep log `[sleep] 1500 ms -> deep sleep;
  wake is a deep-sleep reset (M5Launcher bootscreen)`; USB-CDC disappears and
  re-enumerates on wake; Launcher bootscreen first banner at **1.06 s**, 12 ×
  `Press the button to enter the Launcher!` lines, auto-boot back to KeyCmd at
  **6.5 s** with `[boot] Turned on because (1= POWERON_RESET or
  5==ESP_RST_DEEPSLEEP) --> 12` and `[boot] KeyCmd v1.0.0 (default build)`,
  then `[km] bonding done ok=1`.
- Launcher `partitions` while in the bootscreen/menu: `keycmd type=app
  subtype=ota_0 offset=0x170000 size=0x200000 (2Mb) <-- BOOT`, `<free>
  offset=0x370000 size=0x490000 (4672Kb)`.
- Entering the Launcher menu over serial: `nav SelPress` only sets the
  `SelPress` flag. While the bootscreen is up `LongPress` is true, so
  `taskInputHandler()` runs `resetGlobals()` every ~10 ms and wipes the flag
  unless the bootscreen loop's `check(SelPress)` polls inside that window
  (corrected 2026-12-31 from the Launcher source; an earlier note here said
  "clears every ~75 ms"). A single press can therefore be lost, and the 5 s
  timeout then auto-boots KeyCmd. Robust pattern: one press at a time, wait
  for its `OK nav SelPress` echo and up to 250 ms for `Type 'help' for Serial
  commands.`, then repeat (implemented in `lc_upload.py`; 4 presses needed on
  the bench). Once the menu is open it stays (`Backing: Folder    = /`,
  `PreFolder = /`, `SDCARD mounted successfully`) and does not auto-boot at
  the 5 s mark. (Physical Enter/G0 goes through the same `SelPress` flag via
  `check(SelPress)`; not finger-pressed in this run.)
- UI path: `~fn+tab` `~3` `~z` → confirm overlay screenshot; `~esc` cancels
  back to the Info page (3-line footer visible); `~z` `~enter` → device
  sleeps, port re-enumerates, boot banners for Launcher then KeyCmd, back to
  `HID PASSTHROUGH`.
- extkbd build: Info page shows `ExtKbd OFF h:toggle USB host` + the 3-line
  footer; `~sleep 1500` → same timings (`bootscreen 1.06 s`, `keycmd_boot
  6.5 s`) and `[boot] KeyCmd v1.0.0 (extkbd build)`.
- Regression after the change: `tools/keycmd_regress.py --no-reset
  --tls-rounds 2` on the default build → 14 passed, 0 warnings, 0 failed
  (TLS #1 522 ms, #2 568 ms, heap stability spread 0 B); extkbd build
  `--no-reset --tls-rounds 0` → 11 passed, 0 failed.

## Serial bench console (Cardputer USB-C, 115200)
`i` info/bonds/ECM · `a` tap 'a' · `f` tap F20 · `v/d` vol± · `p` play/pause ·
`m` mouse +60 px · `b` run built-in `hello` · `c` connect to the unnamed FFF0
device · `N` connect to the named FFF0 device (fw v6 board) · `R`
disconnect+rescan · `e` ECM IP + link · `n` NET_PING x2 · `t` open tunnel
`192.168.20.2:22` · `x` close tunnel · `q` dump tunnel state · `h` SSH connect
from UI state · `o` offline terminal · `y` offline echo/backspace self-test ·
`j` SSH state · `H <host> <port> <user> [pass]` set SSH target prefs · `=` type
one line into the live SSH session · `S` dump SD status + macro list · `D` remount SD card ·
`L <url> <model> <key>` write LLM config to NVS (bench; whole line at once) · `P` dump SSH form prefs · `V` write test
prefs to NVS · `Q` reset prefs to defaults · `k` terminal colour test (SGR
attr dump) · `l` scrollback self-test (40 lines + scroll/snap) · `M` toggle
Opt mode (same as `Fn+Opt`; `j` reports `optmode=scroll|remote`) ·
`A` plan `llm mock ok` via LLM · `G` plan `llm demo` via LLM ·
`E` plan `ssh connectivity check` (mock adds an ssh step) · `B` approve plan ·
`g` dump Agent state (phase/src/msg/summary/steps) ·
`U` dump LLM/STT config (url/model/key/stt/mode/plans/bridge) ·
`W` write test bridge config to NVS · `Y` reset LLM/STT config to mock defaults ·
`Z <stturl|-> <sttmodel> <sttkey|->` write STT config to NVS (bench; `-` clears) ·
`~forget` erase the stored Cardputer↔KeyMod BLE bonds (bench, also `~shot`,
`~g0`, `~imu`, `~gyro <gx> <gy> <gz>`, `~gyro off|sens|inv`, `~mem`,
`~wifi …` / `~stturl <url>` as listed in the WiFi section, `~extkbd`, `~xreport`,
`~webkbd`, `~webkbd type <text>`, `~webkbd key <name>`, `~webkbd clear`,
`~sshprof`, `~sshprof add <host> <port> <user> <pass|-> [os]`, `~sshprof sel
<i>`, `~sshprof del <i>`, `~sshprof os <i> <linux|win|mac|bsd|other>`,
`~sshprof clear` (profile store; `~sshprof` dumps `n/active/max/view/sel/os`
plus one line per profile with `passlen` and `*` on the active one),
`~sleep [ms]` (deep sleep then timer wake, default 2000 ms, range
200–60000; same as Info `z` → Enter, no confirm overlay — see "Back to
M5Launcher"), `~km off|on` (drop the KeyMod BLE link and suspend auto-connect / resume scan —
simulates "no KeyMod" for the no-link menu and web-keyboard tests), `~<key>`).

## Verified on the bench (2026-12-25 → 2026-12-29)
- Boot → scan finds KeyMod `<keymod-mac-1>` (-58 dBm, attached to the Mac as USB
  "Openterface Target") and a farther `<keymod-mac-2>` (-75 dBm).
- Pair/bond `auth complete ok=1`, GATT `tx=1 rx=1`, MTU 60, write-no-response.
- HID to the Mac via the near KeyMod: keyboard macro typed `Hello from KeyMod
  KeyCmd!` + Enter into TextEdit; relative mouse moved the cursor
  x 877 → 1033.95; media vol+ 11 → 13.
- 2026-12-26 final build: heap ~170 KB at boot, KeyMod ready rssi -59..-57
  mtu 60; libssh2/macro self-tests ok; offline echo self-test ok; Agent mock
  plan 3 steps ok.
- 2026-12-26 12:06-12:11 final: Flash 1,140,823 B (87.0%), RAM 57,148 B
  (17.4%); dist binary 1,176,480 B sha256
  `388f56f5a608ce2297c1b2a9a209a8f4141f397bbf81960de129eec65bbd011f`.
  Real BLE-Eth SSH E2E passed (see P1 section); tunnel raw probe `t` still
  returns the OpenSSH banner.
- 2026-12-26 P2 + SD probes: LLM mock plan -> approve -> 3/3 OK -> summary;
  bridge HTTP plan -> approve -> 3/3 OK -> summary (fake OpenAI stub saw
  Bearer/model); HTTP 401 -> local fallback; LLM config NVS round-trip across
  reset; SD `S` `sd=0 files=2`, `D` remount `GO_IDLE_STATE failed` (no card);
  named KeyMod `<keymod-mac-2>` picked with `N`: auth ok, bond ok, rssi -73,
  `A2 00 00`, `E3 len=1 E5`, `A3 len=1 00`, tunnel connect fails + link lost ->
  also lacks BLE-Eth (firmware v6 board), so real SSH remains blocked.

- 2026-12-28: display fix — M5GFX Cardputer-Adv panel spec is 135x240 with
  `rotation_offset=1`, so `setRotation(1)` produced a portrait 135x240 frame
  while the UI draws at 240x135. Firmware now picks rotation 0 (or 2 if needed)
  so `D.width()xheight()` is `240x135`; boot log prints
  `[fb] display 240x135 rot=0`. HID passthrough footer shortened to fit 240 px.
- 2026-12-28: libssh2 reconnect fix — `_LIBSSH2_SESSION` was 80,736 B because
  `transportpacket` embedded two 35 KB buffers and an 8 KB banner; the struct
  is now 3,064 B with `buf`/`outbuf` allocated/freed separately in
  `session_init_ex()` / `session_free()`. Reconnect after a closed session now
  works (heap ~136 KB, max block ~75 KB).
- 2026-12-28: real sshd + real LLM Agent E2E on device — real
  OpenSSH sshd via host relay `tools/tcp_relay.py 2223 <sshd-host> 22`
  (relay upstream socket must use `settimeout(None)`, otherwise idle sessions
  drop after 5 s). Real external LLM gateway `http://<gateway-host>/v1/chat/completions`
  (`deepseek`): plan 3 steps -> approve -> SSH steps create files on
  Fedora + HID step -> `Summary: 3/3 OK`, second LLM call writes the summary.
  UI walkthrough with injected key events covered form validation, password
  masking, offline echo, live terminal scrollback, `Opt` mode toast, exit
  overlay, auth failure, Info query feedback, Agent config required-field
  errors, and the Agent error path.
- 2026-12-28: differential frame refresh (no more full-screen repaint every
  120 ms; superseded 2026-12-29 by the 4bpp palette canvas below, which drops
  the 32.4 kB shadow buffer) — every frame is rendered into the persistent 8-bit RGB332 back
  buffer (`gShotCanvas`, 32.4 kB) and diffed against a 32.4 kB shadow copy of
  the last frame sent to the panel (`gShadow`, static BSS, no heap cost).
  Only dirty 8x8 tiles are pushed: dirty tiles per tile row are merged into one
  clipped `pushSprite` region; a change covering >=55% of tiles (tab switch)
  falls back to a single full-frame push; if nothing changed the panel is not
  touched at all. Boot log: `[fb] back buffer 8bit 32400 bytes, shadow 32400
  bytes`; heartbeat now ends with `push=<px>/<rects> f=<frames> tot=<px>`.
  Measured on device: idle HID passthrough `push=0/0` (0 px vs 32,400 px every
  120 ms before, only rare ~128 px status ticks), tab switch `push=32400/1`,
  macro selection move `~7,936 px` in 3 partial frames, HID key press
  `~384 px`, terminal cursor blink `128 px` (5 frames / 640 px per 2 s) with
  stable heap 104,804 B over a 10 s soak. `~shot` now dumps the same back
  buffer that drives the panel (identical canvas screenshots).
- 2026-12-28: mouse-move chord changed to `Fn+Ctrl+arrows` (user request: the
  old `Opt+Fn+arrows` move chord was hard to press together because arrows sit
  on the Cardputer Fn layer). `handleHidPassthrough` now enters the mouse
  layer on `cur.opt || (cur.fn && cur.ctrl)`; clicks (`z/x/c`) and wheel
  (`w/s`) remain on `Opt`, and the old `Opt+Fn+arrows` chord still works.
  HID help text and MOUSE LAYER screen updated. Bench injection verified with
  serial logs `[hid] mouse layer on (fn+ctrl)` / `off` for `fn+ctrl+up`,
  `fn+ctrl+right`, `fn+ctrl+down` (screen showed `TX mouse`), `fn+ctrl` alone;
  `fn+up` and `ctrl+c` stay normal keyboard reports (no mouse layer), while
  `opt+z` still enters the mouse layer as `(opt)`.
- 2026-12-28: gyroscope relative mouse move added (Cardputer-Adv BMI270 via
  `M5.Imu.getGyro`). Active only while the mouse layer is held (`Opt` or
  `Fn+Ctrl`); yaw `gz` drives X, pitch `gx` drives Y, roll `gy` ignored;
  2.5 °/s deadzone with soft subtraction, 14 px/° default (NVS `gSens`),
  inverted-axis flags `gInvX`/`gInvY`, 20 ms emit cadence matching arrow moves,
  sub-pixel residue carried across frames, first 120 ms after entering the
  layer ignored, ±110 px clamp per report. Boot log `[imu] enabled=1 type=6
  gyro-sens=14.0 invx=0 invy=0` (type 6 = BMI270). Bench: added `~imu` probe
  and `~gyro` tuning (`~gyro <gx> <gy> <gz>` injects rates, `off`, `sens N`,
  `inv x|y`), plus `~<spec>*<ms>` hold syntax (`~fn+ctrl*1500`). Results with
  injected rates (1.5 s hold, 14 px/°): yaw +100 °/s -> `moved=(-1861,0)` in
  60 reports (~1.38 s × 97.5 °/s × 14), yaw -100 -> `(+1852,0)`, pitch
  gx+50 -> `(0,+906)` (down), gx-50 -> `(0,-904)` (up), roll 80 °/s -> 0,
  yaw 2 °/s (inside deadzone) -> 0; arrows still move (`fn+ctrl+right*500`
  -> +220 px). `~gyro sens 20` gave 31 reports / -1320 px for a 0.8 s yaw
  +100 hold; inv flags flipped the sign as expected; NVS round-trip verified
  across reboot (sens 18/invx 1 restored, then back to 14/0). Real IMU path
  (inject off) read live BMI270 gyro/accel while the unit was moved and
  produced matching relative deltas; at rest gyro is within ±0.5 °/s and the
  pointer does not drift. Idle heap steady at 102,368 B.
- 2026-12-28: gyro horizontal axis fixed. User feedback: left/right movement
  was not smooth because X was driven by `gz` (twist around the screen normal)
  instead of the landscape screen's vertical axis. Now `rx = -gy` (turning the
  device right, negative gy -> pointer right), `ry = +gx`, `gz` ignored; added
  a 25 ms exponential low-pass on pointer velocity (`gyroSmoothTau`) to remove
  hand jitter between 20 ms reports. Re-verified with injected rates: gy +100
  °/s 1.5 s -> `moved=(-1695,0)` in 56 reports, gy -100 -> `(+1883,0)`, gz +100
  -> `(0,0)`, gx +50 -> `(0,+916)`, 0.3 s tap -> `(-230,0)` (smoothed ramp),
  diagonal gx+50/gy-100 -> `(+918,+447)`,   real IMU at rest -> no drift.
- 2026-12-28: G0 side button (BtnA / GPIO0) toggles a latched mouse mode:
  press once to enter mouse layer (tilt + `z/x/c` clicks + `w/s` wheel, no
  chord needed), press again to exit; cleared on Fn+Tab menu switch and on BLE
  link loss. Fn+Ctrl/Opt momentary mouse layer kept as before. On-screen hints
  updated (`G0: mouse mode` on HID page, `G0 : exit mouse mode` + `tilt device
  : gyro move` in mouse layer). Bench hook `~g0` simulates a G0 press; verified
  toggle on/off logs, gyro moved=(-2753,0) in 90 reports while latched,
  click `z` -> `buttons L:1`, toggle off -> moved unchanged (0), typing works
  again, `fn+ctrl` hold still moves (+918 px), Fn+Tab clears the latch.
- 2026-12-28: mouse-mode clicks moved to Ctrl/Opt (user request): in the
  G0-latched mouse mode `Ctrl` = left click and `Opt` = right click, with
  `z/x/c` kept as fallback and `Fn+Ctrl` (movement chord) not clicking.
  Verified via injected keys + `MOUSE LAYER` screenshots: `~ctrl*` ->
  `buttons L:1 R:0 M:0`, `~opt*` -> `L:0 R:1 M:0`, `~fn+ctrl*` -> `L:0 R:0 M:0`,
  `~z*` still `L:1`; momentary `~opt*` layer shows `L:0 R:0 M:0` (activator,
  not a click); after exiting, typing resumes. On-screen hints updated
  (`G0 mode: Ctrl=L Opt=R click` on HID page, `Ctrl:L Opt:R | z/x/c | w/s` in
  mouse layer).
- 2026-12-28: tilt direction reversed (user request): default gyro signs flipped
  so positive `gy` -> pointer right and positive `gx` -> pointer up; per-axis
  `~gyro inv x` / `inv y` still toggle relative to this default. Verified with
  injected rates: gy +100 °/s 1.5 s -> `moved=(+1538,0)` (right), gy -100 ->
  `(-1880,0)` (left), gx +50 -> `(0,-916)` (up), gx -50 -> `(0,+917)` (down);
  device NVS `invx=0 invy=0`, real IMU at rest still no drift.
- 2026-12-28: vertical tilt flipped back (user: "flip the up/down tilt direction, keep left/right as is"):
  horizontal kept reversed (positive `gy` -> pointer right), vertical restored
  to positive `gx` -> pointer down. Verified with injected rates: gy +100 °/s
  1.5 s -> `(+1272,0)` (right), gy -100 -> `(-1856,0)` (left), gx +50 ->
  `(0,+903)` (down), gx -50 -> `(0,-917)` (up).
- 2026-12-28: G0 double-click = absolute mouse centre (user request): 320 ms
  single/double window; single click still toggles mouse mode after the window,
  double click calls `KM.sendMouseAbs(0, 2048, 2048, 0)` (CH9329 `0x04`,
  payload `[0x02, buttons, xL, xH, yL, yH, wheel, 0x00]`; KeyMod
  `Mouse_HandleAbsoluteData` maps 0..4095 -> HID 0..32767) and never changes the
  latch. Hints updated (`G0: mouse mode | 2xG0: centre` on HID page,
  `G0: exit | 2xG0: centre` in mouse layer). Flashed `ab6b5a15…` on hardware
  and verified via bench `~g0`: single -> `mouse mode on/off (g0)` with
  `mouse layer on/off`; double while OFF -> `[hid] g0 double: abs centre ok`
  and mode stays OFF; double while ON -> `abs centre ok` and mode stays ON;
  two singles 550 ms apart -> on then off; heap 103,768 B stable, txerr flat.
  **End-to-end pointer jump does not work on the current bench — root cause
  found (2026-12-28 15:40, after user reported the double-click failed):** raw
  BLE notifications (`4` on the bench console) show KeyMod
  `<keymod-mac-1>` answers every HID frame with `57 AB 00 D0 00 D2`
  (BLE-Eth generic "unknown command"), including keyboard `0x02`
  (2 replies per key press), relative mouse `0x05` (one per gyro report, 27
  for 37 reports) and absolute mouse `0x04` (1 reply). So this KeyMod unit's
  firmware has no CH9329-over-BLE HID routing at all — even plain typing does
  not reach the host, and the double-click abs-centre feature is not the
  cause. Consistent with an older firmware: INFO features `0x0F` (current
  source replies `0x1F` incl. ICMP ping), work-mode `0x30` answers `err`
  (`wm: unsupported`), and only BLE-Eth INFO/PING/tunnel work. HID passthrough
  and abs-centre need a KeyMod firmware that routes CH9329 cmds from FFF2 to
  the HID handler (a KeyMod firmware build that includes
  `Peripheral_IsCh9329CommandByte`).
  Also noted: the Cardputer's USB-Serial/JTAG CDC twice stopped enumerating on
  the Mac for ~1 min and came back by itself (firmware kept running, uptime
  continuous, BLE link stayed `ready`).
- 2026-12-28 16:30: KeyMod `<keymod-mac-1>` reflashed in ISP mode with the
  newest KeyMod firmware build (271,560 B,
  sha256 `e485a6fbbca5817bb5e8947a599a4bc2f50fd5bd95c519d4a3e39ea7e1b3d3f5`;
  CH32 UID `<keymod-uid>`, `wchisp flash` verify OK). After reset it
  enumerated as `Openterface Target` `1a86:fe00` and was still in stored USB
  mode 4 (ECM); read via macOS HID feature report `0x30` (`/tmp/kmhid/kmhid
  read` → `30 00 08 04 04 01 00 00 fe 01…`), switched to CDC-NCM with
  `write 8` + `reboot` → `30 00 08 08 08 01 …` (compiled/active/stored = 8).
  macOS then shows IF0–3 HID (kbd, rel mouse, abs mouse, vendor), IF4/5
  `AppleUSBNCMControl`/`AppleUSBNCMData`, `en20 = 192.168.20.2/24`,
  `ping 192.168.20.5` 2/2. Over BLE the new firmware reports `fw=6 board=3
  usb=1`, INFO features `0x1F`, `ver=3`, and no `D0` replies appear any more.
- Cardputer↔KeyMod pairing after the reflash: the new KeyMod firmware uses
  bonded Display-Only+MITM pairing with default PIN 666666 (`ble_pair_config.h`),
  so the old stored PIN 000000 failed (`confirm value mismatch`, SMP 0x04,
  disconnect 0x16). Added bench hook `~forget` (calls `KM.forgetAllBonds()` /
  `BLE.getSecurity().deleteAllBonds()`, flashed in `316d630f…`); after a
  hardware reset pairing retried with PIN 666666 and reached `[probe] dev=… 
  st=ready fw=6 board=3 usb=1`.
- End-to-end HID now works on the Mac with the new KeyMod firmware: with mouse
  mode ON, `~gyro 0 100 0` for 1.5 s moved the macOS cursor from 12,662 to
  1799,662 (relative mouse `0x05`), and with mouse mode OFF typing `~h ~i
  ~enter` into a focus test window produced `hi` (keyboard `0x02`). While
  mouse mode (G0) is ON the Cardputer intentionally consumes letter keys for
  mouse clicks/wheel, so typing only works with mouse mode OFF.
- Absolute mouse centre on macOS: double-click G0 still logs `[hid] g0 double:
  abs centre ok` and KeyMod queues the 6-byte report on EP3, but the macOS
  cursor does not jump (stays at its position; only a ~3 px relative drift was
  observed). KeyMod's `AbsMouseRepDesc` is Generic Desktop Mouse with absolute
  X/Y, which its own descriptor comment lists as working on Windows/iOS only;
  macOS HID does not move the pointer from absolute mouse reports, so the
  double-click-centre feature cannot move the cursor on a macOS host (it
  remains valid for Windows/Linux hosts).
- 2026-12-28 16:40: fixed `libssh2 session alloc failed` on SSH connect. The
  reconnect refactor allocated two 35 KB packet buffers per session (plus the
  3,064 B session), i.e. ~73 KB contiguous, but with the runtime heap at
  `free=103,404 maxblock=61,428` the second 35 KB allocation failed. Lowered
  `MAX_SSH_PACKET_LEN` to 16,384 (both `buf`/`outbuf` are now 16 KB) and the
  channel-open call advertises an 8 KB max packet (`libssh2_channel_open_ex(…,
  LIBSSH2_CHANNEL_WINDOW_DEFAULT, 8192, NULL, 0)`) so OpenSSH splits channel
  data accordingly. Added serial log `[ssh] session_init ok|failed: free=…
  maxblock=…`. Flashed `77de0612…` and verified via UI key injection on the SSH
  tab (Host 192.168.20.2:22, user <user>, stored password preserved):
  log `session_init ok: free=103404 maxblock=61428` → `handshake ok` →
  `authenticated user=<user>` → `shell open` → `state=Connected`; typed
  `echo ok-hello` over serial and the terminal showed `ok-hello`, rx=2476
  tx=24. Note: after reflashing the Cardputer, an existing bond record can go
  stale (connect stalls 15 s then `disconnected reason=0x16`); `~forget` + a
  hardware reset re-pairs cleanly with the stored PIN 666666.
- 2026-12-28 16:50: Agent raw LLM reply viewer (user request: "when I use the Agent, can it
  show the LLM reply?"): `v` on Plan / Running / Done / Error opens a full-screen
  wrapped view of the last LLM reply (`[plan]` raw JSON plan content,
  `[summary]` raw summary content, `[llm error]` last error message in red),
  `w/s` scroll, Fn+` (Esc) / `v` / `Enter` back, footer line-range indicator.
  `LlmClient` now stores `lastPlanRaw` / `lastSummaryRaw`, logs
  `[llm] raw plan|summary (N bytes): …`, and `plan()` clears the previous raw
  summary so errors do not show stale text. Bench `g` also prints
  `[agent] raw plan=… summary=… err='…'`. Flashed `d1c5b97b…` and verified on
  device against the real gateway (`deepseek`): plan reply
  `[{"action":"ping"}]` shown under `[plan]`; after execution the viewer showed
  `[summary]` `Task 'llm mock ok' succeeded: 1/1 OK, NET_PING 192.168.20.2 OK.`;
  a simulated HTTP 401 from the bench bridge showed only `[llm error] HTTP 401:
  bench simulated auth failure` with source `local fallback` (no stale summary).
  Screenshots of Plan, raw plan, Done, raw plan+summary and error views checked.
- 2026-12-28 16:55: More elegant plans (user request: "the plan returns
  [{"action":"ping"}] — can it be made more elegant?"): the planner prompt now asks for
  `{"title":"<short ASCII title>","steps":[...]}`; the parser accepts that
  object, the legacy bare array and a single step object. Plan view shows the
  title on its bottom line (`title='…'` in serial logs and bench `g`), and the
  `v` viewer renders `[plan] <title>` + numbered step labels before
  `[plan json]` with the raw reply. Flashed `e4f5bb5e…` and verified on device:
  real gateway (`deepseek`) returned
  `{"title":"LLM mock ok verification","steps":[{"action":"run","name":"hello"},
  {"action":"type","text":"llm mock ok"}]}` (117 B), Plan screen showed
  `LLM mock ok verification` and the viewer showed `[plan] LLM mock ok
  verification` / `1. Macro: hello` / `2. HID type: llm mock ok` / `[plan json]`
  + wrapped JSON; a fake bridge reply `[{"action":"ping"}]` (legacy array)
  still parsed, showed `source: …` instead of a title, and rendered
  `[plan]` / `1. NET_PING 192.168.20.2` / `[plan json]` / `[{"action":"ping"}]`.
- 2026-12-28 17:05: Live token streaming while planning (user request:
  "while planning, can the returned tokens be shown live?"): bridge protocol gained
  `<<LLMTOK <id> <b64(delta)>>` lines (upstream SSE `stream: true`, aggregated
  `<<LLMRESP` unchanged); firmware adds `AgentPhase::Planning` and a live
  wrapped tail-follow view; `tools/llm_bridge.py` and `tools/cardputer_bench.py`
  both stream upstream SSE (aggregated synthetic completion returned as before;
  non-SSE endpoints fall back to a buffered reply). Flashed `9d6c97fc…` and
  verified on device against the real gateway `deepseek`:
  `[llm] first token after 830 ms`, `[llm] stream: 39 chunk(s), 128 bytes`,
  `[agent] stream draw #1..#3` (2 → 27 → 60 bytes) then Plan page
  `Mock LLM OK check` with 3 steps; a slow simulated stream (4-byte chunks
  every 120 ms) produced 13 progressive draws (4 → 51 bytes) and a ping-only
  plan that ran (`1/1 OK`) with its summary also streamed (9 chunks, 59 B);
  a legacy non-streaming reply (`[{"action":"ping"}]` with no `<<LLMTOK`)
  parsed normally with `0 token chunk(s)`. Streaming layouts (waiting / live /
  wrapped JSON / cursor) were screenshot-checked via a temporary preview hook
  that was removed before the final build.
- 2026-12-28 17:20: Render plan JSON instead of showing raw JSON (user
  request: "render the JSON content, don't show raw JSON"): `v` viewer drops the
  `[plan json]` dump and shows rendered `[plan] <title>` + step lines
  (`1. type  "…"`, `2. macro …`, `3. ssh   …`, `4. ping  192.168.20.2`);
  the live planning view renders the streaming JSON the same way (partial
  title/strings/objects appear as soon as decodable, cursor on last line)
  instead of tailing raw tokens. Implemented with tolerant readers
  (`jsonReadStrTol`, `jsonKeyStrTol`, `planStepLines`,
  `planJsonRenderLines`) in `src/main.cpp`; legacy arrays render `[plan]` +
  steps, non-JSON prose falls back to plain text, malformed JSON still shows
  `[llm error]`. Flashed `11d3163d…` (1,205,552 B, RAM 90,748 B / 27.7%,
  Flash 1,168,495 B / 89.1%). Verified on device: fake slow stream (5-byte
  chunks × 36) → 36 progressive draws, Plan page `Wi-Fi reconnect check`,
  `v` view `[plan] Wi-Fi reconnect check` / `1. type "echo hello from
  cardputer"` / `2. macro hello` / `3. ssh uname -a` / `4. ping
  192.168.20.2` (no raw JSON); live partial snapshots via temporary preview
  hook (removed before final build) showed `[plan] Wi-Fi rec` → `[plan]
  Wi-Fi reconnect check` + `1. type "echo hel"` → `… 2. macro hel_`;
  legacy array view `[plan]` / `1. ping 192.168.20.2` / `2. ssh uptime -p`;
  prose reply view `[plan] Sorry, I cannot turn that into a plan.` +
  `[llm error] Plan is not a JSON array`; real gateway
  `deepseek` streamed 26 chunks / 81 B (3 draws) →
  `{"title":"LLM Mock OK","steps":[{"action":"type","text":"ok"},
  {"action":"ping"}]}` rendered as `[plan] LLM Mock OK` / `1. type "ok"` /
  `2. ping 192.168.20.2`.
- 2026-12-28 17:35: App renamed to **KeyCmd** (`KeyMod` now refers only to the
  hardware device): local BLE device name `KeyCmd` (was `KeyMod-Cardputer`),
  built-in `hello` macro text `Hello from KeyCmd!`, source/doc headers. The
  NVS namespace stays `kmcomp` so existing bonds and saved settings survive.
  The planner prompt also names KeyCmd. Flashed `49bce571…` (1,205,568 B,
  RAM 90,748 B / 27.7%, Flash 1,168,511 B / 89.2%); device re-paired after
  `~forget` + reset and booted normally, and a real-gateway `A` plan streamed
  and rendered (`LLM mock ok check`, 3 steps).
- 2026-12-28 17:45: SSH default host fixed to `192.168.20.2` (user request:
  "the default network host should be 192.168.20.2, 11.2 is not needed"); the ECM-info auto-follow of
  the old host-side address (`st.ecm + 12`) was removed, the compile-time
  default and serial `Q` restore value are both `192.168.20.2`, and
  `sshLoadPrefs()` migrates saved default / legacy host values to
  `192.168.20.2` (`touched=0`). Flashed `15898a34…` (1,205,488 B, RAM
  90,748 B / 27.7%, Flash 1,168,439 B / 89.1%). Verified on device: boot log
  `[ssh] prefs load host=192.168.20.2 port=22 user=root passlen=0 touched=0`,
  SSH tab shows `Host:192.168.20.2` / `Connect 192.168.20.2:22`; serial
  `H 192.168.11.2 22 root` saved the legacy host, then after reset the log
  showed `prefs load host=192.168.20.2 ... touched=0` (migration works).
- 2026-12-28 18:00: Voice-to-text Agent input (user request: "can you add the
  voice to txt api, so that user can use the cardputer mic to talk to the
  agent?"): see the Voice input (STT) notes in P2. Firmware adds
  `AgentPhase::Recording` / `Transcribing`, mic capture via M5Unified
  (`src/voice.cpp/h`), and the `<<STTBEGIN/STTAUD/STTEND/STTRESP` serial
  protocol; the host bridge turns it into a WAV multipart POST to
  `/audio/transcriptions` and the transcript auto-plans. Flashed `96780da4…`
  (1,235,904 B, RAM 92,844 B / 28.3%, Flash 1,198,195 B / 91.4%). Verified
  on device with bench fake STT: `~m` → `[voice] mic ready rate=16000
  block=320 ms=12000`, `[voice] start id=1 …`, stop after 1.86 s →
  `[voice] stop samples=29760 bytes=59520 dur=1860ms`, bench
  `[bench] stt 1 1.86s 59520 bytes peak=1248 rms=191` (real mic signal
  recorded to WAV), transcript filled Task and the real gateway streamed a
  plan (`Ping network then run hello macro`, steps NET_PING + Macro hello);
  cancel path `[voice] cancel samples=13120 bytes=26240` returns to Input;
  12 s auto-stop produced 384,000 bytes and a 4-step plan; screenshots of
  Input / Recording / Plan views checked; heap after voice `[hb] heap=100004
  max=55284`, no session alloc regression. Bridge unit tests (pty + fake HTTP
  STT server) verified WAV header, multipart fields, derived URL, Bearer
  auth, mock transcript, cancel and HTTP 404 error path, plus
  `--stt-url/--stt-model/--stt-key` overrides. Real gateway limitation: the
  bench gateway has only chat/image models and returns 404 `model_not_found`
  for whisper-1/whisper-large-v3/gpt-4o-mini-transcribe, so real STT needs an
  audio-capable endpoint configured via `--stt-url/--stt-model/--stt-key`.
- 2026-12-28 18:55: STT config on the device (user request: "add STT settings to the
  LLM config page"): `Agent -> LLM config` now has API URL / Model / API Key /
  STT URL / STT Model / STT Key + Save & back, stored in NVS
  (`kmcomp/sttUrl`, `sttModel`, `sttKey`; defaults empty / `whisper-1` /
  empty). Layout compressed to fit 240x135 below the tab bar (title y=35,
  rows y=46..91 pitch 9, Save y=101, inline error y=112, value column x=78
  max 27 chars, masked keys, `(auto)` / `(use API Key)` placeholders, `STT
  Model required` validation, `Fn+`` restore). Voice sessions now send
  `<<STTBEGIN <id> <b64(url)> <b64(key)> <rate> <b64(model)>>`; empty STT URL
  derives from the chat URL, empty STT key reuses the chat key. Bridge
  `derive_stt_url` is idempotent, accepts the 4-field legacy begin line,
  uses device-sent url/key/model with CLI `--stt-url/--stt-model/--stt-key`
  as overrides, and reports empty speech as `empty transcript (no speech
  detected)`. `tools/cardputer_bench.py` parses the 5-field begin and has
  `stt_live` for real-STT bench runs; serial `Z` writes STT config; `U`
  dumps STT fields. Flashed `2e30e375…` (1,238,224 B, RAM 92,892 B / 28.3%,
  Flash 1,200,479 B / 91.6%). Verified on device: UI edit of all three STT
  fields via injected keys → `[llm] saved … stturl=https://api.siliconflow.cn/v1/audio/transcriptions
  sttmodel=FunAudioLLM/SenseVoiceSmall sttkeylen=51`; NVS reload after reset
  logged the same; clearing STT Model showed `STT Model required` and
  `Fn+`` restored it; bridge unit tests covered 5-field/legacy begin,
  derivation idempotency, empty URL/key/model fallbacks and CLI overrides;
  real SiliconFlow SenseVoiceSmall STT E2E on device with `stt_live`:
  `[bench] stt 3 3.26s 104320 bytes peak=1480 rms=205
  model=FunAudioLLM/SenseVoiceSmall -> OK`, transcript filled Task and the
  real gateway streamed a plan (`Type art via USB HID`); a silent 1.92 s clip returned the clean
  empty-transcript error instead of raw JSON. Note: one test key was
  invalidated by the provider mid-session (`Token is invalid`), the second
  key stayed valid; no keys are stored in the repo (only in device NVS).
- SD hardware blocker unchanged: no microSD card is present (`sd=0`,
  `GO_IDLE_STATE failed`, `f_mount failed (3)`), so `/macros/*.txt` on a real
  card cannot be exercised on this bench.

## Known gaps / pending hardware verification
- G0 double-click absolute-mouse centre does not move the cursor when KeyMod is
  attached to a macOS host (macOS ignores absolute Generic Desktop mouse
  reports; KeyMod's abs descriptor targets Windows/iOS). Relative mouse and
  keyboard work on macOS with KeyMod firmware `fw=6` (features `0x1F`).
- VNC/RDP probes were briefly added by a mis-sent request and fully reverted
  (net test sources removed, tab bar back to 5 tabs; post-revert build was
  byte-identical to the pre-request firmware).
- Real SSH over BLE-Eth is proven end-to-end through KeyMod tunnel against a
  real Fedora `OpenSSH_10.0` sshd (relayed via `tools/tcp_relay.py` from the
  Mac, because the ECM link only reaches the host side) with password auth,
  PTY/shell, command I/O, clean exit and reconnect. Keyboard/UI checks used
  injected `KeysState` events over the firmware's serial key command, not
  finger presses on the physical keys.
- Real FAT32 microSD `/macros/*.txt` load/replay — BLOCKED by missing hardware:
  no card is inserted (`sd=0`, remount logs `GO_IDLE_STATE failed`) and no card
  or reader is available on the host; macro engine self-test and built-in
  macros work.
- UI walkthrough verified via firmware key injection; a hands-on check with
  finger presses on the physical Cardputer keyboard is still worth doing.
- Gyro mouse: real BMI270 detected and read live (`type=6`, at-rest gyro
  within ±0.5 °/s, accel 0.99 g on Z when flat), and motion/direction/scale
  were verified by injecting rates into the same integration path. Sign
  mapping (landscape yaw `gy` -> X, pitch `gx` -> Y, twist `gz` ignored)
  matches the Cardputer-Adv landscape orientation; **tilt direction was tuned
  per user feedback** (default now: positive gy -> pointer right, positive gx
  -> pointer down). If a physical tilt still moves the pointer the
  wrong way on one axis, flip it with serial `~gyro inv x` / `~gyro inv y`
  (persisted in NVS, no rebuild needed). Sensitivity:
  `~gyro sens <1-100 px/deg>` (default 14).
- Real external LLM chain verified on device through the USB serial bridge to
  an OpenAI-compatible gateway (`deepseek`): plan -> approve ->
  SSH/HID execution -> summary. Since 2026-12-28 the Cardputer has WiFi
  (BLE + WiFi coexistence build): the same chain is verified directly over
  WiFi (`[llm] wifi post … status=200`), with the USB bridge kept as fallback
  when WiFi is off/unconfigured.
- Voice STT: mic capture, serial streaming, transcript → plan and real
  SiliconFlow SenseVoiceSmall transcription are verified on device (bench
  `stt_live`); STT URL / model / key are configured on the Cardputer
  (`Agent -> LLM config`). Since 2026-12-28 voice can also stream directly over
  WiFi HTTPS (fixed-length multipart WAV, zero-padded to 12 s), verified
  end-to-end on the direct-draw coexistence build. **4bpp build fix
  (2026-12-29):** the back buffer briefly made this fail with `TLS connect
  failed` (`mbedtls_ssl_setup` ALLOC_FAILED); now the TLS handshake runs
  before the mic is powered up and ~5.5 kB of static scratch was removed, so
  WiFi STT requests complete again with HTTP 200 (padded body is sent in 4 kB
  chunks with a 5 s TLS write timeout to ride out BLE+WiFi radio stalls). One
  SiliconFlow key was
  invalidated by the provider mid-test (`Token is invalid`) — if STT fails
  with HTTP 401, refresh the key in `STT Key`. A physical finger test of the
  mic while speaking directly into the Cardputer (instead of playing speech
  through the host speakers) is still worth doing.
- Partition: 7 MB `factory` layout; current slim app images (2026-12-30
  21:52, v1.0.0): default 1,774,048 B (flash 1,769,059 B, 21.1% of 8 MB), extkbd
  1,841,232 B (flash 1,836,231 B, 21.9%). Both fit the stock M5Launcher 3.1.0
  `keycmd` slot (`0x170000`, 1,900,544 B) — default -126,496 B, extkbd
  -59,312 B — so they install/overwrite in place through the Launcher
  (serial `lc_upload.py`, WUI or SD card) on a fresh official layout; the
  bench Cardputer's slot stays at 2 MiB (`0x170000..0x370000`, see "External
  USB keyboard") and hosts the extkbd image. The stock 1.25 MB M5Launcher app
  slot is only for Launcher itself, not for apps.
- Terminal: 16 colours only (256/truecolour approximated), 64-line
  scrollback (`SB_LINES`, cut from 128 to save 5,120 B of BSS for the back
  buffer), 40×15 cells, no underline/blink attributes.
- SSH form, LLM/STT config and WiFi credentials are persisted in plain-text
  NVS; public-key auth disabled (password only); tunnel TX does not wait for
  ACK windows; WiFi HTTPS uses `setInsecure()` (no certificate verification);
  LLM replies over WiFi are not streamed (complete JSON only, streaming exists
  on the USB bridge path); the local rule planner remains only as an error
  fallback.
- 2026-12-29: **flicker regression fixed — static 4bpp palette back buffer.**
  The BLE+WiFi coexistence build had switched to `KEYCMD_NO_BACKBUF=1`
  (direct draw to `M5Cardputer.Display`), which repaints the whole panel every
  frame and makes the M5Stack screen flicker continuously (the same symptom
  the 2026-12-28 differential refresh fixed). An 8bpp RGB332 back buffer
  (32.4 kB) restored the fix but broke HTTPS: with NimBLE + WiFi + Agent tab
  the heap only had a 31.7 kB largest block, so mbedTLS could not allocate its
  two 16,384 B TLS buffers (`ssl_client.cpp start_ssl_client (-141)` =
  `MBEDTLS_ERR_SSL_ALLOC_FAILED` at `mbedtls_ssl_setup`).
  Final design: 16-colour hardware palette (`kFbPalette`, real RGB565 values)
  + static 4bpp canvas `gFrameBuf[240*135/2]` (16,200 B BSS, 120 B/row,
  high nibble = even x) bound with `setBuffer()`, `createPalette()`,
  `gGfx = &gShotCanvas`; layout colours `C_*` are now palette indices
  (`C_TABOFF=9`, `C_TABON=10`); terminal ANSI colours map through
  `ANSI_TO_PAL[16]` (reference RGB565 `PAL[16]` kept only for nearest-colour
  matching); `SB_LINES` 128→64; `dumpFrame()`/`~shot` expand the 4bpp
  nibbles back to RGB332, so the bench PNG path is unchanged. Change detection
  keeps the FNV-1a per-8x8-tile digest table (`gTileDigest`, 2,040 B) instead
  of a shadow frame; `presentFrame()` logic is unchanged (>=55% dirty tiles →
  one full `pushSprite`, else per-row dirty runs with clip rects, 0 traffic
  when idle; the recording fast path keeps its partial redraw). Palette→RGB565
  push conversion was verified on device by pushing the canvas into a 16-bit
  sprite and comparing `readPixelValue` against `kFbPalette` (`bad=0`).
  Build (superseded by the STT heap-trim entry below): RAM 102,156 B / 31.2%,
  `firmware.bin` 1,860,304 B sha256
  `276d0c9e9be092193388243df55dfedd3a1e8cd2f45a1c4d1d971d55ff367148`. Boot log:
  `[fb] back buffer 4bit 16200 bytes static, palette ok=1, tile digests 2040 bytes`.
  Verified on device: idle `push=0/0`, tab switch `push=32400/1`, BLE
  `[km] ready`, WiFi `got_ip <bench-ip>`, `~wifi tls api.siliconflow.cn
  443 ok=1 ms=662 heap=33220 max=14324` with HTTP response read, all five tabs
  screenshotted and visually correct (palette colours, selection bar, active
  tab, terminal text). This build still had WiFi STT failing at TLS setup
  (fixed in the next entry).
- 2026-12-29 (later): **WiFi STT works again — static heap trim + handshake
  before mic.** The 4bpp build failed `[voice] wifi stt begin failed: TLS
  connect failed` because `mbedtls_ssl_setup` needs two contiguous 16,384 B
  buffers and, after `Speaker.end()+Mic.begin()` (~6.8 kB), the second-largest
  free block was 15,876 B — ~0.5 kB short. Changes:
  1. `presentFrame()` compares tile digests against `gTileDigest` in place and
     uses a 64-byte dirty bitmap instead of duplicate `digest[510]` +
     `dirty[17][30]` (saves 2,486 B BSS; refresh behaviour unchanged).
  2. `VoiceClient::start()` (WiFi path) does the TLS handshake and sends the
     multipart preamble *before* `begin()` powers up the mic, so the handshake
     sees the extra ~6.8 kB.
  3. `finish()` padding zeros are `static const zeros[4096]` in flash (1,024 B
     BSS saved) and sent in 4 kB chunks (one TLS record per write) instead of
     1 kB; the mic is stopped at the start of `finish()` to free its heap/CPU
     during upload.
  4. Bridge upload scratch `captureBlock::pcm` + `b64` now share a union with
     the WiFi staging buffer (`VoiceClient::_tx`) — saves 1,501 B BSS;
     `b64EncodeStr`'s 512 B buffer moved to the stack (512 B BSS). WiFi
     `captureBlock()` copies the block directly into the free staging slot.
  5. `HttpConn::begin()` TLS write timeout 1 s → 5 s: a single >1 s send stall
     under BLE+WiFi coexistence aborted a 350 kB voice upload (`NetworkClient-
     Secure.cpp write(): Closing connection on failed write`).
  Static RAM 102,156 B / 31.2% → **96,620 B / 29.5%**; Flash 1,822,947 B /
  21.7%; `firmware.bin` 1,864,528 B sha256
  `d563c4337780350803ec50d8ff2514d41edfd8849820203ccc75715e63264e86`,
  `firmware.factory.bin` 1,930,064 B sha256
  `a44d372e0c20d3e945ef993a7b5c5e7ecb8529ea10e3dd14423c9094eedb5f77`. dist
  binaries refreshed and flashed to `0x170000`.
  Verified on device (2 BLE devices + WiFi <bench-ip>): boot log unchanged,
  idle `push=0/0`, tab switch full `push=32400/1`, recording partial pushes
  (`push=360/2`), all tabs screenshotted; WiFi STT: `[http] POST
  api.siliconflow.cn:443 (tls) connect ms=699 heap=34192 max=14324`, mic ready,
  `[voice] start … transport=wifi … clen=384360`, `[voice] stop samples=19520
  …`, `[voice] wifi stt resp ok=1 status=200 body=68 pad=344960` (room
  silent — host audio goes to headphones, device mic level 0 — so
  `text:""` → "Empty transcript", as expected for silence). USB bridge path
  checked: `<<STTBEGIN` + `<<STTAUD` x118 + `<<STTCANCEL`. Repeated WiFi STT
  runs all reached HTTP 200; a physical speak-into-mic test is still the one
  remaining manual check.
- 2026-12-29 (later): **microSD mount retry at boot.** With a card present,
  the first boot after inserting it failed with `APP_OP_COND failed: 1`
  (ACMD41 stayed idle past the SD driver's 3 s timeout) while a hot remount
  (`D` serial command) right afterwards succeeded. `MacroEngine::begin()` /
  `remount()` now go through `sdMountRetry()`: on failure it calls `SD.end()`,
  waits 150 ms and retries (2 attempts at boot, so a missing card costs only
  one extra timeout; 3 attempts for an explicit remount), logging
  `[macro] sd mount attempt n/m failed` / `[macro] sd mount ok|failed`.
  Verified with the card inserted: `[macro] sd mount ok`, `[macro] selftest
  ok (… files=2 sd=1)`, `[boot] heap=81908 sd=1`; SD mounted costs ~3.5–3.7 kB
  heap (`boot-done` 85,396 → 81,712–81,908 B), `ble-ready` heap 75,844 B max
  34,804, after WiFi `got_ip` heap 75,336 B max 34,804; `~wifi tls
  api.siliconflow.cn 443 ok=1 ms=682 heap=33260 max=14324` still works.
  Card is mounted but has no `/macros` directory yet, so the macro list is
  still the 2 built-ins. Build: RAM 96,620 B / 29.5%, Flash 1,823,051 B /
  21.7%, `firmware.bin` 1,864,656 B sha256
  `699406508602efdd72fee61d5f4d6df122c062fd149b86bc8556bcb8aeeed7e8`,
  `firmware.factory.bin` 1,930,192 B sha256
  `e7e80b5c0695ccf692599a028d9e88af446f8a3327f083583dad986e4e008db1`.
  dist binaries refreshed and flashed to `0x170000`.
- 2026-12-29 (later): **deterministic boot heap: free BLEScan results cache.**
  Boot-to-boot heap varied by ~6 kB (`ble-ready` 69,300–75,172 B across 5
  boots, while `boot-done` was always 81,908 B): `NimBLE`'s `BLEScan` stores
  every advertiser in `impl.results._devices` while scanning and only clears
  it on the next `start()` — `_scan.stop()` does not, and the app only uses
  its own static `_found[]` list. `KeyModClient::stopScan()`, `connectTo()` and
  the scan-duration expiry in `loop()` now call `_scan.clearResults()` right
  after `_scan.stop()`. After flashing 6 cold boots: `boot-done` 81,908 B,
  pairing heartbeat 79,320 B, `ble-ready` 76,784 B (5/6; one boot 74,880 B
  only because WiFi associated before `ble-ready`, transient +1.6 kB freed by
  the next tick), `largest` 34,804 B every boot, `got_ip` 76,448–76,488 B
  (spread 40 B, was 5,872 B). `tools/keycmd_regress.py`: 19 passed / 0 failed
  (TLS 3 rounds 75,984 → 75,976 → 75,976 B, heartbeat txerr=0, no panic).
  Build: RAM 96,620 B / 29.5%, Flash 1,823,167 B / 21.7%; `firmware.bin`
  1,864,800 B sha256
  `f3c100a84732dc36ffff9940ebbeb9510dfbaa6982739cb75f0e125a2ae4355e`,
  `firmware.factory.bin` 1,930,336 B sha256
  `ba5b5a57f81a3898fa5004673c200dee61e6e217e8414c6fa68817e9788224b5`.
  dist binaries refreshed and flashed to `0x170000`.
- 2026-12-29 (later 2): **17 built-in demo macros + Agent Target OS + `key` step.**
  `macros.cpp`: built-in table (flash-resident) now lists `hello`, `terminal`,
  `mute`, `volup`, `voldown`, `mac-lock`, `mac-terminal`, `mac-browser`,
  `mac-shot`, `win-lock`, `win-terminal`, `win-browser`, `win-shot`,
  `win-files`, `linux-lock`, `linux-terminal`, `linux-shot` (each with a
  one-line description); built-ins are always registered even when SD macros
  exist (SD first, `.txt` stripped from the display/planner name, same name
  overrides the built-in). Added `catalogText()` (planner prompt) and
  `checkBuiltins()` (compile-only serial check).
  `llm.cpp/.h`: new `targetOs` setting (`auto|mac|win|linux`, NVS
  `kmcomp/targetOs`, default `auto`, shown as Auto/macOS/Windows/Linux);
  `resolveOs()`, `demoMacroFor()` keyword mapping (lock / terminal / browser /
  screenshot / mute / volume / files); planner prompt lists macros with
  descriptions, states Target OS, adds `{"action":"key","keys":"…"}`; parser
  kind 4 (`HID key: <combo>`); mock reply maps demo tasks too.
  `main.cpp`: Agent input page has 6 rows (Task, Target OS, Plan, Voice, LLM
  config, WiFi config) at 10 px pitch; Enter on Target OS cycles and saves;
  `key` step runs via `Macros.startText("agent-key", "key <combo>")` and uses
  the macro completion path; local fallback recognises `key <combo>` and demo
  keywords; serial hooks `~macro check`, `~macro run <name>`,
  `~plan [local] <task>`, `~targetos [auto|mac|win|linux]`.
  Verified: `~macro check` 17 built-ins / 0 bad / 86 atoms; local plan cases
  (lock my mac→mac-lock, terminal on windows→win-terminal, screenshot on
  linux→linux-shot, mute→mute, key ctrl+cmd+q→HID key) pass; real LLM plan
  “lock my mac” → `run mac-lock`, with Target OS=Windows “lock the screen” →
  `run win-lock`, “press alt+tab” → `key alt+tab`; UI screenshots of the
  6-row Agent page and Target OS cycling (Auto→macOS) OK.
  `tools/keycmd_regress.py`: added demo-macro compile check + macro catalog +
  5 plan-only local cases; full run 22 passed / 0 warnings / 0 failed
  (TLS 3 rounds 74,688 → 74,680 → 74,688 B, heartbeat txerr=0, no panic).
  Build: RAM 96,636 B / 29.5%, Flash 1,834,275 B / 21.9%; `firmware.bin`
  1,876,208 B sha256
  `3c84c91cab277b75e3038b8e5bf8caee1581549bc0f53e0501711562c39efc5f`,
  `firmware.factory.bin` 1,941,744 B sha256
  `4e253eea051a6d6ccec46f8f2f3977efdb21757a24d28738577045a0a893b5af`.
  dist binaries refreshed and flashed to `0x170000` (verify_flash digest
  matched; slot headroom 24,336 B).
- 2026-12-29 (later 3): **`mac-en` input-source helper + IME notes.**
  Typed launcher macros failed when the target had a Chinese IME active: the
  HID letters were composed by the IME and `key enter` only committed a
  candidate instead of launching the Spotlight/Run result. Added built-in
  `mac-en` (`key ctrl+space`, toggles the macOS input source) and marked
  `mac-terminal`, `mac-browser`, `win-terminal`, `win-browser` descriptions
  with "(needs English input source)"; added the same note to the manual
  (section 6 macro table + Agent section). `tools/keycmd_regress.py`: demo
  macro check now expects 18 built-ins, catalog includes `mac-en`, added a
  plan-only `run mac-en` case, and the plan checks temporarily switch Target
  OS to auto and restore the saved value afterwards (verified with the
  device pinned to macOS: 22 passed / 0 warnings / 0 failed, TLS heap flat
  74,696 → 74,724 → 74,724 B, target OS restored to mac).
  `~macro check`: 18 built-ins / 0 bad / 87 atoms. Build: RAM 96,636 B /
  29.5%, Flash 1,834,467 B / 21.9%; `firmware.bin` 1,876,400 B sha256
  `924c27724745dd8422cc8b815aecb4668181c933c1f9cc6ba62d8d9dea04cb9a`,
  `firmware.factory.bin` 1,941,936 B sha256
  `14b127f713c6dab05eba9895ed5f071cb088447b47db4172ac6efe762cf0ce32`.
  dist binaries refreshed and flashed to `0x170000` (verify_flash digest
  matched; slot headroom 24,144 B).
- 2026-12-29 (later 4): **remove `mac-en` (typed macros assume English input).**
  `mac-en` sent `Ctrl+Space` (next input source); on a machine that is already
  in English input that switched it into the Chinese IME, so the macro was
  counter-productive. Removed from the built-in table (back to 17 macros / 86
  atoms); the IME notes on `mac-terminal`, `mac-browser`, `win-terminal`,
  `win-browser` and in the manual/README stay, now saying to keep the target in
  English input and switch manually if an IME is active (no input-switch macro).
  `tools/keycmd_regress.py`: expects 17 built-ins again, catalog without
  `mac-en`, `run mac-en` plan case dropped; full run 22 passed / 0 warnings /
  0 failed (TLS heap flat 74,676 B ×3, heartbeat txerr=0, no panic, Target OS
  restored to mac). Build: RAM 96,636 B / 29.5%, Flash 1,834,371 B / 21.9%;
  `firmware.bin` 1,876,304 B sha256
  `14c6d0fbe86547fabf95a90603127a192cf66b27841f37ba0ee7be8b9e510825`,
  `firmware.factory.bin` 1,941,840 B sha256
  `7956cfefd833cdccee94ca548aad8c655f110a442bd3f6bddea8a997e700d3b5`.
  dist binaries refreshed and flashed to `0x170000` (verify_flash digest
  matched; slot headroom 24,240 B).
- 2026-12-29 (later 5): **Agent step pacing: wait for launcher windows before typing.**
  Symptom: task `remind me for a task at mac` planned `run mac-terminal` ->
  `type "osascript -e '...'"` -> `key enter`; the command appeared in Terminal
  truncated and Enter seemed ignored. Cause: the next step started 15 ms after
  `mac-terminal` finished, while Spotlight still had focus and Terminal was
  still activating (~0.5 s); the first ~500 ms of typed characters went to
  Spotlight, so zsh received a tail with an unterminated quote and Enter only
  continued the quote (`quote>`).
  `main.cpp`: `agentStepLaunchesApp()` marks launcher macros (`mac-terminal`,
  `mac-browser`, `win-terminal`, `win-browser`, `terminal`, `linux-terminal`)
  and launcher keys (`cmd+space`, `win+r`, `ctrl+alt+t`); `agentTick()` now
  waits **1800 ms** after such a step (other HID steps 80 ms, network/ssh
  250 ms, was 15 ms) and logs `[agent] step N done, next in X ms`.
  `macros.cpp`: serial log `[macro] done <name> atoms=<n>` on macro
  completion. Verified on device with `~plan open terminal and type echo
  hello` (LLM planned mac-terminal / type echo hello / key enter) and a
  local plan `run mac-terminal; type ...; key enter`: logs show
  `[macro] done mac-terminal atoms=12`, `step 1 done, next in 1800 ms`,
  step 2 started 1.71 s later, `step 2 done, next in 80 ms`, step 3 started
  80 ms later (`agent-key atoms=1`), summary 3/3 OK. `tools/keycmd_regress.py`:
  22 passed / 0 warnings / 0 failed (TLS heap 74,688 → 74,676 → 74,644 B,
  heartbeat txerr=0, no panic). Build: RAM 96,636 B / 29.5%, Flash
  1,834,599 B / 21.9%; `firmware.bin` 1,876,528 B sha256
  `8cce4fefb296bac2ff2e01b1247f7acb602b9c5bd5cc572f10d06074ab99184d`,
  `firmware.factory.bin` 1,942,064 B sha256
  `e18483577efe62d129ccd6d9dfb0755d1cd61a1f26c1284fa3734132565198c1`.
  dist binaries refreshed and flashed to `0x170000` (verify_flash digest
  matched; slot headroom 24,016 B).
- 2026-12-29 (later 6): **Agent `type` steps no longer truncate at 80 chars.**
  Symptom: with English input confirmed, the reminder task still typed its
  command into Terminal but Enter appeared ignored. Root cause:
  `parsePlanContent()` capped every `type` step at 80 characters, so the
  LLM's osascript command (168 chars for `remind me for a task at mac`,
  248 chars for the 5pm variant) was cut mid-quote at char 80; zsh sat at
  the `quote>` continuation prompt where Enter only adds a newline.
  `llm.cpp`: dropped the 80-char truncation; added `sanitizeTypedText()`
  (single ASCII line, folds curly quotes/dashes/NBSP to ASCII, drops other
  non-ASCII); long texts are split into consecutive `type` steps of 160
  chars, cut points kept away from spaces because the macro compiler trims
  each `type` line; prompt now asks for one ASCII line with straight quotes
  and an explicit `key enter` step after shell commands. Verified on device:
  `~plan remind me for a task at mac` now lists the full text (no cut);
  a 200-char `type` planned as 2 steps (160+40, words intact); live E2E
  `open terminal and type echo keycmd-long-command-ok-one-two-three-four-five-six-seven-eight > /tmp/keycmd_long_ok.txt`
  (93 chars) ran `mac-terminal` -> `type` (atoms=93) -> `key enter`, 3/3 OK
  and `/tmp/keycmd_long_ok.txt` contained the full message.
  `tools/keycmd_regress.py`: 22 passed / 0 warnings / 0 failed. Build: RAM
  96,636 B / 29.5%, Flash 1,836,187 B / 21.9%; `firmware.bin` 1,878,176 B
  sha256 `702cd37fd4986f2e5d9633e67909c1e73d0071368d3bcda7b6c253629d6086ad`,
  `firmware.factory.bin` 1,943,712 B sha256
  `b943844cad48d03591cf5552973ce53841432b76f07a759a248af5ecb43d377c`.
  dist binaries refreshed and flashed to `0x170000` (verify_flash digest
  matched; slot headroom 24,016 B).
- 2026-12-31: **M5Burner desktop 0x0 regression.** `KeyCmd-v1.0.0-factory.bin`
  flashed via the M5Burner desktop app (3.0.0, macOS) at `0x000` with the
  standard `write_flash -z` command: `Hash of data verified.` /
  `Burn successfully` (~17 s). After reset the serial log shows
  `[boot] KeyCmd v1.0.0 (default build)`, `[fb] back buffer 4bit 16200 bytes
  palette ok=1`, BLE `ready rssi=-69 mtu=247`, `bonding done ok=1`.
  `tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0`:
  16 passed / 0 warnings / 2 failed; both failures are the WiFi checks because
  a whole-flash write at 0x0 clears NVS (`[wifi] config ssid=(none)
  configured=0`) — expected for a clean-device flash. Bench notes: the desktop
  app's legacy catalog does not list new WebBurner firmwares (KeyCmd was added
  through its local `packages/firmware` cache), its self-updated esptool had to
  be restored to the bundled 4.7-dev Python package, and the burn args needed
  `--before usb_reset --no-stub` over native USB-Serial/JTAG. Re-entered the
  WiFi credentials afterwards (`~wifi save <ssid> <pass>`, persisted in NVS,
  joined as `<bench-ip>` rssi -30 dBm) and re-ran the regression:
  **18 passed / 0 warnings / 0 failed** (`REGRESSION OK`).
