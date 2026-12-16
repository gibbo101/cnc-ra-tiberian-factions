#!/usr/bin/env python3
"""A co-op map's stock MCV, construction yard, war factory and helipad as Tiberian Factions' Allied or Soviet ones.

usage: coop_faction_types.py MAP allies|soviet [OUT]   (prints what it changed; writes OUT when given)
Each owner gets its side's type: a map house its country's side, the players' Multi houses the mission's side
given. Objects, base lists, team types and the trigger events naming a type by number change, and
each Multi section gets a Side= line the lobby shows; every other line is kept as it is. coop_official_maps.py runs
it on each bundled map (docs/coop-missions-design.md).
"""
import re
import sys

ALLIED = ("Spain", "Greece", "England", "Germany", "France", "Turkey", "GoodGuy")
SOVIET = ("USSR", "Ukraine", "BadGuy")
# Houses by HousesType number, as team types and triggers name them.
HOUSES = ALLIED[:2] + ("USSR", "England", "Ukraine", "Germany", "France", "Turkey", "GoodGuy", "BadGuy",
                       "Neutral", "Special") + tuple(f"Multi{n}" for n in range(1, 9))

# Stock type: (Allied, Soviet) by INI name, and the StructType or UnitType numbers redalert/defines.h gives them.
NAMES = {"MCV": ("AMCV", "SMCV"), "FACT": ("AFACT", "SFACT"), "WEAP": ("AWEAP", "SWEAP"), "HPAD": ("AHPAD", "SHPAD")}
STRUCT_NUMBERS = {11: (118, 117), 2: (119, 120), 14: (121, 122)}
UNIT_NUMBERS = {11: (43, 40)}
TEVENT_BUILD, TEVENT_BUILD_UNIT, TEVENT_BUILDING_EXISTS = 19, 20, 32
SIDE_NAMES = ("Allies", "Soviet")


def sections(text):
    """{section: {key: value}} of an INI's text."""
    out, current = {}, None
    for line in text.splitlines():
        m = re.match(r"\s*\[([^\]]+)\]", line)
        if m:
            current = out.setdefault(m.group(1), {})
        elif current is not None and "=" in line and not line.lstrip().startswith(";"):
            key, value = line.split("=", 1)
            current[key.strip()] = value.strip()
    return out


def house_side(house, mission):
    """0 Allied, 1 Soviet, None for civilians; the players' Multi houses play the mission's side."""
    if house in ALLIED:
        return 0
    if house in SOVIET:
        return 1
    return mission if house.startswith("Multi") else None


def number_side(field, mission):
    house = int(field) if field.lstrip("-").isdigit() else -1
    return house_side(HOUSES[house], mission) if 0 <= house < len(HOUSES) else None


def convert(text, mission):
    """The map's text with its stock types swapped for a mission of side `mission`, and a list of what changed."""
    ini = sections(text)
    eol = "\r\n" if "\r\n" in text else "\n"
    base_owner = ini.get("Base", {}).get("Player", "")
    changes, out, section = [], [], None
    for line in text.splitlines(keepends=True):
        m = re.match(r"\s*\[([^\]]+)\]", line)
        if m:
            section = m.group(1)
            out.append(line)
            if re.fullmatch(r"Multi[1-8]", section) and "Side" not in ini[section]:
                out.append(f"Side={SIDE_NAMES[house_side(section, mission)]}{eol}")
                changes.append(f"[{section}] Side={SIDE_NAMES[house_side(section, mission)]}")
            continue
        body = line.rstrip("\r\n")
        end = line[len(body):]
        if "=" not in body or body.lstrip().startswith(";"):
            out.append(line)
            continue
        key, value = body.split("=", 1)
        fields = value.split(",")
        new = fields
        if section in ("STRUCTURES", "UNITS") and len(fields) > 1 and fields[1] in NAMES:
            side = house_side(fields[0], mission)
            if side is not None:
                new = fields[:1] + [NAMES[fields[1]][side]] + fields[2:]
        elif section == "Base" and key.isdigit() and fields[0] in NAMES:
            side = house_side(base_owner, mission)
            if side is not None:
                new = [NAMES[fields[0]][side]] + fields[1:]
        elif section == "TeamTypes" and fields:
            side = number_side(fields[0], mission)
            if side is not None:
                new = [re.sub(r"^(\w+):", lambda t: NAMES[t.group(1)][side] + ":" if t.group(1) in NAMES
                              else t.group(0), f) for f in fields]
        elif section == "Trigs" and len(fields) >= 10:
            side = number_side(fields[1], mission)
            new = list(fields)
            for event, data in ((4, 6), (7, 9)):
                kind, number = int(fields[event]), int(fields[data])
                table = (STRUCT_NUMBERS if kind in (TEVENT_BUILD, TEVENT_BUILDING_EXISTS)
                         else UNIT_NUMBERS if kind == TEVENT_BUILD_UNIT else {})
                if side is not None and number in table:
                    new[data] = str(table[number][side])
        if new != fields:
            changes.append(f"[{section}] {key}={value}  ->  {','.join(new)}")
            line = f"{key}={','.join(new)}{end}"
        out.append(line)
    return "".join(out), changes


def main():
    if len(sys.argv) not in (3, 4) or sys.argv[2] not in ("allies", "soviet"):
        raise SystemExit(__doc__)
    with open(sys.argv[1], encoding="latin-1", newline="") as f:
        text, changes = convert(f.read(), ("allies", "soviet").index(sys.argv[2]))
    print("\n".join(changes) or "nothing to change")
    if len(sys.argv) == 4:
        with open(sys.argv[3], "w", encoding="latin-1", newline="") as f:
            f.write(text)


if __name__ == "__main__":
    main()
