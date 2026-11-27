#!/usr/bin/env python3
"""A Tiberian Sun map converted to a Red Alert map drawn with TS's own picture of it (docs/ts-theatres.md).

TS's isometric picture of the map (tiles, heights, cliff faces, lighting, painted props and bridges) is cut into
one tile per RA cell; each RA cell takes a stock template for its land type, read from the TS cells it shows.

usage: ts_map_picture.py "<map>" [--game ts|ra2] --preview DIR    writes the picture and a passability overlay
License: GPL v3.
"""
import argparse
import colorsys
import math
import os
import re
import struct
import sys
from collections import deque

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ts_map  # noqa: E402
import ts_map_to_ra  # noqa: E402

LOCAL_REACH = 3            # TS steps a link between neighbouring RA cells may take
SAMPLES = 9                # an RA cell's land is read from SAMPLES x SAMPLES points of the picture
BLOCKING_SHARE = 0.4       # a cell is rock when its centre, or this share of it, shows cliff, rock, a tunnel or a building
WATER_NEAR = 50            # a shore pixel within this RGB distance (summed) of the map's water colour is water
RA2_BUILDING_CELLS = 31    # cells an RA2 building occupies at most: MapClass::Place_Down copies 31
RA2_MUZZLES = 10           # muzzle-flash points RA2 reads for a garrison, one per occupant
LEPTON_PX = 30             # RA2's Pixel_To_Lepton: art.ini MuzzleFlash pixels to cells, 30 to a cell
EDGE_CELLS = 2             # cells past the map's right and bottom edges the tile patches draw
FACE_CLIFF, FACE_RAMP_SIDE = 1, 2  # a picture pixel's face kind: a ramp's wall side blocks by share, not at a centre
ANIM_PHASES = 32           # most phases of a live building's animations baked into its art
ANIM_RATE = 900            # an animation's art.ini Rate that advances one frame every game tick
GARRISONED_FRAME = 2       # an RA2 building's garrisoned picture (sandbags, boarded windows), before its rubble
# The lobby's player colours by house RemapColor: CNCRATEAMCOLORS.XML's MULTI1 to MULTI8 RadarMapColor.
HOUSE_COLOURS = ((247, 255, 0), (0, 176, 240), (193, 0, 4), (7, 140, 3), (235, 83, 0), (14, 49, 255), (78, 14, 255),
                 (254, 60, 214))
TEAM_HUE = (100, 137)      # hues the game repaints in house colour: CNCRATEAMCOLORS.XML's 104 to 133, padded
FACE_SMOOTH = 7            # a ramp's art is a wall's side where over half this square is the map's cliff colours

# A light source's reach is this share of its LightVisibility; its colour channel gains up to LIGHT_GAIN and the
# others dip by LIGHT_DIP at its centre, fading linearly to its reach (measured against TS's own screen).
LIGHT_REACH, LIGHT_GAIN, LIGHT_DIP = 0.47, 0.68, 0.13
# The tint spread of the lamp those were measured on (TS's INGRNLMP); a game with light_scale scales a lamp's glow by
# its own spread against it, as the engine adds tints linearly.
LIGHT_TINT_REF = 1.49

# TS's ice sets: in each, the first 16 tiles are whole ice and the 17th cracked (OpenTS isotype.hh).
ICE_SETS = ("Ice 01", "Ice 02", "Ice 03")
ICE_FULL_TILES, ICE_CRACKED = 16, 16
ICE_VARIANTS = 8
# A destroyable cliff tile covers CLIFF_W by CLIFF_H cells; each of its two slope pieces SLOPE_W wide.
CLIFF_W, CLIFF_H, SLOPE_W = 6, 4, 3

# Levels a high bridge's deck stands above its cells (OpenTS BRIDGE_CELL_HEIGHT); a cell is part of a bridge's
# picture when the bridge covers this share of it.
BRIDGE_LIFT = 4
BRIDGE_COVER = 0.002

# TS's facings as cell steps, 0 = N, clockwise (OpenTS facing.hh).
TS_FACINGS = ((0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1))

TEMPLATE_CLEAR, TEMPLATE_WATER, TEMPLATE_ROCK = 0xFFFF, 1, 97
TEMPLATE_NONE = 0xFFFF
OVERLAY_NONE = 0xFF
# Overlay numbers maps store (redalert/defines.h): each game's Tiberium, ore and gems.
TIBERIUM_OVERLAY = {"green": 28, "blue": 29, "ore": 36, "gems": 37}
OVERLAY_RA2WALL = 38
# A cell shows a painted wall when the wall covers this share of it; it takes art for at most WALL_GROUPS walls.
WALL_COVER, WALL_GROUPS = 0.02, 2
TIB_HUE = {"green": 85, "blue": 164}   # TS [Colors] NeonGreen, NeonBlue

# Overlays drawn into the picture, and what their cells become. RA2's walls are painted and block.
OPEN_OVERLAYS = re.compile(r"^(LOBRDG|LOBRDB|BRIDGE|RAILBRDG|TRACKS|VEINS)")
BLOCKING_OVERLAYS = re.compile(r"^(TROCK|SROCK|GASAND|VEINHOLE|NAFNCE|GAFNCE|FENCE|CRAT|CAFNC|CAKRMW|GAFWLL|LUNRK|"
                               r"BARB|WOOD|CYCL|GAWALL|NAWALL)")
FLAT_OVERLAYS = re.compile(r"^(TRACKS|VEINS|LOBRDG|LOBRDB)")
LOW_BRIDGES = re.compile(r"^(LOBRDG|LOBRDB)")
HIGH_BRIDGES = re.compile(r"^(BRIDGE|RAILBRDG)")


