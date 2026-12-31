#!/usr/bin/env python3
"""Writes TFENVIR, a small custom skirmish map to look at docs/tiberium-ecosystem.md on: Tiberium beside Ore, gems and
an ore mine, growing fast, and a base of every silo, refinery and power plant with tanks to shoot.

Usage: environment_test_map.py <out_dir>
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from td_map_to_ra import HOUSES, HOUSE_BLOCK, lcw_block_compress, uublock_encode  # noqa: E402

GRID = 128
X, Y, W, H = 10, 10, 70, 60
NONE, GOLD, GEMS, TIB = 0xFF, 5, 9, 25
STARTS = [(30, 30), (72, 62)]
FIELDS = [(18, 20, 6, 5, GOLD), (24, 20, 5, 5, TIB), (29, 20, 6, 5, GEMS), (38, 20, 5, 5, TIB)]
MINE = (40, 22)
BASE = [("SILO", 20, 27), ("SILO", 22, 27), ("TDSILO", 24, 27), ("TDSILO", 27, 27), ("TSSILO", 30, 27),
        ("TSSILO", 33, 27), ("PROC", 17, 32), ("TDPROC", 21, 32), ("TSPROC", 35, 32), ("TSPOWR", 40, 28),
        ("TSPOWR", 43, 28), ("TSPOWR", 46, 28)]
POWER = [("POWR", 0), ("APWR", 3), ("TDNUKE", 7), ("TDNUK2", 10)]
UNITS = [("4TNK", 25 + i, 31) for i in range(5)] + [("HARV", 22, 25), ("TDHARV", 27, 25)]


def cell(x, y):
    return y * GRID + x


def main(folder):
    overlay = bytearray([NONE]) * (GRID * GRID)
    for left, top, width, height, kind in FIELDS:
        for y in range(top, top + height):
            for x in range(left, left + width):
                overlay[cell(x, y)] = kind if kind == TIB else kind + (x + y) % 4
    overlay[cell(*MINE)] = NONE
    ground = struct.pack("<H", 0xFFFF) * (GRID * GRID) + bytes(GRID * GRID)
    lines = []

    def section(title, entries):
        lines.extend(["[%s]" % title, *("%s=%s" % entry for entry in entries), ""])

    section("Basic", [("Name", "TF Environment Test"), ("NewINIFormat", 3), ("Player", "Multi1"), ("Official", "no"),
                      ("FillSilos", "yes")])
    section("Map", [("Theater", "TEMPERATE"), ("X", X), ("Y", Y), ("Width", W), ("Height", H)])
    section("General", [("GrowthRate", ".2")])
    section("TERRAIN", [(cell(*MINE), "MINE")])
    section("UNITS", [(i, "Multi1,%s,256,%d,0,Guard,None" % (name, cell(x, y)))
                      for i, (name, x, y) in enumerate(UNITS)])
    # Each power plant whole, and beside them each one damaged.
    base = [(name, x, y, 256) for name, x, y in BASE]
    base += [(name, left + x, 38, health) for left, health in ((17, 256), (31, 100)) for name, x in POWER]
    section("STRUCTURES", [(i, "Multi1,%s,%d,%d,0,None,1,0" % (name, health, cell(x, y)))
                           for i, (name, x, y, health) in enumerate(base)])
    for house in HOUSES:
        section(house, [("Allies", house)] + HOUSE_BLOCK)
    waypoints = [cell(*start) for start in STARTS]
    section("Waypoints", enumerate(waypoints))
    section("MapPack", uublock_encode(lcw_block_compress(ground)))
    section("OverlayPack", uublock_encode(lcw_block_compress(bytes(overlay))))

    os.makedirs(folder, exist_ok=True)
    base = os.path.join(folder, "TFENVIR")
    with open(base + ".MPR", "w", newline="\r\n", encoding="latin-1") as f:
        f.write("\n".join(lines) + "\n")
    with open(base + ".JSON", "w") as f:
        json.dump({"MapTileX": X, "MapTileY": Y, "MapTileWidth": W, "MapTileHeight": H, "Theater": "TEMPERATE",
                   "Waypoints": waypoints}, f, separators=(",", ":"))
    with open(base + ".TGA", "wb") as f:
        f.write(bytes([0, 0, 2] + [0] * 9) + struct.pack("<HH", 512, 512) + bytes([32, 0x20]))
        f.write(bytes((40, 70, 40, 255)) * (512 * 512))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
