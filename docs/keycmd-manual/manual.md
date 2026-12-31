**KeyCmd** is a firmware app that runs on the **M5Stack Cardputer-Adv**: the Cardputer controls an **Openterface KeyMod** over Bluetooth (BLE) and turns into a pocket KVM console — keyboard and mouse pass straight through to the target host, and it also runs macros, opens an SSH terminal, connects to WiFi to call an LLM that plans and executes operations automatically, and supports voice input.

*Languages: **English** | [中文](manual.zh.md)*

![KeyCmd main screen: HID passthrough](images/cardputer-keycmd-launcher.webp)

*Figure 0: KeyCmd main screen (real device screenshot). The top is the status bar; the big `HID PASSTHROUGH` in the middle means keystrokes go straight to the target host.*

This manual is written in "from zero to productive" order: **install the firmware first (section 2, step by step) → connect the KeyMod → get to know the pages → two ways to type without the thumb keyboard (section 5: phone web keyboard / USB external keyboard) → typing and mouse → macros / status / SSH / AI and voice → upgrading and troubleshooting**. Every step has a figure: those marked **real screenshot** are actual device captures (personal SSIDs and LAN addresses are masked); those marked **diagram** are flow charts redrawn from the real device UI and serial output so you can follow along.

> **2026-12-30 update**: two new ways to type without the thumb keyboard — no more poking the tiny keyboard one key at a time for WiFi passwords, API keys, SSH passwords or long tasks: the **phone web keyboard** (once the Cardputer is on WiFi, open the URL shown on its screen in a phone browser; included in the default firmware) and the **USB external keyboard** (plug the KeyMod back into the Cardputer through an OTG adapter so it acts as a USB keyboard; requires the `extkbd` firmware build). The menu also no longer requires a KeyMod link: `Fn+Tab` opens it even without one, so WiFi / LLM can be configured first. See section 5. **The SSH page also gained "profiles" that day**: up to 8 sets of host/port/user/password, each tagged with a target OS type (Linux / Windows / macOS / BSD / Other); see section 9.2. **v1.0.0 was released the same day**: the serial boot banner prints `[boot] KeyCmd v1.0.0 (default build)` (`extkbd build` for the extkbd image); the merged image for the M5Burner upload is `dist/KeyCmd-v1.0.0-factory.bin` (same as `dist/keycmd.bin`), and the M5Launcher image is `dist/KeyCmd-1.0.0.bin` (same as `dist/keycmd-app.bin`). **One more M5Launcher entry was added that day**: on the INFO page press `z` → `Enter`; after 2 s of deep sleep the device wakes straight into the M5Launcher bootscreen (press `Enter`/`G0` within its 5 s window to enter the Launcher menu, otherwise KeyCmd starts again); see section 8.1.

---

## 1. Hardware preparation

### 1.1 How the three pieces connect

![Overall connection: Cardputer-Adv, KeyMod and the target host](images/keycmd-manual-01-hardware.webp)

*Figure 1-1: overall connection. The Cardputer-Adv connects to the KeyMod over BLE; the KeyMod is plugged into the target host's USB port and looks like a USB keyboard and mouse to the host (it also provides the BLE-Eth tunnel used by SSH).*

| Device | Role | Notes |
| --- | --- | --- |
| M5Stack Cardputer-Adv | Controller | ESP32-S3 with screen, keyboard, gyroscope, microphone and microSD slot; runs the KeyCmd firmware |
| Openterface KeyMod | Bridge | Plugs into the target host's USB port; SSH requires KeyMod firmware that supports the BLE-Eth tunnel (current firmware does) |
| Target host | The controlled computer | Windows / Linux / macOS can all be the keyboard/mouse target; an SSH target needs sshd running |
| Computer (for installation) | Flashing / optional USB bridge | One **USB-C data cable** to the Cardputer; used for installing the firmware and for the USB bridge to LLM/STT |
| Phone (optional) | Web keyboard / KeyCmd phone app | On the same WiFi LAN as the Cardputer; just open the URL shown on the Cardputer screen in a browser (see 5.1). You can also run the KeyCmd app to talk to the KeyMod |
| USB-C OTG adapter (optional) | USB external keyboard | C male → A female, to plug the KeyMod back into the Cardputer's USB-C port as a USB keyboard (see 5.2) |

**Checklist before you start**: ① the Cardputer-Adv is charged and boots; ② the KeyMod can be plugged into the target host's USB port; ③ you have a USB-C cable that carries data; ④ Python 3 is installed on the computer.

### 1.2 Key names: meet these 8 keys first

![Key positions quick reference](images/keycmd-manual-02-keys.webp)

*Figure 1-2: the commonly used Cardputer-Adv keys and the Fn-layer arrow keys. For any combo, hold the modifier(s) first, then press the final key.*

