#!/usr/bin/env python3
"""Splices the live TS terrain probe's tile entries into a theatre tileset: the base file's tiles, then each map's
tileset.xml from ts_live_terrain.py, later maps winning a name both use (docs/theatres-ra-style.md).

usage: ts_live_splice.py <base RA_TERRAIN_*.XML> <out XML> <tileset.xml>...

License: GPL v3.
"""
import re
import sys

TILE = re.compile(r"\t\t\t<Tile>.*?</Tile>\r?\n", re.S)
KEY = re.compile(r"<Name>(.*?)</Name>\s*<Shape>(\d+)</Shape>")


def splice(base, out, parts):
    """Writes `out`: `base` with every <Tile> of `parts` added before its closing </Tiles>."""
    text = open(base, encoding="utf-8").read()
    tiles = {}
    for part in parts:
        for tile in TILE.findall(open(part, encoding="utf-8").read()):
            tiles[KEY.search(tile).groups()] = tile.replace("\r\n", "\n")
    end = text.rindex("</Tiles>")
    with open(out, "w", encoding="utf-8", newline="") as f:
        f.write(text[:end] + "".join(tiles.values()) + text[end:])
    print(f"{out}: {len(tiles)} probe tiles added")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    splice(sys.argv[1], sys.argv[2], sys.argv[3:])
