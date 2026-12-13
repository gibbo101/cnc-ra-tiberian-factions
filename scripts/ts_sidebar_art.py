#!/usr/bin/env python3
"""Art for the TS HUD scenes (docs/ts-sidebar.md): each Tiberian Sun side's whole sidebar, drawn in vector at the
scene's native sizes in its own theme, with battle wear.

Writes, as committed DDS, the backgrounds, header, action plates, tabs, tab icons, header buttons, power backdrop and
segments, and scroll thumb that each side's texture sets, sub-scenes and tab-icon prefix name (bui_hud_ts_build.py,
gui_texturesets_build.py, TF_Patch_ClientG_Tab_Prefix). Run by hand after changing it.
Usage: ts_sidebar_art.py [--preview OUT.png]
License: GPL v3.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sidebar_hd_frame import NOD_PLATE, SS, Canvas, plate  # noqa: E402
from sidebar_hd_pieces import dome  # noqa: E402
from sidebar_hd_wear import edge_band, fractal, painted_metal, weathered  # noqa: E402
from power_button_art import OUT, atlas_regions, bolt_mask  # noqa: E402
from title_logo_build import dds_bytes  # noqa: E402

NATIVE = (868, 2085)  # the sidebar body under the header, in texture pixels
K = 868 / 422  # texture pixels per mockup unit; the mockup is drawn in units
W, H = 422, round(NATIVE[1] / K)
# Pieces: texture name -> its box in texture pixels, as the scene's quads place them.
def pieces(radar_foot=763):
    """The body's pieces with the radar ending at radar_foot px and the action row below it."""
    return {'radarbg': (0, 0, 868, radar_foot), 'sellrepairbg': (0, radar_foot - 2, 868, 868),
            'buildbarbg': (81, 867, 868, 2079)}


PIECES = pieces()  # the theme being drawn's: textures() sets it
TRAY = (81, 867)  # the build panel's origin; TD's wells and scroll track below are measured on its own texture
WELL0, WELL, PITCH = (34, 112), (231, 173), (235, 177.6)
TRACK = (741, 114, 758, 1174)
RED_JEWEL = [(70, 6, 4), (165, 18, 12), (220, 40, 28), (255, 130, 100)]
GDI_BOLT = [(30, 34, 30), (79, 85, 81), (144, 154, 148), (225, 232, 228)]
GDI_GROUND = [(20, 18, 12), (44, 40, 29), (76, 67, 48), (108, 95, 70), (136, 121, 90)]
GDI_TAN = [(34, 26, 14), (98, 82, 54), (160, 142, 104), (215, 195, 145), (245, 228, 180)]
# Each faction's look on the one layout: texture names, icon tints per state, plates, accents, paint and grime.
THEMES = {
    'nod': {'prefix': 'TF_TSNOD', 'button': 'T', 'tabicon': 'TF_TN', 'bolt': RED_JEWEL, 'glow': (235, 45, 35),
            'tints': {'enabled': (205, 205, 215), 'hover': (250, 250, 255), 'pressed': (255, 250, 248),
                      'selected': (255, 250, 248), 'disabled': (120, 115, 115)},
            'plate': NOD_PLATE, 'line': ((215, 22, 16), (255, 170, 150)), 'paint': None, 'grime': (58, 20, 14),
            # The credits well centred on where the game prints the number, the accent line running on from its end.
            'credits_well': (43, 11.5, 227, 38), 'line_x0': 233,
            'scroll': (1.05, 40 / 255, 30 / 255),
            'accent': lambda r, g, b: (r > 70) & (r > g * 1.8)},
    'gdi': {'prefix': 'TF_TSGDI', 'button': 'G', 'tabicon': 'TF_TG', 'bolt': GDI_BOLT, 'frame_bolts': False, 'end_blocks': False, 'radar_trim': True,
            'radar_well': (50, 50, 50), 'ground': GDI_GROUND, 'border': 8, 'full_row': True, 'stone': True, 'panel_left': 100,
            'credits_well': (43, 8.6, 227, 38.2),  # centred on where the game prints the number
            'action_plate': ((112, 112), (52, 52)), 'radar_foot': 739, 'foot_brackets': True,
            'glow': (245, 195, 70),
            'tints': {'enabled': (228, 182, 72), 'hover': (255, 226, 130), 'pressed': (30, 38, 58),
                      'selected': (30, 38, 58), 'disabled': (125, 112, 85)},
            'plate': {'body': ((138, 156, 166), (82, 100, 112)), 'lit': ((214, 160, 44), (96, 62, 10)),
                      'edge': (150, 172, 186), 'lit_edge': (255, 236, 170), 'radius': 1.5},
            'line': None, 'paint': GDI_TAN,
            'grid': (((168, 174, 168), (96, 102, 98)), (8, 16, 8)),
            'grime': (58, 44, 26), 'scroll': (1.0, 0.78, 0.25),
            'accent': lambda r, g, b: (r > 120) & (b < r * 0.4) & (g > r * 0.55)},
}
TH = THEMES['nod']  # the theme being drawn: textures() sets it
HOVER_RIM = 3  # px of the faction's glow round every hovered button, plate, tab or header button alike
# Each control's texture size and its drawn plate inside it, in mockup units (TD's art fills the same share).
PLATE_TEX, PLATE_UNITS = (188, 78), (84, 33)
TAB_TEX, TAB_UNITS = (187, 87), (80, 34)
SQUARE_TEX, SQUARE_UNITS = (76, 69), (31, 28)
HEADER = (868, 82)
CREDITS_WELL = (43, 4, 227, 82 / K - 10.5)  # the header's credits well, in mockup units
POWERBG = (82, 1212)
RADAR_BRACKET = (30, 6.6)  # the radar's corner brackets: arm length and thickness in units, up to the silver rim
ROW_BOLT_X = 46  # a full-width action row's bolts: px in from each side, centred on the buttons
ROW_SLOT = (80, 22)  # its grey steel slot behind the buttons: px in from each side, height in units


