#!/usr/bin/env python3
"""The bundled single-player campaigns on the CAMPAIGNS page (docs/campaigns-page.md): Red Dust's Allied and Soviet
missions, Tiberian Dust's GDI missions, and Tiberian Dawn's own campaigns and bonus missions from the game's files.

usage: dust_campaigns.py [--red-dust DIR] [--tiberian-dust DIR]
Writes into the mod, from Red Dust v1.1's .mpr files and Tiberian Dust 0.2.1's TD missions (bundled by permission):
  - CCDATA/DUST<n>.INI: each Red Dust mission with TF's house fit (coop_faction_types.py), Allies n as 100+n,
    Soviets 200+n; CCDATA/TFDU<n>.INI: each Tiberian Dust mission converted (td_sp_convert.py), GDI n as 300+n;
  - Data/XML/INSTANCES.XML: the missions' instances, between the TF_DUST_MISSIONS markers;
  - Data/XML/CAMPAIGNS/TF_DUST*.XML and the two campaign manifests: each campaign and its stages, one mission each;
  - Data/XML/CAMPAIGNS/RA_AFTERMATH.XML: Tiberian Dust's missions in the stock campaign that orders the GDI tab;
  - Data/ModText.csv: the missions' names and briefings.
  - CCDATA/TFTG<n>.INI and TFTN<n>.INI: TD's GDI and Nod missions converted (td_sp_convert.py) in campaign order from
    401 and 501, with TD's stock names, briefings and map-select screens; GDI mission n is <Mission> 400+n, Nod's 500+n;
  - CCDATA/TFTX<n>.INI: TD's Covert Ops, Special Ops and Funpark missions, each its own <Mission> number n;
The mission carrier plays instance TF_<map> from <map>.INI. Tiberian Dust's files are named TF* so GoodGuy plays GDI.
"""
import argparse
import functools
import os
import re
import sys
import tempfile
import xml.dom.minidom

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import steam_library  # noqa: E402
from coop_faction_types import ALLIES, SOVIET, convert, ini_sections  # noqa: E402
from coop_official_maps import (CLIMATES, INSTANCES_ANCHOR, WORKSPACE, briefing_text,  # noqa: E402
                                remove_unlisted_maps, splice_file)
from meg_extract import read_member  # noqa: E402
from mix_tools import read_mix, ww_crc  # noqa: E402
from td_map_to_ra import get_sec, read_ini  # noqa: E402
from td_sp_convert import convert_map  # noqa: E402
from ts_official_maps import csv_row, splice_text  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA")
CONFIG_MEG = str(steam_library.path("common/CnCRemastered/Data/CONFIG.MEG"))
SOURCES = os.path.join(WORKSPACE, "reference/sp-campaigns")
TEXT_BEGIN, TEXT_END = "// TF_DUST_MISSIONS BEGIN", "// TF_DUST_MISSIONS END"
BEGIN, END = "\t<!-- TF_DUST_MISSIONS BEGIN -->\n", "\t<!-- TF_DUST_MISSIONS END -->\n"

# (campaign, pack, file-stem prefix, missions, first mission number, mod file prefix, instance base, house, faction).
# The Allied house is England, as the stock Allied missions' is (campaigns_instances.py).
CAMPAIGNS = [("TF_RADUST_ALLIES_CAMPAIGN", "red", "RDA", 14, 101, "DUST", "Mobius_Allied_Campaign_Base", "England",
              "Faction6"),
             ("TF_RADUST_USSR_CAMPAIGN", "red", "RDS", 14, 201, "DUST", "Mobius_USSR_Campaign_Base", "USSR",
              "Faction5"),
             ("TF_TDDUST_GDI_CAMPAIGN", "tiberian", "TDGDI", 5, 301, "TFDU", "Mobius_Aftermath_Allied_Map_Base", "GDI",
              "Faction4")]
