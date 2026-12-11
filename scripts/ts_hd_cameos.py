#!/usr/bin/env python3
"""Install the HD sidebar cameos (resources/custom-art/ts-hd-cameos/BuildIcon_*.png, 341x256, from the HD
art chat) into the TS packs, then rebake every badged and locked variant from them.

Each PNG becomes BuildIcon_<name>.tga in the pack asset_packs.cameo_tga routes it to (TS-HD-Graphics-Pack, or
TS-Nod-Graphics-Pack for Nod's), where staging and the variant bakers read it.
The units the Dropship Bay delivers get its HD cameo as an inset, bottom right, above the sidebar's name band.
Superweapon cameos (BuildIcon_SW_*) belong to the mod, so they replace the mod's own file, and their TS badge
copies (BuildIcon_S<code>_*, SPECIAL_TS_BADGES) are rebaked. Run this after any TS packer that writes those cameos.

Usage: ts_hd_cameos.py
License: GPL v3.
"""
import glob
import json
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import asset_packs  # noqa: E402
import cameo_badge_build  # noqa: E402
import ts_mk2_cooldown_cameos  # noqa: E402

SRC = os.path.join(asset_packs.REPO, "resources", "custom-art", "ts-hd-cameos")
BAY_DELIVERED = {"BuildIcon_TS_MammothMk2", "BuildIcon_TS_MechDivision", "BuildIcon_TS_MammothMk1Pair"}
BAY_ICON = "BuildIcon_TS_Drop"
NAME_BAND_TOP = 195  # the launcher's name band covers the cameo below this row (UI_SIDEBAR_CONSTRUCTIONENTRY.BUI)
INSET = (100, 75)
# TS superweapons and the TS badges each one takes (TF_Apply_Special_Badge); unlisted ones take TS GDI's.
SPECIAL_TS_BADGES = {"TSEMP": (0x10, 0x30), "TSHUNT": (0x10, 0x30), "TSSCAN": (0x10,), "TSNSCAN": (0x20,)}


def users(icons):
    """The IniNames whose sidebar entry shows one of these cameos."""
    plain = json.loads(cameo_badge_build.ICON_MAP.read_text(encoding="utf-8"))
    return sorted(e[3:] for e, icon in cameo_badge_build.pristine_sources(plain).items() if icon in icons)


def bay_badge(img):
    """The Dropship Bay's cameo in a gold frame, laid in the bottom-right corner above the name band."""
    w, h = INSET
    badge = Image.new("RGBA", (w + 6, h + 6))
    draw = ImageDraw.Draw(badge)
    draw.rectangle([0, 0, w + 5, h + 5], fill=(20, 18, 10, 255))
    draw.rectangle([1, 1, w + 4, h + 4], fill=(212, 170, 60, 255))
    bay = Image.open(os.path.join(SRC, f"{BAY_ICON}.png")).convert("RGBA").resize((w, h), Image.LANCZOS)
    badge.paste(bay, (3, 3))
    img.alpha_composite(badge, (img.width - badge.width - 6, NAME_BAND_TOP - badge.height - 4))
    return img


def ts_badge(img, stem):
    """Rebake a superweapon's TS badge copies: S<code>_ for each TS badge it takes (SPECIAL_TS_BADGES), else the
    TS GDI copy if it has one."""
    rest = stem[len("BuildIcon_SW_"):]
    for mask in SPECIAL_TS_BADGES.get(rest, (0x10,)):
        out = asset_packs.cameo_tga(f"BuildIcon_S{cameo_badge_build.badge_code(mask)}_{rest}")
        if rest in SPECIAL_TS_BADGES or os.path.exists(out):
            cameo_badge_build.badged(img, mask).save(out)


def main():
    icons = set()
    for png in sorted(glob.glob(os.path.join(SRC, "BuildIcon_*.png"))):
        stem = os.path.splitext(os.path.basename(png))[0]
        img = Image.open(png).convert("RGBA")
        if img.size != (341, 256):
            sys.exit(f"{stem}: {img.size[0]}x{img.size[1]}, a cameo is 341x256")
        if stem in BAY_DELIVERED:
            img = bay_badge(img)
        img.save(asset_packs.cameo_tga(stem))
        if stem.startswith("BuildIcon_SW_"):
            ts_badge(img, stem)
        icons.add(stem)
    print(f"installed {len(icons)} HD cameos")
    inis = users(icons)
    cameo_badge_build.main(inis)
    if any(icon in icons for icon, _ in ts_mk2_cooldown_cameos.LOCKED.values()):
        ts_mk2_cooldown_cameos.bake_locked()


if __name__ == "__main__":
    main()
