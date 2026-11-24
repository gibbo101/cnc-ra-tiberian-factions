#!/usr/bin/env python3
"""Writes a new MEG archive (docs/ts-theatres.md): the TS Theatres add-on ships each map's tiles in one.

usage: meg_build.py <mod folder> <out.meg> <glob> [<glob> ...]
Each file at or under <mod folder>/<glob> goes in under its path below the mod folder, upper case with backslashes.
`write(out, files)` writes {inner path: bytes}. The file table is sorted by the CRC-32 of each name, as EA's builder
sorts it, under the base game's header; a MEG names at most 65,535 files.

License: GPL v3.
"""
import glob
import os
import struct
import sys
import zlib

HEAD8 = struct.pack("<If", 0xFFFFFFFF, 0.99)
MAX_FILES = 65535


def write(out, files):
    """Writes {inner path: bytes} as a MEG at `out`."""
    if len(files) > MAX_FILES:
        raise SystemExit(f"{len(files)} files: a MEG names at most {MAX_FILES}")
    entries = sorted((zlib.crc32(name.upper().encode("ascii")) & 0xFFFFFFFF, name.upper(), data)
                     for name, data in files.items())
    strings = b"".join(struct.pack("<H", len(name)) + name.encode("ascii") for _crc, name, _data in entries)
    offset = 24 + 20 * len(entries) + len(strings)
    table = bytearray()
    header_size = offset
    for i, (crc, _name, data) in enumerate(entries):
        table += struct.pack("<HIiIIH", 0, crc, i, len(data), offset, i)
        offset += len(data)
    if offset >= 1 << 32:
        raise SystemExit("archive past 4 GB")
    with open(out, "wb") as f:
        f.write(HEAD8 + struct.pack("<IIII", header_size, len(entries), len(entries), len(strings)))
        f.write(strings)
        f.write(table)
        for _crc, _name, data in entries:
            f.write(data)
    return len(entries), offset


def main():
    mod, out, patterns = sys.argv[1], sys.argv[2], sys.argv[3:]
    files = {}
    for pattern in patterns:
        for root in glob.glob(os.path.join(mod, pattern)):
            walk = [(os.path.dirname(root), [], [os.path.basename(root)])] if os.path.isfile(root) else os.walk(root)
            for dirpath, _dirs, names in walk:
                for name in names:
                    full = os.path.join(dirpath, name)
                    with open(full, "rb") as f:
                        files[os.path.relpath(full, mod).replace("/", "\\")] = f.read()
    count, size = write(out, files)
    print(f"{count} files, {size / 1e6:.0f} MB -> {out}")


if __name__ == "__main__":
    main()
