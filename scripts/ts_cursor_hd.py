#!/usr/bin/env python3
"""Draw TS's cursors in HD, seen from above as TD's and RA's are (docs/launcher-vs-dll-ownership.md): each frame on
the launcher's 96-pixel X2 canvas, hotspot at the centre, in TD's style (a top-lit fill, a darker rim, a soft shadow).

Imported by scripts/ts_cursor_art.py, which packs the frames. TS's designs and timings follow its MOUSE.SHP: the
power bolt, already head-on, keeps its outline, and the ground-plane rings TS draws as ellipses are circles here.
License: GPL v3.
"""
import functools
import math
import os
import random

import numpy as np

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import steam_library
import ts_mix
import ts_shp

TS_DIR = steam_library.path("common/Command & Conquer Tiberian Sun")
X2 = 96
SS = 4  # supersampling
C = X2 * SS / 2

GOLD = ((255, 238, 110), (232, 158, 18))
RED = ((255, 92, 60), (196, 16, 10))
ORANGE = ((255, 178, 60), (226, 82, 12))
NUKE_ORANGE = ((255, 190, 70), (255, 128, 16))  # bright to its foot: the nuke ring's orange is its lowest stretch
BLUE = ((150, 205, 255), (34, 98, 210))
PALE = ((235, 248, 255), (140, 190, 240))
GREEN = ((150, 255, 120), (20, 150, 30))
LIME = ((240, 255, 150), (120, 230, 40))
YELLOW = ((255, 250, 170), (240, 200, 30))
WHITE = ((255, 255, 255), (200, 210, 220))
BOLT_TINTS = [  # TS MOUSE_TOGGLE_POWER frames 10 to 15: the bolt's colour cycle
    ((255, 245, 120), (240, 170, 20)), ((255, 190, 80), (220, 90, 10)), ((215, 185, 80), (140, 110, 20)),
    ((140, 200, 240), (40, 100, 160)), ((215, 225, 235), (120, 135, 150)), ((245, 215, 110), (190, 150, 30))]


def P(x, y):
    """Canvas point from pixels relative to the hotspot."""
    return (C + x * SS, C + y * SS)


def mask():
    return Image.new("L", (int(2 * C), int(2 * C)), 0)


def polygon(points):
    m = mask()
    ImageDraw.Draw(m).polygon([P(x, y) for x, y in points], fill=255)
    return m


def ring(radius, width, start=0.0, end=360.0):
    """An arc band, angles in degrees clockwise from east."""
    m = mask()
    r_out, r_in = radius + width / 2, radius - width / 2
    box = [P(-r_out, -r_out), P(r_out, r_out)]
    ImageDraw.Draw(m).pieslice([box[0], box[1]], start, end, fill=255)
    hole = mask()
    ImageDraw.Draw(hole).ellipse([P(-r_in, -r_in), P(r_in, r_in)], fill=255)
    return ImageChops.subtract(m, hole)


def disc(x, y, r):
    m = mask()
    ImageDraw.Draw(m).ellipse([P(x - r, y - r), P(x + r, y + r)], fill=255)
    return m


def line(points, width):
    m = mask()
    ImageDraw.Draw(m).line([P(x, y) for x, y in points], fill=255, width=int(width * SS), joint="curve")
    for x, y in (points[0], points[-1]):
        ImageDraw.Draw(m).ellipse([P(x - width / 2, y - width / 2), P(x + width / 2, y + width / 2)], fill=255)
    return m


def rotate(points, degrees, dx=0.0, dy=0.0):
    a = math.radians(degrees)
    ca, sa = math.cos(a), math.sin(a)
    return [(x * ca - y * sa + dx, x * sa + y * ca + dy) for x, y in points]


