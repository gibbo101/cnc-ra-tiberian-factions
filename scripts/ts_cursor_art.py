#!/usr/bin/env python3
"""Write TS's cursors as launcher pointers (docs/launcher-vs-dll-ownership.md): the power bolts, the EM pulse, the
nuke, the air strike, the Carryall's tote and TF's Radar Scan sweeps, drawn in HD by scripts/ts_cursor_hd.py, on spare
RPG pointers of loose MOUSEPOINTERS(X2).XML.

usage: ts_cursor_art.py

The launcher layer (redalert/tf_launcher.cpp, Aim_Pointer) picks these pointer ids. License: GPL v3.
"""
import os
import re
import struct

from PIL import Image

import meg_extract
import steam_library
import ts_cursor_hd
import ts_mix
from power_button_art import OUT, REPO, write_dds

TS_DIR = steam_library.path("common/Command & Conquer Tiberian Sun")
CONFIG = str(steam_library.path("common/CnCRemastered/Data/CONFIG.MEG"))
XML_OUT = os.path.join(REPO, "resources", "remaster_mods", "Vanilla_RA", "Data", "XML")

# pointer name: (texture base, first TS frame or None for TF's own, frame count, seconds a frame); TS's frames from
# OpenTS mouse.cpp MouseControl
POINTERS = {
    "POINTER_LOOT": ("icon_tf_power", 329, 16, 0.067),  # MOUSE_TOGGLE_POWER
    "POINTER_LOOT_INACTIVE": ("icon_tf_no_power", 345, 1, 0.1),  # MOUSE_NO_TOGGLE_POWER
    "POINTER_VENDOR": ("icon_tf_em_pulse", 357, 20, 0.1),  # MOUSE_EM_PULSE
    "POINTER_VENDOR_INACTIVE": ("icon_tf_em_pulse_range", 377, 1, 0.1),  # MOUSE_EM_PULSE_RANGE
    "POINTER_OPEN_TREASURE": ("icon_tf_ts_nuke", 319, 10, 0.133),  # MOUSE_NUCLEAR_BOMB
    "POINTER_OPEN_TREASURE_INACTIVE": ("icon_tf_air_strike", 279, 20, 0.133),  # MOUSE_AIR_STRIKE
    "POINTER_NPC_DIALOG": ("icon_tf_tote", 78, 10, 0.133),  # MOUSE_TOTE
    "POINTER_NPC_DIALOG_INACTIVE": ("icon_tf_radar_scan", None, 24, 0.067),  # the GDI Radar Scan
    "POINTER_CHAT": ("icon_tf_radar_scan_nod", None, 24, 0.067),  # the Nod Radar Scan
}
X2 = 96  # the X2 pointer canvas; the plain one is half


def shp_frames(data):
    """TS SHP frames as (x, y, w, h, pixels) on the shared canvas."""
    _, cw, ch, count = struct.unpack_from("<HHHH", data, 0)
    frames = []
    for f in range(count):
        x, y, w, h = struct.unpack_from("<HHHH", data, 8 + f * 24)
        flags, = struct.unpack_from("<I", data, 16 + f * 24)
        offset, = struct.unpack_from("<I", data, 28 + f * 24)
        pix = bytearray(w * h)
        if offset and w and h:
            if flags & 2:
                p = offset
                for row in range(h):
                    end = p + struct.unpack_from("<H", data, p)[0]
                    q, col = p + 2, 0
                    while q < end:
                        if data[q] == 0:
                            col += data[q + 1]
                            q += 2
                        else:
                            pix[row * w + col] = data[q]
                            col += 1
                            q += 1
                    p = end
            else:
                pix[:] = data[offset:offset + w * h]
        frames.append((x, y, w, h, bytes(pix)))
    return (cw, ch), frames


def load_ts():
    mix = open(os.path.join(TS_DIR, "TIBSUN.MIX"), "rb").read()
    shp = ts_mix.member(ts_mix.member(mix, "CONQUER.MIX"), "MOUSE.SHP")
    pal = ts_mix.member(ts_mix.member(mix, "CACHE.MIX"), "MOUSEPAL.PAL")
    palette = [tuple(min(255, b * 255 // 63) for b in pal[i * 3:i * 3 + 3]) for i in range(256)]
    return shp_frames(shp), palette


def rgba(canvas, frame, palette):
    x, y, w, h, pix = frame
    im = Image.new("RGBA", canvas, (0, 0, 0, 0))
    px = im.load()
    for i, c in enumerate(pix):
        if c:
            px[x + i % w, y + i // w] = palette[c] + (255,)
    return im


def rewrite_entry(xml, name, texture, hot, delay):
    pattern = re.compile(r'(<MousePointerDataClass Name="%s">.*?</MousePointerDataClass>)' % name, re.S)
    entry = pattern.search(xml)
    assert entry, name
    body = entry.group(1)
    body = re.sub(r"<BaseTextureName>.*?</BaseTextureName>", "<BaseTextureName> %s </BaseTextureName>" % texture, body)
    body = re.sub(r"<HotX>.*?</HotX>", "<HotX> %d </HotX>" % hot, body)
    body = re.sub(r"<HotY>.*?</HotY>", "<HotY> %d </HotY>" % hot, body)
    body = re.sub(r"<AnimDelaySeconds>.*?</AnimDelaySeconds>", "<AnimDelaySeconds> %s </AnimDelaySeconds>" % delay,
                  body)
    return xml[:entry.start()] + body + xml[entry.end():]


def main():
    made = {name: ts_cursor_hd.DRAW[name]() for name in POINTERS}
    for name, ims in made.items():
        assert len(ims) == POINTERS[name][2], name
    for name, ims in made.items():
        base = POINTERS[name][0].upper()
        for i, im in enumerate(ims):
            write_dds(os.path.join(OUT, "%s_X2_%02d.DDS" % (base, i)), im)
            write_dds(os.path.join(OUT, "%s_%02d.DDS" % (base, i)), im.resize((X2 // 2, X2 // 2), Image.LANCZOS))
        print("wrote %s: %d frames" % (base, len(ims)))
    for member, suffix, hot in (("MOUSEPOINTERS.XML", "", X2 // 4), ("MOUSEPOINTERSX2.XML", "_X2", X2 // 2)):
        xml = meg_extract.read_member(CONFIG, "DATA\\XML\\" + member).decode("utf-8")
        for name, (base, _, _, delay) in POINTERS.items():
            xml = rewrite_entry(xml, name, base + suffix + ".tga", hot, delay)
        path = os.path.join(XML_OUT, member)
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(xml)
        print("wrote", os.path.relpath(path, REPO))


if __name__ == "__main__":
    main()
