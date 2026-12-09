#!/usr/bin/env python3
"""TS Nod's sidebar (docs/ts-nod-faction.md): for each building and unit, its cameo from Tiberian Sun's own icon,
its plain sidebar entry, its name rows in ModText.csv and its TS badge mask; cameo_badge_build.py and
cameo_variants_build.py then bake and list the badged and _0 variants from them, as for TS GDI. The shared TS
types also get Nod's own cameos, from SIDEC02, under <ini>N.

The icons are read from the Steam Tiberian Sun install (CONQUER.MIX, SIDEC02.MIX, and Firestorm's expand01.mix) and
drawn as TS GDI's original cameos were: 8x nearest, then down to 341x256. An HD cameo of the same name wins
(asset_packs.save_classic_cameo).

Usage: ts_nod_sidebar.py
License: GPL v3.
"""
import colorsys
import os
import subprocess
import sys
import tempfile

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import asset_packs  # noqa: E402
import steam_library  # noqa: E402
import ts_shp  # noqa: E402

TS_DIR = "common/Command & Conquer Tiberian Sun"
# tools/ts_extract.py sits in the workspace beside the repo, which a worktree is one folder further from.
EXTRACT = next((os.path.join(d, "tools", "ts_extract.py") for d in (os.path.dirname(asset_packs.REPO),
                os.path.dirname(os.path.dirname(asset_packs.REPO)))
                if os.path.exists(os.path.join(d, "tools", "ts_extract.py"))), None)
MASKS = os.path.join(asset_packs.REPO, "scripts", "cameo_work", "faction_masks.txt")
TS_NOD_BADGE = 0x20  # TS Nod's badge bit (cameo_badge_build.FACTIONS)
TS_SHARED_BADGE = 0x30  # both TS sides'