def u(px):
    return px / K


c = None


def metal_plate(m, top=(44, 44, 50), bot=(18, 18, 21), seed=1, b=1.2):
    c.paint(m, c.brushed(c.vgrad(0, H, top, bot), amp=3, seed=seed)); c.bevel(m, b)


def framed(box, t, inner=(4, 4, 5), seed=1, top=(58, 58, 64), bot=(26, 26, 30)):
    """A bevelled steel frame t units wide round box, its inside sunk; returns the inside."""
    x0, y0, x1, y1 = box
    metal_plate(c.rrect(x0, y0, x1, y1, 3), top, bot, seed=seed, b=1.3)
    ins = (x0 + t, y0 + t, x1 - t, y1 - t); m = c.rrect(*ins, 2)
    c.paint(m, inner); c.inset(m, 2.0, lo=.9, hi=.25)
    return ins


def sunk(box, inner):
    m = c.rrect(*box, 2); c.paint(m, inner); c.inset(m, 2.0, lo=.9, hi=.25)


def one_border(radar_y1, strip_y1, tray_x, t, divider=1.5):
    """One plate over the whole body with a border t units wide all round, as TS GDI's: the radar window sunk
    into it, the action row on the plate itself, and below it the power track's window and, from the theme's
    panel_left px, a sunk panel for the tabs and grid, with border either side of the track."""
    metal_plate(c.rrect(0, 0, W, H, 3), (58, 58, 64), (26, 26, 30), seed=5, b=1.3)
    sunk((t, t, W - t, radar_y1 - t), TH.get('radar_well', (3, 3, 4)))
    x1 = u(TH['panel_left']) - t
    well = c.rrect(t, strip_y1, x1, H - t, 2); c.paint(well, (4, 4, 5)); c.inset(well, 3.5, lo=1.0, hi=.4)
    sunk((x1 + t, strip_y1, W - t, H - t), (12, 12, 14))


def grid_x():
    """The build grid's left edge in units."""
    return u(TRAY[0] + WELL0[0]) - 1.5


def draw():
    """The frame on the whole sidebar body, in mockup units."""
    global c
    c = Canvas(W, H, (0, 0, 0))
    radar_y1, strip_y1, tray_x = u(PIECES['radarbg'][3]), u(868), u(TRAY[0])
    if TH.get('border'):
        one_border(radar_y1, strip_y1, tray_x, TH['border'])
    else:
        framed((0, 0, W, radar_y1), 8, TH.get('radar_well', (3, 3, 4)), seed=5)
        framed((0, radar_y1 - 1, tray_x, H), 5, seed=6)
        framed((tray_x, radar_y1 - 1, W, strip_y1), 4, (22, 22, 25), seed=8)
        framed((tray_x, strip_y1 - 1, W, H), 6, (12, 12, 14), seed=9)
    for r in range(6):
        for k in range(3):
            x = u(TRAY[0] + WELL0[0] + k * PITCH[0]); y = u(TRAY[1] + WELL0[1] + r * PITCH[1])
            w, h = u(WELL[0]), u(WELL[1])
            fr = c.rrect(x - 1.5, y - 1.5, x + w + 1.5, y + h + 1.5, 2)
            (top, bot), cell = TH.get('grid', (((90, 90, 98), (40, 40, 44)), (2, 2, 3)))
            metal_plate(fr, top, bot, seed=r * 3 + k, b=.5)
            m = c.rrect(x, y, x + w, y + h, 1); c.paint(m, cell); c.inset(m, 1.5, lo=.9, hi=.25)
    x0, y0, x1, y1 = (u(TRAY[0] + TRACK[0]), u(TRAY[1] + TRACK[1]), u(TRAY[0] + TRACK[2]), u(TRAY[1] + TRACK[3]))
    tr = c.rrect(x0, y0, x1, y1, 3); c.paint(tr, (4, 4, 5)); c.inset(tr, 1.5, lo=.9, hi=.25)
    return c.image(NATIVE)


