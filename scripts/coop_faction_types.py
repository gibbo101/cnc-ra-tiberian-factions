#!/usr/bin/env python3
"""A co-op map's houses and its stock MCVs, construction yards, war factories and helipads fitted to Tiberian Factions.

usage: coop_faction_types.py MAP allies|soviet|gdi|nod [OUT]   (prints what it changed; writes OUT when given)
Each owner gets its side's type: Red Alert's stock types become Allied or Soviet ones by the owner's country,
Tiberian Dawn's GDI or Nod ones (GoodGuy GDI, BadGuy Nod), and the players' Multi houses play the mission's side.
Objects, base lists, team types and the build events naming a type by number change, and each Multi section gets a
Side= line the lobby shows; every other line is kept. The building-exists event keeps the stock number: it tests a
32-bit scan mask, where each faction type sets its stock type's bit. Rules the map sets for a stock type also go to
its faction types. In a Red Alert mission, a house TF gives another faction (GoodGuy, BadGuy, Germany, France)
fielding an RA side's forces trades names with a house of that side fielding none, everywhere the map names it.
coop_official_maps.py runs it on each bundled map (docs/coop-missions-design.md).
"""
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def enum(header, name):
    """{identifier: value} of an enum in redalert/<header>, every #if branch taken."""
    with open(os.path.join(REPO, "redalert", header)) as f:
        text = f.read()
    body = re.search(r"typedef enum " + name + r"[^{]*\{(.*?)\}", text, re.S).group(1)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    body = re.sub(r"^\s*#[^\n]*(\\\n[^\n]*)*", "", re.sub(r"//[^\n]*", "", body), flags=re.M)
    out, value = {}, 0
    for item in (x.strip() for x in body.split(",")):
        if not item:
            continue
        if "=" in item:
            key, expr = (s.strip() for s in item.split("="))
            value = int(expr) if expr.lstrip("-").isdigit() else out[expr]
        else:
            key = item
        out[key] = value
        value += 1
    return out


ALLIES, SOVIET, GDI, NOD = range(4)
SIDE_NAMES = ("Allies", "Soviet", "GDI", "Nod")
# Each game's stock types' owners by side: Red Alert's countries, Tiberian Dawn's two houses.
RA_SIDES = {"Spain": ALLIES, "Greece": ALLIES, "England": ALLIES, "Germany": ALLIES, "France": ALLIES,
            "Turkey": ALLIES, "GoodGuy": ALLIES, "USSR": SOVIET, "Ukraine": SOVIET, "BadGuy": SOVIET}
TD_SIDES = {"GoodGuy": GDI, "BadGuy": NOD}
# Houses by HousesType number, as team types and triggers name them.
HOUSES = ("Spain", "Greece", "USSR", "England", "Ukraine", "Germany", "France", "Turkey", "GoodGuy", "BadGuy",
          "Neutral", "Special") + tuple(f"Multi{n}" for n in range(1, 9))

# Stock type: {side: faction type}, by INI name and by the StructType or UnitType number redalert/defines.h gives it.
RA_NAMES = {"MCV": {ALLIES: "AMCV", SOVIET: "SMCV"}, "FACT": {ALLIES: "AFACT", SOVIET: "SFACT"},
            "WEAP": {ALLIES: "AWEAP", SOVIET: "SWEAP"}, "HPAD": {ALLIES: "AHPAD", SOVIET: "SHPAD"}}
TD_NAMES = {"TDMCV": {GDI: "TDGMCV", NOD: "TDNMCV"}, "TDFACT": {GDI: "TDGFACT", NOD: "TDNFACT"},
            "TDHPAD": {GDI: "TDGHPAD", NOD: "TDNHPAD"}}
STRUCTS, UNITS = enum("defines.h", "StructType"), enum("defines.h", "UnitType")
STOCK_STRUCTS = {"FACT": "CONST", "WEAP": "WEAP", "HPAD": "HELIPAD", "TDFACT": "TDFACT", "TDHPAD": "TDHPAD"}


