"""Probe: a TS map drawn as TS draws it and laid over RA's grid as per-map tile patches.

Renders the map's ground in TS's own camera (tiles, heights 12 px a level, cliff faces, [Lighting]),
crops it to the map's LocalSize, scales it to 128 px per RA cell (TF's TS art scale, 33.94 TS px a
cell) and writes the RA map (.mpr triplet) plus its TILEPATCHES. Passability per RA cell comes from
the TS cells visible in it, with TS's step rule between neighbours.
"""
import argparse
import io
import math
import os
import sys
from collections import deque

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import steam_library  # noqa: E402
import td_map_to_ra  # noqa: E402
import ts_map  # noqa: E402
import ts_map_to_ra  # noqa: E402
import ts_tilepatch_probe  # noqa: E402

CELL = 128
TS_PX = CELL / 3.7712          # TS screen pixels per RA cell, TF's TS art scale
LEVEL_PX = 12                  # OpenTS LEVEL_PIXEL_H
HALF_W, HALF_H = 24, 12
RA_W = 128
TEMPLATE_CLEAR, TEMPLATE_WATER, TEMPLATE_ROCK = 0xFFFF, 1, 97
LOCAL_REACH = 3                # TS steps a connection between neighbouring RA cells may take


def render(tsmap, tileset):
    """The map's ground as TS draws it: RGB picture, owner cell per pixel, and a cliff-face mask."""
    cells = tsmap.cells
    xs = [(x - y) * HALF_W for x, y in cells]
    ys = [(x + y) * HALF_H - lvl * LEVEL_PX for (x, y), (_t, _s, lvl) in cells.items()]
    ox, oy = -min(xs) + HALF_W, -min(ys) + 8 * LEVEL_PX
    width, height = max(xs) + ox + HALF_W + 1, max(ys) + oy + 2 * HALF_H + 1
    pic = np.zeros((height, width, 3), np.uint8)
    owner = np.full((height, width), -1, np.int32)
    face = np.zeros((height, width), bool)
    index = {c: i for i, c in enumerate(cells)}
    cache = {}
    for (x, y) in sorted(cells, key=lambda c: (c[0] + c[1], c[0])):
        tile, sub, lvl = cells[x, y]
        key = (tile, sub, lvl)
        if key not in cache:
            rec = tileset.record(tile, sub)
            light = tsmap.light(lvl)
            dia = np.asarray(tileset.diamond(rec, light))
            extra = None
            if rec["extra"]:
                ex, ey, ew, eh, data = rec["extra"]
                img = np.zeros((eh, ew, 4), np.uint8)
                for i, p in enumerate(data):
                    if p:
                        r, g, b = tileset.palette[p]
                        img[i // ew, i % ew] = (min(255, int(r * light[0])), min(255, int(g * light[1])),
                                                min(255, int(b * light[2])), 255)
                extra = (ex - rec["x"], ey - rec["y"], img, rec["ramp"] == 0)
            cache[key] = (dia, extra)
        dia, extra = cache[key]
        px, py = (x - y) * HALF_W + ox - HALF_W, (x + y) * HALF_H - lvl * LEVEL_PX + oy
        mask = dia[..., 3] > 0
        h, w = mask.shape
        pic[py:py + h, px:px + w][mask] = dia[..., :3][mask]
        owner[py:py + h, px:px + w][mask] = index[x, y]
        face[py:py + h, px:px + w][mask] = False
        if extra:
            dx, dy, img, is_face = extra
            m = img[..., 3] > 0
            eh, ew = m.shape
            y0, x0 = py + dy, px + dx
            pic[y0:y0 + eh, x0:x0 + ew][m] = img[..., :3][m]
            owner[y0:y0 + eh, x0:x0 + ew][m] = index[x, y]
            face[y0:y0 + eh, x0:x0 + ew][m] = is_face
    return pic, owner, face, list(cells), (ox, oy)


