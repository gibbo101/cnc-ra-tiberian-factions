#!/usr/bin/env python3
"""A TD single-player mission (classic .ini + .bin) as a TF solo mission.

usage: td_sp_convert.py <td.ini> <out.mpr> [--name NAME]
td_map_to_ra.py converts the ground; this adds the map's objects, houses, waypoints, base list, team types, triggers
and briefing in Red Alert's format, each trigger and team doing what it does in TD (TIBERIANDAWN/TRIGGER.CPP, TEAM.CPP).
A trigger that can never fire in TD is left out, with every link to it.
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import td_map_to_ra  # noqa: E402
from td_map_to_ra import get_sec, read_ini  # noqa: E402
import coop_faction_types  # noqa: E402
from coop_faction_types import enum  # noqa: E402
from td_coop_convert import (ACT, EV, HOUSES, LANDING_FIRST, OWN_TYPES, REPO, SPC, SPECIALS, TD_HOME,  # noqa: E402
                             TD_LEVELS, TM, VESSELS, Ground, blocked_cells, canonical, cell, house, house_data,
                             rewrite, rules, rules_types, trig, type_name, waypoint)
from coop_faction_types import STRUCTS  # noqa: E402

QUARRY = enum("defines.h", "QuarryType")
NO_EVENT = (0, -1, 0)
NO_ACTION = (0, -1, -1, 0)
SEMI = 1
TD_WAYPOINTS = 28
# TD reads waypoints 0-27 only; the editors these missions were made with mark the player's start view as 28.
START_MARK = 28
# TD checks no house for being destroyed in a mission's first 30 seconds (EndCountDown); in tenths of a minute.
SAFE_START = 5
MOVIE_KEYS = ("Intro", "Brief", "Win", "Lose", "Action")
NO_MOVIE = ("X", "", "<NONE>", "BODYBAGS")  # the Remastered game has no BODYBAGS
# TD attack missions time out after their argument and RA's never do; each keeps only its quarry.
ATTACKS = {"attack units": "QUARRY_ANYTHING", "attack base": "QUARRY_BUILDINGS", "rampage": "QUARRY_ANYTHING"}
HOUSE_EVENTS = {"all destr.": "TEVENT_ALL_DESTROYED", "units destr.": "TEVENT_UNITS_DESTROYED",
                "bldgs destr.": "TEVENT_BUILDINGS_DESTROYED"}
HOUSE_SEEN = "house discov."
OBJECT_EVENTS = {"destroyed": "TEVENT_DESTROYED", "discovered": "TEVENT_DISCOVERED", "attacked": "TEVENT_ATTACKED"}
COUNT_EVENTS = {"# units dstr.": "TEVENT_NUNITS_DESTROYED", "# bldgs dstr.": "TEVENT_NBUILDINGS_DESTROYED"}
DESTROY_TRIGGER = re.compile(r"dstry trig '(\w+)'")
# TD's StructType order (TIBERIANDAWN/DEFINES.H) by INI name, which a Built It trigger's data indexes.
TD_STRUCTS = ("WEAP", "GTWR", "ATWR", "OBLI", "HQ", "GUN", "FACT", "PROC", "SILO", "HPAD", "SAM", "AFLD", "NUKE",
              "NUK2", "HOSP", "PYLE", "ARCO", "FIX", "BIO", "HAND", "TMPL", "EYE", "MISS")
# With Allow Win on the player's house, a Win sets WIN_PENDING (TD's IsToWin) and each Allow Win its own global;
# one rule trigger wins once all are set, as TD's Blockage holds the win until every Allow Win has gone off.
WIN_PENDING = 26
ALLOW_WIN_GLOBALS = (27, 25, 24, 23, 22, 21, 20, 19, 18)
MULTI_AND, MULTI_LINKED = 1, 3
HOUSES_BY_INDEX = {index: name for name, index in HOUSES.items()}
# A tech level no mission reaches. Not -1, which bars the computer houses too.
NEVER = 99
# TD's single-player rules by the player's side over TD_LEVELS (HouseClass::Can_Build, TIBERIANDAWN/HOUSE.CPP). The
# APC needs none for Nod: like TD, its Owner= leaves it to a captured GDI factory.
SIDE_LEVELS = {"goodguy": {"TDE3": 7, "SBAG": 8, "TDTMPL": NEVER, "TDOBLI": NEVER},
               "badguy": {"TDNUK2": 12, "TDHPAD": NEVER, "TDEYE": NEVER, "TDMLRS": NEVER}}
# TD plays a map with no BuildLevel at this level.
TD_DEFAULT_LEVEL = 98
# The free specials TF gives a Communications Center, Airstrip or Hand of Nod by tech level, which TD has none of.
SPECIAL_LEVELS = ("GPSTechLevel", "ParaTech", "SpyPlaneTech")


class Trigger:
    def __init__(self, name, value):
        p = [s.strip() for s in value.split(",")] + [""] * 6
        self.name, self.event, self.action = name, p[0].lower(), p[1].lower()
        self.data, self.house, self.team = int(p[2] or 0), house(p[3]), p[4]
        self.persist = int(p[5] or 0)


def links(secs):
    """{trigger name, lowered: [(section, owner house)]} for every object, terrain object and cell naming a trigger."""
    out = {}
    for _, value in get_sec(secs, "TERRAIN"):
        out.setdefault(value.split(",")[-1].strip().lower(), []).append(("TERRAIN", None))
    for section, owner_field in (("STRUCTURES", 0), ("UNITS", 0), ("INFANTRY", 0)):
        for _, value in get_sec(secs, section):
            p = [s.strip() for s in value.split(",")]
            out.setdefault(p[-1].lower(), []).append((section, house(p[owner_field])))
    for _, name in get_sec(secs, "CellTriggers"):
        out.setdefault(name.strip().lower(), []).append(("CellTriggers", None))
    return out


def built_struct(td_struct, known):
    """TF's StructType number for TD's StructType number td_struct, or None for a building TF lacks."""
    kind = type_name(TD_STRUCTS[td_struct], known) if 0 <= td_struct < len(TD_STRUCTS) else None
    return STRUCTS.get("STRUCT_" + kind) if kind else None


def never_fires(t, teams, kept, attached, known):
    """Why TD can never spring or carry out t, or None. TD adds every trigger naming a house to that house's list and
    counts it as one more attachment, so a semi-persistent object trigger with a house never runs out of attachments."""
    if t.house is not None and t.persist == SEMI and t.event in OBJECT_EVENTS:
        return "semi-persistent with a house"
    if t.house is None and (t.event in ("time", "player enters", "civ. evac.", "built it", HOUSE_SEEN)
                            or t.event in HOUSE_EVENTS or t.event in COUNT_EVENTS):
        return f"{t.event} with no house"
    if t.event == "any" and t.action != "cap=win/des=lose":
        return "Any with an action other than Cap=Win/Des=Lose, which RA would fire at once"
    attacked_house = t.event == "attacked" and t.house is not None
    if (t.event in OBJECT_EVENTS or t.event == "any") and t.name.lower() not in attached and not attacked_house:
        return "no object carries it"
    if t.event == "built it" and built_struct(t.data, known) is None:
        return f"builds TD structure {t.data}, which TF has no type for"
    if t.action in ("reinforce.", "create team", "dstry teams") and t.team.lower() not in teams:
        return f"team {t.team!r} does not exist"
    destroyed = DESTROY_TRIGGER.fullmatch(t.action)
    if destroyed and destroyed.group(1) not in kept:
        return f"trigger {destroyed.group(1).upper()} is not kept"
    if t.action == "allow win" and t.house is None:
        return "Allow Win with no house holds back no win"
    return None


def hovercraft_landing(secs, ground, landings):
    """The RA waypoint of the water a hovercraft team unloads at, by TD's own beach. None when the map has no such
    shore. New ones are added to landings, {RA waypoint: TD cell}."""
    aim = ground.beach(blocked_cells(secs))
    water = None if aim is None else ground.landing(aim)
    if water is None:
        return None
    target = next((k for k, v in landings.items() if v == water), LANDING_FIRST + len(landings))
    landings[target] = water
    return target


def team_types(secs, known, dropped, ground, landings):
    """[(name, RA team line)] from TD's team types, every mission kept that RA can do. A hovercraft team lands before
    its missions, as TD's does, its landing water added to landings, and leaves by itself, so it is sent to no cell."""
    out, timed = [], set()
    for name, value in get_sec(secs, "TeamTypes"):
        p = [s.strip() for s in value.split(",")]
        owner, count = house(p[0]), int(p[10])
        classes = []
        for member in p[11:11 + count]:
            td, number = member.split(":")
            kind = OWN_TYPES.get(td.upper()) or type_name(td, known)
            if kind is None:
                dropped[td.upper()] = dropped.get(td.upper(), 0) + 1
            else:
                classes.append(f"{kind}:{number}")
        rest = p[11 + count:]
        missions, origin, orders = [], -1, rest[1:1 + int(rest[0])]
        if any(c.startswith("TDLST:") for c in classes):
            origin = hovercraft_landing(secs, ground, landings)
            if origin is None:
                dropped[f"LST team {name}, which TD never lands either"] = 1
                continue
            missions = [f"{TM['TMISSION_MOVE']}:{origin}", f"{TM['TMISSION_UNLOAD']}:{origin}"]
        for mission in orders:
            kind, arg = (s.strip() for s in mission.split(":"))
            kind, arg = kind.lower(), int(arg)
            if kind in ("move", "unload") and arg < 0:
                missions.append(f"{TM['TMISSION_GUARD']}:1")
            elif kind in ("move", "unload"):
                missions.append(f"{TM['TMISSION_' + kind.upper()]}:{waypoint(arg)}")
            elif kind == "attack civil.":
                missions.append(f"{TM['TMISSION_ATTACK']}:{QUARRY['QUARRY_TD_CIVILIANS']}")
                timed.add(kind)
            elif kind in ATTACKS:
                missions.append(f"{TM['TMISSION_ATTACK']}:{QUARRY[ATTACKS[kind]]}")
                timed.add(kind)
            elif kind == "move to cell":
                if origin == -1:
                    missions.append(f"{TM['TMISSION_MOVECELL']}:{cell(arg)}")
            elif kind == "defend base":
                missions.append(f"{TM['TMISSION_GUARD']}:{arg}")
            elif kind in ("guard", "loop"):
                missions.append(f"{TM['TMISSION_' + kind.upper()]}:{arg}")
            else:
                dropped[f"team mission {kind}"] = dropped.get(f"team mission {kind}", 0) + 1
        tail = [int(x) for x in rest[1 + int(rest[0]):] if x.lstrip("-").isdigit()] + [0, 0]
        reinforcable, prebuilt = tail[0], tail[1]
        if owner is None or not classes:
            dropped[f"empty team {name}"] = 1
            continue
        flags = (int(p[1]) and 1) | (int(p[3]) and 2) | (int(p[4]) and 4) | (prebuilt and 8) | (reinforcable and 16)
        line = [owner, flags, p[6], p[8], p[7], origin, -1, len(classes), *classes, len(missions), *missions]
        out.append((name, ",".join(str(x) for x in line)))
    if timed:
        print(f"  attack missions whose TD timeout RA cannot keep: {sorted(timed)}")
    return out


