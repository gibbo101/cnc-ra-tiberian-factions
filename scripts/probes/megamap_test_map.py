#!/usr/bin/env python3
"""Writes custom skirmish maps on the 256-wide grid (NewINIFormat 4) for checking and stress-testing maps past
128x128 (docs/megamaps.md). Each has an ore field and a few trees at each of eight starts.

Usage: megamap_test_map.py <out_dir> [test|big|maze]
  test  TFMEGA, 200x200 clear ground
  big   TFBIG, 253x253 clear ground, the largest map the grid allows
  maze  TFMAZE, 253x253: winding land corridors in the north, a grid of hundreds of ponds in the south
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from td_map_to_ra import HOUSES, HOUSE_BLOCK, lcw_block_compress, uublock_encode

GRID = 256
LAYOUTS = {"test": ("TFMEGA", "TF Megamap Test 200x200", (28, 28, 200, 200)),
           "big": ("TFBIG", "TF Megamap Big 253x253", (1, 1, 253, 253)),
           "maze": ("TFMAZE", "TF Megamap Maze 253x253", (1, 1, 253, 253))}
MAP_X, MAP_Y, MAP_W, MAP_H = LAYOUTS["test"][2]
TEMPLATE_NONE = 0xFFFF
TEMPLATE_WATER = 1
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


def maze_water():
    """Water cells for the maze: north half, walls every 6 rows with a gap at alternate ends; south half, 2x2
    ponds every 5 cells. Clearings around the starts stay dry."""
    water = set()
    split = MAP_Y + MAP_H // 2
    for y in range(MAP_Y + 8, split, 6):
        gap_left = ((y - MAP_Y) // 6) % 2 == 0
        for x in range(MAP_X, MAP_X + MAP_W):
            in_gap = x < MAP_X + 6 if gap_left else x >= MAP_X + MAP_W - 6
            if not in_gap:
                water.add((x, y))
    for y in range(split + 3, MAP_Y + MAP_H - 2, 5):
        for x in range(MAP_X + 2, MAP_X + MAP_W - 2, 5):
            water.update({(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)})
    for sx, sy in starts():
        water -= {(x, y) for x in range(sx - 12, sx + 13) for y in range(sy - 12, sy + 13)}
    return water


def build(layout):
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
    ttype = [TEMPLATE_NONE] * (GRID * GRID)
    if layout == "maze":
        for x, y in maze_water():
            ttype[cell(x, y)] = TEMPLATE_WATER
    mappack = struct.pack("<%dH" % (GRID * GRID), *ttype) + bytes(GRID * GRID)
    return mappack, bytes(overlay), terrain, ttype


def write(out_dir, layout):
    global MAP_X, MAP_Y, MAP_W, MAP_H
    basename, title, (MAP_X, MAP_Y, MAP_W, MAP_H) = LAYOUTS[layout]
    mappack, overlay, terrain, ttype = build(layout)
    waypoints = [cell(x, y) for x, y in starts()]
    lines = []

    def sec(title, kvs):
        lines.append("[%s]" % title)
        lines.extend("%s=%s" % (k, v) for k, v in kvs)
        lines.append("")

    sec("Basic", [("Name", title), ("NewINIFormat", "4"), ("Player", "Multi1"),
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
    base = os.path.join(out_dir, basename)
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
            if overlay[cell(x, y)] != OVERLAY_NONE:
                pixels += bytes((40, 160, 200, 255))
            elif ttype[cell(x, y)] == TEMPLATE_WATER:
                pixels += bytes((150, 70, 40, 255))
            else:
                pixels += bytes((40, 70, 40, 255))
    with open(base + ".tga", "wb") as f:
        f.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0]) + struct.pack("<HH", size, size) + bytes([32, 0x20]))
        f.write(pixels)
    print("wrote %s.mpr/.json/.tga, starts %s" % (base, starts()))


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] not in LAYOUTS):
        sys.exit(__doc__)
    write(sys.argv[1], sys.argv[2] if len(sys.argv) == 3 else "test")
