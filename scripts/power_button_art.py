#!/usr/bin/env python3
"""Art for the power button (docs/power-button.md), beside Repair and Sell on both HUD scenes.

TD's scene fits four plates where it had three, so its Repair, Sell and Map plates are narrowed by cutting whole
grille cells either side of the icon, and the Power plate is a narrowed Repair plate with the wrench filled out and
TS's bolt drawn in its colours, state by state. RA's scene gets a Power tile beside its square tiles: the Repair
tile's frame round brushed steel with a silver bolt, its states colour-matched to the Repair tile's own.
Also TFPWROFF, TS's power-off sign (a bolt in a red no-entry ring) that blinks over a powered-down building.

Writes the TF_UI_*SIDEBAR_BUTTON_* textures as DDS into the mod's textures, and
RED_ALERT/VFX/tfpwroff/tfpwroff-0000.tga.

Usage: power_button_art.py [--preview OUT.png]
License: GPL v3.
"""
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mtd  # noqa: E402

Image.MAX_IMAGE_PIXELS = None
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(REPO, "scripts", "cameo_work")
OUT = os.path.join(REPO, "resources", "remaster_mods", "Vanilla_RA", "Data", "ART", "TEXTURES", "SRGB")
SS = 4  # supersampling for the bolt's edges

STATES = ("ON", "HOVER", "PRESS", "PRESSED", "OFF")
TD_BUTTONS = ("REPAIR", "SELL", "MAP")
# Whole 12 px grille cells cut from each side of TD's 260 px plate: 188 px fits four plates across the row.
TD_CUTS = ((20, 56), (189, 225))
TD_ICON_BOX = (86, 9, 172, 69)  # the stock icon and its glow, on the full plate
TD_BOLT_BOX = (75, 13, 113, 63)  # the bolt on the narrowed plate
RA_BOLT_BOX = (36, 14, 86, 107)

# The bolt in a 100x100 box: an upper and a lower blade meeting at a step, as TS's POWER.SHP draws it.
BOLT = [(58, 0), (14, 57), (43, 57), (26, 100), (88, 37), (58, 37), (80, 0)]


def atlas_regions(names):
    regions = {k.upper(): v for k, v in mtd.read_regions(os.path.join(WORK, "MT_COMMANDBAR_COMMON.MTD")).items()}
    out = {}
    with Image.open(os.path.join(WORK, "MT_COMMANDBAR_COMMON.TGA")) as atlas:
        for name in names:
            x, y, w, h = regions[name]
            out[name] = atlas.crop((x, y, x + w, y + h)).convert("RGBA")
    return out


def bolt_mask(size, box, grow=0):
    """The bolt filled into box (x0, y0, x1, y1) on a canvas of size, grown by grow px, antialiased."""
    w, h = size
    x0, y0, x1, y1 = box
    m = Image.new("L", (w * SS, h * SS), 0)
    pts = [((x0 + (x1 - x0) * px / 100) * SS, (y0 + (y1 - y0) * py / 100) * SS) for px, py in BOLT]
    ImageDraw.Draw(m).polygon(pts, fill=255)
    if grow > 0:
        m = m.filter(ImageFilter.MaxFilter(2 * round(grow * SS) + 1))
    return m.resize(size, Image.LANCZOS)


def solid(size, rgb, alpha=255):
    return Image.new("RGBA", size, tuple(int(c) for c in rgb) + (alpha,))


def gradient(size, top, bottom):
    t = np.linspace(0, 1, size[1])[:, None, None]
    rgb = np.array(top, float)[None, None, :] * (1 - t) + np.array(bottom, float)[None, None, :] * t
    return Image.fromarray(np.clip(rgb.repeat(size[0], 1), 0, 255).astype(np.uint8), "RGB").convert("RGBA")


def narrow(plate):
    """A TD plate with TD_CUTS' grille cells taken out."""
    a = np.asarray(plate)
    keep = np.ones(a.shape[1], bool)
    for x0, x1 in TD_CUTS:
        keep[x0:x1] = False
    return Image.fromarray(np.ascontiguousarray(a[:, keep]), "RGBA")


def fill_masked(img, mask):
    """img with each row's masked pixels filled by a straight blend between the clean pixels either side."""
    a = np.asarray(img).astype(float).copy()
    xs = np.arange(a.shape[1])
    for y in range(a.shape[0]):
        hole = mask[y]
        if hole.any() and not hole.all():
            for c in range(4):
                a[y, hole, c] = np.interp(xs[hole], xs[~hole], a[y, ~hole, c])
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def td_icon_mask(plates):
    """Where any state's stock icon, outline or glow sits: saturated, near-black or bright inside TD_ICON_BOX."""
    mask = np.zeros(plates[0].size[::-1], bool)
    x0, y0, x1, y1 = TD_ICON_BOX
    box = np.zeros_like(mask)
    box[y0:y1, x0:x1] = True
    for p in plates:
        a = np.asarray(p.convert("RGB")).astype(float)
        mx, mn = a.max(2), a.min(2)
        sat = (mx - mn) / np.maximum(mx, 1)
        lum = a.mean(2)
        mask |= ((sat > 0.28) | (lum < 34) | (lum > 92)) & box
    grown = Image.fromarray((mask * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5))
    return np.asarray(grown) > 0


