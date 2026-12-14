#!/usr/bin/env python3
"""
Rebuild RA_MAIN_MENU.BUI with our custom main-menu layout:
  - remove START NEW GAME (no GDI/Nod campaign exists)
  - promote MISSION SELECT to the top
  - close the gap so the remaining 9 buttons are a contiguous list
  - draw the buttons with the menu's own steel texture set and green labels
  - green BUILD / VERSION lines and copyright line, TD's neutral box sheen, and the Bonus Gallery's
    new-content glow in green on its own row

HOW THE .BUI WORKS (docs/bui-front-end-modding.md)
  File = 0x24-byte "CH" header + zlib stream.
    [0x08] u32 hash  -- NOT validated by the launcher (can be left stale)
    [0x10] u32       -- compressed length (must equal len(zlib stream))
  Decompressed payload = tag-based scene graph. Each menu button has a frame
  rect tag `02 10` (16 bytes = 4 LE floats x,y,w,h, screen-normalized) and a
  tint tag `03 10` (RGBA). Editing a button's rect Y repositions the whole
  button (frame + label move together).

THE KEY CONSTRAINT
  The launcher CRASHES on load if the BUI file size changes. Rect and tint edits
  overwrite floats in place; a string may change length inside its own leaf node,
  since containers count children rather than bytes. After recompressing we PAD
  the file back to the original byte size with trailing zeros (zlib stops at its
  own stream end, so the pad is ignored); the stream must fit inside that size.

GOTCHAS
  - Tag offsets must be found by exact `b'\x02\x10'` position; eyeballing is off.
  - Far-off-screen / negative coords get clamped (aspect-dependent, e.g. a button
    "peeks" at ultrawide), so we HIDE START by zero-size + alpha 0, not by moving
    it off-screen.
  - The frame rect that controls a given visible row is NOT inside that row's
    text block (off-by-one). We address rects by their absolute file offset,
    verified against expected values below.
"""
import sys, zlib, struct

BASE = sys.argv[1] if len(sys.argv) > 1 else 'scripts/bui_work/RA_MAIN_MENU.base.BUI'
OUT  = sys.argv[2] if len(sys.argv) > 2 else 'scripts/bui_work/RA_MAIN_MENU.edited.BUI'

d = open(BASE, 'rb').read()
ORIG_SIZE = len(d)
raw = bytearray(zlib.decompress(d[0x24:]))

def rd(off):
    return tuple(round(x, 4) for x in struct.unpack_from('<4f', raw, off + 2))

def set_rect(off, x, y, w, h):
    assert raw[off:off+2] == b'\x02\x10', f'no rect tag at {off}'
    struct.pack_into('<4f', raw, off + 2, x, y, w, h)

def set_y(off, y):
    assert raw[off:off+2] == b'\x02\x10', f'no rect tag at {off}'
    struct.pack_into('<f', raw, off + 2 + 4, y)

def set_alpha(off, a):
    assert raw[off:off+2] == b'\x03\x10', f'no tint tag at {off}'
    struct.pack_into('<f', raw, off + 2 + 12, a)

# --- verify we're operating on the expected base BUI -------------------------
EXPECT = {2739:(0.0052,0.0,0.9896,0.1049), 3128:(0.0052,0.0995,0.9896,0.1049),
          3517:(0.0052,0.1989,0.9896,0.1049), 3907:(0.0052,0.2984,0.9896,0.1049),
          8740:(0.0052,0.3978,0.9896,0.1049), 4293:(0.0052,0.4973,0.9896,0.1049),
          4685:(0.0052,0.5967,0.9896,0.1049), 7171:(0.0052,0.6962,0.9896,0.1049),
          7579:(0.0052,0.7957,0.9896,0.1049), 7966:(0.0052,0.8951,0.9896,0.1049)}
for off, exp in EXPECT.items():
    got = rd(off)
    assert got == exp, f'rect@{off} expected {exp} got {got} -- base BUI changed; re-derive offsets'

# --- hide START NEW GAME (rect@2739): zero-size + transparent ----------------
set_rect(2739, 0.0052, 0.0, 0.0001, 0.0001)   # ~zero size, in-range coords (no clamp)
set_alpha(2757, 0.0)                           # its tint alpha -> fully transparent

# --- reposition the 9 remaining buttons into a contiguous list --------------
# offset -> original row label -> new Y (0.0995 row spacing from 0.0)
set_y(3517, 0.0)      # MISSION SELECT   -> row 0 (top)
set_y(3128, 0.0995)   # LOAD GAME        -> row 1
set_y(3907, 0.1989)   # SKIRMISH & ONLINE-> row 2
set_y(8740, 0.2984)   # LAN MODE         -> row 3
set_y(4293, 0.3978)   # REPLAY / OBSERVER-> row 4
set_y(4685, 0.4973)   # BONUS GALLERY    -> row 5
set_y(7171, 0.5967)   # OPTIONS          -> row 6
set_y(7579, 0.6962)   # HELP             -> row 7
set_y(7966, 0.7957)   # EXIT GAME        -> row 8