def scuffed(img, seed):
    """A control's plate lightly worn: scuffs and chipped bevels, so its icon and states stay readable."""
    return weathered(img, seed=seed, grit=0.45, scratches=0.4, chips=0.6, dents=0, grime=0)


def grid_mask(h, w):
    """1 over the build grid inside its panel frame, 0 elsewhere: paint and wear never touch it."""
    grid = np.zeros((h, w))
    t = 6 * K  # the build panel frame's width, as draw() frames it
    x0 = round(grid_x() * K) if TH.get('border') else round(TRAY[0] + t)
    grid[round(TRAY[1] + 1 + t):round(h - t), x0:round(w - t)] = 1
    return grid


def painted(body):
    """The frame in the theme's paint, the build grid left bare steel."""
    if not TH['paint']:
        return body
    a = np.asarray(body).astype(float)
    metal = np.clip((a[..., :3].max(axis=2) - 14) / 10, 0, 1) * a[..., 3] / 255
    well = np.zeros(metal.shape)
    if TH.get('ground'):
        f = round(8 * K)
        well[f:PIECES['radarbg'][3] - f, f:NATIVE[0] - f] = 1
    out = painted_metal(body, metal * (1 - grid_mask(*a.shape[:2])) * (1 - well), seed=11, ramp=TH['paint'],
                        rust=0.85)
    if TH.get('ground'):
        out = painted_metal(out, metal * well, seed=16, ramp=TH['ground'], rust=1.0)
    if TH.get('radar_trim'):
        out.alpha_composite(radar_trim())
    if TH.get('foot_brackets'):
        out.alpha_composite(brackets(W, H, ((1, -1), (-1, -1)), ell(t=TH.get('border', 12))))
    if TH.get('full_row'):
        cy = (PIECES['radarbg'][3] + 868) / 2
        x0, half = u(ROW_SLOT[0]), ROW_SLOT[1] / 2
        out.alpha_composite(brackets(W, H, ((1, 1),), [(x0, u(cy) - half), (W - x0, u(cy) - half),
                                                         (W - x0, u(cy) + half), (x0, u(cy) + half)]))
        for cx in (ROW_BOLT_X, NATIVE[0] - ROW_BOLT_X):
            d = dome(5, stops=TH['bolt'])
            d = d.resize((round(d.width * K), round(d.height * K)), Image.LANCZOS)
            out.alpha_composite(d, (round(cx - d.width / 2), round(cy - d.height / 2)))
    return out


def ell(arm=34, t=12):
    """An L-bracket's outline at a box's top-left corner, in units: arm long, t thick."""
    return [(0, 0), (arm, 0), (arm, t), (t, t), (t, arm), (0, arm)]


