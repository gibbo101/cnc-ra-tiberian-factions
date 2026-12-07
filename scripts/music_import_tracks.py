#!/usr/bin/env python3
"""Writes the music import's track table from installed copies of Tiberian Sun and Red Alert 2: every in-game theme
of TS, Firestorm, RA2 and Yuri's Revenge, with its archive, size, fingerprint and header signature.

Usage: music_import_tracks.py [<Tiberian Sun folder> [<Red Alert 2 folder>]]

Writes scripts/music_import/tracks.json (read by the music and jukebox builders) and redalert/tf_music_tracks.h
(read by the DLL's importer). No audio is written: a signature holds only the entry's headers.
"""
import configparser
import hashlib
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import steam_library  # noqa: E402
from ra2_map import read_csf  # noqa: E402
from ts_mix import member  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JSON_OUT = os.path.join(REPO, "scripts", "music_import", "tracks.json")
HEADER_OUT = os.path.join(REPO, "redalert", "tf_music_tracks.h")
DEFAULT_TS = str(steam_library.path("common/Command & Conquer Tiberian Sun"))
DEFAULT_RA2 = str(steam_library.path("common/Command & Conquer Red Alert II"))

# (game, family, archive holding the theme INI, the archive inside it or None, its INI, music archive, extension,
# string table archive or None, the table)
SOURCES = [("TS", "TS", "TIBSUN.MIX", "LOCAL.MIX", "THEME.INI", "SCORES.MIX", ".AUD", None, None),
           ("FS", "TS", "expand01.mix", None, "THEME01.INI", "SCORES01.MIX", ".AUD", None, None),
           ("RA2", "RA2", "ra2.mix", "local.mix", "theme.ini", "THEME.MIX", ".WAV", "language.mix", "ra2.csf"),
           ("YR", "RA2", "ra2md.mix", "localmd.mix", "thememd.ini", "thememd.mix", ".WAV", "langmd.mix", "ra2md.csf")]

# THEME.INI titles that TS left in lower case, as the jukebox shows them.
TITLES = {"Slave to the system": "Slave to the System", "Rain in the night (Part 2)": "Rain in the Night (Part 2)"}


def find(folder, name):
    """The file in folder whose name matches case-insensitively."""
    for f in os.listdir(folder):
        if f.lower() == name.lower():
            return os.path.join(folder, f)
    sys.exit(f"{name} not found in {folder}")


def stem(family, title):
    """<family>_MUS_<TITLE> in upper case, words joined by underscores."""
    return family + "_MUS_" + re.sub(r"[^A-Z0-9]+", "_", title.upper()).strip("_")


def signature(data, ext):
    """The entry's headers only: an AUD's file and first chunk header, a WAV's chunks up to its data header."""
    if ext == ".AUD":
        return data[:20]
    at = 12
    while at + 8 <= len(data):
        tag, size = struct.unpack_from("<4sI", data, at)
        if tag == b"data":
            return data[:at + 8]
        at += 8 + size + (size & 1)
    sys.exit("WAV without a data chunk")


def seconds(data, ext):
    """The track's length in whole seconds."""
    if ext == ".AUD":
        rate, _size, out_size, flags, _kind = struct.unpack_from("<HIIBB", data, 0)
        channels = 2 if flags & 1 else 1
        return round(out_size / (2 * channels * rate))
    rate = struct.unpack_from("<I", data, 24)[0]
    at = 12
    while at + 8 <= len(data):
        tag, size = struct.unpack_from("<4sI", data, at)
        if tag == b"fact":
            return round(struct.unpack_from("<I", data, at + 8)[0] / rate)
        at += 8 + size + (size & 1)
    sys.exit("WAV without a fact chunk")


def tracks(folders):
    """Every in-game theme, once per music file, in each theme list's order."""
    out = []
    for game, family, archive, inner, ini, music, ext, strings_mix, strings in SOURCES:
        folder = folders[family]
        blob = open(find(folder, archive), "rb").read()
        if inner:
            blob = member(blob, inner)
        parser = configparser.ConfigParser(inline_comment_prefixes=(";",), strict=False, interpolation=None)
        parser.read_string(member(blob, ini).decode("latin-1"))
        names = read_csf(member(open(find(folder, strings_mix), "rb").read(), strings)) if strings else {}
        archive_blob = open(find(folder, music), "rb").read()
        seen = set()
        for key in parser["Themes"]:
            section = parser["Themes"][key].strip()
            if section not in parser:
                continue
            data = parser[section]
            if data.get("Normal", "yes").strip().lower() == "no" or "Name" not in data:
                continue
            sound = data.get("Sound", section).strip() + ext
            if sound.upper() in seen:
                continue
            seen.add(sound.upper())
            title = data["Name"].strip()
            title = names.get(title.upper(), title) if strings else TITLES.get(title, title)
            entry = member(archive_blob, sound)
            if entry is None:
                sys.exit(f"{sound} missing from {music}")
            out.append({"name": stem(family, title), "title": title, "game": game,
                        "side": data.get("Side", "").strip(), "seconds": seconds(entry, ext),
                        "archive": music, "entry": sound, "size": len(entry),
                        "sha256": hashlib.sha256(entry).hexdigest(),
                        "signature": signature(entry, ext).hex()})
    return out


def header_text(rows):
    """tf_music_tracks.h: the importer's table, one row a track."""
    lines = ["/*", "**\tThe music import's tracks, written by scripts/music_import_tracks.py: do not edit.", "*/",
             "#ifndef TF_MUSIC_TRACKS_H", "#define TF_MUSIC_TRACKS_H", "",
             "struct TfMusicTrack", "{", "    const char* Game;", "    const char* Archive;", "    const char* Name;",
             "    unsigned Size;", "    const char* Sha256;", "    const char* Signature;", "};", "",
             "static const TfMusicTrack TF_MUSIC_TRACKS[] = {"]
    for t in rows:
        lines.append(f'    {{"{t["game"]}", "{t["archive"]}", "{t["name"]}", {t["size"]}u,')
        lines.append(f'     "{t["sha256"]}",')
        lines.append(f'     "{t["signature"]}"}},')
    lines += ["};", "", "#endif", ""]
    return "\n".join(lines)


def main():
    folders = {"TS": sys.argv[1] if len(sys.argv) > 1 else DEFAULT_TS,
               "RA2": sys.argv[2] if len(sys.argv) > 2 else DEFAULT_RA2}
    rows = tracks(folders)
    names = [t["name"] for t in rows]
    if len(set(names)) != len(names):
        sys.exit("two tracks share a file name")
    os.makedirs(os.path.dirname(JSON_OUT), exist_ok=True)
    with open(JSON_OUT, "w") as f:
        json.dump(rows, f, indent=1)
        f.write("\n")
    with open(HEADER_OUT, "w") as f:
        f.write(header_text(rows))
    games = {}
    for t in rows:
        games[t["game"]] = games.get(t["game"], 0) + 1
    print("OK:", ", ".join(f"{g} {n}" for g, n in games.items()), f"-> {JSON_OUT}, {HEADER_OUT}")


if __name__ == "__main__":
    main()
