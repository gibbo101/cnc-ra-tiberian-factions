#!/usr/bin/env python3
"""Builds the live TS terrain probe for one TS Theatres map: each TS cell's tile drawn by the DLL as a map entry at the
screen position TS gives it (docs/theatres-ra-style.md). Placeholder art: TS's own tiles, scaled to the HD canvas.

Writes into --out: tiles/<NAME>.ZIP (frames + meta), tileset.xml (<Tile> entries to splice into the theatre's tileset),
tf_ts_live.bin and tf_ts_height.bin (what the probe DLL reads from Documents/CnCRemastered), and with --map-ini the
map's scenario with its Tiberium and starts on the height model's cells.

License: GPL v3.
"""
import argparse
import io
import json
import math
import os
import struct
import sys
import zipfile

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import td_map_to_ra as tdr  # noqa: E402
import ts_map  # noqa: E402
import ts_map_picture as pm  # noqa: E402

CLASSIC_CELL = 24
HD_CELL = 128
BLEED = 1  # TS pixels each diamond is grown by, so rounding never opens a seam between neighbours


def grow(img):
    """The RGBA image with its opaque area grown by BLEED pixels, edge colours repeated."""
    a = np.asarray(img).copy()
    for _ in range(BLEED):
        alpha = a[..., 3] > 0
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            src = np.roll(np.roll(a, dy, 0), dx, 1)
            take = ~alpha & (src[..., 3] > 0)
            a[take] = src[take]
            alpha = a[..., 3] > 0
    return Image.fromarray(a, "RGBA")


# Every frame's canvas, in TS pixels round its cell's ground point: the same for all, so the launcher's draw order
# (by each entry's height on screen) is TS's own, back to front by x + y.
FRAME_HALF_W = 28
FRAME_ABOVE = 192
FRAME_BELOW = 16


def anchored(img, ax, ay):
    """The image on the shared canvas, its point (ax, ay) on the canvas's ground point."""
    if ax > FRAME_HALF_W or img.width - ax > FRAME_HALF_W or ay > FRAME_ABOVE or img.height - ay > FRAME_BELOW:
        sys.exit(f"a frame overflows the shared canvas: {img.size} anchored at {ax}, {ay}")
    canvas = Image.new("RGBA", (2 * FRAME_HALF_W, FRAME_ABOVE + FRAME_BELOW))
    canvas.alpha_composite(img, (FRAME_HALF_W - ax, FRAME_ABOVE - ay))
    return canvas


def frame_of(tileset, rec, light, grown=True):
    """(RGBA image in TS pixels, dx, dy): the sub-tile's diamond with its extra image, and where the diamond's
    top-left sits in it; grown by BLEED unless `grown` is false."""
    dia = tileset.diamond(rec, light)
    layers = [(0, 0, dia)]
    if rec["extra"]:
        ex, ey, ew, eh, data = rec["extra"]
        img = Image.new("RGBA", (ew, eh))
        put = img.load()
        for i, p in enumerate(data):
            if p:
                r, g, b = tileset.palette[p]
                put[i % ew, i // ew] = (min(255, int(r * light[0])), min(255, int(g * light[1])),
                                        min(255, int(b * light[2])), 255)
        layers.append((ex - rec["x"], ey - rec["y"], img))
    x0 = min(l[0] for l in layers)
    y0 = min(l[1] for l in layers)
    x1 = max(l[0] + l[2].width for l in layers)
    y1 = max(l[1] + l[2].height for l in layers)
    canvas = Image.new("RGBA", (x1 - x0 + 2 * BLEED, y1 - y0 + 2 * BLEED))
    for x, y, img in layers:
        canvas.alpha_composite(img, (x - x0 + BLEED, y - y0 + BLEED))
    return (grow(canvas) if grown else canvas), -x0 + BLEED, -y0 + BLEED


