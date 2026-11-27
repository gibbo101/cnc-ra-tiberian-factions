#!/usr/bin/env python3
"""Package Red Alert 2's capturable buildings as object art, which the launcher colours by owner (docs/ra2-theatres.md).

A converted RA2 map's tech building (Capturable=yes: the Oil Derrick, Airport, Hospital and the rest) draws from the
object tileset instead of its map's art, so one picture shows every owner: the launcher recolours house green in the
owner's colour, and a neutral one goes out as the Special house, whose colour the mod makes grey. Each type is baked
once per RA2 theatre a map uses it in, with ts_map_picture's building bake: its phases whole then damaged, the remap
range in pure green, no map lighting, each frame on the canvas all of them cover, as the map's own building art is.
Names are ts_map_picture.object_art_name's (R2, the type, the theatre's first letter); art and tile runs go where
asset_packs.py routes R2 names (the RA2 graphics pack).

Reads the installed RA2 through ra2_map.Ra2Install. License: GPL v3.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import asset_packs  # noqa: E402
import ra2_map  # noqa: E402
import ts_map  # noqa: E402
import ts_map_picture as picture  # noqa: E402
from ts_pack_pods import write_zip, patch_tileset  # noqa: E402


def used(install):
    """{(type, RA2 theatre)} of every capturable building a listed RA2 map places."""
    out, arts = set(), {}
    for _key, _title, text in install.maps():
        tsmap = ts_map.TsMap(text, install.game)
        if tsmap.theatre not in arts:
            arts[tsmap.theatre] = picture.Art(install, tsmap.theatre)
        art = arts[tsmap.theatre]
        for _owner, name, _x, _y in tsmap.objects("Structures"):
            rule = art.rules.get(name) or {}
            if art.is_live(name) and rule.get("Capturable", "").lower() in ("yes", "true"):
                out.add((name, tsmap.theatre))
    return out


def main():
    install = ra2_map.Ra2Install()
    arts = {}
    for name, theatre in sorted(used(install)):
        if theatre not in arts:
            arts[theatre] = picture.Art(install, theatre)
        art = arts[theatre]
        body = picture.bake_building(art, name, picture.owner_palette(art), 0, 0)
        (_x, _y, w, h), frames = picture.sheets(body)
        art_name = picture.object_art_name(name, theatre)
        write_zip(asset_packs.art_zip(art_name, "STRUCTURES"), art_name.lower(), frames)
        patch_tileset(asset_packs.tileset_xml(art_name, "STRUCTURES"), art_name, len(frames))
        print(f"SUMMARY {art_name} frames={len(frames)} canvas={w}x{h}")


if __name__ == "__main__":
    main()
