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

# (tileset INI, tile file extension, terrain palette, unit palette) per theatre, YR's files.
THEATRES = {"TEMPERATE": ("TEMPERATMD.INI", "tem", "ISOTEM.PAL", "UNITTEM.PAL"),
            "SNOW": ("SNOWMD.INI", "sno", "ISOSNO.PAL", "UNITSNO.PAL"),
            "URBAN": ("URBANMD.INI", "urb", "ISOURB.PAL", "UNITURB.PAL"),
            "NEWURBAN": ("URBANNMD.INI", "ubn", "ISOUBN.PAL", "UNITUBN.PAL"),
            "DESERT": ("DESERTMD.INI", "des", "ISODES.PAL", "UNITDES.PAL"),
            "LUNAR": ("LUNARMD.INI", "lun", "ISOLUN.PAL", "UNITLUN.PAL")}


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

    def __init__(self, folder=RA2_DIR):
        self.folder = folder
        self.index = {}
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

    def map_list(self):
        """[(file name, title, max players, game modes)] of YR's multiplayer list, as its MISSIONSMD.PKT
        orders it."""
        for crc, (raw, at, size) in self.index.items():
            text = raw[at:at + min(size, 400)]
            if text.startswith(b"[MultiMaps]") and b"XMP" in raw[at:at + size]:
                pkt = raw[at:at + size].decode("latin-1")
                break
        else:
            return []
        ini = ts_map.parse_ini(pkt)
        titles = {m.group(2).lower(): m.group(1) for m in re.finditer(r"^;\s*(.+?)\s*\n\[(\w+)\]", pkt, re.M)}
        out = []
        for key in ini["MultiMaps"].values():
            entry = ini.get(key, {})
            out.append((key, titles.get(key.lower(), ""), int(entry.get("MaxPlayers", 0)),
                        [m.strip() for m in entry.get("GameMode", "").split(",") if m.strip()]))
        return out

    def map_text(self, key):
        """A listed map's INI text: YR's are .map files, the bonus maps' .mmx and .yro hold theirs as .map."""
        for ext in (".map", ".yrm", ".mpr"):
            data = self.file(key + ext)
            if data is not None and b"IsoMapPack5" in data:
                return data.decode("latin-1")
        return None

    def overlay_names(self):
        rules = ts_map.parse_ini(self.file("RULESMD.INI").decode("latin-1"))
        return [v for _k, v in rules["OverlayTypes"].items()]

    def palette(self, name):
        data = self.file(name)
        return [tuple(min(255, c * 4) for c in data[i * 3:i * 3 + 3]) for i in range(256)]


def main():
    inst = Ra2Install()
    listed = inst.map_list()
    missing = [k for k, *_ in listed if inst.map_text(k) is None]
    print(f"{len(inst.index)} files indexed; {len(listed)} listed maps, {len(missing)} not found: {missing[:12]}")
    for theatre, (ini, ext, pal, unit) in THEATRES.items():
        print(theatre, {n: inst.file(n) is not None for n in (ini, pal, unit)})


if __name__ == "__main__":
    main()
