#!/usr/bin/env python3
"""Upload an app image to M5Launcher over its serial console.

Protocol (src/serial_console.cpp handleFlashCommand):
  host -> "flash firmware <name> <size>\n"   (install as new slot, or select)
          "flash overwrite <name> <size>\n"  (replace existing slot in place)
  dev  -> "READY <size>\n"
  host streams <size> raw bytes in 2048-byte chunks; after each chunk the
          device replies "ACK <written>/<size>\n" (window of one chunk)
  dev  -> "OK flashed, rebooting\n" (or "ERR ...")

The Launcher must be at its bootscreen ("Press the button to enter the
Launcher!"): the script waits for that line, sends `nav SelPress` (repeating
until the menu banner appears) to enter the menu and disarm the auto-boot
timer, then starts the upload.  The port is opened with RTS cleared before
DTR (DTR=0 while RTS=1 is a chip-reset pulse on the ESP32-S3 USB-Serial/JTAG
port and would skip the bootscreen).

  lc_upload.py firmware.bin --name KeyCmd
  lc_upload.py firmware.bin --name KeyCmd --mode overwrite
"""
import argparse
import queue
import sys
import threading
import time

import serial

CHUNK = 2048


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--name", default="KeyCmd")
    ap.add_argument("--mode", choices=["firmware", "overwrite"], default="firmware",
                    help="firmware = install as a new slot (Launcher picks layout); "
                         "overwrite = replace the existing slot with that name")
    ap.add_argument("--port", default="/dev/cu.usbmodem21101")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--pace-ms", type=int, default=40, help="delay after each ACK")
    ap.add_argument("--start-delay-ms", type=int, default=3000,
                    help="delay after READY before the first chunk; on official "
                         "3.1.0 a chunk sent immediately (or after 1.5 s) was lost "
                         "and the device replied 'ERR Stream read timeout'")
    ap.add_argument("--boot-log", default="/tmp/keycmd_boot_after_launcher.log")
    args = ap.parse_args()

    data = open(args.image, "rb").read()
    size = len(data)
    print(f"image {args.image}: {size} bytes; name={args.name} mode={args.mode}", flush=True)

    ser = serial.Serial(args.port, args.baud, timeout=0.05)
    # Clear RTS *before* DTR: on the ESP32-S3 USB-Serial/JTAG port the combo
    # DTR=0 with RTS=1 is a chip-reset pulse. pyserial asserts both on open, so
    # setting dtr=False first would reset the chip into the selected app and
    # skip the Launcher bootscreen we are waiting for (rst:0x15
    # USB_UART_CHIP_RESET). rts=False -> (DTR=1,RTS=0), then dtr=False -> (0,0).
    ser.rts = False
    ser.dtr = False

    lines = queue.Queue()
    stop = threading.Event()
    partial = bytearray()

    def reader():
        while not stop.is_set():
            try:
                n = ser.in_waiting
                chunk = ser.read(n if n else 1)
            except Exception:
                break
            if not chunk:
                continue
            partial.extend(chunk)
            while True:
                idx = partial.find(b"\n")
                if idx < 0:
                    break
                lines.put(bytes(partial[:idx]).decode("utf-8", "replace").strip("\r"))
                del partial[:idx + 1]

    threading.Thread(target=reader, daemon=True).start()

    # Wait for the Launcher bootscreen, then enter the menu so the auto-boot
    # timer does not fire in the middle of the upload.
    #
    # `nav SelPress` only sets a global flag (SelPress) that the bootscreen loop
    # consumes through check(). While the bootscreen is up, LongPress is true
    # (main.cpp sets it just before the bootscreen loop), so taskInputHandler()
    # runs resetGlobals() every ~10 ms and wipes the flag unless the bootscreen
    # happens to poll inside that short window. Measured on official 3.1.0 the
    # race is lost more often than won: the console prints "OK nav SelPress",
    # the bootscreen keeps printing, and the 5 s auto-boot then kills the
    # transfer about 20 KB in. So: send ONE press, wait for its console echo and
    # then up to 150 ms for the menu banner ("Type 'help' for Serial commands."
    # is printed by loop() when the menu starts); only if the banner does not
    # appear send the next press. One command is in flight at a time, so no
    # stray press can land in the menu.
    t0 = time.time()
    seen_bootscreen = False
    menu = False
    boot_lines = 0
    nav_sent_at = 0.0
    nav_done_at = 0.0       # when the last press was echoed / confirmed lost
    nav_tries = 0
    while time.time() - t0 < 9:
        try:
            line = lines.get(timeout=0.02)
        except queue.Empty:
            line = None
        now = time.time()
        if line is not None:
            if "Press the button to enter the Launcher" in line:
                boot_lines += 1
                if boot_lines >= 2:
                    seen_bootscreen = True
            elif "Type 'help' for Serial commands" in line:
                menu = True
                break
            elif "OK nav" in line:
                # console echo: the press is set; give the bootscreen 250 ms to
                # consume it and print the menu banner before sending another one
                nav_done_at = now
            elif line.startswith("ESP-ROM") or "RTC_SW_CPU_RST" in line:
                print(f"device rebooted before the menu was entered: {line}", flush=True)
                break
        if seen_bootscreen and not menu and nav_sent_at == 0.0:
            ser.write(b"nav SelPress\n")
            ser.flush()
            nav_sent_at = now
            nav_tries += 1
        elif (seen_bootscreen and not menu and nav_done_at > 0.0 and
              now - nav_done_at > 0.25 and now - nav_sent_at > 0.3):
            nav_done_at = 0.0
            ser.write(b"nav SelPress\n")
            ser.flush()
            nav_sent_at = now
            nav_tries += 1
        elif (seen_bootscreen and not menu and nav_done_at == 0.0 and
              now - nav_sent_at > 0.5):
            # the echo never came: treat the press as lost and try again
            ser.write(b"nav SelPress\n")
            ser.flush()
            nav_sent_at = now
            nav_tries += 1
    print("bootscreen seen:", seen_bootscreen, "menu entered:", menu,
          f"(nav SelPress sent {nav_tries}x)", flush=True)
    if not menu:
        print("could not enter the Launcher menu (bootscreen missed, or the "
              "auto-boot timer fired before a press was accepted); power-cycle "
              "(or send ~sleep 1500 from KeyCmd) and run again", flush=True)
        sys.exit(3)
    time.sleep(0.2)
    while not lines.empty():
        lines.get_nowait()
    print("starting upload", flush=True)

    ser.write(f"flash {args.mode} {args.name} {size}\n".encode())
    ser.flush()

    ready = False
    t0 = time.time()
    while time.time() - t0 < 15:
        try:
            line = lines.get(timeout=0.2)
        except queue.Empty:
            continue
        if line.startswith("READY"):
            print("device:", line, flush=True)
            ready = True
            break
        if line.startswith("ERR") or line.startswith("WARN"):
            print("device:", line, flush=True)
            if line.startswith("ERR"):
                sys.exit(2)
    if not ready:
        print("no READY received")
        sys.exit(3)
    if args.start_delay_ms > 0:
        time.sleep(args.start_delay_ms / 1000.0)

    sent = acked = 0
    t0 = time.time()
    last_report = 0
    other_lines = []
    while sent < size:
        chunk = data[sent:sent + CHUNK]
        ser.write(chunk)
        ser.flush()
        sent += len(chunk)
        deadline = time.time() + 12
        got_ack = False
        while time.time() < deadline:
            try:
                line = lines.get(timeout=0.1)
            except queue.Empty:
                continue
            if line.startswith("ACK "):
                try:
                    acked = int(line.split()[1].split("/")[0])
                except Exception:
                    continue
                if acked >= sent:
                    got_ack = True
                    break
            elif line.startswith("ERR"):
                print("device:", line, flush=True)
                sys.exit(4)
            elif line.startswith("OK "):
                print("device:", line, flush=True)
            elif line:
                other_lines.append(line)
        if not got_ack:
            print(f"timeout waiting ACK after sent={sent} acked={acked}")
            print("last non-ACK lines:", other_lines[-15:])
            sys.exit(5)
        time.sleep(args.pace_ms / 1000.0)
        if sent - last_report >= 200000 or sent == size:
            last_report = sent
            print(f"  {sent}/{size} ({time.time() - t0:.1f}s)", flush=True)

    print(f"all {size} bytes sent in {time.time() - t0:.1f}s; waiting for result...", flush=True)
    result = None
    deadline = time.time() + 20
    while time.time() < deadline:
        try:
            line = lines.get(timeout=0.2)
        except queue.Empty:
            continue
        print("device:", line, flush=True)
        if line.startswith("OK flashed"):
            result = "OK"
            break
        if line.startswith("ERR"):
            result = "ERR"
            break

    # Capture boot output after the reboot triggered by the Launcher
    with open(args.boot_log, "wb") as f:
        deadline = time.time() + 15
        while time.time() < deadline:
            try:
                f.write((lines.get(timeout=0.2) + "\n").encode())
            except queue.Empty:
                pass
    stop.set()
    ser.close()
    print("result:", result, "boot log:", args.boot_log)
    if result != "OK":
        sys.exit(6)


if __name__ == "__main__":
    main()
