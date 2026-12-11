#!/usr/bin/env python3
"""Art for the power button (SPC_TF_POWER, docs/power-button.md). Its cameos, one per era in that era's sidebar
style: Red Alert's brushed steel tile with a gold bolt, TD's dark plate with a green bolt, and TS's steel (GDI) and
red (Nod) tiles with TS's gold bolt, their frames 9-sliced from the launcher's own HUD buttons in the UI atlas. And
TFPWROFF, TS's power-off sign (a bolt in a red no-entry ring) that blinks over a powered-down building.

Writes BuildIcon_SW_TFPOWER, _TFPOWERTD, _TFPOWERTS and _TFPOWERTSN (341x256 TGA) into the mod's textures and
RED_ALERT/VFX/tfpwroff/tfpwroff-0000.tga beside them.

Usage: power_button_art.py [--preview OUT.png]
License: GPL v3.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mtd  # noqa: E402

Image.MAX_IMAGE_PIXELS = None
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(REPO, "scripts", "cameo_work")
OUT = os.path.join(REPO, "resources", "remaster_mods", "Vanilla_RA", "Data", "ART", "TEXTURES", "SRGB")
W, H = 341, 256
NAME_BAND_TOP = 195  # the launcher's name band covers the cameo below this row
SS = 4  # supersampling for the bolt's edges

# The bolt in a 100x100 box: an upper and a lower blade meeting at a step, as TS's POWER.SHP draws it.
BOLT = [(58, 0), (14, 57), (43, 57), (26, 100), (88, 37), (58, 37), (80, 0)]


def atlas_region(name):
    regions = mtd.read_regions(os.path.join(WORK, "MT_COMMANDBAR_COMMON.MTD"))
    x, y, w, h = regions[name]
    with Image.open(os.path.join(WORK, "MT_COMMANDBAR_COMMON.TGA")) as atlas:
        return atlas.crop((x, y, x + w, y + h)).convert("RGBA")


def nine_slice(src, border, size, scale):
    """src's frame, its corners `border` px square scaled by `scale`, stretched round a size canvas."""
    w, h = src.size
    b, sb = border, round(border * scale)
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    W_, H_ = size
    boxes = [(0, b, 0, sb), (b, w - b, sb, W_ - sb), (w - b, w, W_ - sb, W_)]
    rows = [(0, b, 0, sb), (b, h - b, sb, H_ - sb), (h - b, h, H_ - sb, H_)]
    for x0, x1, dx0, dx1 in boxes:
        for y0, y1, dy0, dy1 in rows:
            if (x0, y0) == (b, b):
                continue
            out.paste(src.crop((x0, y0, x1, y1)).resize((dx1 - dx0, dy1 - dy0), Image.LANCZOS), (dx0, dy0))
    return out


def brushed(size, base, spread, seed, angle_step=(1, 1), length=60):
    """A brushed-metal field: noise streaked along angle_step, shaded round base by +-spread."""
    rng = np.random.default_rng(seed)
    w, h = size
    pad = length
    noise = rng.normal(0, 1, (h + 2 * pad, w + 2 * pad))
    acc = np.zeros_like(noise)
    dx, dy = angle_step
    for i in range(length):
        acc += np.roll(np.roll(noise, i * dy, axis=0), i * dx, axis=1)
    acc = acc[pad:pad + h, pad:pad + w]
    acc = (acc - acc.mean()) / (acc.std() + 1e-6)
    yy, xx = np.mgrid[0:h, 0:w]
    sheen = 0.6 * np.cos((xx - yy) / (w + h) * 2 * np.pi * 1.3)
    tone = acc * 0.55 + sheen
    rgb = np.clip(np.array(base)[None, None, :] + tone[:, :, None] * np.array(spread)[None, None, :], 0, 255)
    return Image.fromarray(rgb.astype(np.uint8), "RGB").convert("RGBA")


def bolt_mask(box, grow=0):
    """The bolt filled into box (x0, y0, x1, y1), grown by grow px, as a supersampled L mask at cameo size."""
    x0, y0, x1, y1 = box
    m = Image.new("L", (W * SS, H * SS), 0)
    pts = [((x0 + (x1 - x0) * px / 100) * SS, (y0 + (y1 - y0) * py / 100) * SS) for px, py in BOLT]
    ImageDraw.Draw(m).polygon(pts, fill=255)
    if grow > 0:
        m = m.filter(ImageFilter.MaxFilter(2 * grow * SS + 1))
    return m.resize((W, H), Image.LANCZOS)


def vertical_gradient(top, bottom):
    t = np.linspace(0, 1, H)[:, None, None]
    rgb = np.array(top)[None, None, :] * (1 - t) + np.array(bottom)[None, None, :] * t
    return Image.fromarray(np.repeat(rgb, W, axis=1).astype(np.uint8), "RGB").convert("RGBA")


