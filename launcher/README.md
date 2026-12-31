# M5Launcher on Cardputer-Adv: official 3.1.0 path (preferred) + optional custom 4 MB build

*Languages: **English** | [中文](README.zh.md)*

## Preferred: stock M5Launcher 3.1.0 — no custom Launcher needed (verified 2026-12-29)

The stock Launcher's `app0` slot (`0x150000`, 1.31 MB) only holds the Launcher
itself. Installed apps are placed in OTA slots that the Launcher creates on
demand in the free flash region (`launcherPartitionCreateOtaApp` /
`launcherSelectInstallLayout`), so the 1.86 MB KeyCmd app fits there fine.

Verified procedure on the Cardputer-Adv (8 MB):

1. Flash official `Launcher-m5stack-cardputer.bin` (release 3.1.0,
   1,386,928 B, sha256 `5f3f74c8…ecb25a`) at `0x0`. To keep existing NVS
   settings, write `0x0..0x9000` (bootloader + partition table) and
   `0x10000..` (app) separately; the merged image has `0xFF` over the NVS
   region, so a blind whole-file write at `0x0` would wipe it.
2. At the Launcher bootscreen (`Press the button to enter the Launcher!`),
   install the app-only image:

```sh
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
# upgrade later, same slot:
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

The Launcher's WUI or SD-card install works with the same `keycmd-app.bin`
(the WUI page was reached on hardware 2026-12-31: HTTP 200, login `admin` /
`launcher`; a browser upload through it and SD-card install were not
exercised — no SD card inserted).

Or install over the air: KeyCmd v1.0.0 is in the Launcher online catalog
(OTA menu → search `KeyCmd`), pulled from LauncherHub (fid
`2138449841549950978`). LauncherHub lists the merged M5Burner image with the
app at offset `0x10000` (1,774,048 B), and Launcher extracts the app from it —
no cable or SD card needed. Verified on the bench device 2026-12-31 (see
"LauncherHub OTA" below).

Observed results:

| Item | Result |
| --- | --- |
| Launcher version | `Launcher 3.1.0` |
| Default layout | `app0` 0x10000/0x150000, `coredump` 0x160000/0x10000, free 0x170000..0x800000 (6720 KB) |
| After install | `keycmd` `app/ota_0` @ `0x170000`, marked `<-- BOOT`. Measured 2026-12-29 with the then-current 1,860,368 B image: size `0x1D0000` (1856 KB), free `0x340000..0x800000` = 4864 KB; a fresh install of the v1.0.0 1,774,048 B default image gets `0x1C0000` (1792 KB), free `0x330000..0x800000` = 4928 KB, see the table below |
| Slot content | byte-identical to `dist/keycmd-app.bin` (v1.0.0: `1c593036…1b6aed`; the 2026-12-29 run used the earlier image `dffe3ee8…495b43b`) |
| otadata | points to `ota_0`, entry identical to the previous custom-layout state |
| NVS | all `kmcomp` items intact (WiFi SSID/pass, LLM/STT URL+keys, SSH host); Launcher added `l_apps/keycmd*`, `l_bonds/owner=keycmd`, `launcher/last_app=KeyCmd` |
| KeyCmd boot | `[km] ready rssi=-58 mtu=247`, `bonding done ok=1` (no re-pair), WiFi `got_ip <bench-ip> rssi=-32`, heap ~88 KB, `frames` increasing with `txerr=0` |
| Upgrade (`--mode overwrite`) | same single slot reused at `0x170000` (no duplicate partition), content matches `keycmd-app.bin` again, KeyCmd reboots with bond + WiFi intact |
| Serial upload speed | default `--pace-ms 40` took 57.5 s on official 3.1.0 with no watchdog reset |
| Host-side gotcha | wait `--start-delay-ms 3000` (now the default) after `READY` before the first chunk: with 0 ms or 1.5 s the device replied `ERR Stream read timeout` and dropped data; 3.0 s works reliably. |

Notes:
- Use `keycmd-app.bin` (app-only). Do **not** install `dist/keycmd.bin` (the
  merged 7 MB factory image) through the Launcher: it carries its own
  bootloader + partition table and is only for standalone USB flashing.
- Entering the Launcher menu requires a power-on/deep-sleep reset; ordinary
  resets (USB serial, watchdog, `reboot`) boot the selected app directly.
- The official 3.1.0 serial upload did **not** trip the task watchdog even at
  57 s (patch 0002 below was only needed for our locally built Launcher from
  the KeyCmd platform config, where the same upload tripped it after ~30 s).
- Old data from a previous custom layout may remain in the new free region
  (e.g. the old `0x420000` slot); the Launcher ignores unpartitioned bytes and
  new slots overwrite them.

## LauncherHub OTA install (verified on hardware 2026-12-31)

Fresh official M5Launcher 3.1.0 (`Launcher-m5stack-cardputer.bin`, 1,386,928 B,
sha256 `5f3f74c8…ecb25a`) flashed to `0x0..0x9000` + `0x10000..` (the NVS
region `0x9000..0xE000` was left untouched); the device is then a clean Launcher
with no installed app. KeyCmd v1.0.0 was installed purely through the on-device
OTA menu, driven over the Launcher serial console (`nav` + synchronized log
parsing, no cable flashing of KeyCmd):

1. Bootscreen → `SelPress` → menu (no SD card, first entry is `OTA`).
2. `OTA` → list from LauncherHub (`order_by=downloads`, 472 items; KeyCmd is
   deep in that list) → `[Refine Search]` → `Order by latest` → KeyCmd is item
   index 3 → `SelPress`.
3. Detail fetch `getInfo: GET ok status=200 bytes=635` → `SelPress` →
   `OTA Install`.
4. Install log: `Display Red Stripe: Installing FW` →
   `HTTP install 1774048 bytes, stream` → `Writing table` → `Setting boot` →
   `BLE bonds: ?(5) -> keycmd` →
   `App registry: save label=keycmd name=KeyCmd fat= spiffs= appNum=35787186 source=KeyCmd.1.0.0.bin ok=1`
   → `Restarting` → `rst:0xc (RTC_SW_CPU_RST),boot:0x2b` →
   `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12`
   → `[boot] KeyCmd v1.0.0 (default build)`. About 31 s from `OTA Install` to
   the KeyCmd banner.

Observed results:

| Item | Result |
| --- | --- |
| Launcher | `Launcher 3.1.0` (official release), default table `app0` 0x10000/0x150000, `coredump` 0x160000/0x10000, free 0x170000..0x800000 |
| WiFi from the Launcher console | `wifi connect <ssid> <pass>` → `OK connected to <ssid>, ip=<bench-ip>`; Launcher WUI started and `GET http://<bench-ip>/` returned HTTP 200 (`Usr: admin Pwd: launcher`) |
| Slot created by OTA | `keycmd` `app` @ `0x170000`, size `0x1C0000` (1792 KB) — 64 KB-aligned from 1,774,048 B, same layout as the serial install but one block smaller than the old `0x1D0000` |
| Slot content | sha256 `1c593036…1b6aed` = `dist/keycmd-app.bin` (byte-identical) |
| NVS after OTA | untouched: `[wifi] config ssid=<ssid> passlen=8 configured=1`, `[ssh] prefs load …`, `[llm] config …`, `[macro] selftest ok … files=17 sd=1` |
| BLE bond | preserved through the Launcher stash swap: `[km] bonding done ok=1`, `[km] ready rssi=-63 mtu=247 noRsp=1` (no re-pair) |
| WiFi after boot | `[wifi] got_ip <bench-ip> rssi=-30`, `[webkbd] listening http://<bench-ip>/w/…` |
| Regression | `tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0`: 18 passed / 0 warnings / 0 failed (`REGRESSION OK`) |

