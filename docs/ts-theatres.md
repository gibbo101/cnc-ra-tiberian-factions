# Tiberian Sun maps in Red Alert

**Status:** Design. A probe converts a TS multiplayer map into a Red Alert map drawn with TS's own picture
of it, and one map has been played end to end. Nothing ships yet.
**Open:** TS's trees and other terrain objects; TS's Tiberium art; the HD art pass over the upscaled
picture; DXT1 tiles; the Official-list entries; load time on the Deck; maps over 126 cells.

TS's multiplayer maps played in Red Alert, looking as TS draws them: TS renders each map in its
isometric camera, with heights, cliffs and its own lighting. The converter draws the map the same way
and cuts the picture into one tile per Red Alert cell, so roads and cliffs that run diagonally in TS run
diagonally across RA's grid, and neighbouring tiles meet without a seam.

## Scale and fit

TS's cells are squares like RA's: the isometric look is TS's camera, rotated 45 degrees and squashed
2:1. A cell `(x, y)` at height level `h` is drawn at screen `((x - y) * 24, (x + y) * 12 - h * 12)`: a
48 by 24 pixel diamond, one level 12 pixels up (OpenTS `LEVEL_PIXEL_H`).

- **Scale:** 128 pixels per RA cell, which is 33.94 of TS's screen pixels. That is the scale of the mod's
  HD TS buildings and units (one pixel per world unit, 128 to a cell), so they match the ground they stand on. One RA cell
  covers two TS cells.
- **Orientation:** TS's screen up is RA's up. TS's cell axes become RA's diagonals.
- **Fit:** the RA map is the picture of the TS map's `LocalSize`: `LocalSize` width times 1.41 by height
  times 0.71 cells. RA's map is at most 126 cells a side (`megamaps-feasibility.md`), and 9 of TS's 39
  multiplayer maps fit: Narrow River, Tiers of Sorrow, Hot Springs, Theme Park, Dueling Islands,
  Desolation Redux, They All Float, Tiberium Garden Redux and Hidden Valley. The others are 133 to 228
  cells wide.

## The picture

`scripts/probes/ts_iso_map.py` reads the map from the installed game (`scripts/ts_map.py`: the map INI,
`IsoMapPack5` through `scripts/lzo1x.py`, overlays, the theatre's tileset INI and tile files) and draws it
back to front by `x + y`:

- **Tiles:** each cell's sub-tile diamond, lit by the map's `[Lighting]` (`Ambient` plus `Level` per
  height level), and its extra image, which holds cliff faces and the raised part of ramps.
- **Firestorm's tilesets first:** `expand01.mix`'s `TEMPERAT.INI` and `ISOTEMP.MIX` replace TS's and add
  tiles 960 and up (crystal, swamp, blue mold), which TS's own maps use.
- **Crop and scale:** the `LocalSize` rectangle, scaled 3.77 times to 128 pixels a cell.

The probe scales with Lanczos, which is soft at 128 pixels a cell. The HD pass redraws the TS tiles the
maps use once, and the picture is drawn from those.

## Passability

The picture paints the height; units don't climb. Each RA cell takes a stock RA template for its land
type, hidden under the picture: `CLEAR1`, `W1` (water) or `B1` (rock). The probe reads the TS cell
visible at five points of each RA cell:

- **Water** where three or more points show water.
- **Rock** where the centre, or three points, show a cliff face, rock, a tunnel or nothing.
- **Height steps:** TS refuses a step between two cells unless they are level, or one level apart with
  the lower cell a ramp (`FootClass::Can_Reach`). Where two neighbouring RA cells' centre TS cells can't
  reach each other within three such steps, the lower cell is rock. That closes a plateau's back edge,
  where the picture shows the plateau's top against the ground behind it.

On Tiers of Sorrow both start points connect, and 2,520 of the 2,542 open cells are reachable. A unit
sent onto the upper level goes round a ridge and up TS's own ramp.

Start points and Tiberium go on the RA cell their TS cell is drawn in. Tiberium is RA's `TIB01`.

`scripts/ts_map_to_ra.py` is the earlier converter, which laid one RA cell on each TS diamond. It holds
TS's step rule, and its route check compares routes between start points in TS and on the RA grid.

## How the launcher draws it

The picture goes in as the map's tile patches: the launcher's per-map override of the ground art, which
the base game uses to retouch its own maps. The field manual's
[Adding a theatre of your own](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/custom-theatres.md)
covers why new terrain template names can't do this.

- **Files:** `Data/XML/TILEPATCHES/MAPS/RA/<KEY>_MAPPATCHES.XML` places patches at cells relative to the
  map's top-left; each `PATCHES/<name>_PATCH.XML` lists a patch's tiles; each tile is a loose 128 pixel DDS,
  `Data/ART/TEXTURES/SRGB/PATCHES/<NAME>/<TILE>-00.DDS`. The probe writes 8 by 8 cell patches
  (`scripts/probes/ts_tilepatch_probe.py`, which also writes a labelled test pattern).
- **New names load,** for patches and for a map with no patches of its own, from loose files that are in
  the mod when the game starts.
- **Per map, at the loading screen:** only the map being played has its tiles read, during its loading
  screen; 3,010 tiles in 2.6 seconds and 9,216 in 7 seconds on the desktop.
- **The key** is the map's file name. An Official-list map started through the skirmish carrier
  (`td-base-art.md`) uses its own file, `TFTD<number>`. A map from the Custom list gets an empty key from
  the launcher, so custom maps can't carry patches.
- **Size:** a DXT5 tile is 22,000 bytes with mips; Tiers of Sorrow, 86 by 35 cells, is 66 MB. EA's own
  opaque patch tiles are DXT1, half that.

## Red Alert 2

RA2 is the same engine: the same tile files, `IsoMapPack5` and map INI. `ts_map.py` reads a tile's
diamond size from its file (60 by 30 in RA2), so RA2's maps draw the same way. They are larger, so fewer
fit.
