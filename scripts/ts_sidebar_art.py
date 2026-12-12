#!/usr/bin/env python3
"""Art for the TS HUD scenes (docs/ts-sidebar.md): the textures bui_hud_ts_build.py points each scene's quads at.

Each texture is drawn at the size of the stock region it replaces, so the scenes' rects need no change. The radar
panel is Tiberian Sun's own radar frame, upscaled. The button strip and build grid keep TD's shapes,
which line up with the scene's buttons and cells, recoloured to the TS side's sidebar art.

Reads SIDEC01.MIX (GDI) and SIDEC02.MIX (Nod) from the Steam Tiberian Sun install; writes TF_TS*_SIDEBAR_*.DDS,
which are committed. Run by hand after changing it, as power_button_art.py is.
Usage: ts_sidebar_art.py [--preview OUT.png]
License: GPL v3.
"""
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import asset_packs  # noqa: E402
import steam_library  # noqa: E402
import ts_shp  # noqa: E402
from power_button_art import OUT, atlas_regions  # noqa: E402
from title_logo_build import dds_bytes  # noqa: E402

TS_DIR = "common/Command & Conquer Tiberian Sun"
# Scene -> (its texture prefix, the TS side's sidebar MIX inside TIBSUN.MIX).
SIDES = {
    'TS_TACTICAL.BUI': ('tf_tsgdi_sidebar', 'SIDEC01.MIX'),
    'TN_TACTICAL.BUI': ('tf_tsnod_sidebar', 'SIDEC02.MIX'),
}
# The stock textures each scene replaces, by the part after ui_sidebar_.
PIECES = ('radarbg', 'sellrepairbg', 'buildbarbg')
CHROME = ('SIDE2', 'SIDE3', 'TABS', 'ADDON')  # the TS sidebar art whose colours the recoloured pieces take
SHPS = ['RADAR', *CHROME]
DARKEN = 1.8  # brightness ranks to this power: TD's cells come out as dark as TS's cameo wells


def scale2x(a):
    """Scale2x (EPX) on a palette-index array: twice the size, edges kept hard, no new colours."""
    p = np.pad(a, 1, mode='edge')
    b, d, f, h = p[:-2, 1:-1], p[1:-1, :-2], p[1:-1, 2:], p[2:, 1:-1]
    out = np.empty((a.shape[0] * 2, a.shape[1] * 2), a.dtype)
    out[0::2, 0::2] = np.where((d == b) & (b != f) & (d != h), d, a)
    out[0::2, 1::2] = np.where((b == f) & (b != d) & (f != h), f, a)
    out[1::2, 0::2] = np.where((d == h) & (d != b) & (h != f), d, a)
    out[1::2, 1::2] = np.where((h == f) & (d != h) & (b != f), f, a)
    return out


def frame_indices(frame):
    """A decoded TS SHP frame as a palette-index array of its whole canvas."""
    x, y, w, h, cw, ch, pix = frame
    canvas = np.zeros((ch, cw), np.uint8)
    if w and h:
        canvas[y:y + h, x:x + w] = np.frombuffer(pix, np.uint8).reshape(h, w)
    return canvas


def to_rgba(idx, pal):
    """A palette-index array as an RGBA image, index 0 transparent."""
    lut = np.array([(*c, 255) for c in pal], np.uint8)
    lut[0, 3] = 0
    return Image.fromarray(lut[idx], 'RGBA')


def opaque_rows(img):
    """img cropped to its rows that are at least 90% opaque, from the first to the last."""
    a = np.asarray(img)[..., 3] > 0
    rows = np.nonzero(a.mean(axis=1) >= 0.9)[0]
    return img.crop((0, int(rows[0]), img.size[0], int(rows[-1]) + 1))


def fit(img, size):
    """img scaled to size's width, then its middle band stretched to size's height; the ends keep their shape."""
    w, h = size
    img = img.resize((w, round(img.size[1] * w / img.size[0])), Image.LANCZOS)
    top, bottom = round(img.size[1] * 0.3), round(img.size[1] * 0.7)
    mid = img.crop((0, top, w, bottom)).resize((w, h - top - (img.size[1] - bottom)), Image.LANCZOS)
    out = Image.new('RGBA', size)
    out.paste(img.crop((0, 0, w, top)), (0, 0))
    out.paste(mid, (0, top))
    out.paste(img.crop((0, bottom, w, img.size[1])), (0, top + mid.size[1]))
    return out


