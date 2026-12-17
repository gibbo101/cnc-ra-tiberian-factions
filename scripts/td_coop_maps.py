#!/usr/bin/env python3
"""The TD co-op pack's missions in the lobby's Co-op tab (docs/coop-missions-design.md).

usage: td_coop_maps.py [--source DIR]
Converts each of the pack's classic TD maps (bundled by permission) with td_coop_convert.py and writes them as
entries 4001 on through coop_official_maps.write_pack: CCDATA/TFTC<n>.INI, their entries, preview data, names,
campaign headers and thumbnails, drawn from TD's classic theatre art.
"""
import argparse
import glob
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import coop_faction_types  # noqa: E402
import render_td_preview  # noqa: E402
import td_map_to_ra  # noqa: E402
from coop_official_maps import COOP_SOURCES, Pack, write_pack  # noqa: E402
from td_coop_convert import convert_map  # noqa: E402

SOURCE = os.path.join(COOP_SOURCES, "Command_Conquer._Tiberian_Dawn_COOP_2024.02.24")
CREDIT = "Tiberian Dawn co-op mission by )0_0(."

# (folder pattern, file prefix, count, lobby name of mission n from its title): the campaigns in list order.
CAMPAIGNS = [("Campaign/GDI", "GDI", 15, lambda n, title: f"TD Co-op: GDI {n:02d}"),
             ("Campaign/NOD", "NOD", 13, lambda n, title: f"TD Co-op: Nod {n:02d}"),
             ("Covert Operations/*", "CO", 15, lambda n, title: f"TD Co-op: {title}"),
             ("Special Operations/*", "SO", 10, lambda n, title: "TD Co-op: Special Ops " + title.replace("NOD", "Nod")),
             ("Funpark*", "F-CT", 5, lambda n, title: f"TD Co-op: Funpark {n}")]

# The campaigns' headers in the lobby's map list, by key prefix; the DLL's BundledGroups table names each one's first
# entry.
HEADERS = [("Campaign/GDI", "GDI", "TD Co-op: GDI Campaign"),
           ("Campaign/NOD", "NOD", "TD Co-op: Nod Campaign"),
           ("Covert Operations", "COVERT", "TD Co-op: Covert Operations"),
           ("Special Operations", "SPECIAL", "TD Co-op: Special Operations"),
           ("Funpark", "FUNPARK", "TD Co-op: Funpark")]


def missions(source):
    """[(key, lobby name)]: each mission's path under the pack without .ini, in list order."""
    out = []
    for folder, prefix, count, name in CAMPAIGNS:
        for n in range(1, count + 1):
            found = glob.glob(os.path.join(source, folder, f"{prefix} {n} - *.ini"))
            if len(found) != 1:
                raise SystemExit(f"{folder}: {len(found)} files for {prefix} {n}")
            parts = os.path.basename(found[0])[:-4].split(" - ")
            title = ": ".join(p for p in parts[1:] if not p.startswith("$") and not p.startswith("LVL"))
            out.append((os.path.relpath(found[0], source)[:-4], name(n, title)))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", default=SOURCE)
    args = ap.parse_args()
    listed = missions(args.source)
    names = dict(listed)
    templates = {tid: (name, w, h) for tid, name, w, h, _ in td_map_to_ra.parse_templates(
        os.path.join(td_map_to_ra.EDITOR_SRC, "TiberianDawn", "TemplateTypes.cs"))}

    def load(key):
        side = coop_faction_types.NOD if "/NOD/" in f"/{key}" else coop_faction_types.GDI
        with tempfile.TemporaryDirectory() as work:
            out = os.path.join(work, "map.mpr")
            convert_map(os.path.join(args.source, key + ".ini"), out, names[key], side, CREDIT[:-1])
            with open(out, encoding="latin-1", newline="") as f:
                return f.read()

    def picture(key, mission, work):
        path = os.path.join(args.source, key)
        with open(path + ".bin", "rb") as f:
            bindata = f.read()
        return render_td_preview.render_map(td_map_to_ra.read_ini(path + ".ini"), bindata, templates, False, None)

    write_pack(Pack("TC", 4001, CREDIT, listed, HEADERS, load, picture))


if __name__ == "__main__":
    main()