def styled(m, colours, alpha=1.0):
    """The shape filled top-lit from the first colour to the second, inside a rim of the darker one, darkened."""
    top, bottom = colours
    h = m.size[1]
    box = m.getbbox()
    if box is None:
        return Image.new("RGBA", m.size, (0, 0, 0, 0))
    span = max(1, box[3] - box[1])
    px = [tuple(int(top[k] + (bottom[k] - top[k]) * min(1, max(0, (y - box[1]) / span))) for k in range(3)) + (255,)
          for y in range(h)]
    col = Image.new("RGBA", (1, h))
    col.putdata(px)
    grad = col.resize(m.size)
    rim_colour = tuple(int(c * 0.55) for c in bottom) + (255,)
    inner = m.filter(ImageFilter.MinFilter(SS + 1))
    out = Image.new("RGBA", m.size, rim_colour)
    out.paste(grad, (0, 0), inner)
    out.putalpha(m.point(lambda v: int(v * alpha)))
    return out


def compose(layers):
    """Layers of (mask, colours[, alpha]) or (mask, styled image) bottom first, under one soft shadow, at X2."""
    union = mask()
    for layer in layers:
        union = ImageChops.lighter(union, layer[0].point(lambda v, a=layer[2] if len(layer) > 2 else 1.0: int(v * a)))
    shadow = Image.new("RGBA", union.size, (0, 0, 0, 0))
    shadow.putalpha(union.point(lambda v: int(v * 0.6)).filter(ImageFilter.GaussianBlur(1.6 * SS)))
    canvas = Image.new("RGBA", union.size, (0, 0, 0, 0))
    canvas.alpha_composite(shadow, (int(2 * SS), int(2 * SS)))
    for layer in layers:
        canvas.alpha_composite(layer[1] if isinstance(layer[1], Image.Image) else styled(*layer))
    return canvas.resize((X2, X2), Image.LANCZOS)


# ------------------------------------------------------------------ shapes

POWER_SCALE = 1.96  # X2 pixels per TS pixel: the widest spark frame fills the canvas
POWER_FIRST, POWER_BOLT = 329, 338  # TS MOUSE_TOGGLE_POWER's first frame, and its frame of the bolt alone


@functools.lru_cache(maxsize=None)
def load_ts():
    """TS's MOUSE.SHP frames and MOUSEPAL.PAL palette, from the installed game."""
    mix = open(os.path.join(TS_DIR, "TIBSUN.MIX"), "rb").read()
    shp = ts_mix.member(ts_mix.member(mix, "CONQUER.MIX"), "MOUSE.SHP")
    pal = ts_mix.member(ts_mix.member(mix, "CACHE.MIX"), "MOUSEPAL.PAL")
    return ts_shp.decode_shp_bytes(shp), ts_shp.pal_from_bytes(pal)


@functools.lru_cache(maxsize=None)
def ts_frame(index):
    """Frame `index` of TS's MOUSE.SHP in its own colours, on the SHP's canvas."""
    (_, frames), palette = load_ts()
    return ts_shp.frame_to_rgba(frames[index], palette)


BOLT = [(5.0, -15.5), (2.6, -2.6), (4.6, -2.6), (3.6, 1.0), (1.6, 1.0), (-4.3, 14.2), (-1.6, 1.0), (-3.6, 1.0),
        (-2.6, -2.6), (-1.4, -2.6), (4.0, -15.5)]  # TS's bolt outline in TS pixels (MOUSE_TOGGLE_POWER frame 9)


def bolt():
    return polygon([(x * POWER_SCALE, y * POWER_SCALE) for x, y in BOLT])