CREDITS = {"red": "Red Dust mission by TaxOwlbear.", "tiberian": "Tiberian Dust mission by TaxOwlbear."}
SIDES = {"RDA": ALLIES, "RDS": SOVIET}
# Red Dust lines TF corrects, {mission: (its line, TF's)}: a misspelled theme, and a Lose rule on losing an object
# where no object carries it, given the house's defeat as its sister missions have.
RED_DUST_FIXES = {"RDA02": ("Theme=VERTOR1A", "Theme=VECTOR1A"),
                  "RDS04": ("Lose=0,2,0,0,7,-1,0,0,-1,0,2,-1,-1,-254,0,-1,-1,-1",
                            "Lose=0,2,0,0,11,-1,2,0,-1,0,2,-1,-1,-254,0,-1,-1,-1")}
LAST_MISSIONS = {f"{prefix}{count:02d}" for _, _, prefix, count, *_ in CAMPAIGNS}
# An expansion tab orders its missions by their place in the tab's stock campaign and drops any it lacks.
TAB_CAMPAIGNS = {"Mobius_Aftermath_Allied_Map_Base": ("RA_AFTERMATH.XML", "RA_Aftermath_Allied_CAMPAIGN"),
                 "Mobius_Aftermath_USSR_Map_Base": ("RA_AFTERMATH.XML", "RA_Aftermath_USSR_CAMPAIGN")}
# A campaign's next mission takes its faction entry, and Faction4 is the lobby's Nod (factions_build.py).
TAB_FACTIONS = {"RA_Aftermath_Allied_CAMPAIGN": ("Faction4", "Faction6")}
MANIFESTS = {"PROGRESSIVECAMPAIGNFILES.XML": ["Campaigns/TF_Dust.xml", "Campaigns/TF_DustMaps.xml",
                                              "Campaigns/TF_TD.xml", "Campaigns/TF_TDMaps.xml"],
             "PROGRESSIVECAMPAIGNMISSIONFILES.XML": ["Campaigns/TF_Dust_Missions.xml", "Campaigns/TF_TD_Missions.xml"]}
TD_DATA = str(steam_library.path("common/CnCRemastered/Data/CNCDATA/TIBERIAN_DAWN"))
TD_MIXES = ("CD1/GENERAL.MIX", "CD1/SC-001.MIX")
CONSOLE_FOLDERS = {"PSX": "CONSOLE_1", "N64": "CONSOLE_2"}
BONUS = "TFTX"
# (campaign, stock campaign file, stock campaign, stock map screen or None, mod file prefix, first number, side, all
# unlocked from the start). The bonus sets' numbers are BONUS_SETS' in redalert/tf_campaigns.cpp.
TD_CAMPAIGNS = [("TF_TD_GDI_CAMPAIGN", "GDI", "GDI_CAMPAIGN", "GDI", "TFTG", 401, "GDI", False),
                ("TF_TD_GDI_COVERT_CAMPAIGN", "GDI", "COVERT_OPS_GDI_CAMPAIGN", None, BONUS, 421, "GDI", True),
                ("TF_TD_GDI_PSX_CAMPAIGN", "CONSOLE", "PSX_GDI_CAMPAIGN", "PSX_GDI_CAMPAIGN", BONUS, 441, "GDI", True),
                ("TF_TD_GDI_N64_CAMPAIGN", "CONSOLE", "N64_GDI_CAMPAIGN", None, BONUS, 444, "GDI", True),
                ("TF_TD_GDI_SECRET_CAMPAIGN", "CONSOLE", "PSX_SECRET_MISSION_CAMPAIGN", None, BONUS, 446, "GDI", True),
                ("TF_TD_FUNPARK_CAMPAIGN", "FUNPARK", "Funpark_CAMPAIGN", "Funpark_CAMPAIGN", BONUS, 461, "GDI", False),
                ("TF_TD_NOD_CAMPAIGN", "NOD", "NOD_CAMPAIGN", "NOD", "TFTN", 501, "NOD", False),
                ("TF_TD_NOD_COVERT_CAMPAIGN", "NOD", "COVERT_OPS_NOD_CAMPAIGN", None, BONUS, 521, "NOD", True),
                ("TF_TD_NOD_PSX_CAMPAIGN", "CONSOLE", "PSX_NOD_CAMPAIGN", "PSX_NOD_CAMPAIGN", BONUS, 541, "NOD", True),
                ("TF_TD_NOD_N64_CAMPAIGN", "CONSOLE", "N64_NOD_CAMPAIGN", None, BONUS, 543, "NOD", True)]