def brackets(w, h, corners, shape=None):
    """Dark steel brackets with black outlines on the given corners of a w x h unit box, as TS GDI braces its
    frames: shape (default ell()) drawn at the top-left and mirrored; corners are (sx, sy), 1 = left or top."""
    bc = Canvas(int(np.ceil(w)), int(np.ceil(h)))
    pts = shape or ell()

    def part(sx, sy):
        x0, y0 = (0 if sx > 0 else w), (0 if sy > 0 else h)
        return bc.poly([(x0 + sx * x, y0 + sy * y) for x, y in pts])
    plate = sum(part(sx, sy) for sx, sy in corners).clip(0, 1)
    grown = Image.fromarray((plate * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(2 * SS + 1))
    outline = np.asarray(grown).astype(float) / 255
    bc.paint(outline, (4, 5, 4))
    bc.paint(plate, bc.brushed(bc.vgrad(0, h, (78, 86, 84), (40, 46, 44)), amp=4, seed=17)); bc.bevel(plate, 1.2)
    size = (round(bc.w * K), round(bc.h * K))
    img = bc.image(size)
    img.putalpha(Image.fromarray((outline * 255).astype(np.uint8)).resize(size, Image.LANCZOS))
    return img.crop((0, 0, round(w * K), round(h * K)))


def radar_trim():
    """TS GDI's radar frame trim over its tan rail: a dark groove, a silver rim round the window and four matching
    L-brackets flush on the corners, covering the rail up to the rim."""
    ry1 = u(PIECES['radarbg'][3])
    tc = Canvas(W, H)
    ring = lambda o, i: np.clip(tc.rrect(o, o, W - o, ry1 - o, 2) - tc.rrect(i, i, W - i, ry1 - i, 2), 0, 1)  # noqa
    groove, rim, seam = ring(4.6, 5.8), ring(6.6, 8.0), ring(8.0, 8.6)
    tc.paint(groove, (6, 5, 3)); tc.paint(seam, (6, 5, 3))
    tc.paint(rim, tc.vgrad(0, ry1, (228, 234, 238), (140, 150, 158))); tc.bevel(rim, 0.5)
    img = tc.image(NATIVE)
    alpha = np.clip(groove + rim + seam, 0, 1)
    img.putalpha(Image.fromarray((alpha * 255).astype(np.uint8)).resize(NATIVE, Image.LANCZOS))
    corners = ((1, 1), (-1, 1), (1, -1), (-1, -1))
    img.alpha_composite(brackets(W, ry1, corners, ell(arm=RADAR_BRACKET[0], t=RADAR_BRACKET[1])))
    return img


def worn_body(body):
    """The frame heavily worn and the radar well faintly; the build grid inside its frame stays clean, as TS
    keeps it. Chips only on the thick frame edges, never the grid's thin lines."""
    a = np.asarray(body).astype(float)
    h, w = a.shape[:2]
    grid = grid_mask(h, w)
    metal = (a[..., :3].max(axis=2) > 14) * a[..., 3] / 255 * (1 - grid)
    m = Image.fromarray((metal * 255).astype(np.uint8))
    thick = np.asarray(m.filter(ImageFilter.MinFilter(9)).filter(ImageFilter.MaxFilter(9))).astype(float) / 255
    img = weathered(body, metal, seed=31, edges=edge_band(thick, 4), grime_rgb=TH['grime'])
    return weathered(img, (1 - metal) * (1 - grid), seed=32, grit=0.5, scratches=0.35, chips=0, dents=0, grime=0.4,
                     grime_rgb=TH['grime'])


def bolted(body):
    """The theme's bolts at the radar frame's corners and edge middles and the build panel's corners."""
    out = body.copy()
    d = dome(5, socket=True, stops=TH['bolt'])
    d = d.resize((round(d.width * K / 2), round(d.height * K / 2)), Image.LANCZOS)
    f, ry1, x1 = 8 * K / 2, PIECES['radarbg'][3], NATIVE[0]
    for bx, by in ((f, f), (x1 - f, f), (f, ry1 - f), (x1 - f, ry1 - f), (x1 / 2, f), (x1 / 2, ry1 - f),
                   (TRAY[0] + 6, TRAY[1] + 3), (x1 - 6, TRAY[1] + 3), (TRAY[0] + 6, NATIVE[1] - 12),
                   (x1 - 6, NATIVE[1] - 12)):
        out.alpha_composite(d, (round(bx - d.width / 2), round(by - d.height / 2)))
    return out


A = atlas_regions(['UI_SIDEBAR_BUTTON_MAP_ON', 'UI_SIDEBAR_BUTTON_REPAIR_ON', 'UI_SIDEBAR_BUTTON_SELL_ON',
                   'UI_SIDEBAR_PLAYERBUTTON_OFF', 'UI_SIDEBAR_MENUBUTTON_OFF', 'UI_SIDEBAR_PINGBUTTON_OFF',
                   'UI_MISSIONSELECT_SCROLLBAR_01_FILL', 'UI_RA_SIDEBAR_BUTTON_MAP_ON', 'UI_RA_SIDEBAR_BUTTON_MAP_OFF'])
GLOBE = (59.5, 59, 42.5)  # the globe's centre and radius in Remastered's RA map button art, px


def scaled(ic, h):
    return ic.resize((max(1, round(ic.width * h / ic.height)), h), Image.LANCZOS)


def tinted(mask, value, tint):
    """An RGBA icon from an alpha mask and a brightness map, coloured tint."""
    out = np.zeros(mask.shape + (4,), np.uint8)
    for k in range(3):
        out[..., k] = np.clip(value * tint[k], 0, 255)
    out[..., 3] = np.clip(mask * 255, 0, 255)
    return Image.fromarray(out, 'RGBA')


def hd_icon(name, tint, h):
    """Remastered's HD icon on an action button (its green pixels), recoloured to tint."""
    c = np.asarray(A[f'UI_SIDEBAR_BUTTON_{name}_ON'].crop((30, 6, 230, 72))).astype(float)
    r, g, b = c[..., 0], c[..., 1], c[..., 2]
    m = np.clip(((g - np.maximum(r, b)) - 20) / 40, 0, 1)
    ys, xs = np.nonzero(m > 0.2)
    box = (slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1))
    return scaled(tinted(m[box], np.clip(g[box] / 255 * 1.3, 0.45, 1), tint), h)


def square_icon(src, tint, h):
    """The Player, Menu or Ping glyph (its bright pixels), recoloured to tint."""
    c = np.asarray(A[src].crop((14, 12, 62, 57))).astype(float)
    lum = 0.3 * c[..., 0] + 0.59 * c[..., 1] + 0.11 * c[..., 2]
    m = (((c[..., 1] > c[..., 0] + 30) & (c[..., 1] > c[..., 2] + 20)) | (lum > np.median(lum) + 45)) & (c[..., 3] > 40)
    ic = tinted(m.astype(float), np.clip(lum / max(lum[m].max(), 1), 0.4, 1), tint)
    return scaled(ic.crop(ic.getbbox()), h)


