#!/usr/bin/env python3
"""Probe: an original TS sidebar, empty with its radar closed, composed from one side's SHPs and SIDEBAR.PAL as TS
lays it out, for the mockup board's comparisons. Extract the pieces from SIDEC01.MIX or SIDEC02.MIX with ts_extract.py.

usage: ts_original_bar.py <dir of extracted SHPs> <out.png>
License: GPL v3.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from PIL import Image
import ts_shp
from ts_sidebar_art import frame_indices, to_rgba

def piece(d, pal, name, frame=0):
    """Frame frame of d's name.SHP as RGBA."""
    return to_rgba(frame_indices(ts_shp.decode_shp(f'{d}/{name}.SHP')[1][frame]), pal)

def bar(d, rows=10):
    """The whole sidebar with rows of cameo wells, at TS's own 168 px width."""
    pal = ts_shp.load_pal(f'{d}/SIDEBAR.PAL')
    h = 173 + 51 * rows + 21
    out = Image.new('RGBA', (168, h), (0, 0, 0, 255))
    out.alpha_composite(piece(d, pal, 'TABS'), (0, 0))
    out.alpha_composite(piece(d, pal, 'RADAR'), (0, 16))
    out.alpha_composite(piece(d, pal, 'SIDE1'), (0, 148))
    for i, n in enumerate(('REPAIR', 'SELL', 'POWER', 'WAYP')):
        out.alpha_composite(piece(d, pal, n), (32 + 27 * i, 143))
    for r in range(rows):
        out.alpha_composite(piece(d, pal, 'SIDE2'), (0, 173 + 51 * r))
    out.alpha_composite(piece(d, pal, 'SIDE3'), (0, 173 + 51 * rows))
    for x, n in zip((31, 60, 99, 129), ('R-UP', 'R-DN', 'R-UP', 'R-DN')):
        out.alpha_composite(piece(d, pal, n), (x, 173 + 51 * rows + 2))
    return out

if __name__ == '__main__':
    bar(sys.argv[1]).save(sys.argv[2])
