# Tiberian Sun maps in Red Alert

**Status:** Design, built on branch `ts-maps`. All 39 of TS and Firestorm's multiplayer maps convert, and play from the
Official list through the TS Theatres add-on. Not released.
**Open:** TS tunnels and destroyable cliffs; TS ice that breaks; bridges that can be destroyed, with their repair huts;
the add-on's Workshop item and its ADD-ONS row; LAN joiners; loading a saved TS game; the add-on's size; Tiberium fields read as rows while young.

TS's multiplayer maps played in Red Alert, looking as TS draws them: TS renders each map in its isometric camera, with
heights, cliffs and its own lighting. The converter draws the map the same way and cuts the picture into one tile per Red
Alert cell, so roads and cliffs that run diagonally in TS run diagonally across RA's grid, and neighbouring tiles meet
without a seam. The maps ship as the TS Theatres add-on; the mod carries the code and the lists.

## Scale and fit

TS's cells are squares like RA's: the isometric look is TS's camera, rotated 45 degrees and squashed 2:1. A cell
`(x, y)` at height level `h` is drawn at screen `((x - y) * 24, (x + y) * 12 - h * 12)`: a 48 by 24 pixel diamond, one
level 12 pixels up (OpenTS `LEVEL_PIXEL_H`).

- **Scale:** one RA cell is 33.94 of TS's screen pixels, the scale of the mod's HD TS buildings and units (one pixel per
  world unit, 128 to a cell), so they match the ground they stand on. One RA cell covers two TS cells.
- **Orientation:** TS's screen up is RA's up. TS's cell axes become RA's diagonals.
- **Fit:** the RA map is the picture of the TS map's `LocalSize`: its width times 1.41 by its height times 0.71 cells.
  9 of the 39 maps fit RA's 128 grid; the other 30 are 132 to 227 cells wide and play on the 256 grid
  (`megamaps.md`), written as `NewINIFormat` 4.

## The picture

`scripts/ts_map_picture.py` reads the map from the installed game (`scripts/ts_map.py`: the map INI, `IsoMapPack5`
through `scripts/lzo1x.py`, overlays, the theatre's tileset INI and tile files, `ART.INI` and `RULES.INI`) and draws it
back to front by `x + y`:

- **Tiles:** each cell's sub-tile diamond, lit by the map's `[Lighting]` (`Ambient` plus `Level` per height level), and
  its extra image, which holds cliff faces and the raised part of ramps. Firestorm's `TEMPERAT.INI` and `ISOTEMP.MIX`
  come first, as TS's own maps use their tiles 960 and up.
- **Flat overlays:** railway tracks, veins and low bridges.
- **Standing objects:** high and rail bridges (their deck 13 pixels up), rocks, trees and the map's neutral buildings
  and lights, each with its shadow frame. Trees and buildings draw from TS's SD art; the HD props can replace them.
- **Palettes:** the terrain palette for most; Tiberium trees and blue crystal formations in their Tiberium's colour ramp
  (below); veins in the unit palette. A NewTheater building's file swaps its second letter for the theatre's.
- **Crop and scale:** the `LocalSize` rectangle, scaled to 64 pixels a cell. TS's art holds 34 pixels a cell, so 64
  keeps all of it; the launcher stretches each tile over its cell.

## Passability

The picture paints the height; units don't climb. Each RA cell takes a stock RA template for its land type, hidden
under the picture: `CLEAR1`, `W1` (water) or `B1` (rock). The converter reads the TS cell visible at five points of
each RA cell:

- **Water** where three or more points show water.
- **Rock** where the centre, or three points, show a cliff face, rock, a tunnel or nothing. A tree, building, rock
  overlay or vein hole makes its cells rock; a bridge makes its cells open.
- **Height steps:** TS refuses a step between two cells unless they are level, or one level apart with the lower cell a
  ramp (`FootClass::Can_Reach`). Where two neighbouring RA cells' centre TS cells can't reach each other within three
  such steps, the lower cell is rock. That closes a plateau's back edge, where the picture shows the plateau's top
  against the ground behind it.

On Tiers of Sorrow both start points connect, and 2,520 of the 2,542 open cells are reachable; a unit sent onto the
upper level goes round a ridge and up TS's own ramp. `scripts/ts_map_to_ra.py`, the earlier converter that laid one RA
cell on each TS diamond, holds TS's step rule and a route check between start points.

## Tiberium and walls

- **Tiberium:** TS's `TIB01` to `TIB20` are green, its `TIB2_`, `TIB3_`, `TIB4_` and `BTIB` blue. Each RA cell takes
  the colour most of its TS cells carry, as one of two overlays of the DLL's (`OVERLAY_TSTIB`, `OVERLAY_TSTIBB`):
  Tiberium in every rule `TIB01` follows (`TF_Is_Tiberium`), a field spreads its own colour, green banks as ore and
  blue as gems. Their art (`TIBTS`, `TIBTSBLUE`) is TS's `TIB01` crystals, 12 growth stages, drawn with TS's
  `NeonGreen` or `NeonBlue` ramp in the remap range, as TS draws them; the radar shows green and teal.
- **Walls:** TS's `GAWALL` and `NAWALL` become the mod's TS walls.

## The add-on and the Official list

`scripts/ts_official_maps.py` builds the TS Theatres add-on (`build/TS-Theatres`) and writes the mod's side:

- **Entries from 1001**, in map-name order, played by the carrier (`td-base-art.md`) from `CCDATA/TFTS<n>.INI`, with
  thumbnails of their own (`MOBIUS_RED_ALERT_MULTIPLAYER_<n>_MAP.DDS`, the bounds stretched to 512 by 512). The lobby
  names the climate "TS Temperate" or "TS Snow" and shows the map's size; the strings are in the mod's `ModText.csv`.
- **The list files** are the mod's: with two mods on, the launcher read the mod's `INSTANCES.XML` and ignored the
  add-on's. So the TS entries are in the mod's `INSTANCES.XML` and `CNCMAPPREVIEWDATA.XML` (`td_official_maps.py`
  keeps them when it rebuilds the preview data). Every map list tests each entry through a stub that lists all of them
  (`0x11875C0`); the DLL redirects its 10 calls (`Instance_Listed`, `tf_launcher.cpp`) to drop entries from 1001 up
  while the add-on isn't loaded. A TS map still selected from an earlier session, or launched some other way without
  the add-on, shows a message pointing to Options, Mods, and the launch is refused.
- **Tiles in archives:** each map's tile patches go in one MEG, `Data/TS_TFTS<n>.MEG` (`scripts/meg_build.py`,
  `scripts/tile_patches.py`). The add-on's 485,000 loose tiles put three minutes on the game's start; in 39 archives it
  starts in 26 seconds, as without it. The launcher's archive list is its own install's, so the DLL mounts the
  add-on's archives (`Mount_Ts_Theatres`, `tf_launcher.cpp`) the first time a TS map is shown or launched, when the
  launcher has listed the add-on's folder. A MEG names at most 65,535 files; the largest map has 20,394 tiles.
