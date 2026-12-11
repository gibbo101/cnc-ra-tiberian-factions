#!/usr/bin/env python3
"""Art for the power button (docs/power-button.md), beside Repair and Sell on both HUD scenes.

TD's scene fits four plates where it had three, so its Repair, Sell and Map plates are narrowed by cutting whole
grille cells either side of the icon, and the Power plate is a narrowed Repair plate with the wrench filled out and
TS's bolt drawn in its colours, state by state. RA's scene gets a Power tile beside its square tiles: RA's own plate,
rebuilt from Repair, Sell and Map, with a gold embossed bolt toned state by state as the Sell tile's dollar is.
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
TD_BOLT_BOX = (78, 17, 110, 59)  # the bolt on the narrowed plate
RA_BOLT_BOX = (31, 12, 90, 108)
RA_BUTTONS = ("REPAIR", "SELL", "MAP")
RA_PLATE_BORDER = 11  # the RA tile's frame and bevel, kept as drawn
RA_SHADOW_PERCENTILE = 35  # plate pixels darker than this share are icon shadows, refilled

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


def ra_plate(stock):
    """RA's bare tile plate: each pixel where two of Repair, Sell and Map agree, their icons' shadows cut, and the
    rest filled along the plate's brush streaks. Also the plate's own pixels and the Sell icon's, as masks."""
    tiles = [np.asarray(stock["UI_RA_SIDEBAR_BUTTON_%s_ON" % b].convert("RGB")).astype(float) for b in RA_BUTTONS]
    plate = np.zeros_like(tiles[0])
    have = np.zeros(plate.shape[:2], bool)
    for a, b in ((0, 1), (0, 2), (1, 2)):
        pick = (np.abs(tiles[a] - tiles[b]).max(2) < 10) & ~have
        plate[pick] = tiles[a][pick]
        have |= pick
    h, w = have.shape
    inner = np.zeros_like(have)
    inner[RA_PLATE_BORDER:h - RA_PLATE_BORDER, RA_PLATE_BORDER:w - RA_PLATE_BORDER] = True
    lum = plate.mean(2)
    shadow = inner & have & (lum < np.percentile(lum[have & inner], RA_SHADOW_PERCENTILE))
    gap = Image.fromarray(((~have | shadow) * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9))
    known = ~(np.asarray(gap) > 0) | ~inner
    plate_px = known & inner
    while not known[inner].all():
        filled = known.copy()
        for y, x in zip(*np.nonzero(inner & ~known)):
            found = []
            for step in (1, -1):
                k = 1
                while inner[y + step * k, x + step * k]:
                    if known[y + step * k, x + step * k]:
                        found.append((plate[y + step * k, x + step * k], 1 / k))
                        break
                    k += 1
            if not found:
                found = [(plate[y + dy, x + dx], 1) for dy in (-1, 0, 1) for dx in (-1, 0, 1) if known[y + dy, x + dx]]
            if found:
                plate[y, x] = sum(v * k for v, k in found) / sum(k for _, k in found)
                filled[y, x] = True
        known = filled
    sell = (np.abs(tiles[1] - plate).max(2) > 30) & inner
    return Image.fromarray(plate.astype(np.uint8), "RGB").convert("RGBA"), plate_px & ~sell, sell


def match_tone(img, ref, like, where):
    """img recoloured so its RGB mean and spread per channel move as like's move to ref's, measured on where."""
    a = np.asarray(img).astype(float)
    r = np.asarray(ref.convert("RGB")).astype(float)[where]
    k = np.asarray(like.convert("RGB")).astype(float)[where]
    gain = r.std(0) / np.maximum(k.std(0), 1e-6)
    a[:, :, :3] = (a[:, :, :3] - k.mean(0)) * gain + r.mean(0)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def gold_bolt(size):
    """The bolt in embossed gold as RA's Sell dollar is: lit top-left edge, shaded bottom-right, an inset ridge and a
    dark rim, over transparency."""
    body = bolt_mask(size, RA_BOLT_BOX)
    bolt = Image.new("RGBA", size, (0, 0, 0, 0))
    bolt.paste(solid(size, (80, 42, 8)), (0, 0), bolt_mask(size, RA_BOLT_BOX, 1.2))
    bolt.paste(gradient(size, (255, 222, 128), (190, 118, 36)), (0, 0), body)
    lit = ImageChops.subtract(body, ImageChops.offset(body, 3, 4)).filter(ImageFilter.GaussianBlur(1.2))
    shade = ImageChops.subtract(body, ImageChops.offset(body, -3, -4)).filter(ImageFilter.GaussianBlur(1.2))
    bolt.paste(solid(size, (255, 250, 214)), (0, 0), ImageChops.multiply(lit, body))
    bolt.paste(solid(size, (104, 54, 10)), (0, 0), ImageChops.multiply(shade, body))
    x0, y0, x1, y1 = RA_BOLT_BOX
    inset = bolt_mask(size, (x0 + 6, y0 + 8, x1 - 6, y1 - 8))
    ridge = ImageChops.subtract(inset, ImageChops.offset(inset, 2, 2)).filter(ImageFilter.GaussianBlur(0.8))
    bolt.paste(solid(size, (150, 86, 20)), (0, 0), ImageChops.multiply(ridge, body).point(lambda v: v * 0.6))
    return bolt


def grey_like(img):
    return Image.merge("RGB", [img.convert("L")] * 3)


def ra_power(stock):
    """RA's Power tile in each state: RA's own plate with a gold embossed bolt, its plate and bolt toned as the Sell
    tile's plate and dollar are in that state, inside that state's own frame."""
    plate, plate_px, sell_px = ra_plate(stock)
    size = plate.size
    sell_on = stock["UI_RA_SIDEBAR_BUTTON_SELL_ON"]
    bolt = gold_bolt(size)
    grey = Image.merge("RGBA", [bolt.convert("L")] * 3 + [bolt.getchannel("A")])
    drop = ImageChops.offset(bolt_mask(size, RA_BOLT_BOX, 1), 5, 7).filter(ImageFilter.GaussianBlur(3.5)).point(lambda v: v * 0.8)
    frame_mask = Image.new("L", size, 255)
    border = 9
    ImageDraw.Draw(frame_mask).rectangle((border, border, size[0] - 1 - border, size[1] - 1 - border), fill=0)
    out = {}
    for state in STATES:
        ref = stock["UI_RA_SIDEBAR_BUTTON_SELL_" + state]
        made = match_tone(plate, ref, sell_on, plate_px)
        made.paste(solid(size, (0, 0, 0)), (0, 0), drop)
        if state == "PRESSED":
            glow = bolt_mask(size, RA_BOLT_BOX, 4).filter(ImageFilter.GaussianBlur(6)).point(lambda v: v * 0.8)
            made.paste(solid(size, (255, 224, 110)), (0, 0), glow)
        if state == "OFF":
            made.alpha_composite(match_tone(grey, ref, grey_like(sell_on), sell_px))
        else:
            made.alpha_composite(match_tone(bolt, ref, sell_on, sell_px))
        made.paste(ref, (0, 0), frame_mask)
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
    names += ["UI_RA_SIDEBAR_BUTTON_%s_%s" % (b, s) for b in ("REPAIR", "SELL") for s in STATES]
    names += ["UI_RA_SIDEBAR_BUTTON_MAP_ON"]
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
