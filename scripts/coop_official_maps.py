#!/usr/bin/env python3
"""Blue Alert's co-op missions in the lobby's Co-op tab (docs/coop-missions-design.md).

usage: coop_official_maps.py [--source DIR] [--cncmap PATH]
Writes into resources/remaster_mods/Vanilla_RA/, from Blue Alert v2.2's .mpr files (bundled by permission):
  - CCDATA/TFBA<n>.INI: each map with Tiberian Factions' Allied and Soviet yards, war factories, helipads and MCVs
    (coop_faction_types.py), entries numbered from 3001 in the order of MISSIONS;
  - Data/XML/INSTANCES.XML and CNCMAPPREVIEWDATA.XML: the entries and their preview data, between the pack's
    TF_<tag>_MAPS markers;
  - Data/ModText.csv: their names, briefings and campaign headers, and the lobby's Co-op tab label;
  - Data/ART/TEXTURES/SRGB: their lobby thumbnails, rendered by cncmap.
write_pack writes any bundled pack the same way; td_coop_maps.py writes the TD co-op pack with it.
It stops if redalert/tf_launcher.cpp's BundledMaps and BundledGroups tables don't name the pack and each campaign's
first entry.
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
from coop_faction_types import convert, ini_sections, sections  # noqa: E402
from meg_extract import read_member  # noqa: E402
from td_map_to_ra import RA_HOME, RA_W  # noqa: E402
from ts_official_maps import csv_row, splice_text, square_thumbnail, td_official_splice  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA")
GAME = str(steam_library.path("common/CnCRemastered/Data"))
THUMB = "DATA\\ART\\TEXTURES\\SRGB\\MOBIUS_RED_ALERT_MULTIPLAYER_D6_MAP.DDS"
GIT_COMMON_DIR = ["git", "-C", REPO, "rev-parse", "--path-format=absolute", "--git-common-dir"]
GIT_DIR = subprocess.run(GIT_COMMON_DIR, capture_output=True, text=True, check=True).stdout.strip()
MAIN_CHECKOUT = os.path.dirname(GIT_DIR)
WORKSPACE = os.path.dirname(MAIN_CHECKOUT)
COOP_SOURCES = os.path.join(WORKSPACE, "reference/coop-campaigns")
SOURCE = os.path.join(COOP_SOURCES, "Command_Conquer_Blue_Alert_v2.2")
CNCMAP = os.path.join(WORKSPACE, "cnc-map-editor/MobiusCli/bin/Debug/net8.0/cncmap")
PLAYERS = 2
INSTANCES_ANCHOR = "\t<!-- TF_TD_MAPS BEGIN -->"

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

# Map theatre: the lobby's climate text, its ambient sound, the preview data's theatre.
CLIMATES = {
    "SNOW": ("TEXT_CNC_CLIMATE_SNOW", "Ambient_Arctic_Day", "SNOW"),
    "TEMPERATE": ("TEXT_CNC_CLIMATE_TEMPERATE", "Ambient_Temperate_Day", "TEMPERATE"),
    "INTERIOR": ("TEXT_TF_BA_CLIMATE_INTERIOR", "Ambient_Interior", "INTERIOR"),
    "TDTEMPERATE": ("TEXT_CNC_CLIMATE_TEMPERATE", "Ambient_Temperate_Day", "TEMPERATE"),
    "DESERT": ("TEXT_CNC_CLIMATE_DESERT", "Ambient_Desert_Day", "DESERT"),
    "WINTER": ("TEXT_CNC_CLIMATE_WINTER", "Ambient_Arctic_Day", "WINTER"),
}


class Pack:
    """A bundled set of co-op missions, entries `first` on, played from CCDATA/TF<tag><n>.INI."""

    def __init__(self, tag, first, credit, missions, headers, load, picture, extra_rows=()):
        """missions = [(key, lobby name)], headers = [(key prefix, header key, text)]; load(key) gives a mission's
        map text, picture(key, mission, work) its thumbnail; extra_rows join the pack's ModText block."""
        self.tag, self.first, self.credit, self.missions, self.headers = tag, first, credit, missions, headers
        self.load, self.picture, self.extra_rows = load, picture, list(extra_rows)
        self.begin, self.end = f"\t<!-- TF_{tag}_MAPS BEGIN -->\n", f"\t<!-- TF_{tag}_MAPS END -->\n"
        self.text_begin, self.text_end = f"// TF_{tag}_MAPS BEGIN", f"// TF_{tag}_MAPS END"