# ini: (text kind, TS icon, cameo name, display name, description)
ENTRIES = {
    "TSNPOWR": ("STRUCTURE", "NPWRICON", "NodPowerPlant", "Nod Power Plant", "Generates power."),
    "TSNAPWR": ("STRUCTURE", "APWRICON", "NodAdvPowerPlant", "Advanced Power Plant", "Generates twice the power."),
    "TSNHAND": ("STRUCTURE", "HANDICON", "NodHand", "Hand of Nod", "Trains infantry."),
    "TSNWEAP": ("STRUCTURE", "NWEPICON", "NodWarFactory", "Nod War Factory", "Builds vehicles."),
    "TSNRADR": ("STRUCTURE", "NRADICON", "NodRadar", "Nod Radar", "Provides the radar map."),
    "TSNHPAD": ("STRUCTURE", "NHPDICON", "NodHelipad", "Nod Helipad", "Builds and rearms aircraft."),
    "TSNTECH": ("STRUCTURE", "NTCHICON", "NodTechCenter", "Nod Tech Center", "Unlocks advanced technology."),
    "TSNSTLH": ("STRUCTURE", "CLCKICON", "NodStealthGen", "Stealth Generator", "Cloaks nearby units and buildings."),
    "TSNTMPL": ("STRUCTURE", "TMPLICON", "NodTemple", "Temple of Nod", "Nod's command centre."),
    "TSNWAST": ("STRUCTURE", "WASTICON", "NodWasteFacility", "Tiberium Waste Facility", "Turns Tiberium into credits."),
    "TSNMISL": ("STRUCTURE", "MSSLICON", "NodMissileSilo", "Missile Silo", "Launches Nod's missiles."),
    "TSNOBEL": ("STRUCTURE", "OBLIICON", "NodObeliskSouth", "Obelisk of Light (South)", "Fires a powerful laser."),
    "TSNOBELN": ("STRUCTURE", "OBLIICON", "NodObeliskNorth", "Obelisk of Light (North)", "Fires a powerful laser."),
    "TSNOBELE": ("STRUCTURE", "OBLIICON", "NodObeliskEast", "Obelisk of Light (East)", "Fires a powerful laser."),
    "TSNOBELW": ("STRUCTURE", "OBLIICON", "NodObeliskWest", "Obelisk of Light (West)", "Fires a powerful laser."),
    "TSNLASR": ("STRUCTURE", "PLTICON", "NodLaserTurret", "Laser Turret", "Anti-ground laser defence."),
    "TSNSAM": ("STRUCTURE", "SAMICON", "NodSamSite", "SAM Site", "Anti-aircraft defence."),
    "TSNPOST": ("STRUCTURE", "LASRICON", "NodLaserPost", "Laser Fence Post", "Laser fence post."),
    "TSNMCV": ("UNIT", "MCVICON", "NodMcv", "Mobile Construction Vehicle", "Deploys into a TS Nod Construction Yard."),
    "TSBGGY": ("UNIT", "BGGYICON", "NodBuggy", "Attack Buggy", "Fast raider."),
    "TSBIKE": ("UNIT", "CYCLICON", "NodBike", "Attack Cycle", "Fast missile bike."),
    "TSART2": ("UNIT", "ARTYICON", "NodArtillery", "Artillery", "Long-range gun."),
    "TSSTNK": ("UNIT", "STNKICON", "NodStealthTank", "Stealth Tank", "Cloaked missile tank."),
    "TSREPAIR": ("UNIT", "RBOTICON", "NodRepair", "Mobile Repair Vehicle", "Repairs vehicles in the field."),
    "TSWEED": ("UNIT", "WEEDICON", "NodWeedEater", "Weed Eater", "Collects Tiberium vines."),
    "TSSGEN": ("UNIT", "MSTLICON", "NodMobileStealth", "Mobile Stealth Generator", "Cloaks units around it."),
    "TSFIST": ("UNIT", "MWARICON", "NodFist", "Fist of Nod", "Nod's mobile war factory."),
    "TSAPACHE": ("UNIT", "APCHICON", "NodHarpy", "Harpy", "Nod's attack helicopter."),
    "TSSCRIN": ("UNIT", "PROICON", "NodBanshee", "Banshee", "Nod's fighter."),
    "TSCYBORG": ("UNIT", "CYBIICON", "NodCyborg", "Cyborg", "Armoured infantry."),
    "TSCYC2": ("UNIT", "CYBCICON", "NodCyborgCommando", "Cyborg Commando", "Heavy commando."),
    "TSMHIJACK": ("UNIT", "CHAMICON", "NodHijacker", "Mutant Hijacker", "Steals enemy vehicles."),
}
# The buildings Nod's vehicles deploy into, never built: their vehicle's cameo, an entry and name rows, no badge.
# ini: (vehicle ini, display name, description)
DEPLOYED = {
    "TSART2D": ("TSART2", "Deployed Artillery", "Artillery set down to fire. Deploy again to pack it up."),
    "TSSGEND": ("TSSGEN", "Deployed Stealth Generator", "Cloaks everything near it. Deploy again to pack it up."),
}
# The yard the encyclopedia names from its MCV's entry (tf_encyclopedia.cpp Name_Bare_Yards): ini -> text.
YARDS = {"TSNFACT": ("Nod Construction Yard", "Produces Nod structures.")}
# Nod's units already in the mod, with their own cameos and entries: only their badge masks are added.
MASKED_ONLY = ("TSTTNK", "TSSUBTANK", "TSSAPC", "TSE3")
# The shared TS types in Nod's own cameos (SIDEC02), shown to a TS Nod player under <ini>N
# (dllinterface.cpp TF_Faction_Cameo_Key): ini -> (text kind, TS icon, cameo name).
NOD_CAMEOS = {
    "TSPROC": ("STRUCTURE", "REFICON", "NodRefinery"),
    "TSSILO": ("STRUCTURE", "SILOICON", "NodSilo"),
    "TSPULS": ("STRUCTURE", "EMPICON", "NodEMPCannon"),
    "TSHARV": ("UNIT", "HARVICON", "NodHarvester"),
    "TSLPST": ("UNIT", "LPSTICON", "NodSensorArray"),
}
# Firestorm ships no Limpet cameo: Nod's is the GDI one with the drone's gold, inside its box, in Nod's cameo red.
NOD_RECOLOURED = {"TSLIMP": ("UNIT", "BuildIcon_TS_LimpetDrone", "NodLimpetDrone", (100, 0, 240, 195))}
NOD_RED = (182, 8, 8)  # the trim red of TS's Nod cameos (SIDEC02, CAMEO.PAL)