def owners(tsmap, tileset, ox, oy, cells=None):
    """(owner, index): per TS screen pixel the index of the cell TS shows there, drawn back to front by x + y with
    TS's depth test (ts_map_picture.convert's ground pass); `cells` gives another state of the map's cells."""
    hw, hh, lp = tsmap.game.half_w, tsmap.game.half_h, tsmap.game.level_px
    cells = tsmap.cells if cells is None else cells
    order = list(cells)
    index = {c: i for i, c in enumerate(order)}
    xs = [(x - y) * hw for x, y in cells]
    ys = [(x + y) * hh - lvl * lp for (x, y), (_t, _s, lvl) in cells.items()]
    width, height = max(xs) + ox + 4 * hw, max(ys) + oy + 8 * hh
    owner = np.full((height, width), -1, np.int32)
    depth = np.full((height, width), 1 << 30, np.int32)
    cache = {}
    for x, y in sorted(cells, key=lambda c: (c[0] + c[1], c[0])):
        tile, sub, lvl = cells[x, y]
        key = (tileset.fixup(tile), sub)
        if key not in cache:
            rec = tileset.record(tile, sub)
            extra = None
            if rec["extra"]:
                ex, ey, ew, eh, data = rec["extra"]
                ez = (np.frombuffer(rec["extra_z"], np.uint8).reshape(eh, ew).astype(np.int32) if rec["extra_z"]
                      else np.zeros((eh, ew), np.int32))
                extra = (ex - rec["x"], ey - rec["y"], np.frombuffer(data, np.uint8).reshape(eh, ew) > 0, ez)
            cache[key] = (np.asarray(tileset.diamond(rec))[..., 3] > 0, tileset.diamond_z(rec), extra)
        dia, dz, extra = cache[key]
        px, py = (x - y) * hw + ox - hw, (x + y) * hh - lvl * lp + oy
        base = -(x + y) * hh
        h, w = dz.shape
        mask = dia & (depth[py:py + h, px:px + w] >= base + dz)
        owner[py:py + h, px:px + w][mask] = index[x, y]
        depth[py:py + h, px:px + w][mask] = (base + dz)[mask]
        if extra:
            dx, dy, em, ez = extra
            eh, ew = ez.shape
            y0, x0 = py + dy, px + dx
            mask = em & (depth[y0:y0 + eh, x0:x0 + ew] >= base + ez)
            owner[y0:y0 + eh, x0:x0 + ew][mask] = index[x, y]
            depth[y0:y0 + eh, x0:x0 + ew][mask] = (base + ez)[mask]
    return owner, index


