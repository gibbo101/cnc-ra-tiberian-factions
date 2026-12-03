# TS and RA2 maps, rebuilt RA style

**Status:** Design, not started. The TS and RA2 Theatres add-ons are rebuilt as flat Red Alert maps on a real
tileset, replacing the per-map isometric pictures of `ts-theatres.md` and `ra2-theatres.md`. Until then the DLL builds
with `TF_THEATRES` 0, as if the add-ons didn't exist; the step that publishes them turns it on.
**Open:** every decision below; a one-map mockup before any tooling.

## Why

The current add-ons draw each map's isometric picture, heights included, and cut it into one-off tiles per RA cell.
Red Alert's launcher draws terrain as a square grid seen from straight above and places every unit on that grid with no
height, so the picture's height is paint only:

- units glide flat across painted slopes and terraces, and over ridges;
- a cell's passability is guessed from the picture's pixels, so ramps, cliff edges and roads beside buildings close
  where they shouldn't;
- structures drawn into the picture, such as bridges, break where the picture and the grid disagree;
- every map ships its own tiles, so the add-ons are large and slow to load.

The launcher can't be made isometric: its terrain renderer, camera and click mapping are its own code, out of the DLL's
reach (`launcher-vs-dll-ownership.md`). So the maps come to RA's grid instead of the other way round.

## The shape of it

A TS or RA2 map becomes an ordinary flat RA map, built from a shared tileset per theatre, as RA's own maps are:

- **Layout:** the map's diamond grid turned 45 degrees so its cells line up with RA's squares, at a scale still to be
  chosen. Today one RA cell covers two TS cells and only 9 of the 39 maps fit RA's 128 grid (`ts-theatres.md`); a
  finer scale grows every map, and some would outgrow the 256 grid (`megamaps.md`), so the scale is measured per map
  before it's picked.
- **Height:** none. TS's levels become plateaus at one ground height, edged by cliffs units can't cross and joined by
  ramps they can, as RA's own cliffs and slopes are drawn. Passability comes from the tile placed, never from pixels.
- **Art:** a top-down tileset in TS's and RA2's look: ground, roads, water and shores, cliffs, ramps. Flat ground
  converts from the games' own tiles; cliffs and ramps have no top-down original and need new art.
- **Special terrain:** tunnels, bridges, repair huts, ice, destroyable cliffs, RA2's garrisons and tech buildings, ore
  and gems, as RA-style tiles, overlays and objects. The DLL code that runs them today stays where it still fits.
- **Making the maps:** each map is built in the map editor (`cnc-map-editor`) on the new tilesets, against the game's
  original as its reference. The editor already loads and saves the 256 grid; it learns the new theatres, tiles and
  their cliff and ramp pieces from the mod's `mapeditor.json` (`scripts/editor_manifest.py`). A script may lay a first
  draft from the original's layout for the editor to finish.

## Decisions to make, in order

1. **Scale and layout:** one RA cell per TS cell, or larger; how rotated maps fill RA's rectangle; where start
   positions land.
2. **Height:** how many levels a plateau edge stands for, where cliffs go between levels that TS joins with slopes,
   and which slopes become ramps.
3. **Art:** the tile set for each theatre (TS temperate and snow, RA2's six), what converts and what's drawn new, who
   draws it, and in what resolution.
4. **Special terrain:** which TS and RA2 features carry over, and as what.
5. **Map making:** what the editor needs for the new tilesets (placing cliffs and ramps, previews, theatre
   switching), and whether a script lays a first draft of each map.
6. **Packaging:** one add-on per game as now, or per theatre; how the tilesets reach the launcher's theatre slots.

## Plan

Each step ends with a sign-off before the next starts.

1. **Mockup:** Pentagram drawn RA style as a picture, no tooling: layout, cliffs, ramps, ground. Judged by eye.
2. **Tileset proof:** a handful of real tiles for one theatre in the game, on a hand-placed test map: units on
   plateaus, at cliffs, up ramps, on roads.
3. **Map editor up to date:** the new theatre and its tiles in the editor through `mapeditor.json`, placeable and
   drawn as the game draws them.
4. **One map in game:** Pentagram built in the editor and played, AI included.
5. **All TS maps:** the rest of the 39 built in the editor, each checked against its TS original.
6. **RA2:** the same for RA2's maps and theatres, with its garrisons and tech buildings.
7. **Add-ons:** rebuilt, staged (`scripts/theatres_workshop.py`), played (VRAM on the largest maps, LAN and online
   games, their ADD-ONS rows once installed), then published.

## What carries over

- **Map reading:** `scripts/ts_map.py` and `scripts/ra2_map.py` read every map, tile, overlay and object from the
  installed games.
- **The DLL's map features** where they still fit: tunnels, bridges and ice (`ts-theatres.md`); garrisons, tech
  buildings and their bonuses, and ore and gems (`ra2-theatres.md`).
- **The 256 grid**, the add-on mounting and map-list filtering in `tf_launcher.cpp`, the ADD-ONS rows and the
  Workshop staging.
- **Open bugs in RA2's buildings**, which don't depend on the maps: listed in `todo.md`.
