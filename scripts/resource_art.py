#!/usr/bin/env python3
"""Build the art of docs/tiberium-ecosystem.md from the resources' own ground art. Run build_tiberium_hd.py before it
and dedupe_tileset_frames.py after it.

usage: resource_art.py [preview folder]: with a folder, contact sheets there and nothing else

The TS silo's fills come from ts_pack_hd_buildings.py. License: GPL v3.
"""
import io
import json
import os
import re
import sys
import zipfile

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

import meg_extract
import steam_library
from ts_pack_hd_buildings import ORE_RAMP, TIBERIUM_RAMP

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(REPO, "resources/remaster_mods/Vanilla_RA/Data")
ART = os.path.join(DATA, "ART/TEXTURES/SRGB/RED_ALERT")
TILESETS = os.path.join(DATA, "XML/TILESETS")
RA_MEG = steam_library.path("common/CnCRemastered/Data/TEXTURES_RA_SRGB.MEG")
COMMON_MEG = steam_library.path("common/CnCRemastered/Data/TEXTURES_COMMON_SRGB.MEG")
COMMON_ART = "DATA\\ART\\TEXTURES\\SRGB\\COMMON\\"
CONFIG_MEG = steam_library.path("common/CnCRemastered/Data/CONFIG.MEG")
BLUE_PIP = 22  # PIP_TF_BLUE
RA_ART = "DATA\\ART\\TEXTURES\\SRGB\\RED_ALERT\\"

FILL_LEVELS = 5  # healthy, then as many damaged

PLANT_FRAMES = 9  # building.cpp's PLANT_SET, once in blue and once for each step to green
WATER_STEPS = 3  # TF_WATER_STEPS in tf_smoke.h
PLANTS = {"TDNUKE": [(64, 43, 50, 30)], "TDNUK2": [(64, 40, 50, 30), (184, 134, 37, 24)]}
WATER_RAMP = np.array([(52, 68, 26), (112, 146, 58), (196, 220, 134)], float)

DUST_FIRST = 104  # the RA harvester's frames with dust, up to its last; UnitClass::Shape_Number adds their number
NO_DUST = 103     # its bucket up as in those
DUST = np.array([0.63, 0.56, 0.5])  # its dust's colour for the light of EA's green smoke, and back
SMOKE = np.array([1.57, 1.97, 1.1])

CHUNK_CANVAS = 48
CHUNK_SIZE = 25   # px across a chunk's longer side
CHUNK_KINDS = 3   # BulletClass::Shape_Number reads these two
CHUNK_SPIN = 8
RISE_STAGES = 10  # the ANIM_TIB_RISE type's stages
THEATRES = ("TEMPERATE", "SNOW", "INTERIOR")
RISE_LAST = 0.35  # how late in the rise the last crystals start, as a part of it


def zip_frames(source):
    """Every frame of an art ZIP on its full canvas, in name order."""
    frames = []
    with zipfile.ZipFile(source) as z:
        for name in sorted(n for n in z.namelist() if n.lower().endswith(".tga")):
            meta = json.loads(z.read(name[:-4] + ".meta"))
            frame = Image.new("RGBA", tuple(meta["size"]))
            frame.paste(Image.open(io.BytesIO(z.read(name))).convert("RGBA"), tuple(meta["crop"][:2]))
            frames.append(frame)
    return frames


def ground_frames(name, theatre="TEMPERATE"):
    return zip_frames(os.path.join(ART, f"TERRAIN/{theatre}/{name}.ZIP"))


def in_blue(frame):
    """A frame of Tiberium with its crystals blue, the ground they stand in as it was."""
    rgba = np.asarray(frame).astype(float)
    red, green, blue = rgba[..., 0], rgba[..., 1], rgba[..., 2]
    crystal = np.clip((green - blue - 25) / 35, 0, 1) * (green >= red - 25)
    shine = np.minimum(red, green) * 0.75
    changed = np.stack([shine * 0.45 + blue * 0.3, green * 0.35 + red * 0.45, np.minimum(green * 1.12 + 12, 255)], -1)
    rgba[..., :3] += (changed - rgba[..., :3]) * crystal[..., None]
    return Image.fromarray(rgba.clip(0, 255).round().astype(np.uint8), "RGBA")


def ea_ground(name, shape):
    member = f"{RA_ART}TERRAIN\\TEMPERATE\\{name}.TEM\\{name}.TEM-{shape:04d}.DDS"
    return Image.open(io.BytesIO(meg_extract.read_member(RA_MEG, member))).convert("RGBA")


