"""handover.py - a unit's delivered frame drawn into a deployed building's canvas at two thirds (the game draws the
unit's canvas at 2/3, the building's at 1:1), its position landing exactly on the building's position.

    two_thirds(img, unit_pos, building_size, building_pos) -> RGBA image (premultiplied resampling)

Done at 3x: the unit frame is scaled x2 (LANCZOS, premultiplied), pasted on a 3x canvas so its position falls on
3 x building_pos, then reduced x3 (box), so a non-integer 2/3 size (416 -> 277.33) needs no rounding.
"""
import numpy as np
from PIL import Image


def _premul(a):
    a = a.astype(np.float32)
    a[..., :3] *= a[..., 3:4] / 255.0
    return a


def two_thirds(img, unit_pos, building_size, building_pos, mode='RGBA'):
    W, H = building_size
    if mode == 'L':
        src = np.array(img.convert('L'), np.float32)[..., None]
    else:
        src = _premul(np.array(img.convert('RGBA')))
    h, w = src.shape[:2]
    up = np.stack([np.array(Image.fromarray(src[..., c]).resize((w * 2, h * 2), Image.LANCZOS), np.float32)
                   for c in range(src.shape[2])], -1)
    # unit px u -> 3x canvas px 2u + off, with 2 * unit_pos + off = 3 * building_pos
    ox = 3 * building_pos[0] - 2 * unit_pos[0]
    oy = 3 * building_pos[1] - 2 * unit_pos[1]
    assert abs(ox - round(ox)) < 1e-3 and abs(oy - round(oy)) < 1e-3, (ox, oy)
    ox, oy = int(round(ox)), int(round(oy))
    big = np.zeros((H * 3, W * 3, src.shape[2]), np.float32)
    x0, y0 = max(ox, 0), max(oy, 0)
    x1, y1 = min(ox + 2 * w, 3 * W), min(oy + 2 * h, 3 * H)
    big[y0:y1, x0:x1] = up[y0 - oy:y1 - oy, x0 - ox:x1 - ox]
    out = big.reshape(H, 3, W, 3, -1).mean((1, 3))
    out = np.clip(out, 0, 255)
    if mode == 'L':
        return Image.fromarray(out[..., 0].round().astype(np.uint8), 'L')
    a = out[..., 3:4]
    rgb = np.where(a > 0, out[..., :3] * 255.0 / np.maximum(a, 1e-6), 0)
    return Image.fromarray(np.concatenate([np.clip(rgb, 0, 255), a], -1).round().astype(np.uint8), 'RGBA')
