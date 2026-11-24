#!/usr/bin/env python3
"""Tiberian Sun's multiplayer maps as the TS Theatres add-on, listed in RA's Official list (docs/ts-theatres.md).

usage: ts_official_maps.py [--pack DIR] [--only "Map name" ...] [--cell-px N] [--jobs N]
Writes the add-on into DIR (default build/TS-Theatres): ccmod.json, the CCDATA marker, each map as
CCDATA/TFTS<n>.INI, its picture as tile patches in its own archive (Data/TS_TFTS<n>.MEG, which the DLL mounts) and its
lobby thumbnail. Writes the mod's side, between TF_TS_MAPS markers: the maps' Official-list entries in INSTANCES.XML,
their preview data in CNCMAPPREVIEWDATA.XML and their names in ModText.csv. TS's green and blue Tiberium art and tileset
entries go into the mod too. Entries are numbered from 1001 in name order; the DLL's carrier plays TFTS<n>.INI.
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
import ts_map  # noqa: E402
import ts_map_picture as picture_mod  # noqa: E402
from meg_extract import read_member  # noqa: E402
import steam_library  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA")
GAME = str(steam_library.path("common/CnCRemastered/Data"))
FIRST = 1001
MAX_SIDE = 253
MARKER = "TSTHEATRES.INI"
BEGIN, END = "\t<!-- TF_TS_MAPS BEGIN -->\n", "\t<!-- TF_TS_MAPS END -->\n"
PREVIEW_BEGIN, PREVIEW_END = "\t\t\t<!-- TF_TS_MAPS BEGIN -->\n", "\t\t\t<!-- TF_TS_MAPS END -->\n"
TEXT_BEGIN, TEXT_END = "// TF_TS_MAPS BEGIN", "// TF_TS_MAPS END"
CLIMATE = {"TEMPERATE": ("TEXT_TF_CLIMATE_TS_TEMPERATE", "TS Temperate", "Ambient_Temperate_Day"),
           "SNOW": ("TEXT_TF_CLIMATE_TS_SNOW", "TS Snow", "Ambient_Arctic_Day")}
THUMB = "DATA\\ART\\TEXTURES\\SRGB\\MOBIUS_RED_ALERT_MULTIPLAYER_D6_MAP.DDS"


def ts_maps(install):
    """[(entry number, map name, map text)] of TS's multiplayer maps, numbered in name order."""
    maps = install.maps()
    return [(FIRST + i, name, maps[name]) for i, name in enumerate(sorted(maps, key=str.lower))]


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
    sec("Map", [("Theater", conv.theatre), ("X", conv.mapx), ("Y", conv.mapy), ("Width", conv.width),
                ("Height", conv.height)])
    for name in ("SMUDGE", "CellTriggers", "TeamTypes", "INFANTRY", "Base", "UNITS", "AIRCRAFT", "SHIPS", "Trigs",
                 "STRUCTURES", "TERRAIN"):
        sec(name, [])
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


def thumbnail(conv, header):
    """The lobby thumbnail: the map's playable bounds stretched over 512 by 512, DXT5 like the base game's."""
    img = conv.crop.convert("RGB").resize((512, 512), Image.LANCZOS)
    return header + dds_dxt5.encode_with_mips(img, 10)


