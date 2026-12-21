#!/usr/bin/env python3
"""Builds TFIONSFX.ZIP, the TD Ion Cannon beam 70 cells tall on a 21x240 stub at VirtualScale 0x700, from EA's
IONSFX.ZIP frames: EA's tip, top flare and ground blast, with EA's own beam body tiled between them.

Usage: td_ion_tall.py   (reads TEXTURES_TD_SRGB.MEG from the game install)
License: GPL v3.
"""
import io
import json
import os
import sys
import zipfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import meg_extract  # noqa: E402
import steam_library  # noqa: E402

REPO = os.path.dirname(HERE)
OUT = os.path.join(REPO, "resources", "remaster_mods", "Vanilla_RA", "Data", "ART", "TEXTURES", "SRGB",
                   "RED_ALERT", "VFX", "TFIONSFX.ZIP")
MEMBER = "DATA\\ART\\TEXTURES\\SRGB\\TIBERIAN_DAWN\\VFX\\IONSFX.ZIP"

# EA's canvas; the drawn box (147x1680 classic px); the working canvas at EA's 5.33 px per classic px; the
# shipped canvas at 4.
SRC_W, SRC_H = 768, 2038
BOX_W, BOX_H = 147, 1680
WORK_W, WORK_H = 784, 8960
OUT_W, OUT_H = 588, 6720
# EA canvas row of the beam's foot, and the rows the canvas gains above it.
GROUND = 1912
GROW = WORK_H - SRC_H
STRETCH = (GROUND + GROW) / GROUND
# Rows of EA's tip and top flare kept as drawn; the EA row where the ground blast starts.
TIP = 150
CAP = 200
BLAST_TOP = 1700
# Shortest body slice that is tiled, and the rows each crossfade spans.
MIN_SLAB = 240
OVERLAP = 32
# Frames whose bodies stand in for a frame too short to give its own slab.
DESCEND_FRAME = 4
RETRACT_FRAME = 6


def load_frames():
    """EA's frames as RGBA arrays on the full 768x2038 canvas, frame 0 first."""
    data = meg_extract.read_member(str(steam_library.path("common/CnCRemastered/Data/TEXTURES_TD_SRGB.MEG")), MEMBER)
    z = zipfile.ZipFile(io.BytesIO(data))
    frames, k = [], 0
    while f"ionsfx-{k:04d}.tga" in z.namelist():
        im = Image.open(io.BytesIO(z.read(f"ionsfx-{k:04d}.tga"))).convert("RGBA")
        canvas = Image.new("RGBA", (SRC_W, SRC_H), (0, 0, 0, 0))
        meta = f"ionsfx-{k:04d}.meta"
        if meta in z.namelist():
            x0, y0 = json.loads(z.read(meta))["crop"][:2]
            canvas.paste(im, (x0, y0))
        else:
            canvas.paste(im, (0, 0))
        frames.append(np.asarray(canvas, dtype=np.float32) / 255.0)
        k += 1
    return frames


def rows(a):
    """First and one-past-last row holding any visible pixel, or None for a blank frame."""
    r = np.nonzero(a[:, :, 3].max(axis=1) > 0.004)[0]
    return (int(r[0]), int(r[-1]) + 1) if len(r) else None


def ramp(h, fin, fout):
    """Row weights: rising over the first fin rows and falling over the last fout, so two joins sum to 1."""
    w = np.ones(h, np.float32)
    if fin:
        w[:fin] = (np.arange(fin, dtype=np.float32) + 0.5) / fin
    if fout:
        w[h - fout:] *= 1 - (np.arange(fout, dtype=np.float32) + 0.5) / fout
    return w[:, None, None]


def add(acc, piece, y, fin=0, fout=0):
    """Adds piece, premultiplied and weighted by ramp(), into acc = (colour, alpha) with its top row at y."""
    colour, alpha = acc
    a = piece[:, :, 3:4] * ramp(piece.shape[0], fin, fout)
    y0, y1 = max(y, 0), min(y + piece.shape[0], alpha.shape[0])
    if y1 > y0:
        colour[y0:y1] += piece[y0 - y:y1 - y, :, :3] * a[y0 - y:y1 - y]
        alpha[y0:y1] += a[y0 - y:y1 - y]


def flatten(acc):
    """The RGBA image add() has summed into acc."""
    colour, alpha = acc
    rgb = np.where(alpha > 0, colour / np.maximum(alpha, 1e-6), 0)
    return np.concatenate([rgb, np.clip(alpha, 0, 1)], axis=2)


