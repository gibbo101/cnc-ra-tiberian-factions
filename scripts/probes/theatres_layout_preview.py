#!/usr/bin/env python3
"""Previews a TS map laid flat on RA's grid two ways, coloured by height, for the RA-style Theatres
layout decision (docs/theatres-ra-style.md); with --sizes, the RA size of every TS map both ways.

License: GPL v3.
"""
import argparse
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import ts_map  # noqa: E402
from ts_map_to_ra import LEVEL_ROWS  # noqa: E402

PX = 4
DEAD = (24, 24, 28)
LAND = {"water": (52, 92, 160), "beach": (196, 180, 120), "road": (150, 140, 120), "rock": (110, 96, 84),
        "tunnel": (60, 40, 40), "railroad": (120, 110, 100), "ice": (190, 220, 235), "rough": (120, 130, 80)}


def playable(tsmap):
    """The cells inside the map's LocalSize, as the game's screen rectangle bounds them."""
    lx, ly, lw, lh = tsmap.local
    dx0 = min(x - y for x, y in tsmap.cells)
    dy0 = min(x + y for x, y in tsmap.cells)
    left, right = dx0 + 2 * lx, dx0 + 2 * (lx + lw)
    top, bottom = dy0 + 2 * ly, dy0 + 2 * (ly + lh)
    return {c for c, (_t, _s, lvl) in tsmap.cells.items()
            if left <= c[0] - c[1] < right and top <= c[0] + c[1] - LEVEL_ROWS * lvl < bottom}


def sizes(cells):
    """(axis-aligned w, h) with one RA cell per TS cell; (rotated w, h) at one RA cell per TS cell's area."""
    xs, ys = [x for x, _ in cells], [y for _, y in cells]
    us, vs = [x - y for x, y in cells], [x + y for x, y in cells]
    rot = (math.ceil((max(us) - min(us) + 1) / math.sqrt(2)), math.ceil((max(vs) - min(vs) + 1) / math.sqrt(2)))
    return (max(xs) - min(xs) + 1, max(ys) - min(ys) + 1), rot


def cell_colour(tsmap, tileset, cell, levels):
    t, s, lvl = tsmap.cells[cell]
    rec = tileset.record(t, s)
    if rec["land"] in LAND and rec["land"] != "clear":
        base = LAND[rec["land"]]
    else:
        f = (lvl - levels[0]) / max(1, levels[1] - levels[0])
        base = (int(60 + 90 * f), int(110 + 110 * f), int(50 + 60 * f))
    if rec["ramp"]:
        base = (230, 200, 60)
    return base


def render(tsmap, tileset, cells, sample, size, tib):
    """An image of `size` RA cells; `sample(i, j)` gives the TS cell under RA cell (i, j) or None."""
    lv = [tsmap.cells[c][2] for c in cells]
    levels = (min(lv), max(lv))
    w, h = size
    img = Image.new("RGB", (w * PX, h * PX), DEAD)
    d = ImageDraw.Draw(img)
    grid = {}
    for j in range(h):
        for i in range(w):
            c = sample(i, j)
            if c is None or c not in cells:
                continue
            grid[i, j] = c
            d.rectangle((i * PX, j * PX, i * PX + PX - 1, j * PX + PX - 1), fill=cell_colour(tsmap, tileset, c, levels))
            if c in tib:
                d.rectangle((i * PX + 1, j * PX + 1, i * PX + 2, j * PX + 2), fill=(120, 255, 40))
    for (i, j), c in grid.items():
        lvl = tsmap.cells[c][2]
        ramp = tileset.record(*tsmap.cells[c][:2])["ramp"]
        for di, dj in ((1, 0), (0, 1)):
            n = grid.get((i + di, j + dj))
            if n is None:
                continue
            nramp = tileset.record(*tsmap.cells[n][:2])["ramp"]
            if abs(tsmap.cells[n][2] - lvl) >= 2 and not (ramp or nramp):
                if di:
                    d.line(((i + 1) * PX, j * PX, (i + 1) * PX, j * PX + PX - 1), fill=(0, 0, 0), width=1)
                else:
                    d.line((i * PX, (j + 1) * PX, i * PX + PX - 1, (j + 1) * PX), fill=(0, 0, 0), width=1)
    return img, grid


def mark_starts(img, grid, tsmap):
    where = {c: ij for ij, c in grid.items()}
    d = ImageDraw.Draw(img)
    font = ImageFont.load_default()
    for n, c in tsmap.waypoints().items():
        if n < 8 and c in where:
            i, j = where[c]
            x, y = i * PX + PX // 2, j * PX + PX // 2
            d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=(200, 30, 30), outline=(255, 255, 255))
            d.text((x - 3, y - 6), str(n + 1), fill=(255, 255, 255), font=font)


def preview(name, out_dir):
    inst = ts_map.TsInstall()
    tsmap = ts_map.TsMap(inst.maps()[name])
    tileset = ts_map.Tileset(inst, tsmap.theatre)
    cells = playable(tsmap)
    overlay_names = inst.overlay_names()
    tib = {c for c, (k, _d) in tsmap.overlays().items() if k < len(overlay_names) and "TIB" in overlay_names[k].upper()}
    (aw, ah), (rw, rh) = sizes(cells)
    x0, y0 = min(x for x, _ in cells), min(y for _, y in cells)
    a_img, a_grid = render(tsmap, tileset, cells, lambda i, j: (x0 + i, y0 + j), (aw, ah), tib)
    mark_starts(a_img, a_grid, tsmap)
    u0 = min(x - y for x, y in cells)
    v0 = min(x + y for x, y in cells)
    s2 = math.sqrt(2)

    def rotated(i, j):
        u, v = u0 + (i + 0.5) * s2, v0 + (j + 0.5) * s2
        return round((u + v) / 2), round((v - u) / 2)
    r_img, r_grid = render(tsmap, tileset, cells, rotated, (rw, rh), tib)
    mark_starts(r_img, r_grid, tsmap)
    os.makedirs(out_dir, exist_ok=True)
    stem = name.replace(" ", "_")
    a_img.save(os.path.join(out_dir, f"{stem}_A_cells_square_{aw}x{ah}.png"))
    r_img.save(os.path.join(out_dir, f"{stem}_B_screen_upright_{rw}x{rh}.png"))
    lv = sorted({tsmap.cells[c][2] for c in cells})
    print(f"{name}: {len(cells)} playable cells; A {aw}x{ah}, B {rw}x{rh}; levels {lv}")


def all_sizes():
    inst = ts_map.TsInstall()
    rows = []
    for name, text in sorted(inst.maps().items()):
        cells = playable(ts_map.TsMap(text))
        (aw, ah), (rw, rh) = sizes(cells)
        rows.append((name, aw, ah, rw, rh))
        print(f"{name:28s} A {aw:3d}x{ah:3d}   B {rw:3d}x{rh:3d}")
    for label, k in (("A", 1), ("B", 3)):
        fit128 = sum(max(r[k], r[k + 1]) <= 128 for r in rows)
        fit256 = sum(max(r[k], r[k + 1]) <= 256 for r in rows)
        print(f"{label}: {fit128} fit 128, {fit256} fit 256, of {len(rows)}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("map", nargs="?", default="Pentagram")
    ap.add_argument("--out", default=os.path.expanduser("~/Desktop/Tiberian Factions/theatres-ra-style"))
    ap.add_argument("--sizes", action="store_true")
    args = ap.parse_args()
    all_sizes() if args.sizes else preview(args.map, args.out)