def build_one(job):
    number, name, text, pack, cell_px, header = job
    install = ts_map.TsInstall()
    tsmap = ts_map.TsMap(text)
    w, h = picture_mod.ra_size(tsmap)
    if max(w, h) > MAX_SIDE:
        return number, name, None
    grid = 128 if max(w, h) <= 126 else 256
    conv = picture_mod.convert(tsmap, ts_map.Tileset(install, tsmap.theatre), picture_mod.Art(install, tsmap.theatre),
                               install.overlay_names(), grid)
    key = f"TFTS{number}"
    art_name = f"TFSPAN{number}"
    with open(os.path.join(pack, "CCDATA", key + ".INI"), "w", encoding="latin-1", newline="") as f:
        f.write(map_ini(conv, name, art_name))
    bridge_art(conv, pack, art_name)
    cell_art(conv, pack, art_name.replace("TFSPAN", "TFCLIFF"), conv.cliff_art)
    ice_art(conv, pack, art_name.replace("TFSPAN", "TFICE"))
    patches = tile_patches.files(key, picture_mod.picture(conv, cell_px), cell_px)
    tiles = sum(1 for name in patches if name.endswith(".DDS"))
    meg_build.write(os.path.join(pack, "Data", f"TS_{key}.MEG"), patches)
    with open(os.path.join(pack, "Data/ART/TEXTURES/SRGB", f"MOBIUS_RED_ALERT_MULTIPLAYER_{number}_MAP.DDS"), "wb") as f:
        f.write(thumbnail(conv, header))
    info = {"theatre": conv.theatre, "width": conv.width, "height": conv.height, "mapx": conv.mapx,
            "mapy": conv.mapy, "grid": grid, "starts": conv.starts, "tiles": tiles, "counts": conv.counts}
    return number, name, info


def cell_art(conv, pack, art_name, cells):
    """A map's one-cell art frames (PIL images, one per frame) as <art_name>.ZIP in the add-on's theatre folder; none
    removes it."""
    folder = os.path.join(pack, "Data/ART/TEXTURES/SRGB/RED_ALERT/TERRAIN", conv.theatre)
    path = os.path.join(folder, art_name + ".ZIP")
    if not cells:
        if os.path.exists(path):
            os.remove(path)
        return
    os.makedirs(folder, exist_ok=True)
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for i, cell in enumerate(cells):
            buf = io.BytesIO()
            cell.convert("RGBA").resize((128, 128), Image.LANCZOS).save(buf, "TGA")
            stem = f"{art_name.lower()}-{i:04d}"
            z.writestr(stem + ".tga", buf.getvalue())
            z.writestr(stem + ".meta", json.dumps({"size": [128, 128], "crop": [0, 0, 128, 128]}))


def bridge_art(conv, pack, art_name):
    """A map's fallen-bridge art, one frame per bridge cell: the ground under the deck, from the picture drawn without
    bridges."""
    step = picture_mod.TS_PX
    cell_art(conv, pack, art_name, [conv.bare.crop((round(u * step), round(v * step), round((u + 1) * step),
                                                    round((v + 1) * step))) for u, v, _kind, _g in conv.spans])


def ice_art(conv, pack, art_name):
    """A map's cracked (frames 0-7) and broken (8-15) ice, from its ground drawn cracked and broken, in the add-on."""
    folder = os.path.join(pack, "Data/ART/TEXTURES/SRGB/RED_ALERT/TERRAIN", conv.theatre)
    path = os.path.join(folder, art_name + ".ZIP")
    if not conv.ice_art:
        if os.path.exists(path):
            os.remove(path)
        return
    os.makedirs(folder, exist_ok=True)
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for i, cell in enumerate(conv.ice_art):
            buf = io.BytesIO()
            cell.convert("RGBA").resize((64, 64), Image.LANCZOS).save(buf, "TGA")
            stem = f"{art_name.lower()}-{i:04d}"
            z.writestr(stem + ".tga", buf.getvalue())
            z.writestr(stem + ".meta", json.dumps({"size": [64, 64], "crop": [0, 0, 64, 64]}))


def tile_entries(name, frames):
    """Tileset XML <Tile> entries for art `name`: shapes 0 to frames - 1, from <name>.ZIP's <name>-NNNN.tga."""
    return "".join(
        f"\t\t\t<Tile>\n\t\t\t\t<Key>\n\t\t\t\t\t<Name>{name}</Name>\n\t\t\t\t\t<Shape>{s}</Shape>\n"
        f"\t\t\t\t</Key>\n\t\t\t\t<Value>\n\t\t\t\t\t<Frames>\n\t\t\t\t\t\t<Frame>{name.lower()}\\"
        f"{name.lower()}-{s:04d}.tga</Frame>\n\t\t\t\t\t</Frames>\n\t\t\t\t</Value>\n\t\t\t</Tile>\n"
        for s in range(frames))