def build(name, code, out, map_ini=None):
    inst = ts_map.TsInstall()
    tsmap = ts_map.TsMap(inst.maps()[name])
    tileset = ts_map.Tileset(inst, tsmap.theatre)
    game = tsmap.game
    hw, hh, lp, ra_px = game.half_w, game.half_h, game.level_px, game.ra_cell_px
    cells = tsmap.cells
    xs = [(x - y) * hw for x, y in cells]
    ys = [(x + y) * hh - lvl * lp for (x, y), (_t, _s, lvl) in cells.items()]
    ox, oy = -min(xs) + 4 * hw, -min(ys) + 10 * lp
    left, top, right, bottom = pm.local_rect(tsmap, (ox, oy))
    w, h = math.floor((right - left) / ra_px), math.floor((bottom - top) / ra_px)
    grid = 128 if max(w, h) <= 126 else 256
    mapx, mapy = (grid - w) // 2, (grid - h) // 2
    classic = CLASSIC_CELL / ra_px
    hd = HD_CELL / ra_px

    frames = {}  # (asset, shape) -> (classic w, classic h)
    zips = {}
    draws = []

    def encode(asset, sub, img):
        cw, ch = max(1, round(img.width * classic)), max(1, round(img.height * classic))
        big = img.resize((round(cw * HD_CELL / CLASSIC_CELL), round(ch * HD_CELL / CLASSIC_CELL)), Image.LANCZOS)
        bbox = big.getbbox() or (0, 0, 1, 1)
        buf = io.BytesIO()
        big.crop(bbox).save(buf, "TGA")
        base = f"{asset.lower()}-{sub:04d}"
        zips.setdefault(asset, {})[base + ".tga"] = buf.getvalue()
        zips[asset][base + ".meta"] = json.dumps({"size": [big.width, big.height], "crop": list(bbox)}).encode()
        frames[(asset, sub)] = (cw, ch)

    def cell_draw(x, y, state, owner, index, shown, cut_count):
        """The draw record of TS cell (x, y) in a state of the map, or None when TS shows none of it."""
        tile, sub, lvl = state[x, y]
        i = index[x, y]
        if shown[i] == 0:
            return None
        rec = tileset.record(tile, sub)
        raw, dx, dy = frame_of(tileset, rec, tsmap.light(lvl), grown=False)
        gx = (x - y) * hw + ox - hw - dx
        gy = (x + y) * hh - lvl * lp + oy - dy
        a = np.asarray(raw).copy()
        mine = owner[gy:gy + a.shape[0], gx:gx + a.shape[1]] == i
        if mine.shape != a.shape[:2]:
            sys.exit(f"cell {x},{y} reaches past the owner map")
        opaque = a[..., 3] > 0
        if (opaque & ~mine).any():
            a[~mine] = 0
            asset, shape = f"TSC{code}{cut_count[0] // 256:02d}", cut_count[0] % 256
            cut_count[0] += 1
            encode(asset, shape, anchored(grow(Image.fromarray(a, "RGBA")), dx + hw, dy + hh + lvl * lp))
        else:
            asset, shape = f"TSL{tileset.fixup(tile):04d}{lvl:02d}", sub
            if (asset, shape) not in frames:
                encode(asset, shape, anchored(grow(raw), dx + hw, dy + hh + lvl * lp))
        cw, ch = frames[asset, shape]
        # The entry belongs to the RA cell under its ground point; its offset reaches the canvas centre above it.
        gx_, gy_ = (x - y) * hw + ox, (x + y) * hh + oy + hh
        u, v = (gx_ - left) / ra_px, (gy_ - top) / ra_px
        if not (-2 <= u < w + 2 and -2 <= v < h + 2):
            return None
        cu, cv = math.floor(u), math.floor(v)
        offx = round((u - cu) * CLASSIC_CELL)
        offy = round((v - cv) * CLASSIC_CELL + (FRAME_BELOW - FRAME_ABOVE) / 2 * classic)
        return (mapx + cu, mapy + cv, offx, offy, cw, ch, asset, shape, x, y)

    # A cell TS shows whole uses its tile's shared frame; a cell partly behind others gets its own cut to the pixels
    # TS shows of it, so no two entries overlap and the launcher's order between them never matters.
    # Destroyable cliffs: the cells whose pixels change when a cliff collapses go to tf_ts_cliffs.bin twice, intact
    # and collapsed, under the cliff's group; every other cell is the same in both and goes to tf_ts_live.bin.
    collapsed, cliff_piece = pm.collapse_cliffs(cells, tileset)
    states = [cells] + ([{**cells, **collapsed}] if collapsed else [])
    passes = [owners(tsmap, tileset, ox, oy, state) for state in states]
    order = list(cells)
    changed = set()
    if collapsed:
        diff = passes[0][0] != passes[1][0]
        changed = {order[i] for i in np.unique(np.concatenate([passes[0][0][diff], passes[1][0][diff]])) if i >= 0}
        changed |= {c for c, t in collapsed.items() if t != cells[c]}
    points = sorted(set(cliff_piece.values()))

    def cliff_of(c):
        if c in cliff_piece:
            return points.index(cliff_piece[c])
        return min(range(len(points)), key=lambda k: (points[k][0] - c[0]) ** 2 + (points[k][1] - c[1]) ** 2)

    cliff_draws = []
    cut_count = [0]
    for state_no, (state, (owner, index)) in enumerate(zip(states, passes)):
        shown = np.bincount(owner[owner >= 0].ravel(), minlength=len(index))
        for x, y in sorted(state, key=lambda c: (c[0] + c[1], c[0])):
            if state_no and (x, y) not in changed:
                continue
            draw = cell_draw(x, y, state, owner, index, shown, cut_count)
            if draw is None:
                continue
            if (x, y) in changed:
                cliff_draws.append(draw + (cliff_of((x, y)) | state_no << 7,))
            else:
                draws.append(draw)
    cuts = cut_count[0]

    # Every sub-tile of a used tile gets a frame, so each asset's shapes run 0..n-1 with no gaps.
    used = {}
    for (asset, sub) in list(frames):
        if asset.startswith("TSL"):
            used.setdefault(asset, set()).add(sub)
    for asset, subs in used.items():
        fixed, lvl = int(asset[3:7]), int(asset[7:9])
        recs = tileset.records_fixed(fixed) if hasattr(tileset, "records_fixed") else None
        if recs is None:
            tileset.record_fixed(fixed, 0)
            recs = tileset._records[fixed]
        for sub in range(len(recs)):
            if (asset, sub) in frames:
                continue
            base = f"{asset.lower()}-{sub:04d}"
            if recs[sub] is None:
                img = Image.new("RGBA", (4, 4))
                buf = io.BytesIO()
                img.save(buf, "TGA")
                zips[asset][base + ".tga"] = buf.getvalue()
                zips[asset][base + ".meta"] = json.dumps({"size": [4, 4], "crop": [0, 0, 4, 4]}).encode()
                frames[(asset, sub)] = (1, 1)
                continue
            img, dx, dy = frame_of(tileset, recs[sub], tsmap.light(lvl))
            img = anchored(img, dx + hw, dy + hh + lvl * lp)
            cw, ch = max(1, round(img.width * classic)), max(1, round(img.height * classic))
            big = img.resize((round(cw * HD_CELL / CLASSIC_CELL), round(ch * HD_CELL / CLASSIC_CELL)), Image.LANCZOS)
            bbox = big.getbbox() or (0, 0, 1, 1)
            buf = io.BytesIO()
            big.crop(bbox).save(buf, "TGA")
            zips[asset][base + ".tga"] = buf.getvalue()
            zips[asset][base + ".meta"] = json.dumps({"size": [big.width, big.height], "crop": list(bbox)}).encode()
            frames[(asset, sub)] = (cw, ch)

    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    for asset, files in zips.items():
        with zipfile.ZipFile(os.path.join(out, "tiles", asset + ".ZIP"), "w", zipfile.ZIP_STORED) as z:
            for fname, data in sorted(files.items()):
                z.writestr(fname, data)
    with open(os.path.join(out, "tileset.xml"), "w", newline="\r\n") as f:
        for asset, sub in sorted(frames):
            f.write(f"\t\t\t<Tile>\n\t\t\t\t<Key>\n\t\t\t\t\t<Name>{asset}</Name>\n\t\t\t\t\t<Shape>{sub}</Shape>\n"
                    f"\t\t\t\t</Key>\n\t\t\t\t<Value>\n\t\t\t\t\t<Frames>\n"
                    f"\t\t\t\t\t\t<Frame>{asset.lower()}\\{asset.lower()}-{sub:04d}.tga</Frame>\n"
                    f"\t\t\t\t\t</Frames>\n\t\t\t\t</Value>\n\t\t\t</Tile>\n")
    with open(os.path.join(out, "tf_ts_live.bin"), "wb") as f:
        f.write(struct.pack("<4sI", b"TSL1", len(draws)))
        for cx, cy, offx, offy, cw, ch, asset, sub, x, y in draws:
            f.write(struct.pack("<BBhhHH12sBBB", cx, cy, offx, offy, cw, ch, asset.encode(), sub, x & 255, y & 255))
    cliff_path = os.path.join(out, "tf_ts_cliffs.bin")
    if cliff_draws:
        with open(cliff_path, "wb") as f:
            f.write(struct.pack("<4sI", b"TSK1", len(cliff_draws)))
            for cx, cy, offx, offy, cw, ch, asset, sub, x, y, group in cliff_draws:
                f.write(struct.pack("<BBhhHH12sBBBB", cx, cy, offx, offy, cw, ch, asset.encode(), sub, x & 255, y & 255,
                                    group))
    elif os.path.exists(cliff_path):
        os.remove(cliff_path)
    print(f"{name}: {len(draws)} draws, {len(frames)} frames ({cuts} cut-outs) in {len(zips)} ZIPs; map {w}x{h} at "
          f"{mapx},{mapy}; {len(points)} destroyable cliffs, {len(cliff_draws)} cliff draws")
    layout = (hw, hh, lp, ox, oy, left, top, ra_px)
    raland, exits = write_heights(tsmap, tileset, layout, mapx, mapy, w, h, grid, os.path.join(out, "tf_ts_height.bin"),
                                  collapsed, cliff_piece, cliff_of)
    if map_ini:
        write_map_ini(tsmap, tileset, inst, layout, mapx, mapy, w, h, grid, raland, exits, map_ini,
                      os.path.join(out, os.path.basename(map_ini)))


