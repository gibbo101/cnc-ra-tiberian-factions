#!/usr/bin/env python3
"""Tiberian Sun's and Red Alert 2's multiplayer maps as the TS Theatres and RA2 Theatres add-ons, listed in RA's
Official list (docs/ts-theatres.md, docs/ra2-theatres.md).

usage: ts_official_maps.py [--game ts|ra2] [--pack DIR] [--only "Map name" ...] [--cell-px N] [--jobs N]
Writes the add-on into DIR (default build/TS-Theatres or build/RA2-Theatres): ccmod.json, the CCDATA marker, each map
as CCDATA/<key><n>.INI, its picture as tile patches in its own archive (Data/<prefix><key><n>.MEG, which the DLL mounts)
and its lobby thumbnail. Writes the mod's side, between TF_TS_MAPS or TF_RA2_MAPS markers: the maps' Official-list
entries in INSTANCES.XML, their preview data in CNCMAPPREVIEWDATA.XML and their names in ModText.csv. The game's
Tiberium, ore and gems art and tileset entries go into the mod too. TS's entries are numbered from 1001 and played as
TFTS<n>.INI, RA2's from 2001 as TFR2<n>.INI, each in name order.
"""
import argparse
import io
import json
import math
import os
import re
import sys
import zipfile
from multiprocessing import Pool

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dds_dxt5  # noqa: E402
import td_map_to_ra  # noqa: E402
import tile_patches  # noqa: E402
import meg_build  # noqa: E402
import ra2_map  # noqa: E402
import ts_map  # noqa: E402
import ts_map_picture as picture_mod  # noqa: E402
from ts_pack_pods import write_zip  # noqa: E402
from meg_extract import read_member  # noqa: E402
import steam_library  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA")
GAME = str(steam_library.path("common/CnCRemastered/Data"))
MAX_SIDE = 253
ART_BANK = 256  # frames per art name: the launcher draws shapes 0-255 only (TF_Art_Bank, redalert/tf_ts_maps.cpp)
THUMB = "DATA\\ART\\TEXTURES\\SRGB\\MOBIUS_RED_ALERT_MULTIPLAYER_D6_MAP.DDS"


class Addon:
    """One game's maps add-on: its name, entry numbers, file names, marker tags and theatres. `climates` maps the
    game's theatre to the RA theatre its maps play in, the lobby's climate name and the ambient sound."""

    def __init__(self, game, title, description, key, first, megs, tag, climates, tiberium, install):
        self.game, self.title, self.description = game, title, description
        self.key, self.first, self.megs, self.tag = key, first, megs, tag
        self.climates, self.tiberium, self.install = climates, tiberium, install
        self.marker = title.upper().replace(" ", "") + ".INI"
        self.begin, self.end = f"\t<!-- TF_{tag}_MAPS BEGIN -->\n", f"\t<!-- TF_{tag}_MAPS END -->\n"
        self.preview_begin, self.preview_end = "\t\t" + self.begin, "\t\t" + self.end
        self.text_begin, self.text_end = f"// TF_{tag}_MAPS BEGIN", f"// TF_{tag}_MAPS END"

    def maps(self, install):
        """[(entry number, map name, map text)] of the game's multiplayer maps, numbered in name order."""
        if self.game is ts_map.RA2:
            found = [(title, text) for _key, title, text in install.maps()]
        else:
            found = list(install.maps().items())
        found.sort(key=lambda m: m[0].lower())
        return [(self.first + i, name, text) for i, (name, text) in enumerate(found)]

    def climate_id(self, theatre):
        return f"TEXT_TF_CLIMATE_{self.tag}_{theatre}"


# (overlay colour or kind, the mod's art name, the game's image name prefix) of each Tiberium the add-on draws.
ADDONS = {
    "ts": Addon(ts_map.TS, "TS Theatres", "Tiberian Sun's multiplayer maps in their own theatres, for Tiberian Factions.",
                "TFTS", 1001, "TS_", "TS",
                {"TEMPERATE": ("TEMPERATE", "TS Temperate", "Ambient_Temperate_Day"),
                 "SNOW": ("SNOW", "TS Snow", "Ambient_Arctic_Day")},
                (("green", "TIBTS", "TIB"), ("blue", "TIBTSBLUE", "TIB2_")), ts_map.TsInstall),
    "ra2": Addon(ts_map.RA2, "RA2 Theatres", "Red Alert 2's multiplayer maps in their own theatres, for Tiberian "
                 "Factions.", "TFR2", 2001, "RA2_", "RA2",
                 {"TEMPERATE": ("TEMPERATE", "RA2 Temperate", "Ambient_Temperate_Day"),
                  "SNOW": ("SNOW", "RA2 Snow", "Ambient_Arctic_Day"),
                  "URBAN": ("TEMPERATE", "RA2 Urban", "Ambient_Temperate_Day"),
                  "NEWURBAN": ("TEMPERATE", "RA2 New Urban", "Ambient_Temperate_Day"),
                  "DESERT": ("TEMPERATE", "RA2 Desert", "Ambient_Desert_Day"),
                  "LUNAR": ("TEMPERATE", "RA2 Lunar", "Ambient_Interior")},
                 (("ore", "RA2ORE", "TIB"), ("gems", "RA2GEMS", "GEM")), ra2_map.Ra2Install),
}


