"""Probe: per-map TILEPATCHES as a whole-map picture laid over a map's cells.

Writes loose patch XMLs and 128 px DDS tiles into a mod folder for each map named: a grid of 8 by 8
patches covering the map's bounds, each tile labelled with its map-relative cell and crossed by
2:1 diagonal lines drawn in map pixels, so seams and a broken diagonal show at a glance.
"""
import argparse
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import dds_dxt5  # noqa: E402
import meg_extract  # noqa: E402
import official_map_hybrid  # noqa: E402
import steam_library  # noqa: E402

CELL = 128
PATCH = 8
MIPS = 8
HEADER_SOURCE = r"DATA\ART\TEXTURES\SRGB\PATCHES\RA_SCM128EA_0015\PA0015.TEM-2_1-00.DDS"


def map_bounds(game_dir, ini_name):
    text = official_map_hybrid.read_official_map(game_dir, ini_name).decode("latin-1")
    section, vals = None, {}
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("["):
            section = line[1:-1]
        elif section == "Map" and "=" in line:
            k, v = line.split("=", 1)
            vals[k] = v
    return int(vals["X"]), int(vals["Y"]), int(vals["Width"]), int(vals["Height"])


def picture(w, h, label):
    """The test picture for a map of w by h cells, in map pixels."""
    rng = np.random.default_rng(1)
    yy, xx = np.mgrid[0:h * CELL, 0:w * CELL]
    base = np.stack([60 + 40 * np.sin(xx / 300.0), 90 + 30 * np.cos(yy / 260.0), 50 + 0 * xx], -1)
    checker = ((xx // CELL + yy // CELL) % 2)[..., None] * 18
    img = np.clip(base + checker + rng.normal(0, 4, base.shape), 0, 255).astype(np.uint8)
    pic = Image.fromarray(img, "RGB")
    d = ImageDraw.Draw(pic)
    # TS-road slope lines (2:1) and true 45-degree lines, continuous across cells.
    for c in range(-h * CELL, w * CELL + 2 * h * CELL, 3 * CELL):
        d.line([(c, 0), (c + 2 * h * CELL, h * CELL)], fill=(230, 200, 60), width=9)
    for c in range(-h * CELL, w * CELL + h * CELL, 5 * CELL):
        d.line([(c, 0), (c + h * CELL, h * CELL)], fill=(80, 200, 230), width=5)
    font = ImageFont.load_default(size=30)
    for cy in range(h):
        for cx in range(w):
            d.text((cx * CELL + 10, cy * CELL + 10), f"{cx},{cy}", fill=(255, 255, 255), font=font)
            d.text((cx * CELL + 10, cy * CELL + 84), label, fill=(255, 120, 200), font=font)
    return pic


def patch_header(game_dir):
    """The 128-byte DDS header of a stock 128 px DXT5 patch tile, mips included."""
    return meg_extract.read_member(os.path.join(game_dir, "Data", "TEXTURES_PATCHES_SRGB.MEG"), HEADER_SOURCE)[:128]


def write_map(mod, game, key, pic, header):
    """Slices `pic` (whole cells of 128 px, from the map's top-left cell) into a map's patches."""
    w, h = pic.width // CELL, pic.height // CELL
    xml_dir = os.path.join(mod, "Data", "XML", "TILEPATCHES")
    tex_dir = os.path.join(mod, "Data", "ART", "TEXTURES", "SRGB", "PATCHES")
    os.makedirs(os.path.join(xml_dir, "MAPS", game), exist_ok=True)
    os.makedirs(os.path.join(xml_dir, "PATCHES"), exist_ok=True)
    entries, n = [], 0
    for py in range(0, h, PATCH):
        for px in range(0, w, PATCH):
            n += 1
            name = f"{game}_{key}_{n:04d}"
            folder = os.path.join(tex_dir, name.upper())
            os.makedirs(folder, exist_ok=True)
            tiles = []
            for ty in range(py, min(py + PATCH, h)):
                for tx in range(px, min(px + PATCH, w)):
                    lx, ly = tx - px, ty - py
                    tex = f"pa{n:04d}.tem-{lx}_{ly}"
                    tile = pic.crop((tx * CELL, ty * CELL, (tx + 1) * CELL, (ty + 1) * CELL))
                    data = header + dds_dxt5.encode_with_mips(tile, MIPS)
                    with open(os.path.join(folder, f"{tex.upper()}-00.DDS"), "wb") as f:
                        f.write(data)
                    tiles.append(f"    <Entry>\n     <TextureName>{tex}</TextureName>\n"
                                 f"     <X>{lx}</X>\n     <Y>{ly}</Y>\n    </Entry>")
            with open(os.path.join(xml_dir, "PATCHES", f"{name.upper()}_PATCH.XML"), "w", newline="\r\n") as f:
                f.write('<?xml version="1.0" encoding="utf-8"?>\n<XML>\n  <TileOverridePatchClass>\n'
                        f"   <PatchName>{name}</PatchName>\n   <DirectoryPath>PATCHES\\{name}\\</DirectoryPath>\n"
                        "   <FPS>5</FPS>\n   <Tiles>\n" + "\n".join(tiles) +
                        "\n   </Tiles>\n  </TileOverridePatchClass>\n</XML>\n")
            entries.append(f"   <Entry>\n    <X>{px}</X>\n    <Y>{py}</Y>\n    <PatchName>{name}</PatchName>\n   </Entry>")
    with open(os.path.join(xml_dir, "MAPS", game, f"{key.upper()}_MAPPATCHES.XML"), "w", newline="\r\n") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n<XML>\n <MapPatchingDataClass>\n  <PatchPositions>\n'
                + "\n".join(entries) + "\n  </PatchPositions>\n </MapPatchingDataClass>\n</XML>\n")
    return n


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("mod", help="mod folder (holds Data/)")
    ap.add_argument("maps", nargs="+", help="official map INI names, e.g. scm05ea.ini")
    args = ap.parse_args()
    game_dir = str(steam_library.path("common/CnCRemastered"))
    header = patch_header(game_dir)
    for ini in args.maps:
        x, y, w, h = map_bounds(game_dir, ini)
        key = os.path.splitext(ini)[0]
        n = write_map(args.mod, "RA", key, picture(w, h, key.upper()), header)
        print(f"{key}: {w}x{h} cells at ({x},{y}), {n} patches")


if __name__ == "__main__":
    main()
