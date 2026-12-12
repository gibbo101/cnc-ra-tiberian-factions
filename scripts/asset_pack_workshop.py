#!/usr/bin/env python3
"""Prepare the Workshop asset-pack items for upload: their folders, uploader manifests and previews.

Usage:  asset_pack_workshop.py [--beta] [ITEM ...]      (no items: every item in asset_packs.items)

For each item (a Workshop pack for one game: <mod>, or <mod>-TD for Tiberian Dawn):
  dist/asset-pack-uploads/<Item>/<Item>/     the mod as scripts/workshop_packs.py builds it, inside a named
                                             subfolder, the layout the game's Workshop scanner needs for the
                                             item to show in the in-game mod list
  tools/workshop-uploader/packs/<Item>.json  the uploader manifest: title, BBCode description from the item's
                                             README, the game's tags and the upload folder. A manifest that
                                             exists keeps its publishedfileid and visibility; a new one starts
                                             Private (2), to be promoted after a self-test.
  tools/workshop-uploader/packs/<Item>.jpg   the preview, under the uploader's 1 MB limit: the pack's
                                             in-game shot from resources/workshop-previews/<mod>.jpg, or else
                                             its art tiled under its name.

--beta prepares each item's friends-only test twin, <Item>-BETA: the same pack under its own Workshop item, named
"... BETA" in the Mods list and on its page, always Friends Only (1), for testing with the beta mod.

Publish one with:  cd tools/workshop-uploader && dotnet run --no-build -- packs/<Item>.json "change note"

License: GPL v3.
"""
import io
import json
import os
import re
import sys
import zipfile

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import asset_packs as A  # noqa: E402
import ea_guidelines_check as guidelines  # noqa: E402
import workshop_packs as W  # noqa: E402

UPLOADS = os.path.join(A.REPO, "dist", "asset-pack-uploads")
MANIFESTS = os.path.join(A.REPO, "tools", "workshop-uploader", "packs")
SHOTS = os.path.join(A.REPO, "resources", "workshop-previews")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
BETA = " BETA"
BETA_NOTE = ("[b]The test build of this pack,[/b] for friends playing Tiberian Factions BETA. Untick the public pack while "
             "this one is on: only one can be on at a time.\n\n")
FONT_REGULAR = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
SIZE = 1200
BG = (18, 22, 18)
GREEN = (92, 200, 92)
GREY = (190, 196, 190)
DESCRIPTION_LIMIT = 8000
TAGS = {"RA": ["RA", "RedAlertMod"], "TD": ["TD", "TiberianDawnMod"]}


def stage(item, mod, host):
    folder = os.path.join(UPLOADS, item, item)
    W.build(mod, folder, host)
    return folder, os.path.relpath(os.path.join(UPLOADS, item), MANIFESTS)


def inline(text):
    """Markdown links, bold and code spans as BBCode."""
    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r"[url=\2]\1[/url]", text)
    text = re.sub(r"\*\*(.+?)\*\*", r"[b]\1[/b]", text)
    return re.sub(r"`([^`]+)`", r"\1", text)


def bbcode(readme):
    """The item's README.md as a Workshop description."""
    out, in_list, in_code = [], None, False
    for line in readme.splitlines():
        if line.strip() == "```":
            out.append("[/code]" if in_code else "[code]")
            in_code = not in_code
            continue
        if in_code:
            out.append(line)
            continue
        bullet = re.match(r"(\d+\.|-) (.*)", line)
        if bullet:
            kind = "olist" if bullet.group(1)[0].isdigit() else "list"
            if in_list != kind:
                if in_list:
                    out.append(f"[/{in_list}]")
                out.append(f"[{kind}]")
                in_list = kind
            out.append("[*]" + inline(bullet.group(2)))
            continue
        if in_list and line.strip():
            out.append(f"[/{in_list}]")
            in_list = None
        heading = re.match(r"(#+) (.*)", line)
        if heading:
            out.append(f"[h{len(heading.group(1))}]{inline(heading.group(2))}[/h{len(heading.group(1))}]")
        elif line.strip() or (out and out[-1]):
            out.append(inline(line))
    if in_list:
        out.append(f"[/{in_list}]")
    return "\n".join(out).strip() + "\n"


def section(readme, heading):
    """(the README without its '## heading' section, that section's text)."""
    start = readme.find(f"## {heading}\n")
    if start < 0:
        return readme, ""
    end = readme.find("\n## ", start + 1)
    end = len(readme) if end < 0 else end + 1
    return readme[:start] + readme[end:], readme[start:end]