class Art:
    """A game's SHP art and palettes for one theatre, read from the installed game."""

    def __init__(self, install, theatre):
        self.install, self.theatre = install, theatre
        self.game = install.game
        self.spec = self.game.theatres[theatre]
        self.rules = ts_map.parse_ini(install.member("LOCAL.MIX", self.game.rules).decode("latin-1"))
        self.art = ts_map.parse_ini(install.member("LOCAL.MIX", self.game.art).decode("latin-1"))
        self.iso = self._pal(self.spec.iso_pal)
        self.unit = self._pal(self.spec.unit_pal)
        self._cache = {}

    def _pal(self, name):
        data = self.install.member("CACHE.MIX", name)
        return np.array([[min(255, c * 4) for c in data[i * 3:i * 3 + 3]] for i in range(256)], np.uint8)

    def game_palette(self):
        """The theatre's game palette, which RA2 draws its ore and gems in."""
        if "game" not in self._cache:
            self._cache["game"] = self._pal(self.spec.game_pal)
        return self._cache["game"]

    def grey_remap(self):
        """The unit palette with its remap range in the neutral houses' grey."""
        pal = self.unit.copy()
        for i in range(16):
            pal[16 + i] = (self.unit[16 + i][0],) * 3
        return pal

    def spawns_ore(self, name):
        """True for an ore mine or Tiberium tree: the picture paints it, so the cells its art covers take no ore."""
        return (self.rules.get(name) or {}).get("SpawnsTiberium", "").lower() in ("yes", "true")

    def muzzles(self, type_name):
        """A building's art.ini MuzzleFlash0.. points: RA2's pixel offsets on the ground from its base cell."""
        art = self.art.get(self.image(type_name)) or self.art.get(type_name) or {}
        out = []
        for k in range(RA2_MUZZLES):
            value = art.get(f"MuzzleFlash{k}")
            if not value:
                break
            out.append(tuple(int(t) for t in value.split(",")[:2]))
        return out

    def house_palette(self, colour):
        """The unit palette with its remap range in `colour`, shaded by the range's own brightness."""
        pal = self.unit.copy()
        for i in range(16):
            pal[16 + i] = [round(c * int(self.unit[16 + i][0]) / 255) for c in colour]
        return pal

    def tiberium_palette(self, colour):
        pal = self.unit.copy()
        for i in range(16):
            r, g, b = colorsys.hsv_to_rgb(TIB_HUE[colour] / 255, 1.0, self.unit[16 + i][0] / 255)
            pal[16 + i] = (int(r * 255), int(g * 255), int(b * 255))
        return pal

    def structure_palette(self, type_name):
        """The palette the game draws a building in: the terrain palette when its art says TerrainPalette, otherwise
        the unit palette with its remap range in the neutral houses' grey (RA2 remaps a live building, else unless
        Remapable=no)."""
        art = self.art.get(self.image(type_name)) or self.art.get(type_name) or {}
        if art.get("TerrainPalette", "").lower() in ("yes", "true"):
            return self.iso
        if self.is_live(type_name):
            return self.grey_remap()
        remap = art.get("Remapable", "yes" if self.game.remap_default else "no")
        return self.grey_remap() if remap.lower() in ("yes", "true") else self.unit

    def palette_for(self, type_name):
        """The palette the game draws an object in: Tiberium trees and crystals in their Tiberium's ramp, veins in the
        unit palette, walls in the unit palette remapped (to the neutral grey), everything else in the terrain palette."""
        if self.is_wall(type_name):
            return self.grey_remap()
        if type_name.startswith("TIBTRE"):
            return self.tiberium_palette("green")
        if type_name.startswith("BIGBLUE"):
            return self.tiberium_palette("blue")
        if type_name.startswith("VEIN"):
            return self.unit
        return self.iso

    def is_wall(self, type_name):
        return (self.rules.get(type_name) or {}).get("Wall", "").lower() in ("yes", "true")

    def is_live(self, type_name):
        """True for a neutral building the DLL makes a building of, drawn by its own art."""
        rule = self.rules.get(type_name) or {}
        return any(rule.get(k, "").lower() in ("yes", "true") for k in (self.game.live_buildings or ()))

    def image(self, type_name):
        """The art section name of a TS object type."""
        return (self.rules.get(type_name) or {}).get("Image", type_name)

    def foundation(self, type_name):
        f = (self.art.get(self.image(type_name)) or {}).get("Foundation", "1x1")
        w, h = f.lower().split("x")
        return int(w), int(h)

    def shp(self, type_name):
        """(canvas w, h, frames) of an object's SHP, frames as (x, y, w, h, index bytes); None if absent."""
        image = self.image(type_name)
        if image in self._cache:
            return self._cache[image]
        section = self.art.get(image) or {}
        names = [f"{image}.{self.spec.ext}", f"{image}.shp"]
        if section.get("NewTheater", "").lower() in ("yes", "true") and len(image) > 1:
            names.insert(0, f"{image[0]}{self.spec.letter}{image[2:]}.shp")
            if self.game.generic_letter:
                names.insert(1, f"{image[0]}{self.game.generic_letter}{image[2:]}.shp")
        data = None
        for name in names:
            for mix in self.spec.object_mixes:
                try:
                    data = self.install.member(mix, name.lower())
                except TypeError:
                    data = None
                if data:
                    break
            if data:
                break
        self._cache[image] = _decode_shp(data) if data else None
        return self._cache[image]


def _ini_float(value, default):
    """An INI number, read as TS reads it; TS's own rules write some decimals with a comma."""
    try:
        return float(str(value).replace(",", "."))
    except (TypeError, ValueError):
        return default


def _decode_shp(d):
    _zero, cw, ch, count = struct.unpack_from("<HHHH", d, 0)
    frames = []
    for f in range(count):
        x, y, w, h = struct.unpack_from("<HHHH", d, 8 + f * 24)
        flags, = struct.unpack_from("<I", d, 8 + f * 24 + 8)
        off, = struct.unpack_from("<I", d, 8 + f * 24 + 20)
        pix = bytearray(w * h)
        if off and w and h:
            if flags & 2:
                p = off
                for row in range(h):
                    n, = struct.unpack_from("<H", d, p)
                    q, end, col = p + 2, p + n, 0
                    while q < end:
                        b = d[q]
                        q += 1
                        if b == 0:
                            col += d[q]
                            q += 1
                        else:
                            pix[row * w + col] = b
                            col += 1
                    p = end
            else:
                pix[:] = d[off:off + w * h]
        frames.append((x, y, w, h, bytes(pix)))
    return cw, ch, frames