def map_ini(conv, title, art_name=""):
    """The RA map INI of a converted map: format 3 on the 128 grid, format 4 on the 256 grid. Its TS tunnels (mouth,
    far mouth, length, cell past the far mouth), bridges, cliffs, ice and repair huts are sections of TF's DLL; art
    names start art_name."""
    out = []

    def sec(title, kvs):
        out.append(f"[{title}]")
        out.extend(f"{k}={v}" for k, v in kvs)
        out.append("")
    sec("Basic", [("Name", title), ("NewINIFormat", "4" if conv.grid == 256 else "3"), ("Player", "Multi1"),
                  ("Official", "no"), ("SoloMission", "False"), ("Theme", "No Theme"), ("CarryOverCap", "-1"),
                  ("CarryOverMoney", "0"), ("Percent", "100"), ("Intro", "<none>"), ("Win", "<none>"),
                  ("Lose", "<none>"), ("Brief", "<none>"), ("Action", "<none>"), ("Author", "Westwood Studios")])
    sec("Map", [("Theater", conv.ra_theatre), ("X", conv.mapx), ("Y", conv.mapy), ("Width", conv.width),
                ("Height", conv.height)])
    sec("TFClimate", [("Name", conv.theatre)])
    for name in ("SMUDGE", "CellTriggers", "TeamTypes", "INFANTRY", "Base", "UNITS", "AIRCRAFT", "SHIPS", "Trigs",
                 "TERRAIN"):
        sec(name, [])
    civilians = getattr(conv, "civilians", [])
    tech = getattr(conv, "civilian_tech", [False] * len(civilians))
    sec("STRUCTURES", [(str(i), f"Neutral,{'RA2TECH' if t else 'RA2CIV'},256,{c[0]},0,None")
                       for i, (c, t) in enumerate(zip(civilians, tech))])
    if civilians:
        sec("TFCivilianArt", [("Name", art_name.replace("TFSPAN", "TFCIV"))])
        sec("TFCivilians", [(str(i), ",".join(str(n) for n in c)) for i, c in enumerate(civilians)])
        sec("TFCivilianNames", [(str(i), civilian_type(n)) for i, n in enumerate(conv.civilian_names)])
        garrisons = getattr(conv, "civilian_garrison", [])
        sec("TFGarrisons", [(str(i), f"{n},{held},{bonus}") for i, (n, held, bonus) in enumerate(garrisons) if n])
        sec("TFObjectArt", [(str(i), name) for i, name in enumerate(getattr(conv, "civilian_object_art", [])) if name])
        sec("TFMuzzles", [(str(i), ",".join(str(p) for p in points))
                          for i, points in enumerate(getattr(conv, "civilian_muzzles", [])) if points])
        sec("TFCivilianCells", [(str(i), ",".join(f"{du},{dv}" for du, dv in cells))
                                for i, cells in enumerate(conv.civilian_cells)])
    for house in td_map_to_ra.HOUSES:
        sec(house, [("Allies", house)] + td_map_to_ra.HOUSE_BLOCK)
    sec("Waypoints", [(str(i), c) for i, c in enumerate(conv.starts)])
    if conv.tubes:
        sec("TFTubes", [(str(i), f"{a},{b},{n},{beyond}") for i, (a, b, n, beyond) in enumerate(conv.tubes)])
    if conv.spans:
        sec("TFBridgeArt", [("Name", art_name)])
        sec("TFBridges", [(str(i), f"{c},{('clear', 'water', 'rock').index(kind)},{g}")
                          for i, (c, (_u, _v, kind, g)) in enumerate(zip(conv.span_cells, conv.spans))])
    if conv.huts:
        sec("TFBridgeHuts", [(str(i), c) for i, c in enumerate(conv.huts)])
    if conv.walls:
        sec("TFWallArt", [("Name", art_name.replace("TFSPAN", "TFWALL"))])
        sec("TFWalls", [(str(i), f"{c},{g}") for i, (c, g) in enumerate(conv.walls)])
        sec("TFWallPieces", [(str(i), ",".join(str(n) for n in (c, base, *groups)))
                             for i, (c, base, groups) in enumerate(conv.wall_pieces)])
    if conv.cliffs:
        sec("TFCliffArt", [("Name", art_name.replace("TFSPAN", "TFCLIFF"))])
        sec("TFCliffs", [(str(i), f"{c},{1 if kind == 'open' else 0},{g}") for i, (c, kind, g) in enumerate(conv.cliffs)])
    if conv.ice_cells:
        runs = []
        for c in conv.ice_cells:
            if runs and runs[-1][0] + runs[-1][1] == c:
                runs[-1][1] += 1
            else:
                runs.append([c, 1])
        sec("TFIceArt", [("Name", art_name.replace("TFSPAN", "TFICE"))])
        sec("TFIce", [(str(i), f"{c},{n}") for i, (c, n) in enumerate(runs)])
    sec("MapPack", td_map_to_ra.uublock_encode(td_map_to_ra.lcw_block_compress(conv.mappack)))
    sec("OverlayPack", td_map_to_ra.uublock_encode(td_map_to_ra.lcw_block_compress(conv.overlay)))
    return "\r\n".join(out) + "\r\n"


