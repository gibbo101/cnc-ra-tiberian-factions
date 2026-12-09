# Tiberian Sun maps in Red Alert

**Status:** Design, on main, off: built with `TF_THEATRES` 1 (`redalert/defines.h`), all 39 of TS and Firestorm's
multiplayer maps convert and play from the Official list through the TS Theatres add-on; releases build it 0, as if the
add-on didn't exist. Its per-map pictures are being replaced by flat RA-style maps (`theatres-ra-style.md`).
**Open:** the rebuild in `theatres-ra-style.md`.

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
as TS's own screen does. Pictures of TS's own maps, taken with TS's shroud off, are the reference it was checked against.

- **Tiles:** each cell's sub-tile diamond and its extra image (cliff faces, the raised part of ramps), back to front
  by `x + y` and depth-tested as TS draws them: each tile pixel's depth is `-(x + y) * 12` plus the depth byte the tile
  file stores for it, and a pixel draws only where it is no farther than what is there. Firestorm's `TEMPERAT.INI` and
  `ISOTEMP.MIX` come first, as TS's own maps use their tiles 960 and up.
- **Tile animations:** a tile set's `TileNNAnim` (in the section named after the set) draws its first frame over the
  tile it `AttachesTo`, centred on the cell plus `TileNNXOffset/YOffset`: tunnel roofs (`TUNTOP01` to `04`) over each
  tunnel mouth, and waterfalls.
- **Light:** the map's `[Lighting]` (`Ambient` plus `Level` per height level). A building with `LightVisibility`,
  visible or not, tints the ground around it: its strongest tint channel gains up to 0.68 and the others dip by 0.13 at
  its centre, fading to nothing at 0.47 of its `LightVisibility`. Those three values were measured against TS's screen.
  Objects take the cell's light but not the tint. `InvisibleInGame` buildings (TS's invisible lamps) aren't drawn.
- **Flat overlays:** railway tracks, veins and low bridges.
- **Standing objects:** high and rail bridges (their deck 13 pixels up), rocks, trees and the map's neutral buildings
  and lamps, each with its shadow frame. Trees and buildings draw from TS's SD art; the HD props can replace them.
- **Palettes:** the terrain palette for ground, trees and tile animations; a building in the unit palette with its remap
  range in the neutral houses' grey, unless its art sets `TerrainPalette`; Tiberium trees and blue crystal formations in
  their Tiberium's colour ramp; veins in the unit palette. A NewTheater building's file swaps its second letter.
- **Crop and scale:** the `LocalSize` rectangle and two cells past its right and bottom edges, which the game shows at
  the map's edge, cut into 32 pixel tiles. TS's art holds 34 pixels a cell, so 32 keeps
  nearly all of it at a quarter of 64's size; the launcher stretches each tile over its cell.

## Passability

The picture paints the height; units don't climb. Each RA cell takes a stock RA template for its land type, hidden
under the picture: `CLEAR1`, `W1` (water) or `B1` (rock). The converter reads the TS cell visible at the centre and at
9 by 9 points of each RA cell:

- **Water** where half the points show water. A shore tile's point counts as water where the picture there is the
  map's own water colour, so a pond or coast is water as far as it is drawn.
- **Rock** where the centre, or 40% of the points, show a cliff face, rock, a tunnel, a building or nothing. A tree,
  building, rock overlay or vein hole makes its cells rock, and a building's painting counts wherever it shows, so units
  never walk behind it and draw over its roof. A ramp's extra image can show a wall's side as well as its slope: its
  pixels count as wall where over half the 7 by 7 square around them is in colours the map's cliff faces use more than
  its open ground. Those count toward the 40% but not at the centre, so a kerb along a sloping road stays open.
- **Height steps:** TS refuses a step between two cells unless they are level, or one level apart with the lower cell a
  ramp (`FootClass::Can_Reach`). Where two neighbouring RA cells' centre TS cells can't reach each other within three
  such steps, the lower cell is rock. That closes a plateau's back edge, where the picture shows the plateau's top
  against the ground behind it.
- **Bridges:** every cell under a bridge deck is open; the deck hides the ground the land would be read from.
- **Tunnel mouths:** each mouth and the cell outside it are open.
- **Routes between starts:** where TS's own step rule joins two start points and the RA land doesn't (ground TS's camera
  shows behind a cliff), the cells along TS's shortest route open.

Every start point of all 39 maps reaches every other, Hot Springs' through its tunnels.

## Tiberium and walls

- **Tiberium:** TS's `TIB01` to `TIB20` are green (Riparius), its `TIB2_`, `TIB3_`, `TIB4_` and `BTIB` blue. Each RA cell
  takes the colour most of its TS cells carry, as one of two overlays of the DLL's (`OVERLAY_TSTIB`, `OVERLAY_TSTIBB`):
  Tiberium in every rule `TIB01` follows (`TF_Is_Tiberium`), a field spreads its own colour, green banks as ore and
  blue as gems; the radar shows green and teal.
- **Tiberium art:** `TIBTS` and `TIBTSBLUE` hold TS's density: two crystal clumps a cell, at points that repeat with RA's
  grid, each one of its type's 12 images (Riparius `TIB01`-`12`, Cruentus `TIB2_01`-`12`) with its shadow, in TS's
  `NeonGreen` or `NeonBlue` ramp. Eight layouts of the 12 growth stages make frame = stage + 12 x layout; the DLL
  (`TF_Ts_Tiberium_Frame`) picks the layout from the cell. The canvas is 320 pixels, so clumps overlap their
  neighbours, and the DLL reports that size to the launcher, which fits an overlay's art to the size it is given.
- **Walls:** TS's `GAWALL` and `NAWALL` become the mod's TS walls.