def translate(t, team_index, trig_index, player, enemies, attached, known, allow_globals):
    """t as an RA trigger line, or None: TD's rules for who an action reaches, spelled out for RA."""
    owner = t.house if t.house is not None else player
    if t.action == "cap=win/des=lose":
        if t.event != "any":
            return None
        win, lose = ((ACT["TACTION_" + a], -1, -1, house_data(HOUSES_BY_INDEX[player])) for a in ("WIN", "LOSE"))
        win = (ACT["TACTION_SET_GLOBAL"], -1, -1, WIN_PENDING) if allow_globals else win
        return trig(t.persist, owner, MULTI_LINKED, (EV["TEVENT_PLAYER_ENTERED"], -1, player),
                    (EV["TEVENT_DESTROYED"], -1, 0), win, lose)
    if t.event == "time":
        event, spring = (EV["TEVENT_TIME"], -1, t.data), "house"
    elif t.event in HOUSE_EVENTS:
        event, spring = (EV[HOUSE_EVENTS[t.event]], -1, t.house), "house"
    elif t.event == HOUSE_SEEN:
        event, spring = (EV["TEVENT_HOUSE_DISCOVERED"], -1, t.house), "house"
    elif t.event in OBJECT_EVENTS:
        event, spring = (EV[OBJECT_EVENTS[t.event]], -1, 0), "object"
    elif t.event == "player enters":
        cells = any(section == "CellTriggers" for section, _ in attached)
        event, spring = (EV["TEVENT_PLAYER_ENTERED"], -1, owner), "cell" if cells else "object"
    elif t.event in COUNT_EVENTS:
        event, spring = (EV[COUNT_EVENTS[t.event]], -1, t.data), "house"
    elif t.event == "civ. evac.":
        event, spring = (EV["TEVENT_EVAC_CIVILIAN"], -1, 0), "house"
    elif t.event == "built it":
        event, spring = (EV["TEVENT_BUILD"], -1, built_struct(t.data, known)), "house"
    else:
        return None

    def to(houses, action):
        return [(ACT[action], -1, -1, house_data(HOUSES_BY_INDEX[h])) for h in houses]

    if t.action == "win" and allow_globals:
        actions = [(ACT["TACTION_SET_GLOBAL"], -1, -1, WIN_PENDING)]
    elif t.action in ("win", "lose"):
        actions = to([player], "TACTION_" + t.action.upper())
    elif t.action == "reinforce.":
        actions = [(ACT["TACTION_REINFORCEMENTS"], team_index[t.team.lower()], -1, 0)]
    elif t.action == "create team":
        actions = [(ACT["TACTION_CREATE_TEAM"], team_index[t.team.lower()], -1, 0)]
    elif t.action == "production" and t.house is not None:
        actions = to([opponent(player) if spring == "cell" else t.house], "TACTION_BEGIN_PRODUCTION")
    elif t.action == "autocreate":
        alerted = ({h for _, h in attached if h is not None} if spring == "object"
                   else set(enemies) if spring == "cell" else {owner})
        actions = to(sorted(alerted), "TACTION_AUTOCREATE")
    elif t.action == "all to hunt":
        actions = to(enemies, "TACTION_ALL_HUNT")
    elif t.action == "airstrike":
        owner = owner if spring == "cell" else player
        actions = [(ACT["TACTION_FULL_SPECIAL"], -1, -1, SPC["SPC_TD_AIR_STRIKE"])]
    elif t.action in ("nuclear missile", "ion cannon"):
        act, special, taker = SPECIALS[t.action]
        owner = HOUSES[taker]
        actions = [(ACT[act], -1, -1, SPC[special])]
    elif DESTROY_TRIGGER.fullmatch(t.action):
        actions = [(ACT["TACTION_DESTROY_TRIGGER"], -1, trig_index[DESTROY_TRIGGER.fullmatch(t.action).group(1)], 0)]
    elif t.action == "dstry teams":
        actions = [(ACT["TACTION_DESTROY_TEAM"], team_index[t.team.lower()], -1, 0)]
    elif t.action == "allow win":
        global_ = allow_globals.get(t.name.lower())
        actions = [(ACT["TACTION_SET_GLOBAL"], -1, -1, global_)] if global_ is not None else [NO_ACTION]
    elif t.action in ("dz", "dz at 'z'"):
        actions = [(ACT["TACTION_DZ"], -1, -1, 25)]
    else:
        return None
    control, second = (MULTI_AND, (EV["TEVENT_TIME"], -1, SAFE_START)) if t.event in HOUSE_EVENTS else (0, NO_EVENT)
    if len(actions) > 2:
        print(f"  {t.name}: {len(actions)} actions, only the first two kept")
    return trig(t.persist, owner, control, event, second, actions[0], actions[1] if len(actions) > 1 else NO_ACTION)