def icon_colour(plate, body):
    """The stock icon's body colour in this state: the median of its fill pixels."""
    a = np.asarray(plate.convert("RGB")).reshape(-1, 3)[body.reshape(-1)]
    return np.median(a, axis=0)


def td_power(stock):
    """TD's Power plate in each state, from the Repair plate of that state."""
    plates = [stock["UI_SIDEBAR_BUTTON_REPAIR_" + s] for s in STATES]
    mask = td_icon_mask(plates)
    on = np.asarray(plates[0].convert("RGB")).astype(float)
    mx = on.max(2)
    body = ((mx - on.min(2)) / np.maximum(mx, 1) > 0.45) & (mx > 120)
    out = {}
    for state, plate in zip(STATES, plates):
        clean = narrow(fill_masked(plate, mask))
        size = clean.size
        colour = icon_colour(plate, body)
        if state == "PRESSED":
            glow = bolt_mask(size, TD_BOLT_BOX, 3).filter(ImageFilter.GaussianBlur(4))
            clean.paste(solid(size, colour * 0.9), (0, 0), glow.point(lambda v: v * 0.85))
        clean.paste(solid(size, (8, 12, 6)), (0, 0), bolt_mask(size, TD_BOLT_BOX, 2.2))
        clean.paste(gradient(size, np.minimum(colour * 1.12, 255), colour * 0.82), (0, 0), bolt_mask(size, TD_BOLT_BOX))
        out["TF_UI_SIDEBAR_BUTTON_POWERN_" + state] = clean
    return out


def td_narrowed(stock):
    """TD's Repair, Sell and Map plates narrowed, every state."""
    return {"TF_UI_SIDEBAR_BUTTON_%sN_%s" % (b, s): narrow(stock["UI_SIDEBAR_BUTTON_%s_%s" % (b, s)])
            for b in TD_BUTTONS for s in STATES}


def brushed(size, base, spread, seed, length=40):
    """A brushed-metal field streaked diagonally, shaded round base by +-spread."""
    rng = np.random.default_rng(seed)
    w, h = size
    noise = rng.normal(0, 1, (h + 2 * length, w + 2 * length))
    acc = np.zeros_like(noise)
    for i in range(length):
        acc += np.roll(np.roll(noise, i, axis=0), i, axis=1)
    acc = acc[length:length + h, length:length + w]
    acc = (acc - acc.mean()) / (acc.std() + 1e-6)
    yy, xx = np.mgrid[0:h, 0:w]
    tone = acc * 0.55 + 0.6 * np.cos((xx - yy) / (w + h) * 2 * np.pi * 1.3)
    rgb = np.clip(np.array(base)[None, None, :] + tone[:, :, None] * np.array(spread)[None, None, :], 0, 255)
    return Image.fromarray(rgb.astype(np.uint8), "RGB").convert("RGBA")


def match_tone(img, ref, like):
    """img recoloured so its RGB mean and spread per channel move as like's move to ref's."""
    a = np.asarray(img).astype(float)
    r = np.asarray(ref.convert("RGB")).reshape(-1, 3).astype(float)
    k = np.asarray(like.convert("RGB")).reshape(-1, 3).astype(float)
    gain = r.std(0) / np.maximum(k.std(0), 1e-6)
    a[:, :, :3] = (a[:, :, :3] - k.mean(0)) * gain + r.mean(0)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def ra_power(stock):
    """RA's Power tile in each state: brushed steel and a silver bolt, toned as the Repair tile's state is toned
    against its ON state, inside that state's own frame."""
    on = stock["UI_RA_SIDEBAR_BUTTON_REPAIR_ON"]
    size = on.size
    border = 9
    tile = brushed(size, (150, 154, 162), (16, 16, 17), 5)
    frame_mask = Image.new("L", size, 255)
    ImageDraw.Draw(frame_mask).rectangle((border, border, size[0] - 1 - border, size[1] - 1 - border), fill=0)
    tile.paste(on, (0, 0), frame_mask)
    shadow = bolt_mask(size, tuple(v + d for v, d in zip(RA_BOLT_BOX, (4, 5, 4, 5))), 2)
    tile.paste(solid(size, (0, 0, 0)), (0, 0), shadow.filter(ImageFilter.GaussianBlur(3)).point(lambda v: v * 0.6))
    tile.paste(solid(size, (34, 34, 38)), (0, 0), bolt_mask(size, RA_BOLT_BOX, 2))
    body = bolt_mask(size, RA_BOLT_BOX)
    tile.paste(gradient(size, (236, 238, 242), (118, 122, 130)), (0, 0), body)
    inner = bolt_mask(size, tuple(v + d for v, d in zip(RA_BOLT_BOX, (-2, -3, -2, -3))))
    rim = ImageChops.subtract(body, inner).filter(ImageFilter.GaussianBlur(0.8))
    tile.paste(solid(size, (255, 255, 255)), (0, 0), rim)
    out = {}
    for state in STATES:
        stock_tile = stock["UI_RA_SIDEBAR_BUTTON_REPAIR_" + state]
        made = match_tone(tile, stock_tile, on)
        made.paste(stock_tile, (0, 0), frame_mask)
        out["TF_UI_RA_SIDEBAR_BUTTON_POWER_" + state] = made
    return out