def globe_icon(tint, h):
    """Remastered's RA globe cut from its map button, in colour or, for the disabled look, its grey copy, with a
    dark outline; h px across."""
    state = 'OFF' if tint == TH['tints']['disabled'] else 'ON'
    cx, cy, r = GLOBE
    art = A[f'UI_RA_SIDEBAR_BUTTON_MAP_{state}'].crop((round(cx - r - 2), round(cy - r - 2), round(cx + r + 2),
                                                       round(cy + r + 2)))
    n = art.width * SS
    disc, ring = (Image.new('L', (n, n), 0) for _ in range(2))
    ImageDraw.Draw(ring).ellipse((0, 0, n - 1, n - 1), fill=255)
    ImageDraw.Draw(disc).ellipse((2.6 * SS, 2.6 * SS, n - 2.6 * SS, n - 2.6 * SS), fill=255)
    out = Image.new('RGBA', art.size, (16, 13, 8, 255))
    out.putalpha(ring.resize(art.size, Image.LANCZOS))
    globe = art.copy(); globe.putalpha(disc.resize(art.size, Image.LANCZOS))
    out.alpha_composite(globe)
    return out.resize((h, h), Image.LANCZOS)


def bolt_icon(tint, h):
    w = round(h * 0.7)
    edge = bolt_mask((w, h), (0, 0, w, h), grow=1.5); body = bolt_mask((w, h), (0, 0, w, h))
    img = Image.new('RGBA', (w, h), (20, 14, 14, 0)); img.putalpha(edge)
    top = Image.new('RGBA', (w, h), tint + (0,)); top.putalpha(body); img.alpha_composite(top)
    return img


def dimmed(img, f):
    a = np.asarray(img).astype(float); a[..., :3] *= f
    return Image.fromarray(a.astype(np.uint8), 'RGBA')


def rimmed(img, rgb, t=3, only=False):
    """img with a glowing rim of rgb; with only, the rim alone on transparency."""
    out = Image.new('RGBA', img.size) if only else img.copy()
    d = ImageDraw.Draw(out); w, h = out.size
    r = TH['plate']['radius'] * K if 'radius' in TH['plate'] else min(12, h * .18)
    for i in range(t):
        d.rounded_rectangle([i, i, w - 1 - i, h - 1 - i], radius=max(1, r - i), outline=rgb + (255 - 60 * i,))
    return out


def stone_tile(w, h, lit):
    """A TS GDI button tile w x h units at K px a unit: mottled slate, or gold when lit, with a broad bevel lit
    from the upper left and a dark outline."""
    tc = Canvas(w, h)
    outer = tc.rrect(0, 0, w, h, 1); tc.paint(outer, (8, 9, 10))
    body = tc.rrect(1.2, 1.2, w - 1.2, h - 1.2, 0.6)
    top, bot = TH['plate']['lit'] if lit else TH['plate']['body']
    tc.paint(body, tc.vgrad(1.2, h - 1.2, top, bot)); tc.bevel(body, 2.4, hi=.5, lo=.7, soft=.3)
    size = (round(w * K), round(h * K))
    img = tc.image(size)
    a = np.asarray(img).astype(float)
    rng = np.random.default_rng(w * 13 + h + lit)
    grain = 1 + 0.5 * (fractal(size, (16, 6, 2), rng) - 0.5) + 0.12 * rng.normal(0, 1, size[::-1])
    a[..., :3] = np.clip(a[..., :3] * grain[..., None], 0, 255)
    a[..., 3] = np.asarray(Image.fromarray((outer * 255).astype(np.uint8)).resize(size, Image.LANCZOS))
    return Image.fromarray(a.astype(np.uint8), 'RGBA')


def metallic(icon, tint):
    """icon's shape as shaded metal of tint, lit from the upper left with a dark outline, as TS GDI's icons."""
    m = np.asarray(icon).astype(float)[..., 3] / 255
    pad = 3
    m = np.pad(m, pad)
    h, w = m.shape
    soft = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(
        ImageFilter.GaussianBlur(max(1.5, h * 0.05)))).astype(float) / 255
    gy, gx = np.gradient(soft)
    light = np.clip(-(gx + gy) * max(h, w) * 0.18, -1, 1)
    v = np.clip(0.58 + 0.42 * light + 0.22 * (0.5 - np.linspace(0, 1, h)[:, None]), 0, 1)
    t = np.asarray(tint, float)
    stops = np.array([t * 0.28, t * 0.7, t, np.minimum(255, t * 1.15 + 70)])
    xs = np.linspace(0, 1, len(stops))
    rgb = np.stack([np.interp(v, xs, stops[:, k]) for k in range(3)], -1)
    edge = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5 if h > 70 else 3))).astype(float) / 255
    out = np.zeros((h, w, 4))
    out[..., :3] = rgb * m[..., None] + np.array([16, 13, 8]) * (1 - m[..., None])
    out[..., 3] = np.maximum(m, edge) * 255
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), 'RGBA')