Quirks seen while driving the Launcher:
- `wifi connect` issued in the first second after the menu appears can answer
  `ERR wrong password`; retrying the same command connects.
- The Launcher console prints `saveConfigs: failed to open config.conf for
  writing` / `write failed (written=0)` after `wifi …`; WiFi settings still land
  in NVS (`OK connected`, and the config survives a reboot).
- The first KeyCmd boot right after the OTA bond-stash swap can list `[km]
  ready` a few seconds later than usual; the regression script's default boot
  capture (5 s) missed it, a second run captured 11 s and passed all 18 items.
- `esp_core_dump_flash: Incorrect size of core dump image` on boot is benign
  (no coredump partition in the default table).
- The OTA list is sorted by downloads by default and holds ~470 entries, so
  use `Refine Search → Order by latest` (or `Text Search`) on a small screen.

### Second OTA install on a device that already has KeyCmd (2026-12-31, later same day)

The run above started from a clean Launcher. Running the same OTA install
again on the device that already had `keycmd` @`0x170000` (installed by the
serial upload before) did **not** update that slot in place: LauncherHub's
`KeyCmd.1.0.0.bin` goes through the menu OTA flow, which allocates the next
free app label, so the Launcher created a **second** slot and switched boot +
BLE bond stash to it:

- partition table: `keycmd` 0x170000/0x1C0000 (untouched, `ota_0`) plus
  `keycm1` 0x330000/0x1C0000 (`ota_1`);
