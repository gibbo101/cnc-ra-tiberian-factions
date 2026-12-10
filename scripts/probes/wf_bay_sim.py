#!/usr/bin/env python3
"""How much of a unit waiting in a TS war factory's bay shows past the shut door, and how far back it must wait.

Composites the packed art as the game layers it: the factory body, the unit at its seat, the near face, the shut
door. A unit pixel the near face and door leave uncovered shows. Seats are leptons below the plot's north edge;
the factory's canvases centre on its 3x3 plot, whole cells at 128 px each.
--switch: how deep, leaving with the door open, the unit's full art stops showing above the doorway (over the
roof); the antenna-less bay frames draw until then (UnitClass::TF_Hides_Antenna).

Usage: wf_bay_sim.py UNIT FRAMES SEAT [--mobile | --nod] [--search | --switch |
       --still OUT.png [--tint] | --walk CLEAR OUT.png]
--walk: the unit walking out from SEAT in 32-lepton steps, under the near face until CLEAR.   (FRAMES: 60 or 48-59 or 16,48;
       the Titan's legs and upper body together: 48-59+112)
License: GPL v3.
"""
import functools
import glob
import io
import json
import os
import re
import sys
import zipfile

import numpy as np
from PIL import Image

REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(REPO, "scripts"))
import asset_packs  # noqa: E402

CANVAS_PX = 128 / 24  # war factory canvas px per classic px
LEP_PX = 128 / 256  # war factory canvas px per lepton
PLOT_HALF = 192  # canvas px from the 3x3 plot's centre to its edge


def plot_corner(size):
    """The 3x3 plot's north-west corner on a factory canvas of this size."""
    return size[0] / 2 - PLOT_HALF, size[1] / 2 - PLOT_HALF


@functools.lru_cache(maxsize=None)
def shapes(name):
    """The object's art ZIP and its shape number -> member map from the tileset XML."""
    path = glob.glob(f"{REPO}/asset-packs/*/Data/ART/TEXTURES/SRGB/RED_ALERT/*/{name}.ZIP")[0]
    return path, asset_packs.shape_frames(name, os.path.basename(os.path.dirname(path)))


@functools.lru_cache(maxsize=None)
def frame(name, i):
    path, members = shapes(name)
    z = zipfile.ZipFile(path)
    by_lower = {n.lower(): n for n in z.namelist()}
    tga = by_lower[members[i].lower()]
    meta = json.loads(z.read(by_lower[tga.lower()[:-4] + ".meta"]))
    img = Image.open(io.BytesIO(z.read(tga))).convert("RGBA")
    canvas = Image.new("RGBA", tuple(meta["size"]), (0, 0, 0, 0))
    canvas.paste(img, tuple(meta["crop"][:2]))
    return canvas


def stub_width(unit):
    text = open(f"{REPO}/scripts/build_tfassets.sh").read()
    m = re.search(rf'"\$TMPDIR/{unit.lower()}_stub\.shp" (\d+) (\d+)', text)
    return int(m.group(1))


def opaque(img):
    return np.asarray(img)[..., 3] > 128


def door_stages(factory):
    return len(shapes(factory + "DR")[1]) // 2


def unit_mask(unit, layers, seat, size):
    """The unit's drawn pixels on the factory canvas: layers are frames drawn over each other (legs, upper body)."""
    scale = CANVAS_PX / (frame(unit, layers[0]).width / stub_width(unit))
    mask = np.zeros((size[1], size[0]), bool)
    for i in layers:
        img = frame(unit, i)
        img = img.resize((round(img.width * scale), round(img.height * scale)), Image.LANCZOS)
        layer = Image.new("RGBA", size, (0, 0, 0, 0))
        plot_x, plot_y = plot_corner(size)
        cx, cy = plot_x + 384 * LEP_PX, plot_y + seat * LEP_PX
        layer.paste(img, (round(cx - img.width / 2), round(cy - img.height / 2)), img)
        mask |= np.asarray(layer)[..., 3] > 96
    return mask


def unit_layer(unit, layers, seat, size):
    """The unit's art on the factory canvas, as unit_mask places it."""
    scale = CANVAS_PX / (frame(unit, layers[0]).width / stub_width(unit))
    layer = Image.new("RGBA", size, (0, 0, 0, 0))
    plot_x, plot_y = plot_corner(size)
    cx, cy = plot_x + 384 * LEP_PX, plot_y + seat * LEP_PX
    for i in layers:
        img = frame(unit, i)
        img = img.resize((round(img.width * scale), round(img.height * scale)), Image.LANCZOS)
        layer.alpha_composite(img, (round(cx - img.width / 2), round(cy - img.height / 2)))
    return layer


