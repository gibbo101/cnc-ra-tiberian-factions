#!/usr/bin/env python3
"""Draw the chimney smoke of docs/building-smoke.md: plumes that loop without a seam, blown to the right. Run
dedupe_tileset_frames.py after it.

usage: smoke_art.py [preview folder]: with a folder, a contact sheet of each there and nothing else
License: GPL v3.
"""
import sys

import numpy as np
from PIL import Image

from resource_art import sheet, write_tiles, write_zip

# PLUME_FRAMES in tf_smoke.cpp, which also holds each plume's way from the mouth to its middle. Each art has the loop
# in its own colour, then the loop in which it turns to the other one.
FRAMES = 48
LIGHT = np.array([-0.45, -0.7, 0.55]) / np.linalg.norm([-0.45, -0.7, 0.55])  # EA's buildings are lit from the top left

# The green keeps to Tiberium's yellowish hue: the launcher paints a purer one in the player's colour.
WHITE = ((104, 103, 101), (222, 220, 216))
GREEN = ((84, 98, 46), (196, 222, 138))
STEAM = ((150, 158, 168), (250, 252, 255))
GREEN_STEAM = ((112, 128, 70), (214, 234, 166))

# canvas, mouth radius, puffs, rise, drift with the wind, how much a puff grows, opacity
SMALL = ((160, 192), 7, 22, 150, 46, 2.6, 0.62)
BIG = ((224, 256), 13, 24, 200, 66, 2.3, 0.7)
WIDE = ((256, 224), 30, 26, 145, 58, 1.1, 0.42)
PLUMES = {"TFSMOKES": (SMALL, WHITE), "TFSMOKESG": (SMALL, GREEN), "TFSMOKEB": (BIG, WHITE), "TFSMOKEBG": (BIG, GREEN),
          "TFSTEAM": (WIDE, STEAM), "TFSTEAMG": (WIDE, GREEN_STEAM)}


def cloud(rng, size=256):
    """A tiling field of soft lumps, 0 to 1."""
    field = np.zeros((size, size))
    fy, fx = np.meshgrid(np.fft.fftfreq(size) * size, np.fft.fftfreq(size) * size, indexing="ij")
    reach = np.hypot(fx, fy)
    spectrum = np.fft.fft2(rng.standard_normal((size, size))) * np.where(reach > 2, 1 / np.maximum(reach, 1) ** 1.9, 0)
    field = np.fft.ifft2(spectrum).real
    low, high = np.percentile(field, (2, 98))
    return ((field - low) / (high - low)).clip(0, 1)


def smooth(edge0, edge1, x):
    t = ((x - edge0) / (edge1 - edge0)).clip(0, 1)
    return t * t * (3 - 2 * t)


def plume(shape, tones, later=None):
    """One loop of a plume. With the `later` tones, the loop in which it changes to them from the mouth up."""
    (width, height), mouth, count, rise, drift, growth, opacity = shape
    rng = np.random.default_rng(mouth)
    noise = cloud(rng)
    yy, xx = np.mgrid[0:height, 0:width].astype(float)
    spread = rng.uniform
    puffs = [dict(born=i / count, side=spread(-0.55, 0.55), wind=spread(0.75, 1.25), up=spread(0.86, 1.06),
                  size=spread(0.8, 1.2), spin=spread(-1.4, 1.4), at=spread(0, 256, 2), wave=spread(0, 2 * np.pi))
             for i in range(count)]
    now, after = np.array(tones, float), np.array(later or tones, float)
    frames = []
    for frame in range(FRAMES):
        colour, alpha = np.zeros((height, width, 3)), np.zeros((height, width))
        aged = sorted(((frame / FRAMES - p["born"]) % 1, i) for i, p in enumerate(puffs))
        for age, i in reversed(aged):  # the oldest lies furthest back
            p = puffs[i]
            dark, light = after if p["born"] <= frame / FRAMES else now
            radius = mouth * (0.75 + growth * age ** 0.8) * p["size"]
            cx = width / 2 - drift / 2 + p["side"] * mouth * (1 + age) + drift * p["wind"] * age ** 1.35
            cx += np.sin(p["wave"] + age * 5) * mouth * 0.35 * age
            cy = height - mouth - 4 - rise * p["up"] * age ** 0.88
            dx, dy = (xx - cx) / radius, (yy - cy) / radius
            near = np.hypot(dx, dy) < 1.6
            if not near.any():
                continue
            u, v = dx[near], dy[near]
            turn = p["spin"] * age
            nu, nv = u * np.cos(turn) - v * np.sin(turn), u * np.sin(turn) + v * np.cos(turn)
            grain = noise[((nv * 34 + p["at"][1]).astype(int)) % 256, ((nu * 34 + p["at"][0]).astype(int)) % 256]
            away = np.hypot(u, v) + (grain - 0.5) * (0.55 + 0.5 * age)
            body = 1 - smooth(0.45 - 0.3 * age, 1.05, away)
            fade = smooth(0, 0.07, np.array(age)) * (1 - age) ** 1.25
            cover = body * fade * opacity
            up = np.sqrt((1 - np.minimum(u * u + v * v, 1)))
            shade = (u * LIGHT[0] + v * LIGHT[1] + up * LIGHT[2]) * 0.5 + 0.42 + (grain - 0.5) * 0.35 + 0.18 * age
            tone = dark + (light - dark) * shade.clip(0, 1)[:, None]
            old = alpha[near]
            new = cover + old * (1 - cover)
            behind = colour[near] * (old * (1 - cover))[:, None]
            colour[near] = (tone * cover[:, None] + behind) / np.maximum(new, 1e-6)[:, None]
            alpha[near] = new
        rgba = np.dstack([colour, alpha * 255]).clip(0, 255).round().astype(np.uint8)
        frames.append(Image.fromarray(rgba, "RGBA"))
    return frames


def main(preview=None):
    for name, (shape, tones) in PLUMES.items():
        other = PLUMES[name[:-1] if name.endswith("G") else name + "G"][1]
        frames = plume(shape, tones) + plume(shape, tones, other)
        if preview:
            sheet(frames, 8, f"{preview}/{name}.png")
        else:
            write_zip("STRUCTURES", name, frames)
            write_tiles("RA_STRUCTURES.XML", name, name.lower(), 0, len(frames))


if __name__ == "__main__":
    main(*sys.argv[1:2])
