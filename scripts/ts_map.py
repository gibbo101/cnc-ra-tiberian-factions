#!/usr/bin/env python3
"""Reads Tiberian Sun maps and their theatre tiles from an installed Tiberian Sun: cells, heights,
land types, overlays, terrain objects, waypoints and the tiles' own art.

License: GPL v3.
"""
import base64
import os
import re
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lzo1x  # noqa: E402
import shptools  # noqa: E402
import steam_library  # noqa: E402
import ts_mix  # noqa: E402

TS_DIR = str(steam_library.path("common/Command & Conquer Tiberian Sun"))

# A tile's control colour (0-15) to its land type, as TS's IsometricTileTypeClass::Land_Type maps it.
CONTROL_LAND = ["clear", "ice", "ice", "ice", "ice", "tunnel", "railroad", "rock",
                "rock", "water", "beach", "road", "road", "clear", "rough", "rock"]

# A TS ice set's first edge tile, and its tile count (OpenTS isotype.hh).
ICE_EDGE, ICE_TILES = 17, 64

# Height levels of a ramp's top, right, bottom and left corners, by ramp type (OpenTS smartdeform.cpp).
RAMP_CORNERS = [(0, 0, 0, 0), (0, 1, 1, 0), (0, 0, 1, 1), (1, 0, 0, 1), (1, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1),
                (1, 0, 0, 0), (0, 1, 0, 0), (0, 1, 1, 1), (1, 0, 1, 1), (1, 1, 0, 1), (1, 1, 1, 0), (0, 1, 2, 1),
                (1, 0, 1, 2), (2, 1, 0, 1), (1, 2, 1, 0), (0, 1, 0, 1), (1, 0, 1, 0), (0, 1, 0, 1), (1, 0, 1, 0)]
# Screen pixels a ramp's art raises a corner per level: measured, the warp that leaves the fewest gaps.
RAMP_LIFT_PX = 13



class Theatre:
    """One theatre's files: tileset INI, tile archive, file extension, terrain, unit and game palettes (RA2 draws ore
    and gems in the game's), the letter a NewTheater object's file name takes, and the archives objects are found in."""

    def __init__(self, ini, tile_mix, ext, iso_pal, unit_pal, game_pal, letter, object_mixes):
        self.ini, self.tile_mix, self.ext = ini, tile_mix, ext
        self.iso_pal, self.unit_pal, self.game_pal = iso_pal, unit_pal, game_pal
        self.letter, self.object_mixes = letter, object_mixes


class Game:
    """What a map's game draws differently: its cell and height in screen pixels, its theatres and rules, and how its
    walls, lamps and live buildings read (docs/ts-theatres.md, docs/ra2-theatres.md)."""

    def __init__(self, name, half_w, half_h, level_px, ra_cell_px, theatres, rules, art, tiberium, tiberium_kinds,
                 walls, remap_default, generic_letter=None, destroyable_walls=False, light_scale=False,
                 live_buildings=None):
        self.name, self.half_w, self.half_h, self.level_px, self.ra_cell_px = name, half_w, half_h, level_px, ra_cell_px
        self.theatres, self.rules, self.art = theatres, rules, art
        self.tiberium, self.tiberium_kinds = tiberium, tiberium_kinds
        self.walls = walls
        self.destroyable_walls = destroyable_walls
        self.light_scale = light_scale
        self.live_buildings = live_buildings
        self.remap_default = remap_default
        self.generic_letter = generic_letter


def _ts_tiberium(name):
    """green, blue or None for a TS overlay type name."""
    if re.fullmatch(r"TIB\d\d", name):
        return "green"
    if re.match(r"TIB[234]_\d\d|BTIB", name):
        return "blue"
    return None


def _ra2_tiberium(name):
    """ore, gems or None for an RA2 overlay type name: Riparius, Vinifera and Aboreus are ore, Cruentus gems."""
    if re.fullmatch(r"TIB\d\d|TIB[23]_\d\d", name):
        return "ore"
    if re.fullmatch(r"GEM\d\d", name):
        return "gems"
    return None


