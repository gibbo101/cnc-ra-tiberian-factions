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


def resized(img, size):
    """The RGBA image at `size`, its colour filled outward past its edge first, so Lanczos never rings against the
    transparent surround into a light seam."""
    a = np.asarray(img).copy()
    for _ in range(8):
        alpha = a[..., 3] > 0
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            src = np.roll(np.roll(a, dy, 0), dx, 1)
            take = ~alpha & (src[..., 3] > 0)
            a[take, :3] = src[take, :3]
            a[take, 3] = 1
            alpha = a[..., 3] > 0
    rgb = Image.fromarray(a[..., :3], "RGB").resize(size, Image.LANCZOS)
    return Image.merge("RGBA", (*rgb.split(), img.getchannel("A").resize(size, Image.LANCZOS)))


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


# Map object kinds, as the DLL redraws them over a unit: a standing one when it is in front, a flat one never, a
# bridge deck when it is in front and above the unit.
STANDING, FLAT, DECK = 1, 2, 3
SHADOW_ALPHA = 115  # TS's shadow leaves 55% of the ground under it


def map_objects(tsmap, tileset, inst, ox, oy, owner, order):
    """The map's objects as TS draws them over its ground: tile animations, overlays other than Tiberium and walls,
    trees and neutral buildings, back to front with their shadows. Returns (RGBA layer, per-pixel object, objects as
    (anchor x, anchor y, kind, level), blocked TS cells, bridge decks {TS cell: levels raised}). Each layer pixel
    belongs to one object and shows only where no higher ground in front of the object covers it."""
    art = pm.Art(inst, tsmap.theatre)
    names = inst.overlay_names()
    game = tsmap.game
    hw, hh, lp = game.half_w, game.half_h, game.level_px
    cells = tsmap.cells
    height, width = owner.shape
    rgba = np.zeros((height, width, 4), np.uint8)
    who = np.full((height, width), -1, np.int32)
    objs, blocked, decks = [], set(), {}

    def level(x, y):
        return cells.get((x, y), (0, 0, 0))[2]

    def centre(x, y):
        return (x - y) * hw + ox, (x + y) * hh - level(x, y) * lp + oy + hh

    def lit(pal, x, y):
        return (pal * np.array(tsmap.light(level(x, y)))).clip(0, 255).astype(np.uint8)

    def blit(frame, canvas, pal, cx, cy, oid, shadow=False):
        cw, ch = canvas
        fx, fy, fw, fh, pix = frame
        if not fw or not fh:
            return
        idx = np.frombuffer(pix, np.uint8).reshape(fh, fw)
        x0, y0 = int(cx - cw // 2 + fx), int(cy - ch // 2 + fy)
        ys, xs = slice(max(0, y0), min(height, y0 + fh)), slice(max(0, x0), min(width, x0 + fw))
        if ys.start >= ys.stop or xs.start >= xs.stop:
            return
        m = idx[ys.start - y0:ys.stop - y0, xs.start - x0:xs.stop - x0] > 0
        region, mine = rgba[ys, xs], who[ys, xs]
        if shadow:
            body = m & (region[..., 3] == 255)
            region[body, :3] = (region[body, :3] * 0.55).astype(np.uint8)
            bare = m & (region[..., 3] == 0)
            region[bare] = (0, 0, 0, SHADOW_ALPHA)
            mine[bare] = oid
            return
        sub = idx[ys.start - y0:ys.stop - y0, xs.start - x0:xs.stop - x0]
        region[m, :3] = pal[sub[m]]
        region[m, 3] = 255
        mine[m] = oid

    def add(anchor, kind, lvl):
        objs.append((anchor[0], anchor[1], kind, lvl))
        return len(objs) - 1

    for (x, y) in sorted(cells, key=lambda c: (c[0] + c[1], c[0])):
        tile, sub, lvl = cells[x, y]
        anim = tileset.anims.get(tileset.fixup(tile))
        if not anim or anim[3] != sub:
            continue
        shp = art.shp(anim[0])
        if shp and shp[2]:
            cx, cy = centre(x, y)
            frame = max(shp[2], key=lambda f: f[2] * f[3])
            blit(frame, shp[:2], lit(art.iso, x, y), cx + anim[1], cy + anim[2], add((x, y), STANDING, lvl))
    # Tile animations are ground art: they bleed as the ground tiles do, so the ground's bleed never shows past them.
    for _ in range(BLEED):
        empty = rgba[..., 3] == 0
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            take = empty & (np.roll(np.roll(who, dy, 0), dx, 1) >= 0)
            rgba[take] = np.roll(np.roll(rgba, dy, 0), dx, 1)[take]
            who[take] = np.roll(np.roll(who, dy, 0), dx, 1)[take]
            empty = rgba[..., 3] == 0

    flat, standing = [], []
    for (x, y), (kind, data) in tsmap.overlays().items():
        name = names[kind] if kind < len(names) else ""
        if game.tiberium(name) or name in game.walls:
            continue
        if pm.HIGH_BRIDGES.match(name) or pm.LOW_BRIDGES.match(name):
            decks[x, y] = pm.BRIDGE_LIFT if pm.HIGH_BRIDGES.match(name) else 0
        elif pm.BLOCKING_OVERLAYS.match(name):
            blocked.add((x, y))
        (flat if pm.FLAT_OVERLAYS.match(name) else standing).append((x + y, x, "overlay", name, (x, y, data)))
    for _d, _x, _what, name, (x, y, data) in sorted(flat, key=lambda o: (o[0], o[1])):
        shp = art.shp(name)
        if shp and shp[2]:
            cx, cy = centre(x, y)
            kind = DECK if pm.LOW_BRIDGES.match(name) else FLAT
            blit(shp[2][min(data, len(shp[2]) - 1)], shp[:2], lit(art.palette_for(name), x, y), cx, cy,
                 add((x, y), kind, level(x, y)))
    for (x, y), name in tsmap.terrain().items():
        standing.append((x + y, x, "terrain", name, (x, y, 0)))
        blocked.add((x, y))
    for owner_name, name, x, y in tsmap.objects("Structures"):
        if owner_name.lower() not in ("neutral", "special", "civilian"):
            continue
        if (art.rules.get(name) or {}).get("InvisibleInGame", "").lower() in ("yes", "true"):
            continue
        fw, fh = art.foundation(name)
        standing.append((x + y + fw + fh - 2, x, "structure", name, (x, y, (fw, fh))))
        blocked.update((x + a, y + b) for a in range(fw) for b in range(fh))
    for _d, _x, what, name, (x, y, data) in sorted(standing, key=lambda o: (o[0], o[1])):
        shp = art.shp(name)
        if not shp or not shp[2]:
            continue
        canvas, frames = shp[:2], shp[2]
        cx, cy = centre(x, y)
        if what == "overlay":
            high = pm.HIGH_BRIDGES.match(name)
            oid = add((x, y), DECK if high else STANDING, level(x, y) + (pm.BRIDGE_LIFT if high else 0))
            blit(frames[min(data, len(frames) - 1)], canvas, lit(art.palette_for(name), x, y), cx,
                 cy - hh - 1 if high else cy, oid)
            continue
        anchor = (x, y) if what == "terrain" else (x + data[0] - 1, y + data[1] - 1)
        oid = add(anchor, STANDING, level(x, y))
        if what != "terrain":
            cy -= hh
        half = len(frames) // 2
        if half and len(frames) % 2 == 0:
            blit(frames[half], canvas, None, cx, cy, oid, shadow=True)
        pal = art.palette_for(name) if what == "terrain" else art.structure_palette(name)
        blit(frames[0], canvas, lit(pal, x, y), cx, cy, oid)

    # A layer pixel hides where TS shows ground of a cell in front of its object and a level or more above it.
    tdepth = np.array([x + y for x, y in order] + [-(1 << 20)], np.int32)
    tlevel = np.array([cells[c][2] for c in order] + [0], np.int32)
    odepth = np.array([x + y for x, y, _k, _l in objs] + [0], np.int32)
    olevel = np.array([lvl for _x, _y, _k, lvl in objs] + [0], np.int32)
    t = np.where(owner >= 0, owner, len(order))
    hidden = (who >= 0) & (tdepth[t] > odepth[who]) & (tlevel[t] >= olevel[who] + 1)
    rgba[hidden] = 0
    who[hidden] = -1
    return rgba, who, objs, blocked, decks


def ground_ra_cell(layout, x, y):
    """(u, v): the map cell over the ground of TS cell (x, y), heights aside."""
    hw, hh, _lp, ox, oy, left, top, ra_px = layout
    px, py = (x - y) * hw + ox, (x + y) * hh + oy + hh
    return int((px - left) // ra_px), int((py - top) // ra_px)


def live_tubes(tsmap, layout, mapx, mapy, w, h, grid):
    """The map's tunnels as [TFTubes] rows (mouth, far mouth, steps, cell past the far mouth) on the RA cells over each
    TS cell's ground, and the TS cells and RA cells each tunnel opens: its mouths and the cells outside them."""
    rows, ts_open, ra_open = {}, set(), set()
    for (ex, ey), enter_dir, (xx, xy), steps in tsmap.tubes():
        dx, dy = pm.TS_FACINGS[enter_dir]
        lx, ly = pm.TS_FACINGS[steps[-1] if steps else enter_dir]
        ts_ends = [(ex - dx, ey - dy), (ex, ey), (xx, xy), (xx + lx, xy + ly)]
        ends = [ground_ra_cell(layout, *c) for c in ts_ends]
        if not all(0 <= u < w and 0 <= v < h for u, v in ends) or ends[1] == ends[2]:
            continue
        ts_open.update(ts_ends)
        ra_open.update(ends)
        number = [(mapy + v) * grid + mapx + u for u, v in ends]
        rows.setdefault((number[1], number[2]), (len(steps), number[3]))
    return [(a, b, n, beyond) for (a, b), (n, beyond) in sorted(rows.items())], ts_open, ra_open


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
        big = resized(img, (round(cw * HD_CELL / CLASSIC_CELL), round(ch * HD_CELL / CLASSIC_CELL)))
        bbox = big.getbbox() or (0, 0, 1, 1)
        buf = io.BytesIO()
        big.crop(bbox).save(buf, "TGA")
        base = f"{asset.lower()}-{sub:04d}"
        zips.setdefault(asset, {})[base + ".tga"] = buf.getvalue()
        zips[asset][base + ".meta"] = json.dumps({"size": [big.width, big.height], "crop": list(bbox)}).encode()
        frames[(asset, sub)] = (cw, ch)

    def frame_at(x, y, state):
        """(RGBA array, left, top): cell (x, y)'s whole frame in a state of the map, placed in picture pixels."""
        tile, sub, lvl = state[x, y]
        raw, dx, dy = frame_of(tileset, tileset.record(tile, sub), tsmap.light(lvl), grown=False)
        return np.asarray(raw), (x - y) * hw + ox - hw - dx, (x + y) * hh - lvl * lp + oy - dy

    def shown_picture(state, owner, index):
        """The map as TS shows it in a state: each pixel in the colour of the cell that owns it."""
        picture = np.zeros(owner.shape + (4,), np.uint8)
        for (x, y) in state:
            a, gx, gy = frame_at(x, y, state)
            mine = owner[gy:gy + a.shape[0], gx:gx + a.shape[1]] == index[x, y]
            picture[gy:gy + a.shape[0], gx:gx + a.shape[1]][mine] = a[mine]
        return picture

    def cell_draw(x, y, state, owner, index, shown, cut_count, picture):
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
            # A cut-out's bleed takes the colours TS shows round it, so it never carries its own edge over a neighbour.
            a[~mine] = 0
            near = mine.copy()
            for _ in range(BLEED):
                near |= np.roll(near, 1, 0) | np.roll(near, -1, 0) | np.roll(near, 1, 1) | np.roll(near, -1, 1)
            region = owner[gy:gy + a.shape[0], gx:gx + a.shape[1]]
            fringe = near & ~mine & (region >= 0)
            a[fringe] = picture[gy:gy + a.shape[0], gx:gx + a.shape[1]][fringe]
            grown = np.asarray(grow(Image.fromarray(a, "RGBA"))).copy()
            grown[~near] = 0
            asset, shape = f"TSC{code}{cut_count[0] // 256:02d}", cut_count[0] % 256
            cut_count[0] += 1
            encode(asset, shape, anchored(Image.fromarray(grown, "RGBA"), dx + hw, dy + hh + lvl * lp))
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
        picture = shown_picture(state, owner, index)
        for x, y in sorted(state, key=lambda c: (c[0] + c[1], c[0])):
            if state_no and (x, y) not in changed:
                continue
            draw = cell_draw(x, y, state, owner, index, shown, cut_count, picture)
            if draw is None:
                continue
            if (x, y) in changed:
                cliff_draws.append(draw + (cliff_of((x, y)) | state_no << 7,))
            else:
                draws.append(draw)
    cuts = cut_count[0]

    # Map objects: each one's pixels in a frame of its own, anchored at the cell under its front cell's ground.
    layer, who, objs, blocked, decks = map_objects(tsmap, tileset, inst, ox, oy, passes[0][0], order)
    ys, xs = np.nonzero(who >= 0)
    ids = who[ys, xs]
    box = [np.full(len(objs), 1 << 30), np.full(len(objs), 1 << 30), np.full(len(objs), -1), np.full(len(objs), -1)]
    np.minimum.at(box[0], ids, xs)
    np.minimum.at(box[1], ids, ys)
    np.maximum.at(box[2], ids, xs)
    np.maximum.at(box[3], ids, ys)
    object_draws = []
    for k, oid in enumerate(np.unique(ids)):
        fx, fy, kind, lvl = objs[oid]
        x0, y0, x1, y1 = (int(b[oid]) for b in box)
        img = layer[y0:y1 + 1, x0:x1 + 1].copy()
        img[who[y0:y1 + 1, x0:x1 + 1] != oid] = 0
        asset, shape = f"TSO{code}{k // 256:02d}", k % 256
        encode(asset, shape, Image.fromarray(img, "RGBA"))
        cw, ch = frames[asset, shape]
        u, v = ((fx - fy) * hw + ox - left) / ra_px, ((fx + fy) * hh + oy + hh - top) / ra_px
        if not (-2 <= u < w + 2 and -2 <= v < h + 2):
            continue
        cu, cv = math.floor(u), math.floor(v)
        offx = round(((x0 + x1 + 1) / 2 - left) / ra_px * CLASSIC_CELL - cu * CLASSIC_CELL)
        offy = round(((y0 + y1 + 1) / 2 - top) / ra_px * CLASSIC_CELL - cv * CLASSIC_CELL)
        object_draws.append((mapx + cu, mapy + cv, offx, offy, cw, ch, asset, shape, fx, fy, kind, min(lvl, 255)))

    layout = (hw, hh, lp, ox, oy, left, top, ra_px)
    ice_assets, ice_cells, ice_cuts = live_ice_tiles(tsmap, tileset, layout, mapx, mapy, w, h, code, passes[0],
                                                     encode, frames)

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
            big = resized(img, (round(cw * HD_CELL / CLASSIC_CELL), round(ch * HD_CELL / CLASSIC_CELL)))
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
    with open(os.path.join(out, "tf_ts_objects.bin"), "wb") as f:
        f.write(struct.pack("<4sI", b"TSO1", len(object_draws)))
        for cx, cy, offx, offy, cw, ch, asset, sub, x, y, kind, lvl in object_draws:
            f.write(struct.pack("<BBhhHH12sBBBBB", cx, cy, offx, offy, cw, ch, asset.encode(), sub, x & 255, y & 255,
                                kind, lvl))
    write_ice(os.path.join(out, "tf_ts_ice.bin"), tsmap, tileset, code, ice_assets, ice_cells)
    print(f"{name}: {len(draws)} draws, {len(frames)} frames ({cuts} cut-outs) in {len(zips)} ZIPs; map {w}x{h} at "
          f"{mapx},{mapy}; {len(points)} destroyable cliffs, {len(cliff_draws)} cliff draws; {len(object_draws)} "
          f"objects, {len(blocked)} blocked TS cells, {len(decks)} bridge decks; {len(ice_cells)} TS ice cells "
          f"({ice_cuts} cut)")
    tubes, ts_open, ra_open = live_tubes(tsmap, layout, mapx, mapy, w, h, grid)
    ra_rock = {ground_ra_cell(layout, *c) for c in blocked} - ra_open
    raland, exits = write_heights(tsmap, tileset, layout, mapx, mapy, w, h, grid, os.path.join(out, "tf_ts_height.bin"),
                                  collapsed, cliff_piece, cliff_of, (blocked, decks, ts_open, ra_rock, ra_open))
    if map_ini:
        write_map_ini(tsmap, tileset, inst, layout, mapx, mapy, w, h, grid, raland, exits, tubes, map_ini,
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


# TS ice cell codes for the DLL: a tile of an ice set (0-63), water, a shore piece, or any other tile.
ICE_TILES, ICE_WATER, ICE_SHORE, ICE_OTHER = 64, 64, 65, 255


def ice_codes(tsmap, tileset):
    """{TS cell: its ice code}, and the first tile of each ice set."""
    sets = {}
    for n, (name, _f) in enumerate(tileset.tiles):
        if name in pm.ICE_SETS:
            sets.setdefault(name, n)
    codes = {}
    for c, (tile, _sub, _lvl) in tsmap.cells.items():
        fixed = tileset.fixup(tile)
        name = tileset.tiles[fixed][0]
        codes[c] = fixed - sets[name] if name in sets else {"Water": ICE_WATER, "Shore Pieces": ICE_SHORE}.get(
            name, ICE_OTHER)
    return codes, sets


# TS's edge tile for each set of solid neighbours (OpenTS IceSetLut): -1 open water, -2 the tile before cracked ice.
ICE_EDGE_LUT = (
    -1, 33, 2, 2, 34, 37, 2, 2, 4, 26, 6, 6, 4, 26, 6, 6, 35, 45, 17, 17, 38, 41, 17, 17, 4, 26, 6, 6, 4, 26, 6, 6,
    8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14, 8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12,
    23, 14, 14, 32, 36, 25, 25, 44, 40, 25, 25, 19, 30, 20, 20, 19, 30, 20, 20, 39, 43, 29, 29, 42, 46, 29, 29, 19, 30,
    20, 20, 19, 30, 20, 20, 8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14, 8, 21, 10, 10, 27, 31, 10,
    10, 12, 23, 14, 14, 12, 23, 14, 14, 1, 1, 3, 3, 16, 16, 3, 3, 5, 5, 7, 7, 5, 5, 7, 7, 24, 24, 18, 18, 28, 28, 18,
    18, 5, 5, 7, 7, 5, 5, 7, 7, 9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2, 9, 9, 11, 11, 22, 22,
    11, 11, 13, 13, -2, -2, 13, 13, -2, -2, 1, 1, 3, 3, 16, 16, 3, 3, 5, 5, 7, 7, 5, 5, 7, 7, 24, 24, 18, 18, 28, 28,
    18, 18, 5, 5, 7, 7, 5, 5, 7, 7, 9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2, 9, 9, 11, 11, 22,
    22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2)
ICE_CRACKED_TILE, ICE_EDGE_TILE = 16, 17
# The neighbours TS's ice rules read, with their bits: four for full ice, eight for edges.
ICE_FULL_SIDES = (((0, -1), 1), ((1, 0), 2), ((0, 1), 4), ((-1, 0), 8))
ICE_EDGE_SIDES = (((1, -1), 1), ((1, 0), 2), ((1, 1), 4), ((0, 1), 8), ((-1, 1), 16), ((-1, 0), 32), ((-1, -1), 64),
                  ((0, -1), 128))


def ice_reachable(c, codes, region):
    """The ice tiles TS's rules can give cell c, its neighbours outside `region` never changing."""
    x, y = c

    def masks(sides, fixed_bit):
        base, free = 0, []
        for (dx, dy), bit in sides:
            n = (x + dx, y + dy)
            if n in region:
                free.append(bit)
            elif fixed_bit(codes.get(n, ICE_OTHER)):
                base |= bit
        return {base | sum(b for k, b in enumerate(free) if combo >> k & 1) for combo in range(1 << len(free))}

    tiles = set(range(ICE_EDGE_TILE, ICE_TILES))
    if codes[c] < ICE_TILES:
        tiles |= {0, ICE_CRACKED_TILE} | {i + 1 for i in masks(ICE_FULL_SIDES, lambda k: k >= ICE_CRACKED_TILE) if i}
    edges = set()
    for i in masks(ICE_EDGE_SIDES, lambda k: not (k in (ICE_WATER, ICE_SHORE) or ICE_EDGE_TILE <= k < ICE_TILES)):
        t = ICE_EDGE_LUT[i]
        edges.add(ICE_TILES - 1 if t == -1 else ICE_CRACKED_TILE + (ICE_CRACKED_TILE - 1 if t == -2 else t))
    return (tiles - set(range(ICE_EDGE_TILE, ICE_TILES))) | edges


def live_ice_tiles(tsmap, tileset, layout, mapx, mapy, w, h, code, ground, encode, frames):
    """The TS cells TS's ice rules can redress (its ice, and water within two cells of it) and the frames of Ice 01's
    64 tiles each may take; a cell partly behind others shares frames cut to its shape with cells cut alike. Returns
    (frame sets as (asset, sizes), cells as (x, y, RA x, RA y, offset x, offset y, frame set, RA cells), cuts)."""
    hw, hh, lp, ox, oy, left, top, ra_px = layout
    codes, sets = ice_codes(tsmap, tileset)
    ice = {c for c, k in codes.items() if k < ICE_TILES}
    if not ice or "Ice 01" not in sets:
        return [], [], 0
    near = {(x + a, y + b) for x, y in ice for a in range(-2, 3) for b in range(-2, 3)}
    region = sorted(ice | {c for c in near if codes.get(c) == ICE_WATER}, key=lambda c: (c[0] + c[1], c[0]))
    region_set = set(region)
    over = {}
    for v in range(h):
        for u in range(w):
            over.setdefault(ground_ts_cell(layout, u, v), []).append((mapx + u, mapy + v))
    owner, index = ground
    order = list(tsmap.cells)
    depth = np.array([x + y for x, y in order] + [1 << 20], np.int32)
    recs = [tileset.record(sets["Ice 01"] + k, 0) for k in range(ICE_TILES)]
    classic = CLASSIC_CELL / ra_px
    raws, groups = {}, {}
    placed = []
    for x, y in region:
        lvl = tsmap.cells[x, y][2]
        if lvl not in raws:
            raws[lvl] = [frame_of(tileset, rec, tsmap.light(lvl), grown=False) for rec in recs]
            if any(r[0].size != raws[lvl][0][0].size or r[1:] != raws[lvl][0][1:] for r in raws[lvl]):
                sys.exit("Ice 01's tiles differ in size")
        raw, dx, dy = raws[lvl][0]
        gx, gy = (x - y) * hw + ox - hw - dx, (x + y) * hh - lvl * lp + oy - dy
        dia = np.asarray(raw)[..., 3] > 0
        here = owner[gy:gy + dia.shape[0], gx:gx + dia.shape[1]]
        mine = here == index[x, y]
        key = None
        if (dia & mine).any():
            if (dia & ~mine).any():
                # A cut's bleed reaches only cells behind it, never over the ground in front that hides it.
                behind = depth[np.where(here >= 0, here, len(order))] <= x + y
                grow_px = mine.copy()
                for _ in range(BLEED):
                    grow_px |= (np.roll(grow_px, 1, 0) | np.roll(grow_px, -1, 0) | np.roll(grow_px, 1, 1)
                                | np.roll(grow_px, -1, 1))
                keep = mine | (grow_px & behind)
                key = (lvl, keep.tobytes())
            else:
                key = (lvl, None)
            groups.setdefault(key, [None, set()])
            if key[1] is not None:
                groups[key][0] = keep
            groups[key][1] |= ice_reachable((x, y), codes, region_set) if key[1] is not None else set(
                range(ICE_TILES))
        placed.append((x, y, lvl, key))
    assets, keys, cuts = [], {}, 0
    for key, (keep, tiles) in groups.items():
        lvl = key[0]
        keys[key] = len(assets)
        asset = f"TSI{code}{lvl:02d}" if keep is None else f"TSJ{code}{cuts:03d}"
        cuts += keep is not None
        for k, (raw, dx, dy) in enumerate(raws[lvl]):
            if k not in tiles:
                img = Image.new("RGBA", (2 * FRAME_HALF_W, FRAME_ABOVE + FRAME_BELOW))
            elif keep is None:
                img = anchored(grow(raw), dx + hw, dy + hh + lvl * lp)
            else:
                a = np.asarray(grow(raw)).copy()
                a[~keep] = 0
                img = anchored(Image.fromarray(a, "RGBA"), dx + hw, dy + hh + lvl * lp)
            encode(asset, k, img)
        assets.append((asset, [frames[asset, k] for k in range(ICE_TILES)]))
    cells = []
    for x, y, lvl, key in placed:
        gx_, gy_ = (x - y) * hw + ox, (x + y) * hh + oy + hh
        u, v = (gx_ - left) / ra_px, (gy_ - top) / ra_px
        cu, cv = math.floor(u), math.floor(v)
        offx = round((u - cu) * CLASSIC_CELL)
        offy = round((v - cv) * CLASSIC_CELL + (FRAME_BELOW - FRAME_ABOVE) / 2 * classic)
        shown = key is not None and 0 <= mapx + cu < 256 and 0 <= mapy + cv < 256
        cells.append((x, y, mapx + cu if shown else 0, mapy + cv if shown else 0, offx, offy,
                      keys[key] if shown else 0xFFFF, over.get((x, y), [])))
    return assets, cells, cuts


def write_ice(path, tsmap, tileset, code, assets, cells):
    """Writes tf_ts_ice.bin: its scenario, every TS cell's ice code, Ice 01's frame sets and the cells TS's ice rules
    redress."""
    if not cells:
        if os.path.exists(path):
            os.remove(path)
        return
    codes, _sets = ice_codes(tsmap, tileset)
    tsw = max(x for x, _ in codes) + 2
    tsh = max(y for _, y in codes) + 2
    grid = bytearray([ICE_OTHER]) * (tsw * tsh)
    for (x, y), k in codes.items():
        grid[y * tsw + x] = k
    with open(path, "wb") as f:
        f.write(struct.pack("<4sHH8s", b"TSI1", tsw, tsh, f"TFTS{code}".encode()) + bytes(grid))
        f.write(struct.pack("<H", len(assets)))
        for asset, sizes in assets:
            f.write(struct.pack("<12s", asset.encode()) + b"".join(struct.pack("<HH", *s) for s in sizes))
        f.write(struct.pack("<H", len(cells)))
        for x, y, cu, cv, offx, offy, frame_set, over in cells:
            f.write(struct.pack("<HHBBhhHB", x, y, cu, cv, offx, offy, frame_set, len(over)))
            f.write(b"".join(struct.pack("<BB", gx, gy) for gx, gy in over))


def write_map_ini(tsmap, tileset, inst, layout, mapx, mapy, w, h, grid, raland, exits, tubes, src, path):
    """Copies the map's RA scenario onto its TS theatre, with its Tiberium, walls, start points, ice and tunnels moved to
    the RA cells over each TS cell's ground, as the height model places it, rather than over where TS draws it raised.
    Bridges are map objects: their breakable spans are left out."""
    hw, hh, lp, ox, oy, left, top, ra_px = layout
    game = tsmap.game
    names = inst.overlay_names()

    def ground_cell(x, y):
        return ground_ra_cell(layout, x, y)

    def clear(u, v):
        return 0 <= u < w and 0 <= v < h and raland[mapy + v, mapx + u] == 1 and exits[mapy + v, mapx + u] != 0

    secs = tdr.read_ini(src)
    overlay = bytearray(tdr.section_pack(secs, "OverlayPack"))
    tiberium_ids = set(pm.TIBERIUM_OVERLAY.values())
    wall_ids = set(game.walls.values())
    for i, kind in enumerate(overlay):
        if kind in tiberium_ids or kind in wall_ids:
            overlay[i] = pm.OVERLAY_NONE
    for (x, y), (kind, _data) in tsmap.overlays().items():
        wall = game.walls.get(names[kind]) if kind < len(names) else None
        u, v = ground_cell(x, y)
        if wall is not None and clear(u, v):
            overlay[(mapy + v) * grid + mapx + u] = wall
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
        if section == "TFTubes":
            if out and out[-1].strip() == "[TFTubes]":
                out += [f"{i}={a},{b},{n},{beyond}" for i, (a, b, n, beyond) in enumerate(tubes)]
            continue
        if section in ("TFCliffs", "TFCliffArt", "TFBridges", "TFBridgeArt", "TFBridgeHuts", "TFIceArt"):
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
          f"{sum(n for _c, n in ice)} ice cells, {len(tubes)} tunnels, starts {starts}")


# TS lands a step can never cross. Water is open: the RA land decides which units may enter it.
STEP_BLOCKED = ("rock", "tunnel")
RA_DIRS = ((0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1))  # FacingType N, NE, ... NW


def write_heights(tsmap, tileset, layout, mapx, mapy, w, h, grid, path, collapsed=None, cliff_piece=None,
                  cliff_of=None, objects=None):
    """Writes the map's TS heights for the probe DLL: its layout, each TS cell's level and ramp, and each RA cell's
    land and the RA directions a ground unit may step out of it by TS's own rule; then each destroyable cliff's
    collapsed levels, ramps, land and exits, and the RA cells whose hit collapses it. `objects` is (blocked TS cells,
    bridge decks, TS cells tunnels open, RA cells objects block, RA cells tunnels open). Returns the RA land and exits."""
    blocked, decks, ts_open, ra_rock, ra_open = objects or (set(), {}, set(), set(), set())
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
        for x, y in blocked:
            if 0 <= x < tsw and 0 <= y < tsh:
                land[y, x] = "rock"
        for (x, y), lift in decks.items():
            if 0 <= x < tsw and 0 <= y < tsh:
                level[y, x] += lift
                ramp[y, x] = 0
                land[y, x] = "clear"
        for x, y in ts_open:
            if 0 <= x < tsw and 0 <= y < tsh:
                land[y, x] = "clear"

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
        for cells_, open_ in ((ra_rock, False), (ra_open, True)):
            for u, v in cells_:
                gx, gy = mapx + u, mapy + v
                raland[gy, gx] = 1 if open_ else 3
                exits[gy, gx] = 0
                for d, (dx, dy) in enumerate(RA_DIRS):
                    nx, ny = gx + dx, gy + dy
                    if not (0 <= nx < grid and 0 <= ny < grid):
                        continue
                    if open_ and raland[ny, nx] == 1:
                        exits[gy, gx] |= 1 << d
                        exits[ny, nx] |= 1 << (d + 4) % 8
                    else:
                        exits[ny, nx] &= ~(1 << (d + 4) % 8) & 255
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
