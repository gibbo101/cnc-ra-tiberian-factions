#!/usr/bin/env python3
"""Composes a TS sidebar theme's whole bar from the textures ts_nod_sidebar_vector.py makes, clean and worn side by
side, for the mockup board. Layout as TN_TACTICAL.BUI places the pieces.

usage: ts_nod_wear_sidebar.py <out.png> [nod|gdi]
License: GPL v3.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import ts_nod_sidebar_vector as v  # noqa: E402

K = v.K
EMBLEMS = {t: os.path.join(os.path.dirname(HERE), 'tab_emblems', f'ts{t}.png') for t in ('nod', 'gdi')}
CREDITS = {'nod': (225, 51, 41), 'gdi': (240, 196, 72)}
ROW_X = (54, 145, 236, 327)  # both rows' button left edges in mockup units, 83 wide
# The action buttons' centres in px: GDI's square ones spaced on its full-width row, as RA's are.
STRIP_CX = {'nod': tuple((x + 41.5) * K for x in ROW_X), 'gdi': (224, 364, 504, 644)}
POWER_TOP = {'nod': 763, 'gdi': 868}  # the power bar's top in body px: GDI's sits under its full-width row
TABS_CY = 923.5  # the tab row's centre in body px, midway between the panel's top and the grid
# The tabs' centres in px: GDI's moved left inside its panel, as its scene moves the tab row.
TABS_CX = {'nod': tuple((x + 41.5) * K for x in ROW_X), 'gdi': tuple((x + 41.5) * K - 7 for x in ROW_X)}
# The header squares' quads (x, y, w, h as shares of the header), per theme; Ping is MP only. With no accent line
# under the bar, GDI's fill most of its height.
HEADER_SQUARES = {'nod': {'PLAYER': (0.761, 0.018, 0.0818, 0.767), 'MENU': (0.842, 0.018, 0.0818, 0.767)},
                  'gdi': {'PLAYER': (0.733, 0.043, 0.0955, 0.915), 'MENU': (0.828, 0.043, 0.0955, 0.915)}}
PIPS = {'nod': (16, 16, 60, 1200), 'gdi': (21, 0, 79, 1190)}  # the power bar's segments in its backdrop, px
SEGMENTS, POWERED = 78, 0.62
GREEN = (60, 225, 60)
TAB_ICON_BOX = (46, 14, 141, 74)  # the tab scene's icon quad in tab texture px


def power_column(backdrop, height, theme):
    """The power column stretched over height px, as the scene stretches the bar from the radar's foot down."""
    col = backdrop.resize((backdrop.width, height), Image.LANCZOS)
    filled, empty = (v.pips()[f'{v.TH["prefix"]}_POWERSEGMENT_{s}'].rotate(90, expand=True) for s in ('FILLED', 'EMPTY'))
    x0, y0, x1, y1 = PIPS[theme]
    y0, y1 = round(y0 * height / backdrop.height), round(y1 * height / backdrop.height)
    step = (y1 - y0) / SEGMENTS
    for i in range(SEGMENTS):
        top = round(y1 - (i + 1) * step)
        seg = (filled if i < SEGMENTS * POWERED else empty).resize((x1 - x0, round(y1 - i * step) - top), Image.LANCZOS)
        if i < SEGMENTS * POWERED:
            s = np.asarray(seg).astype(float); s[..., :3] *= np.array(GREEN) / 255
            seg = Image.fromarray(s.astype(np.uint8), 'RGBA')
        col.alpha_composite(seg, (x0, top))
    return col


def centred(dst, img, cx, cy):
    dst.alpha_composite(img, (round(cx - img.width / 2), round(cy - img.height / 2)))


def sidebar(worn, theme):
    t = v.textures(worn, theme)
    pre, btn, tabicon = v.TH['prefix'], v.TH['button'], v.TH['tabicon']
    head = t[f'{pre}_SIDEBAR_TOPBUTTON']
    out = Image.new('RGBA', (868, head.height + v.NATIVE[1]), (0, 0, 0, 255))
    out.alpha_composite(head, (0, 0))
    y0 = head.height
    for name, (x0, py0, _, _) in v.PIECES.items():
        out.alpha_composite(t[f'{pre}_SIDEBAR_{name.upper()}'], (x0, y0 + py0))
    font = ImageFont.truetype('DejaVuSans-Bold.ttf', 52)
    ImageDraw.Draw(out).text((271, 51), '10,000', fill=CREDITS[theme], font=font, anchor='mm')  # where the game prints it
    for which, (fx, fy, fw, fh) in HEADER_SQUARES[theme].items():
        sq = t[f'{pre}_SIDEBAR_{which}BUTTON_OFF'].resize((round(fw * 868), round(fh * 82)), Image.LANCZOS)
        out.alpha_composite(sq, (round(fx * 868), round(fy * 82)))
    radar = v.PIECES['radarbg']
    crest = Image.open(EMBLEMS[theme]).convert('RGBA')
    ch = round((radar[3] - 2 * 8 * K) * 0.8)
    crest = crest.resize((round(crest.width * ch / crest.height), ch), Image.LANCZOS)
    centred(out, crest, 434, y0 + radar[3] / 2)
    for name, cx in zip(('REPAIR', 'SELL', 'POWER', 'MAP'), STRIP_CX[theme]):
        b = t[f'TF_UI_SIDEBAR_BUTTON_{name}{btn}_{"OFF" if name == "MAP" else "ON"}']
        centred(out, b, cx, y0 + (v.PIECES['radarbg'][3] + 868) / 2)
    for i, (tab, cx) in enumerate(zip(('STRUCTURE', 'INFANTRY', 'VEHICLES', 'SUPERS'), TABS_CX[theme])):
        plate = t[f'{pre}_TABBUTTON_{"HIGHLIGHTED" if i == 0 else "ENABLED"}'].copy()
        icon = t[f'{tabicon}_SIDEBAR_TABICON_{tab}_{"BRIGHT" if i == 0 else "ON"}']
        bx0, by0, bx1, by1 = TAB_ICON_BOX
        s = min((bx1 - bx0) / icon.width, (by1 - by0) / icon.height)
        icon = icon.resize((round(icon.width * s), round(icon.height * s)), Image.LANCZOS)
        centred(plate, icon, (bx0 + bx1) / 2, (by0 + by1) / 2)
        centred(out, plate, cx, y0 + TABS_CY)
    top = POWER_TOP[theme]
    out.alpha_composite(power_column(t[f'{pre}_SIDEBAR_POWERBG'], v.NATIVE[1] - top, theme), (0, y0 + top))
    return out


def main(out, theme):
    clean, worn = sidebar(False, theme), sidebar(True, theme)
    w, h = clean.width // 2, clean.height // 2
    gap, top = 24, 30
    sheet = Image.new('RGBA', (2 * w + gap, h + top), (12, 10, 10, 255))
    d = ImageDraw.Draw(sheet)
    font = ImageFont.truetype('DejaVuSans.ttf', 16)
    for i, (img, label) in enumerate(((clean, 'Today, clean'), (worn, 'With wear'))):
        sheet.alpha_composite(img.resize((w, h), Image.LANCZOS), (i * (w + gap), top))
        d.text((i * (w + gap), 6), label, fill=(239, 233, 230), font=font)
    sheet.convert('RGB').save(out)
    worn.convert('RGB').save(os.path.splitext(out)[0] + '-full.png')
    print('wrote', out, sheet.size)


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1], sys.argv[2] if len(sys.argv) == 3 else 'nod')