- `Fn`: function key. `Fn+Tab` toggles between **menu ↔ HID passthrough**; the arrow keys live on the Fn layer: `Fn+;` left, `Fn+,` down, `Fn+.` right, `Fn+/` up.
- `Opt`: the Option key. Acts as the scroll modifier in the SSH terminal, and as the right mouse button in the mouse layer.
- `Esc`: the backtick key (`` ` ``) in the top row of the keyboard; `Fn+Esc` in this manual means hold Fn and press it — used to cancel / close / go back.
- `Ctrl`: left mouse button in mouse mode; holding `Fn+Ctrl` gives a temporary mouse layer.
- `G0`: the button on the side of the case; toggles mouse mode on/off; a quick double-click centres the pointer.
- `Tab`, `Enter`, `Backspace` (labelled Del on the keyboard): normal usage; `Backspace` deletes characters while editing text.

### 1.3 Main screen and top status bar

![Main screen and top status bar annotations](images/keycmd-manual-03-statusbar.webp)

*Figure 1-3: annotated main screen (real device screenshot). Numbers 1–6 correspond to the descriptions.*

| Position | Display | Meaning |
| --- | --- | --- |
| ① top left | `KM -55dB` + green dot | KeyMod connection state and signal strength; while not connected it shows `Scanning`, `Connecting`, `Pairing`, etc.; green dot = link ready |
| ② top centre | `USB:ON  FW6` | USB state of the target host and KeyMod firmware version, as reported by the KeyMod |
| ③ top right | `100%` | Cardputer battery level, turns red below 20%; the green dot next to it means the link is ready |
| ④ centre | `HID PASSTHROUGH` | Current page title: HID passthrough (keys go to the target host) |
| ⑤ below title | `TX idle` | Keyboard transmit state (idle / sending) |
| ⑥ bottom | Hint bar | Shortcut hints for the current page, e.g. `Fn+Tab: menu` |

---

## 2. Installing the firmware (step by step)

Every step in this section gives the **command to type**, the **screen you should see**, and **what to do if it fails**. You only install once; for later upgrades see section 11.

> **2026-12-29 update (verified on hardware)**: installing KeyCmd **no longer needs** a custom-hacked M5Launcher. Official M5Launcher 3.1.0's `app0` (1.31 MB) holds only the Launcher itself; installed apps go into OTA slots the Launcher creates automatically in free space. Measured: KeyCmd was installed at `0x170000` (image was 1.86 MB then; the default build is 1.76 MB now), leaving 4 MB+ for other apps, with WiFi / LLM / SSH / BLE pairing all preserved. Route A below now uses the official Launcher; the earlier self-built 4 MB single-slot hybrid image is demoted to an optional variant (see the end of 2.2).

### 2.0 Choose a route: with M5Launcher or standalone

![Comparison of the two install routes](images/keycmd-manual-04-install-choose-official.webp)

*Figure 2-1: the two install routes. To keep the M5Launcher menu and coexist with other Cardputer apps, pick route A (official M5Launcher 3.1.0); to run KeyCmd only and keep it simple, pick route B.*

| | Route A: with M5Launcher (recommended) | Route B: standalone |
| --- | --- | --- |
| Who it is for | You want to start KeyCmd from the Launcher menu, or install other apps too | This device runs KeyCmd only |
| First flash | Official `Launcher-m5stack-cardputer.bin` (3.1.0) at `0x0` | `dist/keycmd.bin` (7 MB factory merged image) at `0x0` |
| Second step | Use `lc_upload.py` to install `dist/keycmd-app.bin` into the `keycmd` slot the Launcher creates automatically (`0x170000`); or pull it over the air from the Launcher's OTA menu (online catalog), or install via its WUI web page or SD card | No second step; reboot and go |
| Boot behaviour | Bootscreen shows for 5 s after power-on: press a key for the menu, otherwise KeyCmd starts | KeyCmd starts straight after power-on |
| Upgrading | Power-cycle, then `lc_upload.py --mode overwrite` (replaces the same slot in place) | Flash the merged image to `0x0` again |
| Space used | Launcher 1.31 MB + KeyCmd slot 1.75 MB (default build, 64 KB aligned: 0x1C0000; an old 0x1D0000 slot can also be overwritten in place), ~4.8 MB free | Takes the whole 7 MB `factory` partition |

![Comparison of the two partition layouts](images/keycmd-manual-08-partitions-official.webp)

*Figure 2-2: how flash is divided within 8 MB for both layouts. Both layouts keep `nvs` at `0x9000` (20 KB), so switching or upgrading without erasing NVS preserves WiFi, API keys, SSH accounts and pairing info.*

> **Iron rule of the two routes**: once route A is installed, do **not** write the route B merged image to `0x0` — it overwrites the partition table and wipes both the Launcher and the KeyCmd slot; you would have to redo route A from step 1. Conversely, to go from route B to route A, reflash the official Launcher per 2.2 step 1 first.

> **2026-12-30 update: both images now fit the official Launcher slot — pick the one you need**
> - **Default build**: `keycmd.bin` (merged image 1,839,584 bytes, sha256 `3114422a…91130c`) / `keycmd-app.bin` (app 1,774,048 bytes, sha256 `1c593036…1b6aed`) — includes the phone web keyboard and SSH profiles, **without** the USB Host external keyboard (INFO page shows `ExtKbd n/a (extkbd build)`).
> - **extkbd build**: `keycmd-extkbd.bin` (1,906,768 bytes, sha256 `f4a81814…56d69f`) / `keycmd-extkbd-app.bin` (app 1,841,232 bytes, sha256 `7f0ed186…120483`) — the default build plus the USB external keyboard, ~32 KB more static RAM.
>
> Both app images are smaller than the official Launcher's `keycmd` slot (`0x1D0000` = 1,900,544 bytes): 126,496 bytes spare for the default build, 59,312 bytes for the extkbd build. The size reduction comes only from build options (`-DCORE_DEBUG_LEVEL=0` drops low-level log strings, `-fno-exceptions` drops C++ exception unwinding tables); features, UI and KeyCmd's own serial logs are unchanged.
>
> Both builds include the phone web keyboard. If you only need the web keyboard, flash the default build as below; if you want the USB external keyboard, flash the extkbd build — route B flashes `dist/keycmd-extkbd.bin` directly, route A installs `dist/keycmd-extkbd-app.bin` into the Launcher slot (it fits the official slot now; no manual partition-table editing needed).

### 2.1 Before installing: wiring, tools, serial port

![Preparation: wiring, tools and the serial port](images/keycmd-manual-05-install-prepare.webp)

*Figure 2-3: preparation. Install esptool and pyserial on the computer, connect the USB-C cable to the Cardputer, note the serial port name.*

**Step 1: wiring.** Connect the Cardputer-Adv to the computer with a USB-C data cable (it must carry data, not a charge-only cable). The KeyMod and target host need not be connected yet.

**Step 2: install the flashing/serial tools.** On the computer terminal run:

```sh
python3 -m pip install esptool pyserial
```

- If `python3` is not found, replace it with `python` or `py`.
- If the workspace already has a `.venv`, you can use `.venv/bin/python` instead of `python3`.
- In every command below, `<PORT>` / `<serial port>` must be replaced with the real port name on your computer.

**Step 3: find the serial port.**

- macOS: `ls /dev/cu.usbmodem*`; the Cardputer is usually something like `/dev/cu.usbmodem21101` (don't pick the computer's built-in Bluetooth modem).
- Linux: `ls /dev/ttyACM*`, usually `/dev/ttyACM0`.
- Windows: open Device Manager and look for `COMx` under "Ports (COM & LPT)".

Not sure which one? Unplug the Cardputer, plug it back in and run the command again — the newly appeared device is it.

**Step 4: if it won't connect (optional).** The ESP32-S3 USB-Serial/JTAG usually enters download mode automatically; if esptool hangs at `Connecting...`, hold the `G0` side button while plugging in USB (or press reset), release once in download mode, then rerun the flash command.

**(Optional) Build KeyCmd from source.** If you don't want to use the prebuilt image:

```sh
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer
```

Build outputs are in `cardputer-keymod/.pio/build/m5stack-cardputer/`: `firmware.bin` (app, 1,774,048 bytes = `dist/keycmd-app.bin`), `firmware.factory.bin` (merged image, 1,839,584 bytes = `dist/keycmd.bin`).

To build the extkbd variant with the USB external keyboard, change the environment name to `m5stack-cardputer-extkbd`:

```sh
PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer-extkbd
```

Outputs are in `cardputer-keymod/.pio/build/m5stack-cardputer-extkbd/`: `firmware.bin` (app, 1,841,232 bytes = `dist/keycmd-extkbd-app.bin`), `firmware.factory.bin` (merged image, 1,906,768 bytes = `dist/keycmd-extkbd.bin`).

**Route A needs one more file: the official M5Launcher 3.1.0 Cardputer image** `Launcher-m5stack-cardputer.bin` (1,386,928 bytes, sha256 `5f3f74c8…ecb25a`). Download it from the M5Launcher GitHub Release (tag `3.1.0`), or rename it and put it in the workspace root; the commands below assume it is called `Launcher-3.1.0-cardputer.bin`.

### 2.2 Route A: official M5Launcher 3.1.0 (5 steps, step by step)

![Route A install steps](images/keycmd-manual-06-install-steps-A-official.webp)

*Figure 2-4: the whole route A flow (official M5Launcher 3.1.0). Steps 1–5 install; step 6 is the command for later upgrades.*

**Step 1: flash official M5Launcher 3.1.0 to `0x0`.**

On a brand-new device (or one whose old settings don't matter), write the whole image:

```sh
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 Launcher-3.1.0-cardputer.bin
```

- On success you will see `Hash of data verified.` and `Hard resetting via RTS pin...` at the end.
- If it hangs at `Connecting...`: enter download mode per 2.1 step 4 and retry.
- **To keep the KeyCmd settings already on the device (WiFi, API keys, SSH, BLE pairing)**: do not write the whole image. The official merged image is `0xFF` at `0x9000..0x10000` (NVS and otadata), so a full write erases NVS. Write two segments instead (measured when moving from the self-built 4 MB layout to official 3.1.0: all 17 KeyCmd NVS entries were preserved):

```sh
python3 - <<'PY'
d = open('Launcher-3.1.0-cardputer.bin', 'rb').read()
open('launcher_head.bin', 'wb').write(d[:0x9000])      # bootloader + partition table
open('launcher_app.bin',  'wb').write(d[0x10000:])     # Launcher app
PY
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 launcher_head.bin 0x10000 launcher_app.bin
```

**Step 2: power-cycle and confirm you see the Launcher bootscreen.**

Unplug and replug USB-C (or toggle the power switch); the screen shows this line in a loop:

```
Press the button to enter the Launcher!
```

![Launcher bootscreen and the 5-second window](images/keycmd-manual-07-launcher-boot.webp)

*Figure 2-5: Launcher bootscreen (redrawn from the real serial output) and its 5-second window. It only appears on a fresh power-on, or when waking from deep sleep via INFO page `z` → `Enter` (see 8.1); a soft reboot from inside KeyCmd does not pass through it.*

**Step 3: in another terminal, install KeyCmd into the slot the Launcher creates automatically.**

```sh
python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
```

- **You must use the app-only `dist/keycmd-app.bin` (1,774,048 bytes, same as `firmware.bin`)**; do not use `dist/keycmd.bin` (a 7 MB factory merged image with its own bootloader and partition table — route B only).
- If the port is not the default `/dev/cu.usbmodem21101`, add `--port <PORT>` at the end (Windows: `--port COMx`).
- **Timing matters**: after starting, the script opens the port without resetting the chip and waits up to 9 s for the `Press the button to enter the Launcher!` bootscreen. If the device has already entered KeyCmd or the 5 s are gone, it exits with `could not enter the Launcher menu …`. Right way: **power-cycle first (or send `~sleep 1500` from the KeyCmd console), and run the command the moment the bootscreen appears**; if you miss it, power-cycle again.
- The script does this automatically: wait for the bootscreen → enter the menu with `nav SelPress` (pausing the 5 s auto-boot) → send `flash firmware KeyCmd 1774048` → after `READY`, wait 3 s (measured: sending immediately or waiting only 1.5 s loses data and reports `ERR Stream read timeout`) → upload in 2048-byte chunks, waiting for `ACK` per chunk → the device replies `OK flashed, rebooting` and restarts on its own. Official 3.1.0 with the default 40 ms between chunks takes about 1 minute (55.4 s measured for 1,774,048 B). One `nav SelPress` on the bootscreen can be lost (the Launcher clears the press flag every few milliseconds there), so the script sends one press at a time and repeats it until the Launcher prints `Type 'help' for Serial commands.`; on the bench 4 presses were needed. Ports opened by your own scripts must be opened the same way: clear RTS before DTR (`dtr=False` while RTS is still asserted is a chip-reset pulse on the ESP32-S3 USB-Serial/JTAG port and skips the bootscreen).
- **No cable at all (LauncherHub OTA)**: KeyCmd v1.0.0 is in the Launcher online catalog. Put the Launcher on WiFi (from its serial console: `wifi connect <SSID> <password>` → `OK connected …`), then in the Launcher menu choose `OTA` → `[Refine Search]` → `Order by latest` → `KeyCmd` → `OTA Install`. The Launcher downloads `KeyCmd.1.0.0.bin` (1,774,048 B) over the air and boots KeyCmd in about half a minute. Verified on hardware 2026-12-31 (official 3.1.0): on a clean Launcher the OTA install creates `keycmd` at `0x170000` with size `0x1C0000` (1792 KB). **If the device already has a `keycmd` slot, the OTA install does not update it in place**: the Launcher creates a second slot (`keycm1`, subtype `ota_1`, at `0x330000` in our run, also `0x1C0000`), switches boot and the BLE bond stash to it (`Setting boot`, `BLE bonds: keycmd(5) -> keycm1`) and leaves the old slot untouched; both slots then hold bytes identical to `dist/keycmd-app.bin`. A later serial `--mode overwrite` writes into `keycmd` again and switches boot/bonds back (`BLE bonds: keycm1(5) -> keycmd`). Delete the extra slot from the Launcher app menu, or from the Launcher console with `partition delete keycm1` (it then shows `keycmd` at `0x170000`, `<free>` at `0x330000`, 4928 KB). In both runs NVS settings (WiFi, LLM/STT keys, SSH profiles), the BLE bond and the slot content (byte-identical to `dist/keycmd-app.bin`) were all preserved. The default OTA list is sorted by downloads (~470 entries), so use `[Refine Search]` → `Order by latest` instead of scrolling.
- **Another way (no serial script)**: choose `WUI` in the Launcher menu and upload from a browser, or copy the image to an SD card and install from the Launcher's SD menu. Two caveats: ① use the app-only image, not the merged image; ② name the file `KeyCmd.bin` or `KeyCmd-<version>.bin` — Launcher 3.1.0 matches "update into this slot" by the filename stem with the version stripped (`keycmd`); `keycmd-app.bin` has the stem `keycmdapp` and will be treated as a new firmware in a new slot (the old slot stays and must be deleted by hand). The `WUI` page was reached on hardware (HTTP 200, login `admin` / `launcher`); uploading through it and SD-card install were not exercised (no SD card available; the principle is the same).
- Close any other program holding this serial port (serial monitor, another script) before uploading, or the port won't open or no `ACK` will arrive.

**Step 4: wait for the script to finish; the device restarts into KeyCmd automatically.**

When the terminal finally shows `device: OK flashed, rebooting` and `result: OK`, the write succeeded. The Launcher has now rewritten the partition table: the `keycmd` slot is at `0x170000`, sized with 64 KB alignment (a fresh install of the current default build gets `0x1C0000` = 1792 KB; if overwriting an existing slot in place, its original size stays, e.g. `0x1D0000` = 1856 KB for the old larger image), and marked `<-- BOOT`. From now on, every power-on enters KeyCmd after 5 s if no key is pressed.

**Step 5: verify the screen.** The `HID PASSTHROUGH` main screen means success; if the KeyMod is not paired yet you will first see `Select KeyMod` or `Pairing / bonding` — pair per section 3 and it returns to the main screen automatically.

**Step 6 (for later upgrades): power-cycle so the bootscreen appears, then overwrite the same slot.**

```sh
python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

`--mode overwrite` replaces only the existing `keycmd` slot — no new slot, and NVS WiFi / API key / pairing info is untouched. Measured after upgrade: the partition table still has a single `keycmd` slot (address `0x170000` unchanged), KeyCmd logs `bonding done ok=1` without re-pairing, and WiFi gets an IP automatically (`got_ip`). If the device booted from an OTA-created `keycm1` slot, the same command writes into `keycmd` and moves the boot flag and BLE bond stash back to it (`BLE bonds: keycm1(5) -> keycmd`) — remove the leftover `keycm1` afterwards (Launcher app menu, or `partition delete keycm1` in the Launcher console). If a future image is larger than the old slot, Launcher 3.1.0's `overwrite` deletes the old slot and rebuilds a larger one at the same place, 64 KB aligned (4.7 MB free follows it; today's 1,774,048 / 1,841,232-byte images never hit this path).

> **Common route A snags**
> - `bootscreen seen: False` / `could not enter the Launcher menu`: the device was not on the bootscreen, or the auto-boot timer fired before a press was accepted. Unplug and replug USB-C (or send `~sleep 1500` from KeyCmd) and run the script as soon as the bootscreen appears.
> - `device: ERR Stream read timeout`: the first chunk was sent too early after `READY` and got dropped (reproduced at 0 s and 1.5 s). Use the latest `launcher/tools/lc_upload.py` (waits 3 s after `READY` before the first chunk); if it still happens, retry with `--start-delay-ms 4000`.
> - `READY` or `ACK` keeps timing out: the serial port is held by another program, or the cable is loose; close other serial programs, try another cable, power-cycle and rerun. If the timeout hits after only ~20 KB and the device boots into KeyCmd, the Launcher was still on its bootscreen and its 5 s auto-boot fired (the `nav SelPress` press was lost); the current script retries the press until the menu banner appears — rerun it, or use the OTA route above.
> - Transfer cut off midway: power-cycle and run the same command again; if `--mode firmware` says the slot exists or there is no space, switch to `--mode overwrite`.
> - To check the slot afterwards: run `python3 launcher/tools/lc_cmd.py "partitions"` while on the Launcher bootscreen/menu. A fresh install of the current default build should show `keycmd ... offset=0x170000 size=0x1C0000 (1792Kb) <-- BOOT`, `<free> offset=0x330000 ...`; an in-place overwrite of an old slot still shows `size=0x1D0000 (1856Kb)`, `<free> offset=0x340000 size=0x4C0000 (4864Kb)` (figure 2-7 is the output from a 2026-12-29 install with the older image; the actual slot size is authoritative).
> - If you previously installed the self-built 4 MB single-slot image (`dist/m5launcher-cardputer-4mb.bin`): reflash official Launcher 3.1.0 using the "two segment write" in 2.2 step 1 to return to the official layout, then follow steps 2–5 to install KeyCmd; NVS settings are preserved (leftover old-slot data sits in free space and the Launcher ignores it). The self-built variant stays in `launcher/` as an offline/self-built option; for the principle see the companion article "Giving M5Launcher a 4 MB slot".

### 2.3 Route B: standalone (2 steps, step by step)

![Route B install steps](images/keycmd-manual-09-install-steps-B.webp)

*Figure 2-6: the whole route B flow: one flash, reboot straight in; on the right is an excerpt of the successful terminal output.*

**Step 1: write the merged image to `0x0`.**

```sh
python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \
  write_flash 0x0 dist/keycmd.bin
```

