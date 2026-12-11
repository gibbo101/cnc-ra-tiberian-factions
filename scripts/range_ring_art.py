#!/usr/bin/env python3
"""Write the range rings' line art (docs/range-rings.md): straight pieces in house green, one frame per step and
weight, packed as RED_ALERT/VFX/TFRLINE.ZIP, its TFRLINE tiles in RA_VFX.XML, and redalert/tf_ring_line_art.h, the
table the DLL lays rings from.

usage: range_ring_art.py

The launcher draws a sprite unrotated and centred on a whole classic pixel, so a ring is laid from pieces whose
ends fall on whole pixels and meet without overlapping. Each piece is a whole-pixel step: a weapon's octagon edge
is a run of (1, 2) or (2, 1) steps, and a circle's eighth runs four steps near its 32-gon's edges.
License: GPL v3.
"""
import io
import json
import math
import os
import zipfile

from PIL import Image, ImageDraw

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(REPO, 'resources/remaster_mods/Vanilla_RA/Data/ART/TEXTURES/SRGB/RED_ALERT/VFX/TFRLINE.ZIP')
HEADER = os.path.join(REPO, 'redalert/tf_ring_line_art.h')
TILESET = os.path.join(REPO, 'resources/remaster_mods/Vanilla_RA/Data/XML/TILESETS/RA_VFX.XML')
BEGIN = '\t\t\t\t<!-- TF: range ring segments, written by scripts/range_ring_art.py -->\n'
END = '\t\t\t\t<!-- TF: end of range ring segments -->\n'
AFTER = '<Frame>tfpwroff\\tfpwroff-0000.tga</Frame>'

HD = 128 / 24                 # HD pixels per classic pixel
SUPER = 4                     # supersampling for the anti-aliased edge
OCTAGON_STEP = (1, 2)         # Distance's octagon edges run along this step and its mirrors
OCTAGON_RUNS = [1, 2, 4, 8, 16, 32]
CIRCLE_STEPS = [(1, 10), (3, 10), (8, 15), (9, 11)]  # a circle's first eighth, from (R, 0) toward the diagonal
CIRCLE_RUNS = [1, 2, 4, 8]
WEIGHTS = [7, 4]              # HD pixels across: buildings, units
OVERLAP = 0.5                 # HD pixels each end runs past its pixel, so joins never show a gap
HOUSE_GREEN = (0, 255, 0)     # the launcher paints this in the owner's team colour


def mirrors(step):
    """The step's four undirected mirror images, as the DLL normalises them: y > 0, or y == 0 and x > 0."""
    a, b = step
    return [(a, b), (-a, b), (b, a), (-b, a)]


def pieces():
    out = []
    for step, runs in [(OCTAGON_STEP, OCTAGON_RUNS)] + [(s, CIRCLE_RUNS) for s in CIRCLE_STEPS]:
        for x, y in mirrors(step):
            for run in runs:
                out.append((x * run, y * run))
    return out


def half(v):
    return v // 2  # floor, matching TF_Ring_Half in the DLL


def canvas(vx, vy, weight):
    """The square canvas side in classic pixels: a multiple of 3, so it is whole in HD pixels."""
    reach = max(abs(half(vx)), abs(vx - half(vx)), abs(half(vy)), abs(vy - half(vy))) + weight / HD + 1
    side = 2 * math.ceil(reach)
    return side + (-side) % 3


def frame(vx, vy, weight, side):
    """The piece from (-half) to (v - half) around the canvas centre, square-ended, and its crop box."""
    size = round(side * HD)
    big = Image.new('L', (size * SUPER, size * SUPER), 0)
    c = size * SUPER / 2
    sx, sy = -half(vx) * HD, -half(vy) * HD
    ex, ey = sx + vx * HD, sy + vy * HD
    length = math.hypot(ex - sx, ey - sy)
    ux, uy = (ex - sx) / length, (ey - sy) / length
    sx, sy, ex, ey = sx - ux * OVERLAP, sy - uy * OVERLAP, ex + ux * OVERLAP, ey + uy * OVERLAP
    nx, ny = -uy * weight / 2, ux * weight / 2
    corners = [(sx + nx, sy + ny), (ex + nx, ey + ny), (ex - nx, ey - ny), (sx - nx, sy - ny)]
    ImageDraw.Draw(big).polygon([(c + x * SUPER, c + y * SUPER) for x, y in corners], fill=255)
    alpha = big.resize((size, size), Image.LANCZOS)
    image = Image.new('RGBA', (size, size), HOUSE_GREEN + (0,))
    image.putalpha(alpha)
    box = alpha.getbbox()
    return image.crop(box), {"size": [size, size], "crop": list(box)}