def ground_ts_cell(layout, u, v, qx=0.5, qy=0.5):
    """The TS cell whose ground lies under the point (qx, qy) of map cell (u, v), heights aside."""
    hw, hh, _lp, ox, oy, left, top, ra_px = layout
    sx, sy = left + (u + qx) * ra_px, top + (v + qy) * ra_px
    a, b = (sx - ox) / hw, (sy - oy) / hh
    return math.floor((a + b) / 2), math.floor((b - a) / 2)


def live_ice(tsmap, tileset, layout, mapx, mapy, w, h, grid, clear):
    """The map's ice as [TFIce] runs: the clear cells over a TS ice cell's ground."""
    first = [n for n, (name, _f) in enumerate(tileset.tiles)
             if name in pm.ICE_SETS and (n == 0 or tileset.tiles[n - 1][0] != name)]
    ice = {c for c, (tile, _sub, _lvl) in tsmap.cells.items()
           if any(a <= tileset.fixup(tile) < a + pm.ICE_FULL_TILES for a in first)}
    runs = []
    for v in range(h):
        for u in range(w):
            if ground_ts_cell(layout, u, v) in ice and clear(u, v):
                c = (mapy + v) * grid + mapx + u
                if runs and runs[-1][0] + runs[-1][1] == c:
                    runs[-1][1] += 1
                else:
                    runs.append([c, 1])
    return runs