def by_number(names, table, stock, prefix):
    """The INI-name swaps of the types in `stock` as {stock number: {side: faction type number}}."""
    return {table[prefix + stock[k]]: {side: table[prefix + v] for side, v in names[k].items()}
            for k in names if k in stock}


RA_STRUCTS = by_number(RA_NAMES, STRUCTS, STOCK_STRUCTS, "STRUCT_")
TD_STRUCTS = by_number(TD_NAMES, STRUCTS, STOCK_STRUCTS, "STRUCT_")
RA_UNITS = by_number(RA_NAMES, UNITS, {"MCV": "MCV"}, "UNIT_")
TD_UNITS = by_number(TD_NAMES, UNITS, {"TDMCV": "TDMCV"}, "UNIT_")
TEVENT_BUILD, TEVENT_BUILD_UNIT = (enum("tevent.h", "TEventType")[k] for k in ("TEVENT_BUILD", "TEVENT_BUILD_UNIT"))
# Events and actions whose data names a house (redalert/tevent.cpp Event_Needs, taction.cpp Action_Needs).
HOUSE_EVENTS = {1, 3, 5, 9, 10, 11, 24, 25, 26, 30}
HOUSE_ACTIONS = {1, 2, 3, 6, 9, 13}
OBJECT_SECTIONS = ("STRUCTURES", "UNITS", "INFANTRY", "SHIPS", "AIRCRAFT")
# Houses Tiberian Factions gives another faction (GDI, Nod, TS GDI, TS Nod), and the houses still playing each RA side.
TF_FACTION_HOUSES = ("GoodGuy", "BadGuy", "Germany", "France")
RA_SIDE_HOUSES = {SOVIET: ("USSR", "Ukraine"), ALLIES: ("Greece", "Spain", "Turkey", "England")}
# Types only one RA side fields, which tell a house's side; shared and civilian types tell nothing.
SOVIET_TYPES = {"E2", "E4", "DOG", "SHOK", "BARR", "KENN", "SFACT", "SWEAP", "SHPAD", "TSLA", "FTUR", "SAM",
                "AFLD", "SPEN", "IRON", "MSLO", "STEK", "FCOM", "3TNK", "4TNK", "V2RL", "TTNK", "QTNK", "HIND",
                "MIG", "YAK", "SS", "MSUB", "SMCV"}
ALLIED_TYPES = {"E3", "E7", "SPY", "MEDI", "MECH", "THF", "TENT", "AFACT", "AWEAP", "AHPAD", "GUN", "AGUN", "PBOX",
                "HBOX", "GAP", "PDOX", "ATEK", "SYRD", "1TNK", "2TNK", "ARTY", "JEEP", "MGG", "MRJ", "APC", "CA",
                "DD", "PT", "DOMF", "FACF", "WEAF", "AMCV", "STNK", "CTNK", "HELI", "TRAN"}
# Each table with the sides of the houses owning its stock types.
NAME_TABLES = ((RA_NAMES, RA_SIDES), (TD_NAMES, TD_SIDES))
STRUCT_TABLES = ((RA_STRUCTS, RA_SIDES), (TD_STRUCTS, TD_SIDES))
UNIT_TABLES = ((RA_UNITS, RA_SIDES), (TD_UNITS, TD_SIDES))


def ini_sections(text):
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


def sections(text):
    """{section: {key: value}} of an INI's text; a repeated key keeps its last value."""
    return {name: dict(pairs) for name, pairs in ini_sections(text).items()}


def any_swap(stock, house, mission, tables):
    """The faction type replacing `stock` for `house` from the first of `tables` that has it, or None to keep it.
    The players' Multi houses play `mission`; a stock type they own with no version for it is refused."""
    for table, sides in tables:
        if stock not in table:
            continue
        side = mission if house.startswith("Multi") else sides.get(house)
        if house.startswith("Multi") and side not in table[stock]:
            raise ValueError(f"{house} owns {stock}, which has no {SIDE_NAMES[mission]} version")
        return table[stock].get(side)
    return None


