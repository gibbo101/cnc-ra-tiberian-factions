# Mega maps: up to 255x255 cells

**Status:** Design; built on branch `megamaps-spike`, not in a release. The engine runs a 256x256 cell grid, a
200x200 skirmish map plays under the Remastered launcher, and every older map loads onto the new grid.
An official RA map and a TD-pack map play unchanged on the new grid.
**Open:** LAN with a joiner; a map editor that writes format 4; coarse routing measured in play on the Deck; the lobby
preview's start markers, which the launcher reads on the 128-wide grid.

The largest playable map is 253x253 inside the 255-cell limit, about four times the area of the old 126x126.
`scripts/probes/megamap_test_map.py` writes the 200x200 test map (`TFMEGA`) for `Local_Custom_Maps/Red_Alert`.

## The ceiling: 255 cells per side

Three things cap a side at 256 cells, and none of them moves without rewriting the launcher's side of the ABI:

- **The launcher's cell numbers are bytes.** `CNCDynamicMapEntryStruct::CellX/CellY` and
  `CNCPlayerInfoStruct::HomeCellX/HomeCellY` in `dllinterface.h` are `unsigned char`.
- **Coordinates are 8.8 fixed point.** A `LEPTON` is 16 bits, a cell byte and a sub-cell byte, and
  `CNCObjectStruct` sends positions to the launcher as those 16-bit leptons.
- **`TARGET` packs a coordinate in 12 bits per axis** (`target.cpp`): 255 cells x 16 + 8 = 4088, inside 4095.

`DisplayClass::Read_INI` clamps `[Map]` so the map and its one-cell border end by cell 255; a width of 256 would
also wrap `Cell_To_Lepton` to 0. Going past 256 would need 32-bit coordinates throughout the engine, a new
`TARGET` encoding, and patches to every ClientG reader of the byte and lepton fields. That is a different project.

## The launcher contract

The launcher has no 128 limit of its own. It draws, scrolls and radars whatever size the static map export
gives it: the camera is clamped to `OriginalMapCellX/Y/Width/Height`, and the radar shows the whole map.

Two exports have fixed 128x128 arrays in `dllinterface.h`: `CNCMapDataStruct::StaticCells` and
`CNCPlayerInfoStruct::ActionWithSelected`. The structs keep their size. `tf_megamap.cpp` patches InstanceServerG
instead, the process that calls the DLL and serializes its exports:

| Export | InstanceServerG 1.153.745903 | Patch |
|---|---|---|
| Static map | `lea edi,[ebp-0x90294]` at `0x59235A`, the base of the cell copy loop | `mov edi, <our array>` |
| Player info | `lea ecx,[edi+0x1ed]` at `0x5982A4`, the action list handed to the copy at `0x524550` | `mov ecx, <our array>` |

- Both copies take their length from the export (width x height, `ActionWithSelectedCount`) and resize to it;
  neither caps at 16384. Only the source pointer was fixed inside the struct.
- The patch runs at DLL load inside InstanceServerG. It accepts the stock bytes or an earlier load's patch, and
  leaves anything else alone.
- **Trap:** the server process outlives the DLL. `DllMain` restores the stock bytes on `DLL_PROCESS_DETACH`, or a
  later game in the same server reads freed memory.
- If the patch could not be applied, a static map past 16384 cells is cut to fit and the action list is sent
  empty (the cursor falls back to the arrow), rather than overrunning the server's buffers.