def still(unit, layers, seat, factory, out, shown=None):
    """The factory with the unit waiting at seat behind the shut door, drawn as the game layers them; shown
    pixels (unit_mask & ~cover) tinted red when given."""
    body = frame(factory, 0).copy()
    body.alpha_composite(unit_layer(unit, layers, seat, body.size))
    body.alpha_composite(frame(factory + "NF", 0))
    body.alpha_composite(frame(factory + "DR", 0))
    if shown is not None:
        a = np.asarray(body).copy()
        a[shown] = (a[shown] * 0.4 + np.array([255, 0, 0, 255]) * 0.6).astype(np.uint8)
        body = Image.fromarray(a)
    bg = Image.new("RGBA", body.size, (58, 64, 48, 255))
    bg.alpha_composite(body)
    bg.convert("RGB").save(out)


def walk_still(unit, layers, pos, factory, clear):
    """The factory with its door open and the unit walking out at pos: drawn under the near face and door until
    pos reaches clear (the walker sort clamp), over them after."""
    body = frame(factory, 0).copy()
    over = [frame(factory + "NF", 0), frame(factory + "DR", door_stages(factory) - 1)]
    sprite = unit_layer(unit, layers, pos, body.size)
    for img in ([sprite] + over) if pos < clear else (over + [sprite]):
        body.alpha_composite(img)
    bg = Image.new("RGBA", body.size, (58, 64, 48, 255))
    bg.alpha_composite(body)
    return bg.convert("RGB")


def visible(unit, frames, seat, factory):
    nf = frame(factory + "NF", 0)
    cover = opaque(nf) | opaque(frame(factory + "DR", 0))
    return max(int((unit_mask(unit, layers, seat, nf.size) & ~cover).sum()) for layers in frames)


def clear_of_roof(unit, frames, seat, factory):
    """The first depth past the seat at which, with the door open, no unit pixel shows above the doorway."""
    nf = frame(factory + "NF", 0)
    shut = opaque(frame(factory + "DR", 0))
    cover = opaque(nf) | opaque(frame(factory + "DR", door_stages(factory) - 1))
    roof = np.zeros_like(shut)
    roof[: np.nonzero(shut.any(axis=1))[0].min()] = True
    for depth in range(seat, seat + 400, 2):
        if all(not (unit_mask(unit, layers, depth, nf.size) & ~cover & roof).any() for layers in frames):
            return depth
    return None


def main(argv):
    unit, spec, seat = argv[0], argv[1], int(argv[2])
    factory = "TSDWEAP" if "--mobile" in argv else ("TSNWEAP" if "--nod" in argv else "TSWEAP")
    frames = []
    for part in spec.split(","):
        steps, _, over = part.partition("+")
        a, _, b = steps.partition("-")
        frames += [[i] + ([int(over)] if over else []) for i in range(int(a), int(b or a) + 1)]
    if "--still" in argv:
        out = argv[argv.index("--still") + 1]
        nf = frame(factory + "NF", 0)
        cover = opaque(nf) | opaque(frame(factory + "DR", 0))
        shown = unit_mask(unit, frames[0], seat, nf.size) & ~cover if "--tint" in argv else None
        still(unit, frames[0], seat, factory, out, shown)
        return
    if "--walk" in argv:
        clear, out = int(argv[argv.index("--walk") + 1]), argv[argv.index("--walk") + 2]
        steps = [walk_still(unit, frames[k % len(frames)], pos, factory, clear)
                 for k, pos in enumerate(range(seat, seat + 320, 32))]
        sheet = Image.new("RGB", (steps[0].width * len(steps), steps[0].height))
        for k, img in enumerate(steps):
            sheet.paste(img, (k * img.width, 0))
        sheet.save(out)
        return
    if "--switch" in argv:
        print(f"{unit} from {seat}: clear of the roof at {clear_of_roof(unit, frames, seat, factory)}")
        return
    if "--search" not in argv:
        print(f"{unit} at {seat}: {visible(unit, frames, seat, factory)} px show")
        return
    for pull in range(0, 200, 8):
        shown = visible(unit, frames, seat - pull, factory)
        print(f"{unit} {pull} leptons back: {shown} px show")
        if shown <= 12:
            break


if __name__ == "__main__":
    main(sys.argv[1:])
