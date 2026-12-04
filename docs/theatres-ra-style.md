# TS maps on a native TS theatre

**Status:** Design, researched; a tileset of TF's own is proven to draw. Tiberian Sun's 39 multiplayer maps are rebuilt from a real TS tileset in a
theatre of its own, with TS-style height, and made in the map editor. This replaces the per-map isometric pictures of
`ts-theatres.md`. RA2's maps follow the same route once TS's work (`ra2-theatres.md`). Until then the DLL builds with
`TF_THEATRES` 0, as if the add-ons didn't exist; the step that publishes them turns it on.
**Open:** units behind raised ground; every decision below.

## The goal

A map is built from pieces that join, as Red Alert's own maps are: ground and its blends, cliffs, ramps, water and
shores, roads, bridges and tunnels, each a template the editor places and the game draws. Height plays and shows as it
does in TS: units stand on plateaus, climb ramps, are blocked by cliffs and see further from high ground.

The painted pictures failed because the grid didn't know the picture: units glided flat over painted slopes, passability
was guessed from pixels, bridges broke where picture and grid disagreed, and every map shipped its own tiles.

## Tiberian Sun's terrain

What the 39 maps use, by cells (27 temperate maps, 760,098 cells; 12 snow maps, 357,092 cells):

| Family | Temperate | Snow |
|---|---|---|
| Clear | 44% | 49% |
| Ground blends (LAT) | 22% | 11% |
| Ramps | 15% | 12% |
| Water, shores, waterfalls | 9% | 11% |
| Cliffs | 5% | 6% |
| Roads | 3% | 2% |
| Ice | under 1% | 8% |
| Bridges, tunnels, pavement, rough patches | under 1% each | under 1% each |

Decoration sets are unused, and about 20 sets per theatre (the Marble Madness and height sets) have no art in the game.

**Height.** A cell stores a level from 0 to 12 and its tile's ramp shape; one level is 12 screen pixels. Only cliffs,
waterfalls, bridges, tunnel sides and the cliff-and-ramp composites carry height in their art, and a cliff piece always
spans exactly 4 levels. Flat ground keeps its height in the cell's level, and temperate plateaus sit at levels 2, 6 and
10 (65% of cells). A ramp climbs one level per cell.

**How pieces join.** None of it is in TS's INIs:
- Ground blends: the game picks one of 16 transition tiles from which of the 4 side neighbours are another ground, on
  every cell at load (OpenTS `cell.cpp`, `Fixup_LAT`). The maps match the rule on all but 65 of 208,295 cells.
- Ramps: 20 shapes (straight, outer and inner corner, steep, double); a cell's corners differ by at most one level.
- Cliffs: TS's random-map generator picks a cliff piece from which neighbours are exactly 4 levels higher (OpenTS
  `map.cpp`, `Place_Cliff`); FinalSun's cliff tool lists front and back pieces (`FSData.ini`, shipped with TS's
  editor). Pieces 1-22 face the viewer, 23-40 are the back edge.
- Shores: piece groups, facings and offsets in OpenTS `map.cpp` (`Place_Shore`).
- World-Altering Editor ships TS's joins as data (`ConnectedTileDrawer.ini` on its TS branch: cliffs, cliffs into water,
  shores, ice shores, dirt and paved roads) and a planner that chains pieces along a drawn path.

## Red Alert's side

**A tileset of our own draws.** The launcher crashes on a new template name or a repointed frame inside a stock
tileset ([Adding a theatre of your own](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/custom-theatres.md)),
but a new tileset file draws, under new names, from its own art folder. Proven on the Deck:
- a loose `Data/XML/TILESETS.XML` (the stock index plus one line) lists a new tileset file, and a theatre slot in
  `GameConstants_Mod.xml` names it;
- its `RootTexturePath` is a new folder of loose DDS frames, and its tile keys are names no stock tileset has;
- a map in that theatre draws every template from it, and units play on it.

The DLL sends each cell's template name and icon, so a TS theatre's pieces can keep TS's own names. A name the slot's
tileset lacks draws a white box: terrain objects (rocks, trees) look up their own names in the same tileset.
`scripts/probes/template_wall_test.py` builds the test.

**Theatres and templates.** A theatre is a launcher slot in `CNCRATheaterTilesets` plus a DLL `TheaterType`; TF fills
slots 0-5. A template's theatre mask is one byte, so 8 theatres fit. Template ids are 16-bit and icons 8-bit; TF's TD
templates take 401-610, and several DLL paths treat every id from 401 up as TD. RA's own pieces join by their art
only: no connection data exists.

