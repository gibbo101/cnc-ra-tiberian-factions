#!/usr/bin/env python3
"""TS Multi-Missile cameos (the TS Missile Silo's special, SPC_TS_MULTIMISSILE).

- BuildIcon_SW_TSMULTI.tga: TS's MLTIICON special cameo ([MultiSpecial] SidebarImage=, CAMEO.PAL), flattened
  opaque (the launcher draws noise under transparent cameo pixels), in the mod's own tree.
- BuildIcon_SGN_TSMULTI.tga: the same with TS Nod's emblem, as cameo_badge_build lays one out.

Inputs (set TS_ART_DIR, or TS_RAW_DIR): MLTIICON.SHP and CAMEO.PAL, extracted by ts_rebuild_art.sh.

License: GPL v3.
"""
import os, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import asset_packs
import cameo_badge_build
import ts_shp

ART = os.environ.get("TS_ART_DIR")
RAW = os.environ.get("TS_RAW_DIR") or (f"{ART}/.raw" if ART else None)
if not RAW:
    raise SystemExit("set TS_ART_DIR (holding .raw/) or TS_RAW_DIR")
TS_NOD = 0x20


def main():
    cameo_pal = ts_shp.load_pal(f"{RAW}/CAMEO.PAL")
    (_, _), raw = ts_shp.decode_shp(f"{RAW}/MLTIICON.SHP")
    icon = ts_shp.frame_to_rgba(raw[0], cameo_pal, remap=None)
    flat = Image.new("RGBA", icon.size, (0, 0, 0, 255))
    flat.alpha_composite(icon)
    big = flat.resize((flat.width * 8, flat.height * 8), Image.NEAREST).resize((341, 256), Image.LANCZOS)
    asset_packs.save_classic_cameo(big, "BuildIcon_SW_TSMULTI")
    code = cameo_badge_build.badge_code(TS_NOD)
    asset_packs.save_classic_cameo(cameo_badge_build.badged(big.convert("RGBA"), TS_NOD),
                                   f"BuildIcon_S{code}_TSMULTI")


if __name__ == "__main__":
    main()
