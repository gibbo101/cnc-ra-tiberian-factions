#!/usr/bin/env python3
"""Probe: TS Nod's whole sidebar drawn in vector from the approved mockup, at the scene's native sizes.

Writes the backgrounds over ts_sidebar_art.py's and the header, action plates, tabs, tab icons, header buttons,
power backdrop and segments, and scroll thumb that TS Nod's own texture sets, sub-scenes and tab-icon prefix name
(bui_hud_ts_build.py, gui_texturesets_build.py, TF_Patch_ClientG_Tab_Prefix).
Usage: ts_nod_sidebar_vector.py [--preview OUT.png]
License: GPL v3.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
from hd_frame import Canvas, plate  # noqa: E402
from hd_pieces import dome  # noqa: E402
from hd_wear import edge_band, weathered  # noqa: E402
from power_button_art import OUT, atlas_regions, bolt_mask  # noqa: E402
from title_logo_build import dds_bytes  # noqa: E402

NATIVE = (868, 2085)  # the sidebar body under the header, in texture pixels
K = 868 / 422  # texture pixels per mockup unit; the mockup is drawn in units
W, H = 422, round(NATIVE[1] / K)
# Pieces: texture name -> its box in texture pixels, as the scene's quads place them.
PIECES = {
    'radarbg': (0, 0, 868, 763),
    'sellrepairbg': (0, 761, 868, 868),
    'buildbarbg': (81, 867, 868, 2079),
}
TRAY = (81, 867)  # the build panel's origin; TD's wells and scroll track below are measured on its own texture
WELL0, WELL, PITCH = (34, 112), (231, 173), (235, 177.6)
TRACK = (741, 114, 758, 1174)
RED_JEWEL = [(70, 6, 4), (165, 18, 12), (220, 40, 28), (255, 130, 100)]
SILVER, LIT, DIM, BRIGHT = (205, 205, 215), (255, 250, 248), (120, 115, 115), (250, 250, 255)
NOD_GLOW = (235, 45, 35)
HOVER_RIM = 3  # px of Nod's glow round every hovered button, plate, tab or header button alike
# Each control's texture size and its drawn plate inside it, in mockup units (TD's art fills the same share).
PLATE_TEX, PLATE_UNITS = (188, 78), (84, 33)
TAB_TEX, TAB_UNITS = (187, 87), (80, 34)
SQUARE_TEX, SQUARE_UNITS = (76, 69), (31, 28)
HEADER = (868, 82)
CREDITS_WELL = (43, 4, 227, 82 / K - 10.5)  # the header's credits well, in mockup units
POWERBG = (82, 1212)


def u(px):
    return px / K


c = Canvas(W, H, (0, 0, 0))


def metal_plate(m, top=(44, 44, 50), bot=(18, 18, 21), seed=1, b=1.2):
    c.paint(m, c.brushed(c.vgrad(0, H, top, bot), amp=3, seed=seed)); c.bevel(m, b)


def framed(box, t, inner=(4, 4, 5), seed=1, top=(58, 58, 64), bot=(26, 26, 30)):
    """A bevelled steel frame t units wide round box, its inside sunk; returns the inside."""
    x0, y0, x1, y1 = box
    metal_plate(c.rrect(x0, y0, x1, y1, 3), top, bot, seed=seed, b=1.3)
    ins = (x0 + t, y0 + t, x1 - t, y1 - t); m = c.rrect(*ins, 2)
    c.paint(m, inner); c.inset(m, 2.0, lo=.9, hi=.25)
    return ins


def draw():
    """The frame on the whole sidebar body, in mockup units."""
    radar_y1, strip_y1, tray_x = u(763), u(868), u(TRAY[0])
    framed((0, 0, W, radar_y1), 8, (3, 3, 4), seed=5)
    framed((0, radar_y1 - 1, tray_x, H), 5, seed=6)
    framed((tray_x, radar_y1 - 1, W, strip_y1), 4, (22, 22, 25), seed=8)
    framed((tray_x, strip_y1 - 1, W, H), 6, (12, 12, 14), seed=9)
    for r in range(6):
        for k in range(3):
            x = u(TRAY[0] + WELL0[0] + k * PITCH[0]); y = u(TRAY[1] + WELL0[1] + r * PITCH[1])
            w, h = u(WELL[0]), u(WELL[1])
            fr = c.rrect(x - 1.5, y - 1.5, x + w + 1.5, y + h + 1.5, 2)
            metal_plate(fr, (90, 90, 98), (40, 40, 44), seed=r * 3 + k, b=.5)
            m = c.rrect(x, y, x + w, y + h, 1); c.paint(m, (2, 2, 3)); c.inset(m, 1.5, lo=.9, hi=.25)
    x0, y0, x1, y1 = (u(TRAY[0] + TRACK[0]), u(TRAY[1] + TRACK[1]), u(TRAY[0] + TRACK[2]), u(TRAY[1] + TRACK[3]))
    tr = c.rrect(x0, y0, x1, y1, 3); c.paint(tr, (4, 4, 5)); c.inset(tr, 1.5, lo=.9, hi=.25)
    return c.image(NATIVE)


def scuffed(img, seed):
    """A control's plate lightly worn: scuffs and chipped bevels, so its icon and states stay readable."""
    return weathered(img, seed=seed, grit=0.45, scratches=0.4, chips=0.6, dents=0, grime=0)