# --- the Bonus Gallery's new-content glow follows its button up a row ---------
assert rd(5090) == (0.0, 0.5895, 1.0, 0.1175), 'bonus notification rect moved'
set_y(5090, 0.4901)   # keeps the stock 0.0072 offset above BONUS GALLERY

# --- the BUILD / VERSION lines: green like the button labels, not RA red -------
for off in (11977, 12271):
    assert raw[off:off+2] == b'\x03\x10' and rd(off)[:3] == (0.6863, 0.0, 0.0), f'tint@{off} moved'
    struct.pack_into('<4f', raw, off + 2, 0.40, 0.85, 0.40, 1.0)

# --- the copyright line: its group's red tint colours the white text and (c) quad; same green, stock alpha
assert raw[33228:33230] == b'\x02\x10' and raw[33246:33248] == b'\x03\x10', 'legal group tags moved'
assert rd(33228) == (0.3198, 0.9685, 0.3568, 0.0167) and rd(33246) == (1.0, 0.0, 0.0, 0.6039), 'legal group moved'
struct.pack_into('<3f', raw, 33246 + 2, 0.40, 0.85, 0.40)

# --- buttons: the menu's own steel texture set and green labels --------------
# The stock set is shared with the in-game sell/repair buttons, so the menu names its own
# (built by gui_texturesets_build.py, same length). The label style is FONTLIBRARY.BFD's
# "24 Point Regular Outline Green", the one TD's menu uses: a string property is a leaf node
# [u32 id=3][u32 size][u16 len][ascii] and containers count children rather than bytes, so
# the longer name only changes its own leaf header (docs/bui-front-end-modding.md).
def string_leaf(s):
    return struct.pack('<IIH', 3, len(s) + 2, len(s)) + s

STOCK_SET, MENU_SET = b'TacticalSidebarSellRepairButton', b'TF_MainMenuSteelButton_Textures'
RED_LABEL = string_leaf(b'24 Point Regular Outline Red')
GREEN_LABEL = string_leaf(b'24 Point Regular Outline Green')
assert len(MENU_SET) == len(STOCK_SET)
assert raw.count(STOCK_SET) == 11 and raw.count(RED_LABEL) == 11, 'base BUI changed; recount buttons'
raw = bytearray(bytes(raw).replace(STOCK_SET, MENU_SET).replace(RED_LABEL, GREEN_LABEL))

# --- the box's sweeping sheen: TD's neutral effect instead of RA's red one ----
# GUIEFFECTS.CFX: Scanline_Sheen_Red draws ra_ui_scan_sheen_red, Scanline_Sheen ui_scan_sheen.
# An effect name is a leaf [u32 id=0x16][u32 size][17 <len+2>][u16 len][ascii], encoded as in
# TD's screens.
def effect_leaf(s):
    return struct.pack('<IIBBH', 0x16, len(s) + 4, 0x17, len(s) + 2, len(s)) + s

RED_SHEEN, PLAIN_SHEEN = effect_leaf(b'Scanline_Sheen_Red'), effect_leaf(b'Scanline_Sheen')
assert raw.count(RED_SHEEN) == 1, 'base BUI changed; find the sheen effect again'
raw = bytearray(bytes(raw).replace(RED_SHEEN, PLAIN_SHEEN))

# --- the new-content glow in TD green (texture leaf: id 2, same shape as a string) -----
def texture_leaf(s):
    return struct.pack('<IIH', 2, len(s) + 2, len(s)) + s

RED_GLOW, GREEN_GLOW = texture_leaf(b'ra_ui_bonusbuttonhighlight'), texture_leaf(b'ui_bonusbuttonhighlight')
assert raw.count(RED_GLOW) == 1, 'base BUI changed; find the bonus glow again'
raw = bytearray(bytes(raw).replace(RED_GLOW, GREEN_GLOW))

# --- recompress, fix header, pad back to the ORIGINAL file size --------------
comp = zlib.compress(bytes(raw), 9)
hdr = bytearray(d[:0x24])
struct.pack_into('<I', hdr, 0x10, len(comp))
body = bytes(hdr) + comp
pad = ORIG_SIZE - len(body)
assert pad >= 0, f'edited BUI larger than original ({len(body)} > {ORIG_SIZE}); cannot pad'
open(OUT, 'wb').write(body + b'\x00' * pad)
print(f'wrote {OUT}: {len(body)+pad} bytes (orig {ORIG_SIZE}, pad {pad}, complen {len(comp)})')