# {side: (instance base, faction)}
TD_SIDES = {"GDI": ("Mobius_Aftermath_Allied_Map_Base", "Faction4"),
            "NOD": ("Mobius_Aftermath_USSR_Map_Base", "Faction5")}
SCENARIO_LETTERS = {"GDI": "g", "NOD": "b", "Jurassic": "j"}
# The N64's first Nod mission is numbered 81 apart from Covert Ops' 21, whose file name it shares.
N64_NOD_FIRST = {81: 21}
TD_INSTANCE_FIELDS = ("LocationNameTextID", "MissionBriefingTextID", "MissionSelectMapTexture")
MOVIE_FIELDS = ("IntroMovieName", "BriefMovieName", "ActionMovieName", "WinMovieName")


def read_mission(text):
    """The mission's name, theatre and [Briefing] lines as one paragraph."""
    ini = ini_sections(text)
    return dict(ini.get("Basic", [])).get("Name", ""), dict(ini.get("Map", []))["Theater"].upper(), briefing_text(ini)


def red_dust(source_dir, stem):
    """A Red Dust mission's text with TF's house fit and corrections, ending the game only on its side's last."""
    with open(os.path.join(source_dir, stem + ".mpr"), encoding="latin-1", newline="") as f:
        text = convert(f.read(), SIDES[stem[:3]])[0]
    old, new = RED_DUST_FIXES.get(stem, ("", ""))
    if old and f"\n{old}\r\n" not in text:
        raise SystemExit(f"{stem} has no line {old}")
    ending = "yes" if stem in LAST_MISSIONS else "no"
    return re.sub(r"(?m)^EndOfGame=\w+", f"EndOfGame={ending}", text.replace(f"\n{old}\r\n", f"\n{new}\r\n"))


def tiberian_dust(source_dir, stem):
    """A Tiberian Dust mission converted to Red Alert's format."""
    ini = os.path.join(source_dir, stem + ".ini")
    name = dict((k.lower(), v) for k, v in get_sec(read_ini(ini), "Basic")).get("name", stem)
    with tempfile.TemporaryDirectory() as work:
        out = os.path.join(work, stem + ".mpr")
        convert_map(ini, out, name, "Tiberian Dust by TaxOwlbear")
        with open(out, encoding="latin-1", newline="") as f:
            return f.read()


def instance(map_name, number, base, house, campaign, theatre, first):
    ambient = CLIMATES.get(theatre, CLIMATES["TEMPERATE"])[1]
    unlocked = "\n\t\t<IsUnlockedAtStart>true</IsUnlockedAtStart>" if first else ""
    return (f'\t<Instance Name="TF_{map_name}" Variant="{base}">\n'
            f"\t\t<LocationNameTextID>TEXT_TF_DUST_{number}</LocationNameTextID>\n"
            f'\t\t<MissionBriefingTextID network="client">TEXT_TF_DUST_{number}_DESC</MissionBriefingTextID>\n'
            f"\t\t<AmbientSFXEnvironmentName>{ambient}</AmbientSFXEnvironmentName>\n"
            f"\t\t<Mission>{number}</Mission>\n"
            f"\t\t<ExternalGameID>RedAlert</ExternalGameID>\n"
            f"\t\t<House>{house}</House>\n"
            f"\t\t<DefaultCampaignName>{campaign}</DefaultCampaignName>{unlocked}\n"
            f"\t\t<ShowOnMissionSelect>true</ShowOnMissionSelect>\n"
            f"\t\t<DefaultToLegacyGraphics>true</DefaultToLegacyGraphics>\n"
            f"\t</Instance>\n")


