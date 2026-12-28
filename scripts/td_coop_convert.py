#!/usr/bin/env python3
"""A TD co-op map (classic .ini + .bin) as a TF co-op map (docs/coop-missions-design.md).

usage: td_coop_convert.py <td.ini> <out.mpr> [--name NAME] [--side gdi|nod] [--reveal]
Writes the .mpr, .json and .tga triplet the lobby's Custom list reads. td_map_to_ra.py converts the ground; this adds
the map's objects, houses, waypoints, team types and time triggers in Red Alert's format, and a Win and Lose rule.
td_coop_maps.py bundles the TD co-op pack with it.
"""
import argparse
import functools
import json
import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import td_map_to_ra  # noqa: E402
from td_map_to_ra import get_sec, read_ini  # noqa: E402
import coop_faction_types  # noqa: E402
from coop_faction_types import enum  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RULES = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA/CCDATA/rules.ini")
OFFSET = (td_map_to_ra.RA_W - td_map_to_ra.TD_W) // 2
# How much nearer its aim, in cells, a landing must be for a hovercraft to steer there and not run straight.
DETOUR = 5
NAMES = coop_faction_types.HOUSES
HOUSES = {name.lower(): index for index, name in enumerate(NAMES)}
SEATS = {"multi1": 0, "multi2": 1, "multi3": 2, "multi4": 3}
CIVILIAN_HOUSES = ("neutral", "special")
VILLAGER = re.compile(r"[VC]\d+")
TD_HOME, TD_REINF = 26, 27
RA_HOME, RA_REINF = td_map_to_ra.RA_HOME, 99
TRANSPORTS = {"TRAN", "LST"}
VESSELS = {"TDBOAT", "TDLST"}
# TD's MSAM is GDI's rocket launcher and its MLRS is Nod's SSM launcher; TF names them the other way round.
OWN_TYPES = {"TRAN": "TRAN", "MSAM": "TDMLRS", "MLRS": "TDMSAM"}
LANDING_FIRST = 40
GLOBAL_FIRST = 28  # Red Alert has globals 0 to 29
# Each type TD's players can build: its multiplayer build level and its first single-player scenario
# (TIBERIANDAWN BDATA.CPP, UDATA.CPP, IDATA.CPP, AADATA.CPP; 98 is out of the campaigns' reach).
TD_LEVELS = {
    "TDNUKE": (0, 1), "TDPYLE": (0, 1), "TDHAND": (0, 2), "TDPROC": (1, 2), "TDSILO": (1, 2), "TDHQ": (2, 3),
    "TDWEAP": (2, 5), "TDAFLD": (2, 5), "TDSAM": (6, 5), "TDGTWR": (2, 7), "TDGUN": (2, 8), "TDFIX": (5, 8),
    "TDHPAD": (6, 10), "TDOBLI": (4, 11), "TDATWR": (4, 13), "TDEYE": (7, 13), "TDTMPL": (7, 13), "TDNUK2": (5, 13),
    "SBAG": (2, 5), "CYCL": (5, 9), "BRIK": (7, 13),
    "TDJEEP": (2, 5), "TDBGGY": (4, 5), "TDBIKE": (2, 5), "TDAPC": (4, 5), "TDLTNK": (3, 5), "TDMTNK": (3, 7),
    "TDHARV": (2, 7), "TDFTNK": (4, 9), "TDARTY": (6, 9), "TDMLRS": (7, 11), "TDSTNK": (5, 12), "TDHTNK": (5, 13),
    "TDMCV": (7, 15), "TDMSAM": (7, 98),
    "TDE1": (1, 1), "TDE2": (1, 3), "TDE3": (2, 3), "TDE4": (1, 5), "TDE5": (7, 98), "TDE6": (3, 2),
    "TDRMBO": (7, 98), "TDORCA": (6, 10), "TDHELI": (6, 10), "TRAN": (6, 98)}
WAVE_MARGIN = 10  # tenths of a minute after a house's last wave: a wave still flying or carried counts as destroyed


