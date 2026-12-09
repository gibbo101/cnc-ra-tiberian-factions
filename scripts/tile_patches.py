"""A map's picture as the launcher's per-map tile patches (docs/ts-theatres.md).

`files(key, picture, cell_px)` cuts `picture` (whole cells, from the map bounds' top-left) into 8 by 8 cell patches,
as {path below the mod folder: bytes}: DATA\\XML\\TILEPATCHES\\MAPS\\RA\\<KEY>_MAPPATCHES.XML,
DATA\\XML\\TILEPATCHES\\PATCHES\\RA_<KEY>_<n>_PATCH.XML and one DXT1 DDS a cell under
DATA\\ART\\TEXTURES\\SRGB\\PATCHES\\RA_<KEY>_<n>\\.
"""
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cameo_dds  # noqa: E402

PATCH = 8
ORIGIN = 1  # the launcher places patch position 0 one cell up and left of the map bounds' top-left


def dxt1_dds(img):
    """A DXT1 DDS of an RGB image with every mip level down to 1x1."""
    cur = img.convert("RGB")
    levels = []
    while True:
        levels.append(cameo_dds._dxt1_level(np.asarray(cur)))
        if cur.size == (1, 1):
            break
        cur = cur.resize((max(1, cur.width // 2), max(1, cur.height // 2)), Image.BOX)
    return cameo_dds._header(img.width, img.height, len(levels), len(levels[0])) + b"".join(levels)


def files(key, picture, cell_px):
    """The patch files of a picture, {path: bytes}."""
    w, h = picture.width // cell_px, picture.height // cell_px
    out, entries, n = {}, [], 0
    for py in range(0, h, PATCH):
        for px in range(0, w, PATCH):
            n += 1
            name = f"RA_{key}_{n:04d}".upper()
            tiles = []
            for ty in range(py, min(py + PATCH, h)):
                for tx in range(px, min(px + PATCH, w)):
                    lx, ly = tx - px, ty - py
                    tex = f"pa{n:04d}.tem-{lx}_{ly}"
                    tile = picture.crop((tx * cell_px, ty * cell_px, (tx + 1) * cell_px, (ty + 1) * cell_px))
                    out[f"DATA\\ART\\TEXTURES\\SRGB\\PATCHES\\{name}\\{tex.upper()}-00.DDS"] = dxt1_dds(tile)
                    tiles.append(f"    <Entry>\n     <TextureName>{tex}</TextureName>\n"
                                 f"     <X>{lx}</X>\n     <Y>{ly}</Y>\n    </Entry>")
            xml = ('<?xml version="1.0" encoding="utf-8"?>\n<XML>\n  <TileOverridePatchClass>\n'
                   f"   <PatchName>{name}</PatchName>\n   <DirectoryPath>PATCHES\\{name}\\</DirectoryPath>\n"
                   "   <FPS>5</FPS>\n   <Tiles>\n" + "\n".join(tiles) +
                   "\n   </Tiles>\n  </TileOverridePatchClass>\n</XML>\n")
            out[f"DATA\\XML\\TILEPATCHES\\PATCHES\\{name}_PATCH.XML"] = xml.replace("\n", "\r\n").encode("utf-8")
            entries.append(f"   <Entry>\n    <X>{px + ORIGIN}</X>\n    <Y>{py + ORIGIN}</Y>\n    <PatchName>{name}</PatchName>\n   </Entry>")
    xml = ('<?xml version="1.0" encoding="utf-8"?>\n<XML>\n <MapPatchingDataClass>\n  <PatchPositions>\n'
           + "\n".join(entries) + "\n  </PatchPositions>\n </MapPatchingDataClass>\n</XML>\n")
    out[f"DATA\\XML\\TILEPATCHES\\MAPS\\RA\\{key.upper()}_MAPPATCHES.XML"] = xml.replace("\n", "\r\n").encode("utf-8")
    return out
