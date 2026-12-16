#!/usr/bin/env python3
"""Blue Alert's co-op missions in the lobby's Co-op tab (docs/coop-missions-design.md).

usage: coop_official_maps.py [--source DIR] [--cncmap PATH]
Writes into resources/remaster_mods/Vanilla_RA/, from Blue Alert v2.2's .mpr files (bundled by permission):
  - CCDATA/TFBA<n>.INI: each map with Tiberian Factions' Allied and Soviet yards, war factories, helipads and MCVs
    (coop_faction_types.py), entries numbered from 3001 in the order of MISSIONS;
  - Data/XML/INSTANCES.XML and CNCMAPPREVIEWDATA.XML: the entries and their preview data, between TF_BA_MAPS markers;
  - Data/ModText.csv: their names, briefings and campaign headers, and the lobby's Co-op tab label;
  - Data/ART/TEXTURES/SRGB: their lobby thumbnails, rendered by cncmap.
It stops if redalert/tf_launcher.cpp's BundledGroups table doesn't name each campaign's first entry.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import steam_library  # noqa: E402
from coop_faction_types import convert  # noqa: E402
from meg_extract import read_member  # noqa: E402
from ts_official_maps import csv_row, splice_text, square_thumbnail, td_official_splice  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA")
GAME = str(steam_library.path("common/CnCRemastered/Data"))
THUMB = "DATA\\ART\\TEXTURES\\SRGB\\MOBIUS_RED_ALERT_MULTIPLAYER_D6_MAP.DDS"
WORKSPACE = os.path.dirname(subprocess.run(["git", "-C", REPO, "rev-parse", "--path-format=absolute",
                                            "--git-common-dir"], capture_output=True, text=True).stdout.strip())
SOURCE = os.path.join(os.path.dirname(WORKSPACE), "reference/coop-campaigns/Command_Conquer_Blue_Alert_v2.2")
CNCMAP = os.path.join(os.path.dirname(WORKSPACE), "cnc-map-editor/MobiusCli/bin/Debug/net8.0/cncmap")
FIRST = 3001
TAG = "BA"
PLAYERS = 2
CREDIT = "Blue Alert co-op mission by TaxOwlbear."
BEGIN, END = f"\t<!-- TF_{TAG}_MAPS BEGIN -->\n", f"\t<!-- TF_{TAG}_MAPS END -->\n"
TEXT_BEGIN, TEXT_END = f"// TF_{TAG}_MAPS BEGIN", f"// TF_{TAG}_MAPS END"

# (file stem, lobby name): the Allied and Soviet campaigns in order, then the expansions' missions by their own names.
MISSIONS = ([(f"CNCBAA{n:02d}", f"Blue Alert: Allies {n:02d}") for n in range(1, 10)]
            + [("CNCBAA10.1", "Blue Alert: Allies 10, Part 1"), ("CNCBAA10.2", "Blue Alert: Allies 10, Part 2")]
            + [(f"CNCBAA{n:02d}", f"Blue Alert: Allies {n:02d}") for n in range(11, 15)]
            + [(f"CNCBAS{n:02d}", f"Blue Alert: Soviets {n:02d}") for n in range(1, 15)]
            + [(f"BAEXscg{n}ea", None) for n in (20, 24, 27, 28, 43, 44)]
            + [(f"BAEXscu{n}ea", None) for n in (32, 37, 38, 40, 43, 48)])

# The players' side in each mission, by file-stem prefix: 0 Allied, 1 Soviet.
SIDES = {"CNCBAA": 0, "BAEXscg": 0, "CNCBAS": 1, "BAEXscu": 1}

# The campaigns' headers in the lobby's map list, by file-stem prefix: (prefix, key suffix, text). The DLL's
# BundledGroups table names each one's first entry, which this script prints.
HEADERS = [("CNCBAA", "ALLIES", "Blue Alert Co-op: Allied Campaign"),
           ("CNCBAS", "SOVIETS", "Blue Alert Co-op: Soviet Campaign"),
           ("BAEX", "EXPANSIONS", "Blue Alert Co-op: Expansion Missions")]

# Theatre: the lobby's climate text, its ambient sound.
CLIMATES = {
    "SNOW": ("TEXT_CNC_CLIMATE_SNOW", "Ambient_Arctic_Day"),
    "TEMPERATE": ("TEXT_CNC_CLIMATE_TEMPERATE", "Ambient_Temperate_Day"),
    "INTERIOR": (f"TEXT_TF_{TAG}_CLIMATE_INTERIOR", "Ambient_Interior"),
}


def sections(text):
    """{section: [(key, value), ...]} of an INI's text, in file order."""
    out, current = {}, None
    for line in text.splitlines():
        m = re.match(r"\s*\[([^\]]+)\]", line)
        if m:
            current = out.setdefault(m.group(1), [])
        elif current is not None and "=" in line and not line.lstrip().startswith(";"):
            key, value = line.split("=", 1)
            current.append((key.strip(), value.strip()))
    return out


