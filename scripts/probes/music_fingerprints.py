#!/usr/bin/env python3
"""Fingerprints every theme in an installed Tiberian Sun or Red Alert 2 (and its expansion), one line per track.

Usage: music_fingerprints.py ts|ra2 <install folder>   Prints game, section, title, size and sha256 of each theme's
own archive entry, then every other entry of the music archives, so two installs can be diffed.
"""
import configparser
import hashlib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from ts_mix import entries, member, ts_id  # noqa: E402

# (game, archive holding the theme INI, the archive inside it or None, its INI, music archive, track extension)
SOURCES = {
    "ts": [("TS", "TIBSUN.MIX", "LOCAL.MIX", "THEME.INI", "SCORES.MIX", ".AUD"),
           ("FS", "expand01.mix", None, "THEME01.INI", "SCORES01.MIX", ".AUD")],
    "ra2": [("RA2", "ra2.mix", "local.mix", "theme.ini", "THEME.MIX", ".WAV"),
            ("YR", "ra2md.mix", "localmd.mix", "thememd.ini", "thememd.mix", ".WAV")],
}


def find(folder, name):
    """The file in folder whose name matches case-insensitively, or None."""
    for f in os.listdir(folder):
        if f.lower() == name.lower():
            return os.path.join(folder, f)
    return None


def main():
    kind, folder = sys.argv[1], sys.argv[2]
    for game, archive, inner, ini, music, ext in SOURCES[kind]:
        path, mpath = find(folder, archive), find(folder, music)
        if not path or not mpath:
            print(f"{game}\tMISSING\t{archive if not path else music}")
            continue
        blob = open(path, "rb").read()
        if inner:
            blob = member(blob, inner) or blob
        text = member(blob, ini)
        if text is None:
            print(f"{game}\tMISSING\t{ini}")
            continue
        parser = configparser.ConfigParser(inline_comment_prefixes=(";",), strict=False, interpolation=None)
        parser.read_string(text.decode("latin-1"))
        tracks = open(mpath, "rb").read()
        named = set()
        for key in parser["Themes"]:
            section = parser["Themes"][key].strip()
            if section not in parser:
                continue
            data = parser[section]
            sound = data.get("Sound", section).strip() + ext
            got = member(tracks, sound)
            named.add(ts_id(sound))
            if got is None:
                print(f"{game}\t{section}\t{data.get('Name', '').strip()}\tABSENT")
                continue
            print(f"{game}\t{section}\t{data.get('Name', '').strip()}\t{len(got)}\t{hashlib.sha256(got).hexdigest()}")
        found, start, raw = entries(tracks)
        for crc, offset, size in sorted(found, key=lambda e: e[0] & 0xFFFFFFFF):
            if crc & 0xFFFFFFFF not in named:
                data = raw[start + offset:start + offset + size]
                print(f"{game}\t~{crc & 0xFFFFFFFF:08X}\t(unlisted)\t{size}\t{hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    main()