**Height in the DLL.** Proven on the Deck with a probe DLL (`scripts/probes/height_probe.patch`) that stands 4x4-cell
blocks two levels up on a desert map, 12 classic pixels a level:
- **Drawn lift:** subtracting the lift from a unit's draw position (`DLL_Draw_Intercept`) moves its sprite, turret,
  selection box and health bar together. Blending the lift between cell centres makes units climb and descend an edge
  over one cell, as on a ramp.
- **Hover and tooltip:** the launcher's own hover test and tooltip use the exported centre; raising `CenterCoordY` by
  the lift puts them on the drawn sprite. `CellX/Y` makes no difference.
- **Clicks:** the DLL traces a click through height (the first raised cell whose drawn top is under the cursor), so
  clicking a raised unit's sprite selects it, the cell below selects nothing, and move orders reach the raised cell
  drawn under the cursor.
- **Drag boxes:** `DisplayClass::Select_These` tests each unit at its drawn position, and a box around a raised sprite
  selects it.
- **Buildings, smudges and overlays:** a building drawn lifted keeps its box, hover and deploy cursor; an MCV deploys
  on a raised cell. A cell's smudges, bibs and overlays lift with it in `Cell_Class_Draw_It` (seen on Tiberium).
- **Placement:** the launcher draws its preview from the DLL's per-cell placement data and sends the chosen cell back
  (`SIDEBAR_REQUEST_PLACE`), so both can be traced through height; not yet tried in play.

**Units the TS way.** Buildings and infantry stay sprites. Vehicles are drawn live from their 3D models and tilt as TS's
do, by the TS ramp type (0-20) of the cell they stand on, which the height model supplies per cell beside the lift.

What stays flat or open:
- terrain tiles, shroud and the radar sit on their cells. Raised ground is drawn by its tiles' art and placement, and
  TS draws shroud and radar flat too;
- hiding a unit behind raised ground: TS does it with a per-pixel depth buffer in its tiles, and the launcher draws all
  terrain before any object. Cliff faces exported as objects (as trees are) are the candidate: the DLL's sort order
  already draws a TS war factory's door frame over a vehicle in its bay.

## Prior art

- **Dawn of the Tiberium Age** went the other way: RA's and TD's flat maps onto TS's engine, so it needed no height.
  Its cliffs, shores, rivers and bridges are painted on level-0 tiles and block by land type. Its remakes of RA maps fit
  the originals at one RA cell to two TS cells, built by hand, a scale between the two grids. Its editor config shows a
  connected-tile vocabulary for one theatre's cliffs: 33 pieces, 8 ends and 25 runs, front and back. Reference only:
  its art has no licence for reuse.
- **World-Altering Editor** (GPL v3, C#): the connected-tile planner and its data format suit square templates as well
  as TS's; its MCP server exposes tile sets, tile placement with ground blending, connected-tile drawing, heights,
  objects, screenshots and validation to an agent.
- **OpenRA's TS map generator** holds per-tile corner heights and ramp and blend tilers.

## The map editor

`cnc-map-editor` compiles its theatres in, and `mapeditor.json` can't declare one. It clears unknown template ids when a
map loads, places whole templates only, and has no cliff, shore or road brush. Its rules for ids from 401 up still
follow TF's retired `[TFTDTiles]` section. A TS theatre needs: a theatre a mod declares, its templates, a connected-tile
brush on joining data, and height painting if height ships.

## Decisions to make, in order

1. **The piece set:** TS's pieces as TF's own templates under TS's names, or regrouped for a square grid.
2. **Height:** the gameplay rules (sight, range, movement between levels) and what stands in for TS's depth buffer.
3. **Art:** what converts from TS's tiles and what's drawn new, at 128 px per cell.
4. **The editor:** declared theatres, joining data and a brush, height painting, an agent interface.

## Plan

Each step ends with a sign-off before the next starts.

1. **Tileset proof:** a handful of TS pieces in game on a hand-placed map: ground, a blend, a cliff, a ramp.
2. **The editor:** the theatre, its pieces and a cliff brush.
3. **One map in game:** built in the editor and played, AI included.
4. **All 39 maps,** each checked against its TS original, then the add-on.

## What carries over

- `scripts/ts_map.py` reads every TS map, tile and record from the installed game.
- The DLL's tunnels, bridges and ice (`ts-theatres.md`), the 256 grid, the add-on mounting and map-list filtering in
  `tf_launcher.cpp`, the ADD-ONS rows and the Workshop staging.
