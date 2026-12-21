#!/usr/bin/env python3
"""Red Dust's Allied and Soviet missions and Tiberian Dust's GDI missions as chained campaigns on the CAMPAIGNS page
(docs/campaigns-page.md).

usage: dust_campaigns.py [--red-dust DIR] [--tiberian-dust DIR]
Writes into the mod, from Red Dust v1.1's .mpr files and Tiberian Dust 0.2.1's TD missions (bundled by permission):
  - CCDATA/DUST<n>.INI: each Red Dust mission with TF's house fit (coop_faction_types.py), Allies n as 100+n,
    Soviets 200+n; CCDATA/TFDU<n>.INI: each Tiberian Dust mission converted (td_sp_convert.py), GDI n as 300+n;
  - Data/XML/INSTANCES.XML: the missions' instances, between the TF_DUST_MISSIONS markers;
  - Data/XML/CAMPAIGNS/TF_DUST*.XML and the two campaign manifests: each campaign and its stages, one mission each;
  - Data/XML/CAMPAIGNS/RA_AFTERMATH.XML: Tiberian Dust's missions in the stock campaign that orders the GDI tab;
  - Data/ModText.csv: the missions' names and briefings.
The mission carrier plays instance TF_<map> from <map>.INI. Tiberian Dust's files are named TF* so GoodGuy plays GDI.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
import xml.dom.minidom

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import steam_library  # noqa: E402
from coop_faction_types import ALLIES, SOVIET, convert, ini_sections  # noqa: E402
from coop_official_maps import CLIMATES, INSTANCES_ANCHOR, splice_file  # noqa: E402
from meg_extract import read_member  # noqa: E402
from td_map_to_ra import get_sec, read_ini  # noqa: E402
from td_sp_convert import convert_map  # noqa: E402
from ts_official_maps import csv_row, splice_text  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA")
CONFIG_MEG = str(steam_library.path("common/CnCRemastered/Data/CONFIG.MEG"))
GIT_COMMON_DIR = ["git", "-C", REPO, "rev-parse", "--path-format=absolute", "--git-common-dir"]
WORKSPACE = os.path.dirname(subprocess.run(GIT_COMMON_DIR, capture_output=True, text=True, check=True).stdout.strip())
SOURCES = os.path.join(os.path.dirname(WORKSPACE), "reference/sp-campaigns")
TEXT_BEGIN, TEXT_END = "// TF_DUST_MISSIONS BEGIN", "// TF_DUST_MISSIONS END"
BEGIN, END = "\t<!-- TF_DUST_MISSIONS BEGIN -->\n", "\t<!-- TF_DUST_MISSIONS END -->\n"

# (campaign, pack, file-stem prefix, missions, first mission number, mod file prefix, instance base, house, faction)
CAMPAIGNS = [("TF_RADUST_ALLIES_CAMPAIGN", "red", "RDA", 14, 101, "DUST", "Mobius_Allied_Campaign_Base", "Greece",
              "Faction6"),
             ("TF_RADUST_USSR_CAMPAIGN", "red", "RDS", 14, 201, "DUST", "Mobius_USSR_Campaign_Base", "USSR",
              "Faction5"),
             ("TF_TDDUST_GDI_CAMPAIGN", "tiberian", "TDGDI", 5, 301, "TFDU", "Mobius_Aftermath_Allied_Map_Base", "GDI",
              "Faction4")]
CREDITS = {"red": "Red Dust mission by TaxOwlbear.", "tiberian": "Tiberian Dust mission by TaxOwlbear."}
SIDES = {"RDA": ALLIES, "RDS": SOVIET}
# An expansion tab orders its missions by their place in the tab's stock campaign and drops any it lacks.
TAB_CAMPAIGNS = {"Mobius_Aftermath_Allied_Map_Base": ("RA_AFTERMATH.XML", "RA_Aftermath_Allied_CAMPAIGN")}
MANIFESTS = {"PROGRESSIVECAMPAIGNFILES.XML": ["Campaigns/TF_Dust.xml", "Campaigns/TF_DustMaps.xml"],
             "PROGRESSIVECAMPAIGNMISSIONFILES.XML": ["Campaigns/TF_Dust_Missions.xml"]}


def read_mission(text):
    """The mission's name, theatre and [Briefing] lines as one paragraph."""
    ini = ini_sections(text)
    lines = " ".join(v for _, v in ini.get("Briefing", [])).replace("@", " ")
    return (dict(ini.get("Basic", [])).get("Name", ""), dict(ini.get("Map", []))["Theater"].upper(),
            re.sub(r"\s+", " ", lines).strip())


def red_dust(source_dir, stem):
    """A Red Dust mission's text with TF's house fit."""
    with open(os.path.join(source_dir, stem + ".mpr"), encoding="latin-1", newline="") as f:
        return convert(f.read(), SIDES[stem[:3]])[0]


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
        text = files[file]
        at = text.index("</CampaignMissions>", text.index(f'Name="{name}"'))
        entries = "".join(f"\t<Entry>TF_{m}</Entry>\n\t\t" for m in stems)
        files[file] = text[:at] + entries + text[at:]
    return files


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
    rows += [csv_row("TEXT_TF_LABEL_ALLIES", "Allies"), csv_row("TEXT_TF_LABEL_SOVIETS", "Soviets")]
    splice_file(os.path.join(MOD, "Data/XML/INSTANCES.XML"), "utf-8", "".join(instances), BEGIN, END,
                INSTANCES_ANCHOR)
    for file, text in {**campaign_files(campaigns), **tab_campaign_files(campaigns)}.items():
        write(os.path.join(MOD, "Data/XML/CAMPAIGNS", file), text)
    for file, added in MANIFESTS.items():
        stock = read_member(CONFIG_MEG, f"DATA\\XML\\{file}").decode("utf-8-sig").replace("\r\n", "\n")
        write(os.path.join(MOD, "Data/XML", file), manifest(stock, added))
    splice_text(TEXT_BEGIN, TEXT_END, rows)
    print(f"{len(instances)} missions in {len(campaigns)} campaigns")


if __name__ == "__main__":
    main()
