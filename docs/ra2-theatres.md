# Red Alert 2 maps in Red Alert

**Status:** Design, built on branch `ra2-maps`. Yuri's Revenge's 107 distinct multiplayer maps convert and play from
the Official list through the RA2 Theatres add-on, with RA2's ore and gems and walls that break. Not released.
**Open:** RA2's tech buildings as capturable buildings; the add-on's Workshop item and its ADD-ONS row.

RA2's maps played in Red Alert, drawn as RA2 draws them. RA2 is TS's engine: the same tile files, `IsoMapPack5` and
map INI, so its maps go through TS's converter and builder (`ts-theatres.md`), each step reading the game's own profile.
This doc lists what differs.

## Reading YR's install

`scripts/ra2_map.py` indexes every archive of an installed RA2 with Yuri's Revenge by name, in the order YR looks a file
up: `expandmd01.mix`, `ra2md.mix`, `ra2.mix`, the language and multiplayer archives, `mapsmd03.mix`, then the loose
`.mmx` and `.yro` bonus maps, nested archives included.

- **The map list** is YR's own, from its multiplayer list file; each map is named as YR's lobby names it, from its string
  tables (`ra2md.csf` over `ra2.csf`), without the player count.
- **Distinct maps:** YR lists 161; the co-op, Duel and Mega Wealth copies, the tournament copies (`XTN*`) and any map
  with the same size and theatre as one already listed are left out, which leaves 107.
- **Six theatres:** temperate, snow, urban, new urban, desert and lunar, each with its `*MD.INI` tileset, `ISO*.PAL`
  terrain palette, `UNIT*.PAL` unit palette and `<theatre>.PAL` game palette. A NewTheater object's file swaps its second
  letter for the theatre's (`T A U N D L`), then `G` for the generic copy.

## What the converter does differently

`scripts/ts_map.py` holds a profile per game (`ts_map.TS`, `ts_map.RA2`); the converter reads geometry and files from the
map's.

- **Scale:** an RA2 cell is a 60 by 30 diamond, a height level 15 pixels. One RA cell is 42.4 of RA2's screen pixels: two
  RA2 cells to an RA cell, as with TS. 64 of the 107 maps fit RA's 128 grid; the other 43 play on the 256 grid.
- **Ore and gems:** RA2's Riparius, Vinifera and Aboreus overlays (`TIB01`-`20`, `TIB2_`, `TIB3_`) are ore and its
  Cruentus (`GEM01`-`12`) gems. Each RA cell takes the kind most of its RA2 cells carry, as the DLL's `OVERLAY_RA2ORE` or
  `OVERLAY_RA2GEMS`.
- **Walls** (every `Wall=yes` overlay: the Allied, Soviet and Yuri walls, the Kremlin wall, the civilian fences) are
  painted into the picture, and each RA cell one stands on becomes one of the DLL's wall cells (below). Where two wall
  cells touch only at a corner, the cell beside them joins the first, so nothing slips between.
- **Palettes:** walls draw in the unit palette with the remap range grey, as both games draw a wall in the viewing
  player's colours; civilian and tech buildings are remapped grey unless their art says `Remapable=no`.
- **Light:** the map's `[Lighting]` `Ground` is taken off, as the engine does. The engine adds a lamp's tint linearly,
  so an RA2 lamp's glow scales with its tint against the TS lamp the glow was measured on (`ts-theatres.md`): RA2's
  faint night lamps (tints near 0.25) glow a sixth as much as TS's green lamps (1.5). This is not yet checked against
  RA2's own screen.
- **Bridges and repair huts** are TS's: high and low bridges (RA2's wooden `LOBRDB` ones too) fall whole and an engineer
  at a repair hut restores them. RA2 has no tunnels, ice or destroyable cliffs.
- **Islands:** three naval maps (Alaskan Oil Spill, Depth Charge, Tsunami) have their starts on islands, as in RA2.

Draw one map: `scripts/ts_map_picture.py XMP33U4 --game ra2 --preview DIR` (file name or title).

## Ore and gems in the DLL

`OVERLAY_RA2ORE` and `OVERLAY_RA2GEMS` behave as TS's green and blue Tiberium: they grow, spread and bank as Ore and
Gems, and draw in one of eight layouts per cell on TS Tiberium's larger canvas. Their art, `RA2ORE` and `RA2GEMS`, is
RA2's ore (`TIB01`-`12`) and gems (`GEM01`-`12`) in the theatre's game palette, two clumps a cell, built into the mod by
the add-on builder. The radar shows ore in RA's ore colour and gems in its gem colour. A converted RA2 map plants RA2 ore
where nothing grows nearby.

## Walls

`OVERLAY_RA2WALL` is a brick wall by RA's rules: it blocks, and takes damage in three levels of 70 from a force-fire
or any explosion beside it. The launcher draws nothing for it while the picture shows it whole.

Each wall cell belongs to a group, the RA cell its RA2 wall stood on. When one falls, its whole group goes
(`TF_Ts_Wall_Fallen`, `tf_ts_maps.cpp`), and every cell the group's painting covered draws a frame from the map's own
picture drawn without walls. A cell shows the painting of at most two groups, and holds a frame for each set of them
that can have fallen: frame = base + the mask of its fallen groups - 1 (`[TFWallPieces]`: cell, base, groups). The
frames are `TFWALL<n>.ZIP` in the add-on at 64 pixels; a cell takes them when 2% of it shows a wall. An empty cell
takes the overlay `OVERLAY_TSSPANC` to carry its art; a cell with ore or another wall keeps that.

The add-on's per-map art (bridges, walls) costs no video memory at start-up: with RA2 Theatres on or off, the game
measured 3,442 MB at the main menu on the desktop.

## The add-on

`scripts/ts_official_maps.py --game ra2` builds `build/RA2-Theatres` as it builds TS Theatres:

- **Entries from 2001**, in title order, played by the carrier from `CCDATA/TFR2<n>.INI`, each map's tiles in
  `Data/RA2_TFR2<n>.MEG`, marker `CCDATA/RA2THEATRES.INI`.
- **Theatres:** RA2's snow maps play in RA's snow theatre, the rest in temperate. The lobby names the climate as RA2
  does ("RA2 Urban", "RA2 Lunar") from the map's `[TFClimate]`.
- **The launcher** (`tf_launcher.cpp`) treats both add-ons from one table: each is listed, mounted and turned away
  without its add-on by its own range, marker, archives and message.
