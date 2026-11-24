#!/usr/bin/env python3
"""Probe: draws one of YR's multiplayer maps with the TS map converter, its geometry and file names swapped for
RA2's, to see what the converter needs before it reads RA2 for real.

    python3 scripts/probes/ra2_picture_probe.py XMP08T2 --preview OUT

License: GPL v3.
"""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import ra2_map  # noqa: E402
import ts_map  # noqa: E402
import ts_map_picture as pic  # noqa: E402

LETTER = {"TEMPERATE": "T", "SNOW": "A", "URBAN": "U", "NEWURBAN": "N", "DESERT": "D", "LUNAR": "L"}
RENAMED = {"RULES.INI": "RULESMD.INI", "ART.INI": "ARTMD.INI"}


class Ra2Art(pic.Art):
    """The TS converter's art reader on RA2's files: theatre extensions and NewTheater letters of its six theatres."""

    def shp(self, type_name):
        image = self.image(type_name)
        if image in self._cache:
            return self._cache[image]
        section = self.art.get(image) or {}
        ext = ra2_map.THEATRES[self.theatre][1]
        names = [f"{image}.{ext}", f"{image}.shp"]
        if section.get("NewTheater", "").lower() in ("yes", "true") and len(image) > 1:
            names.insert(0, f"{image[0]}{LETTER[self.theatre]}{image[2:]}.shp")
            names.insert(1, f"{image[0]}G{image[2:]}.shp")
        data = None
        for name in names:
            data = self.install.file(name)
            if data:
                break
        self._cache[image] = pic._decode_shp(data) if data else None
        return self._cache[image]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("map")
    ap.add_argument("--preview", required=True)
    args = ap.parse_args()
    inst = ra2_map.Ra2Install()
    plain = inst.member
    inst.member = lambda container, name: plain(container, RENAMED.get(name.upper(), name))
    for theatre, (ini, ext, iso, unit) in ra2_map.THEATRES.items():
        ts_map.THEATRES[theatre] = (ini, None, ext, iso)
        pic.ISO_PAL[theatre], pic.UNIT_PAL[theatre] = iso, unit
    pic.HALF_W, pic.HALF_H, pic.LEVEL_PX = 30, 15, 15
    pic.TS_PX = 60 / math.sqrt(2)
    ts_map.RAMP_LIFT_PX = 16
    tsmap = ts_map.TsMap(inst.map_text(args.map))
    conv = pic.convert(tsmap, ts_map.Tileset(inst, tsmap.theatre), Ra2Art(inst, tsmap.theatre), inst.overlay_names())
    os.makedirs(args.preview, exist_ok=True)
    conv.crop.save(os.path.join(args.preview, f"{args.map}_ra2.png"))
    print(args.map, tsmap.theatre, conv.width, conv.height, conv.counts, len(conv.starts), "starts")


if __name__ == "__main__":
    main()