def _rgba(frame, canvas, pal, cx, cy):
    """(left, top, RGBA array) of an SHP frame whose canvas is centred on (cx, cy)."""
    cw, ch = canvas
    x, y, w, h, pix = frame
    img = np.zeros((max(h, 1), max(w, 1), 4), np.uint8)
    if w and h:
        idx = np.frombuffer(pix, np.uint8).reshape(h, w)
        m = idx > 0
        img[m, :3] = pal[idx[m]]
        img[m, 3] = 255
    return int(cx - cw // 2 + x), int(cy - ch // 2 + y), img


def _building_anims(art, type_name):
    """Each looping animation on a building (ActiveAnim to ActiveAnimFour, from art.ini): ((SHP, frames) whole,
    (SHP, frames) damaged, game ticks a frame)."""
    section = art.art.get(art.image(type_name)) or {}
    anims = []
    for key in ("ActiveAnim", "ActiveAnimTwo", "ActiveAnimThree", "ActiveAnimFour"):
        loops = []
        for name in (section.get(key), section.get(key + "Damaged") or section.get(key)):
            anim = art.art.get(name) or {} if name else None
            shp = art.shp(anim.get("Image", name)) if anim is not None else None
            if not shp or not shp[2]:
                break
            start = int(anim.get("LoopStart", anim.get("Start", 0)))
            end = min(int(anim.get("LoopEnd", len(shp[2]))), len(shp[2]))
            loops.append((shp, list(range(start, max(start + 1, end)))))
        if len(loops) == 2:
            rate = int((art.art.get(section[key]) or {}).get("Rate", ANIM_RATE) or ANIM_RATE)
            anims.append((loops[0], loops[1], max(1, round(ANIM_RATE / max(1, rate)))))
    return anims


def _off_team_hue(pal):
    """`pal` with every colour in the hue band the game repaints in house colour moved just outside it, so a baked
    colour draws as baked."""
    out = pal.copy()
    for i in range(256):
        r, g, b = (int(c) for c in pal[i])
        h, sat, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        if sat > 0 and TEAM_HUE[0] <= h * 360 <= TEAM_HUE[1]:
            hue = TEAM_HUE[0] - 1 if h * 360 < 118 else TEAM_HUE[1] + 1
            out[i] = [round(c * 255) for c in colorsys.hsv_to_rgb(hue / 360, sat, v)]
    return out


def building_timing(art, type_name):
    """(phases, game ticks a phase) a live building's art is baked in: its longest ActiveAnim loop's, at most
    ANIM_PHASES."""
    anims = _building_anims(art, type_name)
    lead = max(anims, key=lambda a: len(a[0][1]), default=None)
    return (min(ANIM_PHASES, len(lead[0][1])) if lead else 1), (lead[2] if lead else 1)


def bake_building(art, type_name, shade, cx, cy):
    """A live building's phases in palette shade, its canvas centred on (cx, cy): the whole picture's, then the
    damaged picture's, each (left, top, RGBA array)."""
    shp = art.shp(type_name)
    canvas, frames = shp[:2], shp[2]
    half = len(frames) // 2
    anims = _building_anims(art, type_name)
    phases, ticks = building_timing(art, type_name)
    states = [_rgba(f, canvas, shade, cx, cy) for f in frames[:max(1, half)][:2]]
    states = (states + states)[:2]
    out = []
    for damaged, state in enumerate(states):
        for k in range(phases):
            layers = [state]
            for whole, broken, rate in anims:
                anim, loop = broken if damaged else whole
                frame = anim[2][loop[k * ticks // rate % len(loop)]]
                if frame[2] and frame[3]:
                    layers.append(_rgba(frame, anim[:2], shade, cx, cy))
            out.append(_stack(layers))
    return out


def sheets(body):
    """A building's frames on one canvas each, the box all of them cover, widened right and down to whole 4 pixel
    blocks so the compressed sprite pack can hold them: ((left, top, width, height), images)."""
    bx, by = min(b[0] for b in body), min(b[1] for b in body)
    bw = -(-(max(b[0] + b[2].shape[1] for b in body) - bx) // 4) * 4
    bh = -(-(max(b[1] + b[2].shape[0] for b in body) - by) // 4) * 4
    out = []
    for fx, fy, frame in body:
        sheet = Image.new("RGBA", (bw, bh))
        sheet.paste(Image.fromarray(frame, "RGBA"), (fx - bx, fy - by))
        out.append(sheet)
    return (bx, by, bw, bh), out


def owner_palette(art):
    """The unit palette for art the launcher recolours by owner: the remap range in pure green at each shade's
    brightness, every other colour moved off the green the launcher repaints."""
    pal = _off_team_hue(art.unit)
    pal[16:32] = art.house_palette((0, 255, 0))[16:32]
    return pal


def object_art_name(type_name, theatre):
    """The object-tileset art of a capturable RA2 building in an RA2 theatre: TFT, its type and the theatre's first
    letter (ts_official_maps.ra2_extras)."""
    return f"TFT{type_name}{theatre[0]}"[:15]


def _stack(layers):
    """(left, top, RGBA array) of (left, top, RGBA array) layers drawn in order on one canvas."""
    left, top = min(l[0] for l in layers), min(l[1] for l in layers)
    right = max(l[0] + l[2].shape[1] for l in layers)
    bottom = max(l[1] + l[2].shape[0] for l in layers)
    canvas = Image.new("RGBA", (right - left, bottom - top))
    for x, y, img in layers:
        canvas.alpha_composite(Image.fromarray(img, "RGBA"), (x - left, y - top))
    return left, top, np.asarray(canvas)


def _face_colours(tileset, cells):
    """The palette indices the map's cliff faces use more than its open ground does, as a boolean table."""
    face, ground = np.zeros(256), np.zeros(256)
    for tile, sub, _lvl in set(cells.values()):
        rec = tileset.record(tile, sub)
        if rec["extra"] and rec["ramp"] == 0:
            face += np.bincount(np.frombuffer(rec["extra"][4], np.uint8), minlength=256)
        if rec["land"] in ("clear", "road", "rough"):
            ground += np.bincount(np.frombuffer(rec["pixels"], np.uint8), minlength=256)
    face[0] = ground[0] = 0
    if not face.sum() or not ground.sum():
        return np.zeros(256, bool)
    return face / face.sum() > ground / ground.sum()


def _ramp_face(idx, colours):
    """The pixels of a ramp's extra art that show a wall's side: over half the square around them is cliff colours,
    so a thin strip of ground with dark cracks stays ground."""
    opaque = idx > 0
    n, k = FACE_SMOOTH, FACE_SMOOTH // 2
    c = np.pad(np.cumsum(np.cumsum(np.pad((colours[idx] & opaque).astype(np.int32), k), 0), 1), ((1, 0), (1, 0)))
    return opaque & ((c[n:, n:] - c[:-n, n:] - c[n:, :-n] + c[:-n, :-n]) * 2 > n * n)


def _blit(pic, frame, canvas, pal, cx, cy, shadow=False, owner=None, owner_id=-1):
    """Draws an SHP frame whose canvas is centred on (cx, cy)."""
    cw, ch = canvas
    x, y, w, h, pix = frame
    if not w or not h:
        return
    idx = np.frombuffer(pix, np.uint8).reshape(h, w)
    x0, y0 = int(cx - cw // 2 + x), int(cy - ch // 2 + y)
    H, W = pic.shape[:2]
    ys, xs = slice(max(0, y0), min(H, y0 + h)), slice(max(0, x0), min(W, x0 + w))
    sub = idx[ys.start - y0:ys.stop - y0, xs.start - x0:xs.stop - x0]
    m = sub > 0
    if shadow:
        region = pic[ys, xs]
        region[m] = (region[m] * 0.55).astype(np.uint8)
        return
    pic[ys, xs][m] = pal[sub[m]]
    if owner is not None:
        owner[ys, xs][m] = owner_id


class Converted:
    """A converted map: picture, land per RA cell, bounds and the RA map packs."""


def convert(tsmap, tileset, art, overlay_names, grid=128):
    game = tsmap.game
    half_w, half_h, level_px = game.half_w, game.half_h, game.level_px
    cells = tsmap.cells
    order = list(cells)
    index = {c: i for i, c in enumerate(order)}
    xs = [(x - y) * half_w for x, y in cells]
    ys = [(x + y) * half_h - lvl * level_px for (x, y), (_t, _s, lvl) in cells.items()]
    ox, oy = -min(xs) + 4 * half_w, -min(ys) + 10 * level_px
    width, height = max(xs) + ox + 4 * half_w, max(ys) + oy + 8 * half_h
    pic = np.zeros((height, width, 3), np.uint8)
    owner = np.full((height, width), -1, np.int32)
    face = np.zeros((height, width), np.uint8)  # FACE_CLIFF, or FACE_RAMP_SIDE for a ramp's wall side
    depth = np.full((height, width), 1 << 30, np.int32)

    def centre(x, y):
        lvl = cells.get((x, y), (0, 0, 0))[2]
        return (x - y) * half_w + ox, (x + y) * half_h - lvl * level_px + oy + half_h

    # Light sources tint the ground around them, as measured against TS's own screen (docs/ts-theatres.md).
    glow = {}
    for _owner, name, x, y in tsmap.objects("Structures"):
        rule = art.rules.get(name) or {}
        reach = int(rule.get("LightVisibility", 0) or 0) * LIGHT_REACH
        if reach <= 0:
            continue
        tint = [_ini_float(rule.get(k), 1.0) for k in ("LightRedTint", "LightGreenTint", "LightBlueTint")]
        bright = _ini_float(rule.get("LightIntensity"), 0.0)
        spread = max(tint) - min(tint)
        if game.light_scale:
            weight = [(t - min(tint)) / LIGHT_TINT_REF for t in tint]
            strength = max(weight)
        else:
            weight = [(t - min(tint)) / spread if spread > 0.1 else 0.0 for t in tint]
            strength = 1.0
        fw, fh = art.foundation(name)
        lx, ly = x * 256 + fw * 128, y * 256 + fh * 128
        r = int(reach) // 256 + 1
        for cy in range(y - r, y + fh + r):
            for cx in range(x - r, x + fw + r):
                f = 1 - math.hypot(cx * 256 + 128 - lx, cy * 256 + 128 - ly) / reach
                if f > 0 and (cx, cy) in cells:
                    old = glow.get((cx, cy), (0.0, 0.0, 0.0))
                    glow[cx, cy] = tuple(o + f * (bright + LIGHT_GAIN * w - LIGHT_DIP * (strength - w))
                                         for o, w in zip(old, weight))

    def lit(pal, x, y, tinted=True):
        """`pal` lit as cell (x, y): ground and tile animations take the light sources' tint, objects don't."""
        light = tsmap.light(cells.get((x, y), (0, 0, 0))[2])
        if tinted:
            light = [c * (1 + g) for c, g in zip(light, glow.get((x, y), (0.0, 0.0, 0.0)))]
        return (pal * np.array(light)).clip(0, 255).astype(np.uint8)

    # Ground, back to front, depth-tested as TS does: a pixel draws where it is no farther than what is there.
    # `swap` maps a cell to a tile index past fixup() to draw instead (ice cracked or broken), or None.
    cache = {}
    cliff_colours = _face_colours(tileset, cells)

    def ground(pic, depth, owner, face, swap=None):
        for (x, y) in sorted(cells, key=lambda c: (c[0] + c[1], c[0])):
            tile, sub, lvl = cells[x, y]
            swapped = swap(x, y) if swap else None
            if swapped is not None:
                tile, sub, lvl = ("fixed", swapped[0]), swapped[1], swapped[2]
            glow_here = tuple(round(v, 2) for v in glow.get((x, y), (0.0, 0.0, 0.0)))
            key = (tile, sub, lvl, glow_here)
            if key not in cache:
                rec = tileset.record_fixed(tile[1], sub) if isinstance(tile, tuple) else tileset.record(tile, sub)
                light = tuple(c * (1 + g) for c, g in zip(tsmap.light(lvl), glow_here))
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
                    ez = np.zeros((eh, ew), np.int32)
                    if rec["extra_z"]:
                        ez[:] = np.frombuffer(rec["extra_z"], np.uint8).reshape(eh, ew)
                    idx = np.frombuffer(data, np.uint8).reshape(eh, ew)
                    is_face = (_ramp_face(idx, cliff_colours) * FACE_RAMP_SIDE if rec["ramp"]
                               else np.full((eh, ew), FACE_CLIFF, np.uint8))
                    extra = (ex - rec["x"], ey - rec["y"], img, is_face, ez)
                cache[key] = (dia, tileset.diamond_z(rec), extra)
            dia, dz, extra = cache[key]
            px, py = (x - y) * half_w + ox - half_w, (x + y) * half_h - lvl * level_px + oy
            base = -(x + y) * half_h
            h, w = dz.shape
            pz = base + dz
            mask = (dia[..., 3] > 0) & (depth[py:py + h, px:px + w] >= pz)
            pic[py:py + h, px:px + w][mask] = dia[..., :3][mask]
            owner[py:py + h, px:px + w][mask] = index[x, y]
            face[py:py + h, px:px + w][mask] = False
            depth[py:py + h, px:px + w][mask] = pz[mask]
            if extra:
                dx, dy, img, is_face, ez = extra
                eh, ew = ez.shape
                y0, x0 = py + dy, px + dx
                pz = base + ez
                m = (img[..., 3] > 0) & (depth[y0:y0 + eh, x0:x0 + ew] >= pz)
                pic[y0:y0 + eh, x0:x0 + ew][m] = img[..., :3][m]
                owner[y0:y0 + eh, x0:x0 + ew][m] = index[x, y]
                face[y0:y0 + eh, x0:x0 + ew][m] = is_face[m]
                depth[y0:y0 + eh, x0:x0 + ew][m] = pz[m]

    ground(pic, depth, owner, face)

    # Ice: the ground again with every ice cell cracked, then broken, for the art of ice the DLL cracks and breaks.
    ice_first = [n for n, (name, _f) in enumerate(tileset.tiles)
                 if name in ICE_SETS and (n == 0 or tileset.tiles[n - 1][0] != name)]
    ice_cells = {}
    for c, (tile, _sub, _lvl) in cells.items():
        fixed = tileset.fixup(tile)
        for first in ice_first:
            if first <= fixed < first + ICE_FULL_TILES:
                ice_cells[c] = first
    ice_pics = []
    if ice_cells:
        ice_pics.append(np.zeros_like(pic))
        ground(ice_pics[0], np.full_like(depth, 1 << 30), np.full_like(owner, -1), np.zeros_like(face),
               lambda x, y: (ice_cells[x, y] + ICE_CRACKED, 0, cells[x, y][2]) if (x, y) in ice_cells else None)

    # Destroyable cliffs: the ground again with every one collapsed as TS collapses it (MapClass::Collapse_Cliff):
    # the cliff's heights come off its footprint and two slope pieces make a ramp.
    cliff_first = next((n for n, (name, _f) in enumerate(tileset.tiles) if name == "Destroyable Cliffs"), None)
    slope_first = next((n for n, (name, _f) in enumerate(tileset.tiles) if name == "Slope Set Pieces"), None)
    collapsed, cliff_piece = {}, {}
    if cliff_first is not None and slope_first is not None:
        for (x, y), (tile, sub, lvl) in cells.items():
            if tileset.fixup(tile) != cliff_first:
                continue
            point = (x - sub % CLIFF_W, y - sub // CLIFF_W)
            if point in cliff_piece.values() and (x, y) in cliff_piece:
                continue
            for s_ in range(CLIFF_W * CLIFF_H):
                c = (point[0] + s_ % CLIFF_W, point[1] + s_ // CLIFF_W)
                rec = tileset.records(cliff_first)[s_] if s_ < len(tileset.records(cliff_first)) else None
                if rec and c in cells:
                    cliff_piece[c] = point
                    collapsed[c] = (0, 0, cells[c][2] - rec["height"])
            base = min(collapsed[c][2] for c, p_ in cliff_piece.items() if p_ == point)
            for k, dx in ((0, 0), (1, SLOPE_W)):
                recs = tileset.records(slope_first + k)
                for j, rec in enumerate(recs):
                    c = (point[0] + dx + j % SLOPE_W, point[1] + j // SLOPE_W)
                    if rec and c in cells:
                        cliff_piece[c] = point
                        collapsed[c] = (slope_first + k, j, base + rec["height"])
    cliff_pic = None
    if collapsed:
        before, after = np.zeros_like(pic), np.zeros_like(pic)
        for target, swap in ((before, None), (after, lambda x, y: collapsed.get((x, y)))):
            ground(target, np.full_like(depth, 1 << 30), np.full_like(owner, -1), np.zeros_like(face), swap)
        changed = (before != after).any(axis=2)
        cliff_pic = pic.copy()
        cliff_pic[changed] = after[changed]

    # Tile animations (tunnel roofs, waterfalls), first frame, centred on their cell plus the theatre's offset.
    for (x, y) in sorted(cells, key=lambda c: (c[0] + c[1], c[0])):
        tile, sub, lvl = cells[x, y]
        anim = tileset.anims.get(tileset.fixup(tile))
        if not anim or anim[3] != sub:
            continue
        shp = art.shp(anim[0])
        if shp and shp[2]:
            cx, cy = centre(x, y)
            _blit(pic, shp[2][0], shp[:2], lit(art.iso, x, y), cx + anim[1], cy + anim[2])

    # Overlays: Tiberium and walls become RA overlays; the rest is painted, flat ones first.
    open_cells, blocked_cells, decks = set(), set(), {}
    tiberium, walls, flat, standing = {}, {}, [], []
    painted_walls = {}  # (x, y) -> index, for the walls the DLL breaks
    for (x, y), (kind, data) in tsmap.overlays().items():
        name = overlay_names[kind] if kind < len(overlay_names) else ""
        colour = game.tiberium(name)
        if colour:
            tiberium[x, y] = colour
        elif name in game.walls:
            walls[x, y] = game.walls[name]
        else:
            if game.destroyable_walls and art.is_wall(name):
                painted_walls[x, y] = len(painted_walls)
                standing.append((x, y, name, data))
                continue
            if OPEN_OVERLAYS.match(name):
                open_cells.add((x, y))
                if HIGH_BRIDGES.match(name) or LOW_BRIDGES.match(name):
                    decks[x, y] = BRIDGE_LIFT if HIGH_BRIDGES.match(name) else 0
            elif BLOCKING_OVERLAYS.match(name):
                blocked_cells.add((x, y))
            (flat if FLAT_OVERLAYS.match(name) else standing).append((x, y, name, data))
    bridges = []  # drawn last, so the picture without them is kept for bridges that fall
    for x, y, name, data in sorted(flat, key=lambda o: (o[0] + o[1], o[0])):
        shp = art.shp(name)
        if shp and shp[2]:
            cx, cy = centre(x, y)
            draw = (shp[2][min(data, len(shp[2]) - 1)], shp[:2], lit(art.palette_for(name), x, y), cx, cy)
            if LOW_BRIDGES.match(name):
                bridges.append(((x, y), draw))
            else:
                _blit(pic, *draw)

    # Standing objects: bridges, rocks, trees and neutral buildings, back to front, shadows first, lit as their cell.
    # A building's or mine's pixels are marked: units or ore drawn behind it would draw over the painting. Breakable walls label
    # their pixels, and the picture is drawn again without them for the art of a wall that falls.
    building = np.zeros(pic.shape[:2], bool)
    live = []  # (x, y, foundation w, h, [(left, top, RGBA)] phases whole then damaged, name, phases, ticks a phase)
    wall_label = np.full(pic.shape[:2], -1, np.int32) if painted_walls else None
    before_standing = pic.copy() if painted_walls else None
    objects = [(x + y, x, "overlay", name, data) for x, y, name, data in standing]
    for (x, y), name in tsmap.terrain().items():
        objects.append((x + y, x, "terrain", name, (x, y)))
        blocked_cells.add((x, y))
    for owner_name, name, x, y in tsmap.objects("Structures"):
        if owner_name.lower() not in ("neutral", "special", "civilian"):
            continue
        if (art.rules.get(name) or {}).get("InvisibleInGame", "").lower() in ("yes", "true"):
            continue
        fw, fh = art.foundation(name)
        objects.append((x + y + fw + fh - 2, x, "structure", name, (x, y)))
        for a in range(fw):
            for b in range(fh):
                blocked_cells.add((x + a, y + b))
    def draw_standing(target, with_walls):
        """Draws the standing objects on target; bridges go to the bridges list on the first pass."""
        for _depth, _x, what, name, data in sorted(objects, key=lambda o: (o[0], o[1])):
            shp = art.shp(name)
            if not shp or not shp[2]:
                continue
            canvas, frames = shp[:2], shp[2]
            if what == "overlay":
                x, y = _x, _depth - _x
                wall = painted_walls.get((x, y)) if painted_walls and name else None
                if wall is not None and not with_walls:
                    continue
                cx, cy = centre(x, y)
                draw = (frames[min(data, len(frames) - 1)], canvas, lit(art.palette_for(name), x, y, False), cx, cy)
                if HIGH_BRIDGES.match(name):
                    if with_walls:
                        bridges.append(((x, y), draw[:4] + (cy - half_h - 1,)))
                elif wall is not None:
                    _blit(target, *draw, owner=wall_label, owner_id=wall)
                else:
                    _blit(target, *draw)
                continue
            x, y = data
            cx, cy = centre(x, y)
            if what != "terrain":
                cy -= half_h
            half = len(frames) // 2
            if half and len(frames) % 2 == 0:
                _blit(target, frames[half], canvas, art.iso, cx, cy, shadow=True)
            pal = art.palette_for(name) if what == "terrain" else art.structure_palette(name)
            if what == "structure" and art.is_live(name):
                if with_walls:
                    phases, ticks = building_timing(art, name)

                    def owned(colour):
                        return _off_team_hue(lit(art.house_palette(colour), x, y, False))

                    body = bake_building(art, name, _off_team_hue(lit(pal, x, y, False)), cx, cy)
                    rule = art.rules.get(name) or {}
                    occupiable = rule.get("CanBeOccupied", "").lower() in ("yes", "true")
                    held = 0
                    if occupiable and half >= GARRISONED_FRAME + 2:
                        for colour in HOUSE_COLOURS:
                            body.append(_rgba(frames[GARRISONED_FRAME], canvas, owned(colour), cx, cy))
                            held += 1
                    capturable = rule.get("Capturable", "").lower() in ("yes", "true")
                    object_art = object_art_name(name, tsmap.theatre) if capturable else None
                    for bx, by, img in body[:1]:
                        building[by:by + img.shape[0], bx:bx + img.shape[1]] |= img[..., 3] > 0
                    fw, fh = art.foundation(name)
                    live.append((x, y, fw, fh, body, name, phases, ticks, art.muzzles(name), held, object_art))
                continue
            covers = what == "structure" or art.spawns_ore(name)
            _blit(target, frames[0], canvas, lit(pal, x, y, False), cx, cy,
                  owner=building if covers and with_walls else None, owner_id=True)

    draw_standing(pic, True)
    no_walls = None
    if painted_walls:
        no_walls = before_standing
        draw_standing(no_walls, False)

    # Each bridge (decks joined cell to cell) is drawn in turn and labels the pixels it covers.
    bridge_of = {}
    for start in decks:
        if start in bridge_of:
            continue
        bridge_of[start] = len(set(bridge_of.values()))
        queue = deque([start])
        while queue:
            x, y = queue.popleft()
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (x + dx, y + dy)
                    if n in decks and n not in bridge_of:
                        bridge_of[n] = bridge_of[start]
                        queue.append(n)
    bare = pic.copy()
    bridge_pixels = np.full(pic.shape[:2], -1, np.int32)
    for cell, draw in bridges:
        before = pic.copy()
        _blit(pic, *draw)
        bridge_pixels[(pic != before).any(axis=2)] = bridge_of.get(cell, -1)
        if no_walls is not None:
            _blit(no_walls, *draw)
    huts = [(x, y) for _owner, name, x, y in tsmap.objects("Structures") if name == "CABHUT"]

    cliffs = (cliff_pic, changed, collapsed, cliff_piece) if collapsed else None
    breakable = (painted_walls, wall_label, no_walls) if painted_walls else None
    return _grid(tsmap, tileset, pic, bare, bridge_pixels, bridge_of, ice_cells, ice_pics, cliffs, owner, face, building,
                 order, (ox, oy), open_cells, blocked_cells, decks, huts, tiberium, walls, grid, breakable, live, art.rules)


def local_rect(tsmap, origin):
    """The picture rectangle the game shows for the map's LocalSize."""
    half_w, half_h = tsmap.game.half_w, tsmap.game.half_h
    lx, ly, lw, lh = tsmap.local
    dx0 = min(x - y for x, y in tsmap.cells)
    dy0 = min(x + y for x, y in tsmap.cells)
    ox, oy = origin
    return ((dx0 + 2 * lx) * half_w + ox, (dy0 + 2 * ly) * half_h + oy,
            (dx0 + 2 * (lx + lw)) * half_w + ox, (dy0 + 2 * (ly + lh)) * half_h + oy + 2 * half_h)


def ra_size(tsmap):
    """(width, height) in RA cells of a map's picture."""
    g = tsmap.game
    lx, ly, lw, lh = tsmap.local
    return math.floor(2 * lw * g.half_w / g.ra_cell_px), math.floor((2 * lh * g.half_h + 2 * g.half_h) / g.ra_cell_px)


def _grid(tsmap, tileset, pic, bare, bridge_pixels, bridge_of, ice_cells, ice_pics, cliffs, owner, face, building, order,
          origin, open_cells, blocked_cells, decks, huts, tiberium, walls, grid, breakable=None, live=(), art_rules=None):
    game = tsmap.game
    half_w, half_h, level_px, ra_px = game.half_w, game.half_h, game.level_px, game.ra_cell_px
    left, top, right, bottom = local_rect(tsmap, origin)
    w, h = math.floor((right - left) / ra_px), math.floor((bottom - top) / ra_px)
    info_cache = {}

    def info(i):
        if i not in info_cache:
            c = order[i]
            t, s, lvl = tsmap.cells[c]
            r = tileset.record(t, s)
            land = r["land"]
            if c in open_cells:
                land = "road"
            elif c in blocked_cells:
                land = "rock"
            info_cache[i] = (land, lvl, r["ramp"])
        return info_cache[i]

    def sample(u, v, fx, fy):
        px, py = int(left + (u + fx) * ra_px), int(top + (v + fy) * ra_px)
        if not (0 <= py < owner.shape[0] and 0 <= px < owner.shape[1]):
            return -1, False, False
        return owner[py, px], face[py, px], building[py, px]

    water_owners = [i for i in np.unique(owner) if i >= 0 and info(i)[0] == "water"]
    water_mask = np.isin(owner, water_owners) & ~building
    water_rgb = np.median(pic[water_mask], axis=0) if water_mask.any() else None

    def shows_water(u, v, fx, fy):
        """Whether the picture at a point is the map's water colour: a shore tile's water half."""
        if water_rgb is None:
            return False
        rgb = pic[int(top + (v + fy) * ra_px), int(left + (u + fx) * ra_px)].astype(np.float32)
        return float(np.abs(rgb - water_rgb).sum()) <= WATER_NEAR

    blocking = ("face", "rock", "tunnel", "void", "building")
    land = [[None] * w for _ in range(h)]
    centre = [[-1] * w for _ in range(h)]
    for v in range(h):
        for u in range(w):
            kinds = []
            for fx, fy in [(0.5, 0.5)] + [((a + 0.5) / SAMPLES, (b + 0.5) / SAMPLES)
                                          for b in range(SAMPLES) for a in range(SAMPLES)]:
                i, f, b = sample(u, v, fx, fy)
                if i < 0:
                    kinds.append("void")
                elif b:
                    kinds.append("building")
                elif f and order[i] not in open_cells:
                    kinds.append("face" if f == FACE_CLIFF else "side")
                elif info(i)[0] == "beach" and shows_water(u, v, fx, fy):
                    kinds.append("water")
                else:
                    kinds.append(info(i)[0])
            centre[v][u] = sample(u, v, 0.5, 0.5)[0]
            share = len(kinds) - 1
            if kinds[1:].count("water") * 2 >= share:
                land[v][u] = "water"
            elif kinds[0] in blocking or sum(k in blocking or k == "side" for k in kinds[1:]) >= BLOCKING_SHARE * share:
                land[v][u] = "rock"
            else:
                land[v][u] = "clear"

    pos = {c: i for i, c in enumerate(order)}

    def ts_ok(c):
        return c in tsmap.cells and info(pos[c])[0] not in ("rock", "water", "tunnel")

    def linked(a, b):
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
                    if c in open_cells or n in open_cells or ts_map_to_ra.can_step(ea[1], ea[2], eb[1], eb[2]):
                        seen.add(n)
                        queue.append((n, d + 1))
        return False

    for v in range(h):
        for u in range(w):
            for du, dv in ((1, 0), (0, 1), (1, 1), (-1, 1)):
                a, b = (u, v), (u + du, v + dv)
                if not (0 <= b[0] < w and 0 <= b[1] < h):
                    continue
                if land[a[1]][a[0]] != "clear" or land[b[1]][b[0]] != "clear":
                    continue
                ia, ib = centre[a[1]][a[0]], centre[b[1]][b[0]]
                if ia < 0 or ib < 0 or ia == ib or linked(ia, ib):
                    continue
                lower = a if info(ia)[1] < info(ib)[1] else b
                land[lower[1]][lower[0]] = "rock"

    out = Converted()
    out.width, out.height = w, h
    out.grid = grid
    out.mapx, out.mapy = (grid - w) // 2, (grid - h) // 2
    out.land = land
    out.theatre = tsmap.theatre
    out.ra_px = ra_px
    box = (int(left), int(top), int(left + round(w * ra_px)), int(top + round(h * ra_px)))
    out.crop = Image.fromarray(pic).crop(box)
    out.bare = Image.fromarray(bare).crop(box)
    out.edge = max(0, min(EDGE_CELLS, grid - out.mapx - w, grid - out.mapy - h))
    out.edge_crop = Image.fromarray(pic).crop((box[0], box[1], int(left + round((w + out.edge) * ra_px)),
                                               int(top + round((h + out.edge) * ra_px))))

    def ra_cell(x, y, lift=0):
        lvl = tsmap.cells.get((x, y), (0, 0, 0))[2] + lift
        px = (x - y) * half_w + origin[0]
        py = (x + y) * half_h - lvl * level_px + origin[1] + half_h
        return int((px - left) // ra_px), int((py - top) // ra_px)

    def nearest_clear(u, v):
        for r in range(8):
            for a in range(-r, r + 1):
                for b in range(-r, r + 1):
                    if 0 <= u + a < w and 0 <= v + b < h and land[v + b][u + a] == "clear":
                        return u + a, v + b
        return min(max(u, 0), w - 1), min(max(v, 0), h - 1)

    def cell_number(u, v):
        return (out.mapy + v) * grid + out.mapx + u

    # Bridges: the deck hides the ground the land was read from, so every cell under a deck opens. A cell over
    # water or a drop is a span the DLL can break, back to that land (redalert/tf_ts_maps.cpp).
    spans = {}
    for (x, y), lift in decks.items():
        u, v = ra_cell(x, y, lift)
        if 0 <= u < w and 0 <= v < h:
            under = tileset.record(*tsmap.cells[x, y][:2])["land"] if (x, y) in tsmap.cells else "clear"
            if under in ("water", "rock", "cliff"):
                spans.setdefault((u, v), ("water" if under == "water" else "rock", bridge_of[x, y]))
            land[v][u] = "clear"

    # Tunnels: each TS tube becomes a link between the RA cells of its two mouths, which open with the cell
    # outside each one; the DLL moves units through (redalert/tf_ts_maps.cpp).
    tubes = {}
    for (ex, ey), enter_dir, (xx, xy), steps in tsmap.tubes():
        dx, dy = TS_FACINGS[enter_dir]
        lx, ly = TS_FACINGS[steps[-1] if steps else enter_dir]
        ends = [ra_cell(ex - dx, ey - dy), ra_cell(ex, ey), ra_cell(xx, xy), ra_cell(xx + lx, xy + ly)]
        if not all(0 <= u < w and 0 <= v < h for u, v in ends) or ends[1] == ends[2]:
            continue
        for u, v in ends:
            land[v][u] = "clear"
        tubes.setdefault((cell_number(*ends[1]), cell_number(*ends[2])), (len(steps), cell_number(*ends[3])))

    # Breakable walls: each RA cell an RA2 wall stands on is one of the DLL's wall cells, whose group is that cell;
    # where two touch only at a corner, the cell beside them joins the first's group, so nothing passes between.
    # A wall cell keeps its land, so a wall on a cliff's edge falls to rock.
    wall_cells = {}
    if breakable:
        painted, wall_label, no_walls = breakable
        wall_group = np.full(len(painted), -1, np.int32)
        for (x, y), k in sorted(painted.items(), key=lambda kv: kv[1]):
            u, v = ra_cell(x, y)
            if 0 <= u < w and 0 <= v < h and land[v][u] != "water":
                wall_group[k] = wall_cells.setdefault((u, v), len(wall_cells))
        for (u, v), g in sorted(wall_cells.items(), key=lambda kv: kv[1]):
            for du, dv in ((1, 1), (1, -1)):
                if (u + du, v + dv) in wall_cells and (u + du, v) not in wall_cells and (u, v + dv) not in wall_cells:
                    fill = (u + du, v) if land[v][u + du] != "water" else (u, v + dv)
                    if 0 <= fill[0] < w and 0 <= fill[1] < h:
                        wall_cells[fill] = g

    # Routes TS has between start points survive: where the picture hides one (ground behind a cliff, as TS's
    # camera sees it), the cells along TS's own shortest route open.
    def ts_route(a, b):
        prev, queue = {a: None}, deque([a])
        while queue:
            c = queue.popleft()
            if c == b:
                route = []
                while c:
                    route.append(c)
                    c = prev[c]
                return route
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (c[0] + dx, c[1] + dy)
                    if n in prev or not ts_ok(n):
                        continue
                    ea, eb = info(pos[c]), info(pos[n])
                    if c in open_cells or n in open_cells or ts_map_to_ra.can_step(ea[1], ea[2], eb[1], eb[2]):
                        prev[n] = c
                        queue.append(n)
        return []

    links = {}
    for a, b in tubes:
        links.setdefault(a, []).append(b)

    def ra_reach(start):
        seen, queue = {start}, deque([start])
        while queue:
            u, v = queue.popleft()
            for n in links.get(cell_number(u, v), []):
                n = (n % grid - out.mapx, n // grid - out.mapy)
                if n not in seen:
                    seen.add(n)
                    queue.append(n)
            for du in (-1, 0, 1):
                for dv in (-1, 0, 1):
                    n = (u + du, v + dv)
                    if n not in seen and 0 <= n[0] < w and 0 <= n[1] < h and land[n[1]][n[0]] == "clear":
                        seen.add(n)
                        queue.append(n)
        return seen

    ts_starts = [c for n, c in sorted(tsmap.waypoints().items()) if n < 8 and c in tsmap.cells and ts_ok(c)]
    for a, b in zip(ts_starts, ts_starts[1:]):
        if ra_cell(*b) not in ra_reach(ra_cell(*a)):
            for c in ts_route(a, b):
                u, v = ra_cell(*c)
                if 0 <= u < w and 0 <= v < h:
                    land[v][u] = "clear"

    ttype = [TEMPLATE_NONE] * (grid * grid)
    for v in range(h):
        for u in range(w):
            ttype[cell_number(u, v)] = {"clear": TEMPLATE_CLEAR, "water": TEMPLATE_WATER, "rock": TEMPLATE_ROCK}[land[v][u]]
    overlay = bytearray([OVERLAY_NONE]) * (grid * grid)
    counts = {**{k: 0 for k in game.tiberium_kinds}, "walls": 0}
    for (u, v) in wall_cells:
        overlay[cell_number(u, v)] = OVERLAY_RA2WALL
        counts["walls"] += 1
    for (x, y), wall in walls.items():
        u, v = ra_cell(x, y)
        if 0 <= u < w and 0 <= v < h and land[v][u] == "clear":
            overlay[cell_number(u, v)] = wall
            counts["walls"] += 1
    votes = {}
    for (x, y), colour in tiberium.items():
        u, v = ra_cell(x, y)
        if 0 <= u < w and 0 <= v < h and land[v][u] == "clear":
            here = votes.setdefault((u, v), {})
            here[colour] = here.get(colour, 0) + 1
    for (u, v), here in votes.items():
        if overlay[cell_number(u, v)] == OVERLAY_NONE:
            colour = max(game.tiberium_kinds, key=lambda k: here.get(k, 0))
            overlay[cell_number(u, v)] = TIBERIUM_OVERLAY[colour]
            counts[colour] += 1
    starts = []
    for n, (x, y) in sorted(tsmap.waypoints().items()):
        if n < 8:
            starts.append(cell_number(*nearest_clear(*ra_cell(x, y))))
    out.ttype = ttype
    out.mappack = b"".join(struct.pack("<H", t) for t in ttype) + bytes(grid * grid)
    out.overlay = bytes(overlay)
    out.starts = starts
    out.tubes = [(a, b, n, beyond) for (a, b), (n, beyond) in sorted(tubes.items())]
    # A bridge falls whole: every cell its pixels cover (BRIDGE_COVER of the cell) shows the ground without it, and
    # its span cells take the land under the deck.
    pieces = {}
    labels = bridge_pixels[int(top):int(top) + round(h * ra_px), int(left):int(left) + round(w * ra_px)]
    for v in range(h):
        for u in range(w):
            block = labels[round(v * ra_px):round((v + 1) * ra_px), round(u * ra_px):round((u + 1) * ra_px)]
            ids, covered = np.unique(block[block >= 0], return_counts=True)
            if len(ids) and covered.max() >= BRIDGE_COVER * block.size:
                pieces[u, v] = ("clear", int(ids[covered.argmax()]))
    pieces.update(spans)
    out.spans = [(u, v, kind, g) for (u, v), (kind, g) in sorted(pieces.items(), key=lambda kv: (kv[0][1], kv[0][0]))]
    out.span_cells = [cell_number(u, v) for u, v, _k, _g in out.spans]
    # Ice: cells whose centre shows whole ice. The art is ICE_VARIANTS cells of the ground drawn cracked, then as
    # many of the map's open water for ice broken through.
    out.ice = [(u, v) for v in range(h) for u in range(w)
               if land[v][u] == "clear" and centre[v][u] >= 0 and order[centre[v][u]] in ice_cells]
    out.ice_art = []
    if out.ice:
        ice_set = set(out.ice)
        inner = [c for c in out.ice if all((c[0] + a, c[1] + b) in ice_set for a in (-1, 0, 1) for b in (-1, 0, 1))]
        pool = inner or out.ice
        water = [(u, v) for v in range(1, h - 1) for u in range(1, w - 1)
                 if all(land[v + b][u + a] == "water" for a in (-1, 0, 1) for b in (-1, 0, 1))] or pool

        def cut(img, cells):
            return [img.crop((round(u * ra_px), round(v * ra_px), round((u + 1) * ra_px), round((v + 1) * ra_px)))
                    for u, v in (cells[(k * 7919) % len(cells)] for k in range(ICE_VARIANTS))]
        out.ice_art = cut(Image.fromarray(ice_pics[0]).crop(box), pool) + cut(out.crop, water)
    out.ice_cells = [cell_number(u, v) for u, v in out.ice]
    # Destroyable cliffs: each cell whose picture changes when a cliff collapses, the cliff it belongs to, whether it
    # opens (a slope where there was rock), and the collapsed art.
    out.cliffs, out.cliff_art = [], []
    if cliffs:
        cliff_pic, changed, collapsed, cliff_piece = cliffs
        pieces = sorted(set(cliff_piece.values()))
        piece_at = {}
        for c, point in cliff_piece.items():
            u, v = ra_cell(*c)
            piece_at.setdefault((u, v), pieces.index(point))
        mask = changed[box[1]:box[3], box[0]:box[2]]
        after = Image.fromarray(cliff_pic).crop(box)
        for v in range(h):
            for u in range(w):
                block = mask[round(v * ra_px):round((v + 1) * ra_px), round(u * ra_px):round((u + 1) * ra_px)]
                if not block.any():
                    continue
                near = [piece_at[u + a, v + b] for r in range(3) for a in range(-r, r + 1) for b in range(-r, r + 1)
                        if (u + a, v + b) in piece_at]
                if not near:
                    continue
                centre_cell = order[centre[v][u]] if centre[v][u] >= 0 else None
                tile, sub, _lvl = collapsed.get(centre_cell, (None, 0, 0))
                opens = (land[v][u] == "rock" and tile is not None
                         and tileset.record_fixed(tile, sub)["land"] not in ("rock", "water", "cliff"))
                out.cliffs.append((cell_number(u, v), "open" if opens else "art", near[0]))
                out.cliff_art.append(after.crop((round(u * ra_px), round(v * ra_px), round((u + 1) * ra_px),
                                                 round((v + 1) * ra_px))))
    # Each cell a breakable wall's painting covers (WALL_COVER of it) takes a frame for every set of its walls that
    # can have fallen: the picture with those walls' pixels from the picture drawn without walls.
    out.walls = [(cell_number(u, v), g) for (u, v), g in sorted(wall_cells.items(), key=lambda kv: kv[1])]
    out.wall_pieces, out.wall_art = [], []
    if wall_cells:
        labels = wall_label[box[1]:box[3], box[0]:box[2]]
        groups = np.where(labels >= 0, wall_group[np.maximum(labels, 0)], -1)
        full = np.asarray(out.crop)
        bare_walls = no_walls[box[1]:box[3], box[0]:box[2]]
        for v in range(h):
            for u in range(w):
                rows = slice(round(v * ra_px), round((v + 1) * ra_px))
                cols = slice(round(u * ra_px), round((u + 1) * ra_px))
                block = groups[rows, cols]
                ids, covered = np.unique(block[block >= 0], return_counts=True)
                keep = [int(i) for i, n in sorted(zip(ids, covered), key=lambda ic: -ic[1])
                        if n >= WALL_COVER * block.size][:WALL_GROUPS]
                if not keep:
                    continue
                out.wall_pieces.append((cell_number(u, v), len(out.wall_art), keep))
                for mask in range(1, 1 << len(keep)):
                    fallen = [g for i, g in enumerate(keep) if mask >> i & 1]
                    frame = full[rows, cols].copy()
                    gone = np.isin(block, fallen)
                    frame[gone] = bare_walls[rows, cols][gone]
                    out.wall_art.append(Image.fromarray(frame))
    # Live buildings: each sits on the RA cell under its foundation's centre, its art a rectangle from that plot's
    # top-left in classic pixels (24 a cell), its animation's phases whole then damaged (redalert/tf_ts_maps.cpp). It
    # occupies the cells whose centre shows its foundation, then the rock cells its art covers, none shared with
    # another building.
    out.civilians, out.civilian_art, out.civilian_names, out.civilian_tech = [], [], [], []
    out.civilian_garrison = []
    out.civilian_cells = []
    out.civilian_muzzles = []
    out.civilian_object_art = []
    classic = 24 / ra_px
    plots = []
    for x, y, fw, fh, body, name, phases, ticks, muzzles, held, object_art in live:
        lvl = tsmap.cells.get((x, y), (0, 0, 0))[2]
        gx, gy = x + fw / 2, y + fh / 2
        px = (gx - gy) * half_w + origin[0]
        py = (gx + gy) * half_h - lvl * level_px + origin[1]
        u, v = int((px - left) // ra_px), int((py - top) // ra_px)
        if 0 <= u < w and 0 <= v < h and (u, v) not in [p[0] for p in plots]:
            plots.append(((u, v), (x, y, fw, fh, body, name, phases, ticks, muzzles, held, object_art)))
    claimed = {p[0] for p in plots}
    for (u, v), (x, y, fw, fh, body, name, phases, ticks, muzzles, held, object_art) in plots:
        foundation = {(x + a, y + b) for a in range(fw) for b in range(fh)}
        art_x, art_y, art = body[0]

        def under(cu, cv):
            return centre[cv][cu] >= 0 and order[centre[cv][cu]] in foundation

        def on_art(cu, cv):
            ax, ay = int(left + (cu + 0.5) * ra_px) - art_x, int(top + (cv + 0.5) * ra_px) - art_y
            return land[cv][cu] == "rock" and 0 <= ay < art.shape[0] and 0 <= ax < art.shape[1] and art[ay, ax, 3] > 0

        reach = fw + fh + math.ceil(art.shape[0] / ra_px)
        cells = [(u, v)] + sorted(
            ((u + a, v + b) for a in range(-reach, reach + 1) for b in range(-reach, reach + 1)
             if (a or b) and 0 <= u + a < w and 0 <= v + b < h and (u + a, v + b) not in claimed
             and (under(u + a, v + b) or on_art(u + a, v + b))),
            key=lambda c: (not under(*c), abs(c[0] - u) + abs(c[1] - v)))[:RA2_BUILDING_CELLS - 1]
        claimed.update(cells)
        out.civilian_cells.append([(cu - u, cv - v) for cu, cv in cells])
        (bx, by, bw, bh), frames = sheets(body)
        plot_x, plot_y = left + u * ra_px, top + v * ra_px
        out.civilians.append((cell_number(u, v), len(out.civilian_art), round((bx - plot_x) * classic),
                              round((by - plot_y) * classic), max(1, round(bw * classic)), max(1, round(bh * classic)),
                              phases, ticks))
        out.civilian_names.append(name)
        rule = art_rules.get(name) or {}
        out.civilian_tech.append(rule.get("Capturable", "").lower() in ("yes", "true"))
        occupied = rule.get("CanBeOccupied", "").lower() in ("yes", "true")
        capacity = int(rule.get("MaxNumberOccupants", 0) or 0) if occupied else 0
        out.civilian_garrison.append((capacity, held, min(fw, fh) // 2))
        out.civilian_object_art.append(object_art)
        flashes = []
        for mx, my in muzzles[:capacity]:
            gx, gy = x + 0.5 + mx / LEPTON_PX, y + 0.5 + my / LEPTON_PX
            fx = (gx - gy) * half_w + origin[0]
            fy = (gx + gy) * half_h - lvl * level_px + origin[1]
            flashes += [round((fx - plot_x) * classic), round((fy - plot_y) * classic)]
        out.civilian_muzzles.append(flashes)
        if object_art is None:
            out.civilian_art += frames
    out.huts = [cell_number(*nearest_clear(*ra_cell(x, y))) for x, y in huts
                if 0 <= ra_cell(x, y)[0] < w and 0 <= ra_cell(x, y)[1] < h]
    out.counts = counts
    return out


def picture(conv, cell_px):
    """The map's picture at cell_px pixels per RA cell."""
    return conv.crop.resize((conv.width * cell_px, conv.height * cell_px), Image.LANCZOS)


def patch_picture(conv, cell_px):
    """The picture the map's tile patches draw: its bounds and conv.edge cells past their right and bottom, which the
    game shows at the map's edge."""
    return conv.edge_crop.resize(((conv.width + conv.edge) * cell_px, (conv.height + conv.edge) * cell_px),
                                 Image.LANCZOS)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("map", help="a TS map's name, or an RA2 map's file name or title")
    ap.add_argument("--game", choices=("ts", "ra2"), default="ts")
    ap.add_argument("--preview", required=True)
    args = ap.parse_args()
    if args.game == "ra2":
        import ra2_map
        inst = ra2_map.Ra2Install()
        text = next(t for key, title, t in inst.maps() if args.map in (key, title))
        tsmap = ts_map.TsMap(text, inst.game)
    else:
        inst = ts_map.TsInstall()
        tsmap = ts_map.TsMap(inst.maps()[args.map])
    conv = convert(tsmap, ts_map.Tileset(inst, tsmap.theatre), Art(inst, tsmap.theatre), inst.overlay_names())
    os.makedirs(args.preview, exist_ok=True)
    stem = re.sub(r"[^A-Za-z0-9]", "", args.map)
    conv.crop.save(os.path.join(args.preview, f"{stem}_{args.game}.png"))
    big = picture(conv, 32).convert("RGBA")
    over = Image.new("RGBA", big.size)
    colours = {"clear": (0, 0, 0, 0), "water": (40, 90, 220, 140), "rock": (220, 40, 40, 150)}
    for v, row in enumerate(conv.land):
        for u, k in enumerate(row):
            over.paste(colours[k], (u * 32, v * 32, (u + 1) * 32, (v + 1) * 32))
    Image.alpha_composite(big, over).save(os.path.join(args.preview, f"{stem}_land.png"))
    print(args.map, conv.width, conv.height, conv.counts, len(conv.starts), "starts")


if __name__ == "__main__":
    main()
