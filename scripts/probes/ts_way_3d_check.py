"""Scores the live-render harness's 32 headings against a unit's sprite frames (docs/units-drawn-live.md).

Usage: ts_way_3d_check.py <frames.zip> <renders.raw> <first_frame> [sheet.png]

For each of the 32 frames from first_frame, prints the heading whose silhouette overlaps it best (IoU of alpha >= 128),
the game shape that draws that heading, the best shift of that render, and the mean colour of each, and optionally
writes a sheet: sprite over render. A mesh is turned right when every frame's game shape is the frame itself.
"""
import io
import json
import sys
import zipfile

import numpy as np
from PIL import Image


def sprite_frames(path, first):
    """The 32 frames from `first`, each placed on its canvas by its crop, and the canvas size."""
    z = zipfile.ZipFile(path)
    out = []
    size = 0
    for i in range(first, first + 32):
        base = f"{z.namelist()[0].split('-')[0]}-{i:04d}"
        meta = json.loads(z.read(base + ".meta"))
        img = np.array(Image.open(io.BytesIO(z.read(base + ".tga"))).convert("RGBA"))
        size = meta["size"][0]
        canvas = np.zeros((size, size, 4), np.uint8)
        x0, y0, x1, y1 = meta["crop"]
        canvas[y0:y1, x0:x1] = img[: y1 - y0, : x1 - x0]
        out.append(canvas)
    return out, size


def iou(a, b):
    inter = np.logical_and(a, b).sum()
    union = np.logical_or(a, b).sum()
    return inter / union if union else 0.0


def best_shift(a, b, reach=4):
    best = (iou(a, b), 0, 0)
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            s = iou(a, np.roll(np.roll(b, dy, 0), dx, 1))
            if s > best[0]:
                best = (s, dx, dy)
    return best


GAME_SHAPE_OFFSET = 8  # Shape_Pose in redalert/tf_unit_render.cpp draws shape n at heading n + 8


def main():
    frames, size = sprite_frames(sys.argv[1], int(sys.argv[3]))
    raw = np.fromfile(sys.argv[2], np.uint8).reshape(32, size, size, 4)
    masks = [r[..., 3] >= 128 for r in raw]
    picks = []
    for i, f in enumerate(frames):
        fm = f[..., 3] >= 128
        scores = [iou(fm, m) for m in masks]
        h = int(np.argmax(scores))
        s, dx, dy = best_shift(fm, masks[h])
        fc = f[fm][:, :3].mean(0) if fm.any() else np.zeros(3)
        rc = raw[h][masks[h]][:, :3].mean(0) if masks[h].any() else np.zeros(3)
        picks.append(h)
        print(f"frame {i:2d}: heading {h:2d} (game shape {(h - GAME_SHAPE_OFFSET) % 32:2d})  iou {scores[h]:.3f}  shifted {s:.3f} at ({dx:+d},{dy:+d})  "
              f"sprite rgb {fc.astype(int)}  render rgb {rc.astype(int)}")
    print("headings:", picks)
    turned = sum((h - GAME_SHAPE_OFFSET) % 32 != i for i, h in enumerate(picks))
    if turned:
        print(f"{turned} of 32 frames draw as another shape in the game: turn the mesh (ts_way_3d_turn.py)")
    if len(sys.argv) > 4:
        sheet = Image.new("RGBA", (size * 8, size * 8), (40, 70, 40, 255))
        for i in range(32):
            col, row = i % 8, (i // 8) * 2
            sheet.alpha_composite(Image.fromarray(frames[i]), (col * size, row * size))
            sheet.alpha_composite(Image.fromarray(raw[picks[i]]), (col * size, (row + 1) * size))
        sheet.convert("RGB").save(sys.argv[4])


main()
