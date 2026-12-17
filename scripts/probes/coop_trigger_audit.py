"""List bundled co-op maps' location triggers that only one player's units can spring.

Prints per map each entered/zone/crossing event naming one Multi house, and whether its cells are covered for every seat.
"""

import configparser
import pathlib
import sys

CCDATA = pathlib.Path(__file__).resolve().parents[2] / "resources/remaster_mods/Vanilla_RA/CCDATA"
LOCATION_EVENTS = {1: "entered", 24: "zone", 25: "cross-h", 26: "cross-v"}
CONTROL = {0: "only", 1: "and", 2: "or", 3: "linked"}
MULTI1 = 12


def read_ini(path):
    ini = configparser.ConfigParser(strict=False, interpolation=None, delimiters=("=",))
    ini.optionxform = str
    ini.read_string(path.read_text(encoding="latin-1", errors="replace"))
    return ini


def seats(ini):
    return [MULTI1 + n for n in range(8) if ini.has_section(f"Multi{n + 1}")]


def location_events(fields):
    control = int(fields[2])
    events = [(int(fields[4]), int(fields[6]))]
    if control != 0:
        events.append((int(fields[7]), int(fields[9])))
    return control, [(LOCATION_EVENTS[e], house) for e, house in events if e in LOCATION_EVENTS]


def audit(path):
    ini = read_ini(path)
    humans = seats(ini)
    if len(humans) < 2 or not ini.has_section("Trigs"):
        return []
    cells = {}
    if ini.has_section("CellTriggers"):
        for cell, name in ini.items("CellTriggers"):
            cells.setdefault(name, []).append(int(cell))
    houses_by_trigger = {}
    rows = []
    for name, value in ini.items("Trigs"):
        fields = value.split(",")
        control, events = location_events(fields)
        human_houses = {house for _, house in events if house in humans}
        if not human_houses:
            continue
        houses_by_trigger[name] = human_houses
        rows.append((name, CONTROL.get(control, control), events, cells.get(name, [])))
    humans = set(humans)
    covered = {}
    for name, houses in houses_by_trigger.items():
        for cell in cells.get(name, []):
            covered.setdefault(cell, set()).update(houses)
    out = []
    for name, control, events, trig_cells in rows:
        full = bool(trig_cells) and all(covered.get(c, set()) >= set(humans) for c in trig_cells)
        both = control == "and" and len({h for _, h in events if h in humans}) > 1
        verdict = "needs-both" if both else ("covered" if full else "ONE-PLAYER")
        desc = " ".join(f"{kind}:M{house - MULTI1 + 1}" if house >= MULTI1 else f"{kind}:{house}" for kind, house in events)
        out.append(f"  {name:8} {control:6} {desc:28} cells={len(trig_cells):3} {verdict}")
    return out


def main():
    paths = sorted(CCDATA.glob("TFBA*.INI")) + sorted(CCDATA.glob("TFTC*.INI"))
    if len(sys.argv) > 1:
        paths = [p for p in paths if p.stem in sys.argv[1:]]
    for path in paths:
        ini = read_ini(path)
        rows = audit(path)
        if rows:
            name = ini.get("Basic", "Name", fallback="")
            print(f"{path.stem} {name} seats={len(seats(ini))}")
            print("\n".join(rows))


if __name__ == "__main__":
    main()