def worn_body(body):
    """The frame heavily worn and the radar well faintly; the build grid inside its frame stays clean, as TS
    keeps it. Chips only on the thick frame edges, never the grid's thin lines."""
    a = np.asarray(body).astype(float)
    h, w = a.shape[:2]
    grid = np.zeros((h, w))
    t = 6 * K  # the build panel frame's width, as draw() frames it
    grid[round(TRAY[1] + 1 + t):round(h - t), round(TRAY[0] + t):round(w - t)] = 1
    metal = (a[..., :3].max(axis=2) > 14) * a[..., 3] / 255 * (1 - grid)
    m = Image.fromarray((metal * 255).astype(np.uint8))
    thick = np.asarray(m.filter(ImageFilter.MinFilter(9)).filter(ImageFilter.MaxFilter(9))).astype(float) / 255
    img = weathered(body, metal, seed=31, edges=edge_band(thick, 4))
    return weathered(img, (1 - metal) * (1 - grid), seed=32, grit=0.5, scratches=0.35, chips=0, dents=0, grime=0.4)


def bolted(body):
    """Nod's red bolts at the radar frame's corners and edge middles and the build panel's corners."""
    out = body.copy()
    d = dome(5, socket=True, stops=RED_JEWEL)
    d = d.resize((round(d.width * K / 2), round(d.height * K / 2)), Image.LANCZOS)
    f, ry1, x1 = 8 * K / 2, PIECES['radarbg'][3], NATIVE[0]
    for bx, by in ((f, f), (x1 - f, f), (f, ry1 - f), (x1 - f, ry1 - f), (x1 / 2, f), (x1 / 2, ry1 - f),
                   (TRAY[0] + 6, TRAY[1] + 3), (x1 - 6, TRAY[1] + 3), (TRAY[0] + 6, NATIVE[1] - 12),
                   (x1 - 6, NATIVE[1] - 12)):
        out.alpha_composite(d, (round(bx - d.width / 2), round(by - d.height / 2)))
    return out


A = atlas_regions(['UI_SIDEBAR_BUTTON_MAP_ON', 'UI_SIDEBAR_BUTTON_REPAIR_ON', 'UI_SIDEBAR_BUTTON_SELL_ON',
                   'UI_SIDEBAR_PLAYERBUTTON_OFF', 'UI_SIDEBAR_MENUBUTTON_OFF', 'UI_SIDEBAR_PINGBUTTON_OFF',
                   'UI_MISSIONSELECT_SCROLLBAR_01_FILL'])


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
    d = ImageDraw.Draw(out); w, h = out.size; r = min(12, h * .18)
    for i in range(t):
        d.rounded_rectangle([i, i, w - 1 - i, h - 1 - i], radius=max(1, r - i), outline=rgb + (255 - 60 * i,))
    return out


