#!/usr/bin/env python3
"""Probe: TS Nod's whole sidebar drawn in vector from the approved mockup, at the scene's native sizes.

Writes the backgrounds over ts_sidebar_art.py's and the header, action plates, tabs, header buttons, power backdrop
and scroll thumb that TS Nod's own texture sets and sub-scenes name (bui_hud_ts_build.py, gui_texturesets_build.py).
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
STEEL = [(40, 40, 46), (100, 100, 110), (170, 170, 182), (240, 240, 250)]
RED_JEWEL = [(70, 6, 4), (165, 18, 12), (220, 40, 28), (255, 130, 100)]
SILVER, LIT, DIM, BRIGHT = (205, 205, 215), (255, 250, 248), (120, 115, 115), (250, 250, 255)
NOD_GLOW = (235, 45, 35)
# Each control's texture size and its drawn plate inside it, in mockup units (TD's art fills the same share).
PLATE_TEX, PLATE_UNITS = (188, 78), (84, 33)
TAB_TEX, TAB_UNITS = (187, 87), (80, 34)
SQUARE_TEX, SQUARE_UNITS = (76, 69), (31, 28)
HEADER = (868, 82)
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
    body = c.image(NATIVE)
    for cx, cy in ((4.5, 4.5), (W - 4.5, 4.5), (4.5, radar_y1 - 4.5), (W - 4.5, radar_y1 - 4.5)):
        d = dome(3, socket=False, stops=STEEL)
        d = d.resize((round(d.width * K), round(d.height * K)))
        body.alpha_composite(d, (round(cx * K - d.width / 2), round(cy * K - d.height / 2)))
    return body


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


def control(tex, units, lit, icon=None, rim=0, rim_only=False):
    """A vector plate units big, drawn at K px a unit, centred on a transparent texture tex big, icon on top;
    rim px of Nod's glow round the plate, or with rim_only the glow alone."""
    p = plate(*units, lit=lit, scale=K)
    if icon is not None:
        p.alpha_composite(icon, ((p.width - icon.width) // 2, (p.height - icon.height) // 2))
    if rim:
        p = rimmed(p, NOD_GLOW, rim, only=rim_only)
    img = Image.new('RGBA', tex)
    img.alpha_composite(p, ((tex[0] - p.width) // 2, (tex[1] - p.height) // 2))
    return img


def action_states(name):
    """{state: texture} for one Repair / Sell / Power / Map plate."""
    out = {}
    for state in ('ON', 'HOVER', 'PRESS', 'PRESSED', 'OFF'):
        tint = {'OFF': DIM, 'ON': SILVER, 'HOVER': BRIGHT, 'PRESS': LIT, 'PRESSED': LIT}[state]
        h = round(PLATE_UNITS[1] * K * 0.6)
        icon = bolt_icon(tint, h) if name == 'POWER' else hd_icon(name, tint, h)
        img = control(PLATE_TEX, PLATE_UNITS, state in ('PRESS', 'PRESSED'), icon, rim=3 if state == 'HOVER' else 0)
        if state == 'OFF':
            img = dimmed(img, 0.55)
        if state == 'PRESS':
            img = dimmed(img, 0.8)
        out[state] = img
    return out


def tab_states():
    """The tab plate under the launcher's icon: enabled, selected, disabled, and the pulse rim alone."""
    plain = control(TAB_TEX, TAB_UNITS, False)
    return {'ENABLED': plain, 'HIGHLIGHTED': control(TAB_TEX, TAB_UNITS, True), 'DISABLED': dimmed(plain, 0.5),
            'PULSE': control(TAB_TEX, TAB_UNITS, False, rim=5, rim_only=True)}


def square_states(src):
    out = {}
    for state, tint in (('OFF', SILVER), ('HOVER', BRIGHT), ('PRESS', LIT)):
        out[state] = control(SQUARE_TEX, SQUARE_UNITS, state == 'PRESS', square_icon(src, tint, round(SQUARE_UNITS[1] * K * .5)),
                             rim=2 if state == 'HOVER' else 0)
    return out


def header():
    """The credits strip: dark steel, the credits well where TD's is, Nod's red line under it, red jewels at the ends."""
    w, h = round(HEADER[0] / K), round(HEADER[1] / K)
    hc = Canvas(w, h, (0, 0, 0))
    m = hc.rrect(0, 0.5, w, h - 0.5, 3)
    hc.paint(m, hc.brushed(hc.vgrad(0, h, (46, 46, 52), (16, 16, 18)), amp=3, seed=7)); hc.bevel(m, 1.2)
    well = hc.rrect(43, 6, 227, 30.5, 3); hc.paint(well, (5, 5, 6)); hc.inset(well, 1.6, lo=.9, hi=.3)
    ch = hc.rrect(43, 32.5, 227, 37, 2); hc.paint(ch, (8, 4, 4)); hc.inset(ch, 1.0)
    hc.glow_line(45, 33.3, 225, 36.2, 2.9, (215, 22, 16), glow=2.5)
    img = hc.image(HEADER)
    for cx in (6, w - 6):
        d = dome(4, socket=False, stops=RED_JEWEL)
        d = d.resize((round(d.width * K), round(d.height * K)), Image.LANCZOS)
        img.alpha_composite(d, (round(cx * K - d.width / 2), round(h / 2 * K - d.height / 2)))
    return img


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


def textures():
    """{texture file stem: image} for everything TS Nod's sidebar draws of its own."""
    body = draw()
    out = {f'TF_TSNOD_SIDEBAR_{n.upper()}': body.crop(box) for n, box in PIECES.items()}
    out['TF_TSNOD_SIDEBAR_TOPBUTTON'] = header()
    out['TF_TSNOD_SIDEBAR_POWERBG'] = power_backdrop()
    out['TF_TSNOD_SCROLLBAR_FILL'] = scroll_fill()
    for name in ('REPAIR', 'SELL', 'POWER', 'MAP'):
        for state, img in action_states(name).items():
            out[f'TF_UI_SIDEBAR_BUTTON_{name}T_{state}'] = img
    for state, img in tab_states().items():
        out[f'TF_TSNOD_TABBUTTON_{state}'] = img
    for which, src in (('PLAYER', 'UI_SIDEBAR_PLAYERBUTTON_OFF'), ('MENU', 'UI_SIDEBAR_MENUBUTTON_OFF'),
                       ('PING', 'UI_SIDEBAR_PINGBUTTON_OFF')):
        for state, img in square_states(src).items():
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
