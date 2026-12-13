#!/usr/bin/env python3
"""Paint the radar-crest art the DLL's crest patch relies on into a shipped MT_COMMANDBAR_COMMON.TGA.

The per-faction radar crest (docs/radar-crest-ram-spike.md) re-points ClientG's cached region
records at atlas regions, so the shipped atlas must hold:
  * the PRISTINE Allied / Soviet crests in UI_SIDEBAR_FACTIONLOGO_ALLIES / _SOVIET, and
  * the Tiberian Sun GDI emblem (scaled to TSGDI_H high, centred horizontally and TOP-aligned in a
    434x400 window, so it clears the launcher's label drawn over the bottom of the slot) in
    UI_OBSERVER_MAP_BG -- a plain metal panel that only TD-mode observer view draws, so an RA-mode
    match never renders it. The atlas has no free space left (99% covered), so a fifth faction's
    crest has to claim a region the mod cannot show. TF_Crest_Slots points a TS GDI player's crest
    at {4220, 2883, 434, 400}, and
  * the Tiberian Sun Nod emblem, fitted the same way, in UI_SIDEBAR_FACTIONLOGO_DINO, TD's Funpark crest, which
    an RA match never draws. TF_Crest_Slots points a TS Nod player's crest at {2154, 1900, 495, 489}.

GDI and Nod need no paint: TF_Crest_Slots points them at the stock TD crests, UI_SIDEBAR_FACTIONLOGO_GDI
and _NOD.

Byte-edits the target in place (same size, format-identical). Source of truth for the pristine
pixels is the base atlas kept at scripts/cameo_work/MT_COMMANDBAR_COMMON.TGA.

usage: crest_atlas_paint.py <target MT_COMMANDBAR_COMMON.TGA> [more targets...]
"""
import hashlib
import sys

from PIL import Image

PRISTINE = 'scripts/cameo_work/MT_COMMANDBAR_COMMON.TGA'
W, H, HDR = 6871, 6716, 18
ALLIES = (5698, 1706, 794, 713)
SOVIET = (2684, 1709, 794, 713)
GDI = (1, 1875, 718, 706)
# The TS GDI crest window: the observer panel's full width, top-aligned, leaving the bottom 22
# rows clear of the label the launcher draws across the foot of the crest widget.
TSGDI = (4220, 2883, 434, 400)
TSGDI_ART = 'scripts/tab_emblems/tsgdi.png'
TSGDI_H = 380  # emblem height inside the window, leaving headroom for the launcher's label
TSNOD = (2154, 1900, 495, 489)
TSNOD_ART = 'scripts/tab_emblems/tsnod.png'
TSNOD_H = round(489 * TSGDI_H / 400)  # the same share of its window as TS GDI's


def row_off(x, y):
    return HDR + (H - 1 - y) * W * 4 + x * 4


def read_region(f, rect):
    x, y, w, h = rect
    img = Image.new('RGBA', (w, h))
    px = img.load()
    for yy in range(h):
        f.seek(row_off(x, y + yy))
        b = f.read(w * 4)
        for xx in range(w):
            B, G, R, A = b[xx * 4:xx * 4 + 4]
            px[xx, yy] = (R, G, B, A)
    return img


def rows_of(img, origin):
    x0, y0 = origin
    px = img.load()
    out = []
    for yy in range(img.height):
        b = bytearray()
        for xx in range(img.width):
            r, g, bb, a = px[xx, yy]
            b += bytes((bb, g, r, a))
        out.append((row_off(x0, y0 + yy), bytes(b)))
    return out


def ts_crest(art=TSGDI_ART, window=TSGDI, height=TSGDI_H):
    """A TS emblem on transparency, fitted to its window, centred and top-aligned."""
    logo = Image.open(art).convert('RGBA')
    logo = logo.crop(logo.getbbox())
    x, y, w, h = window
    scale = min(height / logo.height, w / logo.width)
    logo = logo.resize((max(1, int(logo.width * scale)), max(1, int(logo.height * scale))),
                       Image.LANCZOS)
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    out.paste(logo, ((w - logo.width) // 2, 0), logo)
    return out


def main(targets):
    src = open(PRISTINE, 'rb')
    rows = []
    for rect in (ALLIES, SOVIET):
        x, y, w, h = rect
        for yy in range(h):
            src.seek(row_off(x, y + yy))
            rows.append((row_off(x, y + yy), src.read(w * 4)))
    rows += rows_of(ts_crest(), (TSGDI[0], TSGDI[1]))
    rows += rows_of(ts_crest(TSNOD_ART, TSNOD, TSNOD_H), (TSNOD[0], TSNOD[1]))
    for t in targets:
        with open(t, 'r+b') as f:
            for off, b in rows:
                f.seek(off)
                f.write(b)
        print(t, hashlib.md5(open(t, 'rb').read()).hexdigest())


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1:])
