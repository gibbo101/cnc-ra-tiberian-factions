"""Probe: a converted TS map with bases and armies placed near the first start, for screenshots.

usage: ts_showcase_map.py "<TS map>" <pack CCDATA/TFTS<n>.INI> <out INI> <scene>
scenes: allies-soviet, gdi-nod. The player's house (Multi1) gets a base at its start; GoodGuy and BadGuy armies,
which aren't skirmish AI players, face each other nearby and fight on their own.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import ts_map  # noqa: E402
import ts_map_picture  # noqa: E402

SCENES = {
    "allies-soviet": {
        "base": [("FACT", 3, 3), ("POWR", 2, 2), ("APWR", 3, 3), ("PROC", 3, 3), ("WEAP", 3, 3), ("TENT", 2, 2),
                 ("DOME", 2, 2), ("GUN", 1, 1), ("PBOX", 1, 1), ("AGUN", 1, 1)],
        "good": ["2TNK"] * 6 + ["1TNK"] * 3 + ["ARTY"] * 2 + ["JEEP"] * 2,
        "good_inf": ["E1"] * 8 + ["E3"] * 4,
        "bad": ["3TNK"] * 6 + ["4TNK"] * 2 + ["V2RL"] * 2 + ["FTRK"] * 2,
        "bad_inf": ["E1"] * 8 + ["E4"] * 4,
    },
    "gdi-nod": {
        "base": [("TDFACT", 3, 3), ("TDNUKE", 2, 2), ("TDNUK2", 2, 2), ("TDPROC", 3, 3), ("TDWEAP", 3, 3),
                 ("TDPYLE", 2, 2), ("TDHQ", 2, 2), ("TDGTWR", 1, 1), ("TDATWR", 1, 2)],
        "good": ["TDMTNK"] * 6 + ["TDHTNK"] * 2 + ["TDMLRS"] * 2 + ["TDAPC"] * 2 + ["TDJEEP"] * 2,
        "good_inf": ["TDE1"] * 8 + ["TDE2"] * 4,
        "bad": ["TDLTNK"] * 6 + ["TDFTNK"] * 3 + ["TDSTNK"] * 2 + ["TDBGGY"] * 2 + ["TDARTY"] * 2,
        "bad_inf": ["TDE1"] * 8 + ["TDE4"] * 4,
    },
}


def main():
    ts_name, src, dst, scene_name = sys.argv[1:5]
    scene = SCENES[scene_name]
    inst = ts_map.TsInstall()
    tsmap = ts_map.TsMap(inst.maps()[ts_name])
    grid = 128 if max(ts_map_picture.ra_size(tsmap)) <= 126 else 256
    conv = ts_map_picture.convert(tsmap, ts_map.Tileset(inst, tsmap.theatre), ts_map_picture.Art(inst, tsmap.theatre),
                                  inst.overlay_names(), grid)
    w, h = conv.width, conv.height
    taken = set()

    def free(u, v, fw, fh, margin):
        for a in range(-margin, fw + margin):
            for b in range(-margin, fh + margin):
                x, y = u + a, v + b
                if not (0 <= x < w and 0 <= y < h) or conv.land[y][x] != "clear" or (x, y) in taken:
                    return False
        return True

    def place(cu, cv, fw, fh, margin=1):
        for r in range(0, 30):
            for a in range(-r, r + 1):
                for b in range(-r, r + 1):
                    if max(abs(a), abs(b)) == r and free(cu + a, cv + b, fw, fh, margin):
                        for x in range(fw):
                            for y in range(fh):
                                taken.add((cu + a + x, cv + b + y))
                        return cu + a, cv + b
        return None

    def cell(u, v):
        return (conv.mapy + v) * grid + conv.mapx + u

    s0 = conv.starts[0]
    su, sv = s0 % grid - conv.mapx, s0 // grid - conv.mapy
    structures, units, infantry = [], [], []
    for name, fw, fh in scene["base"]:
        spot = place(su, sv, fw, fh)
        if spot:
            structures.append(f"Multi1,{name},256,{cell(*spot)},0,None,1,0")
    front = (min(w - 4, su + 12), sv) if su + 14 < w else (max(3, su - 12), sv)
    for house, key, inf_key, du in (("GoodGuy", "good", "good_inf", -2), ("BadGuy", "bad", "bad_inf", 2)):
        for name in scene[key]:
            spot = place(front[0] + du, front[1], 1, 1, 0)
            if spot:
                units.append(f"{house},{name},256,{cell(*spot)},{64 if du < 0 else 192},Guard,None")
        for i, name in enumerate(scene[inf_key]):
            spot = place(front[0] + du * 2, front[1], 1, 1, 0)
            if spot:
                infantry.append(f"{house},{name},256,{cell(*spot)},{i % 4},Guard,{64 if du < 0 else 192},None")
    text = open(src, encoding="latin-1", newline="").read()

    def fill(section, rows):
        nonlocal text
        body = "".join(f"{i}={r}\r\n" for i, r in enumerate(rows))
        text = text.replace(f"[{section}]\r\n", f"[{section}]\r\n{body}", 1)
    fill("STRUCTURES", structures)
    fill("UNITS", units)
    fill("INFANTRY", infantry)
    open(dst, "w", encoding="latin-1", newline="").write(text)
    print(f"{len(structures)} structures, {len(units)} units, {len(infantry)} infantry; start ({su},{sv}), front {front}")


if __name__ == "__main__":
    main()
