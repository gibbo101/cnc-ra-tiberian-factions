#!/usr/bin/env python3
"""The TD co-op pack's missions in the lobby's Co-op tab (docs/coop-missions-design.md).

usage: td_coop_maps.py [--source DIR]
Converts each of the pack's classic TD maps (bundled by permission) with td_coop_convert.py and writes them as
entries 4001 on through coop_official_maps.write_pack: CCDATA/TFTC<n>.INI, their entries, preview data, names,
campaign headers and thumbnails, drawn from TD's classic theatre art. Each map's [Basic] BriefingTextID names the
original mission's briefing in the game's own text, which the lobby and pause menu show.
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
from coop_official_maps import COOP_SOURCES, MOD, Pack, write_pack  # noqa: E402
from td_coop_convert import convert_map  # noqa: E402

SOURCE = os.path.join(COOP_SOURCES, "Command_Conquer._Tiberian_Dawn_COOP_2024.02.24")
CREDIT = "Tiberian Dawn co-op mission by )0_0(."

# (folder pattern, file prefix, count, lobby name of mission n from its title): the campaigns in list order.
CAMPAIGNS = [("Campaign/GDI", "GDI", 15, lambda n, title: f"TD Co-op: GDI {n:02d}"),
             ("Campaign/NOD", "NOD", 13, lambda n, title: f"TD Co-op: Nod {n:02d}"),
             ("Covert Operations/*", "CO", 15, lambda n, title: f"TD Co-op: {title}"),
             ("Special Operations/*", "SO", 10,
              lambda n, title: "TD Co-op: Special Ops " + title.replace("NOD", "Nod")),
             ("Funpark*", "F-CT", 5, lambda n, title: f"TD Co-op: Funpark {n}")]

# Each mission's original briefing key in the game's text, in list order: the TD scenario whose terrain the map keeps.
# Variants whose terrain the pack changed share one briefing text, so any of them serves.
BRIEFINGS = ["TEXT_GDI_" + k + "_DESC" for k in (
    "CAPTURE_THE_BEACHHEAD", "KNOCK_OUT_THE_REFINERY", "DESTROY_THE_SAM_SITES", "GET_THE_RODS_BACK_EAST",
    "REPAIR_THE_GDI_BASE_GERMANY_B", "INFILTRATE_NOD_BASE", "FINISH_NOD_BASE", "RESTORE_GDI_BRATISLAVA",
    "SECURE_THE_DANUBE", "FIELD_TEST_ORCA_EAST", "EVACUATE_DELPHI", "EVACUATE_MOBIUS_A", "LEVEL_BIO_RESEARCH_LAB_B",
    "FISH_IN_A_BARREL", "DESTROY_THE_BASTARD_A")] + ["TEXT_NOD_" + k + "_DESC" for k in (
    "NIKOOMBAS_DEMISE", "INVASION_OF_EGYPT_NORTH", "PRISONBREAK_WEST", "BLIGHT_ON_OUM_HADJER", "WARTHOG_HUNT",
    "STEAL_THE_DETONATOR_WEST", "SICK_AND_DYING_SOUTH", "BATTLE_FOR_ZAIRE_EAST", "REINFORCE_EGYPT",
    "TERMINATE_DOCTOR_WONG", "RECAPTURE_EZEKIELS_WHEEL_WEST", "SECURE_ION_CANNON_SECURITY_CODES",
    "CRADLE_OF_MY_TEMPLE_NORTHWEST")] + [
    f"TEXT_COVERT_{'NOD' if n % 2 else 'GDI'}_CAMPAIGN_{(n + 1) // 2}_DESC" for n in range(1, 16)] + [
    f"TEXT_{k}_EAST_DESC" for k in ("PSX_GDI_60", "PSX_GDI_61", "PSX_GDI_62", "PSX_NOD_60", "PSX_NOD_61", "N64_NOD_30",
                                    "N64_NOD_90", "N64_NOD_21", "N64_NOD_22", "PSX_GDI_72")] + [
    f"TEXT_JURASSIC_{n}_DESC" for n in range(1, 6)]

# Each mission's single-player original in list order, its CCDATA/TFT<n>.INI from dust_campaigns.py.
ORIGINALS = (
    "G401 G402 G403 G406 G408 G411 G412 G414 G415 G417 G418 G419 G422 G423 G425 N501 N502 N505 N506 "
    "N508 N510 N513 N516 N517 N518 N520 N522 N523 X521 X421 X522 X422 X523 X423 X524 X424 X525 X425 "
    "X526 X426 X527 X427 X528 X441 X442 X443 X541 X542 X444 X445 X543 X544 X446 X461 X462 X463 X464 "
    "X465").split()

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
    if len(BRIEFINGS) != len(listed) or len(ORIGINALS) != len(listed):
        raise SystemExit(f"{len(BRIEFINGS)} briefings and {len(ORIGINALS)} originals for {len(listed)} missions")
    originals = {key: ORIGINALS[i] for i, (key, _) in enumerate(listed)}
    briefings = {key: BRIEFINGS[i] for i, (key, _) in enumerate(listed)}
    templates = {tid: (name, w, h)
                 for tid, name, w, h, _ in td_map_to_ra.parse_templates(td_map_to_ra.TD_TEMPLATE_TYPES)}

    def load(key):
        side = coop_faction_types.NOD if "/NOD/" in f"/{key}" else coop_faction_types.GDI
        with tempfile.TemporaryDirectory() as work:
            out = os.path.join(work, "map.mpr")
            convert_map(os.path.join(args.source, key + ".ini"), out, names[key], side, CREDIT[:-1],
                        original=os.path.join(MOD, f"CCDATA/TFT{originals[key]}.INI"))
            with open(out, encoding="latin-1", newline="") as f:
                text = f.read()
        if not text.startswith("[Basic]\r\n"):
            raise SystemExit("the converted map no longer opens with [Basic]")
        return text.replace("[Basic]\r\n", f"[Basic]\r\nBriefingTextID={briefings[key]}\r\n", 1)

    def picture(key, mission, work):
        path = os.path.join(args.source, key)
        with open(path + ".bin", "rb") as f:
            bindata = f.read()
        return render_td_preview.render_map(td_map_to_ra.read_ini(path + ".ini"), bindata, templates, False, None)

    write_pack(Pack("TC", 4001, CREDIT, listed, HEADERS, load, picture))


if __name__ == "__main__":
    main()