def sparks(index):
    """The sparks of a TS power frame (its pixels off the bolt) as smooth spindles along each spark's own axis."""
    frame = ts_frame(index)
    alpha = frame.split()[3].load()
    bolt_alpha = ts_frame(POWER_BOLT).split()[3].filter(ImageFilter.MaxFilter(3)).load()
    w, h = frame.size
    left = {(x, y) for y in range(h) for x in range(w) if alpha[x, y] and not bolt_alpha[x, y]}
    m = mask()
    while left:
        todo, spark = [left.pop()], []
        while todo:
            x, y = todo.pop()
            spark.append((x, y))
            for n in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1), (x + 1, y + 1), (x - 1, y - 1), (x + 1, y - 1), (x - 1, y + 1)):
                if n in left:
                    left.remove(n)
                    todo.append(n)
        if len(spark) < 2:
            continue
        cx = sum(p[0] for p in spark) / len(spark)
        cy = sum(p[1] for p in spark) / len(spark)
        sxx = sum((p[0] - cx) ** 2 for p in spark)
        syy = sum((p[1] - cy) ** 2 for p in spark)
        sxy = sum((p[0] - cx) * (p[1] - cy) for p in spark)
        a = 0.5 * math.atan2(2 * sxy, sxx - syy)
        ux, uy = math.cos(a), math.sin(a)
        along = [(p[0] - cx) * ux + (p[1] - cy) * uy for p in spark]
        half_len = (max(along) - min(along) + 1) / 2
        half_w = max(0.6, len(spark) / (2 * half_len) / 2)
        mid = (max(along) + min(along)) / 2
        ox, oy = cx + 0.5 - w / 2 + ux * mid, cy + 0.5 - h / 2 + uy * mid
        pts = []
        for k in range(24):
            t = -1 + 2 * k / 23
            pts.append((t * half_len, half_w * math.cos(t * math.pi / 2)))
        pts += [(x, -y) for x, y in reversed(pts)]
        shape = [((ox + x * ux - y * uy) * POWER_SCALE, (oy + x * uy + y * ux) * POWER_SCALE) for x, y in pts]
        m = ImageChops.lighter(m, polygon(shape))
    return m


def slash(radius=30.0, width=8.0):
    """The no sign's bar, top left to bottom right."""
    return polygon(rotate([(-radius, -width / 2), (radius, -width / 2), (radius, width / 2), (-radius, width / 2)], 45))


def no_sign(radius=30.0, width=8.0):
    """The red circle and slash."""
    return ImageChops.lighter(ring(radius, width), slash(radius, width))


def arrow(angle, distance, size, inward=False):
    """A triangle on the ray at angle, pointing out from the hotspot (or in)."""
    tip, base = (distance + size, distance) if not inward else (distance, distance + size)
    pts = [(tip, 0), (base, -size * 0.75), (base, size * 0.75)]
    return polygon(rotate(pts, angle))


def drop(angle, distance, size):
    """A teardrop on the ray at angle, its point toward the hotspot."""
    m = mask()
    cx, cy = math.cos(math.radians(angle)) * (distance + size * 0.6), math.sin(math.radians(angle)) * (distance + size * 0.6)
    ImageDraw.Draw(m).ellipse([P(cx - size * 0.6, cy - size * 0.6), P(cx + size * 0.6, cy + size * 0.6)], fill=255)
    tip = rotate([(distance - size * 0.5, 0), (distance + size * 0.4, -size * 0.52), (distance + size * 0.4, size * 0.52)], angle)
    return ImageChops.lighter(m, polygon(tip))


def tee(angle, distance, size, width=3.0):
    """TS's air-strike marker: a bar across the ray at distance, its stem toward the hotspot."""
    bar = rotate([(distance, -size), (distance, size)], angle)
    stem = rotate([(distance, 0), (distance - size * 0.8, 0)], angle)
    return ImageChops.lighter(line(bar, width), line(stem, width))


def lightning(seed, reach=34.0):
    """Two jagged crackles across the pulse ring, as TS's EM pulse frames throw them."""
    rnd = random.Random(seed)
    m = mask()
    for _ in range(2):
        a = rnd.uniform(0, 360)
        b = a + rnd.uniform(120, 220)
        x0, y0 = math.cos(math.radians(a)) * reach, math.sin(math.radians(a)) * reach
        x1, y1 = math.cos(math.radians(b)) * reach, math.sin(math.radians(b)) * reach
        pts = []
        for i in range(9):
            t = i / 8
            jitter = 0 if i in (0, 8) else rnd.uniform(-6, 6)
            nx, ny = -(y1 - y0), x1 - x0
            n = math.hypot(nx, ny) or 1
            pts.append((x0 + (x1 - x0) * t + nx / n * jitter, y0 + (y1 - y0) * t + ny / n * jitter))
        m = ImageChops.lighter(m, line(pts, 2.2))
    return m


# ------------------------------------------------------------------ cursors