def tiles(count):
    """The TFRLINE tiles, one per frame, in the tileset's indentation."""
    t = '\t' * 4
    out = [BEGIN]
    for i in range(count):
        out.append(f'{t}<Tile>\n{t}\t<Key>\n{t}\t\t<Name>TFRLINE</Name>\n{t}\t\t<Shape>{i}</Shape>\n{t}\t</Key>\n'
                   f'{t}\t<Value>\n{t}\t\t<Frames>\n{t}\t\t\t<Frame>tfrline\\tfrline-{i:04d}.tga</Frame>\n'
                   f'{t}\t\t</Frames>\n{t}\t</Value>\n{t}</Tile>\n')
    out.append(END)
    return ''.join(out)


def write_tiles(count):
    """Puts the tiles between the markers, or after the power-off sign's tile the first time."""
    text = open(TILESET, encoding='utf-8', newline='').read()
    if BEGIN in text:
        text = text[:text.index(BEGIN)] + tiles(count) + text[text.index(END) + len(END):]
    else:
        at = text.index('</Tile>', text.index(AFTER)) + len('</Tile>')
        at = text.index('\n', at) + 1
        text = text[:at] + tiles(count) + text[at:]
    open(TILESET, 'w', encoding='utf-8', newline='').write(text)


def main():
    table = pieces()
    sides = [canvas(x, y, max(WEIGHTS)) for x, y in table]
    with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
        index = 0
        for weight in WEIGHTS:
            for (x, y), side in zip(table, sides):
                tga, meta = frame(x, y, weight, side)
                buf = io.BytesIO()
                tga.save(buf, format='TGA')
                z.writestr(f'tfrline-{index:04d}.tga', buf.getvalue())
                z.writestr(f'tfrline-{index:04d}.meta', json.dumps(meta, separators=(',', ':')))
                index += 1
    write_tiles(index)
    with open(HEADER, 'w') as h:
        h.write('// Written by scripts/range_ring_art.py: the pieces of TFRLINE.ZIP, the same for each weight.\n')
        h.write('#ifndef TF_RING_LINE_ART_H\n#define TF_RING_LINE_ART_H\n\n')
        h.write('struct TFRingLinePiece\n{\n    short X;\n    short Y;\n    short Canvas;\n};\n\n')
        h.write(f'const int TF_RING_LINE_PIECES = {len(table)};\n')
        h.write('const TFRingLinePiece TFRingLinePieces[TF_RING_LINE_PIECES] = {\n')
        for (x, y), side in zip(table, sides):
            h.write(f'    {{{x}, {y}, {side}}},\n')
        h.write('};\n')
        h.write(f'const int TF_RING_OCTAGON_LONGEST_RUN = {max(OCTAGON_RUNS)};\n')
        h.write(f'const int TF_RING_CIRCLE_STEPS = {len(CIRCLE_STEPS)};\n')
        h.write('const int TFRingCircleStep[TF_RING_CIRCLE_STEPS][2] = {'
                + ', '.join(f'{{{a}, {b}}}' for a, b in CIRCLE_STEPS) + '};\n')
        h.write(f'const int TF_RING_CIRCLE_LONGEST_RUN = {max(CIRCLE_RUNS)};\n')
        h.write('\n#endif\n')
    print('wrote', OUT, os.path.getsize(OUT), 'bytes,', index, 'frames, and', HEADER)


if __name__ == '__main__':
    main()
