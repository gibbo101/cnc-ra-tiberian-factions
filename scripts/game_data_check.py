#!/usr/bin/env python3
"""Cross-check the built mod's data: XML, rules.ini, mapeditor.json, the sidebar's entries and TFASSETS.MIX.
Exits 1 on any fault. Usage: game_data_check.py [mod folder]
"""
import json
import re
import sys
import xml.dom.minidom
from pathlib import Path

from mix_tools import read_mix, ww_crc

REPO = Path(__file__).resolve().parent.parent
MOD = REPO / "resources/remaster_mods/Vanilla_RA"

# References EA's own rules.ini leaves dangling: (section, key).
EA_DANGLING = {("carr", "primary"), ("camera", "projectile")}

# TF's types whose names don't start with TD or TS.
OTHER_TYPES = re.compile(r"(aweap|sweap|ahpad|shpad|amcv|smcv|r2\w+|c3\w+|(al|sv)gate\w)$")

# Types the map editor has no entry for: gates, wall and fence pieces, purchase tokens and the Hunter Seeker.
# TSLA is EA's Tesla Coil, which the editor knows by itself.
NOT_IN_EDITOR = {
    "algateh", "algatev", "svgateh", "svgatev", "tdggateh", "tdggatev", "tdngateh", "tdngatev", "tsgateh", "tsgatev",
    "tsngateh", "tsngatev",
    "tswall", "tsnwall", "tsnfnce", "tsla", "ts4pair", "tsmdiv", "tshunt",
}


def read_rules(path):
    """Return ({section: {key: value}}, faults), names in lower case, as INIClass reads the file."""
    sections, faults, current = {}, [], None
    for number, line in enumerate(path.read_text("latin-1").splitlines(), 1):
        line = line.split(";")[0].strip()
        header = re.fullmatch(r"\[(.+)\]", line)
        if header:
            name = header[1].strip().lower()
            if name in sections:
                faults.append(f"rules.ini:{number}: [{header[1]}] is there twice; the game drops the second")
            current = sections.setdefault(name, {})
        elif "=" in line and current is not None:
            key, value = (part.strip() for part in line.split("=", 1))
            if not key or not value:
                continue
            if key.lower() in current:
                faults.append(f"rules.ini:{number}: {key}= is there twice in its section; the game keeps the first")
            current.setdefault(key.lower(), value)
    return sections, faults


def check_xml(mod):
    """Every XML file parses: the launcher dies at startup on one that doesn't."""
    faults = []
    for path in sorted(p for p in mod.rglob("*") if p.suffix.lower() == ".xml"):
        try:
            xml.dom.minidom.parse(str(path))
        except Exception as error:
            faults.append(f"{path.relative_to(mod)}: {error}")
    return faults


def check_announcer(mod):
    """Every announcer line waits its turn: the launcher drops one that can't play at once unless it may queue."""
    text = (mod / "Data/XML/AUDIO/SFXEVENTSLOCALIZED.XML").read_text("utf-8")
    text = re.sub(r"<!--.*?-->", "", text, flags=re.S)
    events = re.findall(r'<LocalizedSFXEvent Name="([^"]+)" Preset="_PRESET_HUD">(.*?)</LocalizedSFXEvent>', text, re.S)
    if not events:
        return ["SFXEVENTSLOCALIZED.XML: no announcer events found"]
    return [f"SFXEVENTSLOCALIZED.XML: {name} has no QueueIfCantPlay, so it is lost while another line plays"
            for name, body in events if not re.search(r"<QueueIfCantPlay>\s*True\b", body)]


def check_references(rules):
    """Every weapon, projectile, warhead and prerequisite a section names has a section of its own."""
    faults = []
    for name, keys in rules.items():
        for key in ("primary", "secondary", "projectile", "warhead", "prerequisite"):
            if name == "maximums" or (name, key) in EA_DANGLING:
                continue
            for target in keys.get(key, "").lower().split(","):
                target = target.strip()
                if target and target != "none" and target not in rules:
                    faults.append(f"rules.ini: [{name}] {key}={target} has no section")
    return faults


def check_types(mod, rules):
    """The map editor's list, rules.ini and the sidebar's entries name the same types."""
    editor = json.loads((mod / "mapeditor.json").read_text())
    listed = {t["name"].lower() for kind in ("buildings", "units", "infantry") for t in editor[kind]}
    types = {n for n, k in rules.items()
             if (re.match(r"t[ds]", n) or OTHER_TYPES.match(n)) and "cost" in k and "strength" in k}
    buildables = (mod / "Data/XML/OBJECTS/UNITS/RABUILDABLES.XML").read_text("utf-8")
    # An entry is RA_<type>, or RA_<type>_<badges> for a type whose cameo shows its factions.
    entries = {n.lower().split("_")[0] for n in re.findall(r'<ObjectTypeClass Name="RA_([^"]+)"', buildables)}

    faults = [f"mapeditor.json: {n} has no section in rules.ini" for n in sorted(listed - set(rules))]
    faults += [f"mapeditor.json: {n} is missing (scripts/editor_manifest.py)"
               for n in sorted(types - listed - NOT_IN_EDITOR)]
    faults += [f"RABUILDABLES.XML: {n} can be built but has no RA_{n.upper()} entry" for n in sorted(types - entries)
               if int(rules[n].get("techlevel", "-1")) >= 0]
    return faults


def check_mix(mod):
    """TFASSETS.MIX is whole and holds every shape scripts/build_tfassets.sh lists by name."""
    count, size, entries, blob = read_mix(str(mod / "CCDATA/TFASSETS.MIX"))
    held = {crc & 0xFFFFFFFF for crc, _, _ in entries}
    faults = []
    if len(held) != count:
        faults.append(f"TFASSETS.MIX: {count - len(held)} entries share a name")
    if size != len(blob) or any(offset + length > size for _, offset, length in entries):
        faults.append("TFASSETS.MIX: its index doesn't match its data")
    script = (REPO / "scripts/build_tfassets.sh").read_text()
    for name in re.findall(r'^\s*(?:PACK_ARGS\+=\()?"[^":]+:([\w.]+)"', script, re.M):
        if ww_crc(name) & 0xFFFFFFFF not in held:
            faults.append(f"TFASSETS.MIX: {name} is missing; run scripts/build_tfassets.sh")
    return faults


def main():
    mod = Path(sys.argv[1]) if len(sys.argv) > 1 else MOD
    rules, faults = read_rules(mod / "CCDATA/rules.ini")
    faults += check_xml(mod) + check_announcer(mod) + check_references(rules)
    faults += check_types(mod, rules) + check_mix(mod)
    for fault in faults:
        print(fault)
    print(f"game_data_check: {len(faults)} fault(s)" if faults else "game_data_check: clean")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