def campaign_files(campaigns):
    """The campaigns, their one-mission stages, and each mission's definition chaining to the next stage."""
    types, maps, missions = [], [], []
    for name, faction, stems, _ in campaigns:
        entries = "".join(f"\t\t\t<Entry>TF_{m}</Entry>\n" for m in stems)
        types.append(f'\t<ProgressiveCampaignTypeClass Name="{name}">\n\t\t<Faction>{faction}</Faction>\n'
                     f"\t\t<CampaignMissions>\n{entries}\t\t</CampaignMissions>\n"
                     f"\t\t<SharedInitialData></SharedInitialData>\n\t</ProgressiveCampaignTypeClass>\n")
        stages = "".join(f"\t\t\t<CampaignMapSelectStageClass>\n\t\t\t\t<Maps>\n"
                         f"\t\t\t\t\t<Entry>TF_{m}</Entry>\n\t\t\t\t</Maps>\n\t\t\t</CampaignMapSelectStageClass>\n"
                         for m in stems)
        maps.append(f'\t<CampaignMapSelectMapClass Name="{name}" GuiLayer="TD_Funpark" network="client">\n'
                    f"\t\t<SkipMapSelectScreen>true</SkipMapSelectScreen>\n"
                    f'\t\t<DefaultSelectedMapBackground Group="Reference_Map" Image="Africa"/>\n'
                    f"\t\t<Stages>\n{stages}\t\t</Stages>\n\t</CampaignMapSelectMapClass>\n")
        for stage, m in enumerate(stems, 2):
            unlock = stage if stage <= len(stems) else -1
            missions.append(f'\t<ProgressiveCampaignMissionTypeClass Name="TF_{m}">\n'
                            f'\t\t<MapStageUnlock network="client">{unlock}</MapStageUnlock>\n'
                            f"\t\t<Instance>TF_{m}</Instance>\n\t</ProgressiveCampaignMissionTypeClass>\n")
    head = '<?xml version="1.0" encoding="utf-8"?>\n<!-- Written by scripts/dust_campaigns.py. -->\n'
    return {"TF_DUST.XML": f"{head}<Campaigns>\n{''.join(types)}</Campaigns>\n",
            "TF_DUSTMAPS.XML": f"{head}<Maps>\n{''.join(maps)}</Maps>\n",
            "TF_DUST_MISSIONS.XML": f"{head}<CampaignMissions>\n{''.join(missions)}</CampaignMissions>\n"}


def manifest(stock, added):
    """The stock manifest with the mod's files listed before its closing tag."""
    lines = "".join(f"\t<File>{path}</File>\n" for path in added)
    at = stock.rindex("</Campaign_Files>")
    return stock[:at].rstrip() + "\n\n" + lines + stock[at:]


def with_faction(text, campaign, old, new):
    """A campaign file's text with one campaign's faction entry changed."""
    line = f'<ProgressiveCampaignTypeClass Name="{campaign}">\n\t\t<Faction>%s</Faction>'
    assert text.count(line % old) == 1, f"{campaign} doesn't name {old}"
    return text.replace(line % old, line % new)


def tab_campaign_files(campaigns):
    """Each stock campaign file an expansion tab orders by, with the bundled missions on that tab added to it."""
    files = {}
    for _, _, stems, base in campaigns:
        if base not in TAB_CAMPAIGNS:
            continue
        file, name = TAB_CAMPAIGNS[base]
        if file not in files:
            files[file] = read_member(CONFIG_MEG, f"DATA\\XML\\CAMPAIGNS\\{file}").decode("utf-8-sig")
            files[file] = files[file].replace("\r\n", "\n")
            for campaign, (old, new) in TAB_FACTIONS.items():
                files[file] = with_faction(files[file], campaign, old, new)
        text = files[file]
        at = text.index("</CampaignMissions>", text.index(f'Name="{name}"'))
        entries = "".join(f"\t<Entry>TF_{m}</Entry>\n\t\t" for m in stems)
        files[file] = text[:at] + entries + text[at:]
    return files


def xml_field(body, tag):
    found = re.search(rf"<{tag}[^>]*>\s*([^<]*?)\s*</{tag}>", body)
    return found.group(1) if found else ""


def xml_block(text, kind, name):
    """The stock <kind Name="name"> element's text; the stock files don't keep to one case in their names."""
    start = text.lower().index(f'<{kind} Name="{name}"'.lower())
    return text[start:text.index(f"</{kind}>", start) + len(kind) + 3]