def periodic(region):
    """The slice of region whose top rows best match the rows just past its bottom, so copies stack seamlessly."""
    n = region.shape[0]
    beam = region[:, (SRC_W - 320) // 2:(SRC_W + 320) // 2:4]
    desc = beam.reshape(n, -1)
    band = 8
    best, pick = None, (0, n)
    for y0 in range(0, max(1, min(400, n - MIN_SLAB - band)), 2):
        a = desc[y0:y0 + band].ravel()
        for p in range(MIN_SLAB, n - y0 - band, 2):
            cost = np.abs(desc[y0 + p:y0 + p + band].ravel() - a).mean()
            if best is None or cost < best:
                best, pick = cost, (y0, y0 + p)
    return region[pick[0]:pick[1]]


def column(slab, h):
    """h rows of a body slab stacked upward from the bottom, each copy crossfading into the next over OVERLAP rows."""
    acc = (np.zeros((h, slab.shape[1], 3), np.float32), np.zeros((h, slab.shape[1], 1), np.float32))
    piece = np.concatenate([slab, slab[:OVERLAP]])
    step = slab.shape[0]
    ys = []
    y = h - piece.shape[0]
    while y + piece.shape[0] > 0:
        ys.append(y)
        y -= step
    for i, y in enumerate(ys):
        add(acc, piece, y, fin=OVERLAP if i < len(ys) - 1 else 0, fout=OVERLAP if i > 0 else 0)
    return flatten(acc)


def build(frames):
    """EA's frames rebuilt on the tall canvas: descending and retracting beams tiled, the ground blast moved down."""
    r4, r6 = rows(frames[DESCEND_FRAME]), rows(frames[RETRACT_FRAME])
    spare_descend = periodic(frames[DESCEND_FRAME][r4[0]:r4[1] - TIP])
    spare_retract = periodic(frames[RETRACT_FRAME][r6[0] + CAP:BLAST_TOP])
    out = []
    for f in frames:
        acc = (np.zeros((WORK_H, SRC_W, 3), np.float32), np.zeros((WORK_H, SRC_W, 1), np.float32))
        r = rows(f)
        if r and r[0] == 0:
            b = r[1]
            nb = round(b * STRETCH) if b <= GROUND else b + GROW
            slab = periodic(f[0:b - TIP]) if b - TIP >= MIN_SLAB * 2 else spare_descend
            body_end = nb - TIP + OVERLAP
            if body_end > OVERLAP:
                add(acc, column(slab, body_end), 0, fout=OVERLAP)
                add(acc, f[max(b - TIP, 0):b], nb - TIP, fin=OVERLAP)
            else:
                add(acc, f[max(b - TIP, 0):b], nb - TIP)
        elif r and r[0] < BLAST_TOP:
            t = r[0]
            nt = round(t * STRETCH)
            keep = max(t + CAP, BLAST_TOP)
            slab = periodic(f[t + CAP:BLAST_TOP]) if BLAST_TOP - (t + CAP) >= MIN_SLAB * 2 else spare_retract
            top, bottom = nt + CAP - OVERLAP, keep + GROW + OVERLAP
            add(acc, f[t:t + CAP], nt, fout=OVERLAP)
            add(acc, column(slab, bottom - top), top, fin=OVERLAP, fout=OVERLAP)
            add(acc, f[keep:], keep + GROW, fin=OVERLAP)
        elif r:
            add(acc, f, GROW)
        canvas = np.zeros((WORK_H, WORK_W, 4), np.float32)
        x = (WORK_W - SRC_W) // 2
        canvas[:, x:x + SRC_W] = flatten(acc)
        img = Image.fromarray((np.clip(canvas, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")
        out.append(img.resize((OUT_W, OUT_H), Image.LANCZOS))
    return out


def write_zip(frames):
    """Writes each frame cropped to its art, with the .meta the launcher places it by."""
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED) as z:
        for i, img in enumerate(frames):
            base = f"tfionsfx-{i:04d}"
            W, H = img.size
            bb = img.getchannel("A").getbbox() or (W // 2 - 1, H - 2, W // 2 + 1, H)
            x0 = min(bb[0], W - bb[2])
            crop = (x0, bb[1], W - x0, bb[3])
            buf = io.BytesIO()
            img.crop(crop).save(buf, format="TGA")
            z.writestr(base + ".tga", buf.getvalue())
            z.writestr(base + ".meta", json.dumps({"size": [W, H], "crop": list(crop)}))
    print(f"wrote {OUT} ({len(frames)} frames, {OUT_W}x{OUT_H})")


if __name__ == "__main__":
    write_zip(build(load_frames()))
