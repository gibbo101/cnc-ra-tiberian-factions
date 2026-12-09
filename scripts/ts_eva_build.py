#!/usr/bin/env python3
"""Build Tiberian Sun's two announcers for the mod: GDI's EVA and Nod's CABAL.

Extracts each announcer's lines from the Tiberian Sun install (TIBSUN.MIX ->
SPEECH01.MIX for EVA, SPEECH02.MIX for CABAL -> 00-Ixxx.AUD), re-encodes each to the
MS-ADPCM WAV shape the launcher's localized audio channel accepts, ships them loose
under the TS-EVA-eng pack's Data/AUDIO/EN-US, and registers one event per line in that
pack's SFXEVENTSLOCALIZED_TS.XML (scripts/asset_packs.py routes both by sample
name; the build merges the pack into the mod).

The DLL hands the launcher the bare event name (SpeechTS[] and SpeechCABAL[] in audio.cpp); the
launcher prefixes RAC_ or RAR_ for classic and remastered audio. Only one
recording exists per line, so both prefixes resolve to the same file -- the
same compromise the TD voice set ships with.

Sample names are novel: the dormant-host constraint does not apply.
What matters is the FORMAT (MS-ADPCM, never plain PCM, which crashes ClientG)
and that localized samples sit under a locale directory with the XML naming
them .MP3 while the file on disk is .WAV.

Idempotent: re-running rewrites the generated XML block and the WAVs in place.

usage: ts_eva_build.py [--ts-dir <Tiberian Sun install>]

License: GPL v3.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import asset_packs
import steam_library

ROOT = Path(__file__).resolve().parent.parent
TS_EXTRACT = asset_packs.workspace_tool("tools/ts_extract.py", required=True)
AUD_DECODE = ROOT / "scripts/ts_aud_decode.py"
DEFAULT_TS = steam_library.path("common/Command & Conquer Tiberian Sun")

# announcer -> (its MIX inside TIBSUN.MIX, event name prefix, sample name prefix)
VOICES = {
    "EVA": ("SPEECH01.MIX", "TS", "TS_SFX_EVA_"),
    "CABAL": ("SPEECH02.MIX", "CBL", "TS_SFX_CABAL_"),
}

BEGIN = "   <!-- BEGIN generated TS GDI EVA events (scripts/ts_eva_build.py) -->"
END = "   <!-- END generated TS GDI EVA events -->"

# event key -> (TS .AUD line, subtitle text id or None, what the line says)
#
# The .AUD numbers are OpenTS's Speech[] table (reference/OpenTS code/vox.cpp),
# which is EA's own VOX_ ordering, so each row is TS's recording of the same
# announcement RA fires. Subtitles borrow the TD announcer's string where the
# wording matches; a None ships the line with no subtitle rather than a wrong one.
LINES = {
    "ACCOM1":   ("00-I026", "TEXT_SFX_TDC_SFX_ACCOM1",    "mission accomplished"),
    "FAIL1":    ("00-I028", "TEXT_SFX_TDC_SFX_FAIL1",     "your mission has failed"),
    "NOFACT1":  ("00-I064", "TEXT_SFX_TDC_SFX_BLDG1",     "unable to comply, building in progress"),
    "CONSTRU1": ("00-I018", "TEXT_SFX_TDC_SFX_CONSTRU1",  "construction complete"),
    "UNITREDY": ("00-I076", "TEXT_SFX_TDC_SFX_UNITREDY",  "unit ready"),
    "NEWOPT1":  ("00-I032", "TEXT_SFX_TDC_SFX_NEWOPT1",   "new construction options"),
    "DEPLOY1":  ("00-I016", "TEXT_SFX_TDC_SFX_DEPLOY1",   "cannot deploy here"),
    "STRCLOST": ("00-I008", "TEXT_SFX_TDC_SFX_STRCLOST",  "structure lost"),
    "NOCASH1":  ("00-I022", "TEXT_SFX_TDC_SFX_NOCASH1",   "insufficient funds"),
    "BATLCON1": ("00-I012", "TEXT_SFX_TDC_SFX_BATLCON1",  "battle control terminated"),
    "REINFOR1": ("00-I038", "TEXT_SFX_TDC_SFX_REINFOR1",  "reinforcements have arrived"),
    "CANCEL1":  ("00-I220", "TEXT_SFX_TDC_SFX_CANCEL1",   "canceled"),
    "BLDGING1": ("00-I216", "TEXT_SFX_TDC_SFX_BLDGING1",  "building"),
    "TRAIN1":   ("00-I062", None,                         "training"),
    "LOPOWER1": ("00-I024", "TEXT_SFX_TDC_SFX_LOPOWER1",  "low power"),
    "BASEATK1": ("00-I082", "TEXT_SFX_TDC_SFX_BASEATK1",  "our base is under attack"),
    "PRIBLDG1": ("00-I034", "TEXT_SFX_TDC_SFX_PRIBLDG1",  "primary building selected"),
    "UNITLOST": ("00-I074", "TEXT_SFX_TDC_SFX_UNITLOST",  "unit lost"),
    "SELECT1":  ("00-I042", "TEXT_SFX_TDC_SFX_SELECT1",   "select target"),
    "SILOS1":   ("00-I044", "TEXT_SFX_TDC_SFX_SILOS1",    "silos needed"),
    "ONHOLD1":  ("00-I218", "TEXT_SFX_TDC_SFX_ONHOLD1",   "on hold"),
    "REPAIR1":  ("00-I040", "TEXT_SFX_TDC_SFX_REPAIR1",   "repairing"),
    "STRUSLD1": ("00-I228", "TEXT_SFX_TDC_SFX_STRUSLD1",  "structure sold"),
    "UNITREPD": ("00-I078", None,                         "unit repaired"),
    "IONREADY": ("00-I156", None,                         "ion cannon ready"),
    "EMPREADY": ("00-I158", None,                         "E.M. pulse cannon ready"),
    "FSREADY":  ("00-I162", None,                         "Firestorm defense ready"),
    "FSOFFLN":  ("00-I170", None,                         "Firestorm defense offline"),
    "MLTREADY": ("00-I154", None,                         "cluster missile ready"),
    "MISLDET":  ("00-I150", None,                         "missile launch detected"),
    "CLOAKDET": ("00-I172", None,                         "cloaked unit detected"),
    "SUBDET":   ("00-I174", None,                         "subterranean unit detected"),
    "MISNWON":  ("00-I284", None,                         "you are victorious"),
    "MISNLST":  ("00-I286", None,                         "you have lost"),
}

# EVA lines are encoded MS-ADPCM stereo at 44077 Hz (stock TD rates vary per file). Plain PCM crashes ClientG's ADPCM block maths.
RATE = 44077


def extract(ts_dir, tmp, mix_name):
    mix = Path(ts_dir) / "TIBSUN.MIX"
    if not mix.exists():
        sys.exit("no TIBSUN.MIX under %s" % ts_dir)
    names = sorted({aud for aud, _, _ in LINES.values()})
    cmd = [sys.executable, str(TS_EXTRACT), str(mix), mix_name, "extract", str(tmp)]
    cmd += ["%s.AUD" % n for n in names]
    out = subprocess.run(cmd, capture_output=True, text=True)
    if out.returncode != 0:
        sys.exit("extract failed:\n" + out.stderr)
    missing = [n for n in names if not (tmp / ("%s.AUD" % n)).exists()]
    if missing:
        sys.exit("lines not in %s: %s" % (mix_name, missing))
    return len(names)


def encode(tmp, key, aud, sample_prefix):
    """AUD -> PCM WAV -> the launcher's MS-ADPCM shape."""
    pcm = tmp / ("%s.pcm.wav" % key)
    subprocess.run([sys.executable, str(AUD_DECODE), str(tmp / ("%s.AUD" % aud)), str(pcm)],
                   check=True, capture_output=True)
    dst = Path(asset_packs.sound_wav("%s%s_EN-US.WAV" % (sample_prefix, key), localized=True))
    dst.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(pcm),
                    "-ac", "2", "-ar", str(RATE), "-c:a", "adpcm_ms", str(dst)], check=True)
    return dst


