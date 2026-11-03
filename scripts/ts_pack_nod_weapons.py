#!/usr/bin/env python3
"""TS Nod's weapon reports (docs/ts-nod-faction.md): LASTUR1, OBELRAY1, CYGUN1 and SCRIN5B from Tiberian Sun's
SOUNDS.MIX, as TS<NAME>.WAV (MS-ADPCM, 22050 Hz mono) with their RAC_/RAR_SFX_ events, in the TS-SFX-Pack.

The AUDs decode with ts_aud_decode.py (ffmpeg's own AUD reader errors at end of file).

Usage: ts_nod_weapon_sounds.py
License: GPL v3.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import asset_packs  # noqa: E402
import steam_library  # noqa: E402
from ts_nod_sidebar import EXTRACT, TS_DIR  # noqa: E402

SOUNDS = ("LASTUR1", "OBELRAY1", "CYGUN1", "SCRIN5B")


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


def main():
    if EXTRACT is None:
        sys.exit("ts_nod_weapon_sounds.py: tools/ts_extract.py not found beside the repo")
    tib = steam_library.path(f"{TS_DIR}/TIBSUN.MIX")
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([sys.executable, EXTRACT, tib, "SOUNDS.MIX", "extract", tmp, *(f"{s}.AUD" for s in SOUNDS)],
                       check=True, stdout=subprocess.DEVNULL)
        for aud in SOUNDS:
            pcm = os.path.join(tmp, f"{aud}.pcm.wav")
            subprocess.run([sys.executable, os.path.join(HERE, "ts_aud_decode.py"), os.path.join(tmp, f"{aud}.AUD"),
                            pcm], check=True, stdout=subprocess.DEVNULL)
            subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", pcm, "-c:a", "adpcm_ms", "-ar", "22050",
                            "-ac", "1", asset_packs.sound_wav(f"TS{aud}")], check=True)
            add_events(f"TS{aud}")
            print(f"wrote TS{aud}.WAV")


if __name__ == "__main__":
    main()
