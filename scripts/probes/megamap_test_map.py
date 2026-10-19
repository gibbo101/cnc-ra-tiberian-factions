#!/usr/bin/env python3
"""Writes a 200x200 custom skirmish map on the 256-wide grid (NewINIFormat 4): clear ground, an ore field and a
few trees at each of eight starts, so play past cell 128 can be checked (docs/megamaps-feasibility.md).

Usage: megamap_test_map.py <out_dir>   # writes TFMEGA.mpr, .json and .tga for Local_Custom_Maps/Red_Alert
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from td_map_to_ra import HOUSES, HOUSE_BLOCK, lcw_block_compress, uublock_encode

GRID = 256
MAP_X, MAP_Y, MAP_W, MAP_H = 28, 28, 200, 200
TEMPLATE_NONE = 0xFFFF
OVERLAY_NONE = 0xFF
OVERLAY_GOLD4 = 8
TREES = ["T01", "T02", "T03", "T05", "T06", "T07", "T08"]


def cell(x, y):
    return y * GRID + x


def starts():
    inset = 14
    left, top = MAP_X + inset, MAP_Y + inset
    right, bottom = MAP_X + MAP_W - 1 - inset, MAP_Y + MAP_H - 1 - inset
    mid_x, mid_y = MAP_X + MAP_W // 2, MAP_Y + MAP_H // 2
    return [(left, top), (right, bottom), (right, top), (left, bottom),
            (mid_x, top), (mid_x, bottom), (left, mid_y), (right, mid_y)]


def build():
    overlay = bytearray([OVERLAY_NONE]) * (GRID * GRID)
    terrain = []
    for sx, sy in starts():
        ox = sx + (6 if sx < MAP_X + MAP_W // 2 else -10)
        oy = sy + (6 if sy < MAP_Y + MAP_H // 2 else -10)
        for y in range(oy, oy + 5):
            for x in range(ox, ox + 5):
                overlay[cell(x, y)] = OVERLAY_GOLD4
        for i, (dx, dy) in enumerate(((-5, -6), (-7, 2), (3, -8), (8, 8))):
            terrain.append((cell(sx + dx, sy + dy), TREES[i % len(TREES)]))
    mappack = struct.pack("<%dH" % (GRID * GRID), *([TEMPLATE_NONE] * (GRID * GRID))) + bytes(GRID * GRID)
    return mappack, bytes(overlay), terrain


def write(out_dir):
    mappack, overlay, terrain = build()
    waypoints = [cell(x, y) for x, y in starts()]
    lines = []

    def sec(title, kvs):
        lines.append("[%s]" % title)
        lines.extend("%s=%s" % (k, v) for k, v in kvs)
        lines.append("")

    sec("Basic", [("Name", "TF Megamap Test 200x200"), ("NewINIFormat", "4"), ("Player", "Multi1"),
                  ("Official", "no"), ("SoloMission", "False"), ("Theme", "No Theme"), ("CarryOverCap", "-1"),
                  ("CarryOverMoney", "0"), ("Percent", "100"), ("Intro", "<none>"), ("Win", "<none>"),
                  ("Lose", "<none>"), ("Brief", "<none>"), ("Action", "<none>"), ("Author", "TF megamap probe")])
    sec("Map", [("Theater", "TEMPERATE"), ("X", MAP_X), ("Y", MAP_Y), ("Width", MAP_W), ("Height", MAP_H)])
    for name in ("SMUDGE", "CellTriggers", "TeamTypes", "INFANTRY", "Base", "UNITS", "AIRCRAFT", "SHIPS", "Trigs",
                 "STRUCTURES"):
        sec(name, [])
    sec("TERRAIN", terrain)
    for house in HOUSES:
        sec(house, [("Allies", house)] + HOUSE_BLOCK)
    sec("Waypoints", list(enumerate(waypoints)))
    sec("MapPack", uublock_encode(lcw_block_compress(mappack)))
    sec("OverlayPack", uublock_encode(lcw_block_compress(overlay)))

    os.makedirs(out_dir, exist_ok=True)
    base = os.path.join(out_dir, "TFMEGA")
    with open(base + ".mpr", "w", newline="\r\n", encoding="latin-1") as f:
        f.write("\n".join(lines) + "\n")
    with open(base + ".json", "w") as f:
        json.dump({"MapTileX": MAP_X, "MapTileY": MAP_Y, "MapTileWidth": MAP_W, "MapTileHeight": MAP_H,
                   "Theater": "TEMPERATE", "Waypoints": waypoints}, f, separators=(",", ":"))

    size = 512
    pixels = bytearray()
    for py in range(size):
        y = MAP_Y + py * MAP_H // size
        for px in range(size):
            x = MAP_X + px * MAP_W // size
            pixels += bytes((40, 160, 200, 255)) if overlay[cell(x, y)] != OVERLAY_NONE else bytes((40, 70, 40, 255))
    with open(base + ".tga", "wb") as f:
        f.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0]) + struct.pack("<HH", size, size) + bytes([32, 0x20]))
        f.write(pixels)
    print("wrote %s.mpr/.json/.tga, starts %s" % (base, starts()))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    write(sys.argv[1])