_TS_OBJECTS = ("CACHE.MIX", "CONQUER.MIX", "LOCAL.MIX")
# One RA cell is 33.94 of TS's screen pixels (TF's TS art scale, 128 world units a cell) and the same share of
# RA2's larger cell: two TS or RA2 cells to an RA cell.
TS = Game("ts", 24, 12, 12, 128 / 3.7712,
          {"TEMPERATE": Theatre("TEMPERAT.INI", "ISOTEMP.MIX", "tem", "ISOTEM.PAL", "UNITTEM.PAL", "TEMPERAT.PAL",
                                "T", ("TEMPERAT.MIX", "ISOTEMP.MIX") + _TS_OBJECTS),
           "SNOW": Theatre("SNOW.INI", "ISOSNOW.MIX", "sno", "ISOSNO.PAL", "UNITSNO.PAL", "SNOW.PAL", "A",
                           ("SNOW.MIX", "ISOSNOW.MIX") + _TS_OBJECTS)},
          "RULES.INI", "ART.INI", _ts_tiberium, ("green", "blue"),
          {"GAWALL": 26, "NAWALL": 27}, False)
RA2 = Game("ra2", 30, 15, 15, 128 / 3.7712 * 30 / 24,
           {"TEMPERATE": Theatre("TEMPERATMD.INI", None, "tem", "ISOTEM.PAL", "UNITTEM.PAL", "TEMPERAT.PAL", "T", (None,)),
            "SNOW": Theatre("SNOWMD.INI", None, "sno", "ISOSNO.PAL", "UNITSNO.PAL", "SNOW.PAL", "A", (None,)),
            "URBAN": Theatre("URBANMD.INI", None, "urb", "ISOURB.PAL", "UNITURB.PAL", "URBAN.PAL", "U", (None,)),
            "NEWURBAN": Theatre("URBANNMD.INI", None, "ubn", "ISOUBN.PAL", "UNITUBN.PAL", "URBANN.PAL", "N", (None,)),
            "DESERT": Theatre("DESERTMD.INI", None, "des", "ISODES.PAL", "UNITDES.PAL", "DESERT.PAL", "D", (None,)),
            "LUNAR": Theatre("LUNARMD.INI", None, "lun", "ISOLUN.PAL", "UNITLUN.PAL", "LUNAR.PAL", "L", (None,))},
           "RULESMD.INI", "ARTMD.INI", _ra2_tiberium, ("ore", "gems"), {},
           True, "G", True, True, ("CanBeOccupied", "Capturable"))



