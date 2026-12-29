#!/usr/bin/env python3
"""Decode an ESP-IDF NVS partition image.

Usage: nvs_decode.py <nvs_partition.bin> [out.json]

On-flash layout (ESP-IDF, 4096-byte pages, 32-byte entries):
  entry = ns(u8) type(u8) span(u8) chunk(u8) crc32(u32)
          key(16) data(8)
Variable-length items (string 0x21 / blob data 0x42, chunk index 0):
  data[0:2] = payload length, data[2:4] = 0xFFFF, data[4:8] = CRC32,
  payload is stored raw in the *whole 32-byte records* of the following
  span-1 entries.
Blob data entries are paired with a blob-index entry (0x48) holding
{blob_index: u8, 0xFFFF, size: u16} under the same key.
"""
import json
import struct
import sys
from collections import Counter

PAGE = 4096
ENTRY = 32
ENTRIES_PER_PAGE = 126
TYPES = {0x01: "u8", 0x02: "u16", 0x04: "u32", 0x08: "u64", 0x11: "i8", 0x12: "i16",
         0x14: "i32", 0x18: "i64", 0x21: "str", 0x42: "blob", 0x48: "blobidx"}


def _bitmap_states(pg):
    bm = pg[32:64]
    return [(bm[i // 4] >> ((i % 4) * 2)) & 3 for i in range(ENTRIES_PER_PAGE)]


def _entries(pg):
    """Yield (slot, ns, typ, span, key, data) for written entries on a page."""
    st = _bitmap_states(pg)
    i = 0
    while i < ENTRIES_PER_PAGE:
        if st[i] != 2:
            i += 1
            continue
        e = pg[64 + i * ENTRY:64 + (i + 1) * ENTRY]
        ns, typ, span = e[0], e[1], e[2]
        key = e[8:24].split(b"\0")[0].decode("latin1")
        yield i, ns, typ, max(span, 1), key, e[24:32]
        i += max(span, 1)


def decode(data):
    pages = []
    for p in range(len(data) // PAGE):
        pg = data[p * PAGE:(p + 1) * PAGE]
        state, seq, _ver = struct.unpack("<III", pg[0:12])
        if state == 0xFFFFFFFF:
            continue
        pages.append((seq, p, pg))
    pages.sort()

    nsmap = {}
    for _, _p, pg in pages:
        for _i, ns, typ, _span, key, val in _entries(pg):
            if ns == 0 and typ == 0x01:
                nsmap[val[0]] = key

    items = {}
    order = []

    def put(nsn, key, name, value):
        if (nsn, key) in items:
            order.remove((nsn, key))
        items[(nsn, key)] = (name, value)
        order.append((nsn, key))

    for _, _p, pg in pages:
        for i, ns, typ, span, key, val in _entries(pg):
            if ns == 0 and typ == 0x01:
                continue  # namespace definition entry
            name = TYPES.get(typ)
            if name is None:
                continue
            nsn = nsmap.get(ns, f"ns{ns}")
            if name in ("str", "blob"):
                ln = struct.unpack("<H", val[0:2])[0]
                # payload lives in the next span-1 full 32-byte records
                raw = pg[64 + (i + 1) * ENTRY:64 + (i + span) * ENTRY]
                raw = (raw + b"\0" * ln)[:ln]
                if name == "str":
                    v = raw.split(b"\0")[0].decode("utf-8", "replace")
                else:
                    v = raw.hex()
            elif name == "blobidx":
                # paired with the 0x42 entry; keep the blob value if already seen
                if (nsn, key) in items and items[(nsn, key)][0] == "blob":
                    continue
                v = {"index": val[0], "size": struct.unpack("<H", val[4:6])[0]}
            elif name == "u8":
                v = val[0]
            elif name == "i8":
                v = struct.unpack("<b", val[:1])[0]
            elif name == "u16":
                v = struct.unpack("<H", val[:2])[0]
            elif name == "i16":
                v = struct.unpack("<h", val[:2])[0]
            elif name == "u32":
                v = struct.unpack("<I", val[:4])[0]
            elif name == "i32":
                v = struct.unpack("<i", val[:4])[0]
            elif name == "u64":
                v = struct.unpack("<Q", val[:8])[0]
            elif name == "i64":
                v = struct.unpack("<q", val[:8])[0]
            put(nsn, key, name, v)
    return nsmap, items, order


def main():
    data = open(sys.argv[1], "rb").read()
    out_path = sys.argv[2] if len(sys.argv) > 2 else None
    nsmap, items, order = decode(data)
    out = {f"{a}/{b}": [items[(a, b)][0], items[(a, b)][1]] for a, b in order}
    if out_path:
        with open(out_path, "w") as f:
            json.dump(out, f, indent=1, ensure_ascii=False)
    print("namespaces:", nsmap)
    for a, b in order:
        t, v = items[(a, b)]
        s = str(v)
        print(f"{a}/{b:14s} {t:5s} len={len(s):4d} {s[:48]}{'...' if len(s) > 48 else ''}")
    print("total items:", len(items))
    print(Counter(a for a, b in items))


if __name__ == "__main__":
    main()