def write_map_ini(tsmap, tileset, inst, layout, mapx, mapy, w, h, grid, raland, exits, src, path):
    """Copies the map's RA scenario onto its TS theatre, with its Tiberium, start points and ice moved to the RA cells
    over each TS cell's ground, as the height model places it, rather than over where TS draws it raised."""
    hw, hh, lp, ox, oy, left, top, ra_px = layout
    game = tsmap.game
    names = inst.overlay_names()

    def ground_cell(x, y):
        px, py = (x - y) * hw + ox, (x + y) * hh + oy + hh
        return int((px - left) // ra_px), int((py - top) // ra_px)

    def clear(u, v):
        return 0 <= u < w and 0 <= v < h and raland[mapy + v, mapx + u] == 1 and exits[mapy + v, mapx + u] != 0

    secs = tdr.read_ini(src)
    overlay = bytearray(tdr.section_pack(secs, "OverlayPack"))
    tiberium_ids = set(pm.TIBERIUM_OVERLAY.values())
    for i, kind in enumerate(overlay):
        if kind in tiberium_ids:
            overlay[i] = pm.OVERLAY_NONE
    votes = {}
    for (x, y), (kind, _data) in tsmap.overlays().items():
        colour = game.tiberium(names[kind]) if kind < len(names) else None
        u, v = ground_cell(x, y)
        if colour and clear(u, v):
            here = votes.setdefault((u, v), {})
            here[colour] = here.get(colour, 0) + 1
    for (u, v), here in votes.items():
        n = (mapy + v) * grid + mapx + u
        if overlay[n] == pm.OVERLAY_NONE:
            overlay[n] = pm.TIBERIUM_OVERLAY[max(game.tiberium_kinds, key=lambda k: here.get(k, 0))]
    starts = {}
    for n, (x, y) in sorted(tsmap.waypoints().items()):
        if n < 8:
            u0, v0 = ground_cell(x, y)
            spots = [(abs(a) + abs(b), u0 + a, v0 + b) for a in range(-8, 9) for b in range(-8, 9)
                     if clear(u0 + a, v0 + b)]
            if spots:
                _d, u, v = min(spots)
                starts[str(n)] = str((mapy + v) * grid + mapx + u)
    ice = live_ice(tsmap, tileset, layout, mapx, mapy, w, h, grid, clear)
    out, section = [], None
    with open(src, encoding="latin-1") as f:
        lines = f.read().splitlines()
    for line in lines:
        head = line.strip()
        if head.startswith("[") and head.endswith("]"):
            section = head[1:-1]
            out.append(line)
            if section == "OverlayPack":
                out += [f"{k}={v}" for k, v in tdr.uublock_encode(tdr.lcw_block_compress(bytes(overlay)))]
            continue
        if section == "OverlayPack" and "=" in head:
            continue
        if section == "TFIce":
            if out and out[-1].strip() == "[TFIce]":
                out += [f"{i}={c},{n}" for i, (c, n) in enumerate(ice)]
            continue
        if section in ("TFCliffs", "TFCliffArt"):
            if out and out[-1].strip() == f"[{section}]":
                out.pop()
            continue
        if section == "Map" and head.split("=")[0] == "Theater":
            out.append(f"Theater=TS{tsmap.theatre}")
            continue
        if section == "Waypoints" and "=" in head and head.split("=")[0] in starts:
            out.append(f"{head.split('=')[0]}={starts[head.split('=')[0]]}")
            continue
        out.append(line)
    with open(path, "w", encoding="latin-1", newline="\r\n") as f:
        f.write("\n".join(out) + "\n")
    print(f"{os.path.basename(path)}: {sum(1 for b in overlay if b in tiberium_ids)} Tiberium cells, "
          f"{sum(n for _c, n in ice)} ice cells, starts {starts}")


# TS lands a step can never cross. Water is open: the RA land decides which units may enter it.
STEP_BLOCKED = ("rock", "tunnel")
RA_DIRS = ((0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1))  # FacingType N, NE, ... NW


def write_heights(tsmap, tileset, layout, mapx, mapy, w, h, grid, path, collapsed=None, cliff_piece=None,
                  cliff_of=None):
    """Writes the map's TS heights for the probe DLL: its layout, each TS cell's level and ramp, and each RA cell's
    land and the RA directions a ground unit may step out of it by TS's own rule; then each destroyable cliff's
    collapsed levels, ramps, land and exits, and the RA cells whose hit collapses it. Returns the RA land and exits."""
    tsw = max(x for x, _ in tsmap.cells) + 2
    tsh = max(y for _, y in tsmap.cells) + 2

    def ts_cell(u, v, qx=0.5, qy=0.5):
        return ground_ts_cell(layout, u, v, qx, qy)

    def state(cells):
        level = np.zeros((tsh, tsw), np.uint8)
        ramp = np.zeros((tsh, tsw), np.uint8)
        land = np.full((tsh, tsw), "rock", object)
        for (x, y), (tile, sub, lvl) in cells.items():
            rec = tileset.record(tile, sub)
            level[y, x] = lvl
            ramp[y, x] = rec["ramp"] if rec["ramp"] < len(ts_map.RAMP_CORNERS) else 0
            land[y, x] = rec["land"]

        def open_ts(c):
            x, y = c
            return 0 <= x < tsw and 0 <= y < tsh and land[y, x] not in STEP_BLOCKED

        def step_ok(a, b):
            da = int(level[b[1], b[0]]) - int(level[a[1], a[0]])
            return da == 0 or (abs(da) == 1 and (ramp[a[1], a[0]] or ramp[b[1], b[0]]))

        def reaches(a, b, limit=4):
            if not (open_ts(a) and open_ts(b)):
                return False
            x0, x1 = min(a[0], b[0]) - 1, max(a[0], b[0]) + 1
            y0, y1 = min(a[1], b[1]) - 1, max(a[1], b[1]) + 1
            frontier, seen = [a], {a}
            for _ in range(limit):
                nxt = []
                for c in frontier:
                    for dx, dy in RA_DIRS:
                        n = (c[0] + dx, c[1] + dy)
                        if n in seen or not (x0 <= n[0] <= x1 and y0 <= n[1] <= y1) or not open_ts(n) \
                                or not step_ok(c, n):
                            continue
                        if n == b:
                            return True
                        seen.add(n)
                        nxt.append(n)
                frontier = nxt
            return a == b

        raland = np.zeros((grid, grid), np.uint8)
        exits = np.zeros((grid, grid), np.uint8)
        for v in range(-1, h + 1):
            for u in range(-1, w + 1):
                gx, gy = mapx + u, mapy + v
                if not (0 <= gx < grid and 0 <= gy < grid):
                    continue
                c = ts_cell(u, v)
                kind = land[c[1], c[0]] if 0 <= c[0] < tsw and 0 <= c[1] < tsh else "rock"
                # TS Beach is shallow water: only hover and amphibious units may enter it (TS [Beach] Track=0%).
                raland[gy, gx] = 2 if kind in ("water", "beach") else 3 if kind in ("rock", "tunnel") else 1
                for d, (dx, dy) in enumerate(RA_DIRS):
                    if reaches(c, ts_cell(u + dx, v + dy)):
                        exits[gy, gx] |= 1 << d
        return level, ramp, raland, exits

    level, ramp, raland, exits = state(tsmap.cells)
    corners = bytes(v for row in ts_map.RAMP_CORNERS for v in row)
    with open(path, "wb") as f:
        f.write(struct.pack("<4s8f5i", b"TSH1", *layout, mapx, mapy, tsw, tsh, grid))
        f.write(struct.pack("<I", len(ts_map.RAMP_CORNERS)) + corners)
        f.write(level.tobytes() + ramp.tobytes() + raland.tobytes() + exits.tobytes())
        if collapsed:
            level2, ramp2, raland2, exits2 = state({**tsmap.cells, **collapsed})
            ts_changes = [(int(x), int(y), int(level2[y, x]), int(ramp2[y, x]), cliff_of((int(x), int(y))))
                          for y, x in zip(*np.nonzero((level != level2) | (ramp != ramp2)))]
            ra_changes, triggers = [], {}
            for gy, gx in zip(*np.nonzero((raland != raland2) | (exits != exits2))):
                ra_changes.append((int(gy * grid + gx), int(raland2[gy, gx]), int(exits2[gy, gx]),
                                   cliff_of(ts_cell(int(gx) - mapx, int(gy) - mapy))))
            for v in range(h):
                for u in range(w):
                    for qx, qy in ((0.25, 0.25), (0.75, 0.25), (0.25, 0.75), (0.75, 0.75)):
                        c = ts_cell(u, v, qx, qy)
                        if c in cliff_piece:
                            triggers[(mapy + v) * grid + mapx + u] = cliff_of(c)
            f.write(struct.pack("<4sII", b"CLF1", len(set(cliff_piece.values())), len(ts_changes)))
            for change in ts_changes:
                f.write(struct.pack("<HHBBB", *change))
            f.write(struct.pack("<I", len(ra_changes)))
            for change in ra_changes:
                f.write(struct.pack("<HBBB", *change))
            f.write(struct.pack("<I", len(triggers)))
            for cell, k in sorted(triggers.items()):
                f.write(struct.pack("<HB", cell, k))
            print(f"cliffs: {len(ts_changes)} TS cells and {len(ra_changes)} RA cells change, {len(triggers)} trigger "
                  f"cells")
    return raland, exits

if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("map", nargs="?", default="Tiers of Sorrow")
    ap.add_argument("--code", required=True, help="the map's TS Theatres number, naming its cut-out assets")
    ap.add_argument("--out", required=True)
    ap.add_argument("--map-ini", help="the map's RA scenario INI, copied into --out with its Tiberium and starts moved")
    args = ap.parse_args()
    build(args.map, args.code, args.out, args.map_ini)