EV, ACT, TM = enum("tevent.h", "TEventType"), enum("taction.h", "TActionType"), enum("teamtype.h", "TeamMissionType")
SPC = enum("defines.h", "SpecialWeaponType")
# TD's special-weapon actions: (RA action, special, house that gets it); Nuke to BadGuy, Ion Cannon to GoodGuy.
# The Airstrike goes to both humans when the players' side owns the trigger, and is left out when the enemy does.
SPECIALS = {"airstrike": ("TACTION_FULL_SPECIAL", "SPC_TD_AIR_STRIKE", None),
            "nuclear missile": ("TACTION_1_SPECIAL", "SPC_TD_NUKE", "badguy"),
            "ion cannon": ("TACTION_1_SPECIAL", "SPC_TD_ION_CANNON", "goodguy")}


@functools.cache
def rules():
    """TF's rules.ini as {section, uppered: {key, lowered: value}}."""
    return {name.upper(): {k.lower(): v.split(";")[0].strip() for k, v in lines}
            for name, lines in read_ini(RULES).items()}


def rules_types():
    return set(rules())


def skirmish_level_fixes():
    """[(type, [("TechLevel", TD's build level)])] for each type TF's skirmish rules open at another level than TD."""
    return [(kind, [("TechLevel", level)]) for kind, (level, _) in TD_LEVELS.items()
            if int(rules()[kind]["techlevel"]) != level]


def type_name(td, known):
    """TF's type for a TD object name: its TD port first, then Red Alert's own, else None."""
    td = td.upper()
    for name in ("TD" + td, td):
        if name in known:
            return name
    return None