def write_bridge_tiles(pack):
    """The fallen-bridge, collapsed-cliff and ice art of every map in the add-on, listed in the mod's tileset XMLs (the
    launcher reads the mod's tileset lists, the add-on holds the art)."""
    blocks = {}
    for f in sorted(os.listdir(os.path.join(pack, "CCDATA"))):
        if not re.fullmatch(r"TFTS\d+\.INI", f):
            continue
        ini = ts_map.parse_ini(open(os.path.join(pack, "CCDATA", f), encoding="latin-1").read())
        theatre = ini["Map"]["Theater"].upper()
        blocks.setdefault(theatre, "")
        for art, frames in ((ini.get("TFBridgeArt", {}).get("Name"), len(ini.get("TFBridges", {}))),
                            (ini.get("TFCliffArt", {}).get("Name"), len(ini.get("TFCliffs", {}))),
                            (ini.get("TFIceArt", {}).get("Name"), 16 if "TFIce" in ini else 0)):
            if art and frames:
                blocks[theatre] += tile_entries(art, frames)
    for theatre in ("TEMPERATE", "SNOW"):
        xml = os.path.join(MOD, f"Data/XML/TILESETS/RA_TERRAIN_{theatre}.XML")
        with open(xml, encoding="utf-8", newline="") as f:
            text = f.read()
        marker = "\t\t\t<!-- TF_TS_BRIDGES BEGIN -->\n", "\t\t\t<!-- TF_TS_BRIDGES END -->\n"
        text = td_official_splice(text, blocks.get(theatre, ""), marker[0], marker[1], "</Tiles>")
        with open(xml, "w", encoding="utf-8", newline="") as f:
            f.write(text)


