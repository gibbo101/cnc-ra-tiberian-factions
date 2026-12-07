#!/usr/bin/env python3
"""Paint the main menu's add-ons notice and the ADD-ONS screen's art: the frame, the logos, the bar tile.

The notice sits top right, mirroring the Westwood plate, and shows while an add-on is not enabled
(scripts/bui_mainmenu_pack_notice.py lays it out, redalert/tf_launcher.cpp shows it). Writes, loose in the
mod's Data/ART/TEXTURES/SRGB/:
  * TF_UI_PACK_PANEL.DDS: the main menu box's steel (UI_RA_MAINMENU_BUTTON_BG in the mod's UI atlas), nine-sliced
    to the panel's size so its bevel keeps its width;
  * TF_UI_PACK_LOGO_<ID>.DDS for each pack in PACK_LOGOS: the game's box-art logo with the pack's tag under it in
    the title's font (Archivo Black, title_work/), in gold;
  * TF_UI_PACK_LOGO_ADDONS.DDS, the notice's own: the mod's title (UI_RA_MAINLOGO.DDS) over ADD-ONS;
  * TF_UI_ADDONS_BAR.DDS: the ADD-ONS screen's progress segment (scripts/bui_addons_build.py), plain TD green;
  * TF_UI_MARK_TICK.DDS and TF_UI_MARK_CROSS.DDS: the online page's add-on marks (scripts/bui_online_build.py).
PANEL and the LAYOUT rects are 1080p core pixels; the layout script converts them.

usage: pack_panel_art.py <mod Data/ART/TEXTURES/SRGB dir>
License: GPL v3.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
import title_logo_build  # noqa: E402

SCRIPT_DIR = Path(__file__).resolve().parent
FONT = SCRIPT_DIR / 'title_work/ArchivoBlack-Regular.ttf'
BOX_REGION = (727, 1818, 723, 557)     # UI_RA_MAINMENU_BUTTON_BG in the UI atlas (menu_art.BOX_REGIONS)
CORNER = 30                            # the box's bevel, kept unscaled by the nine-slice

PANEL = (1414, 24, 453, 290)           # core x, y, w, h: the Westwood plate's mirror, grown down for the button
LAYOUT = {                             # inside the panel, panel pixels
    'logo': (30, 12, 393, 158),        # a pack's logo, as the ADD-ONS screen draws it
    'notice_logo': (40, 6, 373, 146),  # the panel's own: the title over ADD-ONS
    'status': (12, 156, 429, 24),
    'status2': (12, 182, 429, 24),
    'button': (12, 220, 429, 50),
}
NOTICE_SOURCE, NOTICE_TAG = 'UI_RA_MAINLOGO.DDS', 'ADD-ONS'   # the mod's title, in the SRGB dir
SCALE = 2                              # logo texture pixels per core pixel, for a sharp logo at 4K
# The frame stays at the menu box's own scale: shrunk much further (a 2x texture on a 1280x800 screen) its fine
# horizontal grain bands, as the launcher draws menu images without mipmaps.
FRAME_SCALE = 1
# Pack id -> (logo source, tag under it), in the order of PACKS in redalert/tf_launcher.cpp. A source that is text is
# painted as a gold wordmark: RA2's files hold no logo without its jets.
PACK_LOGOS = {
    'TSHD': (SCRIPT_DIR / 'title_work/key-art/tiberiansun-logo_2x.png', 'HD ASSETS'),
    'TSMUSIC': (SCRIPT_DIR / 'title_work/key-art/tiberiansun-logo_2x.png', 'MUSIC'),
    'RA2MUSIC': (SCRIPT_DIR / 'title_work/key-art/redalert2-logo.png', 'MUSIC'),
    'TSMAPS': (SCRIPT_DIR / 'title_work/key-art/tiberiansun-logo_2x.png', 'THEATRES'),
    'RA2MAPS': (SCRIPT_DIR / 'title_work/key-art/redalert2-logo.png', 'THEATRES'),
}
BAR_GREEN = (54, 191, 0, 255)
MARK_RED = (224, 36, 24, 255)
MARK_SIZE, MARK_SUPERSAMPLE = 64, 4
MARKS = {                              # texture -> colour and stroke, in the 0..1 square
    'TICK': (BAR_GREEN, ((0.16, 0.54), (0.40, 0.78), (0.86, 0.22))),
    'CROSS': (MARK_RED, ((0.2, 0.2), (0.8, 0.8)), ((0.8, 0.2), (0.2, 0.8))),
}
GOLD_TOP, GOLD_BOTTOM = (255, 232, 150), (196, 132, 34)


def frame(atlas):
    """The box region nine-sliced to the panel's size, at FRAME_SCALE."""
    x, y, w, h = BOX_REGION
    src = atlas.crop((x, y, x + w, y + h))
    W, H = PANEL[2] * FRAME_SCALE, PANEL[3] * FRAME_SCALE
    c = CORNER
    out = Image.new('RGBA', (W, H))
    cols = ((0, c, 0, c), (c, w - c, c, W - c), (w - c, w, W - c, W))
    rows = ((0, c, 0, c), (c, h - c, c, H - c), (h - c, h, H - c, H))
    for sx0, sx1, dx0, dx1 in cols:
        for sy0, sy1, dy0, dy1 in rows:
            out.paste(src.crop((sx0, sy0, sx1, sy1)).resize((dx1 - dx0, dy1 - dy0), Image.LANCZOS), (dx0, dy0))
    return out