def house_named(field):
    """The house a team type or trigger names by HousesType number; empty for none."""
    house = int(field) if field.lstrip("-").isdigit() else -1
    return HOUSES[house] if 0 <= house < len(HOUSES) else ""


def house_swaps(ini):
    """{house: house} pairs trading names, so each house fielding an RA side's forces is a house of that side in TF.
    A house TF gives another faction trades with a house of the right side fielding no forces."""
    owned = {}
    for section in OBJECT_SECTIONS:
        for value in ini.get(section, {}).values():
            fields = value.split(",")
            if len(fields) > 1:
                owned.setdefault(fields[0], set()).add(fields[1])
    # A house's forces include its team types' members and its rebuild list, which arrive after the start.
    for value in ini.get("TeamTypes", {}).values():
        fields = value.split(",")
        if house_named(fields[0]) and len(fields) > 7 and fields[7].isdigit():
            owned.setdefault(house_named(fields[0]), set()).update(
                member.split(":")[0] for member in fields[8:8 + int(fields[7])])
    base = ini.get("Base", {})
    if base.get("Player"):
        owned.setdefault(base["Player"], set()).update(
            value.split(",")[0] for key, value in base.items() if key[:1].isdigit())

    def side_of(house):
        types = owned.get(house, set())
        soviet, allied = len(types & SOVIET_TYPES), len(types & ALLIED_TYPES)
        if soviet == allied == 0:
            return RA_SIDES.get(house) if types & set(RA_NAMES) else None
        return SOVIET if soviet > allied else ALLIES

    swaps = {}
    for house in TF_FACTION_HOUSES:
        side = side_of(house)
        if side is None:
            continue
        spare = [h for h in RA_SIDE_HOUSES[side] if side_of(h) is None and h not in swaps]
        if not spare:
            raise ValueError(f"{house} fields {SIDE_NAMES[side]} forces and no {SIDE_NAMES[side]} house is spare")
        spare.sort(key=lambda h: (h in owned, h in ini))
        swaps[house], swaps[spare[0]] = spare[0], house
    return swaps


def rehouse(text, swaps):
    """The map's text with each house in `swaps` renamed: sections, owners, Allies= and Player= lines, and the team
    types and triggers naming a house by number."""
    if not swaps:
        return text
    number = {name: n for n, name in enumerate(HOUSES)}
    by_number = {number[a]: number[b] for a, b in swaps.items()}

    def renumber(field, low_byte=False):
        value = int(field)
        house = value & 0xFF if low_byte else value
        if house not in by_number:
            return field
        return str((value & ~0xFF) | by_number[house] if low_byte else by_number[house])

    out, section = [], None
    for line in text.splitlines(keepends=True):
        m = re.match(r"(\s*\[)([^\]]+)(\].*)", line, re.S)
        if m:
            section = m.group(2)
            out.append(m.group(1) + swaps.get(section, section) + m.group(3))
            continue
        body = line.rstrip("\r\n")
        end = line[len(body):]
        if "=" not in body or body.lstrip().startswith(";"):
            out.append(line)
            continue
        key, value = body.split("=", 1)
        fields = value.split(",")
        if section in OBJECT_SECTIONS and len(fields) > 1:
            fields[0] = swaps.get(fields[0], fields[0])
        elif key.strip() in ("Allies", "Player"):
            fields = [swaps.get(f.strip(), f.strip()) for f in fields]
        elif section == "TeamTypes" and fields and fields[0].lstrip("-").isdigit():
            fields[0] = renumber(fields[0])
        elif section == "Trigs" and len(fields) >= 18:
            fields[1] = renumber(fields[1])
            for event, data in ((4, 6), (7, 9)):
                if int(fields[event]) in HOUSE_EVENTS:
                    fields[data] = renumber(fields[data], True)
            for action, data in ((10, 13), (14, 17)):
                if int(fields[action]) in HOUSE_ACTIONS:
                    fields[data] = renumber(fields[data], True)
        out.append(f"{key}={','.join(fields)}{end}")
    return "".join(out)


