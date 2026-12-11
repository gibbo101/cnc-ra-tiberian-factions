#!/usr/bin/env python3
"""Probe: does a HUD scene's quad draw a standalone texture outside the UI atlas? Writes a loose TD scene whose
radar background names TF_TSG_SIDEBAR_RBG, and that texture: TS GDI's sidebar camo inside a magenta border.

usage: ts_hud_texture_probe.py <TACTICAL_UI.BUI from CONFIG.MEG> <TS GDI SIDE1.SHP> <SIDEBAR.PAL> <header .DDS> <out dir>
"""
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import bui_tree  # noqa: E402
import ts_shp  # noqa: E402
from campaigns_backgrounds import read_dds, write_dds  # noqa: E402

OLD = b'ui_sidebar_radarbg'
NEW = b'tf_tsg_sidebar_rbg'
SIZE = (868, 763)


def main(bui, shp, pal, header_dds, out):
    base, roots = bui_tree.load(bui)
    counts = {}
    for r in roots:
        bui_tree.swap_strings(r, {OLD: NEW}, counts)
    print('swapped', counts)
    os.makedirs(os.path.join(out, 'ART', 'GUI'), exist_ok=True)
    os.makedirs(os.path.join(out, 'ART', 'TEXTURES', 'SRGB'), exist_ok=True)
    bui_tree.write_loose(base, roots, os.path.join(out, 'ART', 'GUI', 'TACTICAL_UI.BUI'))

    _, frames = ts_shp.decode_shp(shp)
    strip = ts_shp.frame_to_rgba(frames[0], ts_shp.load_pal(pal)).crop((20, 2, 148, 22))
    camo = strip.resize((strip.width * 5, strip.height * 5), Image.LANCZOS)
    img = Image.new('RGBA', SIZE, (0, 0, 0, 255))
    for y in range(0, SIZE[1], camo.height):
        for x in range(0, SIZE[0], camo.width):
            img.paste(camo, (x, y))
    ImageDraw.Draw(img).rectangle((0, 0, SIZE[0] - 1, SIZE[1] - 1), outline=(255, 0, 255, 255), width=24)
    header, _ = read_dds(header_dds)
    write_dds(os.path.join(out, 'ART', 'TEXTURES', 'SRGB', NEW.decode().upper() + '.DDS'), header, img)


if __name__ == '__main__':
    main(*sys.argv[1:6])