def shortened(readme, titles=""):
    """The README with each contents list of over 24 names whose title starts with titles given as its count."""
    return re.sub(r"^(\*\*(%s[^*]*)\*\* \((\d+)\)): .*$" % re.escape(titles),
                  lambda m: m.group(0) if int(m.group(3)) <= 24 else f"{m.group(1)}: listed in the README in the "
                  "pack's folder", readme, flags=re.M)


def description_of(item, readme):
    """The Workshop description: the README without its per-object sections (shape data, turret seats, frame layouts,
    file lists), which grow with the pack and stay in the README in the item's folder."""
    page, shapes = section(readme, "Shape data")
    page, seats = section(page, "Turret seats")
    page, _ = section(page, "Frame layout")
    if "\n## Contents\n" in page:
        page, _ = section(page, "Files")
    if shapes or seats:
        note = ("## Shape data\n\nThe classic sizes and frame counts of every object, %sthe frame layouts and every "
                "file in the pack are in the README in the pack's folder.\n\n" % ("the turret seats, " if seats else ""))
        head, _, tail = page.partition("## AI disclosure")
        page = head + note + "## AI disclosure" + tail
    for candidate in (page, shortened(page, "Sounds"), shortened(page)):
        text = bbcode(candidate)
        if len(text) <= DESCRIPTION_LIMIT:
            return text
    raise SystemExit(f"{item}: description is {len(text)} characters, over the Workshop's {DESCRIPTION_LIMIT}")


def title(mod, host, beta=False):
    return f"{A.WORKSHOP[mod]['name']}{BETA if beta else ''} for {A.HOSTS[host]['name']}"


def mark_beta(folder):
    """Rename the staged pack in the Mods list, so the launcher keeps it apart from the public item."""
    path = os.path.join(folder, "ccmod.json")
    mod = json.load(open(path))
    mod["name"] += BETA
    with open(path, "w") as fh:
        json.dump(mod, fh, indent=4)
        fh.write("\n")


def beta_page(description, mod, host):
    """The beta's page: the public page's head and EA's disclaimer, the beta note, and a link to the public item."""
    at = description.index(W.DISCLAIMER)
    end = description.find("\n\n", at)
    end = len(description) if end < 0 else end + 2
    public = A.WORKSHOP[mod]["workshop_ids"][host]
    return (description[:end] + BETA_NOTE + "Its contents are the public pack's, listed on "
            f"[url=https://steamcommunity.com/sharedfiles/filedetails/?id={public}]its page[/url], with what is in test.\n")


def manifest(item, mod, host, folder, content, beta=False):
    path = os.path.join(MANIFESTS, f"{item}.json")
    old = json.load(open(path)) if os.path.exists(path) else {}
    description = description_of(item, open(os.path.join(folder, "README.md"), encoding="utf-8").read())
    data = {
        "appid": 1213210,
        "publishedfileid": old.get("publishedfileid", ""),
        "contentfolder": content,
        "previewfile": f"{item}.jpg",
        "visibility": 1 if beta else old.get("visibility", 2),
        "title": title(mod, host, beta),
        "description": beta_page(description, mod, host) if beta else description,
        "tags": TAGS[host],
        "metadata": "",
    }
    with open(path, "w") as fh:
        json.dump(data, fh, indent=2)
        fh.write("\n")
    return path, len(data["description"])


def cameos(pack):
    srgb = os.path.join(A.pack_data(pack), "ART", "TEXTURES", "SRGB")
    if not os.path.isdir(srgb):
        return []
    return sorted(os.path.join(srgb, f) for f in os.listdir(srgb) if f.lower().endswith(".tga"))


def sprite_frames(pack, limit):
    """The first frame of up to `limit` of the pack's sprite ZIPs, largest art first."""
    zips = []
    for kind in A.KINDS:
        d = os.path.join(A.pack_data(pack), "ART", "TEXTURES", "SRGB", "RED_ALERT", A.kind_dir(kind))
        if os.path.isdir(d):
            zips += [os.path.join(d, f) for f in os.listdir(d) if f.upper().endswith(".ZIP")
                     and not re.search(r"(MAKE|BB|L|X)\.ZIP$", f.upper())]
    zips.sort(key=os.path.getsize, reverse=True)
    frames = []
    for path in zips[:limit]:
        with zipfile.ZipFile(path) as z:
            tga = sorted(n for n in z.namelist() if n.lower().endswith(".tga"))
            if tga:
                frames.append(Image.open(io.BytesIO(z.read(tga[0]))).convert("RGBA"))
    return frames


