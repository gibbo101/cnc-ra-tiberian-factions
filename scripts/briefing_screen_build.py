#!/usr/bin/env python3
"""Build the mission briefing screen (docs/campaigns-page.md): a TD mission's backdrop as a TF metal panel with a green
screen, and RA_BRIEFING.BUI with green text and TF's button.

usage: briefing_screen_build.py <mod Data dir>
"""
import os
import struct
import sys
import tempfile
import zlib

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import meg_extract  # noqa: E402
import steam_library  # noqa: E402
from bui_tree import HEADER, headers, micro_floats, parse_all, swap_strings, write_loose  # noqa: E402
from campaigns_backgrounds import (CLEAN_FRAME, LIST_BOX, nine_slice, read_dds, size_of,  # noqa: E402
                                   write_dds)

GUI = "DATA\\ART\\GUI\\RA\\RA_BRIEFING.BUI"
TEXTURES = "DATA\\ART\\TEXTURES\\SRGB\\"
OUT_TEXTURE = "TF_UI_BRIEFING_BG.DDS"
GREEN = (0.45, 1.0, 0.40)
BUTTON = {b"RA_Search_BTN_Blue": b"MenuGreenTextButton"}

# Drawn at twice the 1920x1080 the launcher stretches over the screen; the text and button keep their stock places.
SIZE = (3840, 2160)
OUTER = (21, 20, 2103, 1512)
PANEL = (1090, 90, 2750, 2070)
SCREEN = (1170, 160, 2670, 1840)
DIM = 0.14


def member(meg, name):
    return meg_extract.read_member(steam_library.path(f"common/CnCRemastered/Data/{meg}"), name)


def stock_texture(name):
    with tempfile.NamedTemporaryFile(suffix=".DDS") as f:
        f.write(member("TEXTURES_SRGB.MEG", TEXTURES + name))
        f.flush()
        return read_dds(f.name)


def green_screen(size):
    """The lit green screen under the frame's hole: a soft glow from the middle, crossed by scanlines."""
    out = Image.new("RGBA", size)
    draw = ImageDraw.Draw(out)
    for y in range(size[1]):
        glow = 1 - abs(y / size[1] - 0.5) * 1.2
        line = 0.72 if y % 8 < 3 else 1.0
        red, green, blue = 14 * glow, 18 + 40 * glow, 10 * glow
        draw.line((0, y, size[0], y), fill=(int(red * line), int(green * line), int(blue * line), 255))
    return out


def backdrop():
    _, menu = stock_texture("UI_RA_MENU_BG.DDS")
    header, frame = stock_texture("UI_MISSIONSELECT_BG.DDS")
    menu = menu.convert("RGB").resize(SIZE, Image.LANCZOS)
    out = Image.blend(Image.new("RGB", SIZE), menu, DIM).convert("RGBA")
    metal = frame.crop(CLEAN_FRAME)
    spans = (OUTER[0] + 200, OUTER[2] - 200, OUTER[1] + 400, OUTER[3] - 400)
    out.alpha_composite(nine_slice(frame, OUTER, size_of(PANEL), (60, 60, 60), (34, 34, 34, 34), spans, centre=metal),
                        PANEL[:2])
    hole = (SCREEN[0] + 8, SCREEN[1] + 8, SCREEN[2] - 8, SCREEN[3] - 8)
    out.paste(green_screen(size_of(hole)), hole[:2])
    box_spans = (LIST_BOX[0] + 44, LIST_BOX[2] - 44, LIST_BOX[1] + 44, LIST_BOX[3] - 44)
    out.alpha_composite(nine_slice(frame, LIST_BOX, size_of(SCREEN), (44, 44, 44), (44, 44, 44, 44), box_spans),
                        SCREEN[:2])
    return header, out.resize((SIZE[0] // 2, SIZE[1] // 2), Image.LANCZOS)


def main(data):
    write_dds(os.path.join(data, "ART/TEXTURES/SRGB", OUT_TEXTURE), *backdrop())
    base = member("CONFIG.MEG", GUI)
    roots = parse_all(zlib.decompress(base[HEADER:]))
    (text,) = headers(roots, b"Briefing_Text")
    widget, at = micro_floats(text, 0x03)
    struct.pack_into("<3f", widget, at, *GREEN)
    counts = {}
    for root in roots:
        swap_strings(root, BUTTON, counts)
    assert set(counts) == set(BUTTON), "stock briefing screen changed, its button art was not found"
    write_loose(base, roots, os.path.join(data, "ART/GUI/RA/RA_BRIEFING.BUI"))
    print("wrote", OUT_TEXTURE, "and RA_BRIEFING.BUI")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1])