def draw_bolt(canvas, box, fill_top, fill_bottom, outline, outline_px, highlight, shadow=True):
    if shadow:
        sh = bolt_mask((box[0] + 7, box[1] + 9, box[2] + 7, box[3] + 9), outline_px)
        sh = sh.filter(ImageFilter.GaussianBlur(6))
        canvas.paste(Image.new("RGBA", (W, H), (0, 0, 0, 255)), (0, 0), sh.point(lambda v: v * 0.55))
    if outline_px:
        canvas.paste(Image.new("RGBA", (W, H), outline + (255,)), (0, 0), bolt_mask(box, outline_px))
    body = bolt_mask(box)
    canvas.paste(vertical_gradient(fill_top, fill_bottom), (0, 0), body)
    if highlight:
        inner = bolt_mask((box[0] - 3, box[1] - 4, box[2] - 3, box[3] - 4))
        rim = ImageChops.subtract(body, inner).filter(ImageFilter.GaussianBlur(1))
        canvas.paste(Image.new("RGBA", (W, H), highlight + (255,)), (0, 0), rim)


BOLT_BOX = (104, 16, 236, 184)  # the bolt above the name band, centred across the cameo


def ra_cameo():
    tile = atlas_region("UI_RA_SIDEBAR_BUTTON_REPAIR_ON")
    canvas = brushed((W, H), (164, 168, 178), (15, 15, 16), 7)
    frame = nine_slice(tile, 9, (W, H), 1.6)
    canvas.alpha_composite(frame)
    draw_bolt(canvas, BOLT_BOX, (250, 226, 150), (176, 118, 52), (92, 58, 22), 3, (255, 246, 205))
    return canvas


def td_cameo():
    plate = atlas_region("UI_SIDEBAR_BUTTON_REPAIR_ON")
    canvas = vertical_gradient((40, 54, 60), (16, 23, 26))
    yy, xx = np.mgrid[0:H, 0:W]
    glow = np.exp(-(((xx - W / 2) / (W * 0.42)) ** 2 + ((yy - H * 0.42) / (H * 0.5)) ** 2))
    arr = np.array(canvas).astype(float)
    arr[:, :, :3] += glow[:, :, None] * np.array([18, 26, 28])[None, None, :]
    grid = ((xx % 22 < 17) & (yy % 9 < 4) & ((xx < W * 0.3) | (xx > W * 0.7))).astype(float)
    arr[:, :, :3] += grid[:, :, None] * 9
    canvas = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), "RGBA")
    canvas.alpha_composite(nine_slice(plate, 10, (W, H), 2.2))
    draw_bolt(canvas, BOLT_BOX, (128, 246, 40), (52, 178, 8), (6, 22, 4), 5, None, shadow=False)
    return canvas


def ts_cameo(nod):
    if nod:
        canvas = vertical_gradient((24, 6, 6), (8, 2, 2))
        yy, xx = np.mgrid[0:H, 0:W]
        glow = np.exp(-(((xx - W / 2) / (W * 0.38)) ** 2 + ((yy - H * 0.4) / (H * 0.45)) ** 2))
        arr = np.array(canvas).astype(float)
        arr[:, :, :3] += glow[:, :, None] * np.array([170, 18, 10])[None, None, :]
        canvas = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), "RGBA")
        edge = (150, 118, 52)
    else:
        canvas = brushed((W, H), (104, 120, 130), (18, 20, 22), 11, angle_step=(1, 0), length=90)
        edge = (196, 208, 214)
    d = ImageDraw.Draw(canvas)
    for i, shade in enumerate((edge, tuple(c // 2 for c in edge), (0, 0, 0))):
        d.rectangle((i * 3, i * 3, W - 1 - i * 3, H - 1 - i * 3), outline=shade + (255,), width=3)
    draw_bolt(canvas, BOLT_BOX, (255, 232, 96), (204, 136, 20), (40, 24, 6), 4, (255, 250, 200))
    return canvas


CAMEOS = {
    "BuildIcon_SW_TFPOWER": ra_cameo,
    "BuildIcon_SW_TFPOWERTD": td_cameo,
    "BuildIcon_SW_TFPOWERTS": lambda: ts_cameo(False),
    "BuildIcon_SW_TFPOWERTSN": lambda: ts_cameo(True),
}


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


def main(argv):
    made = {}
    for name, make in CAMEOS.items():
        im = Image.new("RGBA", (W, H), (0, 0, 0, 255))
        im.alpha_composite(make())
        made[name] = im
    if "--preview" in argv:
        sheet = Image.new("RGBA", (W * len(made) + 10 * (len(made) - 1), H), (255, 0, 255, 255))
        for i, im in enumerate(made.values()):
            sheet.paste(im, (i * (W + 10), 0))
        sign = power_off_sign()
        sheet.alpha_composite(sign.resize((SIGN * 2, SIGN * 2), Image.NEAREST), (10, 10))
        sheet.save(argv[argv.index("--preview") + 1])
        return
    for name, im in made.items():
        path = os.path.join(OUT, name + ".tga")
        im.save(path)
        print("wrote", os.path.relpath(path, REPO))
    sign_dir = os.path.join(OUT, "RED_ALERT", "VFX", "tfpwroff")
    os.makedirs(sign_dir, exist_ok=True)
    path = os.path.join(sign_dir, "tfpwroff-0000.tga")
    power_off_sign().save(path)
    print("wrote", os.path.relpath(path, REPO))


if __name__ == "__main__":
    main(sys.argv[1:])