def config_xml(path):
    return read_member(CONFIG_MEG, f"DATA\\XML\\{path}").decode("utf-8-sig").replace("\r\n", "\n")


@functools.cache
def td_mixes():
    """The game's own TD mission mixes as {name CRC: file}."""
    files = {}
    for path in TD_MIXES:
        _, _, entries, blob = read_mix(os.path.join(TD_DATA, path))
        files.update({entry: blob[offset:offset + size] for entry, offset, size in entries})
    return files


def td_mission_file(name, console=""):
    """A TD mission's .ini or .bin, from the game's own mixes or its folder of a console's missions."""
    if console:
        with open(os.path.join(TD_DATA, CONSOLE_FOLDERS[console], name.upper()), "rb") as f:
            return f.read()
    mix = td_mixes()
    if ww_crc(name) not in mix:
        raise SystemExit(f"{name} is in none of {', '.join(TD_MIXES)}")
    return mix[ww_crc(name)]


def funpark_as_gdi(text):
    """A Funpark mission with its multiplayer house, which no mission may play, as GDI, a house it doesn't use."""
    text = re.sub(r"(?ims)^\[GoodGuy\].*?(?=^\[)", "", text)
    if re.search(r"(?i)\bGoodGuy,", text):
        raise SystemExit("a Funpark mission has objects of GDI's own")
    return re.sub(r"(?i)\bMulti4\b", "GoodGuy", text)


def td_campaign_missions(file, campaign):
    """[(stock mission name, its definition, its instance)] in the stock TD campaign's order."""
    campaigns, missions, stock = config_xml(f"CAMPAIGNS\\{file}.XML"), config_xml(f"CAMPAIGNS\\{file}_MISSIONS.XML"), \
        config_xml("INSTANCES.XML")
    order = re.findall(r"<Entry>(\w+)</Entry>", xml_block(campaigns, "ProgressiveCampaignTypeClass", campaign))
    out = []
    for name in order:
        definition = xml_block(missions, "ProgressiveCampaignMissionTypeClass", name)
        out.append((name, definition, xml_block(stock, "Instance", xml_field(definition, "Instance"))))
    return out


def td_mission(side, stock_instance, map_name):
    """The TD mission the stock instance plays, converted to Red Alert's format."""
    number = int(xml_field(stock_instance, "Mission"))
    base = re.search(r'Variant="Mobius_([A-Za-z0-9]+)', stock_instance).group(1)
    console, funpark = base if base in CONSOLE_FOLDERS else "", base == "Jurassic"
    letter = SCENARIO_LETTERS[base if funpark else side]
    direction = (xml_field(stock_instance, "ScenarioDirection") or "East")[0]
    variant = xml_field(stock_instance, "ScenarioVariant") or "A"
    stem = f"sc{letter}{N64_NOD_FIRST.get(number, number):02d}{direction}{variant}".lower()
    with tempfile.TemporaryDirectory() as work:
        for ext in (".ini", ".bin"):
            data = td_mission_file(stem + ext, console)
            if funpark and ext == ".ini":
                data = funpark_as_gdi(data.decode("latin-1")).encode("latin-1")
            with open(os.path.join(work, stem + ext), "wb") as f:
                f.write(data)
        out = os.path.join(work, map_name + ".mpr")
        convert_map(os.path.join(work, stem + ".ini"), out, map_name, "Tiberian Dawn")
        with open(out, encoding="latin-1", newline="") as f:
            return number, stem, f.read()


