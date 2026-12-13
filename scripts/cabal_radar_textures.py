#!/usr/bin/env python3
"""TS Nod's radar static with CABAL in it: his face from Firestorm's GDI mission 6 briefing, blue under the noise of
every static frame of the launcher's switch-on sheet, written as the patches the DLL lays over it (tf_radar_cabal.cpp).

usage: cabal_radar_textures.py <out file> [--lock]   the file must match cabal_radar_work/frames.md5; --lock records
it. Needs Tiberian Sun with Firestorm installed, and ffmpeg; another ffmpeg or Pillow can decode or resize the
briefing differently, which the lock reports.
"""
import hashlib
import io
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'intro_work' / 'fmv_tools'))
import steam_library  # noqa: E402
import tsmix  # noqa: E402
from menu_art import stock_texture  # noqa: E402

LOCK = HERE / 'cabal_radar_work' / 'frames.md5'
TS_INSTALL = steam_library.path('common/Command & Conquer Tiberian Sun')
BRIEFING, MIX, FRAME = 'FSGDIM06.VQA', 'expand03.mix', 960  # CABAL front on over static, eyes lit
TINT = np.array([95, 150, 255.0])  # CABAL's blue, from the briefing's lit face
SHEET, GRID = 'ANIM_RADARON.DDS', 4
STRENGTH = {6: 0.45, 7: 0.6, 8: 0.7, 9: 0.7, 10: 0.7, 11: 0.7, 12: 0.7, 13: 0.7, 14: 0.7}  # the static frames
MAGIC = b'TFCR'  # tf_radar_cabal.cpp reads this layout
SCALE = 0.82  # his head's height against a frame's
HEAD_COLUMNS = (150, 500)  # the briefing frame's columns that hold his head, clear of the general's picture


def briefing_frame():
    """The briefing frame CABAL is cut from, read from the Firestorm movies MIX."""
    want = tsmix.ts_id(BRIEFING)
    entries, base, raw = tsmix.entries(str(TS_INSTALL / MIX), True)
    data = next((raw[base + off:base + off + size] for crc, off, size, *_ in entries if crc == want), None)
    if data is None:
        sys.exit(f'{BRIEFING} not found in {TS_INSTALL / MIX}')
    with tempfile.NamedTemporaryFile(suffix='.VQA') as vqa:
        vqa.write(data)
        vqa.flush()
        png = subprocess.run(['ffmpeg', '-v', 'error', '-i', vqa.name, '-vf', f'select=eq(n\\,{FRAME})', '-vsync', '0',
                              '-frames:v', '1', '-f', 'image2pipe', '-vcodec', 'png', '-'],
                             capture_output=True, check=True).stdout
    return np.asarray(Image.open(io.BytesIO(png)).convert('RGB')).astype(float)


def cabal(src):
    """His head's shading (the blue channel) and a soft oval round it, cropped to the head."""
    r, g, b = src[..., 0], src[..., 1], src[..., 2]
    blue = (b - np.maximum(r, g)) > 25
    left, right = HEAD_COLUMNS
    ys, xs = np.nonzero(blue[:, left:right])
    box = (int(np.percentile(xs, 1)) + left, int(np.percentile(ys, 0.5)),
           int(np.percentile(xs, 99)) + left, int(np.percentile(ys, 99.5)))
    shade = Image.fromarray(b.clip(0, 255).astype('uint8')).crop(box)
    oval = Image.new('L', shade.size, 0)
    ImageDraw.Draw(oval).ellipse((6, 4, shade.width - 6, shade.height - 4), fill=255)
    return shade, oval.filter(ImageFilter.GaussianBlur(shade.width / 18))


def face_layer(head, cell):
    """His shading and oval centred on a frame of size cell, shadows lifted so his eyes don't punch holes."""
    shade, oval = head
    h = int(cell[1] * SCALE)
    w = int(shade.width * h / shade.height)
    f = np.asarray(shade.resize((w, h), Image.LANCZOS)).astype(float)
    a = np.asarray(oval.resize((w, h), Image.LANCZOS)).astype(float) / 255
    lo, hi = np.percentile(f[a > .6], (3, 99.5))
    f = 0.18 + 0.82 * np.clip((f - lo) / (hi - lo), 0, 1)
    shading, alpha = np.zeros(cell[::-1]), np.zeros(cell[::-1])
    x, y = (cell[0] - w) // 2, (cell[1] - h) // 2
    shading[y:y + h, x:x + w], alpha[y:y + h, x:x + w] = f, a
    return shading, alpha


def haunt(tile, head, strength):
    """A frame with CABAL blended in under its noise; its alpha is kept, so the stock fade still plays."""
    t = np.asarray(tile).astype(float)
    shading, alpha = face_layer(head, tile.size)
    a = (strength * alpha)[..., None]
    t[..., :3] = np.clip(t[..., :3] * (1 - a) + shading[..., None] * TINT * a, 0, 255)
    return Image.fromarray(t.astype('uint8'), 'RGBA')


def patches(head):
    """Each static frame's changed rectangle on the stock sheet, with its RGBA pixels: [(x, y, image)]; a frame the
    face leaves unchanged has none."""
    img = stock_texture(SHEET)
    cw, ch = img.width // GRID, img.height // GRID
    out = []
    for k, strength in STRENGTH.items():
        x, y = (k % GRID) * cw, (k // GRID) * ch
        cell = img.crop((x, y, x + cw, y + ch))
        haunted = haunt(cell, head, strength)
        ys, xs = np.nonzero(np.any(np.asarray(haunted) != np.asarray(cell), axis=2))
        if xs.size == 0:
            continue
        box = (int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1)
        out.append((x + box[0], y + box[1], haunted.crop(box)))
    return img.size, out


def frames_file(size, rects):
    """MAGIC, the sheet's size and the count, each patch's x, y, w, h, then their RGBA rows in that order."""
    head = MAGIC + struct.pack('<3I', size[0], size[1], len(rects))
    head += b''.join(struct.pack('<4I', x, y, *im.size) for x, y, im in rects)
    return head + b''.join(im.tobytes() for _, _, im in rects)


def main(out_file, lock=False):
    """Write the patches file if it matches the lock; with lock, write it and record it."""
    data = frames_file(*patches(cabal(briefing_frame())))
    line = f'{hashlib.md5(data).hexdigest()}  {os.path.basename(out_file)}\n'
    if not lock and (not LOCK.exists() or LOCK.read_text() != line):
        sys.exit(f'ERROR: the patches differ from {LOCK}, so {out_file} is left as it was; if the art changed on '
                 'purpose, rerun with --lock')
    os.makedirs(os.path.dirname(out_file) or '.', exist_ok=True)
    with open(out_file, 'wb') as f:
        f.write(data)
    if lock:
        LOCK.parent.mkdir(exist_ok=True)
        LOCK.write_text(line)
        print(f'wrote {out_file} and locked {LOCK}')
    else:
        print(f'wrote {out_file} ({len(data)} bytes), matching {LOCK.name}')


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3) or sys.argv[2:] not in ([], ['--lock']):
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1], len(sys.argv) == 3)
