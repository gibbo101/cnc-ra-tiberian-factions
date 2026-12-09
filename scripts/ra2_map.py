#!/usr/bin/env python3
"""Reads Red Alert 2: Yuri's Revenge's multiplayer maps and theatre files from an installed RA2, as
YR finds them: its own archives first, then RA2's.

License: GPL v3.
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import steam_library  # noqa: E402
import ts_map  # noqa: E402
import ts_mix  # noqa: E402

RA2_DIR = str(steam_library.path("common/Command & Conquer Red Alert II"))

# Archives in the order YR looks a file up: the expansion patch, YR's, then RA2's.
ARCHIVES = ("expandmd01.mix", "ra2md.mix", "ra2.mix", "langmd.mix", "language.mix", "multimd.mix", "MULTI.MIX",
            "mapsmd03.mix")

# Game modes whose maps are copies of a standard map, or need a mode RA has no rules for.
COPY_MODES = {"cooperative", "duel", "megawealth"}


def read_csf(data):
    """{label: text} of a CSF string table (each string UTF-16 with every bit flipped)."""
    labels, _strings = struct.unpack_from("<II", data, 8)
    out, at = {}, 24
    for _ in range(labels):
        _tag, count, length = struct.unpack_from("<4sII", data, at)
        name = data[at + 12:at + 12 + length].decode("latin-1")
        at += 12 + length
        for k in range(count):
            tag, chars = struct.unpack_from("<4sI", data, at)
            raw = bytes(b ^ 0xFF for b in data[at + 8:at + 8 + chars * 2])
            at += 8 + chars * 2
            if tag == b"WRTS":
                extra, = struct.unpack_from("<I", data, at)
                at += 4 + extra
            if k == 0:
                out[name.upper()] = raw.decode("utf-16-le")
    return out


def _nested(blob, depth=0):
    """Every (blob, start, offset, size, id) member of a MIX blob, its own MIX members' members after it."""
    try:
        found, start, raw = ts_mix.entries(blob)
    except (struct.error, ValueError, IndexError):
        return []
    if not found or len(found) > 40000 or any(o < 0 or s <= 0 or start + o + s > len(raw) for _c, o, s in found):
        return []
    out = [(raw, start, o, s, c & 0xFFFFFFFF) for c, o, s in found]
    if depth < 2:
        for c, o, s in found:
            if s > 1000 and raw[start + o:start + o + 4] != b"[Bas":
                out += _nested(raw[start + o:start + o + s], depth + 1)
    return out


class Ra2Install:
    """An installed RA2 with Yuri's Revenge: every file in its archives, by name."""

    game = ts_map.RA2

    def __init__(self, folder=RA2_DIR):
        self.folder = folder
        self.index = {}
        self._strings = None
        names = list(ARCHIVES) + sorted(n for n in os.listdir(folder) if n.lower().endswith((".mmx", ".yro")))
        for name in names:
            path = os.path.join(folder, name)
            if not os.path.exists(path):
                continue
            for raw, start, offset, size, crc in _nested(open(path, "rb").read()):
                self.index.setdefault(crc, (raw, start + offset, size))

    def file(self, name):
        """A file's bytes as YR finds it, or None."""
        hit = self.index.get(ts_mix.ts_id(name))
        return None if hit is None else hit[0][hit[1]:hit[1] + hit[2]]

    def member(self, _container, name):
        """ts_map.TsInstall's lookup: RA2 needs no container, its index covers every archive."""
        return self.file(name)

    def string(self, label):
        """A string of YR's string table (its own first, then RA2's), or None."""
        if self._strings is None:
            self._strings = read_csf(self.file("ra2.csf"))
            self._strings.update(read_csf(self.file("ra2md.csf")))
        return self._strings.get(label.upper())

    def map_list(self):
        """[(file name, title, max players, game modes)] of YR's multiplayer list, as its MISSIONSMD.PKT
        orders it; the title is the name YR's lobby shows."""
        for crc, (raw, at, size) in self.index.items():
            text = raw[at:at + min(size, 400)]
            if text.startswith(b"[MultiMaps]") and b"XMP" in raw[at:at + size]:
                pkt = raw[at:at + size].decode("latin-1")
                break
        else:
            return []
        ini = ts_map.parse_ini(pkt)
        out = []
        for key in ini["MultiMaps"].values():
            entry = ini.get(key, {})
            label = entry.get("Description", "")
            title = self.string(label) if label else None
            out.append((key, re.sub(r"\s*\(\d+(-\d+)?\)$", "", title or key).strip(), int(entry.get("MaxPlayers", 0)),
                        [m.strip() for m in entry.get("GameMode", "").split(",") if m.strip()]))
        return out

    def map_text(self, key):
        """A listed map's INI text: YR's are .map files, the bonus maps' .mmx and .yro hold theirs as .map."""
        for ext in (".map", ".yrm", ".mpr"):
            data = self.file(key + ext)
            if data is not None and b"IsoMapPack5" in data:
                return data.decode("latin-1")
        return None

    def maps(self):
        """[(file name, title, map text)] of YR's distinct multiplayer maps: each map once, without the copies made for
        co-op, Duel, Mega Wealth and the tournaments."""
        out, seen = [], set()
        for key, title, _players, modes in self.map_list():
            if COPY_MODES.issuperset(modes) or key.upper().startswith("XTN"):
                continue
            text = self.map_text(key)
            if text is None:
                continue
            info = ts_map.parse_ini(text)["Map"]
            shape = (info["Size"], info["LocalSize"], info["Theater"].upper())
            if shape not in seen:
                seen.add(shape)
                out.append((key, title, text))
        return out

    def overlay_names(self):
        rules = ts_map.parse_ini(self.file(self.game.rules).decode("latin-1"))
        return [v for _k, v in rules["OverlayTypes"].items()]

    def palette(self, name):
        data = self.file(name)
        return [tuple(min(255, c * 4) for c in data[i * 3:i * 3 + 3]) for i in range(256)]


def main():
    inst = Ra2Install()
    listed = inst.map_list()
    missing = [k for k, *_ in listed if inst.map_text(k) is None]
    print(f"{len(inst.index)} files indexed; {len(listed)} listed maps, {len(missing)} not found: {missing[:12]}")
    distinct = inst.maps()
    print(f"{len(distinct)} distinct maps")
    for key, title, _text in distinct:
        print(f"  {key:16} {title}")
    for theatre, spec in inst.game.theatres.items():
        print(theatre, {n: inst.file(n) is not None for n in (spec.ini, spec.iso_pal, spec.unit_pal)})


if __name__ == "__main__":
    main()
