#!/usr/bin/env python3
"""Fire points of TS Nod units whose HD art ships none, read off the HD model their frames were drawn from and
written as the art's muzzle table (frame, x y per barrel, then their mean), which ts_pack_hd_buildings.py's
barrel_muzzle turns into redalert/<ini>_muzzle.h:

  tssubtank  the Devil's Tongue's two side flame cannons, driving frames 0-31: its model (ts-subtank-hd-3d.zip) is
             one merged mesh, so the right cannon is its outermost strip on that side, whose front is the mouth, mirrored
             for the left (the voxel strips differ by a voxel side to side)
  tsapache   the Harpy's chin gun (muzzle_ring in the TS Nod 3D models zip), frames 0-31

Each mouth is the front face of its part, projected through the art's own camera (its README) for the 32 facings.

Usage: ts_glb_muzzle.py UNIT GLB [--check OUT_PNG]   (--check marks the points on the art's frames)
License: GPL v3.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ts_hmec_muzzle import canvas_point, glb_nodes, mouth  # noqa: E402
import ts_pack_hd_buildings as packer  # noqa: E402

ART = os.path.join(HERE, "..", "resources", "custom-art", "ts-units-hd")

# unit -> (parts right to left as they face: (mesh, south min, south max) in cells, or None for the right part
# mirrored, the camera's unit position on the 384 canvas, the table's file name). Both cameras: 32 degrees above the
# ground, 192 canvas px a cell.
UNITS = {
    "tssubtank": ((("hull_dummy01", 0.42, 1.0), None), (192.0, 190.8), "muzzle.txt"),
    "tsapache": ((("muzzle_ring", -1.0, 1.0),), (192.0, 191.0), "gun.txt"),
}
ELEV = math.radians(32)
PX_PER_CELL = 192


def points(unit, glb):
    """[facing][barrel] -> canvas (x, y)."""
    parts, origin, _ = UNITS[unit]
    nodes = glb_nodes(glb)
    mouths = []
    for part in parts:
        if part is None:
            fwd, up, side = mouths[0]
            mouths.append((fwd, up, -side))
            continue
        mesh, z0, z1 = part
        pts = nodes[mesh]
        mouths.append(mouth(pts[(pts[:, 2] >= z0) & (pts[:, 2] <= z1)]))
    return [[canvas_point(fwd, up, side, f, origin=origin, elev=ELEV, px_per_cell=PX_PER_CELL)
             for fwd, up, side in mouths] for f in range(32)]


def write_table(unit, pts):
    parts, origin, name = UNITS[unit]
    path = os.path.join(ART, unit, name)
    meshes = [f"{p[0]} south {p[1]}..{p[2]}" if p else "the same mirrored" for p in parts]
    lines = [f"{unit.upper()}: fire points on the 384 x 384 canvas for frames 0-31 (canvas px), the front of "
             f"{'; '.join(meshes)} (right to left as they face),",
             f"projected from the HD model through the art's camera (unit position {origin}) by "
             "scripts/ts_glb_muzzle.py; the last pair is their mean.", "",
             "frame  " + "  ".join(f"{'barrel ' + str(b + 1):>15}" for b in range(len(parts))) + "             mean"]
    for f, row in enumerate(pts):
        mx = sum(x for x, _ in row) / len(row)
        my = sum(y for _, y in row) / len(row)
        lines.append(f"{f:5d}  " + "  ".join(f"{x:7.1f} {y:7.1f}" for x, y in row) + f"  {mx:7.1f} {my:7.1f}")
    with open(path, "w") as out:
        out.write("\n".join(lines) + "\n")
    print(f"wrote {os.path.relpath(path)}")
    return path


def check(unit, pts, out_png):
    from PIL import Image, ImageDraw
    tiles = []
    for f in range(0, 32, 4):
        im = Image.open(os.path.join(ART, unit, "frames", f"{unit}-{f:04d}.png")).convert("RGBA")
        bg = Image.new("RGBA", im.size, (90, 100, 80, 255))
        bg.alpha_composite(im)
        d = ImageDraw.Draw(bg)
        for b, (x, y) in enumerate(pts[f]):
            colour = ((255, 80, 40, 255), (60, 160, 255, 255))[b % 2]
            d.ellipse((x - 4, y - 4, x + 4, y + 4), outline=colour, width=2)
        d.text((6, 6), f"facing {f}", fill=(255, 255, 255, 255))
        tiles.append(bg)
    sheet = Image.new("RGBA", (384 * 4, 384 * 2))
    for i, tile in enumerate(tiles):
        sheet.paste(tile, ((i % 4) * 384, (i // 4) * 384))
    sheet.save(out_png)
    print(f"wrote {out_png}")


def main(argv):
    if len(argv) < 2 or argv[0] not in UNITS:
        sys.exit(__doc__)
    unit, glb = argv[0], argv[1]
    pts = points(unit, glb)
    table = write_table(unit, pts)
    packer.write_barrel_muzzle(unit.upper(), table, (384, 384), ((0, 32),))
    if "--check" in argv:
        check(unit, pts, argv[argv.index("--check") + 1])


if __name__ == "__main__":
    main(sys.argv[1:])