def win_rules(allow_globals, player):
    """[(name, RA trigger line)]: the triggers that win once a Win is pending and every Allow Win has gone off."""
    globals_ = sorted(allow_globals.values(), reverse=True)
    if not globals_:
        return []
    spare = [g for g in ALLOW_WIN_GLOBALS if g not in globals_]
    rules, done = [], globals_[0]
    for i, g in enumerate(globals_[1:]):
        both = spare.pop(0)
        rules.append((f"tfallow{i}", trig(0, player, MULTI_AND, (EV["TEVENT_GLOBAL_SET"], -1, done),
                                          (EV["TEVENT_GLOBAL_SET"], -1, g), (ACT["TACTION_SET_GLOBAL"], -1, -1, both))))
        done = both
    win = (ACT["TACTION_WIN"], -1, -1, house_data(HOUSES_BY_INDEX[player]))
    rules.append(("tfwin", trig(0, player, MULTI_AND, (EV["TEVENT_GLOBAL_SET"], -1, WIN_PENDING),
                                (EV["TEVENT_GLOBAL_SET"], -1, done), win)))
    return rules


def placed_objects(secs, known, kept, dropped):
    """Structures, units, infantry and ships in RA's order, each line's house and type renamed, a trigger kept
    only when it is converted."""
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
            p[-1] = p[-1] if p[-1].lower() in kept else "None"
            if section == "STRUCTURES":
                p += ["1", "0"]
            out["SHIPS" if kind in VESSELS else section].append(",".join(p))
    return out