def read_map(path):
    """The map's bounds, briefing and a distinct start cell per seat (its waypoint, else the map's home cell moved
    along the row): the lobby counts distinct start cells as seats."""
    with open(path, encoding="latin-1", newline="") as f:
        text = f.read()
    ini = sections(text)
    basic, info = dict(ini.get("Basic", [])), dict(ini.get("Map", []))
    if basic.get("IsCoopMode", "").lower() not in ("yes", "true", "1"):
        raise SystemExit(f"{path} has no [Basic] IsCoopMode=yes")
    x, y, w, h = (int(info[k]) for k in ("X", "Y", "Width", "Height"))
    waypoints = {int(k): int(v) for k, v in ini.get("Waypoints", []) if k.isdigit()}
    home = waypoints.get(98, (y + h // 2) * 128 + x + w // 2)
    starts = []
    for seat in range(PLAYERS):
        cell = waypoints.get(seat, home)
        while cell in starts:
            cell += 1
        starts.append(cell)
    briefing = " ".join(v for _, v in ini.get("Briefing", [])).replace("@", " ").strip()
    return {"name": basic.get("Name", ""), "theatre": info["Theater"].upper(), "x": x, "y": y, "w": w, "h": h,
            "starts": starts, "briefing": re.sub(r"\s+", " ", briefing), "text": text}


def lobby_name(name, mission):
    return name or "Blue Alert: " + re.sub(r"^BAEX\d*:\s*", "", mission["name"])


def thumbnail(cncmap, mission, header, work):
    """The lobby thumbnail, DXT5 like the base game's: the map's bounds, without the editor's markers, centred on a
    black 512 by 512 square its longer side fills."""
    bare = re.sub(r"^\[(Waypoints|CellTriggers)\][^\[]*", "", mission["text"], flags=re.M)
    src, png = os.path.join(work, "map.mpr"), os.path.join(work, "map.png")
    with open(src, "w", encoding="latin-1") as f:
        f.write(bare)
    subprocess.run([cncmap, "render", src, png, "--bounds-only", "--scale", "0.25"], check=True,
                   stdout=subprocess.DEVNULL)
    return square_thumbnail(Image.open(png), mission["w"], mission["h"], header)


def entry(number, mission):
    climate, ambient = CLIMATES[mission["theatre"]]
    w, h = mission["w"], mission["h"]
    return (f'\t<Instance Name="Mobius_Red_Alert_Multiplayer_{number}_Map" Variant="Mobius_Red_Alert_Multiplayer_Base">\n'
            f"\t\t<MaxPlayers>{PLAYERS}</MaxPlayers>\n"
            f"\t\t<LocationNameTextID> TEXT_TF_{TAG}_MAP_{number} </LocationNameTextID>\n"
            f'\t\t<LocationDescriptionTextID network="client"> TEXT_TF_{TAG}_DESC_{number} </LocationDescriptionTextID>\n'
            f"\t\t<Mission>{number}</Mission>\n"
            f'\t\t<JSONDataText> {{ "cnc_climate_text_id" : "{climate}", "cnc_size_value" : {w * h}, '
            f'"cnc_size_text_id" : "TEXT_TF_{TAG}_SIZE_{w}X{h}" }} </JSONDataText>\n'
            f"\t\t<AmbientSFXEnvironmentName> {ambient} </AmbientSFXEnvironmentName>\n"
            "\t\t<AmbientMusicEventName> MUS_RA_MULTIPLAYER_MODE </AmbientMusicEventName>\n"
            "\t</Instance>\n")


def preview(number, mission):
    waypoints = "".join(f"\n\t\t\t\t\t<Entry>{c}</Entry>" for c in mission["starts"])
    return (f'\t\t\t<INIData Name="MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP">\n'
            f"\t\t\t\t<MapTileX>{mission['x']}</MapTileX>\n\t\t\t\t<MapTileY>{mission['y']}</MapTileY>\n"
            f"\t\t\t\t<MapTileWidth>{mission['w']}</MapTileWidth>\n\t\t\t\t<MapTileHeight>{mission['h']}</MapTileHeight>\n"
            f"\t\t\t\t<Theater>{mission['theatre']}</Theater>\n"
            f"\t\t\t\t<Waypoints>{waypoints}\n\t\t\t\t</Waypoints>\n\t\t\t</INIData>\n")


def splice_file(path, encoding, block, begin, end, anchor):
    with open(path, encoding=encoding, newline="") as f:
        text = f.read()
    with open(path, "w", encoding=encoding, newline="") as f:
        f.write(td_official_splice(text, block, begin, end, anchor))


def group_starts():
    """{header key: first entry} of each campaign, from MISSIONS."""
    starts = {}
    for number, (stem, _) in enumerate(MISSIONS, FIRST):
        for prefix, key, _ in HEADERS:
            if stem.startswith(prefix):
                starts.setdefault(key, number)
    return starts


def check_dll_groups():
    """Stops unless the DLL's BundledGroups table names each campaign's first entry and header."""
    with open(os.path.join(REPO, "redalert/tf_launcher.cpp"), encoding="utf-8") as f:
        source = f.read()
    table = {key: int(n) for n, key in re.findall(r'\{(\d+), "TEXT_TF_' + TAG + r'_HEADER_(\w+)"\}', source)}
    if table != group_starts():
        raise SystemExit(f"BundledGroups in redalert/tf_launcher.cpp is {table}, the maps need {group_starts()}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", default=SOURCE)
    ap.add_argument("--cncmap", default=CNCMAP)
    args = ap.parse_args()
    check_dll_groups()
    header = read_member(os.path.join(GAME, "TEXTURES_SRGB.MEG"), THUMB)[:128]
    entries, previews, rows, sizes, headed = [], [], [], set(), set()
    with tempfile.TemporaryDirectory() as work:
        for number, (stem, name) in enumerate(MISSIONS, FIRST):
            path = os.path.join(args.source, stem + ".mpr")
            mission = read_map(path)
            side = next(v for prefix, v in SIDES.items() if stem.startswith(prefix))
            with open(os.path.join(MOD, f"CCDATA/TF{TAG}{number}.INI"), "w", encoding="latin-1", newline="") as f:
                f.write(convert(mission["text"], side)[0])
            thumb = os.path.join(MOD, f"Data/ART/TEXTURES/SRGB/MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP.DDS")
            with open(thumb, "wb") as f:
                f.write(thumbnail(args.cncmap, mission, header, work))
            title = lobby_name(name, mission)
            description = (mission["briefing"] + " " if mission["briefing"] else "") + CREDIT
            entries.append(entry(number, mission))
            previews.append(preview(number, mission))
            rows += [csv_row(f"TEXT_TF_{TAG}_MAP_{number}", title.replace('"', "'")),
                     csv_row(f"TEXT_TF_{TAG}_DESC_{number}", description.replace('"', "'"))]
            sizes.add((mission["w"], mission["h"]))
            for prefix, key, text in HEADERS:
                if stem.startswith(prefix) and key not in headed:
                    headed.add(key)
                    rows.append(csv_row(f"TEXT_TF_{TAG}_HEADER_{key}", text))
            print(f"{number}  {stem:14} {mission['theatre']:9} {mission['w']}x{mission['h']}  {title}")
    rows += [csv_row(f"TEXT_TF_{TAG}_SIZE_{w}X{h}", f"{w} x {h}") for w, h in sorted(sizes)]
    rows.append(csv_row(f"TEXT_TF_{TAG}_CLIMATE_INTERIOR", "Interior"))
    rows.append(csv_row("TEXT_TF_COOP_TAB", "Co-op"))
    splice_file(os.path.join(MOD, "Data/XML/INSTANCES.XML"), "utf-8", "".join(entries), BEGIN, END,
                "\t<!-- TF_TD_MAPS BEGIN -->")
    splice_file(os.path.join(MOD, "Data/XML/CNCMAPPREVIEWDATA.XML"), "latin-1", "".join(previews),
                "\t\t" + BEGIN, "\t\t" + END, "\t\t</CNCMapPreviewData>")
    splice_text(TEXT_BEGIN, TEXT_END, rows)
    print(f"{len(entries)} maps listed")


if __name__ == "__main__":
    main()
