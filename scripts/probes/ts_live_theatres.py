#!/usr/bin/env python3
"""Builds the TS theatres overlay for the live TS terrain probe: TS_Terrain_Temperate and TS_Terrain_Snow, each the
built RA tileset of the theatre it borrows renamed, plus the tile entries and art of each map ts_live_terrain.py built
for it, listed in a loose TILESETS.XML and given launcher slots 6 and 7 (docs/theatres-ra-style.md).

usage: ts_live_theatres.py --out DIR [--temperate MAPDIR...] [--snow MAPDIR...]

Copy the overlay's Data/ over a deployed Vanilla_RA built from the same checkout.

License: GPL v3.
"""
import argparse
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import meg_extract  # noqa: E402
import steam_library  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
BUILT = os.path.join(REPO, "build/remaster/Vanilla_RA/Data/XML")
TILE = re.compile(r"\t\t\t<Tile>.*?</Tile>\r?\n", re.S)
KEY = re.compile(r"<Name>(.*?)</Name>\s*<Shape>(\d+)</Shape>")

# Each TS theatre: its tileset name, the RA tileset it copies and the RA art folder its root shares.
THEATRES = (("TS_Terrain_Temperate", "RA_Terrain_Temperate", "TEMPERATE"),
            ("TS_Terrain_Snow", "RA_Terrain_Snow", "SNOW"))


def tileset(name, base, map_dirs):
    """The tileset `name`: the built `base` renamed, with every <Tile> of the maps' tileset.xml added, later maps
    winning a name both use."""
    text = open(os.path.join(BUILT, "TILESETS", base.upper() + ".XML"), encoding="latin-1").read()
    if text.count(f'name="{base}"') != 1:
        sys.exit(f"{base}: the built tileset no longer names itself once")
    text = text.replace(f'name="{base}"', f'name="{name}"')
    tiles = {}
    for d in map_dirs:
        for tile in TILE.findall(open(os.path.join(d, "tileset.xml"), encoding="latin-1").read()):
            tiles[KEY.search(tile).groups()] = tile.replace("\r\n", "\n")
    end = text.rindex("</Tiles>")
    return text[:end] + "".join(tiles.values()) + text[end:], len(tiles)


def build(out, temperate, snow):
    data = os.path.join(out, "Data")
    config = os.path.join(steam_library.path("common/CnCRemastered/Data"), "CONFIG.MEG")
    index = meg_extract.read_member(config, "DATA\\XML\\TILESETS.XML").decode("latin-1")
    anchor = "<File>Tilesets\\RA_Terrain_Interior.xml</File>"
    if index.count(anchor) != 1:
        sys.exit("the stock TILESETS.XML no longer lists RA_Terrain_Interior once")
    index = index.replace(anchor, anchor + "".join(f"\n\t<File>Tilesets\\{t}.xml</File>" for t, _b, _f in THEATRES))
    constants = open(os.path.join(BUILT, "GameConstants_Mod.xml"), encoding="latin-1").read()
    slots = "<Tileset>TD_Terrain_Winter</Tileset>"
    if constants.count(slots) != 1:
        sys.exit("GameConstants_Mod.xml no longer ends its theatre slots with TD_Terrain_Winter")
    constants = constants.replace(slots, slots + "".join(f"\n            <Tileset>{t}</Tileset>"
                                                         for t, _b, _f in THEATRES))
    files = {"XML/TILESETS.XML": index, "XML/GameConstants_Mod.xml": constants}
    for (name, base, folder), map_dirs in zip(THEATRES, (temperate, snow)):
        files[f"XML/TILESETS/{name.upper()}.XML"], count = tileset(name, base, map_dirs)
        art = os.path.join(data, "ART/TEXTURES/SRGB/RED_ALERT/TERRAIN", folder)
        os.makedirs(art, exist_ok=True)
        zips = 0
        for d in map_dirs:
            for z in os.listdir(os.path.join(d, "tiles")):
                shutil.copyfile(os.path.join(d, "tiles", z), os.path.join(art, z))
                zips += 1
        print(f"{name}: {count} TS tiles, {zips} art files")
    for rel, text in files.items():
        path = os.path.join(data, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="latin-1", newline="") as f:
            f.write(text)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out", required=True)
    ap.add_argument("--temperate", nargs="*", default=[], help="ts_live_terrain.py outputs of temperate maps")
    ap.add_argument("--snow", nargs="*", default=[], help="ts_live_terrain.py outputs of snow maps")
    args = ap.parse_args()
    build(args.out, args.temperate, args.snow)