def opponent(player):
    """The house TD's own code takes for the player's enemy."""
    return HOUSES["badguy" if player == HOUSES["goodguy"] else "goodguy"]


def base_list(secs, player, known):
    """TD's rebuild list, which belongs to the house that is not the player (TIBERIANDAWN/BASE.CPP), with each
    building's coordinate as its top-left cell."""
    count = int(dict((k.lower(), v) for k, v in get_sec(secs, "Base")).get("count", 0))
    entries = dict(get_sec(secs, "Base"))
    lines = [("Player", canonical(HOUSES_BY_INDEX[opponent(player)])), ("Count", 0)]
    for i in range(count):
        kind, coord = entries[f"{i:03d}"].split(",")
        kind, coord = type_name(kind, known), int(coord)
        if kind is None:
            continue
        td_cell = (coord >> 24 & 0xFF) * td_map_to_ra.TD_W + (coord >> 8 & 0xFF)
        lines.append((f"{len(lines) - 2:03d}", f"{kind},{cell(td_cell)}"))
    lines[1] = ("Count", len(lines) - 2)
    return lines


def tech_levels(player, build_level):
    """{type: [(key, value)]} giving the player what TD's single-player rules let it build at build_level. Every type a
    TD house could own that TD's campaigns lack is out of reach; TS types need a TS yard, which no mission has."""
    side = HOUSES_BY_INDEX[player]
    levels = {kind: scenario for kind, (_, scenario) in TD_LEVELS.items()}
    levels.update(SIDE_LEVELS.get(side, {}))
    for kind, keys in rules().items():
        owners = {o.strip().lower() for o in keys.get("owner", "").split(",")}
        if kind not in levels and not kind.startswith("TS") and owners & {"goodguy", "badguy"} \
                and 0 <= int(keys.get("techlevel", -1)) < NEVER:
            levels[kind] = NEVER
    out = {kind: [("TechLevel", level)] for kind, level in levels.items()}
    if side == "badguy" and build_level == 11:
        out["TDSTNK"] = [("TechLevel", 11), ("Prerequisite", "MISS")]
    # Red Alert resets Incoming when a mission has a General section without it.
    out["General"] = [("Incoming", rules()["GENERAL"]["incoming"]), *((key, NEVER) for key in SPECIAL_LEVELS)]
    return out


