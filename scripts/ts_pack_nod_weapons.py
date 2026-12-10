#!/usr/bin/env python3
"""TS Nod's weapon art and reports (docs/ts-nod-faction.md), from Tiberian Sun's own files, into the TS packs.

TORPEDO.SHP, the Banshee's and Cyborg Commando's plasma shot, decodes against ANIM.PAL (art.ini [TORPEDO]
AnimPalette=yes) and is smoothly upscaled x9 into a round glow on a 72x72 canvas as TSTORPED: its classic stub is
9x9 with 3 frames (hq4x would square off the 3-pixel last frame). LASTUR1,
OBELRAY1, OBELPOWR (the Obelisk's charge), CLOAK5 (cloaking), REPAIR11 (the Repair Vehicle), CYGUN1 and SCRIN5B ship as TS<NAME>.WAV (MS-ADPCM, 22050 Hz mono) with their RAC_/RAR_SFX_ events.
The Cyborg Reaper's are Firestorm's: FIREWEB1 (its net) and SPIDDIE1 (its cry when hurt), and its net's art: WEBGUY,
the struggling soldier TS draws in place of a webbed one (on the TS infantry canvas, UNITTEM.PAL, over its shadow
frames), as TSWEBGUY, and the Web particle (ANIM.PAL, 25% translucent) as TSWEB, both hq4x-upscaled.
The AUDs decode with ts_aud_decode.py (ffmpeg's own AUD reader errors at end of file).

Usage: ts_pack_nod_weapons.py
License: GPL v3.
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import asset_packs  # noqa: E402
import steam_library  # noqa: E402
import ts_shp  # noqa: E402
from c3_tank_fx import write_zip  # noqa: E402
from ts_nod_sidebar import EXTRACT, TS_DIR  # noqa: E402
from ts_pack_pods import patch_tileset, write_zip as write_tiles  # noqa: E402
from ts_pack_towerfx import canvas_dims, hq4x  # noqa: E402

SOUNDS = ("LASTUR1", "OBELRAY1", "OBELPOWR", "CYGUN1", "SCRIN5B", "CLOAK5", "REPAIR11")
FS_SOUNDS = ("FIREWEB1", "SPIDDIE1")
INFANTRY_CANVAS = (267, 208)
# TS infantry px to TF's TS infantry canvas: TS E1 stands 21 px tall, TSE1 60. WEBGUY shares E1's 61x61 frame.
INFANTRY_SCALE = 2.8
WEBGUY_FRAMES = 6
SHADOW_ALPHA = 90
TORPEDO_CANVAS = 72
TORPEDO_SCALE = 9


def extract(tmp, mix, names, archive="TIBSUN.MIX"):
    subprocess.run([sys.executable, EXTRACT, steam_library.path(f"{TS_DIR}/{archive}"), mix, "extract", tmp, *names],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def fill_clear(im):
    """The frame's RGB with each clear pixel taking its nearest lit pixel's colour, so an upscale has no dark fringe."""
    lit = [(x, y) for y in range(im.height) for x in range(im.width) if im.getpixel((x, y))[3]]
    rgb = im.convert("RGB")
    for y in range(im.height):
        for x in range(im.width):
            if not im.getpixel((x, y))[3]:
                rgb.putpixel((x, y), im.getpixel(min(lit, key=lambda p: (p[0] - x) ** 2 + (p[1] - y) ** 2))[:3])
    return rgb


def torpedo(tmp):
    extract(tmp, "CONQUER.MIX", ["TORPEDO.SHP"])
    extract(tmp, "CACHE.MIX", ["ANIM.PAL"])
    pal = ts_shp.load_pal(os.path.join(tmp, "ANIM.PAL"))
    _, raw = ts_shp.decode_shp(os.path.join(tmp, "TORPEDO.SHP"))
    frames = []
    for f in raw:
        im = ts_shp.frame_to_rgba(f, pal, remap=None)
        lit = im.getbbox()
        radius = (lit[2] - lit[0]) * TORPEDO_SCALE / 2
        rgb = fill_clear(im).resize((im.width * TORPEDO_SCALE, im.height * TORPEDO_SCALE), Image.BICUBIC)
        glow = Image.new("L", rgb.size, 0)
        c = (rgb.width - 1) / 2
        glow.putdata([max(0, min(255, round(255 * (radius - ((x - c) ** 2 + (y - c) ** 2) ** 0.5) / 3)))
                      for y in range(rgb.height) for x in range(rgb.width)])
        ball = rgb.convert("RGBA")
        ball.putalpha(glow)
        canvas = Image.new("RGBA", (TORPEDO_CANVAS, TORPEDO_CANVAS), (0, 0, 0, 0))
        canvas.alpha_composite(ball, ((TORPEDO_CANVAS - ball.width) // 2, (TORPEDO_CANVAS - ball.height) // 2))
        frames.append(canvas)
    write_zip("TSTORPED", frames)


def webguy(tmp, pal):
    """WEBGUY's struggle frames, each over its shadow frame, on the TS infantry canvas at TF's TS infantry scale."""
    _, raw = ts_shp.decode_shp(os.path.join(tmp, "WEBGUY.SHP"))
    frames = []
    for k in range(WEBGUY_FRAMES):
        body = ts_shp.frame_to_rgba(raw[k], pal)
        shadow = ts_shp.frame_to_rgba(raw[k + WEBGUY_FRAMES], pal).split()[3].point(lambda a: SHADOW_ALPHA if a else 0)
        layer = Image.new("RGBA", body.size, (0, 0, 0, 0))
        layer.putalpha(shadow)
        layer.alpha_composite(body)
        big = hq4x(layer)
        size = round(layer.width * INFANTRY_SCALE)
        big = big.resize((size, size), Image.LANCZOS)
        canvas = Image.new("RGBA", INFANTRY_CANVAS, (0, 0, 0, 0))
        canvas.alpha_composite(big, ((INFANTRY_CANVAS[0] - size) // 2, (INFANTRY_CANVAS[1] - size) // 2))
        frames.append(canvas)
    write_tiles(asset_packs.art_zip("TSWEBGUY", "UNITS"), "tswebguy", frames)
    patch_tileset(asset_packs.tileset_xml("TSWEBGUY", "UNITS"), "TSWEBGUY", len(frames))


def web(tmp):
    """The Reaper's net art: TSWEBGUY and the TSWEB particle."""
    extract(tmp, "ECACHE01.MIX", ["WEBGUY.SHP", "WEB.SHP"], archive="expand01.mix")
    extract(tmp, "CACHE.MIX", ["ANIM.PAL", "UNITTEM.PAL"])
    webguy(tmp, ts_shp.load_pal(os.path.join(tmp, "UNITTEM.PAL")))
    pal = ts_shp.load_pal(os.path.join(tmp, "ANIM.PAL"))
    (w, h), raw = ts_shp.decode_shp(os.path.join(tmp, "WEB.SHP"))
    cw, ch = canvas_dims(w, h)
    frames = []
    for f in raw:
        big = hq4x(ts_shp.frame_to_rgba(f, pal))
        big.putalpha(big.split()[3].point(lambda a: a * 3 // 4))
        canvas = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
        canvas.alpha_composite(big, ((cw - big.width) // 2, (ch - big.height) // 2))
        frames.append(canvas)
    write_tiles(asset_packs.art_zip("TSWEB", "VFX"), "tsweb", frames)
    patch_tileset(asset_packs.tileset_xml("TSWEB", "VFX"), "TSWEB", len(frames))
    print(f"TSWEB {len(frames)} frames, canvas {cw}x{ch}, stub {cw // 8}x{ch // 8}")


def event(side, name):
    return (f'  <SFXEvent Name="{side}_SFX_{name}" Preset="_PRESET_MD_MOBIUS_2D">\n'
            "    <IsPreset> False </IsPreset>\n    <MinPitch>100</MinPitch>\n    <MaxPitch>100</MaxPitch>\n"
            f"    <SampleNamesList>\n      <entry> {name}.WAV </entry>\n    </SampleNamesList>\n  </SFXEvent>\n")


def add_events(name):
    path = asset_packs.sfx_xml(name, localized=False)
    xml = open(path, encoding="utf-8", newline="").read()
    if f'"RAR_SFX_{name}"' in xml:
        return
    idx = xml.rindex("</SFXEvents>")
    open(path, "w", encoding="utf-8", newline="").write(xml[:idx] + event("RAC", name) + event("RAR", name)
                                                        + xml[idx:])


def sounds(tmp):
    extract(tmp, "SOUNDS.MIX", [f"{s}.AUD" for s in SOUNDS])
    extract(tmp, "SOUNDS01.MIX", [f"{s}.AUD" for s in FS_SOUNDS], archive="expand01.mix")
    for aud in SOUNDS + FS_SOUNDS:
        pcm = os.path.join(tmp, f"{aud}.pcm.wav")
        subprocess.run([sys.executable, os.path.join(HERE, "ts_aud_decode.py"), os.path.join(tmp, f"{aud}.AUD"), pcm],
                       check=True, stdout=subprocess.DEVNULL)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", pcm, "-c:a", "adpcm_ms", "-ar", "22050", "-ac", "1",
                        asset_packs.sound_wav(f"TS{aud}")], check=True)
        add_events(f"TS{aud}")
        print(f"wrote TS{aud}.WAV")


def main():
    if EXTRACT is None:
        sys.exit("ts_pack_nod_weapons.py: tools/ts_extract.py not found beside the repo")
    with tempfile.TemporaryDirectory() as tmp:
        torpedo(tmp)
        web(tmp)
        sounds(tmp)


if __name__ == "__main__":
    main()
