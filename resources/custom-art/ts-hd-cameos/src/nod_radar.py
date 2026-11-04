#!/usr/bin/env python3
"""Compose BuildIcon_TS_NodRadar.png: the Nod Radar's in-game frame with its dish, on the cameo backdrop.

The HD cameos are the in-game frames on ts-cameo-background-hd.png. The Nod Radar's dish is a separate layer
(A-dish), so its frame 00, facing the camera as TS's own cameo does, goes on the building frame; its ground shadow
stays off. House green turns to the Nod red of the set's lamps, and the whole is scaled to fit the dish in.

Usage: nod_radar.py   (writes ../BuildIcon_TS_NodRadar.png; rerun scripts/ts_hd_cameos.py after)
License: GPL v3.
"""
import os
from collections import deque

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CAMEOS = os.path.dirname(HERE)
BG = os.path.join(HERE, "ts-cameo-background-hd.png")
ART = os.path.join(os.path.dirname(CAMEOS), "ts-buildings-hd", "tsnradr")
DISH_FRAME = 0
DISH_SEED = (240, 110)  # a pixel of the dish in the 512x384 frame; its shadow is a separate piece
SCALE = 0.92
TOP = 8  # the dish's top row on the cameo


def dish_without_shadow(path):
    """The dish layer reduced to the opaque piece joined to DISH_SEED."""
    d = np.array(Image.open(path).convert("RGBA"))
    opaque = d[..., 3] > 0
    keep = np.zeros_like(opaque)
    queue = deque([DISH_SEED[::-1]])
    keep[DISH_SEED[1], DISH_SEED[0]] = True
    h, w = opaque.shape
    while queue:
        y, x = queue.popleft()
        for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= ny < h and 0 <= nx < w and opaque[ny, nx] and not keep[ny, nx]:
                keep[ny, nx] = True
                queue.append((ny, nx))
    d[~keep] = 0
    return Image.fromarray(d)


def nod_red(img):
    """House green, as the in-game frames carry it, in the Nod red of the delivered cameos' lamps."""
    a = np.array(img).astype(float)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    green = (g > 30) & (g > 1.6 * r) & (g > 1.6 * b) & (a[..., 3] > 0)
    v = g[green]
    a[..., 0][green] = np.minimum(255, v * 1.14)
    a[..., 1][green] = v * 0.08
    a[..., 2][green] = v * 0.07
    return Image.fromarray(a.astype("uint8"))


def main():
    frame = Image.open(os.path.join(ART, "building", "nod-radar-00.png")).convert("RGBA")
    frame.alpha_composite(dish_without_shadow(os.path.join(ART, "A-dish", f"nod-radar-dish-{DISH_FRAME:02d}.png")))
    frame = nod_red(frame)
    frame = frame.resize((round(frame.width * SCALE), round(frame.height * SCALE)), Image.LANCZOS)
    box = frame.getchannel("A").point(lambda v: 255 if v > 200 else 0).getbbox()
    cameo = Image.open(BG).convert("RGBA")
    cameo.alpha_composite(frame, (round(cameo.width / 2 - (box[0] + box[2]) / 2), TOP - box[1]))
    out = os.path.join(CAMEOS, "BuildIcon_TS_NodRadar.png")
    cameo.convert("RGB").save(out)
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