def house_sections(secs, player, build_level):
    """Every RA house: TD's allies, edge, credits and limits where TD has the house. TD's BuildLevel is every house's
    tech level; GDI's second mission still builds as its first. Multi houses get none."""
    out = {}
    for title in HOUSES:
        if title.startswith("multi"):
            out[canonical(title)] = None
            continue
        td = {k.lower(): v for k, v in get_sec(secs, title)}
        allies = ([canonical(a) for a in td.get("allies", title).split(",") if house(a) is not None]
                  or [canonical(title)])
        max_unit = td.get("maxunit", 150)
        level = 1 if build_level == 2 and title == "goodguy" == HOUSES_BY_INDEX[player] else build_level
        out[canonical(title)] = [("Allies", ",".join(dict.fromkeys(allies))),
                                 ("Edge", td.get("edge", "North").capitalize()),
                                 ("Credits", td.get("credits", 0)),
                                 ("MaxBuilding", td.get("maxbuilding", 150)), ("MaxUnit", max_unit),
                                 ("MaxInfantry", max_unit), ("MaxVessel", 150), ("TechLevel", level)]
    return out


def game_fixes(mission, secs):
    """Edits secs as TD's own code edits these missions (TIBERIANDAWN/INI.CPP, INFANTRY.CPP, BUILDING.CPP). TD's Chan
    appears as the Technology Center falls; here he waits beside it, and both must fall for the win."""
    structures, trigs = get_sec(secs, "STRUCTURES"), get_sec(secs, "Triggers")

    def attach(kind, trigger):
        i = next(i for i, (_, v) in enumerate(structures) if re.fullmatch(rf"GoodGuy,{kind},.*,None", v, re.I))
        structures[i] = (structures[i][0], structures[i][1].rsplit(",", 1)[0] + "," + trigger)

    if mission == "scg08eb":
        infantry = get_sec(secs, "INFANTRY")
        infantry[:] = [(k, re.sub(r"^(\w+),C7,", r"\1,C5,", v)) for k, v in infantry]
    elif mission == "scb09ea":
        attach("HQ", "dely")
    elif mission == "scb10ea":
        attach("MISS", "miss")
        trigs.append(("miss", "Destroyed,Allow Win,0,BadGuy,None,0"))
    elif mission == "scb13eb":
        entered = ("276", "340", "404", "468")
        cells = get_sec(secs, "CellTriggers")
        cells[:] = [(c, "prod" if c in entered else name) for c, name in cells]
        trigs[:] = [(k, re.sub(r"\d$", "2", v) if k.lower() == "xxxx" else v) for k, v in trigs]
        trigs.append(("prod", "Player Enters,Production,0,BadGuy,None,0"))
    elif mission == "scb13ec":
        attach("HQ", "delx")