def diamond_rows(width, height):
    """(first column, width) of each drawn pixel row of a tile diamond: 48x24 in TS, 60x30 in RA2."""
    half = height // 2
    widths = [4 + 4 * r if r < half else 4 + 4 * (2 * half - 2 - r) for r in range(height - 1)]
    return [(width // 2 - w // 2, w) for w in widths]


def parse_ini(text):
    """{section: {key: value}} of an INI text, keys in file order, comments stripped."""
    sections, current = {}, None
    for line in text.replace("\r", "").split("\n"):
        line = line.split(";", 1)[0].strip()
        if line.startswith("[") and "]" in line:
            current = sections.setdefault(line[1:line.index("]")], {})
        elif current is not None and "=" in line:
            key, value = line.split("=", 1)
            current[key.strip()] = value.strip()
    return sections


def ini_int(value, default=0):
    """An INI integer as the games' INI reader takes it (atoi): its leading digits, 0 when there are none."""
    m = re.match(r"\s*[-+]?\d+", str(value)) if value is not None else None
    return int(m.group()) if m else (default if value is None else 0)


def unpack_blocks(section, decode):
    """The bytes of a base64 map pack whose blocks (u16 packed, u16 unpacked, data) `decode` unpacks."""
    raw = base64.b64decode("".join(section[k] for k in sorted(section, key=int)))
    out, i = bytearray(), 0
    while i < len(raw):
        packed, unpacked = struct.unpack_from("<HH", raw, i)
        out += decode(raw[i + 4:i + 4 + packed], unpacked)
        i += 4 + packed
    return bytes(out)


def split_cell(number):
    """(x, y) of a TS map cell number (y * 1000 + x)."""
    return number % 1000, number // 1000


# Archives TS loads ahead of TIBSUN.MIX: Firestorm's replaces TEMPERAT.INI and ISOTEMP.MIX with
# larger ones, and its maps use the tiles they add.
EXPANSIONS = ("expand01.mix",)


class TsInstall:
    """The archives of an installed Tiberian Sun, opened as needed."""

    game = TS

    def __init__(self, folder=TS_DIR):
        self.folder = folder
        self.tibsun = open(os.path.join(folder, "TIBSUN.MIX"), "rb").read()
        self.expansions = [open(os.path.join(folder, n), "rb").read() for n in EXPANSIONS
                           if os.path.exists(os.path.join(folder, n))]
        self._members = {}

    def member(self, container, name):
        """A file as TS finds it: an expansion's own copy first, then TIBSUN.MIX's `container`
        archive (LOCAL.MIX, CACHE.MIX, ISOTEMP.MIX ...)."""
        for i, expansion in enumerate(self.expansions):
            data = ts_mix.member(expansion, name)
            if data is not None:
                return data
            key = (i, container)
            if key not in self._members:
                self._members[key] = ts_mix.member(expansion, container)
            if self._members[key] is not None:
                data = ts_mix.member(self._members[key], name)
                if data is not None:
                    return data
        if container not in self._members:
            self._members[container] = ts_mix.member(self.tibsun, container)
        return ts_mix.member(self._members[container], name)

    def maps(self, archive="multi.mix"):
        """{map name: map text} of every map in an archive of the install."""
        blob = open(os.path.join(self.folder, archive), "rb").read()
        found, start, raw = ts_mix.entries(blob)
        maps = {}
        for crc, offset, size in found:
            data = raw[start + offset:start + offset + size]
            if b"IsoMapPack5" in data:
                text = data.decode("latin-1")
                maps[parse_ini(text).get("Basic", {}).get("Name", hex(crc))] = text
        return maps

    def overlay_names(self):
        """TS's overlay type names, by overlay index."""
        rules = parse_ini(self.member("LOCAL.MIX", self.game.rules).decode("latin-1"))
        return [v for _k, v in rules["OverlayTypes"].items()]

    def palette(self, name):
        """A palette's 256 RGB colours, scaled from 6 to 8 bits."""
        data = self.member("CACHE.MIX", name)
        return [tuple(min(255, c * 4) for c in data[i * 3:i * 3 + 3]) for i in range(256)]


class Tileset:
    """A theatre's tiles: each tile index's set name and file, and the tiles' records and art."""

    def __init__(self, install, theatre):
        spec = install.game.theatres[theatre]
        self.mix, self.ext = spec.tile_mix, spec.ext
        self.install = install
        self.palette = install.palette(spec.iso_pal)
        ini = parse_ini(install.member("LOCAL.MIX", spec.ini).decode("latin-1"))
        self.tiles = []
        self.anims = {}
        self.inserts = []
        old_count = 0
        starts = {}
        for name in sorted((s for s in ini if re.fullmatch(r"TileSet\d{4}", s)), key=lambda s: int(s[7:])):
            entry = ini[name]
            starts[int(name[7:])] = len(self.tiles)
            count = ini_int(entry.get("TilesInSet"))
            anims = ini.get(entry.get("SetName", ""), {})
            for i in range(count):
                anim = anims.get(f"Tile{i + 1:02d}Anim")
                if anim:
                    self.anims[len(self.tiles)] = (anim, int(anims.get(f"Tile{i + 1:02d}XOffset", 0)),
                                                   int(anims.get(f"Tile{i + 1:02d}YOffset", 0)),
                                                   int(anims.get(f"Tile{i + 1:02d}AttachesTo", 0)))
                self.tiles.append((entry.get("SetName", ""), f"{entry.get('FileName', '')}{i + 1:02d}.{self.ext}"))
            last = ini_int(entry.get("LastTilesInSet"), -1)
            if last in (-1, count):
                old_count += count
            else:
                self.inserts.append((old_count + last, count - last))
                old_count += last
        # TS loads the snow theatre's ice edge tiles as water (OpenTS IsometricTileTypeClass::Init).
        self.ice_water = set()
        if theatre.upper() == "SNOW":
            general = ini.get("General", {})
            for key in ("Ice1Set", "Ice2Set", "Ice3Set"):
                first = starts.get(ini_int(general.get(key), -1))
                if first is not None:
                    self.ice_water.update(range(first + ICE_EDGE, first + ICE_TILES))
        self._records = {}

    def _load(self, tile):
        """Reads a tile's records once, with TS's ice water applied."""
        if tile not in self._records:
            self._records[tile] = self._read(self.tiles[tile][1])
            if tile in self.ice_water and self._records[tile][0]:
                self._records[tile][0]["land"] = "water"
        return self._records[tile]

    def fixup(self, tile):
        """The tile index TS draws for a stored one (IsometricTileTypeClass::Fixup_Tile_Type): shifted
        past the tiles later tilesets inserted; anything out of range is clear ground."""
        shifted = tile
        for first, offset in self.inserts:
            if first > tile:
                break
            shifted += offset
        return shifted if 0 <= shifted < len(self.tiles) else 0

    def records(self, tile):
        """The sub-tile records of a tile, None for an empty sub-tile."""
        return self._load(self.fixup(tile))

    def record_fixed(self, tile, sub):
        """record() for a tile index already past fixup()."""
        recs = self._load(tile)
        rec = recs[sub] if 0 <= sub < len(recs) else None
        return rec or self.records(0)[0]

    def record(self, tile, sub):
        """One sub-tile's record; a missing sub-tile reads as clear ground."""
        recs = self.records(tile)
        rec = recs[sub] if 0 <= sub < len(recs) else None
        return rec or self.records(0)[0]

    def _read(self, file_name):
        data = self.install.member(self.mix, file_name)
        if data is None:
            return [None]
        width, height, self.block_w, self.block_h = struct.unpack_from("<4i", data, 0)
        size = self.block_w * self.block_h // 2
        recs = []
        for offset in struct.unpack_from(f"<{width * height}i", data, 16):
            if offset == 0:
                recs.append(None)
                continue
            x, y, extra_off, z_off, ez_off, ex, ey, ew, eh, flags, height_lvl, control, ramp = \
                struct.unpack_from("<9iIBbb", data, offset)
            rec = {"x": x, "y": y, "height": height_lvl, "land": CONTROL_LAND[control & 15], "ramp": ramp,
                   "pixels": data[offset + 52:offset + 52 + size], "extra": None, "z": None, "extra_z": None}
            if flags & 2:
                rec["z"] = data[offset + z_off:offset + z_off + size]
            if flags & 1:
                rec["extra"] = (ex, ey, ew, eh, data[offset + extra_off:offset + extra_off + ew * eh])
                if flags & 2:
                    rec["extra_z"] = data[offset + ez_off:offset + ez_off + ew * eh]
            recs.append(rec)
        return recs

    def diamond(self, rec, light=(1.0, 1.0, 1.0)):
        """A sub-tile's RGBA diamond, each channel scaled by `light`."""
        img = Image.new("RGBA", (self.block_w, self.block_h), (0, 0, 0, 0))
        put, i = img.load(), 0
        for row, (x0, width) in enumerate(diamond_rows(self.block_w, self.block_h)):
            for col in range(width):
                p = rec["pixels"][i]
                i += 1
                if p:
                    r, g, b = self.palette[p]
                    put[x0 + col, row] = (min(255, int(r * light[0])), min(255, int(g * light[1])),
                                          min(255, int(b * light[2])), 255)
        return img


    def diamond_z(self, rec):
        """A sub-tile's depth bytes laid out as its diamond (0 where the file has none)."""
        z = np.zeros((self.block_h, self.block_w), np.int32)
        if rec["z"]:
            i = 0
            for row, (x0, width) in enumerate(diamond_rows(self.block_w, self.block_h)):
                z[row, x0:x0 + width] = list(rec["z"][i:i + width])
                i += width
        return z

    def flat_diamond(self, rec, light=(1.0, 1.0, 1.0)):
        """A sub-tile's diamond as if its ground were level: a ramp's art, face included, warped back
        from its raised corners; any other sub-tile's own diamond."""
        if not rec["ramp"] or rec["ramp"] >= len(RAMP_CORNERS):
            return self.diamond(rec, light)
        w, h, top = self.block_w, self.block_h, 4 * self.block_h
        art = Image.new("RGBA", (w, h + top), (0, 0, 0, 0))
        base = self.diamond(rec, light)
        art.paste(base, (0, top), base)
        if rec["extra"]:
            ex, ey, ew, eh, data = rec["extra"]
            face = Image.new("RGBA", (ew, eh), (0, 0, 0, 0))
            put = face.load()
            for i, p in enumerate(data):
                if p:
                    r, g, b = self.palette[p]
                    put[i % ew, i // ew] = (min(255, int(r * light[0])), min(255, int(g * light[1])),
                                            min(255, int(b * light[2])), 255)
            art.paste(face, (ex - rec["x"], top + ey - rec["y"]), face)
        src = np.asarray(art)
        ys, xs = np.mgrid[0:h, 0:w] + 0.5
        half_w, half_h = w / 2, h / 2
        s = ((xs - half_w) / half_w + ys / half_h) / 2
        t = (ys / half_h - (xs - half_w) / half_w) / 2
        corners = np.array([(half_w, 0), (w, half_h), (half_w, h), (0, half_h)], float)
        corners[:, 1] += top - np.array(RAMP_CORNERS[rec["ramp"]]) * RAMP_LIFT_PX
        weights = [(1 - s) * (1 - t), s * (1 - t), s * t, (1 - s) * t]
        sx = sum(wt * corners[i, 0] for i, wt in enumerate(weights)).astype(int).clip(0, w - 1)
        sy = sum(wt * corners[i, 1] for i, wt in enumerate(weights)).astype(int).clip(0, src.shape[0] - 1)
        out = src[sy, sx].copy()
        shape = np.zeros((h, w), bool)
        for row, (x0, width) in enumerate(diamond_rows(w, h)):
            shape[row, x0:x0 + width] = True
        for _ in range(8):
            holes = shape & (out[..., 3] == 0)
            if not holes.any():
                break
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                near = np.roll(out, (dy, dx), (0, 1))
                fill = holes & (near[..., 3] > 0) & (out[..., 3] == 0)
                out[fill] = near[fill]
        out[~shape] = 0
        return Image.fromarray(out)


class TsMap:
    """One TS map: its bounds, cells, overlays and objects."""

    def __init__(self, text, game=TS):
        self.game = game
        self.ini = parse_ini(text)
        info = self.ini["Map"]
        self.theatre = info["Theater"].upper()
        self.size = tuple(int(v) for v in info["Size"].split(","))
        self.local = tuple(int(v) for v in info["LocalSize"].split(","))
        self.name = self.ini.get("Basic", {}).get("Name", "")
        self.cells = {}
        data = unpack_blocks(self.ini["IsoMapPack5"], lzo1x.decompress)
        for i in range(0, len(data) - 10, 11):
            x, y, tile, sub, level, _ice = struct.unpack_from("<HHiBBB", data, i)
            if x or y:
                self.cells[x, y] = (tile, sub, level)
        self.holes = self._fill_holes()

    def _fill_holes(self):
        """Cells inside the map that its pack leaves out read as clear ground at level 0, as the engine's cells start;
        a cell is inside when packed cells lie on both sides of it along both screen axes. Returns how many."""
        rows, cols = {}, {}
        for x, y in self.cells:
            lo, hi = rows.get(x + y, (x - y, x - y))
            rows[x + y] = (min(lo, x - y), max(hi, x - y))
            lo, hi = cols.get(x - y, (x + y, x + y))
            cols[x - y] = (min(lo, x + y), max(hi, x + y))
        holes = 0
        for r, (lo, hi) in rows.items():
            for d in range(lo, hi + 1, 2):
                x, y = (r + d) // 2, (r - d) // 2
                c = cols.get(d)
                if (x, y) not in self.cells and c and c[0] <= r <= c[1]:
                    self.cells[x, y] = (0, 0, 0)
                    holes += 1
        return holes

    def overlays(self):
        """{(x, y): (overlay index, overlay data)} of every cell with an overlay."""
        if "OverlayPack" not in self.ini:
            return {}
        kinds = unpack_blocks(self.ini["OverlayPack"], shptools.lcw_decompress)
        datas = unpack_blocks(self.ini["OverlayDataPack"], shptools.lcw_decompress)
        return {(i % 512, i // 512): (k, datas[i]) for i, k in enumerate(kinds) if k != 0xFF}

    def terrain(self):
        """{(x, y): terrain object type} (trees, lamps, rocks)."""
        return {split_cell(int(k)): v for k, v in self.ini.get("Terrain", {}).items()}

    def tubes(self):
        """The map's [Tubes]: (enter cell, enter facing, exit cell, [facing of each step]); facings 0 = N clockwise."""
        out = []
        for _k, v in sorted(self.ini.get("Tubes", {}).items(), key=lambda kv: int(kv[0])):
            nums = [int(n) for n in v.split(",")]
            steps = nums[5:nums.index(-1, 5)] if -1 in nums[5:] else nums[5:]
            out.append(((nums[0], nums[1]), nums[2], (nums[3], nums[4]), steps))
        return out

    def waypoints(self):
        """{waypoint number: (x, y)}."""
        return {int(k): split_cell(int(v)) for k, v in self.ini.get("Waypoints", {}).items()}

    def objects(self, section):
        """(owner, type, x, y) of each [Structures], [Units] or [Infantry] entry."""
        out = []
        for value in self.ini.get(section, {}).values():
            f = value.split(",")
            out.append((f[0], f[1], int(f[3]), int(f[4])))
        return out

    def light(self, level):
        """The ground's lighting at a height level: (red, green, blue) multipliers from [Lighting], as the engine's
        CellClass::Recalc_Attributes adds them."""
        lit = self.ini.get("Lighting", {})
        base = float(lit.get("Ambient", 1.0)) + float(lit.get("Level", 0.0)) * level - float(lit.get("Ground", 0.0))
        return tuple(base * float(lit.get(c, 1.0)) for c in ("Red", "Green", "Blue"))