def td_instance(map_name, number, base, house, campaign, theatre, stock_instance, first):
    """An instance playing the converted mission, with the stock TD mission's text, map-select art and movies."""
    ambient = CLIMATES.get(theatre, CLIMATES["TEMPERATE"])[1]
    unlocked = "\n\t\t<IsUnlockedAtStart>true</IsUnlockedAtStart>" if first else ""
    name_text, brief_text, map_art = (xml_field(stock_instance, tag) for tag in TD_INSTANCE_FIELDS)
    art = f"\n\t\t<MissionSelectMapTexture>{map_art}</MissionSelectMapTexture>" if map_art else ""
    movies = [(tag, xml_field(stock_instance, tag)) for tag in MOVIE_FIELDS]
    art += "".join(f'\n\t\t<{tag} network="client">TD/{movie}</{tag}>' for tag, movie in movies if movie)
    return (f'\t<Instance Name="TF_{map_name}" Variant="{base}">\n'
            f"\t\t<LocationNameTextID>{name_text}</LocationNameTextID>\n"
            f'\t\t<MissionBriefingTextID network="client">{brief_text}</MissionBriefingTextID>\n'
            f"\t\t<AmbientSFXEnvironmentName>{ambient}</AmbientSFXEnvironmentName>\n"
            f"\t\t<Mission>{number}</Mission>\n"
            f"\t\t<ExternalGameID>RedAlert</ExternalGameID>\n"
            f"\t\t<House>{house}</House>\n"
            f"\t\t<DefaultCampaignName>{campaign}</DefaultCampaignName>{unlocked}{art}\n"
            f"\t\t<ShowOnMissionSelect>true</ShowOnMissionSelect>\n"
            f"\t\t<DefaultToLegacyGraphics>true</DefaultToLegacyGraphics>\n"
            f"\t</Instance>\n")


def td_campaigns(instances):
    """Writes TD's campaigns' missions into CCDATA, adds their instances, and returns their campaign files and
    (campaign, faction, maps, base) for the expansion tabs' order."""
    types, maps_xml, definitions, tabs, written = [], [], [], [], {}
    stock_maps = config_xml("CAMPAIGNS\\CAMPAIGNMAPS.XML")
    for campaign, file, stock_campaign, screen, prefix, first, side, unlocked in TD_CAMPAIGNS:
        base, faction = TD_SIDES[side]
        stock = td_campaign_missions(file, stock_campaign)
        names, maps = {}, []
        for index, (stock_name, definition, stock_instance) in enumerate(stock):
            map_name = f"{prefix}{first + index}"
            number, stem, text = td_mission(side, stock_instance, map_name)
            with open(os.path.join(MOD, f"CCDATA/{map_name}.INI"), "w", encoding="latin-1", newline="") as f:
                f.write(text)
            theatre = read_mission(text)[1]
            number = first + index if prefix == BONUS else first - 1 + number
            instances.append(td_instance(map_name, number, base, side, campaign, theatre, stock_instance,
                                         unlocked or index == 0))
            unlock = xml_field(definition, "MapStageUnlock")
            unlock = f'\n\t\t<MapStageUnlock network="client">{unlock}</MapStageUnlock>' if unlock else ""
            select = xml_field(definition, "MapSelectText")
            select = f'\n\t\t<MapSelectText network="client">{select}</MapSelectText>' if select else ""
            definitions.append(f'\t<ProgressiveCampaignMissionTypeClass Name="TF_{map_name}">{unlock}{select}\n'
                               f"\t\t<Instance>TF_{map_name}</Instance>\n\t</ProgressiveCampaignMissionTypeClass>\n")
            names[stock_name.lower()] = f"TF_{map_name}"
            maps.append(map_name)
            name_text = xml_field(stock_instance, TD_INSTANCE_FIELDS[0])
            print(f"{number}  {map_name}  {stem}  {theatre:11}  {name_text}")
        written.setdefault(prefix, set()).update(maps)
        entries = "".join(f"\t\t\t<Entry>TF_{m}</Entry>\n" for m in maps)
        types.append(f'\t<ProgressiveCampaignTypeClass Name="{campaign}">\n\t\t<Faction>{faction}</Faction>\n'
                     f"\t\t<CampaignMissions>\n{entries}\t\t</CampaignMissions>\n"
                     f"\t\t<SharedInitialData></SharedInitialData>\n\t</ProgressiveCampaignTypeClass>\n")
        if screen:
            screen_xml = xml_block(stock_maps, "CampaignMapSelectMapClass", screen).replace(
                f'Name="{screen}"', f'Name="{campaign}"', 1)
            screen_xml = re.sub(r"<Entry>(\w+)</Entry>", lambda e: f"<Entry>{names[e.group(1).lower()]}</Entry>",
                                screen_xml)
            maps_xml.append(f"\t{screen_xml}\n")
        tabs.append((campaign, faction, maps, base))
    for prefix, maps in written.items():
        remove_unlisted_maps(prefix, maps)
    head = '<?xml version="1.0" encoding="utf-8"?>\n<!-- Written by scripts/dust_campaigns.py. -->\n'
    return {"TF_TD.XML": f"{head}<Campaigns>\n{''.join(types)}</Campaigns>\n",
            "TF_TDMAPS.XML": f"{head}<Maps>\n{''.join(maps_xml)}</Maps>\n",
            "TF_TD_MISSIONS.XML": f"{head}<CampaignMissions>\n{''.join(definitions)}</CampaignMissions>\n"}, tabs


