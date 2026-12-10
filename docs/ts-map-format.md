# The TS map format

**Status:** Design, not built. What a Tiberian Sun map on a TS theatre stores in its scenario, what the game works out
from it when the map loads, and what the editor and the importer read and write.
**Open:** how the launcher draws the tiles; light; trains and their triggers.

## Rules

- **The map owns its data.** Everything a TS map needs is in its own scenario file, which the TS Theatres add-on ships.
  The game reads nothing from the player's Documents folder, and no file is shared between maps.
- **TS's own data, in TS's own form.** A section holds what TS's map holds, record for record, so the importer copies
  and the editor edits the same thing. Red Alert's LCW-and-text packing (`Put_UUBlock`) replaces TS's LZO, since the DLL
  and the editor already have LCW.
- **Nothing painted or pre-rendered.** Ground is TS's tiles. Every other map piece is a game object or overlay drawn
  from TS's own art, one asset per type, the same on every map. A piece without TS art in hand is left out.
- **Stored, not worked out offline.** Height, land, passability, bridges, cliffs and ice are worked out by the DLL when
  the map loads, from the tiles and TS's rules, as TS does. The importer computes none of them.

## The scenario

A TS map is an RA scenario, `NewINIFormat=4` on the 256 grid (`megamaps.md`), with these sections:

| Section | Holds |
|---|---|
| `[Map]` | RA's own: `Theater=TSTEMPERATE` or `TSSNOW`, and `X`, `Y`, `Width`, `Height`: the RA cells the map covers |
| `[MapPack]` | no templates: every RA cell is `0xFFFF`. The terrain is the TS layer |
| `[TSMap]` | TS's `Size` and `LocalSize`, and `Origin`: where TS cell 0,0's ground point lies, in RA leptons |
| `[TSIsoPack]` | TS's `IsoMapPack5` records, unchanged: per TS cell its x, y, tile, sub-tile, level and ice byte (11 bytes) |
| `[TSOverlayPack]`, `[TSOverlayDataPack]` | TS's overlay type and data for each TS cell (512 by 512 bytes each): Tiberium, veins, tracks, bridges, rocks, crates |
| `[TSStructures]` | TS's `[Structures]` lines, unchanged: the neutral buildings and lamps, on their TS cells |
| `[TSTerrain]` | TS's `[Terrain]` lines: trees, Tiberium trees and other terrain objects, by TS cell number |
| `[TSSmudge]` | TS's `[Smudge]` lines |
| `[TSTubes]` | TS's `[Tubes]`: the tunnels |
| `[TSLighting]` | TS's `[Lighting]` |
| `[TSBasic]` | the TS `[Basic]` switches the map's rules use: `TiberiumGrowthEnabled`, `VeinGrowthEnabled`, `IceGrowthEnabled` |
| `[Waypoints]` | RA's own, on RA cells: the start points, each on the RA cell over its TS start's ground |

A TS cell number is `y * 1000 + x`, as in TS. The DLL reads each packed section into a buffer of its own size: Tactical,
the largest of the 39 maps, holds 44,850 TS cells (493 KB of records), past the 256 KB `_staging_buffer`.

The add-on also ships the lobby's `.json` and `.tga` for each map, as it does today.

## The tileset table

One table per TS theatre, built from the installed game by a script and shipped in the add-on. The DLL and the editor
read the same file. For each tile index (TS's numbering, Firestorm's tiles included):
- its set, set name and art asset name, and its sub-tile count;
- for each sub-tile: land (TS's control byte), ramp type, height offset, whether it is randomised, and its damaged tile;
- the set's role, from the theatre's `[General]`: cliffs, ramps, water, shores, bridges, tunnels, ice, the blends (LAT).

The table also carries TS's `Fixup_Tile_Type` inserts, so the stored tile index maps to the drawn one as TS maps it.

## Worked out when the map loads

The DLL builds all of this from the TS layer, the table and TS's rules (OpenTS and `reference/ts-rules`):

- **Ground:** each TS cell's level and ramp, its corners from the ramp type. A ground point's height is its cell's level
  plus its ramp, blended.
- **Ground blends:** TS's `Fixup_LAT` runs on every cell, as TS runs it at load.
- **Land:** each TS cell's land from its sub-tile; on snow, TS's ice edge tiles are water.
- **RA cells:** each RA cell's land, and the directions a ground unit may step out of it, by TS's step rule between the
  TS cells under the two RA centres: level, or one level apart with a ramp (`FootClass::Can_Reach`). Tunnel cells, low
  bridges and the beach rule as `theatres-ra-style.md` sets them out. This replaces the converter's offline table.
- **Destroyable cliffs:** found from the cliff sets and TS's collapse rule; their collapsed heights and land are made
  ready, not stored.
- **Bridges:** from the bridge overlays (`BRIDGE1`, `BRIDGE2`, `LOBRDG*`, `RAILBRDG*`) and the bridge tile sets: decks,
  ends, pillars, sections and their layer, as `theatres-ra-style.md` describes.
- **Tiberium:** TS's Tiberium overlays become the RA overlays on the RA cell over each TS cell's ground, by majority
  colour.
- **Objects:** each `[TSStructures]` and `[TSTerrain]` entry becomes its own type's object on the RA cell over its TS
  cell's ground, its art drawn at the TS cell's screen position and height.
- **Ice:** from the ice sets and each cell's ice byte.

A save keeps what changes in play (fallen bridges and cliffs, ice, Tiberium, objects), as RA saves its map.

## Types and art

- **Neutral buildings and lamps:** one building type per TS type (`CABHUT`, `CAARMY01`, lamps...), with TS's
  `Foundation` laid over the RA cells its TS cells' ground covers, TS's strength and flags, and TS's own art from the
  install. Lamps that TS marks `InvisibleInGame` are objects with no art.
- **Terrain objects:** one terrain type per TS type (`TREE01`, `TIBTRE01`, `BIGBLUE3`...), TS's art and behaviour
  (`theatres-ra-style.md`).
- **Overlays:** TS's overlay types, each drawn from its own art.
- **Tiles:** TS's tiles, one asset per tile, in the TS theatre's own tileset (`theatres-ra-style.md`, "A tileset of our
  own draws").

HD art replaces a type's TS art once it is delivered, with no change to the map.

## The editor

`cnc-map-editor` reads and writes the sections above as they are. It shows TS's cells, edits a cell's tile, sub-tile
and level, places TS objects and overlays on TS cells, and keeps `[Waypoints]` on the RA cells over the ground it shows.
It runs the same load-time rules as the DLL to show land and passability, from the same tileset table. Brushes for
cliffs, shores, roads and blends come later.

## The importer

It turns one of TS's maps into this format: TS's sections copied into theirs, `[TSMap]`'s `Origin` and the RA `[Map]`
rectangle from `LocalSize`, the start points onto RA cells, and the lobby files. It works out nothing the DLL works out.

## Checks

- A map loads with no `tf_ts_*` file in Documents, and two TS maps in a row each get their own ground.
- For Pentagram, Theme Park and Tiers of Sorrow, the RA land and step directions the DLL works out match the probe
  converter's tables, cell for cell, or differ only where the difference is traced to a TS rule.
- The editor opens each imported map and saves it back with every TS section byte-identical.

## Left open

- **Drawing the tiles:** as the launcher's own terrain (loaded into its terrain layer when the map starts) or as map
  entries sent each frame. Either way, from whole TS tiles: no per-map cut-outs.
- **Light:** TS lights the ground by level and by lamps. The tiles draw unlit until light is drawn live; frames lit for
  one map are not used.
- **Trains:** the tracks and their trigger scripts.
