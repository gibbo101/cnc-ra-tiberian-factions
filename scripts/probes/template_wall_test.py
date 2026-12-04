#!/usr/bin/env python3
"""Builds the template-wall test overlay: TD desert's tileset copied under a new name and art root, its frames tinted
magenta, listed in a loose TILESETS.XML, with the desert theatre slot pointed at it (docs/theatres-ra-style.md).
With --new-names every tile is keyed TD + its name, which the probe DLL sends on the desert theatre.

Copy the overlay's Data/ over a deployed Vanilla_RA and play a TD desert map: tinted terrain means the launcher draws
template art from a new tileset and folder; a crash at RVA 0x56A539 means it doesn't.

License: GPL v3.
"""
import argparse
import io
import os
import re
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import meg_extract  # noqa: E402
import steam_library  # noqa: E402
import tile_patches  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DATA = steam_library.path("common/CnCRemastered/Data")
NEW_NAME = "TF_Terrain_Wall"
NEW_ROOT = "Tiberian_Factions\\Terrain\\Wall"
OLD_ROOT_MEG = "DATA\\ART\\TEXTURES\\SRGB\\TIBERIAN_DAWN\\TERRAIN\\DESERT\\"
TINT = np.array([255, 0, 255], dtype=np.float32)


def tinted(dds_bytes):
    """A frame recoloured 45% toward magenta, as a DXT1 DDS."""
    img = Image.open(io.BytesIO(dds_bytes)).convert("RGB")
    rgb = np.asarray(img, dtype=np.float32) * 0.55 + TINT * 0.45
    return tile_patches.dxt1_dds(Image.fromarray(rgb.clip(0, 255).astype(np.uint8)))


def convert(job):
    src_off, size, dst = job
    with open(os.path.join(DATA, "TEXTURES_TD_SRGB.MEG"), "rb") as f:
        f.seek(src_off)
        data = f.read(size)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write(tinted(data))


def build(out, new_names):
    data_out = os.path.join(out, "Data")
    config = os.path.join(DATA, "CONFIG.MEG")
    index = meg_extract.read_member(config, "DATA\\XML\\TILESETS.XML").decode("latin-1")
    index = index.replace("<File>Tilesets\\TD_Terrain_Desert.xml</File>",
                          "<File>Tilesets\\TD_Terrain_Desert.xml</File>\n"
                          f"\t<File>Tilesets\\{NEW_NAME}.xml</File>")
    desert = meg_extract.read_member(config, "DATA\\XML\\TILESETS\\TD_TERRAIN_DESERT.XML").decode("latin-1")
    desert = desert.replace('name="TD_Terrain_Desert"', f'name="{NEW_NAME}"')
    desert = desert.replace("<RootTexturePath>Tiberian_Dawn\\Terrain\\Desert</RootTexturePath>",
                            f"<RootTexturePath>{NEW_ROOT}</RootTexturePath>")
    if new_names:
        desert = re.sub(r"<Name>([^<]+)</Name>", r"<Name>TD\1</Name>", desert)
    constants_src = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA/Data/XML/GameConstants_Mod.xml")
    constants = open(constants_src, encoding="utf-8").read()
    constants, n = re.subn(r"<Tileset>TD_Terrain_Desert</Tileset>", f"<Tileset>{NEW_NAME}</Tileset>", constants)
    if n != 1 or NEW_NAME not in desert or NEW_NAME not in index:
        sys.exit("a stock file no longer has the expected text")
    for rel, text in (("XML/TILESETS.XML", index), (f"XML/TILESETS/{NEW_NAME.upper()}.XML", desert),
                      ("XML/GameConstants_Mod.xml", constants)):
        path = os.path.join(data_out, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="latin-1", newline="") as f:
            f.write(text)
    art = os.path.join(data_out, "ART/TEXTURES/SRGB", *NEW_ROOT.upper().split("\\"))
    jobs = [(off, size, os.path.join(art, *name[len(OLD_ROOT_MEG):].split("\\")))
            for name, (size, off) in meg_extract.member_index(os.path.join(DATA, "TEXTURES_TD_SRGB.MEG")).items()
            if name.startswith(OLD_ROOT_MEG)]
    with ProcessPoolExecutor(max_workers=4) as pool:
        list(pool.map(convert, jobs, chunksize=64))
    print(f"{len(jobs)} frames tinted into {art}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--new-names", action="store_true", help="key every tile as TD + its name, as the probe DLL sends")
    ap.add_argument("--out", default=os.path.join(REPO, "build/probes/template_wall"))
    args = ap.parse_args()
    build(args.out, args.new_names)