def civilian_type(name):
    """The type name an RA2 map's building goes to the launcher as: RA2 plus RA2's own, so TEXT_STRUCTURE_<it> names
    it in the tooltip."""
    return ("RA2" + name)[:15]


def thumbnail(conv, header):
    """The lobby thumbnail of a converted map's playable bounds."""
    return square_thumbnail(conv.crop, conv.width, conv.height, header)


def square_thumbnail(picture, width, height, header):
    """A lobby thumbnail, DXT5 like the base game's: a map picture of width by height cells centred on a black 512 by
    512 square its longer side fills, the square the lobby places start markers in."""
    side = max(width, height)
    w, h = round(512 * width / side), round(512 * height / side)
    img = Image.new("RGB", (512, 512))
    img.paste(picture.convert("RGB").resize((w, h), Image.LANCZOS), ((512 - w) // 2, (512 - h) // 2))
    return header + dds_dxt5.encode_with_mips(img, 10)


_installs = {}


def build_one(job):
    game, number, name, text, pack, cell_px, header = job
    addon = ADDONS[game]
    if game not in _installs:
        _installs[game] = addon.install()
    install = _installs[game]
    tsmap = ts_map.TsMap(text, addon.game)
    w, h = picture_mod.ra_size(tsmap)
    if max(w, h) > MAX_SIDE:
        return number, name, None
    grid = 128 if max(w, h) <= 126 else 256
    conv = picture_mod.convert(tsmap, ts_map.Tileset(install, tsmap.theatre), picture_mod.Art(install, tsmap.theatre),
                               install.overlay_names(), grid)
    conv.ra_theatre = addon.climates[conv.theatre][0]
    key = f"{addon.key}{number}"
    art_name = f"TFSPAN{number}"
    with open(os.path.join(pack, "CCDATA", key + ".INI"), "w", encoding="latin-1", newline="") as f:
        f.write(map_ini(conv, name, art_name))
    bridge_art(conv, pack, art_name)
    cell_art(conv, pack, art_name.replace("TFSPAN", "TFCLIFF"), conv.cliff_art)
    ice_art(conv, pack, art_name.replace("TFSPAN", "TFICE"))
    cell_art(conv, pack, art_name.replace("TFSPAN", "TFWALL"), conv.wall_art, 64)
    sprite_art(conv, pack, art_name.replace("TFSPAN", "TFCIV"), getattr(conv, "civilian_art", []))
    patches = tile_patches.files(key, picture_mod.patch_picture(conv, cell_px), cell_px)
    tiles = sum(1 for name in patches if name.endswith(".DDS"))
    meg_build.write(os.path.join(pack, "Data", f"{addon.megs}{key}.MEG"), patches)
    with open(os.path.join(pack, "Data/ART/TEXTURES/SRGB", f"MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP.DDS"), "wb") as f:
        f.write(thumbnail(conv, header))
    info = {"theatre": conv.ra_theatre, "climate": conv.theatre, "width": conv.width, "height": conv.height, "mapx": conv.mapx,
            "mapy": conv.mapy, "grid": grid, "starts": conv.starts, "tiles": tiles, "counts": conv.counts}
    return number, name, info


def art_banks(art_name, frames):
    """(name, first frame, count) of each bank a map's art set of `frames` frames splits into: ART_BANK frames a name,
    the first under art_name and the rest under art_name plus B to Z."""
    banks = math.ceil(frames / ART_BANK)
    if banks > 26:
        raise SystemExit(f"{art_name}: {frames} frames need {banks} banks; letters run out at Z (26)")
    return [(art_name if b == 0 else art_name + chr(ord("A") + b), b * ART_BANK, min(ART_BANK, frames - b * ART_BANK))
            for b in range(banks)]


def write_art(conv, pack, art_name, images):
    """A map's art frames (RGBA PIL images) as <bank>.ZIP for each of art_banks in the add-on's theatre folder; none
    removes them."""
    folder = os.path.join(pack, "Data/ART/TEXTURES/SRGB/RED_ALERT/TERRAIN", conv.ra_theatre)
    if os.path.isdir(folder):
        for f in os.listdir(folder):
            if re.fullmatch(re.escape(art_name) + r"[^0-9]?\.ZIP", f):
                os.remove(os.path.join(folder, f))
    if not images:
        return
    os.makedirs(folder, exist_ok=True)
    for name, first, count in art_banks(art_name, len(images)):
        with zipfile.ZipFile(os.path.join(folder, name + ".ZIP"), "w", zipfile.ZIP_DEFLATED) as z:
            for i, img in enumerate(images[first:first + count]):
                buf = io.BytesIO()
                img.save(buf, "TGA")
                stem = f"{name.lower()}-{i:04d}"
                _put(z, stem + ".tga", buf.getvalue())
                _put(z, stem + ".meta", json.dumps({"size": [img.width, img.height],
                                                    "crop": [0, 0, img.width, img.height]}))


def cell_art(conv, pack, art_name, cells, px=128):
    """A map's one-cell art frames (PIL images, one per frame) in the add-on, px pixels a side (write_art)."""
    write_art(conv, pack, art_name, [cell.convert("RGBA").resize((px, px), Image.LANCZOS) for cell in cells])


def sprite_art(conv, pack, art_name, frames):
    """A map's sprite frames (PIL images, each its own size) in the add-on (write_art): the launcher stretches each
    over the rectangle the DLL gives it."""
    write_art(conv, pack, art_name, [frame.convert("RGBA") for frame in frames])


def bridge_art(conv, pack, art_name):
    """A map's fallen-bridge art, one frame per bridge cell: the ground under the deck, from the picture drawn without
    bridges."""
    step = conv.ra_px
    cell_art(conv, pack, art_name, [conv.bare.crop((round(u * step), round(v * step), round((u + 1) * step),
                                                    round((v + 1) * step))) for u, v, _kind, _g in conv.spans])


def ice_art(conv, pack, art_name):
    """A map's cracked (frames 0-7) and broken (8-15) ice, from its ground drawn cracked and broken, in the add-on."""
    cell_art(conv, pack, art_name, conv.ice_art, 64)


def tile_entries(name, frames):
    """Tileset XML <Tile> entries for art `name`: shapes 0 to frames - 1, from <name>.ZIP's <name>-NNNN.tga."""
    return "".join(
        f"\t\t\t<Tile>\n\t\t\t\t<Key>\n\t\t\t\t\t<Name>{name}</Name>\n\t\t\t\t\t<Shape>{s}</Shape>\n"
        f"\t\t\t\t</Key>\n\t\t\t\t<Value>\n\t\t\t\t\t<Frames>\n\t\t\t\t\t\t<Frame>{name.lower()}\\"
        f"{name.lower()}-{s:04d}.tga</Frame>\n\t\t\t\t\t</Frames>\n\t\t\t\t</Value>\n\t\t\t</Tile>\n"
        for s in range(frames))


def wall_frames(ini):
    """The number of wall art frames a map's [TFWallPieces] use: each piece's base plus one per set of its walls."""
    frames = 0
    for value in ini.get("TFWallPieces", {}).values():
        nums = [int(n) for n in value.split(",")]
        frames = max(frames, nums[1] + (1 << (len(nums) - 2)) - 1)
    return frames


def civilian_frames(ini):
    """The number of building art frames a map's [TFCivilians] use: each one's first frame, its phases twice, then the
    garrisoned pictures [TFGarrisons] gives it. A building drawn from object art ([TFObjectArt]) uses none."""
    frames = 0
    garrisons = ini.get("TFGarrisons", {})
    for key, value in ini.get("TFCivilians", {}).items():
        if key in ini.get("TFObjectArt", {}):
            continue
        nums = [int(n) for n in value.split(",")]
        phases = nums[6] if len(nums) == 8 else 1
        held = garrisons.get(key, "0,0").split(",")
        frames = max(frames, nums[1] + 2 * phases + int(held[1] if len(held) > 1 else 0))
    return frames


def write_bridge_tiles(addon, pack):
    """The fallen-bridge, collapsed-cliff, ice and fallen-wall art of every map in the add-on, listed in the mod's tileset
    XMLs (the launcher reads the mod's tileset lists, the add-on holds the art)."""
    blocks = {}
    for f in sorted(os.listdir(os.path.join(pack, "CCDATA"))):
        if not re.fullmatch(addon.key + r"\d+\.INI", f):
            continue
        ini = ts_map.parse_ini(open(os.path.join(pack, "CCDATA", f), encoding="latin-1").read())
        theatre = ini["Map"]["Theater"].upper()
        blocks.setdefault(theatre, "")
        for art, frames in ((ini.get("TFBridgeArt", {}).get("Name"), len(ini.get("TFBridges", {}))),
                            (ini.get("TFCliffArt", {}).get("Name"), len(ini.get("TFCliffs", {}))),
                            (ini.get("TFIceArt", {}).get("Name"), 16 if "TFIce" in ini else 0),
                            (ini.get("TFWallArt", {}).get("Name"), wall_frames(ini)),
                            (ini.get("TFCivilianArt", {}).get("Name"), civilian_frames(ini))):
            if art and frames:
                for name, _first, count in art_banks(art, frames):
                    blocks[theatre] += tile_entries(name, count)
    for theatre in ("TEMPERATE", "SNOW"):
        xml = os.path.join(MOD, f"Data/XML/TILESETS/RA_TERRAIN_{theatre}.XML")
        with open(xml, encoding="utf-8", newline="") as f:
            text = f.read()
        marker = f"\t\t\t<!-- TF_{addon.tag}_BRIDGES BEGIN -->\n", f"\t\t\t<!-- TF_{addon.tag}_BRIDGES END -->\n"
        text = td_official_splice(text, blocks.get(theatre, ""), marker[0], marker[1], "</Tiles>")
        with open(xml, "w", encoding="utf-8", newline="") as f:
            f.write(text)


def ra2_extras(install, pack):
    """RA2 Theatres' art and sound beyond its maps', in the add-on: the tech buildings' object art the maps name in
    [TFObjectArt], once per RA2 theatre, and the garrison flashes and shot sound (docs/ra2-theatres.md)."""
    import r2_pack_garrison_fx as garrison_fx
    srgb = os.path.join(pack, "Data/ART/TEXTURES/SRGB/RED_ALERT")
    wanted = {}
    for f in sorted(os.listdir(os.path.join(pack, "CCDATA"))):
        if f.endswith(".INI") and f.startswith("TFR2"):
            ini = ts_map.parse_ini(open(os.path.join(pack, "CCDATA", f), encoding="latin-1").read())
            theatre = ini.get("TFClimate", {}).get("Name", "")
            for key, name in ini.get("TFObjectArt", {}).items():
                wanted[name] = (ini["TFCivilianNames"][key][3:], theatre)
    folder = os.path.join(srgb, "STRUCTURES")
    os.makedirs(folder, exist_ok=True)
    for f in os.listdir(folder):
        if f.upper()[:-4] not in wanted:
            os.remove(os.path.join(folder, f))
    arts = {}
    for name, (type_name, theatre) in sorted(wanted.items()):
        art = arts.setdefault(theatre, picture_mod.Art(install, theatre))
        body = picture_mod.bake_building(art, type_name, picture_mod.owner_palette(art), 0, 0)
        write_zip(os.path.join(folder, name + ".ZIP"), name.lower(), picture_mod.sheets(body)[1])
    os.makedirs(os.path.join(srgb, "VFX"), exist_ok=True)
    pal = install.palette("ANIM.PAL")
    for shp, name in garrison_fx.FLASHES:
        write_zip(os.path.join(srgb, "VFX", name + ".ZIP"), name.lower(), garrison_fx.flash_frames(install, shp, pal))
    for sample in garrison_fx.SOUNDS:
        garrison_fx.write_sound(install, sample, os.path.join(pack, "Data/AUDIO", f"TF{sample.upper()}.WAV"))


def write_ra2_extras_lists(pack):
    """The add-on's object art and flashes in the mod's RA_STRUCTURES.XML and RA_VFX.XML, identical sets drawn from one
    ZIP, and its sound event in the mod's SFXEVENTSNONLOCALIZED.XML."""
    import r2_pack_garrison_fx as garrison_fx
    srgb = os.path.join(pack, "Data/ART/TEXTURES/SRGB/RED_ALERT")
    for kind in ("STRUCTURES", "VFX"):
        folder = os.path.join(srgb, kind)
        seen, block = {}, ""
        for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            with zipfile.ZipFile(os.path.join(folder, f)) as z:
                members = sorted(n for n in z.namelist() if n.endswith(".tga"))
                content = tuple(z.read(n) for n in members)
            name = f[:-4]
            source = seen.setdefault(content, name)
            block += "".join(
                f"\t\t\t<Tile>\n\t\t\t\t<Key>\n\t\t\t\t\t<Name>{name}</Name>\n\t\t\t\t\t<Shape>{s}</Shape>\n"
                f"\t\t\t\t</Key>\n\t\t\t\t<Value>\n\t\t\t\t\t<Frames>\n\t\t\t\t\t\t<Frame>{source.lower()}\\"
                f"{source.lower()}-{s:04d}.tga</Frame>\n\t\t\t\t\t</Frames>\n\t\t\t\t</Value>\n\t\t\t</Tile>\n"
                for s in range(len(members)))
        xml = os.path.join(MOD, f"Data/XML/TILESETS/RA_{kind}.XML")
        with open(xml, encoding="utf-8", newline="") as f:
            text = f.read()
        text = td_official_splice(text, block, "\t\t\t<!-- TF_RA2_ADDON BEGIN -->\n", "\t\t\t<!-- TF_RA2_ADDON END -->\n",
                                  "</Tiles>")
        with open(xml, "w", encoding="utf-8", newline="") as f:
            f.write(text)
    xml = os.path.join(MOD, "Data/XML/AUDIO/SFXEVENTSNONLOCALIZED.XML")
    with open(xml, encoding="utf-8", newline="") as f:
        text = f.read()
    text = td_official_splice(text, garrison_fx.sound_events(), "  <!-- TF_RA2_ADDON BEGIN -->\n",
                              "  <!-- TF_RA2_ADDON END -->\n", "</SFXEvents>")
    with open(xml, "w", encoding="utf-8", newline="") as f:
        f.write(text)


def entry(addon, number, info):
    _, _, ambient = addon.climates[info["climate"]]
    climate = addon.climate_id(info["climate"])
    players = max(2, len(info["starts"]))
    tag = addon.tag
    return (f'\t<Instance Name="Mobius_Red_Alert_Multiplayer_{number}_Map" Variant="Mobius_Red_Alert_Multiplayer_Base">\n'
            f"\t\t<MaxPlayers>{players}</MaxPlayers>\n"
            f"\t\t<LocationNameTextID> TEXT_TF_{tag}_MAP_{number} </LocationNameTextID>\n"
            f'\t\t<LocationDescriptionTextID network="client"> TEXT_TF_{tag}_MAP_{number} </LocationDescriptionTextID>\n'
            f"\t\t<Mission>{number}</Mission>\n"
            f'\t\t<JSONDataText> {{ "cnc_climate_text_id" : "{climate}", "cnc_size_value" : '
            f'{info["width"] * info["height"]}, "cnc_size_text_id" : "TEXT_TF_{tag}_SIZE_{info["width"]}X{info["height"]}" }} '
            "</JSONDataText>\n"
            f"\t\t<AmbientSFXEnvironmentName> {ambient} </AmbientSFXEnvironmentName>\n"
            "\t\t<AmbientMusicEventName> MUS_RA_MULTIPLAYER_MODE </AmbientMusicEventName>\n"
            "\t</Instance>\n")


def preview(number, info):
    """Preview data on the 128-wide grid the lobby reads; a 256-grid map is described at half scale."""
    scale = 2 if info["grid"] == 256 else 1
    starts = []
    for cell in info["starts"]:
        x, y = cell % info["grid"], cell // info["grid"]
        starts.append((y // scale) * 128 + x // scale)
    waypoints = "".join(f"\n\t\t\t\t\t<Entry>{c}</Entry>" for c in starts)
    return (f'\t\t\t<INIData Name="MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP">\n'
            f"\t\t\t\t<MapTileX>{info['mapx'] // scale}</MapTileX>\n\t\t\t\t<MapTileY>{info['mapy'] // scale}</MapTileY>\n"
            f"\t\t\t\t<MapTileWidth>{math.ceil(info['width'] / scale)}</MapTileWidth>\n"
            f"\t\t\t\t<MapTileHeight>{math.ceil(info['height'] / scale)}</MapTileHeight>\n"
            f"\t\t\t\t<Theater>{info['theatre']}</Theater>\n"
            f"\t\t\t\t<Waypoints>{waypoints}\n\t\t\t\t</Waypoints>\n\t\t\t</INIData>\n")


def td_official_splice(text, block, begin, end, anchor):
    """Replaces the marked block, or inserts it before anchor on the first run, in the text's own line endings."""
    nl = "\r\n" if "\r\n" in text else "\n"
    block, begin, end = (x.replace("\r\n", "\n").replace("\n", nl) for x in (block, begin, end))
    if begin in text:
        a = text.index(begin)
        b = text.index(end, a) + len(end)
        return text[:a] + begin + block + end + text[b:]
    at = text.index(anchor)
    return text[:at] + begin + block + end + text[at:]


def write_strings(addon, listed):
    """The add-on's map names, sizes and theatre names in the mod's ModText.csv."""
    tag = addon.tag
    rows = [csv_row(addon.climate_id(theatre), label) for theatre, (_, label, _) in addon.climates.items()]
    sizes = sorted({(info["width"], info["height"]) for _, info in listed.values()})
    rows += [csv_row(f"TEXT_TF_{tag}_SIZE_{w}X{h}", f"{w} x {h}") for w, h in sizes]
    rows += [csv_row(f"TEXT_TF_{tag}_MAP_{n}", name.replace('"', "'")) for n, (name, _) in sorted(listed.items())]
    rows += [csv_row(f"TEXT_STRUCTURE_{t}", text.replace('"', "'")) for t, text in sorted(building_names(addon).items())]
    write_text(addon, rows)


def building_names(addon):
    """{launcher type name: display name} of every building the add-on's maps place, in the game's own words."""
    if addon.game is not ts_map.RA2:
        return {}
    install = addon.install()
    rules = ts_map.parse_ini(install.file(addon.game.rules).decode("latin-1"))
    names = {}
    for section, entries in rules.items():
        ui = entries.get("UIName")
        if ui and any(entries.get(k, "").lower() == "yes" for k in addon.game.live_buildings or ()):
            names[civilian_type(section)] = install.string(ui) or section
    return names


def write_buildables(addon):
    """An RABUILDABLES.XML entry per building the add-on's maps place, naming it by its TEXT_STRUCTURE_ string: the
    launcher's tooltip reads the object's name from here."""
    path = os.path.join(MOD, "Data/XML/OBJECTS/UNITS/RABUILDABLES.XML")
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    block = "".join(f'\t<ObjectTypeClass Name="RA_{t}" Classification="CNCBuildableObject" CanInstantiate="False">\n'
                    f"\t\t<CNCEncyclopediaComponent>\n\t\t\t<ObjectNameTextID>TEXT_STRUCTURE_{t}</ObjectNameTextID>\n"
                    "\t\t\t<ObjectDescriptionTextID>TEXT_STRUCTURE_RA_CIVILIAN_DESC</ObjectDescriptionTextID>\n"
                    "\t\t</CNCEncyclopediaComponent>\n\t</ObjectTypeClass>\n" for t in sorted(building_names(addon)))
    begin, end = f"\t<!-- TF_{addon.tag}_BUILDINGS BEGIN -->\n", f"\t<!-- TF_{addon.tag}_BUILDINGS END -->\n"
    if block or begin in text:
        text = td_official_splice(text, block, begin, end, "</ObjectTypeList>")
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)


def csv_row(text_id, english):
    return f'"{text_id}",,,"{english}"' + "," * 19


def write_text(addon, rows):
    """Splices an add-on's map strings into ModText.csv."""
    splice_text(addon.text_begin, addon.text_end, rows)


def splice_text(text_begin, text_end, rows):
    """Puts `rows` between the text_begin and text_end marker rows of ModText.csv (UTF-16 with a BOM), adding the
    block at the end the first time, in the line ending of the file's first row."""
    path = os.path.join(MOD, "Data/ModText.csv")
    with open(path, "rb") as f:
        text = f.read().decode("utf-16")
    nl = "\r\n" if text.split("\n", 1)[0].endswith("\r") else "\n"
    lines = text.replace("\r\n", "\n").split("\n")
    begin = next((i for i, line in enumerate(lines) if line.startswith(f'"{text_begin}"')), None)
    block = [csv_row(text_begin, "")] + rows + [csv_row(text_end, "")]
    if begin is not None:
        end = next(i for i, line in enumerate(lines) if line.startswith(f'"{text_end}"'))
        lines[begin:end + 1] = block
    else:
        while lines and lines[-1] == "":
            lines.pop()
        lines += block + [""]
    with open(path, "wb") as f:
        f.write(nl.join(lines).encode("utf-16"))


TIB_VARIANTS = 8        # redalert/tf_ts_maps.cpp picks one per cell
TIB_POINTS = ((32, 32), (96, 96))   # TS's density, two clumps a cell, on a lattice that repeats with RA's grid


def tiberium_frame(art, pal, images, stage, seed, scale, cell=128, canvas=320):
    """One RA cell of a game's Tiberium, ore or gems at a growth stage: a clump of its type's images on each of the
    cell's TIB_POINTS, scaled from the game's screen and nudged so neighbours don't line up."""
    rng = np.random.default_rng(seed)
    full = Image.new("RGBA", (canvas, canvas))
    margin = (canvas - cell) // 2
    for px, py in TIB_POINTS:
        cw, ch, frames = art.shp(f"{images}{int(rng.integers(1, 13)):02d}")
        px, py = px + int(rng.integers(-14, 15)), py + int(rng.integers(-10, 11))
        bx, by, bw, bh, _ = frames[11]
        if bw and bh:
            px -= round((bx + bw / 2 - cw / 2) * scale)
            py -= round((by + bh / 2 - ch / 2) * scale)
        for frame, shadow in ((frames[stage + 12], True), (frames[stage], False)):
            x, y, w, h, pix = frame
            if not (w and h):
                continue
            small = np.zeros((ch, cw, 4), np.uint8)
            idx = np.frombuffer(pix, np.uint8).reshape(h, w)
            m_ = idx > 0
            region = small[y:y + h, x:x + w]
            if shadow:
                region[m_] = (0, 0, 0, 110)
            else:
                region[m_, :3] = pal[idx[m_]]
                region[m_, 3] = 255
            img = Image.fromarray(small, "RGBA").resize((round(cw * scale), round(ch * scale)), Image.LANCZOS)
            full.alpha_composite(img, (margin + px - img.width // 2, margin + py - img.height // 2))
    return full


def _put(z, name, data):
    """Writes a ZIP member with a fixed date, so the same art makes the same archive."""
    info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    info.compress_type = zipfile.ZIP_DEFLATED
    z.writestr(info, data)


def tiberium_art(addon, install):
    """The game's Tiberium, ore and gems as the mod's overlay art (TIBTS, TIBTSBLUE, RA2ORE, RA2GEMS): 12 growth
    stages for each of TIB_VARIANTS layouts, frame = stage + 12 * variant."""
    canvas = 320
    shapes = 12 * TIB_VARIANTS
    scale = 128 / addon.game.ra_cell_px
    for theatre, folder in (("TEMPERATE", "TEMPERATE"), ("SNOW", "SNOW")):
        art = picture_mod.Art(install, theatre)
        for colour, name, images in addon.tiberium:
            pal = art.tiberium_palette(colour) if colour in picture_mod.TIB_HUE else art.game_palette()
            out = os.path.join(MOD, "Data/ART/TEXTURES/SRGB/RED_ALERT/TERRAIN", folder, name + ".ZIP")
            with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
                for v in range(TIB_VARIANTS):
                    for stage in range(12):
                        full = tiberium_frame(art, pal, images, stage, v * 7919 + 17, scale)
                        box = full.getbbox() or (0, 0, 1, 1)
                        buf = io.BytesIO()
                        full.crop(box).save(buf, "TGA")
                        stem = f"{name.lower()}-{stage + 12 * v:04d}"
                        _put(z, stem + ".tga", buf.getvalue())
                        _put(z, stem + ".meta", json.dumps({"size": [canvas, canvas], "crop": list(box)}))
            tiles = tile_entries(name, shapes)
            xml = os.path.join(MOD, f"Data/XML/TILESETS/RA_TERRAIN_{folder}.XML")
            with open(xml, encoding="utf-8", newline="") as f:
                text = f.read()
            marker = (f"\t\t\t<!-- TF_{addon.tag}_TIBERIUM {name} BEGIN -->\n",
                      f"\t\t\t<!-- TF_{addon.tag}_TIBERIUM {name} END -->\n")
            text = td_official_splice(text, tiles, marker[0], marker[1], "</Tiles>")
            with open(xml, "w", encoding="utf-8", newline="") as f:
                f.write(text)


def pack_maps(addon, pack):
    """{entry number: [name, info]} of every map in the add-on, read from its map files."""
    listed = {}
    folder = os.path.join(pack, "CCDATA")
    for f in sorted(os.listdir(folder)):
        m = re.fullmatch(addon.key + r"(\d+)\.INI", f)
        if not m:
            continue
        ini = ts_map.parse_ini(open(os.path.join(folder, f), encoding="latin-1").read())
        grid = 256 if ini["Basic"].get("NewINIFormat") == "4" else 128
        info = {"theatre": ini["Map"]["Theater"].upper(), "climate": ini.get("TFClimate", {}).get("Name", ini["Map"]["Theater"].upper()), "width": int(ini["Map"]["Width"]),
                "height": int(ini["Map"]["Height"]), "mapx": int(ini["Map"]["X"]), "mapy": int(ini["Map"]["Y"]),
                "grid": grid, "starts": [int(v) for _k, v in sorted(ini.get("Waypoints", {}).items(), key=lambda kv: int(kv[0]))]}
        listed[int(m.group(1))] = [ini["Basic"]["Name"], info]
    return listed


def write_lists(addon, listed):
    """The add-on's entries in the mod's INSTANCES.XML and CNCMAPPREVIEWDATA.XML: the launcher reads the mod's copies,
    not an add-on's, so the mod lists the maps and the DLL turns a launch away while the add-on is off."""
    entries = "".join(entry(addon, n, info) for n, (name, info) in sorted(listed.items()))
    path = os.path.join(MOD, "Data/XML/INSTANCES.XML")
    with open(path, encoding="utf-8", newline="") as f:
        inst = f.read()
    inst = td_official_splice(inst, entries, addon.begin, addon.end, "\t<!-- TF_TD_MAPS BEGIN -->")
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(inst)
    path = os.path.join(MOD, "Data/XML/CNCMAPPREVIEWDATA.XML")
    with open(path, encoding="latin-1", newline="") as f:
        pv = f.read()
    pv = td_official_splice(pv, "".join(preview(n, info) for n, (_, info) in sorted(listed.items())),
                            addon.preview_begin, addon.preview_end, "\t\t</CNCMapPreviewData>")
    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(pv)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", choices=sorted(ADDONS), default="ts")
    ap.add_argument("--pack")
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--cell-px", type=int, default=32)
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--lists-only", action="store_true", help="rewrite the lists and strings from the add-on's maps")
    args = ap.parse_args()
    addon = ADDONS[args.game]
    pack = args.pack or os.path.join(REPO, "build", addon.title.replace(" ", "-"))
    install = addon.install()
    for sub in ("CCDATA", "Data/ART/TEXTURES/SRGB"):
        os.makedirs(os.path.join(pack, sub), exist_ok=True)
    with open(os.path.join(pack, "CCDATA", addon.marker), "w") as f:
        f.write(f"[{addon.title.replace(' ', '')}]\nVersion=1.0\n")
    with open(os.path.join(pack, "ccmod.json"), "w") as f:
        json.dump({"name": addon.title, "description": addon.description, "author": "gibbo101", "load_order": 2,
                   "version_high": 1, "version_low": 0, "game_type": "RA"}, f, indent=4)
    if not args.lists_only:
        tiberium_art(addon, install)
        header = read_member(os.path.join(GAME, "TEXTURES_SRGB.MEG"), THUMB)[:128]
        jobs = [(args.game, n, name, text, pack, args.cell_px, header) for n, name, text in addon.maps(install)
                if not args.only or name in args.only]
        with Pool(args.jobs) as pool:
            for number, name, info in pool.imap_unordered(build_one, jobs):
                print(f"{number}  {name:28} " + ("too big" if info is None else
                      f"{info['width']}x{info['height']} grid {info['grid']}  {info['tiles']} tiles  {info['counts']}"),
                      flush=True)
    listed = pack_maps(addon, pack)
    write_lists(addon, listed)
    write_strings(addon, listed)
    write_buildables(addon)
    write_bridge_tiles(addon, pack)
    if addon.game is ts_map.RA2:
        if not args.lists_only:
            ra2_extras(install, pack)
        write_ra2_extras_lists(pack)
    print(f"{len(listed)} maps listed")


if __name__ == "__main__":
    main()
