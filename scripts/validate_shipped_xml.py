#!/usr/bin/env python3
"""Parse every loose XML the mod ships, so a malformed one cannot reach a device.

The launcher does not skip a bad override -- it asserts and the game dies at startup
(`pglib\\xml.cpp:1227`). That is what a `--` inside an XML comment did to
GameConstants_Mod.xml: illegal in XML, fatal to the client, and invisible
until launch because plain resources are copied rather than built.

Files inherited from the game are checked too but only warned about: some ship
technically malformed (an unescaped '&' in a URL) and the game's own parser tolerates
them. Only files the mod authors are treated as errors, since those are the ones we
control and the ones that have broken.

The launcher also opens only the art ZIPs that share a tile's name, so a tile whose frames
lie in any other ZIP of ours draws as a white box. Those are errors too.

Usage: validate_shipped_xml.py <resources-root> [more roots...]
"""
import os
import sys
import xml.dom.minidom
import xml.etree.ElementTree

# Files we author or rewrite. Anything else came from the game and is advisory only.
OURS = (
    "gameconstants_mod.xml",
)


def unopened_zips(root):
    """(tileset, tile, ZIP) for every tile of ours whose frame lies in a ZIP that no tile is named after."""
    zips, tiles = set(), []
    for dirpath, _dirnames, filenames in os.walk(root):
        for name in filenames:
            stem, ext = os.path.splitext(name.lower())
            if ext == ".zip" and "TERRAIN" not in dirpath.upper().split(os.sep):
                zips.add(stem)
            elif ext == ".xml" and os.path.basename(dirpath).upper() == "TILESETS" and "terrain" not in stem:
                for tile in xml.etree.ElementTree.parse(os.path.join(dirpath, name)).iter("Tile"):
                    folders = {(f.text or "").split("\\")[0].lower() for f in tile.iter("Frame")}
                    tiles.append((name, tile.findtext("Key/Name"), folders))
    named = {tile.lower() for _name, tile, _folders in tiles}
    return sorted({(name, tile, folder) for name, tile, folders in tiles for folder in folders & zips - named})


def main(roots):
    errors, warnings, checked = [], [], 0
    for root in roots:
        for dirpath, _dirnames, filenames in os.walk(root):
            for name in sorted(filenames):
                if not name.lower().endswith(".xml"):
                    continue
                path = os.path.join(dirpath, name)
                checked += 1
                try:
                    xml.dom.minidom.parse(path)
                except Exception as exc:
                    (errors if name.lower() in OURS else warnings).append((path, exc))

        for name, tile, folder in unopened_zips(root):
            errors.append((name, f"{tile} draws from {folder.upper()}.ZIP, which the launcher never opens"))

    for path, exc in warnings:
        print(f"  warn (game-inherited): {path}: {exc}")
    for path, exc in errors:
        print(f"  ERROR: {path}: {exc}")

    print(f"validated {checked} XML files: {len(errors)} error(s), {len(warnings)} warning(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