- **Size:** 1.4 GB in all, Tread Lightly the largest at 54 MB.
- **Screenshots:** `scripts/probes/ts_showcase_map.py` writes a map with a base for the player and two armies, for
  pictures.

## How the launcher draws it

The picture goes in as the map's tile patches, the launcher's per-map override of the ground art: see the field
manual's [Per-map art with tile patches](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/per-map-art-with-tile-patches.md).
The launcher keys them by the running map's file name, so a carrier map finds `TFTS<n>`; a map from the Custom list gets
an empty name and no patches. A map's tiles load during its loading screen.

## Still to build

- **Tunnels:** two mouths joined by a route in the map's `[Tubes]` (8 of the 39 maps). Units would enter one mouth and
  leave the other after the route's travel time, with the mouths as a link the A* pathfinder can use. Until then the
  mouths are rock.
- **Destroyable cliffs:** TS's "Destroyable Cliffs" tileset, whose cells become passable when destroyed. The picture
  would carry the broken version, with the intact piece as a destructible object over it that blocks its cells.
- **Ice:** 16 maps have TS ice. In TS a vehicle of weight 4 or more breaks the 2 by 2 block ahead of it into water, weight
  2 or 3 cracks it, damage cracks it, cracked ice refreezes, and what stands on breaking ice sinks or drowns
  (OpenTS `MapClass::Break_Ice`). Here the picture would show the water, with the ice an overlay of the DLL's in its
  solid, cracked and broken states over it, deciding the cells' land. Today ice is solid ground.
- **Bridges and repair huts:** 27 maps have bridges and 26 have repair huts (`CABHUT`, 218). In TS bridges can be shot
  away, and an engineer entering a hut rebuilds the nearest broken span (`MapClass::Repair_Bridge`). Here the picture
  would show the gap, with each span a destructible overlay over it, open while it stands, and the hut a neutral
  building linked to its spans. Today bridges and huts are painted and can't be destroyed.

## Red Alert 2

RA2 is the same engine: the same tile files, `IsoMapPack5` and map INI. `ts_map.py` reads a tile's diamond size from its
file (60 by 30 in RA2), so RA2's maps draw the same way. They are larger.