- `Setting boot` → `BLE bonds: keycmd(5) -> keycm1` →
  `App registry: save label=keycm1 name=KeyCmd fat= spiffs= appNum=35787186
  source=KeyCmd.1.0.0.bin ok=1` → `Restarting`; KeyCmd boots from `keycm1`;
- both slots held the same bytes as `dist/keycmd-app.bin` (sha256
  `1c593036…1b6aed` each, read back at 0x170000 and 0x330000);
- a later `lc_upload.py --mode overwrite --name KeyCmd` wrote back into the
  existing `keycmd` slot (`BLE bonds: keycm1(5) -> keycmd`, `App registry:
  save label=keycmd … ok=1`, `OK flashed, rebooting`); `keycm1` was then
  removed from the Launcher console with `partition delete keycm1`
  (`OK partition deleted`; the app list then shows only `keycmd`), leaving
  the clean table `keycmd` 0x170000/0x1C0000 + `<free>` 0x330000/0x4D0000
  (4928 KB).

So on a device that already runs KeyCmd, the menu OTA install produces a
duplicate slot (`keycm1`) and moves the boot flag and bond stash to it; the
old slot is not deleted automatically. Use the serial `--mode overwrite` when
an in-place update of `keycmd` is wanted, or delete the extra slot from the
Launcher app menu / `partition delete <label>` afterwards.

Driving this second OTA run over the same console needed one extra `nav
SelPress` after the install manifest (`getInfo … bytes=635`) had arrived; the
install started only after it (`Display Red Stripe: Installing FW` /
`HTTP install 1774048 bytes, stream`).

## Optional custom build: self-built Launcher with a single 4 MB app slot

This directory also holds everything needed to build and flash a **custom
M5Launcher** for the Cardputer-Adv (8 MB flash) whose layout has **one 4 MB
app slot**. It is only needed if you build the Launcher from source with the
KeyCmd platform (our local Launcher build is ~1.53 MB, larger than the stock
1.31 MB `app0`), or want the serial-upload watchdog fix baked in. The stock
official binary above is the recommended path for KeyCmd users.

The image is a hybrid:

| Region | Source |
| --- | --- |
| `0x0000..0x8000` bootloader | upstream `Launcher-2.9.1-cardputer.bin` (official release). Its `[boot]` hook shows the "Press the button to enter the Launcher!" bootscreen on power-on / deep-sleep reset and boots the selected app directly on every other reset. |
| `0x8000..0x8C00` partition table | built from `partitions/custom_8Mb_4mb.csv` |
| `0x8C00..0x10000` | `0xFF` (otadata at `0xE000..0x10000` blank → first boot stays in Launcher) |
| `0x10000..` app | our M5Launcher build (upstream `d32bf1f`) with the patches in `patches/` |

## Partition layout

`partitions/custom_8Mb_4mb.csv`:

```
nvs,      data, nvs,      0x9000,   0x5000,
otadata,  data, ota,      0xE000,   0x2000,
app0,     app,  test,     0x10000,  0x400000,
coredump, data, coredump, 0x410000, 0x10000,
```

* `0x10000..0x410000` (4 MB) is Launcher itself (`app0`, type `app`, subtype
  `test`).