def control(tex, units, lit, icon=None, rim=0, rim_only=False, wear=None):
    """A vector plate units big, drawn at K px a unit, centred on a transparent texture tex big, icon on top;
    rim px of Nod's glow round the plate, or with rim_only the glow alone; wear, a seed, scuffs the plate."""
    p = plate(*units, lit=lit, scale=K)
    if wear is not None:
        p = scuffed(p, wear)
    if icon is not None:
        p.alpha_composite(icon, ((p.width - icon.width) // 2, (p.height - icon.height) // 2))
    if rim:
        p = rimmed(p, NOD_GLOW, rim, only=rim_only)
    img = Image.new('RGBA', tex)
    img.alpha_composite(p, ((tex[0] - p.width) // 2, (tex[1] - p.height) // 2))
    return img


# Every control's look per state: icon tint, lit (red) plate, hover rim, brightness.
LOOKS = {
    'enabled': (SILVER, False, 0, 1.0),
    'hover': (BRIGHT, False, HOVER_RIM, 1.0),
    'pressed': (LIT, True, 0, 0.8),
    'selected': (LIT, True, 0, 1.0),
    'disabled': (DIM, False, 0, 0.55),
}


def styled(look, tex=None, units=None, icon=None, wear=None):
    """A control drawn in LOOKS[look]: icon(tint) on a plate units big in a tex texture, or with no plate the icon
    alone, so the launcher's separate tab icons dim and light exactly as the plates' icons do."""
    tint, lit, rim, bright = LOOKS[look]
    art = icon(tint) if icon else None
    img = control(tex, units, lit, art, rim=rim, wear=wear) if tex else art
    return dimmed(img, bright) if bright != 1.0 else img


def action_states(name, wear=None):
    """{state: texture} for one Repair / Sell / Power / Map plate; wear, a seed, scuffs every state alike."""
    h = round(PLATE_UNITS[1] * K * 0.6)
    icon = (lambda t: bolt_icon(t, h)) if name == 'POWER' else (lambda t: hd_icon(name, t, h))
    looks = {'ON': 'enabled', 'HOVER': 'hover', 'PRESS': 'pressed', 'PRESSED': 'selected', 'OFF': 'disabled'}
    return {state: styled(look, PLATE_TEX, PLATE_UNITS, icon, wear) for state, look in looks.items()}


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
    credits well where TD's text sits, and Nod's red line across the bar beneath it."""
    w, h = round(HEADER[0] / K), HEADER[1] / K
    hc = Canvas(w, round(h), (0, 0, 0))

    def steel(m, top, bot, seed, b):
        hc.paint(m, hc.brushed(hc.vgrad(0, round(2085 / K), top, bot), amp=3, seed=seed)); hc.bevel(m, b)
    steel(hc.rrect(20, 1, w - 20, h - 1, 3), (44, 44, 50), (16, 16, 18), 7, 1.2)
    ch = hc.rrect(34, h - 8, w - 34, h - 2, 2); hc.paint(ch, (8, 4, 4)); hc.inset(ch, 1.0)
    hc.glow_line(37, h - 6.5, w - 37, h - 3.5, 3, (215, 22, 16), glow=2.5)
    for x0 in (0, w - 30):
        steel(hc.rrect(x0, 0, x0 + 30, h, 4), (64, 64, 72), (24, 24, 28), 11 + x0, 1.3)
    well = hc.rrect(*CREDITS_WELL, 3); hc.paint(well, (5, 5, 6)); hc.inset(well, 1.6, lo=.9, hi=.3)
    img = hc.image(HEADER)
    for cx in (15, w - 15):
        d = dome(7, stops=RED_JEWEL)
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
        for state, look in (('OFF', 'disabled'), ('ON', 'enabled'), ('BRIGHT', 'selected')):
            stock = src[f'UI_SIDEBAR_TABICON_{tab}_{state}']
            icon = styled(look, icon=shape)
            img = Image.new('RGBA', stock.size)
            img.alpha_composite(icon, ((stock.width - icon.width) // 2, 0))
            out[f'TF_TN_SIDEBAR_TABICON_{tab}_{state}'] = img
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
        out[f'TF_TSNOD_POWERSEGMENT_{name}'] = Image.fromarray(a, 'RGBA')
    return out


def power_backdrop():
    """The power bar's backdrop: a framed steel column round a sunk window for the game's segments."""
    w, h = round(POWERBG[0] / K), round(POWERBG[1] / K)
    pc = Canvas(w, h, (0, 0, 0))
    m = pc.rrect(0, 0, w, h, 3)
    pc.paint(m, pc.brushed(pc.vgrad(0, h, (58, 58, 64), (26, 26, 30)), amp=3, seed=6)); pc.bevel(m, 1.3)
    win = pc.rrect(5, 5, w - 5, h - 5, 2); pc.paint(win, (4, 4, 5)); pc.inset(win, 2.0, lo=.9, hi=.25)
    return pc.image(POWERBG)


def scroll_fill():
    """The build list's scroll thumb, TD's green bar recoloured Nod red by brightness."""
    c = np.asarray(A['UI_MISSIONSELECT_SCROLLBAR_01_FILL']).astype(float)
    lum = c[..., :3].max(axis=2) / 255
    out = c.copy()
    out[..., 0] = np.clip(lum * 255 * 1.05, 0, 255); out[..., 1] = lum * 40; out[..., 2] = lum * 30
    return Image.fromarray(out.astype(np.uint8), 'RGBA')


def worn_header(head):
    """The header worn lightly on its steel only: the red line, jewels and credits well stay clean, as they are lit,
    and the wear fades out round the credits well so the number reads on clean steel."""
    a = np.asarray(head).astype(float)
    red = (a[..., 0] > 70) & (a[..., 0] > a[..., 1] * 1.8)
    x0, y0, x1, y1 = (round(v * K) for v in CREDITS_WELL)
    clean = Image.new('L', head.size, 0)
    ImageDraw.Draw(clean).rectangle((x0 - 8, y0 - 6, x1 + 8, y1 + 6), fill=255)
    near = np.asarray(clean.filter(ImageFilter.GaussianBlur(6))).astype(float) / 255
    steel = (a[..., 3] / 255) * ~red * (1 - near)
    return weathered(head, steel, seed=21, grit=0.9, scratches=0.8, chips=0.6, dents=0.4, grime=0.7)


def textures(worn=True):
    """{texture file stem: image} for everything TS Nod's sidebar draws of its own, with its battle wear unless
    worn is False; icons, pips and the build grid are never worn."""
    body, head, power = draw(), header(), power_backdrop()
    if worn:
        body, head, power = bolted(worn_body(body)), worn_header(head), weathered(power, seed=41, dents=0.3)
    seed = (lambda n: n) if worn else (lambda n: None)
    out = {f'TF_TSNOD_SIDEBAR_{n.upper()}': body.crop(box) for n, box in PIECES.items()}
    out['TF_TSNOD_SIDEBAR_TOPBUTTON'] = head
    out['TF_TSNOD_SIDEBAR_POWERBG'] = power
    out['TF_TSNOD_SCROLLBAR_FILL'] = scroll_fill()
    out.update(tab_icons())
    out.update(pips())
    for i, name in enumerate(('REPAIR', 'SELL', 'POWER', 'MAP')):
        for state, img in action_states(name, seed(60 + i)).items():
            out[f'TF_UI_SIDEBAR_BUTTON_{name}T_{state}'] = img
    for state, img in tab_states(seed(70)).items():
        out[f'TF_TSNOD_TABBUTTON_{state}'] = img
    for i, (which, src) in enumerate((('PLAYER', 'UI_SIDEBAR_PLAYERBUTTON_OFF'), ('MENU', 'UI_SIDEBAR_MENUBUTTON_OFF'),
                                      ('PING', 'UI_SIDEBAR_PINGBUTTON_OFF'))):
        for state, img in square_states(src, seed(50 + i)).items():
            out[f'TF_TSNOD_SIDEBAR_{which}BUTTON_{state}'] = img
    return out


def main(argv):
    """Writes each piece as DDS, or with --preview the whole body as a PNG."""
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
    for name, img in made.items():
        with open(os.path.join(OUT, name + '.DDS'), 'wb') as f:
            f.write(dds_bytes(img))
    print('wrote', len(made), 'textures')


if __name__ == '__main__':
    main(sys.argv[1:])
