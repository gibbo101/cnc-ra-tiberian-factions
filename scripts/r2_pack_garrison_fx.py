#!/usr/bin/env python3
"""Red Alert 2's garrison fire as the RA2 Theatres add-on ships it: the window flashes and the shot sound, read from
the installed RA2 (docs/ra2-theatres.md). ts_official_maps.py --game ra2 calls these.

RA2's occupied buildings fire their occupants' OccupyWeapon: the GI's [UCPara] (OccupantAnim=UCFLASH) and the
Conscript's [UCM1Carbine] (OccupantAnim=UCCONS), both Report=AlliedOccupiedAttack / SovietOccupiedAttack, which
soundmd.ini plays as one of baocatta, baocattb or baocattc. The flashes decode against ANIM.PAL and are hq4x-upscaled
onto a canvas of RA2's x 4, rounded up to whole 8 px classic cells, so the classic stub in build_tfassets.sh is
canvas / 8; art.ini Translucent=yes is the AnimTypeClass flag, not baked in. The sounds come out of audio.bag /
audio.idx (IMA-ADPCM or PCM, by the index's flags) and are re-encoded MS-ADPCM 22050 Hz mono.

License: GPL v3.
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
import ts_shp  # noqa: E402
from ts_pack_towerfx import hq4x, canvas_dims  # noqa: E402

FLASHES = (("UCFLASH.SHP", "TFUCFLASH"), ("UCCONS.SHP", "TFUCCONS"))
SOUNDS = ("baocatta", "baocattb", "baocattc")
SOUND_EVENT = "TFBAOCATT"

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


def flash_frames(install, shp, pal):
    """A flash SHP's frames, each hq4x-upscaled and centred on the canvas all of them share."""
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
    return frames


def write_sound(install, sample, out_wav):
    """A sample of RA2's audio.bag as an MS-ADPCM 22050 Hz mono WAV at out_wav."""
    pcm, rate, channels = bag_sample(install, sample)
    os.makedirs(os.path.dirname(out_wav), exist_ok=True)
    with tempfile.NamedTemporaryFile(suffix=".wav") as f:
        with wave.open(f.name, "wb") as w:
            w.setnchannels(channels)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(pcm)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", f.name, "-c:a", "adpcm_ms", "-ar", "22050",
                        "-ac", "1", out_wav], check=True)


def sound_events():
    """The garrison shot's sound events, classic and remastered, playing one of the three samples at random."""
    out = ""
    for prefix in ("RAC", "RAR"):
        out += (f'  <SFXEvent Name="{prefix}_SFX_{SOUND_EVENT}" Preset="_PRESET_MD_MOBIUS_2D">\n'
                "    <IsPreset> False </IsPreset>\n    <MinPitch>95</MinPitch>\n    <MaxPitch>105</MaxPitch>\n"
                "    <SampleNamesList>\n"
                + "".join(f"      <entry> TF{s.upper()}.WAV </entry>\n" for s in SOUNDS)
                + "    </SampleNamesList>\n  </SFXEvent>\n")
    return out