def entry(number, name, info):
    climate, _, ambient = CLIMATE[info["theatre"]]
    players = max(2, len(info["starts"]))
    return (f'\t<Instance Name="Mobius_Red_Alert_Multiplayer_{number}_Map" Variant="Mobius_Red_Alert_Multiplayer_Base">\n'
            f"\t\t<MaxPlayers>{players}</MaxPlayers>\n"
            f"\t\t<LocationNameTextID> TEXT_TF_TS_MAP_{number} </LocationNameTextID>\n"
            f'\t\t<LocationDescriptionTextID network="client"> TEXT_TF_TS_MAP_{number} </LocationDescriptionTextID>\n'
            f"\t\t<Mission>{number}</Mission>\n"
            f'\t\t<JSONDataText> {{ "cnc_climate_text_id" : "{climate}", "cnc_size_value" : '
            f'{info["width"] * info["height"]}, "cnc_size_text_id" : "TEXT_TF_TS_SIZE_{info["width"]}X{info["height"]}" }} '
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


def write_strings(listed):
    """The TS maps' names, sizes and theatre names in the mod's ModText.csv."""
    rows = [csv_row(cid, text) for cid, text, _ in CLIMATE.values()]
    sizes = sorted({(info["width"], info["height"]) for _, info in listed.values()})
    rows += [csv_row(f"TEXT_TF_TS_SIZE_{w}X{h}", f"{w} x {h}") for w, h in sizes]
    rows += [csv_row(f"TEXT_TF_TS_MAP_{n}", name.replace('"', "'")) for n, (name, _) in sorted(listed.items())]
    write_text(rows)


def csv_row(text_id, english):
    return f'"{text_id}",,,"{english}"' + "," * 19


def write_text(rows):
    """Splices the TS map strings into ModText.csv (UTF-16 with a BOM, CRLF)."""
    path = os.path.join(MOD, "Data/ModText.csv")
    with open(path, "rb") as f:
        text = f.read().decode("utf-16")
    lines = text.split("\r\n")
    begin = next((i for i, l in enumerate(lines) if l.startswith(f'"{TEXT_BEGIN}"')), None)
    block = [csv_row(TEXT_BEGIN, "")] + rows + [csv_row(TEXT_END, "")]
    if begin is not None:
        end = next(i for i, l in enumerate(lines) if l.startswith(f'"{TEXT_END}"'))
        lines[begin:end + 1] = block
    else:
        while lines and lines[-1] == "":
            lines.pop()
        lines += block + [""]
    with open(path, "wb") as f:
        f.write("\r\n".join(lines).encode("utf-16"))


TIB_VARIANTS = 8        # redalert/tf_ts_maps.cpp picks one per cell
TIB_POINTS = ((32, 32), (96, 96))   # TS's density, two clumps a cell, on a lattice that repeats with RA's grid


def tiberium_frame(art, pal, images, stage, seed, scale=3.7712, cell=128, canvas=320):
    """One RA cell of TS Tiberium at a growth stage: a TS crystal clump (one of its type's 12 images, with its
    shadow) at each of the cell's TIB_POINTS, nudged a little so neighbouring cells don't line up."""
    rng = np.random.default_rng(seed)
    full = Image.new("RGBA", (canvas, canvas))
    margin = (canvas - cell) // 2
    for px, py in TIB_POINTS:
        cw, ch, frames = art.shp(f"{images}{int(rng.integers(1, 13)):02d}")
        px, py = px + int(rng.integers(-14, 15)), py + int(rng.integers(-10, 11))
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


def tiberium_art(install):
    """TS's Riparius (green, TIB01-12) and Cruentus (blue, TIB2_01-12), as the mod's TIBTS and TIBTSBLUE: 12 growth stages for each of
    TIB_VARIANTS layouts, frame = stage + 12 * variant."""
    canvas = 320
    shapes = 12 * TIB_VARIANTS
    for theatre, folder in (("TEMPERATE", "TEMPERATE"), ("SNOW", "SNOW")):
        art = picture_mod.Art(install, theatre)
        for colour, name, images in (("green", "TIBTS", "TIB"), ("blue", "TIBTSBLUE", "TIB2_")):
            pal = art.tiberium_palette(colour)
            out = os.path.join(MOD, "Data/ART/TEXTURES/SRGB/RED_ALERT/TERRAIN", folder, name + ".ZIP")
            with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
                for v in range(TIB_VARIANTS):
                    for stage in range(12):
                        full = tiberium_frame(art, pal, images, stage, seed=v * 7919 + 17)
                        box = full.getbbox() or (0, 0, 1, 1)
                        buf = io.BytesIO()
                        full.crop(box).save(buf, "TGA")
                        stem = f"{name.lower()}-{stage + 12 * v:04d}"
                        z.writestr(stem + ".tga", buf.getvalue())
                        z.writestr(stem + ".meta", json.dumps({"size": [canvas, canvas], "crop": list(box)}))
            tiles = tile_entries(name, shapes)
            xml = os.path.join(MOD, f"Data/XML/TILESETS/RA_TERRAIN_{folder}.XML")
            with open(xml, encoding="utf-8", newline="") as f:
                text = f.read()
            marker = f"\t\t\t<!-- TF_TS_TIBERIUM {name} BEGIN -->\n", f"\t\t\t<!-- TF_TS_TIBERIUM {name} END -->\n"
            text = td_official_splice(text, tiles, marker[0], marker[1], "</Tiles>")
            with open(xml, "w", encoding="utf-8", newline="") as f:
                f.write(text)


def pack_maps(pack):
    """{entry number: [name, info]} of every map in the add-on, read from its map files."""
    listed = {}
    folder = os.path.join(pack, "CCDATA")
    for f in sorted(os.listdir(folder)):
        m = re.fullmatch(r"TFTS(\d+)\.INI", f)
        if not m:
            continue
        ini = ts_map.parse_ini(open(os.path.join(folder, f), encoding="latin-1").read())
        grid = 256 if ini["Basic"].get("NewINIFormat") == "4" else 128
        info = {"theatre": ini["Map"]["Theater"].upper(), "width": int(ini["Map"]["Width"]),
                "height": int(ini["Map"]["Height"]), "mapx": int(ini["Map"]["X"]), "mapy": int(ini["Map"]["Y"]),
                "grid": grid, "starts": [int(v) for _k, v in sorted(ini.get("Waypoints", {}).items(), key=lambda kv: int(kv[0]))]}
        listed[int(m.group(1))] = [ini["Basic"]["Name"], info]
    return listed


def write_lists(listed):
    """The TS maps' entries in the mod's INSTANCES.XML and CNCMAPPREVIEWDATA.XML: the launcher reads the mod's copies,
    not an add-on's, so the mod lists the maps and the DLL turns a launch away while the add-on is off."""
    entries = "".join(entry(n, name, info) for n, (name, info) in sorted(listed.items()))
    path = os.path.join(MOD, "Data/XML/INSTANCES.XML")
    with open(path, encoding="utf-8", newline="") as f:
        inst = f.read()
    inst = td_official_splice(inst, entries, BEGIN, END, "\t<!-- TF_TD_MAPS BEGIN -->")
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(inst)
    path = os.path.join(MOD, "Data/XML/CNCMAPPREVIEWDATA.XML")
    with open(path, encoding="latin-1", newline="") as f:
        pv = f.read()
    pv = td_official_splice(pv, "".join(preview(n, info) for n, (_, info) in sorted(listed.items())),
                            PREVIEW_BEGIN, PREVIEW_END, "\t\t</CNCMapPreviewData>")
    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(pv)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pack", default=os.path.join(REPO, "build/TS-Theatres"))
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--cell-px", type=int, default=128)
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--lists-only", action="store_true", help="rewrite the lists and strings from the add-on's maps")
    args = ap.parse_args()
    install = ts_map.TsInstall()
    for sub in ("CCDATA", "Data/ART/TEXTURES/SRGB"):
        os.makedirs(os.path.join(args.pack, sub), exist_ok=True)
    with open(os.path.join(args.pack, "CCDATA", MARKER), "w") as f:
        f.write("[TSTheatres]\nVersion=1.0\n")
    with open(os.path.join(args.pack, "ccmod.json"), "w") as f:
        json.dump({"name": "TS Theatres", "description": "Tiberian Sun's multiplayer maps in their own theatres, "
                   "for Tiberian Factions.", "author": "gibbo101", "load_order": 2, "version_high": 1,
                   "version_low": 0, "game_type": "RA"}, f, indent=4)
    if args.lists_only:
        listed = pack_maps(args.pack)
        write_lists(listed)
        write_strings(listed)
        write_bridge_tiles(args.pack)
        return
    tiberium_art(install)
    header = read_member(os.path.join(GAME, "TEXTURES_SRGB.MEG"), THUMB)[:128]
    maps = ts_maps(install)
    jobs = [(n, name, text, args.pack, args.cell_px, header) for n, name, text in maps
            if not args.only or name in args.only]
    results = {}
    with Pool(args.jobs) as pool:
        for number, name, info in pool.imap_unordered(build_one, jobs):
            results[number] = (name, info)
            print(f"{number}  {name:28} " + ("too big" if info is None else
                  f"{info['width']}x{info['height']} grid {info['grid']}  {info['tiles']} tiles  {info['counts']}"),
                  flush=True)
    index_path = os.path.join(args.pack, "ts_maps.json")
    index = {}
    if os.path.exists(index_path):
        with open(index_path) as f:
            index = {int(k): v for k, v in json.load(f).items()}
    index.update({n: [name, info] for n, (name, info) in results.items()})
    with open(index_path, "w") as f:
        json.dump(index, f, indent=1)
    listed = {n: v for n, v in index.items() if v[1] is not None}
    listed = pack_maps(args.pack)
    write_lists(listed)
    write_strings(listed)
    write_bridge_tiles(args.pack)
    print(f"{len(listed)} maps listed")


if __name__ == "__main__":
    main()