* `0x420000..0x800000` (~3.9 MB) free for installed apps. When KeyCmd is
  installed, the Launcher creates `keycmd` (`app/ota_0`) at `0x420000`,
  1,900,544 B (1,856 KB), marks it BOOT; free space afterwards is
  `0x5F0000`, 2,112 KB (enough for a second 1.8 MB app).
* `nvs` (20 KB) holds `kmcomp` (KeyCmd settings), `nimble_bond` (BLE bonds)
  and M5GFX/PHY data; the Launcher's BLE bond stash lives in its own `l_bonds`
  namespace inside the same NVS partition, so flashing this image does **not**
  erase KeyCmd settings.

## Patches (in `patches/`, apply to M5Stick-Launcher `d32bf1f`)

1. `0001-partition-table-idf6-flash-write-guard.patch` — ESP-IDF 6.x refuses
   (and, with `CONFIG_SPI_FLASH_DANGEROUS_WRITE_ABORTS=y`, aborts on) flash
   erase/write outside the running app. M5Launcher legitimately rewrites the
   partition table at `0x8000`, so `LauncherFlashWriteGuard` temporarily swaps
   in an `os_func` copy with `region_protected = nullptr`.
2. `0002-serial-console-upload-watchdog.patch` — `vTaskDelay(1)` after each
   serial upload ACK: the console task pins CPU 0 while streaming a 1.8 MB app
   and trips the task watchdog after ~30 s otherwise.
3. `0003-cardputer-4mb-slot.patch` — points the `m5stack-cardputer` board env
   at `support_files/custom_8Mb_4mb.csv` and adds that CSV.

Local build-only edits to `platformio.ini` (not a patch because the path is
machine specific; the build reuses the KeyCmd PlatformIO core and vendored
platform instead of downloading packages):

```diff
-core_dir = .pio/core
+; core_dir = .pio/core  # use PLATFORMIO_CORE_DIR shared with KeyCmd build
-platform = https://github.com/pioarduino/platform-espressif32/releases/download/61.04.00/platform-espressif32.zip
-platform_packages = framework-arduinoespressif32-libs @ https://github.com/bmorcelli/myLibBuilder/releases/download/builds/launcher_v4_esp32-arduino-libs-20261201-132518.tar.gz
+platform = file:///ABS/PATH/cardputer-keymod/platform/espressif32
+; platform_packages disabled for local build: reuse cached framework-arduinoespressif32-libs 6.1.1
 extra_scripts =
-    pre:support_files/check_submodules.py
     pre:support_files/prep_web_files.py
```

## Build and flash the Launcher image

```sh
# 1. get the upstream source and apply the patches
git clone https://github.com/bmorcelli/M5Stick-Launcher /tmp/M5Stick-Launcher
cd /tmp/M5Stick-Launcher && git checkout d32bf1f
git apply /ABS/PATH/launcher/patches/0001-*.patch \
          /ABS/PATH/launcher/patches/0002-*.patch \
          /ABS/PATH/launcher/patches/0003-*.patch
# 2. edit platformio.ini as shown above (shared .pio-core + local platform path)
PLATFORMIO_CORE_DIR=/ABS/PATH/.pio-core /ABS/PATH/.venv/bin/pio run -e m5stack-cardputer
# -> .pio/build/m5stack-cardputer/firmware.bin (1,525,968 B) + partitions.bin

# 3. download the official Cardputer release bin (2.9.1) for the bootloader
#    -> /tmp/Launcher-2.9.1-cardputer.bin (1,422,720 B, sha256 2adff1ad…acb024)

# 4. build the hybrid image (expects sha256 0f5f0af0…b85e9d for this build)
python3 /ABS/PATH/launcher/tools/make_hybrid.py \
  --base /tmp/Launcher-2.9.1-cardputer.bin \
  --app /tmp/M5Stick-Launcher/.pio/build/m5stack-cardputer/firmware.bin \
  --partitions /tmp/M5Stick-Launcher/.pio/build/m5stack-cardputer/partitions.bin \
  -o m5launcher-cardputer-4mb.bin

# 5. flash the whole image at 0x0 (bootloader + table + app)
.venv/bin/python .pio-core/packages/tool-esptoolpy/esptool.py --chip esp32s3 \
  -p /dev/cu.usbmodem21101 -b 921600 write_flash 0x0 m5launcher-cardputer-4mb.bin
```

