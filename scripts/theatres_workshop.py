#!/usr/bin/env python3
"""Prepare the TS and RA2 Theatres add-ons for upload: their folders, uploader manifests and previews.

Usage:  theatres_workshop.py [ITEM ...]      (no arguments: TS-Theatres and RA2-Theatres)

For each item, from the add-on scripts/ts_official_maps.py built in build/<Item>:
  dist/theatres-uploads/<Item>/<Item>/       the add-on inside a named subfolder, the layout the game's Workshop
                                             scanner needs for the item to show in the in-game mod list
  tools/workshop-uploader/packs/<Item>.json  the uploader manifest. One that exists keeps its publishedfileid and
                                             visibility; a new one starts Private (2), to be promoted after a test.
  tools/workshop-uploader/packs/<Item>.jpg   the preview, from resources/workshop-previews/<Item>.jpg, under the
                                             uploader's 1 MB limit.
Refuses an add-on that isn't built or is older than the scripts that build it.

Publish one with:  cd tools/workshop-uploader && dotnet run --no-build -- packs/<Item>.json "change note"

License: GPL v3.
"""
import json
import os
import shutil
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ea_guidelines_check as guidelines  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UPLOADS = os.path.join(REPO, "dist", "theatres-uploads")
MANIFESTS = os.path.join(REPO, "tools", "workshop-uploader", "packs")
SHOTS = os.path.join(REPO, "resources", "workshop-previews")
BUILDERS = ("scripts/ts_official_maps.py", "scripts/ts_map_picture.py", "scripts/ts_map.py",
            "scripts/r2_pack_garrison_fx.py")
TF_URL = "https://steamcommunity.com/sharedfiles/filedetails/?id=3729834253"
DESCRIPTION_LIMIT = 8000

NEEDS_TF = (
    f"[b]This is an add-on for the [url={TF_URL}]Tiberian Factions[/url] mod. It needs Tiberian Factions and won't "
    "work on its own or with any other mod.[/b]\n\n")

HOW_TO = (
    "[h2]How to play[/h2]\n\n"
    "[olist]\n"
    f"[*]Subscribe to [url={TF_URL}]Tiberian Factions[/url] and to this add-on, or tick it on Tiberian Factions' "
    "ADD-ONS screen.\n"
    "[*]In the game's Mods menu, enable both.\n"
    "[*]Restart the game: it only picks up a change to enabled mods after a restart.\n"
    "[/olist]\n"
    "The maps join skirmish's Official map list. In LAN and online games, every player needs the add-on.\n\n")

CREDITS = (
    "[h2]AI disclosure[/h2]\n\n"
    "The scripts that convert these maps, and Tiberian Factions' code, were written with AI assistance. The maps, "
    "their art and their sounds are Westwood's and Electronic Arts'.\n\n"
    "[h2]Credits[/h2]\n\n"
    "Original maps, terrain art and sounds: Westwood Studios and Electronic Arts.\n"
    "Conversion to Red Alert Remastered: gibbo101.\n")