def gold_text(text, height):
    """Text in the title's font, gold top to bottom, with a dark outline and a soft shadow."""
    font = ImageFont.truetype(str(FONT), height)
    left, top, right, bottom = font.getbbox(text)
    pad = height // 4
    size = (right - left + 2 * pad, bottom - top + 2 * pad)
    mask = Image.new('L', size)
    ImageDraw.Draw(mask).text((pad - left, pad - top), text, font=font, fill=255)
    ramp = np.linspace(0, 1, size[1])[:, None, None]
    rgb = (np.array(GOLD_TOP) * (1 - ramp) + np.array(GOLD_BOTTOM) * ramp).repeat(size[0], axis=1)
    face = Image.fromarray(rgb.astype(np.uint8), 'RGB').convert('RGBA')
    face.putalpha(mask)
    rim = mask.filter(ImageFilter.MaxFilter(2 * (height // 14) + 1))
    shadow = rim.filter(ImageFilter.GaussianBlur(height // 10))
    out = Image.new('RGBA', size)
    out.paste((0, 0, 0, 200), (height // 16, height // 16), shadow)
    out.paste((40, 20, 0, 255), (0, 0), rim)
    out.alpha_composite(face)
    return out


def logo(source, tag, rect='logo', tag_share=5, gap=0):
    """A logo (an image, or text as a gold wordmark) above its tag, filling the LAYOUT rect at SCALE; the tag is
    1/tag_share of the height, `gap` pixels below the logo."""
    W, H = LAYOUT[rect][2] * SCALE, LAYOUT[rect][3] * SCALE
    art = gold_text(source, H) if isinstance(source, str) else Image.open(source).convert('RGBA')
    art = art.crop(art.getbbox())
    label = gold_text(tag, H // tag_share)
    art.thumbnail((W, H - label.height - gap), Image.LANCZOS)
    out = Image.new('RGBA', (W, H))
    out.alpha_composite(art, ((W - art.width) // 2, (H - label.height - gap - art.height) // 2))
    out.alpha_composite(label, ((W - label.width) // 2, H - label.height))
    return out


def mark(colour, *strokes):
    """A square mark: each stroke a polyline in `colour` over a dark outline, drawn large and scaled down."""
    side = MARK_SIZE * MARK_SUPERSAMPLE
    img = Image.new('RGBA', (side, side))
    draw = ImageDraw.Draw(img)
    for width, fill in ((int(side * 0.2), (0, 0, 0, 200)), (int(side * 0.12), colour)):
        for stroke in strokes:
            points = [(x * side, y * side) for x, y in stroke]
            draw.line(points, fill=fill, width=width, joint='curve')
            for x, y in points:
                draw.ellipse((x - width / 2, y - width / 2, x + width / 2, y + width / 2), fill=fill)
    return img.resize((MARK_SIZE, MARK_SIZE), Image.LANCZOS)


def write_marks(srgb):
    """The online page's tick and cross, as DDS in `srgb`."""
    for name, (colour, *strokes) in MARKS.items():
        art = title_logo_build.bleed(mark(colour, *strokes))
        (srgb / f'TF_UI_MARK_{name}.DDS').write_bytes(title_logo_build.dds_bytes(art))


def main(srgb_dir):
    srgb = Path(srgb_dir)
    atlas = Image.open(srgb / title_logo_build.ATLAS).convert('RGBA')
    (srgb / 'TF_UI_PACK_PANEL.DDS').write_bytes(title_logo_build.dds_bytes(title_logo_build.bleed(frame(atlas))))
    for pack, (source, tag) in PACK_LOGOS.items():
        art = title_logo_build.bleed(logo(source, tag))
        (srgb / f'TF_UI_PACK_LOGO_{pack}.DDS').write_bytes(title_logo_build.dds_bytes(art))
    notice = title_logo_build.bleed(logo(srgb / NOTICE_SOURCE, NOTICE_TAG, 'notice_logo', 4, 8))
    (srgb / 'TF_UI_PACK_LOGO_ADDONS.DDS').write_bytes(title_logo_build.dds_bytes(notice))
    (srgb / 'TF_UI_ADDONS_BAR.DDS').write_bytes(title_logo_build.dds_bytes(Image.new('RGBA', (16, 16), BAR_GREEN)))
    write_marks(srgb)
    print('wrote the notice, the ADD-ONS bar, the online marks and', len(PACK_LOGOS) + 1, 'logo(s) in', srgb)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