def read_map(text):
    """The map's bounds, briefing and a distinct start cell per seat (its waypoint, else the map's home cell moved
    along the row): the lobby counts distinct start cells as seats."""
    ini = ini_sections(text)
    basic, info = dict(ini.get("Basic", [])), dict(ini.get("Map", []))
    if basic.get("IsCoopMode", "").lower() not in ("yes", "true", "1"):
        raise SystemExit(f"{basic.get('Name', 'a map')} has no [Basic] IsCoopMode=yes")
    x, y, w, h = (int(info[k]) for k in ("X", "Y", "Width", "Height"))
    waypoints = {int(k): int(v) for k, v in ini.get("Waypoints", []) if k.isdigit()}
    home = waypoints.get(RA_HOME, (y + h // 2) * RA_W + x + w // 2)
    starts = []
    for seat in range(PLAYERS):
        cell = waypoints.get(seat, home)
        while cell in starts:
            cell += 1
        starts.append(cell)
    return {"name": basic.get("Name", ""), "theatre": info["Theater"].upper(), "x": x, "y": y, "w": w, "h": h,
            "starts": starts, "briefing": briefing_text(ini), "text": text}


def briefing_text(ini):
    """A map's [Briefing] lines as one paragraph, its @ line breaks as spaces."""
    return re.sub(r"\s+", " ", " ".join(v for _, v in ini.get("Briefing", [])).replace("@", " ")).strip()


def add_missing_seats(text):
    """Gives every seat a section: a map without one for Multi<n> gets a copy of Multi1's, allied with Multi1 and with
    every house Multi1 is allied with, so the lobby counts the seat and the two players share a side."""
    if "Multi1" not in sections(text):
        return text
    eol = "\r\n" if "\r\n" in text else "\n"
    for seat in range(2, PLAYERS + 1):
        name = f"Multi{seat}"
        if name in sections(text):
            continue
        lines, out, section, first = text.split(eol), [], None, []
        for line in lines:
            header = re.match(r"\[(\w+)\]", line)
            if header:
                if section == "Multi1":
                    out.append(None)
                section = header.group(1)
            elif line.startswith("Allies="):
                allies = [a for a in line[7:].split(",") if a]
                if (section == "Multi1" or "Multi1" in allies) and name not in allies:
                    line = "Allies=" + ",".join(allies + [name])
            if section == "Multi1" and line.strip():
                first.append(line)
            out.append(line)
        if section == "Multi1":
            out.append(None)
        if not any(line.startswith("Allies=") for line in first):
            first.append("Allies=" + name)
            out.insert(out.index(None), "Allies=" + name)
        seat_lines = [f"[{name}]"]
        for line in first[1:]:
            if line.startswith("Allies="):
                line = "Allies=" + ",".join(["Multi1"] + [a for a in line[7:].split(",") if a != name])
            seat_lines.append(line)
        at = out.index(None)
        out[at:at + 1] = seat_lines + [""]
        text = eol.join(out)
    return text


def fell_barrel_towers(text):
    """Soviets 03's flame towers fall with their barrels whoever sets them off, and 18 seconds in at the latest."""
    eol = "\r\n" if "\r\n" in text else "\n"
    names = [name for name, _ in ini_sections(text)["Trigs"]]
    for name in ("fltr", "flt2"):
        text, count = re.subn(rf"^({name}=\d+,\d+),0,0,6,-1,0,0,-1,0,", r"\1,2,0,6,-1,0,7,-1,0,", text, flags=re.M)
        if count != 1:
            raise SystemExit(f"Soviets 03 has no {name} trigger to change")
    force = "fltx=0,0,0,1,13,-1,3,0,-1,0,22,-1,{},-1,22,-1,{},-1".format(names.index("fltr"), names.index("flt2"))
    last = next(line for line in text.split(eol) if line.startswith(names[-1] + "=") and line.count(",") == 17)
    return text.replace(last + eol, last + eol + force + eol, 1)


def cncmap_picture(cncmap, text, work):
    """The bounds of the map `text` drawn by cncmap, without the editor's markers."""
    bare = re.sub(r"^\[(Waypoints|CellTriggers)\][^\[]*", "", text, flags=re.M)
    src, png = os.path.join(work, "map.mpr"), os.path.join(work, "map.png")
    with open(src, "w", encoding="latin-1") as f:
        f.write(bare)
    subprocess.run([cncmap, "render", src, png, "--bounds-only", "--scale", "0.25"], check=True,
                   stdout=subprocess.DEVNULL)
    return Image.open(png)


def entry(tag, number, mission):
    climate, ambient, _ = CLIMATES[mission["theatre"]]
    w, h = mission["w"], mission["h"]
    return (f'\t<Instance Name="Mobius_Red_Alert_Multiplayer_{number}_Map"'
            ' Variant="Mobius_Red_Alert_Multiplayer_Base">\n'
            f"\t\t<MaxPlayers>{PLAYERS}</MaxPlayers>\n"
            f"\t\t<LocationNameTextID> TEXT_TF_{tag}_MAP_{number} </LocationNameTextID>\n"
            '\t\t<LocationDescriptionTextID network="client">'
            f" TEXT_TF_{tag}_DESC_{number} </LocationDescriptionTextID>\n"
            f"\t\t<Mission>{number}</Mission>\n"
            f'\t\t<JSONDataText> {{ "cnc_climate_text_id" : "{climate}", "cnc_size_value" : {w * h}, '
            f'"cnc_size_text_id" : "TEXT_TF_{tag}_SIZE_{w}X{h}" }} </JSONDataText>\n'
            f"\t\t<AmbientSFXEnvironmentName> {ambient} </AmbientSFXEnvironmentName>\n"
            "\t\t<AmbientMusicEventName> MUS_RA_MULTIPLAYER_MODE </AmbientMusicEventName>\n"
            "\t</Instance>\n")


def preview(number, mission):
    waypoints = "".join(f"\n\t\t\t\t\t<Entry>{c}</Entry>" for c in mission["starts"])
    return (f'\t\t\t<INIData Name="MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP">\n'
            f"\t\t\t\t<MapTileX>{mission['x']}</MapTileX>\n\t\t\t\t<MapTileY>{mission['y']}</MapTileY>\n"
            f"\t\t\t\t<MapTileWidth>{mission['w']}</MapTileWidth>\n\t\t\t\t<MapTileHeight>{mission['h']}</MapTileHeight>\n"
            f"\t\t\t\t<Theater>{CLIMATES[mission['theatre']][2]}</Theater>\n"
            f"\t\t\t\t<Waypoints>{waypoints}\n\t\t\t\t</Waypoints>\n\t\t\t</INIData>\n")


def splice_file(path, encoding, block, begin, end, anchor):
    """Replaces the file's marked block, or inserts it before anchor on the first run."""
    with open(path, encoding=encoding, newline="") as f:
        text = f.read()
    if begin.strip() not in text and anchor not in text:
        raise SystemExit(f"{path} has no {anchor.strip()}: run td_official_maps.py first")
    text = td_official_splice(text, block, begin, end, anchor)
    with open(path, "w", encoding=encoding, newline="") as f:
        f.write(text)


def group_starts(pack):
    """{header key: first entry} of each of the pack's campaigns."""
    starts = {}
    for number, (key, _) in enumerate(pack.missions, pack.first):
        for prefix, header, _ in pack.headers:
            if key.startswith(prefix):
                starts.setdefault(header, number)
    return starts


def check_dll_tables(pack):
    """Stops unless the DLL's BundledMaps table names the pack and its BundledGroups table each campaign's first
    entry and header."""
    with open(os.path.join(REPO, "redalert/tf_launcher.cpp"), encoding="utf-8") as f:
        source = f.read()
    if f'{{{pack.first}, "TF{pack.tag}"}}' not in source:
        raise SystemExit(f'BundledMaps in redalert/tf_launcher.cpp needs {{{pack.first}, "TF{pack.tag}"}}')
    table = {key: int(n) for n, key in re.findall(r'\{(\d+), "TEXT_TF_' + pack.tag + r'_HEADER_(\w+)"\}', source)}
    if table != group_starts(pack):
        raise SystemExit(f"BundledGroups in redalert/tf_launcher.cpp is {table}, the maps need {group_starts(pack)}")


def remove_unlisted_maps(prefix, listed):
    """Deletes the mod's CCDATA/<prefix><number>.INI maps whose names aren't in listed."""
    ccdata = os.path.join(MOD, "CCDATA")
    for file in os.listdir(ccdata):
        stem, ext = os.path.splitext(file)
        if ext == ".INI" and re.fullmatch(re.escape(prefix) + r"\d+", stem) and stem not in listed:
            os.remove(os.path.join(ccdata, file))
            print(f"removed CCDATA/{file}: no longer listed")


def write_pack(pack):
    """Writes the pack's maps, thumbnails, entries, preview data and text into the mod."""
    check_dll_tables(pack)
    header = read_member(os.path.join(GAME, "TEXTURES_SRGB.MEG"), THUMB)[:128]
    tag = pack.tag
    entries, previews, rows, sizes, headed = [], [], [], set(), set()
    with tempfile.TemporaryDirectory() as work:
        for number, (key, name) in enumerate(pack.missions, pack.first):
            text = add_missing_seats(pack.load(key))
            mission = read_map(text)
            with open(os.path.join(MOD, f"CCDATA/TF{tag}{number}.INI"), "w", encoding="latin-1", newline="") as f:
                f.write(text)
            thumb = os.path.join(MOD, f"Data/ART/TEXTURES/SRGB/MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP.DDS")
            with open(thumb, "wb") as f:
                f.write(square_thumbnail(pack.picture(key, mission, work), mission["w"], mission["h"], header))
            description = (mission["briefing"] + " " if mission["briefing"] else "") + pack.credit
            entries.append(entry(tag, number, mission))
            previews.append(preview(number, mission))
            rows += [csv_row(f"TEXT_TF_{tag}_MAP_{number}", name.replace('"', "'")),
                     csv_row(f"TEXT_TF_{tag}_DESC_{number}", description.replace('"', "'"))]
            sizes.add((mission["w"], mission["h"]))
            for prefix, header_key, header_text in pack.headers:
                if key.startswith(prefix) and header_key not in headed:
                    headed.add(header_key)
                    rows.append(csv_row(f"TEXT_TF_{tag}_HEADER_{header_key}", header_text))
            print(f"{number}  {key:44} {mission['theatre']:11} {mission['w']}x{mission['h']}  {name}")
    remove_unlisted_maps(f"TF{tag}", {f"TF{tag}{n}" for n in range(pack.first, pack.first + len(pack.missions))})
    rows += [csv_row(f"TEXT_TF_{tag}_SIZE_{w}X{h}", f"{w} x {h}") for w, h in sorted(sizes)]
    rows += pack.extra_rows
    splice_file(os.path.join(MOD, "Data/XML/INSTANCES.XML"), "utf-8", "".join(entries), pack.begin, pack.end,
                INSTANCES_ANCHOR)
    splice_file(os.path.join(MOD, "Data/XML/CNCMAPPREVIEWDATA.XML"), "latin-1", "".join(previews),
                "\t\t" + pack.begin, "\t\t" + pack.end, "\t\t</CNCMapPreviewData>")
    splice_text(pack.text_begin, pack.text_end, rows)
    print(f"{len(entries)} maps listed")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", default=SOURCE)
    ap.add_argument("--cncmap", default=CNCMAP)
    args = ap.parse_args()

    def source(stem):
        with open(os.path.join(args.source, stem + ".mpr"), encoding="latin-1", newline="") as f:
            return f.read()

    def load(stem):
        text = convert(source(stem), next(v for prefix, v in SIDES.items() if stem.startswith(prefix)))[0]
        return fell_barrel_towers(text) if stem == "CNCBAS03" else text

    def picture(stem, mission, work):
        return cncmap_picture(args.cncmap, source(stem), work)

    missions = [(stem, name or "Blue Alert: " + re.sub(r"^BAEX\d*:\s*", "", read_map(source(stem))["name"]))
                for stem, name in MISSIONS]
    write_pack(Pack("BA", 3001, "Blue Alert co-op mission by TaxOwlbear.", missions, HEADERS, load, picture,
                    [csv_row("TEXT_TF_BA_CLIMATE_INTERIOR", "Interior"), csv_row("TEXT_TF_COOP_TAB", "Co-op")]))


if __name__ == "__main__":
    main()
