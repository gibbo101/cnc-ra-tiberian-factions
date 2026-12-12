#!/usr/bin/env python3
"""Probe: TS Nod's sidebar backgrounds drawn in vector from the approved mockup, at the scene's native size.

Writes TF_TSNOD_SIDEBAR_RADARBG / _SELLREPAIRBG / _BUILDBARBG.DDS over ts_sidebar_art.py's, so the TS Nod scene
(bui_hud_ts_build.py) shows the vector frame. Usage: ts_nod_sidebar_vector.py [--preview OUT.png]
License: GPL v3.
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
from hd_frame import Canvas  # noqa: E402
from hd_pieces import dome  # noqa: E402
from power_button_art import OUT  # noqa: E402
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


def main(argv):
    """Writes each piece as DDS, or with --preview the whole body as a PNG."""
    body = draw()
    if '--preview' in argv:
        body.save(argv[argv.index('--preview') + 1])
        return
    for name, box in PIECES.items():
        out = os.path.join(OUT, f'TF_TSNOD_SIDEBAR_{name.upper()}.DDS')
        with open(out, 'wb') as f:
            f.write(dds_bytes(body.crop(box)))
        print('wrote', os.path.basename(out), body.crop(box).size)


if __name__ == '__main__':
    main(sys.argv[1:])