def write_zip(kind, name, frames, before=None, first=0):
    """Frames cropped to a box centred on the canvas, after the `first` frames of the ZIP `before`. A fixed date packs
    the same frames to the same bytes."""
    path = os.path.join(ART, kind, f"{name}.ZIP")
    kept = []
    if before:
        with zipfile.ZipFile(before) as z:
            kept = [(e.filename, z.read(e)) for e in z.infolist() if int(e.filename.split(".")[0][-4:]) < first]
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for member, data in kept:
            entry = zipfile.ZipInfo(member, (1980, 1, 1, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(entry, data)
        for i, frame in enumerate(frames):
            w, h = frame.size
            box = frame.getbbox() or (w // 2 - 1, h // 2 - 1, w // 2 + 1, h // 2 + 1)
            x, y = min(box[0], w - box[2]), min(box[1], h - box[3])
            crop = (x, y, w - x, h - y)
            tga = io.BytesIO()
            frame.crop(crop).save(tga, "TGA")
            for ext, data in (("tga", tga.getvalue()), ("meta", json.dumps({"size": [w, h], "crop": crop}))):
                entry = zipfile.ZipInfo(f"{name.lower()}-{first + i:04d}.{ext}", (1980, 1, 1, 0, 0, 0))
                entry.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(entry, data)
    print(f"{name}: {first + len(frames)} frames, {os.path.getsize(path) // 1024} KB")


def write_tiles(tileset, asset, stem, first, count):
    """The asset's tiles from shape `first` up, in place of any it had there."""
    path = os.path.join(TILESETS, tileset)
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    nl = "\r\n" if "\r\n" in text else "\n"
    tile = re.compile(r"[ \t]*<Tile>\s*<Key>\s*<Name>" + asset + r"</Name>\s*<Shape>(\d+)</Shape>.*?</Tile>\r?\n", re.S)
    text = tile.sub(lambda m: m[0] if int(m[1]) < first else "", text)
    tiles = "".join(
        f"\t\t\t<Tile>\n\t\t\t\t<Key>\n\t\t\t\t\t<Name>{asset}</Name>\n\t\t\t\t\t<Shape>{first + i}</Shape>\n"
        f"\t\t\t\t</Key>\n\t\t\t\t<Value>\n\t\t\t\t\t<Frames>\n"
        f"\t\t\t\t\t\t<Frame>{stem}\\{stem}-{first + i:04d}.tga</Frame>\n"
        f"\t\t\t\t\t</Frames>\n\t\t\t\t</Value>\n\t\t\t</Tile>\n" for i in range(count))
    kept = list(tile.finditer(text))
    at = kept[-1].end() if kept else text.rindex("\n", 0, text.rindex("</Tiles>")) + 1
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text[:at] + tiles.replace("\n", nl) + text[at:])


def as_mask(values):
    return Image.fromarray((np.clip(values, 0, 1) * 255).astype(np.uint8))


def closed(mask, size):
    return mask.filter(ImageFilter.MaxFilter(size)).filter(ImageFilter.MinFilter(size))


def without_holes(mask):
    """A black and white mask with every hole in it filled."""
    outside = Image.new("L", (mask.width + 2, mask.height + 2))
    outside.paste(mask, (1, 1))
    ImageDraw.floodfill(outside, (0, 0), 200)
    return outside.point(lambda v: 255 * (v != 200)).crop((1, 1, mask.width + 1, mask.height + 1))


def pieces(image, keep, least, gap=5):
    """The connected parts of the image where keep(rgba, value, saturation) holds, holes filled, biggest first."""
    rgba = np.asarray(image).astype(int)
    value, low = rgba[..., :3].max(-1), rgba[..., :3].min(-1)
    wanted = (rgba[..., 3] > 120) & keep(rgba, value, (value - low) * 255 // np.maximum(value, 1))
    mask = ImageChops.multiply(closed(as_mask(wanted), gap), image.getchannel("A").point(lambda a: 255 * (a > 60)))
    found = []
    for _ in range(100):
        seeds = np.argwhere(np.asarray(mask) == 255)
        if not len(seeds):
            break
        part = mask.copy()
        ImageDraw.floodfill(part, (int(seeds[0][1]), int(seeds[0][0])), 128)
        solid = part.point(lambda v: 255 * (v == 128))
        mask = ImageChops.subtract(mask, solid)
        solid = without_holes(solid)
        if np.count_nonzero(np.asarray(solid)) >= least:
            piece = image.copy()
            piece.putalpha(ImageChops.multiply(image.getchannel("A"), solid))
            found.append(piece.crop(solid.getbbox()))
    return sorted(found, key=lambda p: -np.count_nonzero(np.asarray(p.getchannel("A"))))


def tones_at(t, tones):
    dark, middle, light = tones
    t = t[..., None]
    return np.where(t < 0.5, dark + (middle - dark) * t * 2, middle + (light - middle) * (t * 2 - 1))


def chunk_sources():
    """Three chunks of each resource, in TFResourceType's order."""
    bright = lambda c, v, s: (v > 105) & (s > 70)
    crystal = lambda c, v, s: (v > 90) & (s > 110) & (c[..., 1] >= c[..., 0] - 10)
    stone = lambda c, v, s: (s > 95) & ((v > 120) | (c[..., 0] < c[..., 1]) | (c[..., 0] < c[..., 2]) | (s > 170))
    ore = pieces(ea_ground("GOLD01", 2), bright, 60)
    gems = [pieces(ea_ground(name, 0), stone, 100, 13)[i] for name, i in (("GEM01", 0), ("GEM02", 0), ("GEM02", 1))]
    tiberium = pieces(ground_frames("TIB01")[5], crystal, 40)
    ra2 = lambda name: pieces(ground_frames(name)[5], lambda c, v, s: v > 0, 60)
    blue = [in_blue(piece) for piece in tiberium]
    kinds = [ore, gems, tiberium, blue, tiberium, blue, ra2("RA2ORE"), ra2("RA2GEMS")]
    return [kind[:CHUNK_KINDS] for kind in kinds]


def chunk_frames():
    frames = []
    for kind in chunk_sources():
        for piece in kind:
            scale = CHUNK_SIZE / max(piece.size)
            piece = piece.resize([max(1, round(side * scale)) for side in piece.size], Image.LANCZOS)
            canvas = Image.new("RGBA", (CHUNK_CANVAS, CHUNK_CANVAS))
            canvas.paste(piece, ((CHUNK_CANVAS - piece.width) // 2, (CHUNK_CANVAS - piece.height) // 2))
            frames += [canvas.rotate(-360 * i / CHUNK_SPIN, Image.BICUBIC) for i in range(CHUNK_SPIN)]
    return frames


def rise_frames(ground):
    """For each density, its ground art growing up out of the ground, plant by plant, to the art itself."""
    frames = []
    for full in ground:
        solid = full.getchannel("A").point(lambda a: 255 * (a > 20))
        plants = []
        while solid.getbbox():
            y, x = np.argwhere(np.asarray(solid) == 255)[0]
            part = solid.copy()
            ImageDraw.floodfill(part, (int(x), int(y)), 128)
            part = part.point(lambda v: 255 * (v == 128))
            solid = ImageChops.subtract(solid, part)
            plant = full.copy()
            plant.putalpha(ImageChops.multiply(full.getchannel("A"), part))
            plants.append((plant.crop(part.getbbox()), part.getbbox()))
        for stage in range(RISE_STAGES - 1):
            frame = Image.new("RGBA", full.size)
            for i, (plant, box) in enumerate(plants):
                start = RISE_LAST * ((i * 5) % len(plants)) / len(plants)
                grown = np.clip(((stage + 1) / RISE_STAGES - start) / (1 - RISE_LAST), 0, 1)
                w, h = round(plant.width * (0.4 + 0.6 * grown)), round(plant.height * grown)
                if h > 0:
                    layer = Image.new("RGBA", full.size)
                    layer.paste(plant.resize((max(w, 1), h), Image.LANCZOS), ((box[0] + box[2] - w) // 2, box[3] - h))
                    frame.alpha_composite(layer)
            frames.append(frame)
        frames.append(full)
    return frames


def filled(full, empty, tones, still):
    """The silo's frame with what it holds, whatever differs from the empty one, in another colour."""
    rgba, bare = np.asarray(full).astype(float), np.asarray(empty).astype(float)
    differs = np.abs(rgba[..., :3] - bare[..., :3]).max(-1) * (rgba[..., 3] > 0)
    mask = closed(as_mask((differs - 10) / 30), 5)
    solid = without_holes(mask.point(lambda v: 255 * (v > 127)))
    mask = ImageChops.lighter(mask, solid).filter(ImageFilter.GaussianBlur(0.7))
    part = np.asarray(mask).astype(float) / 255
    light = rgba[..., :3] @ (0.299, 0.587, 0.114)
    if not (part > 0.8).any():
        return full
    lo, hi = np.percentile(light[part > 0.8], (3, 97))
    tone = np.clip((light - lo) / max(hi - lo, 1), 0, 1)
    if still:
        rim = np.asarray(as_mask(part > 0.5).filter(ImageFilter.GaussianBlur(7))).astype(float) / 255
        tone = np.clip(0.18 + 0.72 * np.clip(rim * 2 - 1, 0, 1), 0, 1)
    rgba[..., :3] += (tones_at(tone, tones) - rgba[..., :3]) * part[..., None]
    return Image.fromarray(rgba.clip(0, 255).round().astype(np.uint8), "RGBA")


def fill_frames(frames, tones, still=False):
    """The silo's ten frames again, filled in these tones. A still fill loses the art's swirl."""
    empty = [frames[i // FILL_LEVELS * FILL_LEVELS] for i in range(2 * FILL_LEVELS)]
    return [filled(full, bare, tones, still) for full, bare in zip(frames, empty)]


def green_water(frame, pools, part):
    """A power plant's frame, the water in its cooling towers this part of the way to a murky green. A pool is an
    ellipse round one tower's water, where nothing else is blue."""
    rgba = np.asarray(frame).astype(float)
    y, x = np.mgrid[0:frame.height, 0:frame.width]
    inside = np.zeros(x.shape, bool)
    for cx, cy, rx, ry in pools:
        inside |= ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1
    water = np.clip((rgba[..., 2] - rgba[..., 0] - 4) / 12, 0, 1) * inside * part
    light = rgba[..., :3] @ (0.299, 0.587, 0.114)
    rgba[..., :3] += (tones_at(np.clip((light - 70) / 170, 0, 1), WATER_RAMP) - rgba[..., :3]) * water[..., None]
    return Image.fromarray(rgba.clip(0, 255).round().astype(np.uint8), "RGBA")


def tinted(frame, part, tone):
    """A frame with this part of each pixel in one colour, as light as it was."""
    rgba = np.asarray(frame).astype(float)
    light = rgba[..., :3] @ (0.299, 0.587, 0.114)
    rgba[..., :3] += (light[..., None] * tone - rgba[..., :3]) * part[..., None]
    return Image.fromarray(rgba.clip(0, 255).round().astype(np.uint8), "RGBA")


def green_dust(frames):
    """The RA harvester's frames with dust again, the dust in the colour of EA's green smoke."""
    clear = np.asarray(frames[NO_DUST]).astype(float)
    return [tinted(f, np.clip((np.abs(np.asarray(f) - clear).max(-1) - 3) / 10, 0, 1), SMOKE)
            for f in frames[DUST_FIRST:]]


def grey_smoke(frames):
    """EA's green smoke in the colour of the RA harvester's dust, its canister as it was."""
    rgb = [np.asarray(f).astype(float) for f in frames]
    return [tinted(f, np.clip((c[..., 1] - c[..., 2] - 2) / 12, 0, 1), DUST) for f, c in zip(frames, rgb)]


def write_blue_pip():
    """EA's green pip in blue, and the launcher's list of UI shapes with it as the next UI_PIP number the DLL names."""
    green = meg_extract.read_member(COMMON_MEG, COMMON_ART + "UI\\PIP\\PIP_GREEN.TGA")
    r, g, b, a = Image.open(io.BytesIO(green)).convert("RGBA").split()
    path = os.path.join(DATA, "ART/TEXTURES/SRGB/COMMON/UI/PIP/TF_PIP_BLUE.TGA")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    Image.merge("RGBA", (r, Image.blend(b, g, 0.45), g, a)).save(path, "TGA")
    stock = meg_extract.read_member(CONFIG_MEG, "DATA\\XML\\TILESETS\\COMMON_UI.XML").decode()
    end = "\t\t</Tiles>"
    tile = ("\t\t\t<Tile>\n\t\t\t\t<Key>\n\t\t\t\t\t<Name>UI_PIP</Name>\n"
            f"\t\t\t\t\t<Shape>{BLUE_PIP}</Shape>\n\t\t\t\t</Key>\n\t\t\t\t<Value>\n\t\t\t\t\t<Frames>\n"
            "\t\t\t\t\t\t<Frame>pip/tf_pip_blue.tga</Frame>\n\t\t\t\t\t</Frames>\n\t\t\t\t</Value>\n\t\t\t</Tile>\n")
    assert stock.count(end) == 1
    with open(os.path.join(DATA, "XML/TILESETS/COMMON_UI.XML"), "w", newline="") as out:
        out.write(stock.replace(end, tile.replace("\n", "\r\n") + end))


def sheet(frames, columns, path):
    w, h = frames[0].size
    out = Image.new("RGBA", (columns * w, -(-len(frames) // columns) * h), (96, 104, 88, 255))
    for i, frame in enumerate(frames):
        out.alpha_composite(frame, (i % columns * w, i // columns * h))
    out.convert("RGB").save(path)


def main():
    chunks = chunk_frames()
    blue = {theatre: [in_blue(frame) for frame in ground_frames("TIB01", theatre)] for theatre in THEATRES}
    rise = rise_frames(ground_frames("TIB01")) + rise_frames(blue["TEMPERATE"])
    ra_silo = io.BytesIO(meg_extract.read_member(RA_MEG, f"{RA_ART}STRUCTURES\\SILO.ZIP"))
    ra = fill_frames(zip_frames(ra_silo), TIBERIUM_RAMP, still=True)
    td_silo = os.path.join(ART, "STRUCTURES/TDSILO.ZIP")
    td = fill_frames(zip_frames(td_silo), ORE_RAMP)
    ra_harvester = io.BytesIO(meg_extract.read_member(RA_MEG, f"{RA_ART}UNITS\\HARV.ZIP"))
    green = green_dust(zip_frames(ra_harvester))
    grey = grey_smoke(zip_frames(io.BytesIO(meg_extract.read_member(RA_MEG, f"{RA_ART}VFX\\SMOKLAND.ZIP"))))
    plants = {}
    for name, pools in PLANTS.items():
        blue_ones = zip_frames(os.path.join(ART, f"STRUCTURES/{name}.ZIP"))[:PLANT_FRAMES]
        plants[name] = [green_water(frame, pools, step / WATER_STEPS) for step in range(1, WATER_STEPS + 1)
                        for frame in blue_ones]
    if len(sys.argv) > 1:
        for name, frames, columns in (("chunks", chunks, CHUNK_KINDS * CHUNK_SPIN), ("rise", rise, RISE_STAGES),
                                      ("blue", blue["TEMPERATE"], 12), ("ra-silo", ra, 10), ("td-silo", td, 10),
                                      ("green-dust", green, 7), ("grey-smoke", grey, 12),
                                      *((name.lower(), frames, PLANT_FRAMES) for name, frames in plants.items())):
            sheet(frames, columns, os.path.join(sys.argv[1], f"{name}.png"))
        return
    write_zip("VFX", "TFCHUNK", chunks)
    write_tiles("RA_VFX.XML", "TFCHUNK", "tfchunk", 0, len(chunks))
    for theatre in THEATRES:
        write_zip(f"TERRAIN/{theatre}", "TIB02", blue[theatre])
        write_tiles(f"RA_TERRAIN_{theatre}.XML", "TIB02", "tib02", 0, len(blue[theatre]))
    write_zip("VFX", "TIBRISE", rise)
    write_tiles("RA_VFX.XML", "TIBRISE", "tibrise", 0, len(rise))
    write_blue_pip()
    write_zip("VFX", "TFDUST", grey)
    write_tiles("RA_VFX.XML", "TFDUST", "tfdust", 0, len(grey))
    write_zip("UNITS", "HARV", green, ra_harvester, DUST_FIRST + len(green))
    write_tiles("RA_UNITS.XML", "HARV", "harv", DUST_FIRST + len(green), len(green))
    for name, frames in plants.items():
        write_zip("STRUCTURES", name, frames, os.path.join(ART, f"STRUCTURES/{name}.ZIP"), PLANT_FRAMES)
        write_tiles("RA_STRUCTURES.XML", name, name.lower(), PLANT_FRAMES, len(frames))
    # The launcher opens only the ZIPs that share a tile's name, so the second fill goes in the silo's own.
    for name, silo, fills in (("SILO", ra_silo, ra), ("TDSILO", td_silo, td)):
        write_zip("STRUCTURES", name, fills, silo, 2 * FILL_LEVELS)
        write_tiles("RA_STRUCTURES.XML", name, name.lower(), 2 * FILL_LEVELS, len(fills))


if __name__ == "__main__":
    main()
