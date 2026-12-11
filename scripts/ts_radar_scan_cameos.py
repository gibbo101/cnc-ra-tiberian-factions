#!/usr/bin/env python3
"""HD cameos for the TS Radar Scans (SPC_TS_GDI_SCAN, SPC_TS_NOD_SCAN): each side's HD radar beside a radar sweep
ringed in its house colour, on the TS superweapon cameos' rock and grid.

Writes resources/custom-art/ts-hd-cameos/BuildIcon_SW_TSSCAN.png and BuildIcon_SW_TSNSCAN.png (341x256), which
scripts/ts_hd_cameos.py installs with their badge copies. Run that after this.

Usage: ts_radar_scan_cameos.py
License: GPL v3.
"""
import glob
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CAMEOS = os.path.join(REPO, "resources", "custom-art", "ts-hd-cameos")
BUILDINGS = os.path.join(REPO, "resources", "custom-art", "ts-buildings-hd")
W, H = 341, 256
GRID_PERIOD = 48  # the superweapon cameos' grid repeats every 48 px across
GOLD, RED = (214, 170, 60), (205, 35, 25)
SIDES = [
    # stem, building frame, dish frame stem, house colour, radar (height, x, y), sweep (cx, cy, rx, ry)
    ("BuildIcon_SW_TSSCAN", "tsradr/building/radar-00", "tsradr/A-dish/radar-dish-00", GOLD,
     (236, 26, 10), (212, 138, 112, 74)),
    ("BuildIcon_SW_TSNSCAN", "tsnradr/building/nod-radar-00", "tsnradr/A-dish/nod-radar-dish-00", RED,
     (170, 14, 46), (200, 146, 118, 78)),
]


def rock_band():
    """The building cameos' shared backdrop: per pixel, the colour most of them agree on."""
    files = [f for f in sorted(glob.glob(os.path.join(CAMEOS, "BuildIcon_*.png")))
             if "_SW_" not in f and Image.open(f).size == (W, H)]
    ims = np.stack([np.asarray(Image.open(f).convert("RGB"), dtype=np.int16) for f in files])
    out = np.zeros((H, W, 3), np.float32)
    for y0 in range(0, 64, 8):
        blk = ims[:, y0:y0 + 8]
        close = np.abs(blk[:, None] - blk[None, :]).max(-1) <= 6
        best = close.sum(1).argmax(0)
        sel = np.take_along_axis(close, best[None, None], 1)[:, 0]
        out[y0:y0 + 8] = (blk * sel[..., None]).sum(0) / np.maximum(sel.sum(0), 1)[..., None]
    return out


def grid_band():
    """The superweapon cameos' green grid: the median of its repeats across every superweapon cameo."""
    sw = np.stack([np.asarray(Image.open(f).convert("RGB"), dtype=np.float32)
                   for f in sorted(glob.glob(os.path.join(CAMEOS, "BuildIcon_SW_TS*.png")))
                   if "SCAN" not in f])
    grid = np.zeros((H, W, 3), np.float32)
    for x in range(W):
        cols = sw[:, :, range(x % GRID_PERIOD, W, GRID_PERIOD)]
        grid[:, x] = np.median(cols.transpose(1, 0, 2, 3).reshape(H, -1, 3), axis=1)
    return grid


def backdrop():
    y = np.arange(H)[:, None, None]
    bg = np.maximum(rock_band() * np.clip((62 - y) / 18.0, 0, 1), grid_band() * np.clip((y - 128) / 4.0, 0, 1))
    img = Image.fromarray(bg.clip(0, 255).astype(np.uint8)).convert("RGBA")
    img.alpha_composite(Image.new("RGBA", (W, H), (0, 0, 0, 110)))
    return img


def radar(building, dish, house):
    """The radar's healthy frame with its dish, house-colour pixels (white in the -trim.png) painted in house."""
    frame = Image.open(os.path.join(BUILDINGS, f"{building}.png")).convert("RGBA")
    frame.alpha_composite(Image.open(os.path.join(BUILDINGS, f"{dish}.png")).convert("RGBA"))
    a = np.asarray(frame, dtype=np.float32)
    lum = a[..., :3] @ np.array([.3, .59, .11]) / 255.0
    for trim in (f"{building}-trim.png", f"{dish}-trim.png"):
        t = np.asarray(Image.open(os.path.join(BUILDINGS, trim)).convert("L"), dtype=np.float32) / 255.0
        if (t > 0.5).any():
            shade = (lum / max(1e-3, np.percentile(lum[t > 0.5], 90)))[..., None]
            a[..., :3] = a[..., :3] * (1 - t[..., None]) + np.clip(np.array(house) * shade, 0, 255) * t[..., None]
    img = Image.fromarray(a.clip(0, 255).astype(np.uint8))
    return img.crop(img.getbbox())


def sweep(house, cx, cy, rx, ry, angle=math.radians(-35)):
    """A green radar sweep in an ellipse, trailing 150 degrees behind its leading edge, ringed in house."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    u, v = (xx - cx) / rx, (yy - cy) / ry
    rr, th = np.hypot(u, v), np.arctan2(v, u)
    lag = np.mod(angle - th, 2 * np.pi)
    glow = np.clip(np.clip((1.0 - rr) * 12, 0, 1) * (
        0.08 + np.clip(1 - lag / math.radians(150), 0, 1) ** 1.8 * 0.85 + np.exp(-(lag / 0.05) ** 2) * 0.9
        + sum(np.exp(-((rr - k) / 0.018) ** 2) for k in (0.33, 0.66)) * 0.35 + np.exp(-(rr / 0.12) ** 2) * 0.5),
        0, 1.2)
    px = np.zeros((H, W, 4), np.float32)
    px[..., 0], px[..., 1], px[..., 2] = 60 * glow, 255 * np.clip(glow, 0, 1), 70 * glow
    px[..., 3] = np.clip(glow * 280, 0, 255)
    disc = Image.fromarray(px.astype(np.uint8), "RGBA")
    out = Image.new("RGBA", (W, H))
    out.alpha_composite(disc.filter(ImageFilter.GaussianBlur(6)))
    out.alpha_composite(disc)
    ring = Image.new("RGBA", (W, H))
    ImageDraw.Draw(ring).ellipse([cx - rx, cy - ry, cx + rx, cy + ry], outline=house + (255,), width=4)
    out.alpha_composite(ring.filter(ImageFilter.GaussianBlur(4)))
    out.alpha_composite(ring)
    return out


def main():
    base = backdrop()
    for stem, building, dish, house, (height, x, y), ellipse in SIDES:
        cameo = base.copy()
        cameo.alpha_composite(sweep(house, *ellipse))
        art = radar(building, dish, house)
        art = art.resize((round(art.width * height / art.height), height), Image.LANCZOS)
        cameo.alpha_composite(art, (x, y))
        path = os.path.join(CAMEOS, f"{stem}.png")
        cameo.convert("RGB").save(path)
        print(f"wrote {path}")


if __name__ == "__main__":
    main()