def movies(stem, basic):
    """A TD mission's movies as Basic lines, named in the launcher's TD folder. The last missions name none in their own
    files: TD's code picks their endings (On_Game_Over, TIBERIANDAWN/DLLInterface.cpp)."""
    named = {k: basic.get(k.lower(), "x") for k in MOVIE_KEYS}
    lines = {k: "<none>" if v.upper() in NO_MOVIE else f"TD/{v.upper()}" for k, v in named.items()}
    if stem.startswith("scg15"):
        lines["Win"] = "TD/GDIFINA"
    if stem.startswith(("scg15", "scb13")):
        lines["EndOfGame"] = "yes"
    return lines


def convert_map(ini, out, name, author="Converted from a TD mission"):
    """Writes the TF solo triplet for the TD mission `ini` at `out` and prints what was converted and left out."""
    secs = read_ini(ini)
    game_fixes(os.path.splitext(os.path.basename(ini))[0].lower(), secs)
    basic = {k.lower(): v for k, v in get_sec(secs, "Basic")}
    player = house(basic.get("player", "GoodGuy"))
    td_map_to_ra.convert(ini, out, name, keep_walls=True)

    known, dropped, landings = rules_types(), {}, {}
    team_list = team_types(secs, known, dropped, Ground(ini, secs), landings)
    teams = {n.lower() for n, _ in team_list}
    attached = links(secs)
    td_trigs = [Trigger(n, v) for n, v in get_sec(secs, "Triggers")]
    kept, left_out = {t.name.lower() for t in td_trigs}, {}
    while True:
        dead = {t.name.lower(): why for t in td_trigs if t.name.lower() in kept
                for why in [never_fires(t, teams, kept, attached, known)] if why}
        if not dead:
            break
        kept -= set(dead)
        left_out.update(dead)

    placed = placed_objects(secs, known, kept, dropped)
    owners = {house(line.split(",")[0]) for lines in placed.values() for line in lines}
    owners |= {int(line.split(",")[0]) for _, line in team_list}
    enemies = sorted(h for h in owners if h not in (None, player, HOUSES["neutral"], HOUSES["special"]))
    order = [t for t in td_trigs if t.name.lower() in kept]
    trig_index = {t.name.lower(): i for i, t in enumerate(order)}
    team_index = {n.lower(): i for i, (n, _) in enumerate(team_list)}
    trig_list = []
    allowers = [t.name.lower() for t in order if t.action == "allow win" and t.house == player]
    if len(allowers) > (len(ALLOW_WIN_GLOBALS) + 1) // 2:
        raise SystemExit(f"{len(allowers)} Allow Win triggers, more than the spare globals can chain")
    allow_globals = dict(zip(allowers, ALLOW_WIN_GLOBALS))
    for t in order:
        line = translate(t, team_index, trig_index, player, enemies, attached.get(t.name.lower(), []), known,
                         allow_globals)
        if line is None:
            raise SystemExit(f"{t.name}: no translation for {t.event} -> {t.action}")
        trig_list.append((t.name, line))
    trig_list += win_rules(allow_globals, player)

    td_waypoints = {int(k): int(v) for k, v in get_sec(secs, "Waypoints") if k.isdigit() and int(v) >= 0}
    if TD_HOME not in td_waypoints and START_MARK in td_waypoints:
        td_waypoints[TD_HOME] = td_waypoints[START_MARK]
    waypoints = [(waypoint(k), cell(v)) for k, v in td_waypoints.items() if k < TD_WAYPOINTS]
    waypoints += [(k, cell(v)) for k, v in landings.items()]
    cell_trigs = [(cell(c), n.strip()) for c, n in get_sec(secs, "CellTriggers") if n.strip().lower() in kept]
    briefing = get_sec(secs, "Briefing")

    blossoms = [v for _, v in read_ini(out).get("STRUCTURES", [])]
    basic_lines, played = [], movies(os.path.splitext(os.path.basename(ini))[0].lower(), basic)
    for k, v in read_ini(out)["Basic"]:
        if k == "Player":
            v = canonical(HOUSES_BY_INDEX[player])
        elif k == "SoloMission":
            v = "True"
        elif k == "Author":
            v = author
        elif k in played:
            v = played.pop(k)
        basic_lines.append((k, v))
    basic_lines += played.items()
    replace = {"Basic": basic_lines,
               "STRUCTURES": list(enumerate(blossoms + placed["STRUCTURES"])),
               "UNITS": list(enumerate(placed["UNITS"])),
               "SHIPS": list(enumerate(placed["SHIPS"])),
               "INFANTRY": list(enumerate(placed["INFANTRY"])),
               "TeamTypes": team_list,
               "Trigs": trig_list,
               "CellTriggers": cell_trigs,
               "Base": base_list(secs, player, known),
               "Waypoints": sorted(waypoints)}
    if briefing:
        replace["Briefing"] = briefing
    build_level = int(basic.get("buildlevel", TD_DEFAULT_LEVEL))
    replace.update(house_sections(secs, player, build_level))
    replace.update(tech_levels(player, build_level))
    capture = {t.name.lower() for t in order if t.action == "cap=win/des=lose"}
    for line in placed["STRUCTURES"]:
        p = line.split(",")
        if p[5].lower() in capture:
            replace[p[1]] = list({**dict(replace.get(p[1], [])), "Capturable": "true"}.items())
    rewrite(out, replace)
    with open(out, encoding="latin-1", newline="") as f:
        side = coop_faction_types.NOD if basic.get("player", "").strip().lower() == "badguy" else coop_faction_types.GDI
        text = coop_faction_types.convert(f.read(), side)[0]
    with open(out, "w", encoding="latin-1", newline="") as f:
        f.write(text)
    print(f"  {name}: {sum(len(v) for v in placed.values())} objects, {len(team_list)} teams, {len(trig_list)} "
          f"triggers, {len(cell_trigs)} trigger cells, enemies {[HOUSES_BY_INDEX[h] for h in enemies]}")
    for trigger, why in left_out.items():
        print(f"  left out: {trigger} ({why})")
    if dropped:
        print(f"  not in TF, left out: {dropped}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ini")
    ap.add_argument("out")
    ap.add_argument("--name")
    args = ap.parse_args()
    basic = {k.lower(): v for k, v in get_sec(read_ini(args.ini), "Basic")}
    convert_map(args.ini, args.out, args.name or basic.get("name", os.path.basename(args.ini)))


if __name__ == "__main__":
    main()