def silvered(tint):
    """tint's brightness as chrome, for TS GDI's wrench."""
    lum = 0.3 * tint[0] + 0.59 * tint[1] + 0.11 * tint[2]
    return tuple(min(255, round(lum * f)) for f in (0.96, 1.0, 1.04))


def control(tex, units, lit, icon=None, rim=0, rim_only=False, wear=None):
    """A vector plate units big, drawn at K px a unit, centred on a transparent texture tex big, icon on top;
    rim px of the theme's glow round the plate, or with rim_only the glow alone; wear, a seed, scuffs the plate."""
    p = stone_tile(*units, lit) if TH.get('stone') else plate(*units, lit=lit, scale=K, look=TH['plate'])
    if wear is not None:
        p = scuffed(p, wear)
    if icon is not None:
        p.alpha_composite(icon, ((p.width - icon.width) // 2, (p.height - icon.height) // 2))
    if rim:
        p = rimmed(p, TH['glow'], rim, only=rim_only)
    img = Image.new('RGBA', tex)
    img.alpha_composite(p, ((tex[0] - p.width) // 2, (tex[1] - p.height) // 2))
    return img


# Every control's look per state: lit plate, hover rim, brightness; the icon tint is the theme's for the state.
LOOKS = {
    'enabled': (False, 0, 1.0),
    'hover': (False, HOVER_RIM, 1.0),
    'pressed': (True, 0, 0.8),
    'selected': (True, 0, 1.0),
    'disabled': (False, 0, 0.55),
}


def styled(look, tex=None, units=None, icon=None, wear=None):
    """A control drawn in LOOKS[look]: icon(tint) on a plate units big in a tex texture, or with no plate the icon
    alone, so the launcher's separate tab icons dim and light exactly as the plates' icons do."""
    (lit, rim, bright), tint = LOOKS[look], TH['tints'][look]
    art = icon(tint) if icon else None
    img = control(tex, units, lit, art, rim=rim, wear=wear) if tex else art
    return dimmed(img, bright) if bright != 1.0 else img


def action_states(name, wear=None):
    """{state: texture} for one Repair / Sell / Power / Map plate; wear, a seed, scuffs every state alike."""
    tex, units = TH.get('action_plate', (PLATE_TEX, PLATE_UNITS))
    h = round(units[1] * K * 0.6)
    icon = (lambda t: bolt_icon(t, h)) if name == 'POWER' else (lambda t: hd_icon(name, t, h))
    if TH.get('stone') and name == 'MAP':
        icon = lambda t: globe_icon(t, round(units[1] * K * 0.74))  # noqa: E731
    elif TH.get('stone'):
        flat, colour = icon, (silvered if name == 'REPAIR' else (lambda t: t))
        icon = lambda t: metallic(flat(t), colour(t))  # noqa: E731
    looks = {'ON': 'enabled', 'HOVER': 'hover', 'PRESS': 'pressed', 'PRESSED': 'selected', 'OFF': 'disabled'}
    return {state: styled(look, tex, units, icon, wear) for state, look in looks.items()}


def tab_states(wear=None):
    """The tab plate under the launcher's icon, in the same looks, and the pulse rim alone."""
    looks = {'ENABLED': 'enabled', 'HOVER': 'hover', 'HIGHLIGHTED': 'selected', 'PRESS': 'pressed',
             'DISABLED': 'disabled'}
    out = {state: styled(look, TAB_TEX, TAB_UNITS, wear=wear) for state, look in looks.items()}
    out['PULSE'] = control(TAB_TEX, TAB_UNITS, False, rim=5, rim_only=True)
    return out


def square_states(src, wear=None):
    """{state: texture} for one header square: Player, Menu or Ping."""
    icon = lambda t: square_icon(src, t, round(SQUARE_UNITS[1] * K * .5))  # noqa: E731
    return {state: styled(look, SQUARE_TEX, SQUARE_UNITS, icon, wear)
            for state, look in (('OFF', 'enabled'), ('HOVER', 'hover'), ('PRESS', 'pressed'))}


def header():
    """The credits strip as the mockup draws it: a steel bar between two raised end blocks with red jewels, the
    credits well where TD's text sits, and the theme's accent line across the bar beneath it."""
    w, h = round(HEADER[0] / K), HEADER[1] / K
    hc = Canvas(w, round(h), (0, 0, 0))

    def steel(m, top, bot, seed, b):
        hc.paint(m, hc.brushed(hc.vgrad(0, round(2085 / K), top, bot), amp=3, seed=seed)); hc.bevel(m, b)
    if not TH.get('end_blocks', True):
        steel(hc.rrect(0, 0, w, h, 3), (44, 44, 50), (16, 16, 18), 7, 1.3)
    else:
        steel(hc.rrect(20, 1, w - 20, h - 1, 3), (44, 44, 50), (16, 16, 18), 7, 1.2)
    if TH['line']:
        x0 = TH.get('line_x0', 34)
        ch = hc.rrect(x0, h - 8, w - 34, h - 2, 2); hc.paint(ch, (8, 4, 4)); hc.inset(ch, 1.0)
        hc.glow_line(x0 + 3, h - 6.5, w - 37, h - 3.5, 3, TH['line'][0], glow=2.5, core_rgb=TH['line'][1])
    for x0 in (0, w - 30) if TH.get('end_blocks', True) else ():
        steel(hc.rrect(x0, 0, x0 + 30, h, 4), (64, 64, 72), (24, 24, 28), 11 + x0, 1.3)
    well = hc.rrect(*TH.get('credits_well', CREDITS_WELL), 3); hc.paint(well, (5, 5, 6)); hc.inset(well, 1.6, lo=.9, hi=.3)
    img = hc.image(HEADER)
    if TH['paint']:
        a = np.asarray(img).astype(float)
        steel = (a[..., :3].max(axis=2) - a[..., :3].min(axis=2) < 25) & (a[..., :3].max(axis=2) > 14)
        img = painted_metal(img, steel * a[..., 3] / 255, seed=12, ramp=TH['paint'], rust=0.85)
    for cx in (15, w - 15):
        d = dome(7, stops=TH['bolt'])
        d = d.resize((round(d.width * K), round(d.height * K)), Image.LANCZOS)
        img.alpha_composite(d, (round(cx * K - d.width / 2), round((h / 2 - 2) * K - d.height / 2)))
    return img


def tab_icons():
    """Each tab's icon in the launcher's three states, in the plates' looks: OFF when the tab is disabled, ON when
    enabled, BRIGHT when selected, from TD's icons at their sizes."""
    out = {}
    for tab in ('STRUCTURE', 'INFANTRY', 'VEHICLES', 'SUPERS'):
        src = atlas_regions([f'UI_SIDEBAR_TABICON_{tab}_{s}' for s in ('OFF', 'ON', 'BRIGHT')])
        on = np.asarray(src[f'UI_SIDEBAR_TABICON_{tab}_ON']).astype(float)
        shape = lambda t: tinted(on[..., 3] / 255, np.clip(on[..., 1] / 255 * 1.15, 0.5, 1), t)  # noqa: E731
        if TH.get('stone'):
            flat = shape
            shape = lambda t: metallic(flat(t), t).resize(flat(t).size, Image.LANCZOS)  # noqa: E731
        for state, look in (('OFF', 'disabled'), ('ON', 'enabled'), ('BRIGHT', 'selected')):
            stock = src[f'UI_SIDEBAR_TABICON_{tab}_{state}']
            icon = styled(look, icon=shape)
            img = Image.new('RGBA', stock.size)
            img.alpha_composite(icon, ((stock.width - icon.width) // 2, 0))
            out[f'{TH["tabicon"]}_SIDEBAR_TABICON_{tab}_{state}'] = img
    return out


def pips():
    """The power bar's segments as the mockup's bevelled bars with a gap between: the filled one grey, so the
    launcher's green, yellow and red tint still shows the power state, the empty one the mockup's dark pip. The
    launcher draws the texture turned a quarter, its x along the bar, and squeezes each into its segment."""
    size = (28, 44)
    out = {}
    for name, top, bot in (('FILLED', (255, 255, 255), (118, 118, 118)), ('EMPTY', (68, 63, 56), (22, 20, 17))):
        a = np.zeros(size[::-1] + (4,), np.uint8)
        x0, x1, y0, y1 = 5, 23, 1, 43  # the pip takes 18 of the 28 along the bar, the mockup's 5 in 8
        for x in range(x0, x1):
            t = (x - x0) / (x1 - x0 - 1)
            a[y0:y1, x, :3] = [round(p + (q - p) * t) for p, q in zip(top, bot)]
        a[y0:y1, x0, :3] = [min(255, v + 30) for v in top]
        a[y0, x0:x1, :3] = (a[y0, x0:x1, :3] * .6).astype(np.uint8)
        a[y1 - 1, x0:x1, :3] = (a[y1 - 1, x0:x1, :3] * .6).astype(np.uint8)
        a[y0:y1, x0:x1, 3] = 255
        out[f'{TH["prefix"]}_POWERSEGMENT_{name}'] = Image.fromarray(a, 'RGBA')
    return out


def power_backdrop():
    """The power bar's backdrop: a framed steel column round a sunk window for the game's segments."""
    w, h = round(POWERBG[0] / K), round(POWERBG[1] / K)
    pc = Canvas(w, h, (0, 0, 0))
    m = pc.rrect(0, 0, w, h, 3)
    pc.paint(m, pc.brushed(pc.vgrad(0, h, (58, 58, 64), (26, 26, 30)), amp=3, seed=6)); pc.bevel(m, 1.3)
    win = pc.rrect(5, 5, w - 5, h - 5, 2); pc.paint(win, (4, 4, 5)); pc.inset(win, 2.0, lo=.9, hi=.25)
    img = pc.image(POWERBG)
    if TH['paint']:
        img = painted_metal(img, seed=13, ramp=TH['paint'], rust=0.85)
    return img


def scroll_fill():
    """The build list's scroll thumb, TD's green bar recoloured in the theme's accent by brightness."""
    c = np.asarray(A['UI_MISSIONSELECT_SCROLLBAR_01_FILL']).astype(float)
    lum = c[..., :3].max(axis=2) / 255
    out = c.copy()
    for k, f in enumerate(TH['scroll']):
        out[..., k] = np.clip(lum * 255 * f, 0, 255)
    return Image.fromarray(out.astype(np.uint8), 'RGBA')


def worn_header(head):
    """The header worn on its steel only: the accent line, jewels and credits well stay clean, as they are lit,
    and the wear fades out round the credits well so the number reads on clean steel."""
    a = np.asarray(head).astype(float)
    red = TH['accent'](a[..., 0], a[..., 1], a[..., 2])
    x0, y0, x1, y1 = (round(v * K) for v in TH.get('credits_well', CREDITS_WELL))
    clean = Image.new('L', head.size, 0)
    ImageDraw.Draw(clean).rectangle((x0 - 8, y0 - 6, x1 + 8, y1 + 6), fill=255)
    near = np.asarray(clean.filter(ImageFilter.GaussianBlur(6))).astype(float) / 255
    steel = (a[..., 3] / 255) * ~red * (1 - near)
    return weathered(head, steel, seed=21, grit=0.9, scratches=0.8, chips=0.6, dents=0.4, grime=0.7,
                     grime_rgb=TH['grime'])


def textures(worn=True, theme='nod'):
    """{texture file stem: image} for everything a TS sidebar in theme draws of its own, with its battle wear
    unless worn is False; icons, pips and the build grid are never worn."""
    global TH, PIECES
    TH = THEMES[theme]
    PIECES = pieces(TH.get('radar_foot', 763))
    pre = TH['prefix']
    body, head, power = painted(draw()), header(), power_backdrop()
    if worn:
        body, head = worn_body(body), worn_header(head)
        body = bolted(body) if TH.get('frame_bolts', True) else body
        power = weathered(power, seed=41, dents=0.3, grime_rgb=TH['grime'])
    if TH.get('border'):
        pw = round(grid_x() * K)
        power = body.crop((0, 868, pw, NATIVE[1])).resize((pw, POWERBG[1]), Image.LANCZOS)
    seed = (lambda n: n) if worn else (lambda n: None)
    out = {f'{pre}_SIDEBAR_{n.upper()}': body.crop(box) for n, box in PIECES.items()}
    out[f'{pre}_SIDEBAR_TOPBUTTON'] = head
    out[f'{pre}_SIDEBAR_POWERBG'] = power
    out[f'{pre}_SCROLLBAR_FILL'] = scroll_fill()
    out.update(tab_icons())
    out.update(pips())
    for i, name in enumerate(('REPAIR', 'SELL', 'POWER', 'MAP')):
        for state, img in action_states(name, seed(60 + i)).items():
            out[f'TF_UI_SIDEBAR_BUTTON_{name}{TH["button"]}_{state}'] = img
    for state, img in tab_states(seed(70)).items():
        out[f'{pre}_TABBUTTON_{state}'] = img
    for i, (which, src) in enumerate((('PLAYER', 'UI_SIDEBAR_PLAYERBUTTON_OFF'), ('MENU', 'UI_SIDEBAR_MENUBUTTON_OFF'),
                                      ('PING', 'UI_SIDEBAR_PINGBUTTON_OFF'))):
        for state, img in square_states(src, seed(50 + i)).items():
            out[f'{pre}_SIDEBAR_{which}BUTTON_{state}'] = img
    return out


def main(argv):
    """Writes each TS side's pieces as DDS, or with --preview TS Nod's small pieces as a PNG."""
    made = textures()
    if '--preview' in argv:
        small = [img for name, img in made.items() if img.size[1] < 200]
        sheet = Image.new('RGBA', (900, 1000), (40, 40, 44, 255)); x = y = row = 0
        for img in small:
            if x + img.width > 900:
                x, y, row = 0, y + row + 6, 0
            sheet.alpha_composite(img, (x, y)); x += img.width + 6; row = max(row, img.height)
        sheet.save(argv[argv.index('--preview') + 1])
        return
    made.update(textures(theme='gdi'))
    for name, img in made.items():
        with open(os.path.join(OUT, name + '.DDS'), 'wb') as f:
            f.write(dds_bytes(img))
    print('wrote', len(made), 'textures')


if __name__ == '__main__':
    main(sys.argv[1:])