`make_hybrid.py` prints the resulting partition table and sha256 and refuses
an app larger than the 4 MB slot.

## Install KeyCmd into a Launcher slot

After the Launcher image is flashed, the device boots to the Launcher
bootscreen (5 s timer, or press any key / `SelPress`), and `otadata` is blank so
it waits in the Launcher.

**Over the Launcher serial console** (recommended; keeps the Launcher-managed
slot, boot flag and BLE bond stash consistent):

```sh
# device must be sitting at "Press the button to enter the Launcher!"
launcher/tools/lc_upload.py cardputer-keymod/.pio/build/m5stack-cardputer/firmware.bin \
  --name KeyCmd --mode firmware
# later, to replace the app in place:
launcher/tools/lc_upload.py .../firmware.bin --name KeyCmd --mode overwrite
```

The uploader opens the port with RTS cleared before DTR, waits for the
bootscreen, enters the menu with `nav SelPress` (one press at a time,
repeated until the `Type 'help' for Serial commands.` banner shows; see the
notes at the end), runs `flash firmware KeyCmd <size>`, streams the image in
2048-byte chunks waiting for each `ACK n/<size>`, then captures the boot log
of the rebooted KeyCmd. Measured on the official 3.1.0 with the v1.0.0 image
(1,774,048 B, `READY 1774048`, `--mode overwrite` onto the existing `keycmd`
slot): 4 `nav SelPress` presses before the menu opened, 55.4 s for the
transfer at the default 40 ms pace, `BLE bonds: keycm1(5) -> keycmd`,
`App registry: save label=keycmd name=KeyCmd … appNum=7be8cf15 source=KeyCmd
ok=1`, `OK flashed, rebooting`; the boot log then shows `[boot] KeyCmd
v1.0.0 (default build)` with NVS intact and `keycmd` @0x170000 is
byte-identical to `dist/keycmd-app.bin` (sha256 `1c593036…1b6aed`).

What the Launcher does on `flash firmware` (observed on device):

* creates `keycmd` (`app/ota_0`, 1,900,544 B) at `0x420000`, marks it BOOT,
  writes otadata;
* swaps the live `nimble_bond` records into its own `l_bonds` stash keyed by
  app label and restores the target's stash when booting by label
  (`launcherBootAppByLabel` → `launcherBleBondsSwitchTo`), so pairing/bonds
  survive launching from the Launcher menu.

**Or directly with esptool** (fast path used during bring-up):

```sh
.venv/bin/python .pio-core/packages/tool-esptoolpy/esptool.py --chip esp32s3 \
  -p /dev/cu.usbmodem21101 -b 921600 write_flash 0x420000 \
  cardputer-keymod/.pio/build/m5stack-cardputer/firmware.bin
```

This bypasses the Launcher's bond stash swap and its slot registry, so prefer
the console upload for normal installs.

## Verified on hardware (Cardputer-Adv, MAC b8:1f:3f:71:fc:a0, 2026-12-29)

* Hybrid image 1,591,504 B, sha256
  `0f5f0af0827ea811ad725113505293013f3917f2bc57996ece9d23efb9b85e9d`,
  flashed at `0x0`; Launcher `version` → `Launcher dev`, console responds at
  115200 with DTR/RTS = False.
* `partitions` after installing KeyCmd (through Launcher serial upload):

  ```
  nvs  data/nvs  @0x009000  0x005000  (20 KB)
  otadata data/ota @0x00E000 0x002000 (8 KB)
  app0 app/test  @0x010000  0x400000  (4096 KB)   # Launcher
  coredump data/coredump @0x410000 0x010000 (64 KB)
  keycmd app/ota_0 @0x420000 0x1D0000 (1856 KB)  <-- BOOT
  <free> @0x5F0000 0x210000 (2112 KB)
  ```

  Flash size 8 MB.