def icon_paths(tmp):
    """Extract every icon this file names; returns {icon: path}."""
    if EXTRACT is None:
        sys.exit("ts_nod_sidebar.py: tools/ts_extract.py not found beside the repo")
    tib = steam_library.path(f"{TS_DIR}/TIBSUN.MIX")
    expand = steam_library.path(f"{TS_DIR}/expand01.mix")
    names = sorted({e[1] for e in ENTRIES.values()} | {e[1] for e in NOD_CAMEOS.values()})
    shps = [f"{n}.SHP" for n in names]
    for mix, sub in ((tib, "CONQUER.MIX"), (tib, "SIDEC02.MIX"), (expand, "E01SC02.MIX"), (expand, "E01SC01.MIX"),
                     (expand, "ECACHE01.MIX")):
        missing = [s for s in shps if not os.path.exists(os.path.join(tmp, s))]
        if missing:
            subprocess.run([sys.executable, EXTRACT, mix, sub, "extract", tmp, *missing], check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run([sys.executable, EXTRACT, tib, "CACHE.MIX", "extract", tmp, "CAMEO.PAL"], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    lost = [n for n in names if not os.path.exists(os.path.join(tmp, f"{n}.SHP"))]
    if lost:
        sys.exit(f"ts_nod_sidebar.py: not found in Tiberian Sun: {' '.join(lost)}")
    return {n: os.path.join(tmp, f"{n}.SHP") for n in names}


def cameo(shp, pal):
    _, frames = ts_shp.decode_shp(shp)
    icon = ts_shp.frame_to_rgba(frames[0], pal)
    return icon.resize((icon.width * 8, icon.height * 8), Image.NEAREST).resize((341, 256), Image.LANCZOS)


def gold_to_red(img, box):
    """The cameo with the gold pixels inside box (x0, y0, x1, y1) in Nod's red, each kept at its own brightness."""
    out = img.convert("RGB")
    px = out.load()
    for y in range(box[1], box[3]):
        for x in range(box[0], box[2]):
            r, g, b = px[x, y]
            h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            if 0.105 <= h <= 0.18 and s >= 0.5 and v >= 0.08:  # the ground's browns sit below hue 0.105
                scale = v / (NOD_RED[0] / 255)
                px[x, y] = tuple(min(255, round(c * scale)) for c in NOD_RED)
    return out


def add_entry(ini, kind, icon_name, text_ini=None):
    text_id = f"TEXT_{kind}_{text_ini or ini}"
    entry = ('\t<ObjectTypeClass Name="%s" Classification="CNCBuildableObject" CanInstantiate="False">\n'
             "\t\t<CNCEncyclopediaComponent>\n"
             "\t\t\t<ObjectNameTextID>%s</ObjectNameTextID>\n"
             "\t\t\t<ObjectDescriptionTextID>%s_DESC</ObjectDescriptionTextID>\n"
             "\t\t\t<BuildIcon>%s</BuildIcon>\n"
             "\t\t</CNCEncyclopediaComponent>\n"
             "\t</ObjectTypeClass>\n" % (f"RA_{ini}", text_id, text_id, icon_name))
    xml_path = asset_packs.buildables_xml_of(asset_packs.entry_pack("ObjectTypeList", entry))
    xml = open(xml_path, encoding="utf-8").read()
    if f'"RA_{ini}"' in xml:
        return
    marker = "\t<!-- BEGIN generated cameo mask variants"
    idx = xml.index(marker) if marker in xml else xml.index("</ObjectTypeList>")
    open(xml_path, "w", encoding="utf-8").write(xml[:idx] + entry + xml[idx:])


def add_text(rows):
    csv = os.path.join(asset_packs.MOD, "Data", "ModText.csv")
    text = open(csv, "rb").read().decode("utf-16")
    eol = "\r\n" if "\r\n" in text else "\n"
    sample = next(line for line in text.splitlines() if line.startswith('"TEXT_UNIT_TDA10"'))
    tail = sample.split('"A-10 Warthog"', 1)[1]
    new = "".join(f'"{key}",,,"{val}"{tail}{eol}' for key, val in rows if f'"{key}"' not in text)
    if new:
        text = (text if text.endswith(eol) else text + eol) + new
        open(csv, "wb").write(text.encode("utf-16"))


def add_masks():
    """Badge Nod's own types with TS Nod's bit, and the shared types (and their Nod cameos) with both TS sides'."""
    want = {ini: TS_NOD_BADGE for ini in (*ENTRIES, *MASKED_ONLY)}
    for ini in (*NOD_CAMEOS, *NOD_RECOLOURED):
        want[ini] = want[f"{ini}N"] = TS_SHARED_BADGE
    lines = []
    for line in open(MASKS).read().splitlines():
        ini = line.split("\t")[0]
        lines.append(f"{ini}\t{want.pop(ini)}" if ini in want else line)
    lines += [f"{ini}\t{mask}" for ini, mask in want.items()]
    open(MASKS, "w").write("\n".join(lines) + "\n")


def main():
    with tempfile.TemporaryDirectory() as tmp:
        icons = icon_paths(tmp)
        pal = ts_shp.load_pal(os.path.join(tmp, "CAMEO.PAL"))
        rows = []
        for ini, (kind, icon, name, display, desc) in ENTRIES.items():
            icon_name = f"BuildIcon_TS_{name}"
            asset_packs.save_classic_cameo(cameo(icons[icon], pal), icon_name)
            add_entry(ini, kind, icon_name)
            rows += [(f"TEXT_{kind}_{ini}", display), (f"TEXT_{kind}_{ini}_DESC", desc)]
        for ini, (vehicle, display, desc) in DEPLOYED.items():
            add_entry(ini, "STRUCTURE", f"BuildIcon_TS_{ENTRIES[vehicle][2]}")
            rows += [(f"TEXT_STRUCTURE_{ini}", display), (f"TEXT_STRUCTURE_{ini}_DESC", desc)]
        for ini, (display, desc) in YARDS.items():
            rows += [(f"TEXT_STRUCTURE_{ini}", display), (f"TEXT_STRUCTURE_{ini}_DESC", desc)]
        for ini, (kind, icon, name) in NOD_CAMEOS.items():
            icon_name = f"BuildIcon_TS_{name}"
            asset_packs.save_classic_cameo(cameo(icons[icon], pal), icon_name)
            add_entry(f"{ini}N", kind, icon_name, text_ini=ini)
    for ini, (kind, source, name, box) in NOD_RECOLOURED.items():
        icon_name = f"BuildIcon_TS_{name}"
        gdi = Image.open(os.path.join(asset_packs.HD_CAMEO_ART, f"{source}.png"))
        asset_packs.save_classic_cameo(gold_to_red(gdi, box), icon_name)
        add_entry(f"{ini}N", kind, icon_name, text_ini=ini)
    add_text(rows)
    add_masks()
    print(f"ts_nod_sidebar.py: {len(ENTRIES)} entries, {len(NOD_CAMEOS) + len(NOD_RECOLOURED)} Nod cameos of shared types")


if __name__ == "__main__":
    main()
