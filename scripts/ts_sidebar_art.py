#!/usr/bin/env python3
"""Art for the TS HUD scene (docs/ts-sidebar.md): the textures bui_hud_ts_build.py's TEXTURES names.

Each texture is drawn at the size of the stock region it replaces, so the scene's rects need no change. Until the
TS sidebar art lands, each is the stock region toned to TS's steel blue, a placeholder that shows the scene loads.

Writes TF_TS_SIDEBAR_*.DDS into the mod's textures.
Usage: ts_sidebar_art.py [--preview OUT.png]
License: GPL v3.
"""
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from power_button_art import OUT, atlas_regions  # noqa: E402
from title_logo_build import dds_bytes  # noqa: E402

# TS texture -> the stock atlas region it replaces.
REGIONS = {
    'TF_TS_SIDEBAR_RADARBG': 'UI_SIDEBAR_RADARBG',
}
STEEL = np.array([0.62, 0.78, 1.0])  # TS's steel blue, as a per-channel gain on the region's own shading


def placeholder(stock):
    """The stock region in grey, then toned steel blue; alpha kept."""
    px = np.asarray(stock, dtype=np.float32)
    grey = px[..., :3].mean(axis=2, keepdims=True)
    px[..., :3] = np.clip(grey * STEEL * 1.15, 0, 255)
    return Image.fromarray(px.astype(np.uint8), 'RGBA')


def build():
    stock = atlas_regions(list(REGIONS.values()))
    return {name: placeholder(stock[region]) for name, region in REGIONS.items()}


def main(argv):
    made = build()
    if '--preview' in argv:
        made[next(iter(made))].save(argv[argv.index('--preview') + 1])
        return
    os.makedirs(OUT, exist_ok=True)
    for name, img in made.items():
        with open(os.path.join(OUT, name + '.DDS'), 'wb') as f:
            f.write(dds_bytes(img))
        print('wrote', name, img.size)


if __name__ == '__main__':
    main(sys.argv[1:])
