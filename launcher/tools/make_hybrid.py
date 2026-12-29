#!/usr/bin/env python3
"""Build the hybrid M5Launcher image for Cardputer-Adv with a single 4 MB slot.

The upstream M5Launcher release binary for the Cardputer ships with:
  * a custom bootloader (0x0..0x8000) that shows the "Press the button to
    enter the Launcher!" bootscreen on power-on / deep-sleep reset and boots
    the selected firmware directly on every other reset;
  * the upstream partition table (0x8000..0x8C00) whose app0 slot is only
    ~1.25 MB, too small for WiFi-enabled KeyCmd (~1.8 MB).

This script keeps the upstream bootloader, swaps in the partition table built
from our `custom_8Mb_4mb.csv` (4 MB single slot at 0x10000) and places our
patched Launcher app at 0x10000. otadata (0xE000..0x10000) is left blank, so
the first boot always lands in the Launcher.

Usage:
  make_hybrid.py --base Launcher-2.9.1-cardputer.bin \
                 --app .pio/build/m5stack-cardputer/firmware.bin \
                 --partitions .pio/build/m5stack-cardputer/partitions.bin \
                 -o m5launcher-cardputer-4mb.bin
"""
import argparse
import hashlib
import struct
import sys

BOOTLOADER_SIZE = 0x8000
PT_OFFSET = 0x8000
PT_SIZE = 0xC00
OTADATA_OFFSET = 0xE000
APP_OFFSET = 0x10000
APP_SLOT_SIZE = 0x400000  # app0 in custom_8Mb_4mb.csv

TYPES = {0x00: "app", 0x01: "data"}
APP_SUBTYPES = {0x00: "factory", 0x10: "ota_0", 0x11: "ota_1", 0x20: "test"}
DATA_SUBTYPES = {0x00: "ota", 0x01: "phy", 0x02: "nvs", 0x03: "coredump", 0x82: "spiffs", 0x81: "fat"}


def parse_partition_table(pt: bytes):
    entries = []
    off = 0
    while off < PT_SIZE:
        rec = pt[off:off + 32]
        magic, ptype, subtype, p_off, size = struct.unpack("<HBBII", rec[:12])
        if magic != 0x50AA:
            break
        name = rec[12:28].split(b"\0")[0].decode("ascii", "replace")
        flags = struct.unpack("<I", rec[28:32])[0]
        entries.append((name, ptype, subtype, p_off, size, flags))
        off += 32
    if not entries or off >= len(pt) or pt[off] != 0xEB:
        raise SystemExit("partition table has no MD5 record")
    return entries


def describe(entries):
    for name, ptype, subtype, off, size, flags in entries:
        if ptype == 0x00:
            sub = APP_SUBTYPES.get(subtype, f"0x{subtype:02x}")
        elif ptype == 0x01:
            sub = DATA_SUBTYPES.get(subtype, f"0x{subtype:02x}")
        else:
            sub = f"0x{subtype:02x}"
        tname = TYPES.get(ptype, f"0x{ptype:02x}")
        print(f"  {name:10s} {tname}/{sub:8s} @0x{off:06X} size 0x{size:06X} ({size // 1024} KB)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base", required=True, help="upstream M5Launcher Cardputer .bin")
    ap.add_argument("--app", required=True, help="our patched Launcher app (firmware.bin)")
    ap.add_argument("--partitions", required=True, help="partitions.bin built from custom_8Mb_4mb.csv")
    ap.add_argument("-o", "--output", required=True)
    args = ap.parse_args()

    base = open(args.base, "rb").read()
    app = open(args.app, "rb").read()
    pt = open(args.partitions, "rb").read()

    if len(base) < APP_OFFSET or base[0] != 0xE9:
        raise SystemExit("base image is not an ESP32 app image")
    if base[PT_OFFSET:PT_OFFSET + 2] != b"\xaa\x50":
        raise SystemExit("base image has no partition table at 0x8000")
    if app[0] != 0xE9:
        raise SystemExit("app image does not start with the ESP32 image magic")
    if len(app) > APP_SLOT_SIZE:
        raise SystemExit(f"app is {len(app)} B, larger than the 4 MB slot")
    if len(pt) > PT_SIZE or pt[:2] != b"\xaa\x50":
        raise SystemExit("bad partitions.bin (expected <= 0xC00 bytes, magic 0xAA50)")

    print("partition table in image:")
    describe(parse_partition_table(pt))

    img = bytearray(b"\xff" * APP_OFFSET)
    img[0:BOOTLOADER_SIZE] = base[0:BOOTLOADER_SIZE]
    img[PT_OFFSET:PT_OFFSET + len(pt)] = pt
    # 0xE000..0x10000 (otadata) stays 0xFF -> first boot enters the Launcher
    img += app

    with open(args.output, "wb") as f:
        f.write(img)
    digest = hashlib.sha256(img).hexdigest()
    print(f"wrote {args.output}: {len(img)} B")
    print(f"  bootloader     0x000000..0x{BOOTLOADER_SIZE:06X} (from {args.base})")
    print(f"  partition table 0x{PT_OFFSET:06X}..0x{PT_OFFSET + len(pt):06X}")
    print(f"  app            0x{APP_OFFSET:06X}..0x{APP_OFFSET + len(app):06X} ({len(app)} B)")
    print(f"  sha256 {digest}")


if __name__ == "__main__":
    sys.exit(main())
