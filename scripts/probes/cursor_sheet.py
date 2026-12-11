#!/usr/bin/env python3
"""Draw TF's cursors on one sheet at the launcher's X2 size: the TD and RA pointers TF uses beside TS's, as TS
draws them and as scripts/ts_cursor_hd.py redraws them, for the TS cursor HD pass.

usage: cursor_sheet.py OUT.png
"""
import io
import os
import re
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import meg_extract  # noqa: E402
import steam_library  # noqa: E402
import ts_cursor_art as ts  # noqa: E402
import ts_cursor_hd  # noqa: E402

DATA = steam_library.path("common/CnCRemastered/Data")
CONFIG = str(DATA / "CONFIG.MEG")
TEXTURES = str(DATA / "TEXTURES_SRGB.MEG")
STOCK = [  # the TD and RA pointers Aim_Pointer and the unit actions TF uses show
    ("POINTER_PLAYER_SUPERWEAPON", "superweapon"),
    ("POINTER_PLAYER_SUPERWEAPON_SELECT", "Chronosphere"),
    ("POINTER_RALLY", "Chrono target"),
    ("POINTER_PLAYER_SUPERWEAPON_AIRSTRIKE", "air strike"),
    ("POINTER_PLAYER_SUPERWEAPON_IONCANNON", "Ion Cannon"),
    ("POINTER_PLAYER_SUPERWEAPON_NUKE", "nuke"),
    ("POINTER_BOARD_TRANSPORT", "enter (Carryall now)"),
]
TS_LABELS = {
    "POINTER_LOOT": "power",
    "POINTER_LOOT_INACTIVE": "no power",
    "POINTER_VENDOR": "EM pulse",
    "POINTER_VENDOR_INACTIVE": "EM out of range",
    "POINTER_OPEN_TREASURE": "TS nuke",
    "POINTER_OPEN_TREASURE_INACTIVE": "TS air strike",
    "POINTER_NPC_DIALOG": "tote",
    "POINTER_NPC_DIALOG_INACTIVE": "GDI radar scan",
    "POINTER_CHAT": "Nod radar scan",
}
CELL = 96
FRAMES = 3  # frames shown per pointer, spread over its animation
GROUND = (62, 84, 52, 255)


def stock_frames(xml, name):
    base = re.search(r'Name="%s">.*?<BaseTextureName>\s*(\S+?)\.tga\s*<' % name, xml, re.S | re.I).group(1).upper()
    index = meg_extract.member_index(TEXTURES)
    names = sorted(n for n in index if re.search(r"\\%s_\d\d\.DDS$" % re.escape(base), n))
    return [Image.open(io.BytesIO(meg_extract.read_member(TEXTURES, n))).convert("RGBA") for n in names]


def reach(canvas, ims):
    """How far any frame's pixels run from TS's hotspot, the canvas centre."""
    cx, cy = canvas[0] / 2, canvas[1] / 2
    boxes = [im.getbbox() for im in ims if im.getbbox()]
    return max([1] + [max(cx - b[0], b[2] - cx, cy - b[1], b[3] - cy) for b in boxes])


def ts_frames():
    (canvas, frames), palette = ts.load_ts()
    cut = {n: [ts.rgba(canvas, frames[f + i], palette) for i in range(c)]
           for n, (_, f, c, _) in ts.POINTERS.items() if f is not None}
    out = {}
    for n in cut:
        scale = (CELL / 2 - 2) / reach(canvas, cut[n])
        made = []
        for im in cut[n]:
            big = im.resize((canvas[0] * 8, canvas[1] * 8), Image.NEAREST)
            big = big.resize((round(canvas[0] * scale), round(canvas[1] * scale)), Image.LANCZOS)
            tile = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
            tile.paste(big, (round(CELL / 2 - canvas[0] / 2 * scale), round(CELL / 2 - canvas[1] / 2 * scale)), big)
            made.append(tile)
        out[n] = made
    return out


def pick(frames):
    if len(frames) <= FRAMES:
        return frames
    return [frames[i * (len(frames) - 1) // (FRAMES - 1)] for i in range(FRAMES)]


def main(out_path):
    xml = meg_extract.read_member(CONFIG, "DATA\\XML\\MOUSEPOINTERSX2.XML").decode("utf-8")
    rows = [("TD / RA (stock)", [(label, stock_frames(xml, name)) for name, label in STOCK])]
    made = ts_frames()
    rows.append(("TS as TS draws them", [(TS_LABELS[n], made[n]) for n in made]))
    rows.append(("TS in HD, seen from above", [(TS_LABELS[n], ts_cursor_hd.DRAW[n]()) for n in ts.POINTERS]))
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 13)
    head = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 16)
    group_w = CELL * FRAMES + 12
    cols = max(len(items) for _, items in rows)
    per_row = 4
    lines = sum((len(items) + per_row - 1) // per_row for _, items in rows)
    sheet = Image.new("RGBA", (group_w * per_row + 20, lines * (CELL + 26) + len(rows) * 30 + 10), GROUND)
    draw = ImageDraw.Draw(sheet)
    y = 8
    for title, items in rows:
        draw.text((10, y), title, font=head, fill=(255, 255, 255, 255))
        y += 26
        for k, (label, frames) in enumerate(items):
            x = 10 + (k % per_row) * group_w
            if k and k % per_row == 0:
                y += CELL + 26
            for i, im in enumerate(pick(frames)):
                sheet.alpha_composite(im.resize((CELL, CELL)), (x + i * CELL, y))
            draw.text((x, y + CELL + 4), label, font=font, fill=(235, 235, 235, 255))
        y += CELL + 30
    sheet.save(out_path)
    print("wrote", out_path, cols)


if __name__ == "__main__":
    main(sys.argv[1])