ITEMS = {
    "TS-Theatres": {
        "title": "Tiberian Sun Theatres for Tiberian Factions",
        "marker": "CCDATA/TSTHEATRES.INI",
        "description": (
            "[h1]Tiberian Sun Theatres[/h1]\n\n"
            f"[b]{guidelines.DISCLAIMER}[/b]\n\n"
            "Fight the Second Tiberium War on its own ground. All 39 of Tiberian Sun and Firestorm's multiplayer "
            "maps, in their own temperate and snow theatres, for Tiberian Factions in Red Alert Remastered.\n\n"
            + NEEDS_TF + HOW_TO +
            "[h2]What's in it[/h2]\n\n"
            "[list]\n"
            "[*]Every Tiberian Sun and Firestorm multiplayer map, drawn as Tiberian Sun draws it\n"
            "[*]Tunnels your units drive through\n"
            "[*]Bridges that fall, and repair huts an engineer uses to rebuild them\n"
            "[*]Ice that cracks under heavy vehicles, and cliffs that can be blown apart\n"
            "[*]Tiberian Sun's green and blue Tiberium\n"
            "[/list]\n\n"
            + CREDITS),
    },
    "RA2-Theatres": {
        "title": "Red Alert 2 Theatres for Tiberian Factions",
        "marker": "CCDATA/RA2THEATRES.INI",
        "description": (
            "[h1]Red Alert 2 Theatres[/h1]\n\n"
            f"[b]{guidelines.DISCLAIMER}[/b]\n\n"
            "Take the war to Red Alert 2's cities. 107 of Yuri's Revenge's multiplayer maps, in their own theatres, "
            "for Tiberian Factions in Red Alert Remastered.\n\n"
            + NEEDS_TF + HOW_TO +
            "[h2]What's in it[/h2]\n\n"
            "[list]\n"
            "[*]Yuri's Revenge's multiplayer maps, drawn as Red Alert 2 draws them\n"
            "[*]Civilian buildings your soldiers garrison and fire from, as in Red Alert 2\n"
            "[*]Tech buildings an engineer captures: the Oil Derrick pays out, the Hospital heals your infantry, "
            "the Machine Shop repairs your vehicles, the Airport calls in paratroopers, the Power Plant powers your "
            "base and the Outpost fires missiles at your enemies and repairs your vehicles\n"
            "[*]Red Alert 2's ore and gems, and walls that break\n"
            "[/list]\n\n"
            + CREDITS),
    },
}


def stale(item):
    """The scripts newer than the item's build, or [the marker] when it isn't built."""
    marker = os.path.join(REPO, "build", item, ITEMS[item]["marker"])
    if not os.path.exists(marker):
        return [marker]
    return [s for s in BUILDERS if os.path.getmtime(os.path.join(REPO, s)) > os.path.getmtime(marker)]


def stage(item):
    folder = os.path.join(UPLOADS, item, item)
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    shutil.copytree(os.path.join(REPO, "build", item), folder)
    return os.path.relpath(os.path.join(UPLOADS, item), MANIFESTS)


def manifest(item, content):
    path = os.path.join(MANIFESTS, f"{item}.json")
    old = json.load(open(path)) if os.path.exists(path) else {}
    description = ITEMS[item]["description"]
    if len(description) > DESCRIPTION_LIMIT:
        raise SystemExit(f"{item}: description is {len(description)} characters, over {DESCRIPTION_LIMIT}")
    data = {
        "appid": 1213210,
        "publishedfileid": old.get("publishedfileid", ""),
        "contentfolder": content,
        "previewfile": f"{item}.jpg",
        "visibility": old.get("visibility", 2),
        "title": ITEMS[item]["title"],
        "description": description,
        "tags": ["RA", "RedAlertMod"],
        "metadata": "",
    }
    with open(path, "w") as fh:
        json.dump(data, fh, indent=2)
        fh.write("\n")
    return path


def preview(item):
    shot = os.path.join(SHOTS, f"{item}.jpg")
    if not os.path.exists(shot):
        raise SystemExit(f"{item}: no preview at {shot}")
    path = os.path.join(MANIFESTS, f"{item}.jpg")
    for quality in (92, 85, 80, 70):
        Image.open(shot).convert("RGB").save(path, quality=quality)
        if os.path.getsize(path) < 1_000_000:
            return path
    raise SystemExit(f"{item}: preview is over the uploader's 1 MB limit")


def main(wanted):
    for item in wanted or ITEMS:
        if item not in ITEMS:
            raise SystemExit(f"unknown item {item}; one of {', '.join(ITEMS)}")
        old = stale(item)
        if old:
            raise SystemExit(f"{item}: rebuild it first (scripts/ts_official_maps.py); newer than the build: "
                             + ", ".join(old))
        content = stage(item)
        path = manifest(item, content)
        preview(item)
        problems = guidelines.check_manifest(path) + guidelines.check_content(os.path.join(UPLOADS, item))
        if problems:
            raise SystemExit("\n".join(problems) + "\nEA's C&C modding guidelines: docs/ea-modding-guidelines.md")
        print(f"{item}: staged, manifest {os.path.relpath(path, REPO)}")


if __name__ == "__main__":
    main(sys.argv[1:])