## The add-on and the Official list

`scripts/ts_official_maps.py` builds the TS Theatres add-on (`build/TS-Theatres`) and writes the mod's side:

- **Entries from 1001**, in map-name order, played by the carrier (`td-base-art.md`) from `CCDATA/TFTS<n>.INI`, with
  thumbnails of their own (`MOBIUS_RED_ALERT_MULTIPLAYER_<n>_MAP.DDS`): the bounds centred on a black 512 by 512 square
  their longer side fills, which is where the lobby puts the start markers. The lobby
  names the climate "TS Temperate" or "TS Snow" and shows the map's size; the strings are in the mod's `ModText.csv`.
- **The list files** are the mod's: with two mods on, the launcher read the mod's `INSTANCES.XML` and ignored the
  add-on's. So the TS entries are in the mod's `INSTANCES.XML` and `CNCMAPPREVIEWDATA.XML` (`td_official_maps.py`
  keeps them when it rebuilds the preview data). Every map list tests each entry through a stub that lists all of them
  (`0x11875C0`); the DLL redirects its 10 calls (`Instance_Listed`, `tf_launcher.cpp`) to drop entries from 1001 up
  while the add-on isn't loaded. A TS map still selected from an earlier session, or launched some other way without
  the add-on, shows a message pointing to Options, Mods. A launch from the map list is refused; a LAN or Steam
  lobby's launch, which can't be held back once sent, plays the carrier's own Hastings.
- **LAN and online:** with the add-on on every machine, a joiner loads and plays a TS map in its own theatre, the
  same as the host. TF's online games run through the LAN lobby, so they do too.
- **Tiles in archives:** each map's tile patches go in one MEG, `Data/TS_TFTS<n>.MEG` (`scripts/meg_build.py`,
  `scripts/tile_patches.py`). The add-on's 485,000 loose tiles put three minutes on the game's start; in 39 archives it
  starts in 26 seconds, as without it. The launcher's archive list is its own install's, so the DLL mounts the
  add-on's archives (`Mount_Ts_Theatres`, `tf_launcher.cpp`) the first time a TS map is shown or launched, when the
  launcher has listed the add-on's folder. A MEG names at most 65,535 files; the largest map has 20,394 tiles.
- **Size:** see the add-on's archives; 32 pixel tiles are a quarter of 64's.
- **Screenshots:** `scripts/probes/ts_showcase_map.py` writes a map with a base for the player and two armies, for
  pictures.

## How the launcher draws it

The picture goes in as the map's tile patches, the launcher's per-map override of the ground art: see the field
manual's [Per-map art with tile patches](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/per-map-art-with-tile-patches.md).
The launcher keys them by the running map's file name, so a carrier map finds `TFTS<n>`; a map from the Custom list gets
an empty name and no patches. A map's tiles load during its loading screen. Patch positions count from the cell one
up and left of the map bounds' top-left, so a patch's position is one more, each way, than its first cell's.

## Tunnels, bridges, ice and cliffs

The map's sections of TF's DLL (`redalert/tf_ts_maps.cpp`) carry TS's moving parts. They read nothing on any other map,
and a saved game reads them again from its scenario file, keeping the units inside tunnels and the cracked ice.
Each changing cell draws one-cell art from the map's own pictures, named by the map (`TFSPAN<n>`, `TFCLIFF<n>`,
`TFICE<n>` in the add-on's theatre folder, listed in the mod's tileset XMLs), through overlays the DLL lays. The
launcher draws shapes 0 to 255 only, so a set of more frames splits into banks of 256, the first under its name and the
rest under its name plus B, C and on (`TF_Art_Bank`).

- **Tunnels** (`[TFTubes]`: mouth, far mouth, length in TS cells, the cell past the far mouth): each TS tube joins two
  mouths. As in TS, the player's units show the enter cursor over a mouth or its roof, and a click sends them to the
  cell past the far mouth. A dest only tunnels reach, or that cell when the tunnel is the shorter way, paths to the
  mouth (`Find_Path`); there the unit leaves the map for 15 ticks a TS cell and comes out at the far mouth, or beside it
  when the mouth stays blocked, and carries on with its mission and its team. Zone checks, the infantry's among them,
  count a tunnel route as reachable, and an MCV inside one keeps its house in the game.
- **Bridges** (`[TFBridges]`: cell, land beneath, bridge; `[TFBridgeHuts]`): an AP or HE hit on a bridge's cell brings
  the whole bridge down by RA's own rule (`Random_Pick(1, BridgeStrength) < damage`), as its picture can't be cut
  cleanly on RA's grid. Every cell the bridge covers draws the ground without it; cells over water or a drop become
  that, and what stood on them dies. An engineer reaching a repair hut (`CABHUT`) restores the nearest fallen bridge
  within 12 cells and is used up, as in TS.
- **Ice** (`[TFIce]`: runs of cells): a vehicle of 400 strength or more (TS's heavy units, Weight 2 and up) or an AP or
  HE hit cracks ice; cracked ice cracked again breaks to water and drowns what is on it. Cracked ice refreezes after
  TS's 1000 frames, broken ice stays open. The art is eight cells of the map's ground drawn cracked and eight of its
  open water.
- **Destroyable cliffs** (`[TFCliffs]`: cell, opens, cliff): an AP or HE hit collapses the whole cliff as TS's
  `MapClass::Collapse_Cliff` does: its heights come off and two slope pieces make a ramp. The converter draws the map
  with every cliff collapsed for the art, and the cells that become slope turn to rough, passable ground.

## Red Alert 2

RA2's maps go through the same converter and builder, each reading the game's own profile: `ra2-theatres.md`.