def local_rect(tsmap, origin):
    """The picture rectangle TS shows for the map's LocalSize."""
    lx, ly, lw, lh = tsmap.local
    dx0 = min(x - y for x, y in tsmap.cells)
    dy0 = min(x + y for x, y in tsmap.cells)
    ox, oy = origin
    left = (dx0 + 2 * lx) * HALF_W + ox
    right = (dx0 + 2 * (lx + lw)) * HALF_W + ox
    top = (dy0 + 2 * ly) * HALF_H + oy
    bottom = (dy0 + 2 * (ly + lh)) * HALF_H + oy + 2 * HALF_H
    return left, top, right, bottom


def convert(tsmap, tileset, overlay_names):
    pic, owner, face, order, origin = render(tsmap, tileset)
    left, top, right, bottom = local_rect(tsmap, origin)
    w, h = math.floor((right - left) / TS_PX), math.floor((bottom - top) / TS_PX)
    if w > 126 or h > 126:
        raise SystemExit(f"{tsmap.name}: {w}x{h} RA cells, larger than 126")

    def sample(u, v, fx=0.5, fy=0.5):
        px = int(left + (u + fx) * TS_PX)
        py = int(top + (v + fy) * TS_PX)
        return owner[py, px], face[py, px]

    rec = {}

    def info(i):
        if i not in rec:
            t, s, lvl = tsmap.cells[order[i]]
            r = tileset.record(t, s)
            rec[i] = (r["land"], lvl, r["ramp"])
        return rec[i]

    land = [[None] * w for _ in range(h)]
    centre = [[-1] * w for _ in range(h)]
    for v in range(h):
        for u in range(w):
            kinds = []
            for fx, fy in ((0.5, 0.5), (0.2, 0.2), (0.8, 0.2), (0.2, 0.8), (0.8, 0.8)):
                i, f = sample(u, v, fx, fy)
                kinds.append("void" if i < 0 else "face" if f else info(i)[0])
            i, _ = sample(u, v)
            centre[v][u] = i
            blocked = sum(k in ("face", "rock", "tunnel", "void") for k in kinds)
            if kinds.count("water") >= 3:
                land[v][u] = "water"
            elif kinds[0] in ("face", "rock", "tunnel", "void") or blocked >= 3:
                land[v][u] = "rock"
            else:
                land[v][u] = "clear"

    pos = {c: i for i, c in enumerate(order)}

    def ts_ok(c):
        return c in tsmap.cells and info(pos[c])[0] not in ("rock", "water", "tunnel")

    def linked(a, b):
        """TS can walk from cell a to cell b within a few steps."""
        ca, cb = order[a], order[b]
        seen, queue = {ca}, deque([(ca, 0)])
        while queue:
            c, d = queue.popleft()
            if c == cb:
                return True
            if d == LOCAL_REACH:
                continue
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (c[0] + dx, c[1] + dy)
                    if n in seen or not ts_ok(n):
                        continue
                    ea, eb = info(pos[c]), info(pos[n])
                    if ts_map_to_ra.can_step(ea[1], ea[2], eb[1], eb[2]):
                        seen.add(n)
                        queue.append((n, d + 1))
        return False

    steps_blocked = 0
    for v in range(h):
        for u in range(w):
            for du, dv in ((1, 0), (0, 1), (1, 1), (-1, 1)):
                a, b = (u, v), (u + du, v + dv)
                if not (0 <= b[0] < w and 0 <= b[1] < h):
                    continue
                if land[a[1]][a[0]] != "clear" or land[b[1]][b[0]] != "clear":
                    continue
                ia, ib = centre[a[1]][a[0]], centre[b[1]][b[0]]
                if ia == ib or linked(ia, ib):
                    continue
                lower = a if info(ia)[1] < info(ib)[1] else b
                land[lower[1]][lower[0]] = "rock"
                steps_blocked += 1

    mapx, mapy = (RA_W - w) // 2, (RA_W - h) // 2
    ttype = [td_map_to_ra.RA_TEMPLATE_NONE] * (RA_W * RA_W)
    for v in range(h):
        for u in range(w):
            ttype[(mapy + v) * RA_W + mapx + u] = {"clear": TEMPLATE_CLEAR, "water": TEMPLATE_WATER,
                                                   "rock": TEMPLATE_ROCK}[land[v][u]]
    mappack = b"".join(td_map_to_ra.struct.pack("<H", t) for t in ttype) + bytes(RA_W * RA_W)

    def ra_cell_of(x, y):
        lvl = tsmap.cells.get((x, y), (0, 0, 0))[2]
        px = (x - y) * HALF_W + origin[0]
        py = (x + y) * HALF_H - lvl * LEVEL_PX + origin[1] + HALF_H
        return int((px - left) / TS_PX), int((py - top) / TS_PX)

    def nearest_clear(u, v):
        for r in range(6):
            for a in range(-r, r + 1):
                for b in range(-r, r + 1):
                    if 0 <= u + a < w and 0 <= v + b < h and land[v + b][u + a] == "clear":
                        return u + a, v + b
        return u, v

    overlay = bytearray([td_map_to_ra.OVERLAY_NONE]) * (RA_W * RA_W)
    tib = 0
    for (x, y), (kind, _data) in tsmap.overlays().items():
        if overlay_names[kind].startswith("TIB"):
            u, v = ra_cell_of(x, y)
            if 0 <= u < w and 0 <= v < h and land[v][u] == "clear":
                overlay[(mapy + v) * RA_W + mapx + u] = td_map_to_ra.OVERLAY_TIB01
                tib += 1
    starts = []
    for n, (x, y) in sorted(tsmap.waypoints().items()):
        if n < 8:
            u, v = nearest_clear(*ra_cell_of(x, y))
            starts.append((mapy + v) * RA_W + mapx + u)

    crop = Image.fromarray(pic).crop((left, top, left + int(round(w * TS_PX)), top + int(round(h * TS_PX))))
    big = crop.resize((w * CELL, h * CELL), Image.LANCZOS)
    stats = {"size": (w, h), "steps_blocked": steps_blocked, "tiberium": tib, "starts": len(starts),
             "rock": sum(r.count("rock") for r in land), "water": sum(r.count("water") for r in land)}
    return big, crop, land, (mapx, mapy, w, h), mappack, bytes(overlay), starts, ttype, stats


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("map", help="TS map name, e.g. 'Tiers of Sorrow'")
    ap.add_argument("key", help="RA map file name without extension, e.g. TSTIERS")
    ap.add_argument("--mod", help="mod folder that gets the TILEPATCHES")
    ap.add_argument("--maps", help="folder that gets the .mpr triplet")
    ap.add_argument("--preview", help="folder for preview PNGs")
    args = ap.parse_args()
    inst = ts_map.TsInstall()
    tsmap = ts_map.TsMap(inst.maps()[args.map])
    tileset = ts_map.Tileset(inst, tsmap.theatre)
    big, crop, land, bounds, mappack, overlay, starts, ttype, stats = convert(tsmap, tileset, inst.overlay_names())
    print(args.map, stats)
    if args.preview:
        os.makedirs(args.preview, exist_ok=True)
        crop.save(os.path.join(args.preview, f"{args.key}_ts.png"))
        colours = {"clear": (0, 0, 0, 0), "water": (40, 90, 220, 140), "rock": (220, 40, 40, 150)}
        over = Image.new("RGBA", big.size)
        for v, row in enumerate(land):
            for u, k in enumerate(row):
                over.paste(colours[k], (u * CELL, v * CELL, (u + 1) * CELL, (v + 1) * CELL))
        Image.alpha_composite(big.convert("RGBA"), over).resize((big.width // 4, big.height // 4)).save(
            os.path.join(args.preview, f"{args.key}_land.png"))
    if not args.mod or not args.maps:
        return
    game_dir = str(steam_library.path("common/CnCRemastered"))
    n = ts_tilepatch_probe.write_map(args.mod, "RA", args.key, big, ts_tilepatch_probe.patch_header(game_dir))
    buf = io.BytesIO()
    crop.save(buf, "PNG")
    mapx, mapy, w, h = bounds
    os.makedirs(args.maps, exist_ok=True)
    td_map_to_ra.write_triplet(os.path.join(args.maps, f"{args.key}.mpr"), f"TS {args.map}", "TEMPERATE",
                               mapx, mapy, w, h, mappack, overlay, starts, [], [], ttype, buf.getvalue())
    print(f"{n} patches, map {w}x{h} at ({mapx},{mapy})")


if __name__ == "__main__":
    main()