def write(path, text, encoding="utf-8"):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding=encoding, newline="\r\n") as f:
        f.write(text)
    if path.endswith(".XML") or path.endswith(".xml"):
        xml.dom.minidom.parse(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--red-dust", default=os.path.join(SOURCES, "red-dust"))
    ap.add_argument("--tiberian-dust", default=os.path.join(SOURCES, "tiberian-dust"))
    args = ap.parse_args()
    loaders = {"red": lambda stem: red_dust(args.red_dust, stem),
               "tiberian": lambda stem: tiberian_dust(args.tiberian_dust, stem)}
    instances, rows, campaigns = [], [], []
    for name, pack, prefix, count, first, mod_prefix, base, house, faction in CAMPAIGNS:
        maps = []
        for n in range(1, count + 1):
            number, stem = first + n - 1, f"{prefix}{n:02d}"
            map_name = f"{mod_prefix}{number}"
            text = loaders[pack](stem)
            with open(os.path.join(MOD, f"CCDATA/{map_name}.INI"), "w", encoding="latin-1", newline="") as f:
                f.write(text)
            full_name, theatre, brief = read_mission(text)
            title = re.sub(r"^((Red|Tiberian) Dust \w+ \d+|TD GDI\d+):\s*", "", full_name)
            instances.append(instance(map_name, number, base, house, name, theatre, n == 1))
            rows += [csv_row(f"TEXT_TF_DUST_{number}", title.replace('"', "'")),
                     csv_row(f"TEXT_TF_DUST_{number}_DESC", f"{brief} {CREDITS[pack]}".strip().replace('"', "'"))]
            maps.append(map_name)
            print(f"{number}  {stem}  {theatre:9}  {title}")
        campaigns.append((name, faction, maps, base))
    written = {m for _, _, maps, _ in campaigns for m in maps}
    for mod_prefix in {c[5] for c in CAMPAIGNS}:
        remove_unlisted_maps(mod_prefix, written)
    td_files, td_tabs = td_campaigns(instances)
    rows += [csv_row("TEXT_TF_LABEL_ALLIES", "Allies"), csv_row("TEXT_TF_LABEL_SOVIETS", "Soviets"),
             csv_row("TEXT_TF_LABEL_COVERT", "Covert Ops"), csv_row("TEXT_TF_LABEL_SPECIAL", "Special Ops"),
             csv_row("TEXT_TF_LABEL_FUNPARK", "Funpark")]
    splice_file(os.path.join(MOD, "Data/XML/INSTANCES.XML"), "utf-8", "".join(instances), BEGIN, END,
                INSTANCES_ANCHOR)
    for file, text in {**campaign_files(campaigns), **td_files, **tab_campaign_files(campaigns + td_tabs)}.items():
        write(os.path.join(MOD, "Data/XML/CAMPAIGNS", file), text)
    for file, added in MANIFESTS.items():
        stock = read_member(CONFIG_MEG, f"DATA\\XML\\{file}").decode("utf-8-sig").replace("\r\n", "\n")
        write(os.path.join(MOD, "Data/XML", file), manifest(stock, added))
    splice_text(TEXT_BEGIN, TEXT_END, rows)
    print(f"{len(instances)} missions in {len(campaigns)} campaigns")


if __name__ == "__main__":
    main()