def cell(td_cell):
    td_cell = int(td_cell)
    return td_map_to_ra.ra_cell(td_cell % td_map_to_ra.TD_W + OFFSET, td_cell // td_map_to_ra.TD_W + OFFSET)


def waypoint(number):
    return {TD_HOME: RA_HOME, TD_REINF: RA_REINF}.get(number, number)


def house(name):
    return HOUSES.get(name.strip().lower())


class Ground:
    """The TD map's land type by cell, from TD's template land types and td_shore_land.json, to find landings."""

    PASSABLE = {"CLEAR", "BEACH", "ROAD", "ROUGH"}

    def __init__(self, ini, secs):
        import td_templates
        names = {tid: name for tid, name, _, _, _ in td_map_to_ra.parse_templates(td_map_to_ra.TD_TEMPLATE_TYPES)}
        lands = td_templates.land_specs()
        theatre = dict((k.lower(), v) for k, v in get_sec(secs, "Map")).get("theater", "temperate").lower()
        shores = json.loads(td_templates.SHORE_LAND.read_text()).get(theatre, {})
        with open(os.path.splitext(ini)[0] + ".bin", "rb") as f:
            data = f.read()
        self.land = []
        for i in range(td_map_to_ra.TD_W ** 2):
            tid, icon = data[i * 2], data[i * 2 + 1]
            name = names.get(tid, "clear1") if tid != 0xFF else "clear1"
            land, alt, alts = lands.get(name, ("CLEAR", "CLEAR", frozenset()))
            land = alt if icon in alts else land
            letter = shores.get(name, "")[icon:icon + 1]
            self.land.append(td_templates.SHORE_LETTER.get(letter, land))
        info = {k.lower(): int(v) for k, v in get_sec(secs, "Map") if k.lower() in ("x", "y", "width", "height")}
        self.x, self.y, self.w, self.h = info["x"], info["y"], info["width"], info["height"]
        self.seas = {}

    def at(self, x, y):
        inside = self.x <= x < self.x + self.w and self.y <= y < self.y + self.h
        return self.land[y * td_map_to_ra.TD_W + x] if inside else None

    def water(self, x, y):
        inside = 0 <= x < td_map_to_ra.TD_W and 0 <= y < td_map_to_ra.TD_W
        return inside and self.land[y * td_map_to_ra.TD_W + x] == "WATER"

    def runs_out(self, cx, cy):
        """Whether open water runs straight from (cx, cy) off the map on any side, as TF's hovercraft needs
        (VesselClass::TF_Hovercraft_Edge_Cell)."""
        left, top, right, bottom = self.x - 1, self.y - 1, self.x + self.w, self.y + self.h
        lanes = ([(cx, y) for y in range(cy + 1, bottom + 1)], [(cx, y) for y in range(top, cy)],
                 [(x, cy) for x in range(cx + 1, right + 1)], [(x, cy) for x in range(left, cx)])
        return any(all(self.water(*spot) for spot in lane) for lane in lanes)

    def entry(self, cx, cy):
        """The water cell a ship sent to (cx, cy) enters by, as RA's reinforcement scan (DisplayClass::Calculated_Cell)
        picks it, its fallback edge cell included; None when that is dry."""
        rx, ry = cx - self.x, cy - self.y
        if min(rx, self.w - rx) < min(ry, self.h - ry):
            ex = -1 if rx < self.w // 2 else self.w
            step = -1 if ex > self.x + OFFSET else 1
            for i in range(self.h):
                yy = self.y + (ry + i) % self.h
                if self.water(self.x + ex, yy) and self.water(self.x + ex + step, yy):
                    return self.x + ex + step, yy
            punt = (self.x + ex, cy)
        else:
            ey = -1 if ry < self.h // 2 else self.h
            step = -1 if ey > self.y + OFFSET else 1
            for i in range(self.w):
                xx = self.x + (rx + i) % self.w
                if self.water(xx, self.y + ey) and self.water(xx, self.y + ey + step):
                    return xx, self.y + ey + step
            punt = (cx, self.y + ey)
        return punt if self.water(*punt) else None

    def sea_from(self, start):
        """Every water cell a ship can sail to from start, moving in eight directions."""
        seen, todo = {start}, [start]
        while todo:
            x, y = todo.pop()
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (x + dx, y + dy)
                    if n not in seen and self.water(*n):
                        seen.add(n)
                        todo.append(n)
        return seen

    def landing(self, td_cell):
        """The water cell nearest td_cell with passable ground beside it where a hovercraft unloads: one with a straight
        run off the map, or one a ship can steer to when that lies DETOUR cells nearer."""
        x, y = td_cell % td_map_to_ra.TD_W, td_cell // td_map_to_ra.TD_W
        shore = [(cx, cy) for cy in range(self.y, self.y + self.h) for cx in range(self.x, self.x + self.w)
                 if self.at(cx, cy) == "WATER"
                 and any(self.at(cx + dx, cy + dy) in self.PASSABLE for dx in (-1, 0, 1) for dy in (-1, 0, 1))]
        shore.sort(key=lambda spot: math.dist(spot, (x, y)))
        straight = next((spot for spot in shore if self.runs_out(*spot)), None)
        steered = next((spot for spot in shore if self.steers_to(spot)), None)
        best = straight or steered
        if straight and steered and math.dist(straight, (x, y)) - math.dist(steered, (x, y)) > DETOUR:
            best = steered
        return best and best[1] * td_map_to_ra.TD_W + best[0]

    def steers_to(self, spot):
        """Whether a ship entering where RA sends it for `spot` can sail there."""
        way_in = self.entry(*spot)
        if way_in not in self.seas:
            self.seas[way_in] = self.sea_from(way_in) if way_in else set()
        return spot in self.seas[way_in]

    def beach(self, blocked):
        """The water cell below the shore TD lands a hovercraft at (SOURCE_BEACH, TIBERIANDAWN/DISPLAY.CPP): up from the
        south edge to the first land, on a column with room ahead. `blocked` holds the cells objects and trees are on."""
        columns = []
        for x in range(self.x, self.x + self.w):
            y = self.y + self.h
            if not self.water(x, y) or not self.water(x, y - 1):
                continue
            while y > self.y and self.water(x, y) and (x, y) not in blocked:
                y -= 1
            clear = not any((x, y - ahead) in blocked for ahead in range(3))
            if clear and self.at(x, y) in ("BEACH", "CLEAR", "ROAD"):
                columns.append((x, y))
        inner = [columns[i] for i in range(1, len(columns) - 1)
                 if columns[i - 1][0] + 1 == columns[i][0] == columns[i + 1][0] - 1]
        spots = inner or columns
        if not spots:
            return None
        x, y = spots[len(spots) - (len(spots) // 4 or 1)]
        return (y + 1) * td_map_to_ra.TD_W + x


@functools.cache
def footprints():
    """{TD building or terrain object: the (x, y) offsets it occupies}, from the game's map editor source."""
    out = {}
    for file in ("BuildingTypes.cs", "TerrainTypes.cs"):
        with open(os.path.join(td_map_to_ra.EDITOR_SRC, "TiberianDawn", file), encoding="latin-1") as f:
            types = re.findall(r'new \w+Type\(\d+, "(\w+)".*?new bool\[(\d+), (\d+)\] (.*)', f.read())
        for name, height, width, mask in types:
            solid = re.findall(r"true|false", mask)[:int(height) * int(width)]
            out[name.upper()] = [(i % int(width), i // int(width)) for i, s in enumerate(solid) if s == "true"]
    return out


def blocked_cells(secs):
    """{(x, y)} of every cell a TD object or tree occupies."""
    placed = [(int(c), value.split(",")[0]) for c, value in get_sec(secs, "TERRAIN")]
    for section in ("STRUCTURES", "UNITS", "INFANTRY"):
        placed += [(int(p[3]), p[1]) for p in (value.split(",") for _, value in get_sec(secs, section))]
    return {(c % td_map_to_ra.TD_W + dx, c // td_map_to_ra.TD_W + dy) for c, kind in placed
            for dx, dy in footprints().get(kind.strip().upper(), [(0, 0)])}


def keeps_house_in(kind):
    """False for the civilians, civilian buildings and gunboats TF_Coop_Wiped_Out leaves out for a co-op player."""
    return re.fullmatch(r"(?:V|C)\d+|CHAN|DELPHI|TDMOEBIUS|HOSP|BIO|MISS|TDARCO|TDBOAT", kind.upper()) is None


def objects(secs, known, dropped):
    """Structures, units, infantry and ships in RA's order, each line's house and type renamed, triggers cleared."""
    out = {"STRUCTURES": [], "UNITS": [], "INFANTRY": [], "SHIPS": []}
    for section in ("STRUCTURES", "UNITS", "INFANTRY"):
        for _, value in get_sec(secs, section):
            p = [s.strip() for s in value.split(",")]
            kind = OWN_TYPES.get(p[1].upper()) or type_name(p[1], known)
            if house(p[0]) is None or kind is None:
                key = p[1].upper() if kind is None else "house " + p[0]
                dropped[key] = dropped.get(key, 0) + 1
                continue
            p[0], p[1], p[3] = canonical(p[0]), kind, str(cell(p[3]))
            p[-1] = "None"
            if section == "STRUCTURES":
                p += ["1", "0"]
            out["SHIPS" if kind in VESSELS else section].append(",".join(p))
    return out


def house_data(name):
    """A seat's house as a Win or Lose action's data, which RA reads from -256 up as a house number."""
    return HOUSES[name] - 256


def canonical(name):
    return NAMES[house(name)]


def teams(secs, known, dropped, ground, landings):
    """[(name, RA team line, house index)] from TD's team types, dropping empty teams and hovercraft with no shore.
    A hovercraft team's landing water is added to landings, {RA waypoint: TD cell}."""
    td_waypoints = {int(k): int(v) for k, v in get_sec(secs, "Waypoints") if k.isdigit() and int(v) >= 0}
    out = []
    for name, value in get_sec(secs, "TeamTypes"):
        p = [s.strip() for s in value.split(",")]
        owner = house(p[0])
        count = int(p[10])
        classes, kinds = [], []
        for member in p[11:11 + count]:
            td, number = member.split(":")
            kind = OWN_TYPES.get(td.upper()) or type_name(td, known)
            if kind is None:
                dropped[td.upper()] = dropped.get(td.upper(), 0) + 1
                continue
            classes.append(f"{kind}:{number}")
            kinds.append(td.upper())
        rest = p[11 + count:]
        missions = [m.split(":") for m in rest[1:1 + int(rest[0])]]
        reinforcable, prebuilt = (int(rest[1 + int(rest[0])]) if len(rest) > 1 + int(rest[0]) else 0,
                                  int(rest[2 + int(rest[0])]) if len(rest) > 2 + int(rest[0]) else 0)
        if owner is None or not classes:
            continue
        seat = SEATS.get(p[0].lower())
        target = RA_REINF if "TRAN" in kinds or seat is None else seat
        aim = td_waypoints.get(TD_REINF if seat is None else seat)
        if "LST" in kinds and "TRAN" not in kinds and aim is None:
            aim = ground.beach(blocked_cells(secs))
        if "LST" in kinds and "TRAN" not in kinds and aim is not None:
            water = ground.landing(aim)
            if water is None:
                dropped["LST team " + name] = 1
                continue
            target = next((k for k, v in landings.items() if v == water), LANDING_FIRST + len(landings))
            landings[target] = water
        ra_missions = [f"{TM['TMISSION_MOVE']}:{waypoint(int(arg))}" for kind, arg in missions
                       if kind.strip().lower() == "move"]
        if not ra_missions:
            ra_missions = [f"{TM['TMISSION_MOVE']}:{target}"]
            if TRANSPORTS & set(kinds):
                ra_missions.append(f"{TM['TMISSION_UNLOAD']}:{target}")
        flags = (int(p[1]) and 1) | (int(p[3]) and 2) | (int(p[4]) and 4) | (prebuilt and 8) | (reinforcable and 16)
        line = [owner, flags, p[6], p[8], p[7], target, -1, len(classes), *classes, len(ra_missions), *ra_missions]
        out.append((name, ",".join(str(x) for x in line), owner))
    return out


def trig(persist, owner, control, e1, e2, a1, a2=(0, -1, -1, 0)):
    """An RA [Trigs] line: events are (event, team, data), actions (action, team, trigger, data)."""
    return ",".join(str(x) for x in (persist, owner, control, 1 if a2[0] else 0, *e1, *e2, *a1, *a2))


def unique_names(rows):
    """The (name, line) rows with each repeat of a name numbered: the game keeps only a section's first of a name."""
    out, taken = [], {name.lower() for name, _ in rows}
    seen = set()
    for name, line in rows:
        free, n = name, 2
        if name.lower() in seen:
            while free.lower() in taken:
                free, n = f"{name}_{n}", n + 1
            taken.add(free.lower())
        seen.add(name.lower())
        out.append((free, line))
    return out


def triggers(secs, team_index, enemies, seated):
    """TD's time reinforcements and special weapons, then the win rule (every enemy house empty once its last wave
    has landed) and the lose rule (either player empty, once that player's last wave has landed if it has waves)."""
    out, last, arrivals, skipped = [], 0, {}, {}
    no_event = (0, -1, 0)
    for name, value in get_sec(secs, "Triggers"):
        p = [s.strip() for s in value.split(",")]
        event, action, data, owner, team = p[0].lower(), p[1].lower(), int(p[2]), p[3], p[4]
        persist = int(p[5]) if len(p) > 5 else 0
        if event == "time" and action in SPECIALS:
            act, special, taker = SPECIALS[action]
            players_side = (owner.lower() in SEATS
                            or (owner.lower() in ("goodguy", "badguy") and house(owner) not in enemies))
            takers = [taker] if taker else list(SEATS)[:2] if players_side else []
            for i, who in enumerate(takers):
                out.append((name + "abcd"[i] if len(takers) > 1 else name,
                            trig(persist, HOUSES[who], 0, (EV["TEVENT_TIME"], -1, data), no_event,
                                 (ACT[act], -1, -1, SPC[special]))))
            if takers:
                continue
        if event != "time" or action != "reinforce." or team not in team_index or house(owner) is None:
            skipped[f"{p[0]}/{p[1]}"] = skipped.get(f"{p[0]}/{p[1]}", 0) + 1
            continue
        out.append((name, trig(persist, house(owner), 0, (EV["TEVENT_TIME"], -1, data), no_event,
                               (ACT["TACTION_REINFORCEMENTS"], team_index[team], -1, 0))))
        if house(owner) in enemies:
            last = max(last, data)
        elif owner.lower() in ("multi1", "multi2"):
            arrivals[owner.lower()] = max(arrivals.get(owner.lower(), 0), data)
    last += WAVE_MARGIN
    winners = [[ACT["TACTION_WIN"], -1, -1, house_data(h)] for h in ("multi1", "multi2")]
    if len(enemies) == 1:
        out.append(("tfwin", trig(0, HOUSES["multi1"], 1, (EV["TEVENT_TIME"], -1, last),
                                  (EV["TEVENT_ALL_DESTROYED"], -1, enemies[0]), winners[0], winners[1])))
    elif len(enemies) == 2:
        for i, enemy in enumerate(enemies):
            out.append((f"tfwin{i}", trig(0, HOUSES["multi1"], 1, (EV["TEVENT_TIME"], -1, last),
                                          (EV["TEVENT_ALL_DESTROYED"], -1, enemy),
                                          (ACT["TACTION_SET_GLOBAL"], -1, -1, GLOBAL_FIRST + i))))
        out.append(("tfwin", trig(0, HOUSES["multi1"], 1, (EV["TEVENT_GLOBAL_SET"], -1, GLOBAL_FIRST),
                                  (EV["TEVENT_GLOBAL_SET"], -1, GLOBAL_FIRST + 1), winners[0], winners[1])))
    else:
        print(f"  no win rule: {len(enemies)} enemy houses")
    losers = [[ACT["TACTION_LOSE"], -1, -1, house_data(h)] for h in ("multi1", "multi2")]
    if seated == {"multi1", "multi2"} and not arrivals:
        out.append(("tflose", trig(0, HOUSES["multi1"], 2, (EV["TEVENT_ALL_DESTROYED"], -1, HOUSES["multi1"]),
                                   (EV["TEVENT_ALL_DESTROYED"], -1, HOUSES["multi2"]), losers[0], losers[1])))
    else:
        for i, seat in enumerate(("multi1", "multi2")):
            if seat not in arrivals and seat not in seated:
                print(f"  no lose rule for {seat}: it starts with nothing and no wave brings it any")
                continue
            landed = (EV["TEVENT_TIME"], -1, arrivals[seat] + WAVE_MARGIN if seat in arrivals else 0)
            empty = (EV["TEVENT_ALL_DESTROYED"], -1, HOUSES[seat])
            out.append((f"tflose{i}", trig(0, HOUSES["multi1"], 1, landed, empty, losers[0], losers[1])))
    if skipped:
        print(f"  triggers left out: {skipped}")
    return unique_names(out)


def side_house(side):
    """The house that plays the players' side in TD's own mission."""
    return "goodguy" if side == coop_faction_types.GDI else "badguy"


def friendly_civilians(secs, title):
    """The civilian houses a TD or converted mission makes `title` friendly with."""
    allies = {k.lower(): v for k, v in get_sec(secs, title)}.get("allies", "")
    return [canonical(a) for a in allies.split(",") if a.strip().lower() in CIVILIAN_HOUSES]


def original_owners(placed, original, side):
    """The placed objects with the players' villagers, and the enemy's that the players' side is friendly with, back
    with the civilian house that has them in the original mission; one with no villagers changes nothing."""
    at, kinds = {}, {}
    friends = friendly_civilians(original, side_house(side))
    for section in ("STRUCTURES", "INFANTRY"):
        for _, value in get_sec(original, section):
            p = value.split(",")
            at[p[1].upper(), p[3]] = p[0]
            kinds.setdefault(p[1].upper(), set()).add(p[0])
    if not any(VILLAGER.fullmatch(kind) for kind in kinds):
        return placed

    def owner(p):
        if keeps_house_in(p[1]) or p[1].upper() == "TDBOAT":
            return p[0]
        kind = p[1].upper()
        first = at.get((kind, p[3])) or (min(kinds[kind]) if len(kinds.get(kind, ())) == 1 else None)
        first = first or (canonical("neutral") if VILLAGER.fullmatch(kind) else p[0])
        returned = p[0].lower() in SEATS or first in friends
        return first if returned and first.lower() in CIVILIAN_HOUSES else p[0]

    return {section: [",".join([owner(line.split(",")), *line.split(",")[1:]]) for line in lines]
            for section, lines in placed.items()}


def house_sections(secs, side, build_level, credits=None, original=None):
    """Every house's section, None for the unused seats, since the lobby counts a seat per section: TD's allies (the
    civilians' as in the original mission), edge and credits; `credits` is in hundreds, None leaving it to the lobby."""
    out = {}
    for title in HOUSES:
        if title.startswith("multi") and title not in ("multi1", "multi2"):
            out[canonical(title)] = None
            continue
        td = {k.lower(): v for k, v in get_sec(secs, title)}
        allies = ([canonical(a) for a in td.get("allies", title).split(",") if house(a) is not None]
                  or [canonical(title)])
        if title in SEATS:
            allies = [canonical(s) for s in ("multi1", "multi2")]
        ally_side = side_house(side) if title in SEATS else title
        if ally_side in ("goodguy", "badguy"):
            allies = [a for a in allies if a.lower() not in CIVILIAN_HOUSES]
            allies += friendly_civilians(original or secs, ally_side)
        elif original and title in CIVILIAN_HOUSES:
            allies = {k.lower(): v for k, v in get_sec(original, title)}.get("allies", canonical(title)).split(",")
            if canonical(side_house(side)) in allies:
                allies += [canonical(s) for s in ("multi1", "multi2")]
        lines = [("Allies", ",".join(dict.fromkeys(allies))),
                 ("Edge", td.get("edge", "North").capitalize()),
                 ("MaxBuilding", 150), ("MaxUnit", 150), ("MaxInfantry", 150), ("MaxVessel", 150)]
        if title in SEATS:
            lines.append(("TechLevel", build_level))
            if credits is not None:
                lines.append(("Credits", credits))
        else:
            lines += [("Credits", td.get("credits", 0)), ("TechLevel", 99)]
        out[canonical(title)] = lines
    return out


def pack_settings(basic):
    """(tech level, credits in hundreds or None): the lobby settings the pack's author names a mission with, as in
    "GDI 2 - $ 4400 - LVL 1", where the name gives them; the map's BuildLevel and the lobby's credits otherwise."""
    title = basic.get("name", "")
    level, money = re.search(r"\bLVL\s*(\d+)", title), re.search(r"\$\s*(\d+)", title)
    return (int(level.group(1)) if level else int(basic.get("buildlevel", 99)),
            int(money.group(1)) // 100 if money else None)


def rewrite(path, replace):
    """Replace, append or (given None) drop whole sections in the .mpr td_map_to_ra wrote, keeping its order."""
    with open(path, encoding="latin-1") as f:
        text = f.read()
    order, body, current = [], {}, None
    for line in text.splitlines():
        m = re.match(r"\[([^\]]+)\]$", line)
        if m:
            current = m.group(1)
            order.append(current)
            body[current] = []
        elif current is not None and line:
            body[current].append(line)
    for name, lines in replace.items():
        if lines is None:
            order = [n for n in order if n != name]
            continue
        if name not in body:
            order.insert(order.index("MapPack"), name)
        body[name] = [f"{k}={v}" for k, v in lines]
    out = []
    for name in order:
        out += [f"[{name}]", *body[name], ""]
    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write("\r\n".join(out) + "\r\n")


def convert_map(ini, out, name, side, author, reveal=False, original=None):
    """Writes the TF co-op triplet for the TD map `ini` at `out`, the players' Multi houses playing `side`
    (GDI or NOD) and its villagers as in `original`, the single-player mission's map; prints what was left out."""
    secs = read_ini(ini)
    basic = {k.lower(): v for k, v in get_sec(secs, "Basic")}
    td_map_to_ra.convert(ini, out, name, keep_walls=True)

    known, dropped = rules_types(), {}
    placed = objects(secs, known, dropped)
    first = read_ini(original) if original else None
    landings = {}
    team_list = teams(secs, known, dropped, Ground(ini, secs), landings)
    team_index = {n: i for i, (n, _, _) in enumerate(team_list)}
    owners = {house(line.split(",")[0]) for lines in placed.values() for line in lines}
    owners |= {owner for _, _, owner in team_list}
    enemies = sorted(h for h in owners if h is not None and h not in (HOUSES["neutral"],) and h < HOUSES["multi1"])
    seated = {seat for seat in ("multi1", "multi2")
              if any(line.lower().startswith(seat + ",") and keeps_house_in(line.split(",")[1])
                     for lines in placed.values() for line in lines)}
    if first:
        placed = original_owners(placed, first, side)
    trig_list = triggers(secs, team_index, enemies, seated)
    if reveal:
        trig_list.append(("tfshow", trig(0, HOUSES["multi1"], 0, (EV["TEVENT_TIME"], -1, 0), (0, -1, 0),
                                         (ACT["TACTION_REVEAL_ALL"], -1, -1, 0))))

    with open(os.path.splitext(out)[0] + ".json") as f:
        starts = re.search(r'"Waypoints":\[([^\]]*)\]', f.read()).group(1)
    waypoints = {int(k): cell(v) for k, v in get_sec(secs, "Waypoints") if k.isdigit() and int(v) >= 0}
    seat_cells = [waypoints[k] for k in SEATS.values() if k in waypoints]
    if TD_HOME not in waypoints and seat_cells:
        width = td_map_to_ra.RA_W
        x = sum(c % width for c in seat_cells) // len(seat_cells)
        y = sum(c // width for c in seat_cells) // len(seat_cells)
        waypoints[TD_HOME] = y * width + x
    rows = sorted([(waypoint(k), c) for k, c in waypoints.items()] + [(k, cell(v)) for k, v in landings.items()])

    blossoms = [v for _, v in read_ini(out).get("STRUCTURES", [])]
    basic_lines = [(k, v) for k, v in read_ini(out)["Basic"] if k != "Author"]
    replace = {"Basic": basic_lines + [("IsCoopMode", "yes"), ("Author", author)],
               "STRUCTURES": list(enumerate(blossoms + placed["STRUCTURES"])),
               "UNITS": list(enumerate(placed["UNITS"])),
               "SHIPS": list(enumerate(placed["SHIPS"])),
               "INFANTRY": list(enumerate(placed["INFANTRY"])),
               "TeamTypes": [(n, line) for n, line, _ in team_list],
               "Trigs": trig_list,
               "Waypoints": rows}
    replace.update(house_sections(secs, side, *pack_settings(basic), original=first))
    replace.update(skirmish_level_fixes())
    rewrite(out, replace)
    with open(out, encoding="latin-1", newline="") as f:
        text = coop_faction_types.convert(f.read(), side)[0]
    with open(out, "w", encoding="latin-1", newline="") as f:
        f.write(text)
    print(f"  {name}: {sum(len(v) for v in placed.values())} objects, {len(team_list)} teams, {len(trig_list)} "
          f"triggers, enemies {enemies}, starts {starts}")
    if dropped:
        print(f"  not in TF, left out: {dropped}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ini")
    ap.add_argument("out")
    ap.add_argument("--name")
    ap.add_argument("--side", choices=("gdi", "nod"), required=True, help="the players' side")
    ap.add_argument("--reveal", action="store_true", help="reveal the map at the start, for test runs")
    args = ap.parse_args()
    basic = {k.lower(): v for k, v in get_sec(read_ini(args.ini), "Basic")}
    name = args.name or "TD Co-op: " + basic.get("name", os.path.basename(args.ini)).split(" - ")[0]
    side = coop_faction_types.NOD if args.side == "nod" else coop_faction_types.GDI
    convert_map(args.ini, args.out, name, side, "Converted from a TD co-op map", args.reveal)


if __name__ == "__main__":
    main()
