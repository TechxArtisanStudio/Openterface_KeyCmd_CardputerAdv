#!/usr/bin/env python3
"""Send one line to the M5Launcher serial console and print the reply.

  lc_cmd.py "partitions"
  lc_cmd.py --port /dev/cu.usbmodem21101 "nav SelPress"
"""
import argparse
import time

import serial


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", help="console command, e.g. 'version', 'partitions', 'settings get'")
    ap.add_argument("--port", default="/dev/cu.usbmodem21101")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--wait", type=float, default=3.0, help="seconds to collect output")
    ap.add_argument("--quiet", action="store_true", help="do not print pre-existing boot output")
    args = ap.parse_args()

    s = serial.Serial(args.port, args.baud, timeout=0.05)
    # RTS first, then DTR: DTR=0 while RTS is still 1 is a chip-reset pulse on
    # the ESP32-S3 USB-Serial/JTAG port (rst:0x15 USB_UART_CHIP_RESET), which
    # would reboot the device out of the Launcher console.
    s.rts = False
    s.dtr = False
    t0 = time.time()
    buf = b""
    while time.time() - t0 < 0.6:
        buf += s.read(4096)
    if not args.quiet and buf:
        print(buf.decode("utf-8", "replace")[-1500:])
    print("=== sending:", args.cmd)
    s.write((args.cmd + "\n").encode())
    s.flush()
    t0 = time.time()
    out = b""
    while time.time() - t0 < args.wait:
        out += s.read(4096)
    print(out.decode("utf-8", "replace"))
    s.close()


if __name__ == "__main__":
    main()
