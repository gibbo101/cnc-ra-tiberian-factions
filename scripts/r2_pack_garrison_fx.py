#!/usr/bin/env python3
"""Package Red Alert 2's garrison fire: the window flashes and the shot sound (docs/ra2-theatres.md).

RA2's occupied buildings fire their occupants' OccupyWeapon: the GI's [UCPara] (OccupantAnim=UCFLASH) and the
Conscript's [UCM1Carbine] (OccupantAnim=UCCONS), both Report=AlliedOccupiedAttack / SovietOccupiedAttack, which
soundmd.ini plays as one of baocatta, baocattb or baocattc. The flashes decode against ANIM.PAL and are hq4x-upscaled
onto a canvas of RA2's x 4, rounded up to whole 8 px classic cells, so the classic stub in build_tfassets.sh is
canvas / 8; art.ini Translucent=yes is the AnimTypeClass flag, not baked in. The summary this prints is what the
stubs and the AnimTypeClass entries follow.

The sounds come out of audio.bag / audio.idx (IMA-ADPCM or PCM, by the index's flags) and are re-encoded MS-ADPCM
22050 Hz mono under R2-prefixed names. Art, tile runs and sounds go where asset_packs.py routes each name (the RA2
packs); their sound events are hand-written in the RA2 SFX pack's SFXEVENTSNONLOCALIZED_RA2.XML.

Reads the installed RA2 through ra2_map.Ra2Install. License: GPL v3.
"""
import os
import struct
import subprocess
import sys
import tempfile
import wave

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import asset_packs  # noqa: E402
import ra2_map  # noqa: E402
import ts_shp  # noqa: E402
from ts_pack_pods import write_zip, patch_tileset  # noqa: E402
from ts_pack_towerfx import hq4x, canvas_dims  # noqa: E402

FLASHES = (("UCFLASH.SHP", "R2UCFLASH"), ("UCCONS.SHP", "R2UCCONS"))
SOUNDS = ("baocatta", "baocattb", "baocattc")

IMA_STEPS = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767]
IMA_INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def ima_decode(data, block):
    """Mono IMA-ADPCM blocks (a 4-byte header of first sample and step index, then nibbles low first) to 16-bit PCM."""
    out = bytearray()
    for at in range(0, len(data), block):
        chunk = data[at:at + block]
        if len(chunk) < 4:
            break
        sample, index = struct.unpack_from("<hB", chunk, 0)
        index = min(index, 88)
        out += struct.pack("<h", sample)
        for byte in chunk[4:]:
            for nibble in (byte & 15, byte >> 4):
                step = IMA_STEPS[index]
                diff = step >> 3
                if nibble & 1:
                    diff += step >> 2
                if nibble & 2:
                    diff += step >> 1
                if nibble & 4:
                    diff += step
                sample = max(-32768, min(32767, sample - diff if nibble & 8 else sample + diff))
                index = max(0, min(88, index + IMA_INDEX[nibble & 7]))
                out += struct.pack("<h", sample)
    return bytes(out)


def bag_sample(install, name):
    """(PCM bytes, rate, channels) of a sample in RA2's audio.bag, by its audio.idx name."""
    idx, bag = install.file("audio.idx"), install.file("audio.bag")
    magic, _version, count = struct.unpack_from("<4sII", idx, 0)
    assert magic == b"GABA", magic
    for k in range(count):
        raw, at, size, rate, flags, block = struct.unpack_from("<16sIIIII", idx, 12 + 36 * k)
        if raw.split(b"\0")[0].decode("ascii").lower() == name:
            data = bag[at:at + size]
            return (ima_decode(data, block) if flags & 8 else data), rate, 2 if flags & 2 else 1
    raise KeyError(name)


def pack_flash(install, shp, name, pal):
    with tempfile.NamedTemporaryFile(suffix=".shp") as f:
        f.write(install.file(shp))
        f.flush()
        (w, h), raw = ts_shp.decode_shp(f.name)
    cw, ch = canvas_dims(w, h)
    frames = []
    for frame in raw:
        big = hq4x(ts_shp.frame_to_rgba(frame, pal, remap=None))
        canvas = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
        canvas.alpha_composite(big, ((cw - big.width) // 2, (ch - big.height) // 2))
        frames.append(canvas)
    write_zip(asset_packs.art_zip(name, "VFX"), name.lower(), frames)
    patch_tileset(asset_packs.tileset_xml(name, "VFX"), name, len(frames))
    biggest = max(range(len(frames)), key=lambda i: sum(1 for a in frames[i].getdata(3) if a >= 128))
    print(f"SUMMARY {name} frames={len(frames)} canvas={cw}x{ch} stub={cw // 8}x{ch // 8} biggest={biggest}")


def pack_sound(install, sample):
    pcm, rate, channels = bag_sample(install, sample)
    out_wav = asset_packs.sound_wav(f"R2{sample.upper()}")
    with tempfile.NamedTemporaryFile(suffix=".wav") as f:
        with wave.open(f.name, "wb") as w:
            w.setnchannels(channels)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(pcm)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", f.name, "-c:a", "adpcm_ms", "-ar", "22050",
                        "-ac", "1", out_wav], check=True)
    print(f"wrote {out_wav}")


def main():
    install = ra2_map.Ra2Install()
    pal = install.palette("ANIM.PAL")
    for shp, name in FLASHES:
        pack_flash(install, shp, name, pal)
    for sample in SOUNDS:
        pack_sound(install, sample)


if __name__ == "__main__":
    main()
