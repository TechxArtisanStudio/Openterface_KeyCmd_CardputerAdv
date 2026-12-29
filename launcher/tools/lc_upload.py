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
Launcher!"): the script waits for that line, sends `nav SelPress` to enter the
menu (disarming the 5 s auto-boot), then starts the upload.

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
                    help="delay after READY before the first chunk; the Launcher "
                         "erases the target slot first and drops bytes that arrive "
                         "while it is busy (observed on the official 3.1.0 build)")
    ap.add_argument("--boot-log", default="/tmp/keycmd_boot_after_launcher.log")
    args = ap.parse_args()

    data = open(args.image, "rb").read()
    size = len(data)
    print(f"image {args.image}: {size} bytes; name={args.name} mode={args.mode}", flush=True)

    ser = serial.Serial(args.port, args.baud, timeout=0.05)
    ser.dtr = False
    ser.rts = False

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
    t0 = time.time()
    seen_bootscreen = False
    while time.time() - t0 < 6:
        try:
            if "Press the button to enter the Launcher" in lines.get(timeout=0.1):
                seen_bootscreen = True
                break
        except queue.Empty:
            pass
    print("bootscreen seen:", seen_bootscreen, flush=True)
    ser.write(b"nav SelPress\n")
    ser.flush()
    time.sleep(1.5)
    while not lines.empty():
        lines.get_nowait()
    print("menu entered, starting upload", flush=True)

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