* Booting KeyCmd (slot `0x420000`, 1,860,368 B, sha256
  `dffe3ee8…495b43b`): BLE bonded reconnect to KeyMod (`<keymod-mac>`)
  succeeds (`[km] bonding done ok=1`, `[km] ready rssi=-57 mtu=247
  noRsp=1`), WiFi station connects (`[wifi] got_ip <bench-ip> rssi=-32`),
  heap 87 KB free / 36,852 B largest block, heartbeat frames and KeyMod
  `[rx]` frames keep incrementing with `txerr=0`.
* Boot routing observed: power-on/deep-sleep reset → Launcher bootscreen;
  Launcher timeout / `SelPress` → Launcher menu; Launcher `reboot` or
  KeyCmd-selected boot → KeyCmd (`[boot] Turned on because … --> 12`).

## Serial console reference (Launcher, always on, 115200 8N1)

Commands (`launcher/tools/lc_cmd.py "<cmd>"`):

* `help`, `version`, `whoami`
* `nav NextPress|PrevPress|SelPress|EscPress|UpPress|DownPress` — emulates
  key presses; `SelPress` on the bootscreen enters the menu.
* `partitions`; `partition create|delete|deleteall|edit …`
* `flash firmware|overwrite <name> <size>` — binary upload (see above)
* `wifi …`, `settings get`, `settings set <json>` (e.g. `bootToApp`,
  `bootTimer`), `calibrate`, `reboot`

Notes:

* Open the port with RTS cleared first, then DTR (`ser.rts = False;
  ser.dtr = False`). pyserial asserts both on open; writing `dtr = False`
  while RTS is still `True` is a chip-reset pulse on the ESP32-S3
  USB-Serial/JTAG port (`rst:0x15 USB_UART_CHIP_RESET`), which reboots the
  chip straight into the selected app and skips the bootscreen.
  `dtr=True, rts=False` also works for the Launcher.
* `nav SelPress` on the bootscreen is a race: while the bootscreen is up
  `LongPress` is true, so the Launcher input task runs `resetGlobals()` every
  ~10 ms and wipes the `SelPress` flag that `nav` sets; the bootscreen loop
  only sees it if its `check(SelPress)` happens to poll inside that short
  window. Measured on official 3.1.0: five single presses 500 ms apart were
  all lost, the bootscreen kept printing and the 5 s auto-boot rebooted into
  KeyCmd about 20 KB into the upload. Robust host-side pattern: send one
  press, wait for its `OK nav SelPress` echo, wait up to 250 ms for the
  `Type 'help' for Serial commands.` banner, and only then send the next
  press (`lc_upload.py` does this; the bench needed 4 presses). Do not send
  presses once the menu may be open — a stray `SelPress` there selects the
  highlighted entry (`OTA`, `SD`, …).
* Flashing directly from the bootscreen also works (`flash overwrite KeyCmd
  1774048` right after the banner): the console task handles flash commands
  while the bootscreen is up. The auto-boot timer still runs, so for that
  bench run `bootTimer` was temporarily raised with `settings set <json>`
  (JSON from `settings get`, only `"bootTimer"` changed to 200 → bootscreen
  holds ≈201 s) and restored to the default `4` (~5 s bootscreen) afterwards
  (`OK settings loaded` both ways, `settings get` → `"bootTimer":4`).
* A software reset (Launcher `reboot`, `ESP.restart`) boots straight into the
  selected app (`keycmd`) — the bootscreen only appears on power-on or
  deep-sleep reset. Replug USB to get back to the Launcher.
* On the Cardputer-Adv native USB-Serial/JTAG port, deep sleep drops the USB
  device; the host may reset the chip when the port re-enumerates.

## Files

```
launcher/
  README.md
  README.zh.md
  partitions/custom_8Mb_4mb.csv
  patches/0001-partition-table-idf6-flash-write-guard.patch
  patches/0002-serial-console-upload-watchdog.patch
  patches/0003-cardputer-4mb-slot.patch
  tools/make_hybrid.py    hybrid image builder (bootloader + PT + app)
  tools/lc_cmd.py         send one command to the Launcher serial console
  tools/lc_upload.py      upload an app image over the Launcher serial console
  tools/nvs_decode.py     decode an ESP-IDF NVS partition dump (strings, blobs)
```