def write_dds(path, img):
    """An uncompressed 32-bit BGRA DDS, the format the launcher reads for a loose UI texture."""
    w, h = img.size
    pf = struct.pack("<8I", 32, 0x41, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    header = struct.pack("<7I", 124, 0x100F, h, w, w * 4, 0, 0) + b"\0" * 44 + pf + struct.pack("<5I", 0x1000, 0, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(b"DDS " + header + img.convert("RGBA").tobytes("raw", "BGRA"))


SIGN = 96  # the power-off sign's canvas in HD pixels, about three quarters of a cell


def power_off_sign():
    """TS's POWEROFF.SHP redrawn: a gold bolt under a red ring and slash, each outlined dark."""
    n = SIGN * SS
    ring = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(ring)
    r, t = n * 0.40, n * 0.085
    c = n / 2
    d.ellipse((c - r, c - r, c + r, c + r), outline=255, width=round(t))
    off = r * 0.70
    d.line((c - off, c - off, c + off, c + off), fill=255, width=round(t))
    bolt = Image.new("L", (n, n), 0)
    box = (n * 0.30, n * 0.12, n * 0.70, n * 0.88)
    pts = [(box[0] + (box[2] - box[0]) * px / 100, box[1] + (box[3] - box[1]) * py / 100) for px, py in BOLT]
    ImageDraw.Draw(bolt).polygon(pts, fill=255)
    grow = ImageFilter.MaxFilter(2 * 3 * SS + 1)
    out = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    out.paste(Image.new("RGBA", (n, n), (30, 16, 4, 255)), (0, 0), bolt.filter(grow))
    out.paste(Image.new("RGBA", (n, n), (250, 204, 64, 255)), (0, 0), bolt)
    out.paste(Image.new("RGBA", (n, n), (40, 4, 2, 255)), (0, 0), ring.filter(grow))
    out.paste(Image.new("RGBA", (n, n), (222, 34, 22, 255)), (0, 0), ring)
    return out.resize((SIGN, SIGN), Image.LANCZOS)


def build():
    names = ["UI_SIDEBAR_BUTTON_%s_%s" % (b, s) for b in TD_BUTTONS for s in STATES]
    names += ["UI_RA_SIDEBAR_BUTTON_REPAIR_" + s for s in STATES]
    stock = atlas_regions(names)
    made = td_narrowed(stock)
    made.update(td_power(stock))
    made.update(ra_power(stock))
    return stock, made


def preview(stock, made, path):
    rows = [[stock["UI_SIDEBAR_BUTTON_REPAIR_" + s] for s in STATES]]
    rows += [[made["TF_UI_SIDEBAR_BUTTON_%sN_%s" % (b, s)] for s in STATES] for b in TD_BUTTONS + ("POWER",)]
    rows += [[stock["UI_RA_SIDEBAR_BUTTON_REPAIR_" + s] for s in STATES]]
    rows += [[made["TF_UI_RA_SIDEBAR_BUTTON_POWER_" + s] for s in STATES]]
    cw, ch = 270, 130
    sheet = Image.new("RGBA", (cw * len(STATES), ch * len(rows) + SIGN * 2), (255, 0, 255, 255))
    for r, row in enumerate(rows):
        for c, im in enumerate(row):
            sheet.alpha_composite(im, (c * cw, r * ch))
    sheet.alpha_composite(power_off_sign().resize((SIGN * 2, SIGN * 2), Image.NEAREST), (0, ch * len(rows)))
    sheet.save(path)


def main(argv):
    stock, made = build()
    if "--preview" in argv:
        preview(stock, made, argv[argv.index("--preview") + 1])
        return
    for name, im in made.items():
        path = os.path.join(OUT, name + ".DDS")
        write_dds(path, im)
        print("wrote", os.path.relpath(path, REPO))
    sign_dir = os.path.join(OUT, "RED_ALERT", "VFX", "tfpwroff")
    os.makedirs(sign_dir, exist_ok=True)
    path = os.path.join(sign_dir, "tfpwroff-0000.tga")
    power_off_sign().save(path)
    print("wrote", os.path.relpath(path, REPO))


if __name__ == "__main__":
    main(sys.argv[1:])
