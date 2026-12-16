#!/usr/bin/env python3
"""A co-op map's stock MCVs, construction yards, war factories and helipads as Tiberian Factions' faction ones.

usage: coop_faction_types.py MAP allies|soviet|gdi|nod [OUT]   (prints what it changed; writes OUT when given)
Each owner gets its side's type: Red Alert's stock types become Allied or Soviet ones by the owner's country,
Tiberian Dawn's GDI or Nod ones (GoodGuy GDI, BadGuy Nod), and the players' Multi houses play the mission's side.
Objects, base lists, team types and the build events naming a type by number change, and each Multi section gets
a Side= line the lobby shows; every other line is kept. The building-exists event keeps the stock number: it tests
a 32-bit scan mask, where each faction type sets its stock type's bit. coop_official_maps.py runs it on each
bundled map (docs/coop-missions-design.md).
"""
import re
import sys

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
RA_STRUCTS = {11: {ALLIES: 118, SOVIET: 117}, 2: {ALLIES: 119, SOVIET: 120}, 14: {ALLIES: 121, SOVIET: 122}}
TD_STRUCTS = {102: {GDI: 114, NOD: 113}, 97: {GDI: 115, NOD: 116}}
RA_UNITS = {11: {ALLIES: 43, SOVIET: 40}}
TD_UNITS = {22: {GDI: 42, NOD: 41}}
TEVENT_BUILD, TEVENT_BUILD_UNIT = 19, 20
# Each table with the sides of the houses owning its stock types.
NAME_TABLES = ((RA_NAMES, RA_SIDES), (TD_NAMES, TD_SIDES))
STRUCT_TABLES = ((RA_STRUCTS, RA_SIDES), (TD_STRUCTS, TD_SIDES))
UNIT_TABLES = ((RA_UNITS, RA_SIDES), (TD_UNITS, TD_SIDES))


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
    return "".join(out), changes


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
