#!/usr/bin/env python3
"""Loose copies of RA's red and blue screen textures in Tiberian Dawn's green, as DXT5: RA's coloured fills take the
CAMPAIGNS page's green box contents, and its scanlines take TD's.

usage: ui_green_textures.py <out dir> [--lock]   the textures must match ui_green_work/textures.md5; --lock records them
"""
import hashlib
import os
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from campaigns_backgrounds import LIST_HOLE, SCANLINE_SOURCE, UNDERLAY_FILL, tile  # noqa: E402
from menu_art import stock_texture  # noqa: E402
from sprite_dds import dxt5_dds  # noqa: E402

LOCK = Path(__file__).resolve().parent / 'ui_green_work' / 'textures.md5'

# RA texture: None for the CAMPAIGNS page's green box contents in RA's shape, or the TD scanlines fitted to it.
TEXTURES = {name: None for name in (
    'RA_UI_OPTIONS_BG_RED', 'RA_UI_OPTIONS_BG_BLUE', 'RA_PAUSEMENU_LIST_BG_RED', 'RA_PAUSEMENU_LIST_BG_BLUE',
    'RA_PAUSEMENU_ADDON_BG_RED', 'RA_PAUSEMENU_ADDON_BG_BLUE', 'RA_UI_SAVEGAMEPOPUP_BG_RED',
    'RA_UI_SAVEGAMEPOPUP_BG_BLUE', 'RA_UI_LOAD_BG_ALLIED_RED', 'RA_UI_LOAD_BG_ALLIED_BLUE',
    'RA_UI_LOAD_SKIRMISH_BG_RED', 'RA_UI_LOAD_SKIRMISH_BG_BLUE', 'RA_JUKEBOX_BG_RED', 'RA_JUKEBOX_BG_BLUE')}
TEXTURES.update({name: 'UI_OPTIONS_SCANLINES' for name in (
    'RA_PAUSEMENU_LIST_BG_RED_SCANLINES', 'RA_PAUSEMENU_LIST_BG_BLUE_SCANLINES',
    'RA_PAUSEMENU_ADDON_BG_RED_SCANLINES', 'RA_PAUSEMENU_ADDON_BG_BLUE_SCANLINES')})
TEXTURES.update({name: 'UI_SAVEPOPUP_SCANLINES' for name in (
    'RA_UI_SAVEGAMEPOPUP_BG_RED_SCANLINES', 'RA_UI_SAVEGAMEPOPUP_BG_BLUE_SCANLINES')})


def blocks(n):
    """n rounded up to whole 4x4 blocks."""
    return -(-n // 4) * 4


def write_dds(path, img):
    """Write img as a one-level DXT5 DDS, stretched to whole blocks, and return the file's md5."""
    data = dxt5_dds(img.resize((blocks(img.width), blocks(img.height)), Image.LANCZOS))
    with open(path, 'wb') as f:
        f.write(data)
    return hashlib.md5(data).hexdigest()


def underlay(img, scanlines):
    """The CAMPAIGNS page's green box contents in img's shape: TD's scanlines tiled at their own pitch over the dark
    fill."""
    out = Image.new('RGBA', img.size, UNDERLAY_FILL)
    out.alpha_composite(tile(scanlines.crop(LIST_HOLE), img.size))
    out.putalpha(img.getchannel('A'))
    return out


def fitted(img, td):
    """TD's scanlines, cropped to what they cover, stretched over what RA's cover."""
    box, td_box = img.getchannel('A').getbbox(), td.getchannel('A').getbbox()
    out = Image.new('RGBA', img.size, (0, 0, 0, 0))
    out.paste(td.crop(td_box).resize((box[2] - box[0], box[3] - box[1]), Image.LANCZOS), box[:2])
    return out


def main(out_dir, lock=False):
    """Write every texture in TEXTURES, then check them against the lock, or record it."""
    os.makedirs(out_dir, exist_ok=True)
    sums = []
    scanlines = stock_texture(SCANLINE_SOURCE + '.DDS')
    for ra, td in TEXTURES.items():
        img = stock_texture(ra + '.DDS')
        img = fitted(img, stock_texture(td + '.DDS')) if td else underlay(img, scanlines)
        sums.append(f'{write_dds(os.path.join(out_dir, ra + ".DDS"), img)}  {ra}.DDS\n')
    if lock:
        LOCK.parent.mkdir(exist_ok=True)
        LOCK.write_text(''.join(sums))
        print(f'locked {len(sums)} textures in {LOCK}')
    elif LOCK.read_text() != ''.join(sums):
        sys.exit(f'ERROR: the textures differ from {LOCK}; if the art changed on purpose, rerun with --lock')
    else:
        print(f'wrote {len(sums)} textures, matching {LOCK.name}')


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3) or sys.argv[2:] not in ([], ['--lock']):
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1], len(sys.argv) == 3)