def ramp(images):
    """256 colours, dark to light: the TS art's opaque pixels by brightness, each step their mean colour."""
    px = np.concatenate([np.asarray(i.convert('RGBA')).reshape(-1, 4) for i in images])
    px = px[px[:, 3] > 0, :3].astype(np.float32)
    px = px[np.argsort(px.mean(axis=1), kind='stable')]
    return np.array([band.mean(axis=0) for band in np.array_split(px, 256)])


def recolour(stock, colours):
    """The stock region with each pixel's brightness rank mapped onto colours; alpha kept."""
    px = np.asarray(stock, dtype=np.float32).copy()
    lum = px[..., :3].mean(axis=2)
    seen = px[..., 3] > 0
    levels, which, counts = np.unique(lum[seen], return_inverse=True, return_counts=True)
    below = (np.cumsum(counts) - counts) / max(seen.sum() - 1, 1)  # equal brightness, equal rank
    rank = np.zeros(lum.shape)
    rank[seen] = below[which] ** DARKEN * 255
    px[..., :3] = colours[rank.astype(int)]
    return Image.fromarray(px.astype(np.uint8), 'RGBA')


def side_art(tmp):
    """{name: (canvas size, frames)} and the palette of one TS side's sidebar, read from tmp."""
    pal = ts_shp.load_pal(os.path.join(tmp, 'SIDEBAR.PAL'))
    return {n: ts_shp.decode_shp(os.path.join(tmp, n + '.SHP')) for n in SHPS}, pal


def extract(mix, tmp):
    """The TS side's sidebar SHPs and palette, from mix inside TIBSUN.MIX, into tmp."""
    tool = asset_packs.workspace_tool("tools/ts_extract.py", required=True)
    tib = steam_library.path(f"{TS_DIR}/TIBSUN.MIX")
    if not os.path.exists(tib):
        sys.exit(f"ts_sidebar_art.py: Tiberian Sun is not installed ({tib} not found)")
    names = [n + '.SHP' for n in SHPS] + ['SIDEBAR.PAL']
    subprocess.run([sys.executable, tool, tib, mix, "extract", tmp, *names], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    lost = [n for n in names if not os.path.exists(os.path.join(tmp, n))]
    if lost:
        sys.exit(f"ts_sidebar_art.py: not in Tiberian Sun's {mix}: {' '.join(lost)}")


def build():
    """{texture name: image} for every TS scene's pieces."""
    stock = atlas_regions(['UI_SIDEBAR_' + p.upper() for p in PIECES])
    made = {}
    for prefix, mix in SIDES.values():
        with tempfile.TemporaryDirectory() as tmp:
            extract(mix, tmp)
            shps, pal = side_art(tmp)
        radar = shps['RADAR'][1][-1]  # the open radar's empty screen: the crest and the map draw on it
        big = to_rgba(scale2x(scale2x(frame_indices(radar))), pal)
        made[f'{prefix}_radarbg'] = fit(opaque_rows(big), stock['UI_SIDEBAR_RADARBG'].size)
        colours = ramp([to_rgba(frame_indices(f), pal) for n in CHROME for f in shps[n][1]])
        for piece in PIECES[1:]:
            made[f'{prefix}_{piece}'] = recolour(stock['UI_SIDEBAR_' + piece.upper()], colours)
    return made


def main(argv):
    """Writes the textures as DDS, or with --preview one sheet of them all as a PNG."""
    made = build()
    if '--preview' in argv:
        imgs = list(made.values())
        sheet = Image.new('RGBA', (sum(i.size[0] for i in imgs), max(i.size[1] for i in imgs)), (255, 0, 255, 255))
        x = 0
        for img in imgs:
            sheet.alpha_composite(img, (x, 0))
            x += img.size[0]
        sheet.save(argv[argv.index('--preview') + 1])
        return
    os.makedirs(OUT, exist_ok=True)
    for name, img in made.items():
        with open(os.path.join(OUT, name.upper() + '.DDS'), 'wb') as f:
            f.write(dds_bytes(img))
        print('wrote', name.upper(), img.size)


if __name__ == '__main__':
    main(sys.argv[1:])