# Mods whose tiled preview shows chosen objects (name, art kind) rather than their cameos
SHOWCASE = {
    "TS-HD-Assets": [("TSCTWR", "STRUCTURES"), ("TSVULCT", "STRUCTURES"), ("TSROCKT", "STRUCTURES"),
                     ("TSCSAMT", "STRUCTURES"), ("TSGATEH", "STRUCTURES"), ("TSNGATEH", "STRUCTURES")],
}


def first_frame(name, kind):
    with zipfile.ZipFile(A.art_zip(name, kind)) as z:
        tga = sorted(n for n in z.namelist() if n.lower().endswith(".tga"))
        return Image.open(io.BytesIO(z.read(tga[0]))).convert("RGBA")


def tile(images, box):
    """Images fitted into a grid inside box (x0, y0, x1, y1), each kept to its aspect."""
    x0, y0, x1, y1 = box
    n = len(images)
    cols = int(np.ceil(np.sqrt(n * (x1 - x0) / (y1 - y0))))
    rows = int(np.ceil(n / cols))
    cw, ch = (x1 - x0) // cols, (y1 - y0) // rows
    canvas = Image.new("RGBA", (x1 - x0, y1 - y0), (0, 0, 0, 0))
    for i, im in enumerate(images):
        bb = im.getbbox() or (0, 0, im.width, im.height)
        im = im.crop(bb)
        k = min((cw - 16) / im.width, (ch - 16) / im.height)
        im = im.resize((max(1, int(im.width * k)), max(1, int(im.height * k))), Image.LANCZOS)
        cx, cy = (i % cols) * cw + (cw - im.width) // 2, (i // cols) * ch + (ch - im.height) // 2
        canvas.alpha_composite(im, (cx, cy))
    return canvas


def tiled(mod, host):
    """The mod's art tiled under its name and game."""
    w = A.WORKSHOP[mod]
    img = Image.new("RGBA", (SIZE, SIZE), BG + (255,))
    d = ImageDraw.Draw(img)
    art = (60, 250, SIZE - 60, SIZE - 120)
    if mod in SHOWCASE:
        pictures = [first_frame(n, k) for n, k in SHOWCASE[mod]]
    else:
        pictures = [Image.open(p).convert("RGBA") for pack in w["packs"] for p in cameos(pack)][:12]
        if len(pictures) < 4:
            pictures += [f for pack in w["packs"] for f in sprite_frames(pack, 9 - len(pictures))]
    img.alpha_composite(tile(pictures, art), art[:2])
    d.text((60, 60), w["name"], font=ImageFont.truetype(FONT, 84), fill=GREEN)
    about = w["description"].format(host=A.HOSTS[host]["name"])
    size = 34
    while size > 18 and d.textlength(about, font=ImageFont.truetype(FONT_REGULAR, size)) > SIZE - 120:
        size -= 1
    d.text((60, 165), about, font=ImageFont.truetype(FONT_REGULAR, size), fill=GREY)
    d.text((60, SIZE - 70), "For C&C Remastered mods", font=ImageFont.truetype(FONT_REGULAR, 34), fill=GREY)
    return img


def preview(item, mod, host):
    shot = os.path.join(SHOTS, f"{mod}.jpg")
    img = Image.open(shot) if os.path.exists(shot) else tiled(mod, host)
    path = os.path.join(MANIFESTS, f"{item}.jpg")
    for quality in (92, 85, 80, 70):
        img.convert("RGB").save(path, quality=quality)
        if os.path.getsize(path) < 1_000_000:
            return path
    raise SystemExit(f"{item}: preview is over the uploader's 1 MB limit")


def main(argv):
    beta = "--beta" in argv
    wanted = [a for a in argv if a != "--beta"]
    os.makedirs(MANIFESTS, exist_ok=True)
    known = {i: (mod, host) for i, mod, host in A.items()}
    unknown = [i for i in wanted if i not in known]
    if unknown:
        raise SystemExit(f"unknown item(s): {', '.join(unknown)} (items: {', '.join(known)})")
    for item in wanted or list(known):
        mod, host = known[item]
        item = f"{item}-BETA" if beta else item
        folder, content = stage(item, mod, host)
        if beta:
            mark_beta(folder)
        path, chars = manifest(item, mod, host, folder, content, beta)
        problems = guidelines.check_manifest(path) + guidelines.check_content(os.path.join(UPLOADS, item))
        if problems:
            raise SystemExit("\n".join(problems) + "\nEA's C&C modding guidelines: docs/ea-modding-guidelines.md")
        jpg = preview(item, mod, host)
        print(f"{item:20s} upload dist/asset-pack-uploads/{item}/  manifest {os.path.basename(path)} "
              f"({chars} chars)  preview {os.path.getsize(jpg) // 1024} KB")


if __name__ == "__main__":
    main(sys.argv[1:])