def convert(text, mission):
    """The map's text with its houses fitted to TF's and its stock types swapped for a mission of side `mission`,
    and a list of what changed."""
    swaps = house_swaps(sections(text)) if mission in (ALLIES, SOVIET) else {}
    text = rehouse(text, swaps)
    ini = sections(text)
    eol = "\r\n" if "\r\n" in text else "\n"
    base_owner = ini.get("Base", {}).get("Player", "")
    changes, out, section = [f"house {a} -> {b}" for a, b in swaps.items()], [], None
    for line in text.splitlines(keepends=True):
        m = re.match(r"\s*\[([^\]]+)\]", line)
        if m:
            section = m.group(1)
            out.append(line)
            if re.fullmatch(r"Multi[1-8]", section) and "Side" not in ini[section]:
                out.append(f"Side={SIDE_NAMES[mission]}{eol}")
                changes.append(f"[{section}] Side={SIDE_NAMES[mission]}")
            continue
        body = line.rstrip("\r\n")
        end = line[len(body):]
        if "=" not in body or body.lstrip().startswith(";"):
            out.append(line)
            continue
        key, value = body.split("=", 1)
        fields = value.split(",")
        new = fields
        if section in ("STRUCTURES", "UNITS") and len(fields) > 1:
            kind = any_swap(fields[1], fields[0], mission, NAME_TABLES)
            new = fields[:1] + [kind] + fields[2:] if kind else fields
        elif section == "Base" and key.isdigit():
            kind = any_swap(fields[0], base_owner, mission, NAME_TABLES)
            new = [kind] + fields[1:] if kind else fields
        elif section == "TeamTypes" and fields:
            house = house_named(fields[0])
            new = [re.sub(r"^(\w+):", lambda t: (any_swap(t.group(1), house, mission, NAME_TABLES) or t.group(1)) + ":",
                          f) for f in fields]
        elif section == "Trigs" and len(fields) >= 10:
            house = house_named(fields[1])
            new = list(fields)
            for event, data in ((4, 6), (7, 9)):
                kind = int(fields[event])
                tables = STRUCT_TABLES if kind == TEVENT_BUILD else UNIT_TABLES if kind == TEVENT_BUILD_UNIT else ()
                number = any_swap(int(fields[data]), house, mission, tables)
                if number is not None:
                    new[data] = str(number)
        if new != fields:
            changes.append(f"[{section}] {key}={value}  ->  {','.join(new)}")
            line = f"{key}={','.join(new)}{end}"
        out.append(line)
    return "".join(out) + rule_copies(ini, eol, changes), changes


def rule_copies(ini, eol, changes):
    """Sections giving each faction type the rules the map sets for its stock type, keeping the faction's Owner=;
    a faction type the map sets rules for itself keeps them."""
    out = []
    for table, _ in NAME_TABLES:
        for stock, kinds in table.items():
            rules = {k: v for k, v in ini.get(stock, {}).items() if k.lower() != "owner"}
            for kind in kinds.values():
                if rules and kind not in ini:
                    out.append(f"{eol}[{kind}]{eol}" + "".join(f"{k}={v}{eol}" for k, v in rules.items()))
                    changes.append(f"[{kind}] from [{stock}]: {', '.join(f'{k}={v}' for k, v in rules.items())}")
    return "".join(out)


def main():
    names = [name.lower() for name in SIDE_NAMES]
    if len(sys.argv) not in (3, 4) or sys.argv[2] not in names:
        raise SystemExit(__doc__)
    with open(sys.argv[1], encoding="latin-1", newline="") as f:
        text, changes = convert(f.read(), names.index(sys.argv[2]))
    print("\n".join(changes) or "nothing to change")
    if len(sys.argv) == 4:
        with open(sys.argv[3], "w", encoding="latin-1", newline="") as f:
            f.write(text)


if __name__ == "__main__":
    main()