def event(name, sample, text_id, says):
    subtitle = "         <entry> %s </entry>\n" % text_id if text_id else ""
    return (
        '   <!-- "%s" -->\n'
        '   <LocalizedSFXEvent Name="%s" Preset="_PRESET_HUD">\n'
        "      <SampleNamesList>\n"
        "         <entry> %s </entry>\n"
        "      </SampleNamesList>\n"
        "      <LocalizedTextIDs>\n"
        "%s"
        "      </LocalizedTextIDs>\n"
        "      <MinVolume> 100 </MinVolume>\n"
        "      <MaxVolume> 100 </MaxVolume>\n"
        "      <Priority> 2 </Priority>\n"
        "      <QueueIfCantPlay> True </QueueIfCantPlay>\n"
        "   </LocalizedSFXEvent>\n" % (says, name, sample, subtitle))


def events_xml():
    """The localized sound-event XML that holds the EVA block, routed by its samples."""
    return Path(asset_packs.sfx_xml("TS_SFX_EVA_%s_EN-US.MP3" % min(LINES), localized=True))


def write_xml():
    xml = events_xml()
    text = xml.read_text(encoding="utf-8", errors="surrogateescape")
    body = [BEGIN + "\n"]
    for _, event_prefix, sample_prefix in VOICES.values():
        for key in sorted(LINES):
            _, text_id, says = LINES[key]
            sample = "%s%s_EN-US.MP3" % (sample_prefix, key)
            for prefix in ("RAC", "RAR"):
                body.append(event("%s_SFX_%s%s" % (prefix, event_prefix, key), sample, text_id, says))
    body.append(END + "\n")
    block = "".join(body)

    start = text.find(BEGIN)
    if start >= 0:
        stop = text.find(END, start) + len(END) + 1
        text = text[:start] + block + text[stop:]
    else:
        close = text.rfind("</LocalizedSFXEvents>")
        text = text[:close] + "\n" + block + "\n" + text[close:]
    xml.write_text(text, encoding="utf-8", errors="surrogateescape")
    return len(LINES) * len(VOICES) * 2


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ts-dir", default=str(DEFAULT_TS))
    args = ap.parse_args()

    for voice, (mix_name, _, sample_prefix) in VOICES.items():
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            print("%s: extracted %d lines from %s" % (voice, extract(args.ts_dir, tmp, mix_name), mix_name))
            for key in sorted(LINES):
                aud = LINES[key][0]
                dst = encode(tmp, key, aud, sample_prefix)
                print("  %-9s %s -> %s (%d bytes)" % (key, aud, dst.name, dst.stat().st_size))
    print("registered %d events in %s" % (write_xml(), events_xml().name))


if __name__ == "__main__":
    main()