- `dist/keycmd.bin` is `firmware.factory.bin`: 1,839,584 bytes (bootloader + partition table + boot_app0 + app), sha256 `3114422a…91130c`. The M5Burner listing uses the release-named copy of the same file, `dist/KeyCmd-v1.0.0-factory.bin` (see `docs/m5burner/M5BURNER.md`).
- You can also build and upload straight from source: `PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer -t upload`.
- On success you again see `Hash of data verified.` and the reset message.

**Step 2: reboot — straight into KeyCmd.** No Launcher menu and no 5-second wait: after power-on the screen first shows the `Select KeyMod` scan, or goes straight to `HID PASSTHROUGH` (about 2 s when already paired).

**Want M5Launcher back?** First flash official Launcher 3.1.0 to `0x0` per 2.2 step 1 (use the "two segment write" to keep WiFi / pairing settings; don't overwrite the whole image), then install KeyCmd per 2.2 steps 2–5. The NVS settings carry over automatically.

### 2.4 Signs of success: compare the terminal output

![Terminal output of a successful install](images/keycmd-manual-10-terminal-verify-official.webp)

*Figure 2-7: example install and verification output (excerpt from a real device; timings vary by machine). The upper half, `lc_cmd.py "partitions"`, must be run while on the Launcher bootscreen or menu; the lower half is typical `lc_upload.py` output (about 1 minute measured with official 3.1.0).*

**Checklist (route A)**:

- [ ] `lc_upload.py` prints `device: READY 1774048` → all data sent → `device: OK flashed, rebooting` → `result: OK`.
- [ ] The `partitions` output contains `keycmd  type=app subtype=ota_0  offset=0x170000  size=0x1C0000 (1792Kb)  <-- BOOT` (fresh install; an old `0x1D0000 (1856Kb)` slot overwritten in place keeps its size), `Flash size: 8Mb`, followed by a `<free>` region (about 4.8 MB).
- [ ] After reboot the screen shows `HID PASSTHROUGH` (or scanning / pairing), and the top bar shows `KM` with a green dot.
- [ ] The serial log (115200) shows `[km] bonding done ok=1`, `[km] ready rssi=... mtu=247`; after WiFi is configured, `[wifi] got_ip ...`.

**Route B** is even simpler to check: `esptool` prints `Hash of data verified.`, and after reboot the KeyCmd main screen or scan page appears on the display.

### 2.5 After the first boot: 5 steps to working state

1. **Wait for it to connect to the KeyMod**: on power-on it scans and finds the KeyMod within 8 s; the first time shows `Pairing / bonding`, the passkey is entered by the Cardputer automatically, and after a few seconds it enters `HID PASSTHROUGH`.
2. **Try the keyboard**: type a few characters on the Cardputer and see whether the target host receives them (which host it is depends on where the KeyMod's USB is plugged in).
3. **Look around the menu**: press `Fn+Tab`; the tab bar `1 HID  2 MACRO  3 INFO  4 SSH  5 AGENT` appears at the top (see section 4).
4. **(Optional) configure WiFi and the LLM**: press `5` for AGENT → pick `WiFi config` and fill in SSID/password → pick `LLM config` and fill in API URL / Model / Key (see 10.3, 10.4).
5. **Back to keyboard passthrough**: press `1` (or `Fn+Tab` again) to return to HID and start using it normally.

---

## 3. Connecting the KeyMod (Bluetooth)

![KeyMod connection flow](images/keycmd-manual-11-ble-flow.webp)

*Figure 3-1: the whole flow from power-on to ready (real screenshots + flow chart). When already paired it takes the green fast path (~2 s); the first connection additionally goes through Pairing / bonding.*

### 3.1 Automatic connect / manual selection

1. **Automatic**: after boot KeyCmd scans for KeyMod in 8-second rounds and prefers the previously paired KeyMod (marked `saved` in the list). If paired, it connects as soon as it hears that device's advertisement — no manual action.
2. **Manual** (first time, a different KeyMod, or automatic didn't connect): on the `Select KeyMod` screen use `w`/`s` to move the `>` cursor to the target and press `Enter` to connect; press `R` to rescan. Signal strength is shown on the right of each row (`-70 dB` or better is solid, shown in green; weaker shows amber).
3. While connecting the screen shows in order: `Connecting...` → (first time) `Pairing / bonding` → `Setting up GATT` → `HID PASSTHROUGH`.

### 3.2 First-time pairing

1. After selecting the KeyMod and pressing `Enter`, the screen shows `Pairing / bonding` and `passkey 666666 (legacy pairing)` (older firmware defaults to `000000`).
2. The KeyMod screen only displays the passkey and accepts no input; the passkey is entered by the Cardputer: it first tries the remembered PIN, and on failure automatically tries the other one (`666666` / `000000`).
3. Wait a few seconds patiently (phase timeout about 15 s); on success GATT discovery runs and the main screen appears. The PIN is stored in NVS so you never pair again.

### 3.3 Reconnecting when already paired

Once paired, each boot scans and reconnects encrypted, usually in about 2 seconds: Pairing is skipped, going straight `Connecting...` → `Setting up GATT` → `HID PASSTHROUGH`. The serial log prints `[km] connect -> 0`, `[km] bonding done ok=1`, `[km] discovered tx=1 rx=1`, `[km] ready ...`.

### 3.4 If it won't connect, check in this order

- Is the KeyMod powered and plugged in? Is the Cardputer too far away (watch the dB value in the list)?
- Press `R` to run another ~8 s scan.
- Device names may be `KeyMod`, `KeyMod xxxx` or `BLEdev xxxx` — don't rely on the name; prefer the one marked `saved` or with the strongest signal.
- Switched KeyMod or cleared pairing: select it manually in the list and press `Enter` to pair again.
- Pairing keeps failing: the KeyMod's pairing slots may be full or hold a stale pairing; clear pairing on the KeyMod side first, then run `~forget` in the serial console and rescan (see section 12).
- If the serial log shows `[km] security timeout`: the security handshake did not finish within 15 s, so KeyCmd disconnects and returns to scanning; power-cycle or press `R` and try again.
- Used to connect fine, but now the Cardputer can't see the KeyMod (while a phone can)? First make sure ExtKbd isn't on: if the INFO page shows `ExtKbd ON ...` (or a boot countdown `ExtKbd kbd=0 BLE in Ns`), BLE scanning has stopped to leave the radio to the phone app, so the Cardputer not seeing it is expected; press `h` on the INFO page to turn it off and reboot (see 5.2).

---

## 4. The five pages and basic operation

![Map of the five pages](images/keycmd-manual-12-tabs-map.webp)

*Figure 4-1: overview of the five pages (real screenshot thumbnails) + how to switch.*

**Switching, step by step**:

1. On the `HID PASSTHROUGH` screen press `Fn+Tab` to enter menu mode; the tab bar appears at the top: `1 HID  2 MACRO  3 INFO  4 SSH  5 AGENT`.
2. Press a digit to change page directly: `1` HID / `2` MACRO / `3` INFO / `4` SSH / `5` AGENT; you can also move the selection with `w`/`s` and press `Enter` (on tabbed pages the digits jump straight there).
3. To return to keyboard passthrough: press `1`, or `Fn+Tab` again.

| Key | Page | Purpose |
| --- | --- | --- |
| `1` | HID | Back to keyboard and mouse passthrough |
| `2` | MACRO | Run macro scripts |
| `3` | INFO | Device status, BLE-Eth capabilities, media keys |
| `4` | SSH | SSH terminal over the KeyMod BLE-Eth tunnel |
| `5` | AGENT | AI planning and execution + voice input + WiFi/LLM configuration |

> **The menu no longer needs a KeyMod link first** (since 2026-12-30): pressing `Fn+Tab` on the `Select KeyMod` scan page also opens the menu (footer hint `Fn+Tab:menu`), so WiFi / LLM can be configured first; background scanning and reconnecting continue as usual, and once connected you stay on the current page. In ExtKbd mode the menu also works without a KeyMod link (see 5.2).

> **Important**: in menu mode keys belong to the KeyCmd UI and are **not** sent to the target host; to type on the target, press `1` to return to HID passthrough first.

---

## 5. Typing without the thumb keyboard: phone web keyboard and USB external keyboard

The Cardputer-Adv thumb keyboard is tiny, but it is painful for **WiFi passwords, API keys, SSH passwords and long tasks**: upper/lower case and symbols need the Fn layer, and you can't even tell on screen whether you typed them right. **New on 2026-12-30**: two ways to feed text into KeyCmd — they share the same input path as the built-in keyboard and **only insert characters into the text field that is currently open**; they never trigger menu hotkeys:

| | 5.1 Phone web keyboard | 5.2 USB external keyboard (USB Host) |
| --- | --- | --- |
| How to type | Open the URL shown on the Cardputer screen in a phone browser, then type / paste | Plug the KeyMod back into the Cardputer's USB-C port through an OTG adapter; type with the KeyCmd phone app or an ordinary USB keyboard |
| What you need | Cardputer on WiFi + a phone on the same LAN | USB-C OTG adapter + the `extkbd` firmware build |
| Where it can type | Text fields: WiFi / LLM / STT config, Agent task, SSH credentials and terminal, local echo terminal | Same as left, plus menu keys fully equivalent to the built-in keyboard |
| Limits | Printable ASCII only; fields have length caps | While enabled the USB-C serial port disappears and BLE stops scanning for the KeyMod |
| Firmware | Both default and extkbd builds | Only `dist/keycmd-extkbd*.bin` |

> **Also fixes an old annoyance: the menu no longer requires a KeyMod connection first.** Press `Fn+Tab` right on the `Select KeyMod` scan screen at boot to open the menu (footer hint `w/s:sel Ent:conn R:scan Fn+Tab:menu`) and configure WiFi / LLM first; background scanning and reconnecting continue, and connecting won't kick you off the current page. The old "can't reach LLM config without a KeyMod link" is gone.

### 5.1 Phone web keyboard (WiFi; included in the default firmware)

![Web keyboard page real screenshot](images/keycmd-manual-shot-webkbd.webp)

*Figure 5-1: the web keyboard page opened with `w` on the INFO page (real screenshot, IP masked). Large green text is the Cardputer's IP; amber text is this boot's path `/w/<token>`; below are the port and counters and the currently focused text field.*

**First look at the four-step flow (figure 5-2)**: enter the menu → press `w` on the INFO page → copy the URL shown on screen → open it on the phone, select the text field on the Cardputer first, then send from the phone.

![Phone web keyboard four-step flow](images/keycmd-manual-24-webkbd-steps-v2.webp)

*Figure 5-2: phone web keyboard in four steps (real screenshots + numbered hints; follow the ①→②→③→④ arrows). ① The last item in the scan page footer, `Fn+Tab:menu`, enters the menu (works without a KeyMod link); ② press `3` for the INFO page — `h:ext w:web kbd` at the start of the third footer line means `w` is available; ③ the screen shows the IP and this boot's `/w/<token>` (IP masked); ④ open that URL in the phone browser, first press `Enter` on the Cardputer to open a text field, then send.*

**Step 1: get KeyCmd on WiFi.** For the web keyboard to reach the Cardputer from the phone, the Cardputer must be online: `Fn+Tab` for the menu → `5` for AGENT → `w`/`s` to `WiFi config` → `Enter` → fill in SSID / Password → `[ Save & connect ]` (see 10.4 for details). **Note: the first time you configure WiFi the web keyboard isn't available yet (it depends on WiFi itself)**, so do that step with the built-in keyboard, or set up the USB external keyboard from 5.2 first.

**Step 2: open the web keyboard page on the Cardputer** (figure 5-2 ①→②). `Fn+Tab` for the menu → `3` for INFO → press **`w`**. The screen shows (figure 5-1):

- A large green IP (e.g. `192.168.x.y`) and a large amber path `/w/<token>`. **The token is generated randomly with `esp_random()` on every boot as 6 hex digits**, so it changes after each reboot — trust the screen.
- `port 80  typed N  queued Q  req R`: total characters typed / inject queue depth / request count.
- `field: <name> (length)` or `field: none - open a text field`: whether a text field is currently being edited.
- Footer `w/Esc: back  phone types into KeyCmd`: press `w` or `Esc` again to return to the INFO page.

> While WiFi is not connected this page shows `WiFi: off` or `WiFi: connecting...` and tells you to do WiFi config first; if the server failed to start it shows `web kbd server NOT listening` in red.

**Step 3: open the URL on your phone (same LAN).** In the phone browser type `http://<IP>/w/<token>` (e.g. `http://192.168.20.50/w/7ce042`, copy it from the screen). The page from top to bottom:

- **Status bar**: `<field name> · N chars · Q queued`, refreshed every 1.5 s; when no text field is focused it shows `no text field focused on the Cardputer`, and when it cannot reach the device, `connection lost`.
- **Single-line input** (placeholder `type or paste here`; paste is supported, and phone password managers can autofill it) + two buttons **`Send`** and **`Send + Enter`**. Pressing the phone keyboard's return key in the box equals `Send` (text only, no Enter key).
- **A row of special keys**: `Esc`, `Tab`, `⌫` (Backspace), `Del`, `←` `↑` `↓` `→`, `Enter` (wide button).
- A footer hint: open a text field on the Cardputer first; printable ASCII only.

![Phone web keyboard page annotations](images/keycmd-manual-25-webkbd-phone-annotated.webp)

*Figure 5-3: phone web keyboard page annotations (rendered from the HTML embedded in the firmware; the status bar example has `API Key` focused). ① Status bar `<field name> · N chars · Q queued`, refreshed every 1.5 s; ② single-line input, paste and phone password managers work; ③ `Send` sends text only, `Send + Enter` also presses the submit key afterwards; ④ row of special keys `Esc` / `Tab` / `Backspace` / `Del` / arrows / `Enter`; ⑤ send log and footer hint.*

**Step 4: open the target text field on the Cardputer first, then type on the phone.** For example `5` AGENT → `s` to `LLM config` → `Enter` → select `API Key` → `Enter` to edit (the cursor `_` appears). The Cardputer's web keyboard page now changes to `field: API Key (0)`, and the phone status bar shows `API Key` too. Type on the phone and tap `Send`: the characters appear in the Cardputer's field instantly; `Send + Enter` equals typing and then pressing the submit key. `⌫`, the arrows, `Esc` (cancel and restore) and `Enter` (finish and save) all have buttons on the phone.

**Where it can type** (same "text context" list as 5.2; whatever `field:` shows is authoritative):

| Location | `field:` shows |
| --- | --- |
| Agent → WiFi config → edit SSID / Password | `WiFi SSID` / `WiFi password` |
| Agent → LLM config → 6 fields | `API URL` / `Model` / `API Key` / `STT URL` / `STT Model` / `STT Key` |
| Agent → Task edit | `Agent task` |
| SSH → edit Host / Port / User / Pass | `SSH host` / `SSH port` / `SSH user` / `SSH password` (`Prof` and `OS` rows are list/cycle selectors, not text fields) |
| SSH connected (`SSH:CONNECTED`) terminal | `SSH terminal` |
| Local echo terminal opened with `o` on the SSH page | `SSH local shell` |

**Rules and limits**:

- **Only accepted while a text field is focused.** With no text field open the server rejects it outright, the phone log shows `not sent: focus a text field on the Cardputer first` and the queue is cleared. So on the HID passthrough page or menu navigation pages, characters from the phone **never** trigger hotkeys like `h` or `r`, and are never forwarded to the target host.
- **Printable ASCII only**: non-ASCII characters such as Chinese are dropped and counted (phone log `sent N char(s) (M skipped)`); `\n` acts as Enter and `\t` as Tab. At most 200 characters per send.
- Each field has its own length cap (SSID 32, WiFi password 63, LLM/STT fields 120, Agent task 90); anything beyond is not inserted.
- **Every URL must carry the token**: a wrong token returns `403`; the token changes on every reboot, so read the latest value from the Cardputer screen.
- It is plain HTTP on the LAN (there isn't enough heap to run BLE + WiFi + a TLS server at once); don't use it on untrusted public networks. At most 3 concurrent connections, idle ones close after 12 s. The server starts when WiFi gets an IP and stops when WiFi drops; reconnecting WiFi within the same boot keeps the token.
- The serial log prefix is `[webkbd]`; bench commands are in section 12.

> **Verification status (2026-12-30, real hardware)**: the default firmware was verified on a Cardputer-Adv — boots, joins WiFi and starts the server (`~webkbd` → `running=1 ip=… token=…`); from the same LAN `GET /w/<token>` returns 200 (page 3,815 bytes), `GET /s/<token>` returns `{"ctx":"","len":0,"q":0,"ch":0}`, a wrong token returns 403; with no KeyMod connected at all, `Fn+Tab` menu → `5` AGENT → `LLM config` → edit `API URL`, sending `ABC` from the web page grew the field from 43 to 46, and `Esc` restored it to 43. **Not yet tested**: typing in a real phone browser, password-manager autofill, and using the web keyboard to enter a WiFi password (needs a run on your phone).

### 5.2 USB external keyboard (USB Host mode, extkbd firmware build)

**The idea**: turn the direction around. Normally the KeyMod is a USB keyboard/mouse plugged into the target host; now, through a **USB-C OTG adapter** (C male → A female, matching the KeyMod Plus USB-A plug), plug it into the Cardputer-Adv's own USB-C port, and the ESP32-S3 acts as a **USB Host**, enumerating the KeyMod as a standard USB HID keyboard. Text typed on the KeyCmd phone app (over BLE to the KeyMod) or on any ordinary USB keyboard then goes into KeyCmd on the Cardputer. **The KeyMod firmware needs no change.**

![USB external keyboard wiring and INFO page annotations](images/keycmd-manual-26-extkbd-wiring-v2.webp)

*Figure 5-4: USB external keyboard wiring and INFO page annotations. Top: the wiring chain — phone KeyCmd app →BLE→ KeyMod (USB-A male) →OTG adapter (C male → A female)→ Cardputer-Adv USB-C (Host). Bottom: real INFO page screenshot (LAN address masked): ① `Fn+Tab` for the menu, then `3` for INFO; ② the `ExtKbd` status row (shown off: `ExtKbd OFF h:toggle USB host`); ③ the third footer line `h:ext w:web kbd z:sleep->launcher` — `h` toggles the USB external keyboard, `w` opens the web keyboard page of 5.1, `z` deep-sleeps for 2 s and wakes into the M5Launcher bootscreen (see 8.1).*

> **Firmware choice (important)**: the external keyboard needs the separate `extkbd` build (environment `m5stack-cardputer-extkbd`, `-DKEYCMD_EXT_KBD=1`). The default build has no USB Host stack: its INFO page shows `ExtKbd n/a (extkbd build)` and `h` does nothing; the default build still has the web keyboard of 5.1.
>
> - **Route B (standalone)**: flash `dist/keycmd-extkbd.bin` at `0x0` (1,906,768 bytes, sha256 `f4a81814…56d69f`).
> - **Route A (M5Launcher)**: install `dist/keycmd-extkbd-app.bin` (1,841,232 bytes, sha256 `7f0ed186…120483`) into the Launcher slot directly — it is **59,312 bytes** smaller than the official `keycmd` slot (`0x1D0000` = 1,900,544 bytes); install as in 2.2 with the filename replaced by `dist/keycmd-extkbd-app.bin` and `--name KeyCmd` still works (it goes into the same slot; to keep the default build alongside, use a different `--name`, e.g. `KeyCmdX`, so both don't shorten to the same slot name `keycmd`).<br>History: before the size-trimmed build options, extkbd images were 1,970,928 / 1,984,608 bytes and did not fit the 1.9 MB slot, so the `keycmd` slot in the partition table had to be enlarged to `0x200000` and written with esptool; that is no longer needed — just use the Launcher.

**Step 1: wire it up and turn the switch on** (figure 5-4 bottom ①②③). `Fn+Tab` for the menu → `3` INFO → press **`h`**. The INFO row changes with state (figure 5-5):

| Screen text | Meaning |
| --- | --- |
| `ExtKbd n/a (extkbd build)` | This is the default firmware; no external keyboard — flash the extkbd build |
| `ExtKbd OFF h:toggle USB host` | extkbd build, Host mode off (normal state) |
| `ExtKbd ON  kbd=0 keys=0 h:off` (amber) | Host started, no USB keyboard enumerated yet (check adapter / cable) |
| `ExtKbd ON  kbd=1 keys=N h:off` (green) | USB keyboard enumerated, `kbd=1`; `keys` is the count of received keys |
| `ExtKbd kbd=0 BLE in 11s h:off` (amber) | Entered Host automatically at boot because `pref=1`; falls back if no USB keyboard appears within 12 s (see below) |

![ExtKbd status row states and the 12-second fallback timeline](images/keycmd-manual-27-extkbd-states.webp)

*Figure 5-5: the five states of the INFO page `ExtKbd` row (redrawn with the exact on-screen colours) and what they mean; at the bottom is the 12-second fallback timeline when `pref=1` auto-enters Host at boot — enumerate a keyboard within 0–12 s and it turns green; with no keyboard at 12 s `pref` is cleared to 0 and the device reboots back to BLE + serial mode.*

- Pressing `h` to turn it on: stores `pref=1` in NVS, **stops BLE scanning and disconnects the KeyMod** (the KeyMod's BLE must now be free for the phone's KeyCmd app), starts USB Host and switches to an INFO menu page that works without a KeyMod link.
- Pressing `h` again: stores `pref=0` and **reboots automatically** back to normal BLE + USB serial mode (USB Host cannot hand the USB-C port back to serial without a reboot).

**Step 2: connect the phone's KeyCmd app to the KeyMod and type.** After the phone is connected to the KeyMod, first open the target text field from the menu (`5` AGENT → `s` to `LLM config` → `Enter` → select `API Key` → `Enter`), then type on the phone. The external keyboard is a full keyboard: letters, digits, symbols, `Enter`, `Esc`, `Backspace`, `Tab`, `Del`, space and arrows all work; `Ctrl` / `Shift` / `Alt` work as on the built-in keyboard, right `Alt` equals `Opt`, and `Win`/`Cmd` (GUI) equals the built-in `Fn` — so **`GUI+Tab` is `Fn+Tab`**, toggling menu ↔ HID passthrough (inside the menu when ExtKbd is on and there is no KeyMod link). On menu navigation pages it is fully equivalent to the built-in keyboard: `5` Agent, `w`/`s` to select, `Enter` to open/edit.

**Auto-start at boot and the 12-second fallback (anti-lockout)**: with `pref=1` every boot enters Host mode automatically. If no USB keyboard is on the USB-C port at that moment (e.g. the KeyMod is still plugged into the computer), BLE isn't scanning and the USB serial port is gone too — neither side is reachable. So there is a guard: **if no USB keyboard is enumerated within 12 s of the auto-start at boot, `pref` is cleared to 0 and the device reboots back to BLE + USB serial mode**; during those 12 s the screen shows an amber countdown. Once a keyboard has been enumerated (`kbd=1`), unplugging it later does not fall back; **turning it on manually with `h` never triggers the auto-fallback**.

**Limits and caveats**:

- While Host mode runs, the USB-C port is the Host port: **the USB-C serial console, the `llm_bridge.py` serial fallback and esptool flashing are all unavailable** (turn it off with `h` on the INFO page first, or plug USB-C back into the computer). Turning it off with `h` reboots; measured: after a warm reboot from Host mode the USB-Serial-JTAG port only re-enumerates after **physically unplugging and replugging USB-C once**.
- With ExtKbd on it is **normal** that the Cardputer itself can't scan the KeyMod: the KeyMod has only one BLE central slot, reserved for the phone app.
- On the HID passthrough page external-keyboard keys are dropped (not forwarded to the KeyMod); to type on the target host use the built-in keyboard, or let the phone KeyCmd app talk to the KeyMod directly.
- **Don't type blind on the INFO page**: there `h` is the ExtKbd switch (it reboots), `w` opens the web keyboard page, `z` pops the sleep confirmation (then `Enter` sleeps), and letters like `s`/`e`/`q` are commands. Only after entering a text field edit do letters become text input.
- Cost: the extkbd build uses ~32 KB more static RAM (98 KB → 130 KB) and ~67 KB more flash, so the heap margin with BLE + WiFi + TLS all active is smaller (serial `~extkbd` shows `heap=` / `max=`); it only drives HID keyboard interfaces that enumerate with the boot protocol.

> **Verification status (2026-12-30, real hardware + bench)**: verified — the extkbd firmware boots normally (`~extkbd` → `hw=1`); the full input path was verified with injected USB HID reports (`GUI+Tab` into the menu → `5` Agent → open LLM config, edit API URL → type `abC -=` → `Backspace` → `Esc` cancel); `~extkbd on` stores `pref=1`, stops BLE, starts Host and makes the USB-C serial port disappear (as expected), while the WiFi web keyboard stays reachable; the 12-second no-keyboard auto-fallback works ( `pref` cleared to 0, reboots to BLE mode, BLE reconnects to the KeyMod, serial recovers after one physical replug). **Not yet tested**: real-hardware enumeration of the KeyMod through an OTG adapter (the INFO page should turn green `ExtKbd ON  kbd=1`) and typing from the phone app through it into KeyCmd — that path will be verified once an adapter is physically attached.

### 5.3 Choosing between the two

- **You only want to paste WiFi passwords / API keys / SSH passwords / long tasks and only have a phone at hand**: use **5.1 phone web keyboard**. No extra hardware, included in the default firmware; requires the Cardputer to be on WiFi already (the very first WiFi setup still needs the built-in or an external keyboard).
- **You need menu keys, terminal commands, or there is no WiFi on site**: use **5.2 USB external keyboard**. Costs an OTG adapter + the `extkbd` firmware, and there is no USB serial while it is on.
- **Both can be used together** (extkbd build): Host mode doesn't affect WiFi, so the web keyboard's `/w/<token>` keeps working; but both entries live on the INFO page — `w` opens the web keyboard page, `h` toggles ExtKbd — so check which page you are on before pressing keys.

---

## 6. HID passthrough and the mouse

### 6.1 Keyboard passthrough

On the `HID PASSTHROUGH` screen (see figure 1-3), keys pressed on the Cardputer go over Bluetooth to the KeyMod, which emulates a USB keyboard for the target host. Combos such as `Ctrl`, `Opt`, `Fn`, `Shift` follow the Cardputer key positions. **How to verify**: with the KeyMod connected, put the cursor in a text editor on the target host and type a sentence on the Cardputer — if it appears, the link works.

### 6.2 Mouse control (three ways)

![Three ways to control the mouse](images/keycmd-manual-13-mouse-modes.webp)

*Figure 6-1: the three ways into the mouse layer and when each suits you.*

**Way ①: press `G0` once to latch mouse mode**

1. Press the `G0` button on the side of the case once; the big text `MOUSE LAYER` appears on screen (real screenshot in figure 6-2 below).
2. Tilt the device; the gyroscope moves the pointer.
3. `Ctrl` = left button, `Opt` = right button; `z`/`x`/`c` = left / right / middle button; `w`/`s` = wheel up / down.
4. Press `G0` again to leave; `Fn+Tab` back to the menu also leaves it.

**Way ②: quick double-click `G0` to centre the pointer**

- Press `G0` twice quickly to send an absolute mouse report that snaps the pointer to the centre of the target's screen (works on Windows; macOS ignores absolute mouse reports — that's OS behaviour). It does not change the mouse-mode latch state.

**Way ③: hold `Fn+Ctrl` (or hold `Opt`) for a temporary mouse layer**

- While held: `;` `,` `.` `/` (the Fn-layer arrow keys) move the pointer, tilting the device also moves it; `z`/`x`/`c` click; `w`/`s` scroll the wheel.
- Releasing the keys immediately returns to normal typing — no mode switch needed, handy for a quick pointer nudge.

![Mouse layer real screenshot](images/keycmd-manual-shot-mouse-layer.webp)

*Figure 6-2: real mouse-mode screenshot: the top shows `KM -55dB`, big text `MOUSE LAYER`, and the hint `Ctrl:L  Opt:R  z/x/c:left/mid/right  w/s:wheel` below.*

### 6.3 Sensitivity and direction (advanced)

Type these commands in the serial console (stored in NVS, persistent across reboots):

```text
~gyro sens <1-100>     set sensitivity (default 14 px/degree)
~gyro inv x            flip the X axis
~gyro inv y            flip the Y axis
```

---

## 7. MACRO: macros

![Macro flow and syntax](images/keycmd-manual-14-macro-flow.webp)

*Figure 7-1: the load, select, run and maintain flow for macros, plus an example script and common syntax.*

**Running a built-in macro, step by step**:

1. Press `Fn+Tab` for the menu, then `2` for the `MACRO` page.
2. Move the selection with `w`/`s` (two built-in macros: `hello`, `terminal`).
3. Press `Enter` to run; a progress bar shows the steps executing.
4. To abort press `x`; press `l` to reload scripts; press `t` to run the self-test.

**Using your own scripts**: insert a FAT32 microSD card into the Cardputer, create a `/macros/` directory on it and save scripts as `*.txt` (e.g. `/macros/hello.txt`); after pressing `l` to reload they appear in the list. Without a card only the built-in macros are available. (Note: the microSD read path is implemented but has not yet been tested with a card in a real sample.)

**Macro syntax** (one command per line, lines starting with `#` are comments):

```text
# Example: open a terminal and type a command
key ctrl+alt+t
delay 800
type echo hello from keycmd
key enter
```

| Syntax | Effect |
| --- | --- |
| `type <text>` | Type ASCII text |
| `key <combo>` | Press one key: `key enter`, `key ctrl+alt+t`, `key shift+f5` |
| `down <modifier>` / `up <modifier>` | Hold / release Ctrl, Shift, Alt, GUI |
| `delay <ms>` | Wait |
| `mouse move <dx> <dy>` | Move the mouse relatively |
| `mouse click left\|right\|middle` | One click (also `mouse down` / `mouse up`) |
| `wheel <n>` | Scroll the wheel (positive up, negative down) |
| `media <name>` | Media keys: `volup`, `voldown`, `mute`, `playpause`, `next`, `prev`, `stop`, `brightup`, `brightdown`, etc. |

---

## 8. INFO: status, media keys and back to M5Launcher

![INFO page annotations](images/keycmd-manual-15-info-annotated-v2.webp)

*Figure 8-1: real INFO page screenshot with numbered descriptions.*

| No. | Display | Description |
| --- | --- | --- |
| ① | `KeyMod fw6  USB:ON  LED:0/0/0` | KeyMod firmware version, target USB state and LED state, as reported by the KeyMod |
| ② | `BLE-Eth v1 c2 f246 [Tun SSH Ack Win]` | BLE-Eth capability tuple: version, max connections, max fragment, four capability flags; SSH depends on it — if missing, update the KeyMod firmware |
| ③ | `Saved target 192.168.20.2:22 OFF` | Saved default SSH target and port; the trailing OFF is the current state |
| ④ | `BLE bond : 1 / 8 slot(s) used` | Used / total BLE pairing slots; press `s` to query again |
| ⑤ | `ECM IP : press e to query` | Press `e` to query BLE-Eth network link info |
| ⑥ | Bottom three hint lines | Line 1: `s` pairing slots, `e` BLE-Eth info, `-`/`=` volume down/up, `0` mute; line 2: `p` play/pause, `[`/`]` previous/next track, `k`/`j` brightness up/down; line 3: `h:ext` toggles the USB external keyboard (extkbd build), `w:web kbd` opens the phone web keyboard page, `z:sleep->launcher` deep-sleeps for 2 s then wakes into the M5Launcher bootscreen (see 8.1) |
| ⑦ | `ExtKbd OFF h:toggle USB host` | External keyboard (USB Host) status row: `OFF` not on; `ON kbd=1 keys=N` USB keyboard enumerated; `ON kbd=0` not enumerated yet; boot countdown `ExtKbd kbd=0 BLE in Ns`; default firmware shows `ExtKbd n/a (extkbd build)` (see 5.2) |
| ⑧ | `Web keyboard (phone browser)` | The web keyboard page shown full-screen after pressing `w`: large IP and `/w/<token>`, request counters, currently focused text field; press `w` or `Esc` to return (see 5.1) |
| ⑨ | `Sleep -> M5Launcher` confirmation | Amber-bordered confirmation box after pressing `z`: `2 s black, then the Launcher bootscreen appears.`, `Enter: sleep   Esc: cancel`, footer `deep sleep 2 s -> wake into Launcher`; press `Enter` to sleep, `Fn+Esc` or any other key cancels (see 8.1) |

Press `1`–`5` to jump directly to another page; in menu mode these media keys only affect the target host and do not change the Cardputer's own volume. `h` only works on the extkbd firmware; `w` (web keyboard page) and `z` (deep-sleep back to the bootscreen) exist in both builds.

### 8.1 Back to M5Launcher: the deep-sleep entry (new 2026-12-30)

![Back to M5Launcher: deep-sleep entry on the INFO page](images/keycmd-manual-32-sleep-launcher.webp)

*Figure 8-2: on the INFO page press `z` → `Enter`; after 2 s of deep sleep the device wakes, passes through the M5Launcher bootscreen and either enters the Launcher menu or returns to KeyCmd automatically. ① The confirmation box is a real screenshot; ② the sleeping screen and ③ the bootscreen are redrawn from the on-screen text and serial output (not photographs); at the bottom is the measured serial log of `~sleep 1500`.*

**Why it is needed**: the M5Launcher bootscreen is shown by the Launcher's boot hook only on **power-on** or **wake from deep sleep** (reset reason 12, `ESP_RST_DEEPSLEEP`); an ordinary reboot from inside KeyCmd (serial `reboot`, or the reboot triggered by toggling ExtKbd with `h`) is a soft reset, so the Launcher does not appear and the device goes straight back to KeyCmd (see section 11 and the FAQ). To get into the Launcher menu to install or switch apps you used to have to unplug and replug USB-C to power-cycle; now two keypresses on the INFO page do it.

**How to use it (both firmware builds)**:

1. `Fn+Tab` for the menu → press `3` for the INFO page.
2. Press `z`; an amber-bordered confirmation box `Sleep -> M5Launcher` pops up (figure 8-2 ①). Press `Enter` to proceed; press `Fn+Esc` (or any other key) to cancel and return to the INFO page.
3. After `Enter` the screen shows `SLEEPING...`; after about 0.35 s the backlight turns off (the screen looks completely black) and 2 s later the timer wakes the device. The serial port first prints `[sleep] 2000 ms -> deep sleep; wake is a deep-sleep reset (M5Launcher bootscreen)`; the USB serial port disappears during deep sleep and re-enumerates after wake-up.
4. Wake-up is a **deep-sleep reset**: route A (with M5Launcher) therefore passes through the Launcher bootscreen first (figure 8-2 ③). What you press during those 5 seconds decides what happens:

| Within the 5 s bootscreen | Result |
| --- | --- |
| Press `Enter` or `G0` (side button) | Enters the **Launcher menu**: `w`/`s` select an app, `Enter` starts it; you can also upgrade KeyCmd or install other apps here |
| Press a digit `1`–`9` | Starts the app in that slot directly (when several apps are installed) |
| Press any other key | With a single app installed (usually just KeyCmd) it starts straight away; with several apps an app picker appears |
| Press nothing | After 5 s the current boot entry starts automatically, i.e. KeyCmd in the `keycmd` slot |

**Route B (standalone)** has no Launcher: after wake-up it goes straight back to KeyCmd, which is the same as a reboot.

**Measured (2026-12-30, M5Launcher 3.1.0, default and extkbd builds)**:

| Item | Result |
| --- | --- |
| Deep-sleep trigger → serial `[sleep] ...` | Printed immediately (`1500 ms` for `~sleep 1500`) |
| Wake-up → bootscreen first line `Press the button to enter the Launcher!` | About 1.06 s (measured with `~sleep 1500`) |
| Bootscreen window | 5 s (`bootTimer` defaults to 4); during the window `Press the button to enter the Launcher!` is printed again about every 0.5 s |
| No key pressed → back to KeyCmd | About 6.5 s; the serial port shows `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12` and `[boot] KeyCmd v1.0.0 (default build)` (`(extkbd build)` for the extkbd image) |
| Entering the Launcher menu | Verified on the bench rig: sending the serial command `nav SelPress` about every 150 ms from the moment the first bootscreen line appears enters the menu and stays there (shows `Type 'help' for Serial commands.`, `Backing: Folder = /`) without auto-booting after 5 s; pressing `Enter`/`G0` on the device follows the same `SelPress` path (`check(SelPress)`), not yet pressed by hand |
| Settings and reconnection | NVS preserved (WiFi / LLM / SSH profiles / pairing); after wake-up KeyMod reconnects automatically (`[km] bonding done ok=1`) |

**Notes**:

- `z` only works on the INFO page in menu mode; on the HID passthrough page `z` just sends the letter `z` to the target host.
- During deep sleep the backlight is off and the panel keeps the last frame, which is why the screen looks black; after wake-up brightness returns to normal (70).
- The USB-C serial port disappears during deep sleep and re-enumerates after wake-up: serial tools on the computer / `lc_upload.py` / bench scripts have to reopen the serial port (on macOS the device name may change; check `ls /dev/cu.usbmodem*`).
- Bench scripts that want to enter the Launcher menu on the bootscreen: the serial command `nav SelPress` is level-triggered and the Launcher's input task clears the flag about every 75 ms, so sending it once or in a quick burst usually does nothing; repeat it as in the table above. On the device simply press `Enter` or `G0`.
- The serial console has an equivalent command `~sleep [ms]` (default 2000 ms, range 200–60000) that deep-sleeps directly without a confirmation box; bench tests use something like `~sleep 1500` to shorten the black-screen time, see section 12.

---

## 9. SSH: terminal over the KeyMod BLE-Eth tunnel

![SSH flow and terminal operation](images/keycmd-manual-16-ssh-flow.webp)

*Figure 9-1: the SSH connection flow, the terminal key quick reference, and a real screenshot of the local echo terminal.*

**Prerequisite**: KeyMod firmware that supports the BLE-Eth tunnel (otherwise it shows `SSH unavailable — KeyMod fw lacks BLE-Eth tunnel (reply 0xD0). Update KeyMod firmware for SSH.`), and sshd running on the target host (or somewhere reachable on the network). Only password authentication is supported; key login is not.

### 9.1 Filling in the connection details (the form has 7 rows)

![SSH form annotations: Prof and OS rows](images/keycmd-manual-28-sshprof-form-annotated.webp)

*Figure 9-2: SSH form annotations (real screenshot, demo profile 10.0.0.x). ① top status `ready`; ② the `Prof` row = the profile currently being edited; ③ the four text boxes `Host / Port / User / Pass`; ④ the `OS` row = target OS type (Enter cycles); ⑤ the `Connect` row = one-key connect; ⑥ the footer key hints change with the selected row.*

1. Press `Fn+Tab` for the menu, then `4` to switch to the `SSH` page. From top to bottom the form is **six rows `Prof / Host / Port / User / Pass / OS` + the `Connect` row**; the first row `Prof` shows "current profile number/total  user@host".
2. Use `w`/`s` to select a row; `Enter` does different things per row:
   - **Host / Port / User / Pass**: enter editing (`Enter` finishes, `Fn+Esc` cancels and restores, `Backspace` deletes a character). Changes are written back to the current profile and saved to NVS when you press `Enter` to confirm, so they are still there at the next power-on.
   - **OS**: not a text box; each press of `Enter` cycles the target OS type: `Linux → Windows → macOS → BSD → Other → Linux`, with the current value shown in green.
   - **Prof**: opens the profile list (see 9.2); **Connect**: connects directly.
   - Defaults: Host `192.168.20.2`, Port `22`, User `root`, Pass empty, OS `Linux`.
3. Select `Connect` and press `Enter`, or press `c` on the page to start the connection.
4. Local echo test: press `o` on the SSH page; no KeyMod is needed, it enters a purely local terminal for self-testing (see the lower left of figure 9-1). Note that it closes any existing SSH session first.
5. When the password is long and complex, don't peck it out on the thumb keyboard: use the phone web keyboard from section 5 (`field:` shows `SSH password`) or the USB external keyboard. The `Prof` and `OS` rows are not text boxes, so just use the built-in keyboard to switch them.

> The password is stored in plain text in the device NVS (common ESP32 practice); look after the device.

### 9.2 SSH profiles: multiple accounts + target OS type (new 2026-12-30)

One Cardputer often has to reach several machines: the Mac mini at home, a Linux server in the lab, a Windows box, a router... The SSH page used to store only one set of credentials, so every change of machine meant filling it all in again. Now the SSH page can **store up to 8 profiles**, each holding `Host / Port / User / Pass` and a **target OS type**; press `p` (or use the `Prof` row) to open the list and switch or connect in one go. The old single configuration automatically becomes profile 1 after the upgrade — nothing to re-enter.

**First look at the four-step flow (figure 9-3)**: go to the SSH page → press `p` to open the profile list → `w/s` select a profile, `Enter` connects → to change it press `e` to go back to the form, then `Enter` on the `OS` row cycles the OS type.

![SSH profiles four-step flow](images/keycmd-manual-29-sshprof-steps.webp)

*Figure 9-3: the SSH profiles four-step flow (real screenshots + numbered hints; follow the ①→②→③→④ arrows; screenshots use the demo profile 10.0.0.x). ① Press `4` for the SSH page and `w/s` to select the `Prof` row; ② press `p` (or `Enter`) to open the `SSH profiles` list; ③ `w/s` select a profile, `Enter` or `c` connects to it directly; ④ `e` loads it into the form for editing; select the `OS` row and press `Enter` to cycle the target OS type (Linux → Windows in the figure).*

#### The profile list (opened with `p`)

![SSH profile list annotations](images/keycmd-manual-30-sshprof-list-annotated.webp)

*Figure 9-4: SSH profile list annotations. ① Title `SSH profiles 7/8` = 7 stored / 8 maximum; ② `p/Esc:back` at the top right returns to the form; ③ each row `number user@host[:port]` (port 22 is omitted); ④ green text on the right = target OS type; ⑤ the `>` highlighted row is the cursor; ⑥ footer key hints (before deleting it turns amber: `Press d again: delete #N`).*

| Key | Where | Effect |
| --- | --- | --- |
| `w` / `s` | Form / list | Move the cursor; in the list it cycles, paging automatically beyond 6 entries |
| `Enter` | Form | `Prof` row opens the list · `OS` row cycles the OS type · `Host/Port/User/Pass` starts editing · `Connect` row connects |
| `Enter` or `c` | List | Select and connect that profile (also makes it the current profile and switches to the terminal view) |
| `e` | List | Load the selected profile into the form and make it current (returns to the form page where you can keep editing) |
| `n` | List | Copy the current form into a **new profile** (the form then shows the new profile; edit it and connect); when 8 exist it shows `Profiles full (8)` |
| `d` twice in a row | List | Deletes the selected profile only if pressed twice within 3 s: the first press shows `Press d again: delete #N` in the footer, the second deletes it and shows `Deleted #N` |
| `p` / `Esc` | Form / list | In the form opens the list; in the list returns to the form |
| `c` | Form | Connect using the current profile (same as selecting the `Connect` row and pressing `Enter`) |
| `o` | Form | Local echo self-test (no KeyMod needed, but closes any existing SSH session first) |

> Pressing `Enter`/`c` on a profile in the list also makes it the "current profile" and writes it back into the form (the `Prof` row and Host/Port/User/Pass/OS all switch to it) — so a profile you have connected to before can be reconnected later just by pressing `c`.

#### Target OS type (Linux / Windows / macOS / BSD / Other)

- On the form's `OS` row, `Enter` cycles: `Linux → Windows → macOS → BSD → Other → Linux`; the green label on the right of the list is this value (stored in NVS as `linux / win / mac / bsd / other`).
- Its purpose is to **tell the Agent planner what system this machine runs**: the current profile's `user@host:port (OS: label)` is sent to the model as part of the prompt on connect, so that `ssh` steps write commands in that system's syntax (e.g. `pbcopy` on macOS, PowerShell/cmd syntax on Windows). **Typing commands by hand in the terminal is unaffected**, and it does not affect whether the connection works.
- The single SSH configuration saved by an older version automatically becomes profile 1 after the first upgrade, with OS defaulting to `linux`; change it to match the real system (e.g. `macOS` for a Mac mini).

#### Where it is stored and when it is saved

- Profiles live in the device NVS namespace `kmprof` (each with a set of `host/port/user/pass/os`; strings are truncated to 40 characters, an invalid port falls back to 22) and **survive reboots**; they share the same NVS partition as the WiFi / LLM settings. The original single form (`sshHost/sshPort/sshUser/sshPass` in `kmcomp`) keeps being kept in sync with the current profile's values.
- **Saved as soon as you change it**: confirming a field with `Enter`, cycling the `OS` row, selecting a profile in the list and creating one with `n` all write back immediately and print `[sshprof] update …` / `[sshprof] add …`; there is no separate "save" button. Cancelling halfway through an edit with `Fn+Esc` restores the old value and leaves the profile unchanged.
- Like other settings, the password is **stored in plain text in NVS**; the UI always shows `******` and the input is only visible while editing. Profiles are stored on this Cardputer only and are never uploaded with WiFi / LLM requests.
- Serial debugging: the `~sshprof` family of commands in section 12 prints the profile list (showing only password lengths) and can add / select / delete / change OS / clear. To save SSH credentials without the keyboard, use `~sshprof add <host> <port> <user> <pass|-> [linux|win|mac|bsd|other]` followed by `~sshprof sel <i>`: that creates a real profile, and at boot the active profile overrides the form (the single-letter `H <host> <port> <user> [pass]` command only writes the form values).

#### extkbd firmware: WiFi automatically "steps aside" when connecting SSH

![Profile keys, OS types and the extkbd WiFi hand-over](images/keycmd-manual-31-sshprof-keys-os-extkbd.webp)

*Figure 9-5: left: key quick reference and storage notes for the form / list; top right: the 5 target OS labels with their ids; bottom right: the timeline of WiFi automatically stepping aside when the extkbd build connects SSH (session init fails → WiFi stops → wait ~2 s and retry → connected → WiFi restored automatically when the session ends).*

The extkbd firmware adds the USB Host stack (about 33 KB more static RAM), so with WiFi on only about 37 KB of heap is left, while libssh2 needs ~36 KB of heap to set up a session, and requesting it directly fails. So when you press `c` (or `Enter` on Connect), if `libssh2` fails to allocate, the extkbd build **stops WiFi automatically** (the phone web keyboard pauses), waits up to about 2.5 s for the driver and web server to release their buffers, and tries once more — measured to work, with the log showing `[ssh] session_init ok: free=68880 maxblock=28660 (wifi dropped)` while connected. When the session ends (`o` closes it, the remote `exit`, or a disconnect) WiFi is restored automatically and the web keyboard listens again (`/w/<token>` may change to a new value — check the INFO page). **The default build has enough heap headroom (~67 KB), needs no hand-over, and can use the WiFi web keyboard and SSH at the same time.** When either build fails it reports `Low RAM for SSH` in the status bar.

> **Verification status (2026-12-30, real hardware + bench)**: verified — the first upgrade automatically migrates the old form to profile 1 (`n=1 active=0`, password length preserved); adding up to 8 works and a 9th shows `Profiles full (8)`; list scrolling / selecting / `e` loading / `n` copying / `d` twice to delete / `OS` cycling / `Esc` cancelling a Host edit without changing the profile all pass; profiles and the current profile survive a hard reset (`[sshprof] load n=1 active=0`); the default build on real hardware connects to `<user>@192.168.20.2` (macOS zsh) successfully and the OS label is passed along in the Agent prompt; the extkbd build was measured doing "stop WiFi → retry → Connected → restore WiFi and resume web keyboard listening after closing". **Not yet tested**: operating the list with real fingers on the device (so far verified with bench key injection), and the end-to-end effect of the Agent generating `ssh` commands for Windows / BSD targets.

### 9.3 Connecting and terminal operation

1. After starting a connection the top status shows in order: `SSH:tunnel…` → `SSH:handshake` → `SSH:auth` → `SSH:opening` → `SSH:CONNECTED`.
2. The terminal screen is 40 columns × 15 rows and supports VT100/ANSI (16 colours, cursor, clear screen, alternate screen, etc.; `vim`/`htop` work); 256-colour/true colour is mapped to the nearest colour automatically; the main screen keeps the last 128 lines of history.
3. Normal keys go straight to the remote shell; `Ctrl+]` hides the terminal view but keeps the session; `Fn+Esc` cancels the connection / closes and returns to the form.
4. **Scrollback**: `Opt+↑/↓` or `Opt+w/s` scroll line by line, `Opt+←/→` or `Opt+a/d` page up/down, `Opt+Enter` jumps back to the latest output (new output also returns to the bottom automatically); while scrolled back there is an amber scrollbar on the right.
5. **Opt mode switch**: the default is `scroll` (Opt acts as the scroll key); in the terminal view `Fn+Opt` switches to `remote` mode, where Opt is sent to the remote as the Alt key (e.g. `Opt+arrow keys`, `Opt+Enter`) and the top bar shows `O>R`; a reboot restores `scroll`.

### 9.4 Local echo self-test

Press `o` on the SSH page to enter the local echo terminal (no KeyMod needed); type these commands and press `Enter`:

| Command | Effect |
| --- | --- |
| `help` | Show help |
| `status` | Show terminal status |
| `clear` | Clear the screen |
| `echo <text>` | Echo a line of text |

Press `Fn+Esc` to close it and return to the SSH form.

---

## 10. AGENT: AI planning and execution + voice input + configuration

### 10.1 How it works

![Agent flow](images/keycmd-manual-17-agent-flow.webp)

*Figure 10-1: the flow from entering a task to the execution summary, plus the four step types and the fault-tolerance mechanisms.*

You give a task (by typing or speaking) → the LLM returns a JSON plan (a title + several steps) → you confirm it on the Plan page → KeyCmd executes step by step → per-step status and a result summary `Summary: N/M OK` are shown. There are four step types:

| Type | Effect |
| --- | --- |
| `type` | Type text directly with the HID keyboard |
| `macro` | Run a macro (see section 7) |
| `ssh` | Execute a command in the connected SSH shell (if not connected it reports an error and skips) |
| `ping` | Network probe |

If the model reply is invalid or the model is unreachable, KeyCmd falls back to the local rule planner (marked `local fallback` on the page) instead of hanging; press `v` to see the specific error.

### 10.2 Sending your first task, step by step

![Agent task input real screenshot](images/keycmd-manual-shot-agent-task.webp)

*Figure 10-2: real screenshot of the Agent input page: after selecting Task and pressing `Enter`, type directly; the cursor `_` appears after the text.*

1. Press `Fn+Tab` for the menu, then `5` to switch to the `AGENT` page.
2. Use `w`/`s` to select `Task`, press `Enter` to edit, type the task text (ASCII, up to 90 characters; e.g. `open terminal`), press `Enter` to finish; `Fn+Esc` cancels and restores, `Backspace` deletes. For a longer task, type it with the phone web keyboard or an external keyboard from section 5.
3. Press `p` (or select `Plan with LLM` and press `Enter`) to start planning. While planning, the model's reply is shown live full-screen (the JSON is rendered into `[plan] title + steps` as it arrives; in USB bridge mode it streams character by character, while WiFi direct shows it all at once after the full reply is received).
4. **Plan page**: shows the source (`LLM mock` / `LLM <model name>` / `local fallback`) and up to 8 steps. Press `Enter` or `y` to approve and run, `n` to cancel back to the input page.
5. **Running and done**: step statuses are shown one by one; at the end `Summary: N/M OK` and the model's summary appear, with failed steps marked with the reason.
6. On the Plan / Running / Done / any page, `v` opens the raw LLM reply viewer (`w`/`s` scroll, `Fn+Esc` returns); after finishing, `Enter` starts a new task and `c` opens LLM config.

### 10.3 LLM / STT configuration (Agent → LLM config)

![Agent network paths and the 6 config fields](images/keycmd-manual-18-agent-config.webp)

*Figure 10-3: the two paths — WiFi direct and USB bridge — and the six fields of LLM config.*

![LLM config real screenshot](images/keycmd-manual-shot-llm-config.webp)

*Figure 10-4: real screenshot of the LLM config page (the LAN host in the API URL is masked, the Key is shown as asterisks).*

**Configuring it once, step by step**:

1. On the Agent input page select `LLM config` and press `Enter` (or press `c` when done).
2. Use `w`/`s` to select a field, press `Enter` to edit, press `Enter` to finish; `Fn+Esc` cancels and restores, `Backspace` deletes a character. For long strings such as the API Key or STT Key, paste them with the phone web keyboard from section 5, or type them on an external keyboard.
3. The meaning of the six fields:

| Field | What to enter |
| --- | --- |
| API URL | An OpenAI-compatible `chat/completions` URL, e.g. `https://…/v1/chat/completions`. Keep `mock` to use the local simulator without touching the network |
| Model | Model name, e.g. `deepseek-…`, `gpt-…` |
| API Key | API key for the chat model (shown as asterisks) |
| STT URL | Speech-to-text URL; left empty it shows `(auto)`, which automatically replaces `/chat/completions` in the API URL with `/audio/transcriptions` |
| STT Model | Speech-to-text model; left empty it defaults to `whisper-1` (you can also enter a model your provider supports, e.g. `FunAudioLLM/SenseVoiceSmall`) |
| STT Key | Speech-to-text API key; left empty it shows `(use API Key)` and reuses the chat API key |

4. Use `w`/`s` to move to `[ Save & back ]` and press `Enter` to save to NVS and return; after saving, the source in the lower right changes from `mock` to `endpoint`.

> **Without the keyboard (serial console)**: `L <url> <model> <key>` writes the three chat fields to NVS in one line, and `Z <stturl|-> <sttmodel> <sttkey|->` does the same for the STT fields (`-` leaves a field empty). Send the whole line at once; `U` reads the values back (key length only, never the key). See section 12.

### 10.4 WiFi configuration (Agent → WiFi config)

![WiFi config real screenshot](images/keycmd-manual-shot-wifi-config.webp)

*Figure 10-5: real screenshot of the WiFi config page (SSID and IP masked).*

1. On the Agent input page use `w`/`s` to select `WiFi config` and press `Enter` (the row itself shows the current state: IP, `connecting`, `off` or `not set`).
2. Use `w`/`s` to select `SSID` or `Password`, press `Enter` to edit, press `Enter` to finish; `Fn+Esc` cancels and restores. **Note**: the first time you configure WiFi the web keyboard does not work yet (it depends on WiFi itself), so use the built-in keyboard, or set up the USB external keyboard from 5.2 first; once WiFi is connected, later password changes can be pasted with the web keyboard from 5.1.
3. Select `[ Save & connect ]` and press `Enter` to save and connect immediately; the `status:` line on screen shows live state (e.g. `on <IP> rssi=-NNdBm`, `connecting`, `off`).
4. It takes effect immediately after saving and connects automatically at every boot; **saving with an empty SSID turns WiFi off**, and planning / voice then go over the USB bridge.

**The two network paths** (see figure 10-3):

- **WiFi direct (preferred)**: once the Cardputer is on WiFi and has an IP, planning and voice requests are sent over HTTPS by the device itself; no computer needed.
- **USB bridge (fallback)**: when WiFi is not configured or is off, connect the computer over the USB-C cable and run on the computer:

```sh
python3 cardputer-keymod/tools/llm_bridge.py --port /dev/cu.usbmodem21101
# add --mock for simulated replies; add --no-stream to turn off streaming
```

The bridge on the computer sends the actual requests; only USB bridge mode streams character by character.

### 10.5 Voice input

![Voice input flow](images/keycmd-manual-19-voice-flow.webp)

*Figure 10-6: the whole voice input flow from recording to automatic planning, and error handling.*

1. On the Agent input page select `Voice input (mic)` and press `Enter`, or just press `m` to start recording.
2. The screen shows a red `Listening... (mic)`, the elapsed time (`X.Xs / 12s`) and a volume level bar; speak clearly towards the Cardputer microphone (the mic gain is already turned up, so a normal distance is fine).
3. Press `Enter` (or `m`) to stop; it stops automatically after at most 12 seconds; `Fn+Esc` cancels.
4. `Transcribing...` is shown; a few seconds later the recognised text is filled into the `Task` field automatically and planning starts straight away; if the transcript is empty or fails, it returns to the input page with a message.
5. The bottom of the recording / transcription screen says whether it goes over `wifi` or `usb` (the host bridge).
6. If it reports HTTP 401 or `Token is invalid`, the STT Key is invalid; enter the STT Key again in `LLM config`.

---

## 11. Upgrading and restoring firmware

![Firmware upgrade and restore](images/keycmd-manual-20-upgrade-official.webp)

*Figure 11-1: upgrade steps and notes for each of the two installation routes.*

**Route A (with M5Launcher)**: measured on this device (official 3.1.0):

1. Power-cycle (unplug and replug USB-C) so the Launcher bootscreen appears (or on KeyCmd's INFO page press `z` → `Enter` to deep-sleep and wake back into the bootscreen, see 8.1; if you see the app list you can pick the new firmware directly in WUI/SD).
2. Run the overwrite upload command (run it the moment the bootscreen appears; the script presses keys itself to enter the menu):
   ```sh
   python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
   ```
3. When you see `device: OK flashed, rebooting` it restarts automatically into KeyCmd. Launcher 3.1.0 also supports "update into this slot" for a firmware with the same name from the app list, with the same effect (it reuses the same `keycmd` slot, no new slot is created).
4. If you are installing the extkbd build, replace the filename in the command with `dist/keycmd-extkbd-app.bin` (still `--mode overwrite`; it now also fits the official 1.9 MB slot, shares the same `keycmd` slot with the default build, and switching simply overwrites it).

**Route B (standalone)**: flash the new `dist/keycmd.bin` to `0x0` again (or `pio run -t upload`); after reboot it goes straight into KeyCmd; for the extkbd build use `dist/keycmd-extkbd.bin`. Both builds can be swapped at will; the settings in NVS (`0x9000`) are kept.

**Restoring and notes**:

- **Settings are kept**: neither upgrade erases `nvs` (0x9000, 20 KB), so WiFi, LLM/STT configuration, SSH accounts, pairing PIN and BLE pairing all remain. Measured: after installing/upgrading with the official Launcher, the 17 `kmcomp` entries in NVS were preserved as they were; the Launcher only added its own `l_apps/keycmd`, `l_bonds/owner=keycmd` and `launcher/last_app` records.
- **Forgotten KeyMod pairing**: type `~forget` in the serial console (or clear the pairing on the KeyMod side and scan again).
- **External keyboard switch**: stored in NVS as `kmcomp/extKbd` (`pref=1` enters Host mode automatically at boot; if no USB keyboard is enumerated within 12 s it clears back to 0 and reboots into BLE mode, see 5.2).
- **Not recommended** to write the `keycmd` slot directly with esptool (the address is assigned dynamically by the Launcher, currently `0x170000`): that bypasses the Launcher's slot bookkeeping and BLE pairing custody; for day-to-day use go through `lc_upload.py` (or WUI / SD install). Both app-only images now fit the Launcher's default slot, so installing or switching builds through the Launcher is all you need.
- **Switching to standalone**: writing the whole `dist/keycmd.bin` to `0x0` overwrites the partition table, so the Launcher layout and the `keycmd` slot disappear (NVS settings are kept, but to go back to route A you must reflash the official Launcher and reinstall KeyCmd).

---

## 12. Advanced: serial console (debugging / screenshots / script injection)

![Serial console example](images/keycmd-manual-23-serial-console.webp)

*Figure 12-1: actual serial console output (`~mem`) and common commands; open the Cardputer's USB-C virtual serial port with any serial tool at 115200 8N1; normal use can ignore this.*

Common commands:

| Command | Effect |
| --- | --- |
| `i` / `j` / `U` | Print connection and pairing info / SSH state / LLM and STT config mode (`U` does not print keys) |
| `R` | Disconnect and rescan for the KeyMod |
| `b` / `S` / `D` | Run the built-in `hello` macro / print SD state and the macro list / remount the SD card |
| `L <url> <model> <key>` / `Z <stturl\|-> <sttmodel> <sttkey\|->` | Write the LLM / STT configuration straight to NVS from a single serial line — an alternative to typing long API keys on the device (`-` leaves an STT field empty; verified on hardware 2026-12-31). `U` prints the stored values back, with key lengths only |
| `o` | Offline terminal self-test (same as pressing `o` on the SSH page) |
| `M` | Toggle the SSH Opt mode (same as `Fn+Opt`) |
| `~mem` | Print memory / heap info |
| `~shot` | Dump the current screen framebuffer; combine with `python3 tools/cardputer_bench.py shot out.png` to save it as a PNG |
| `~wifi` | Show WiFi state; `~wifi off` turns it off; `~wifi save <ssid> <pass>` saves and connects |
| `~forget` | Clear this device's Bluetooth pairing with the KeyMod |
| `~gyro sens <1-100>` / `~gyro inv x\|y` | Adjust gyro mouse sensitivity / flip an axis |
| `~<key>` | Simulate a keypress, e.g. `~enter`, `~fn+tab`, `~g0` |
| `a` / `f` / `v` / `d` / `p` / `m` | Test key, volume ±, mute, play, pointer +60 px |
| `H <host> <port> <user> [pass]` / `=` / `A` `B` `G` `E` `g` | Write the SSH target / type a line into the connected SSH session / Agent plan, approve and status tests |
| `~webkbd` | Web keyboard server state: `running ip port token url ctx len queued chars keys req rej heap max`; `~webkbd type <text>` and `~webkbd key enter\|esc\|bs\|tab\|del\|up\|down\|left\|right` go through the same injection path as the phone web page (rejected if no text field is focused); `~webkbd clear` empties the queue |
| `~extkbd` | External keyboard state: `pref started enum mounted sim hw reports keys queued heap max`; `~extkbd on\|off` is the same as pressing `h` on the INFO page (`on` starts USB Host and makes the USB-C serial port disappear); `~extkbd sim on\|off` opens only the input path without starting Host, handy for bench tests; `~xreport <mods> [k0..k5]` injects a USB HID boot report to simulate an external keyboard (e.g. `~xreport 08 2B` = GUI+Tab, `~xreport 00 22` = `5`, `~xreport 00` = release all) |
| `~sshprof` | SSH profiles: `~sshprof` prints `n active max view sel os` and each `i user@host:port os=… passlen=…` (`*` marks the current profile; passwords are never printed); `~sshprof add <host> <port> <user> <pass\|-> [linux\|win\|mac\|bsd\|other]` adds one; `~sshprof sel <i>` selects and makes it current; `~sshprof os <i> <os>` changes the target OS; `~sshprof del <i>` deletes one; `~sshprof clear` clears all |
| `~sleep` | Deep-sleeps and wakes after the given milliseconds, with no confirmation box: `~sleep` uses the default 2000 ms, `~sleep <ms>` accepts 200–60000. It first prints `[sleep] <ms> ms -> deep sleep; wake is a deep-sleep reset (M5Launcher bootscreen)`, then the USB serial port drops and re-enumerates after wake-up. Same as pressing `z` → `Enter` on the INFO page: on route A wake-up goes through the 5-second M5Launcher bootscreen (see 8.1), on route B it returns straight to KeyCmd |

> When writing to the serial port from a host, open it with `dtr=False, rts=False`; `~shot` renders the current page and sends the framebuffer back over the serial port.
> While ExtKbd Host mode is active the USB-C port is a Host and there is no serial port, so none of the commands above are available — press `h` first to turn ExtKbd off (it reboots), then connect the serial port.

---

## 13. FAQ

![Troubleshooting card](images/keycmd-manual-21-troubleshoot.webp)

*Figure 13-1: a symptom-to-answer troubleshooting card; the text below explains in more detail.*

**Typing does nothing / keys select menu items instead?** You are in menu mode. Press `1` (or `Fn+Tab`) to return to HID passthrough; also confirm the top bar shows `KM -xxdB` with the green dot lit.

**Can't reach the menu or change WiFi and LLM settings without a KeyMod connected?** Fixed: on the `Select KeyMod` scan page `Fn+Tab` opens the menu directly (footer `Fn+Tab:menu`) without a KeyMod link; automatic scanning continues in the background.

**Typing WiFi passwords, API keys or SSH passwords is too painful?** Use either of the two ways in section 5: the phone web keyboard (press `w` on the INFO page, open `http://<IP>/w/<token>` on the phone; included in the default firmware) or the USB external keyboard (press `h` on the INFO page; needs the extkbd firmware).

**Phone web page won't open / shows `no text field focused` / returns 403?** Match your case: ① won't open — the phone and the Cardputer must be on the same LAN, and the Cardputer must have an IP (if the web keyboard page shows `WiFi: off` / `connecting...` it is not online yet; `web kbd server NOT listening` means the server did not start — check `[webkbd]` in the serial log); ② `no text field focused` — first press `Enter` on the Cardputer so a text field is being edited (`field:` is no longer `none`); ③ 403 — the token in the URL is wrong; it changes on every reboot, so trust the `/w/<token>` shown on the Cardputer screen.

**After turning on ExtKbd the computer can't find the serial port / the phone can connect to the KeyMod but the Cardputer can't / does the web keyboard still work?** All normal for Host mode: the USB-C port has become a Host, so the serial port, flashing and `llm_bridge.py` serial mode are unavailable; BLE scanning stops in order to leave the KeyMod's BLE to the phone app, so the Cardputer itself can't see the KeyMod; the WiFi web keyboard is unaffected. How to get back: press `h` on the INFO page (saves `pref=0` and reboots); if boot auto-entered Host mode but no USB keyboard was enumerated within 12 s, it clears `pref` automatically and reboots back into BLE mode; if the computer still can't see the serial port after the reboot, unplug USB-C, wait 1 s and plug it back in.

**External keyboard keys do nothing?** Look at the `ExtKbd` row on the INFO page first: `n/a (extkbd build)` = the default firmware is flashed, switch to the extkbd build; `ON kbd=0` = no keyboard enumerated yet (check the OTG adapter contact and whether the keyboard is a boot-protocol HID keyboard); `ON kbd=1` but still no input = make sure you pressed `Enter` on the Cardputer to enter text-field editing (on navigation pages letters are hotkeys, and `h` even reboots), or you are on the HID passthrough page (external keyboard keys are not forwarded to the KeyMod).

**KeyMod not found when scanning?** Make sure the KeyMod is plugged in, powered and nearby; press `R` to rescan for about 8 seconds. Device names may be `KeyMod`, `KeyMod xxxx` or `BLEdev xxxx`.

**Pairing keeps failing?** The default PINs of new and old KeyMod firmware are `666666` and `000000`, and KeyCmd tries both automatically; if the KeyMod's pairing slots are full or hold a stale old pairing, clear it on the KeyMod side first, then run `~forget` in the serial console and try again.

**How many SSH accounts can be stored? Do I have to re-enter everything for a different machine?** The SSH page stores up to 8 profiles (host / port / user / password + target OS type); press `p` to open the list, `w/s` select, `Enter` or `c` connects, `e` returns to the form to edit, `n` copies to a new one, and `d` pressed twice deletes; see 9.2 for details. The set saved by an older version automatically becomes profile 1. On the extkbd build the phone web keyboard pauses from the moment SSH connects until the session ends (WiFi steps aside automatically and is restored afterwards); the default build is unaffected.

**SSH says `no BLE-Eth` or `0xD0`?** The KeyMod firmware does not support the BLE-Eth tunnel; upgrade the KeyMod firmware. You can also press `o` on the SSH page for a local echo test to confirm that the Cardputer's terminal itself works.

**Agent shows `mock` or `local fallback`?** By default `URL=mock` is the local simulator and does not call a real model; go to `LLM config` and fill in a real API URL / Model / API Key, then save. Requests that fail (401/timeout etc.) fall back to the local rule planner; press `v` on the Plan page to see the error.

**Voice recognition not working?** Move closer to the microphone, and keep each recording under 12 seconds; check whether the footer says `wifi` or `usb` (usb mode needs `llm_bridge.py` running on the computer); on 401/`Token is invalid` update the STT Key.

**Don't see the M5Launcher bootscreen / want the Launcher menu back?** The bootscreen only appears on **power-on** (unplug/replug USB-C or toggle power) or **waking from deep sleep**: inside KeyCmd press `Fn+Tab` → `3` INFO → `z` → `Enter` (or serial `~sleep`); the screen goes black for 2 seconds and then wakes into the Launcher bootscreen; press `Enter`/`G0` within 5 seconds for the Launcher menu, otherwise it returns to KeyCmd automatically (see 8.1). An ordinary reboot or serial `reboot` from inside KeyCmd is a soft reset and does not pass through the Launcher — it goes straight back to KeyCmd; the standalone build (route B) has no Launcher, so waking from deep sleep also returns straight to KeyCmd. Also never write the standalone 7 MB image to `0x0` (it overwrites the partition table and both the Launcher and the KeyCmd slot disappear).

**Mouse pointer doesn't move / goes the wrong way?** You need to be in the mouse layer (press `G0`, or hold `Fn+Ctrl` / `Opt`) and tilt the device; for the wrong direction use `~gyro inv x` / `~gyro inv y`; double-clicking `G0` to centre does not work on macOS (the OS ignores absolute mouse reports) but works on Windows.

**Will my settings be lost? Are they safe?** WiFi, LLM/STT configuration, SSH accounts, pairing PIN and BLE pairing all live in NVS: they survive reboots, and switching firmware keeps the same NVS partition so they survive that too. But the API Key, WiFi password and SSH password are all **stored in plain text in the device NVS**, and HTTPS does no certificate validation, so look after the device and don't use sensitive keys on public networks.

**Still stuck?** Open the USB-C serial port with a serial tool at 115200 and watch the log: `[km]` Bluetooth, `[wifi]` network, `[llm]` model, `[webkbd]` web keyboard, `[extkbd]` external keyboard, `[boot]` boot; or type `~mem`, `~wifi`, `~webkbd`, `~extkbd`, `U`, `i`, `g` to inspect the state.

---

## 14. One-page cheat sheet

![One-page cheat card](images/keycmd-manual-22-cheatsheet.webp)

*Figure 14-1: the one-page cheat card (worth a screenshot).*

| Task | Keys |
| --- | --- |
| Menu <-> HID passthrough | `Fn+Tab` |
| Switch page | `1` HID / `2` MACRO / `3` INFO / `4` SSH / `5` AGENT |
| Move the menu selection up/down | `w` / `s` (or the arrow keys) |
| Confirm / enter editing / finish | `Enter` |
| Cancel editing / close | `Fn+Esc` |
| Mouse mode (latched) | Press `G0` once; press `G0` again to leave |
| Centre the pointer | Quick double-click `G0` |
| Temporary mouse layer | Hold `Fn+Ctrl` or `Opt` |
| Clicking in mouse mode | `Ctrl` left button, `Opt` right button, `z/x/c` left/right/middle, `w/s` wheel |
| Macros | `w`/`s` select, `Enter` run, `x` abort, `l` reload, `t` self-test |
| SSH connect / local test | `c` / `o`; in the terminal `Ctrl+]` hides, `Fn+Esc` closes, `Fn+Opt` toggles scroll/remote |
| SSH profiles (up to 8) | On the SSH page `p` opens the list: `w/s` select, `Enter`/`c` connect, `e` back to the form to edit, `n` copy to a new one, `d` twice to delete; on the form the `OS` row cycles Linux/Windows/macOS/BSD/Other with `Enter` |
| Agent | `p` plan, `m` voice, `Enter/y` approve, `n` cancel, `v` view reply, `c` configure |
| Media keys (INFO page) | `-`/`=` volume, `0` mute, `p` play, `[`/`]` previous/next track, `k`/`j` brightness |
| Back to the M5Launcher bootscreen | `3` INFO → `z` → `Enter` (2 s deep sleep, then wake); within the 5 s bootscreen press `Enter`/`G0` for the Launcher menu, otherwise it returns to KeyCmd automatically (see 8.1) |
| Phone web keyboard | `Fn+Tab` → `3` INFO → `w`; open the `http://<IP>/w/<token>` shown on screen in the phone browser; first press `Enter` on the Cardputer to open a text field |
| USB external keyboard switch | `3` INFO → `h` (extkbd build; turning it on makes the USB-C serial port disappear; press again to save and reboot) |
| `Fn` / `Opt` on an external keyboard | `Win`/`Cmd` (GUI) = `Fn` (`GUI+Tab` toggles menu ↔ passthrough); right `Alt` = `Opt`; arrow keys work directly |