def power():
    """TS MOUSE_TOGGLE_POWER: sparks burst out from the bolt (frames 0 to 8), then the bolt alone and its colour cycle."""
    frames = [compose([(sparks(POWER_FIRST + f), GOLD), (bolt(), GOLD)]) for f in range(9)]
    frames.append(compose([(bolt(), GOLD)]))
    frames += [compose([(bolt(), tint)]) for tint in BOLT_TINTS]
    return frames


def no_power():
    radius, width = POWER_SCALE * 9, POWER_SCALE * 3  # TS's sign: 21 pixels across, over the bolt only at its bar
    return [compose([(ring(radius, width), RED), (bolt(), GOLD), (slash(radius, width), RED)])]


EM_SEGMENTS = (0, 90, 180, 270)


def em_ring(colours, arrow_colours):
    layers = [(ring(30, 6, s - 28, s + 28), colours) for s in EM_SEGMENTS]
    layers += [(arrow(a, 34, 10), arrow_colours) for a in (45, 135, 225, 315)]
    return layers


def em_pulse():
    """TS MOUSE_EM_PULSE: the red pulse ring crackling with lightning, flickering between red and blue."""
    frames = []
    for f in range(20):
        if f % 2 == 0:
            layers = em_ring(RED, RED)
            layers += [(lightning(f), PALE), (line([(-6, 0), (6, 0)], 2.5), ORANGE), (line([(0, -6), (0, 6)], 2.5), ORANGE)]
        else:
            ring_blue = (f // 2) % 2 == 1
            layers = em_ring(BLUE if ring_blue else RED, RED if ring_blue else BLUE)
            layers.append((disc(0, 0, 2.2), WHITE))
        frames.append(compose(layers))
    return frames


def em_pulse_range():
    return [compose([(arrow(a, 34, 10), RED) for a in (45, 135, 225, 315)] + [(no_sign(), RED)])]


NUKE_CENTRE = [  # TS's centre ring, frame by frame: its colours and radius
    (WHITE, YELLOW, 9), (YELLOW, ORANGE, 9), (ORANGE, YELLOW, 9), (ORANGE, ORANGE, 7.5), (ORANGE, RED, 7.5),
    (RED, ORANGE, 7.5), (RED, ORANGE, 7.5), (WHITE, WHITE, 9), (WHITE, YELLOW, 9), (YELLOW, WHITE, 9)]
NUKE_DOTS = [PALE, BLUE, BLUE, WHITE, BLUE, PALE, BLUE, BLUE, WHITE, BLUE]  # four round it, or one in the middle


def dart(angle, inner, outer, inner_width, outer_width):
    """A tapered wedge on the ray at angle, widest at its outer end."""
    pts = [(inner, -inner_width / 2), (outer, -outer_width / 2), (outer, outer_width / 2), (inner, inner_width / 2)]
    return polygon(rotate(pts, angle))


def nuke_ring():
    """TS's C-shaped ring as one shape: red down its left, fading to orange along the bottom and back to red at its
    lower end."""
    shape = ring(27, 5.5, 50, 237)
    ramp = mask()
    ImageDraw.Draw(ramp).pieslice([P(-60, -60), P(60, 60)], 68, 140, fill=255)
    ramp = ramp.filter(ImageFilter.GaussianBlur(7 * SS))
    band = styled(shape, RED)
    band.paste(styled(shape, NUKE_ORANGE), (0, 0), ramp)
    band.putalpha(shape)
    return shape, band


def ts_nuke():
    """TS MOUSE_NUCLEAR_BOMB: a fixed C-shaped ring, open to the upper right, four wedges turning a quarter turn
    round it, clear of it, over the loop, and a blinking target in the middle."""
    frames = []
    for f in range(10):
        layers = [nuke_ring()]
        layers += [(dart(f * 9 + a, 32, 46, 4, 9), RED) for a in (-90, 0, 90, 180)]
        top, bottom, radius = NUKE_CENTRE[f]
        layers.append((ring(radius, 3.2), (top[0], bottom[1])))
        dot = NUKE_DOTS[f]
        if f % 2 == 0:
            layers += [(disc(x, y, 2.2), dot) for x, y in ((15, 0), (-15, 0), (0, 15), (0, -15))]
        else:
            layers.append((disc(0, 0, 2.2), dot))
        frames.append(compose(layers))
    return frames


def air_strike():
    """TS MOUSE_AIR_STRIKE: four bombs fall in to the target as the blue markers close and flash, twice over."""
    frames = []
    for f in range(20):
        t = (f % 10) / 9
        close = 40 - 14 * math.sin(t * math.pi)
        marker = PALE if f % 10 in (4, 5) else BLUE
        layers = [(tee(a, close, 9), marker) for a in (0, 90, 180, 270)]
        layers += [(drop(a, 40 - 30 * t, 9), RED) for a in (45, 135, 225, 315)]
        frames.append(compose(layers))
    return frames


def tote():
    """TS MOUSE_TOTE: the green pickup ring, a bright light running round its studs."""
    frames = []
    for f in range(10):
        layers = [(ring(32, 3.5), GREEN)]
        for k in range(8):
            a = k * 45
            x, y = math.cos(math.radians(a)) * 32, math.sin(math.radians(a)) * 32
            lit = k == f % 8 or k == (f + 4) % 8
            layers.append((disc(x, y, 4.2 if k % 2 == 0 else 3.2), LIME if lit else GREEN))
        frames.append(compose(layers))
    return frames


SCAN_RIMS = {"gdi": ((255, 226, 120), (200, 150, 40)), "nod": RED}  # the cameos' rims
SCAN_RADIUS = 38.0


def sweep_glow(angle):
    """The Radar Scan cameo's green sweep seen from above: a bright leading line, a fading trail 150 degrees behind
    it, two range rings and a centre glow, over a faint dark disc."""
    size = int(2 * C)
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    u, v = (xx - C) / (SCAN_RADIUS * SS), (yy - C) / (SCAN_RADIUS * SS)
    rr, th = np.hypot(u, v), np.arctan2(v, u)
    lag = np.mod(angle - th, 2 * np.pi)
    inside = np.clip((1.0 - rr) * 40, 0, 1)
    glow = np.clip(inside * (0.06 + np.clip(1 - lag / math.radians(150), 0, 1) ** 1.8 * 0.85
                             + np.exp(-(lag / 0.06) ** 2) * 0.95
                             + sum(np.exp(-((rr - k) / 0.025) ** 2) for k in (0.36, 0.68)) * 0.4
                             + np.exp(-(rr / 0.1) ** 2) * 0.6), 0, 1.2)
    px = np.zeros((size, size, 4), np.float32)
    px[..., 0], px[..., 1], px[..., 2] = 70 * glow, 255 * np.clip(glow, 0, 1), 80 * glow
    px[..., 3] = np.clip(inside * 70 + glow * 230, 0, 255)
    disc = Image.fromarray(px.astype(np.uint8), "RGBA")
    out = disc.filter(ImageFilter.GaussianBlur(1.5 * SS))
    out.alpha_composite(disc)
    return out


def radar_scan(side):
    """The Radar Scan's cursor: its cameo's sweep circling once round the loop, ringed in the side's colour."""
    frames = []
    for f in range(24):
        layers = [(mask(), sweep_glow(math.radians(f * 15))), (ring(SCAN_RADIUS + 1.5, 4), SCAN_RIMS[side])]
        layers.append((disc(0, 0, 2.2), LIME))
        frames.append(compose(layers))
    return frames


DRAW = {
    "POINTER_LOOT": power,
    "POINTER_LOOT_INACTIVE": no_power,
    "POINTER_VENDOR": em_pulse,
    "POINTER_VENDOR_INACTIVE": em_pulse_range,
    "POINTER_OPEN_TREASURE": ts_nuke,
    "POINTER_OPEN_TREASURE_INACTIVE": air_strike,
    "POINTER_NPC_DIALOG": tote,
    "POINTER_NPC_DIALOG_INACTIVE": lambda: radar_scan("gdi"),
    "POINTER_CHAT": lambda: radar_scan("nod"),
}
