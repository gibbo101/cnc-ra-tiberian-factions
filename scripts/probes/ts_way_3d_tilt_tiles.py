"""Placeholder tiles for the live-render probe's tilted shapes (docs/units-drawn-live.md).

Usage: ts_way_3d_tilt_tiles.py <meshes_dir> <out_data_dir> <built RA_UNITS.XML> <host ZIP> [--ramp N] [--full]

A tilted shape has no sprite frame, so the launcher has no tile for it. This writes, under <out_data_dir>:
- XML/TILESETS/RA_UNITS.XML: the built one with a tile per tilted shape added to its RA_Units list. The launcher loads
  its tileset files by name and ignores any other.
- ART/TEXTURES/SRGB/RED_ALERT/UNITS/<host>.ZIP: a copy of <host ZIP> (a unit ZIP of the mod's own) with a transparent
  frame per tilted shape added. The launcher never opens a ZIP that no object type's art comes from.
Each frame is 4x4, or the size of its crop with --full, and its .meta gives the rectangle the probe draws the pose in:
the block's 32 crops together, grown by an eighth of the canvas each side, rounded to multiples of 4 (Tilt_Rect in
redalert/tf_unit_render.cpp). Units, canvases, frame counts and blocks follow LIVE_UNITS there.
"""
import json
import os
import shutil
import struct
import sys
import zipfile

RAMPS = range(1, 17)
FACINGS = 32
MARGIN_DIVISOR = 8
UNITS = [
    ("TSHVR", 192, 96, (0, 32)),
    ("TSAPC", 384, 64, (0, 32)),
    ("TSSONIC", 448, 64, (0, 32)),
    ("TSMCV", 384, 32, (0,)),
    ("TSLPST", 384, 32, (0,)),
    ("TSMEMP", 384, 32, (0,)),
    ("TSMWAR", 384, 32, (0,)),
    ("TSHARV", 384, 64, (0, 32)),
    ("TS4TNK", 512, 64, (0, 32)),
]
TINY = 4


def placeholder(w, h):
    """A fully transparent TGA of w x h, run-length encoded."""
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 10, 0, 0, 0, 0, 0, w, h, 32, 8)
    left, packets = w * h, bytearray()
    while left > 0:
        n = min(128, left)
        packets += bytes([0x80 | (n - 1), 0, 0, 0, 0])
        left -= n
    return header + bytes(packets)


def crops(path):
    """The padded crop of every sprite frame, from a TFM1 mesh's header."""
    with open(path, "rb") as f:
        magic, _, count = struct.unpack("<4sII", f.read(12))
        assert magic == b"TFM1", path
        return [struct.unpack("<4h", f.read(8)) for _ in range(count)]


def tilt_rect(canvas, block_crops):
    x0 = min(c[0] for c in block_crops)
    y0 = min(c[1] for c in block_crops)
    x1 = max(c[2] for c in block_crops)
    y1 = max(c[3] for c in block_crops)
    m = canvas // MARGIN_DIVISOR
    x0, y0, x1, y1 = max(0, x0 - m), max(0, y0 - m), min(canvas, x1 + m), min(canvas, y1 + m)
    pw, ph = (-(x1 - x0)) % 4, (-(y1 - y0)) % 4
    x0, x1 = (x0, x1 + pw) if x1 + pw <= canvas else (x0 - pw, x1)
    y0, y1 = (y0, y1 + ph) if y1 + ph <= canvas else (y0 - ph, y1)
    return [x0, y0, x1, y1]


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    meshes, out, base, host = args[:4]
    ramps = [int(sys.argv[sys.argv.index("--ramp") + 1])] if "--ramp" in sys.argv else RAMPS
    full = "--full" in sys.argv
    zip_dir = os.path.join(out, "ART", "TEXTURES", "SRGB", "RED_ALERT", "UNITS")
    xml_dir = os.path.join(out, "XML", "TILESETS")
    os.makedirs(zip_dir, exist_ok=True)
    os.makedirs(xml_dir, exist_ok=True)
    host_name = os.path.splitext(os.path.basename(host))[0]
    out_zip = os.path.join(zip_dir, os.path.basename(host))
    shutil.copyfile(host, out_zip)
    tiles = []
    with zipfile.ZipFile(out_zip, "a", zipfile.ZIP_DEFLATED) as z:
        for name, canvas, frames, firsts in UNITS:
            all_crops = crops(os.path.join(meshes, f"{name}.tfm"))
            for first in firsts:
                rect = tilt_rect(canvas, all_crops[first:first + FACINGS])
                meta = json.dumps({"size": [canvas, canvas], "crop": rect})
                frame = placeholder(rect[2] - rect[0], rect[3] - rect[1]) if full else placeholder(TINY, TINY)
                for ramp in ramps:
                    for f in range(FACINGS):
                        shape = first + f + frames * ramp
                        member = f"{host_name.lower()}-tilt-{name.lower()}{shape:05d}"
                        z.writestr(member + ".tga", frame)
                        z.writestr(member + ".meta", meta)
                        tiles.append((name, shape, f"{host_name.lower()}\\{member}.tga"))
                print(f"{name} block {first}: rect {rect}, {len(ramps) * FACINGS} tilted shapes")
    body = "".join(f"\t<Tile>\n\t\t<Key>\n\t\t\t<Name>{n}</Name>\n\t\t\t<Shape>{s}</Shape>\n\t\t</Key>\n"
                   f"\t\t<Value>\n\t\t\t<Frames>\n\t\t\t\t<Frame>{fr}</Frame>\n\t\t\t</Frames>\n\t\t</Value>\n\t</Tile>\n"
                   for n, s, fr in tiles)
    with open(base) as f:
        built = f.read()
    end = built.rfind("</Tiles>")
    assert end > 0 and 'name="RA_Units"' in built, base
    with open(os.path.join(xml_dir, "RA_UNITS.XML"), "w") as f:
        f.write(built[:end] + body + built[end:])
    print(f"wrote {len(tiles)} tiles into {os.path.basename(host)}")


main()