- The launcher decodes cell **offset** lists (`CNCObjectStruct::OccupyList`, the sidebar's `PlacementList`) on
  a fixed 128-wide grid, the same for every map. `TF_Megamap_Launcher_Offset` re-encodes each offset as
  `dy * 128 + dx`.
- Exported pixel positions are relative to the internal view's origin. `Coord_To_Pixel` converts them as ints,
  since `Lepton_To_Pixel`'s signed short cast turns 128 cells or more negative.
- `Read_Scenario` sizes the internal view (`TacLeptonWidth`) to the map, but the legacy render buffer behind it
  (`SeenBuff`) is 3072 pixels, 128 cells. On a map bigger than the buffer (`TF_Map_Past_Internal_View`),
  `Legacy_Render_Enabled` returns false, the path EA uses for multiplayer with two humans, and
  `DisplayClass::Draw_It` refuses to draw whoever calls it.
- **Trap:** the legacy render must not run on a big map. It draws every object into that buffer, and anything past
  cell 128 writes beyond it and crashes InstanceServerG. Test against the buffer: a test against `TacLeptonWidth`
  compares the map with itself and is never true.

## The engine

- `MAP_CELL_W/H` are 256 (`defines.h`). `CELL` is a 32-bit `long`, with `X:8, Y:8` bitfields. It is `long`
  rather than `int` because `TARGET` is an `int`, and the engine overloads on the two (`Direction`,
  `TargetClass`, `Get_Node`, `EventClass`).
- Offset lists (`Occupy_List`, `Overlap_List`, exit lists) stay `short` and end in `REFRESH_EOL`; never retype
  them as `CELL`.
- `CellClass::ID` is a `CELL`, and `CellClass::Zones` is 16-bit: a big map with ponds and rocks passes 255 zones.
- No coordinate bit is spare, so `HIGH_COORD_MASK` is 0. Running off the world shows as a wrap instead:
  `TF_Coord_Wrapped` (`tf_grid.cpp`) for bullets and `Coord_Scatter`, and `Scroll_Map` measures from the old view.
- `DisplayClass::In_View` tests the cell range, not the old 14-bit mask.
- `_staging_buffer` holds 256 KB, enough for a 256x256 MapPack.

## Map files

A scenario numbers its cells as `y * width + x`, in the MapPack and OverlayPack and in every cell field:
`[Waypoints]`, `[CellTriggers]`, `[TERRAIN]`, `[SMUDGE]`, `[Overlay]`, `[UNITS]`, `[INFANTRY]`, `[STRUCTURES]`,
`[SHIPS]`, `[AIRCRAFT]`, `[Base]` and team move-to-cell missions.

- **`NewINIFormat` 4** files use width 256 and pack 65536 cells. The DLL writes format 4.
- **Format 3 and older** use width 128. Each reader passes the number through `TF_File_Cell`, which places it at
  its real x and y, so every existing map loads unchanged. The files on disk are never rewritten.
- The lobby takes its preview and start markers from the map's `.json` and `.tga`, not the scenario. How it
  reads `Waypoints` in the `.json` for a 256-wide map is unchecked.
- Savegames change layout, so saves from a 128-grid build do not load.

## Performance

Measured on the Steam Deck with the dev timing log (`tf_megamap.cpp`): a 253x253 map, eight players (seven AI), at
the server's 59 ticks a second. A 200x200 skirmish against the AI plays with no slowdown felt.

| Per tick | Early game | Late game, 25 minutes in |
|---|---|---|
| Game logic (the tick) | 1.4-2 ms | about 5 ms, single ticks to 15-25 ms |
| of which pathfinding (A*) | under 0.5 ms | about 3 ms, 200-230 searches a second |
| Dynamic map export (smudges, overlays, aprons) | about 1.2 ms | about 1 ms |
| Shroud export | about 1.2 ms | about 1 ms |
| Occupier export | about 0.6 ms | about 0.6 ms |
| Objects, sidebar, player info | under 0.5 ms together | under 0.5 ms together |

At its worst the server spends about 8 ms of each 17 ms tick. A 25-minute eight-player match at 253x253 ran without
a fault.

- TS aprons are stamped once a frame from the standing TS buildings (`TF_Apron_Stamp`), and each cell reads its
  stamp. Searching for them on every cell made the dynamic map export cost 4.5-6 ms a tick at 253x253.
- The legacy render does not run on a big map, which saves its per-tick draw as well as avoiding the crash above.

These are the other costs the code shows.

- **Whole-grid scans cover only the square holding the map** (`TF_Grid_Scan_End`, `tf_grid.h`; trap: the next row
  is counted, since `XY_Cell` wraps row 256 to cell 0): at least the old
  128x128, so a map that fits it is scanned over the same cells, in the same order, as before. That covers
  `Zone_Reset`, the Tiberium growth scan, the AI's map scans and the map reveals.
- **The per-tick exports grow with the map's area.** `Get_Shroud_State` and `Get_Occupier_State` write an entry
  per cell. While units are selected, `Get_Player_Info_State` calls `What_Action` for every cell, about 64000 on a
  253x253 map against at most 16384 before.
- **Long orders route over sectors** (`tf_hpath.cpp`). A* alone runs out of its 4096-node budget
  (`ASTAR_MAX_EXPANSIONS`, `findpath.cpp`) on a long route, about 3 ms a search, and `FootClass::Basic_Path`
  retries a failed path at each looser `MoveType`: 10-20 ms for one unit in a tick, the single-tick spikes in the
  table. On a map past the old grid, `Find_Path` asks `TF_HPath_Waypoint` first:
  - a dest in another zone of the unit's `MZone` (the wall destroyers' zones for a path through walls) is not
    searched;
  - a dest more than 40 cells away is searched toward a waypoint up to 40 cells along a coarse route, since a unit
    drives only the first 12 moves of a path before it searches again; a failed waypoint search falls back to the
    search to dest.
- **The coarse graph** splits the map into 16x16-cell sectors, with entrances where zoned ground crosses a border
  and the cost between each pair inside a sector. It follows `Zone_Reset`, rebuilding only sectors whose zoned cells
  changed and their neighbours. Zones ignore buildings and units, so A* steers round those near the unit.
- `scripts/probes/hpath_test/run.sh` checks the router natively against brute-force shortest paths on 253x253 open,
  maze and random grids: no wrong unreachable verdict, routes within 11% of the shortest (0.3% on average), and
  incremental rebuilds that match full ones. On the dev PC a full build takes 8-15 ms and a route 0.03-0.1 ms.
- A* keeps visited cells in a per-cell table stamped per search, on every map: against the hash map it replaced, a
  full search at 253x253 costs half, and the same searches on a 126x126 map run 2.27 times faster.
- **`Zone_Span` fills from an explicit stack**, not recursion, so a maze-like 250x250 map cannot exhaust
  InstanceServerG's stack. A full `Zone_Reset` at 253x253 takes 14-16 ms, open map or maze; it runs at load
  and when walls or bridges change.
- Memory rises by about 10 MB: the cell array, the two export arrays and `PlacementDistance`.

## Traps

- `MAP_REGION_HEIGHT` (`defines.h`) rounds with `REGION_WIDTH`. That is harmless while regions are square.
- `CarryoverObjectStruct::Cell` and the launcher editor's `CNC_Editor_Get_Cell_Data_By_Index` still pass
  128-stride cell numbers.
