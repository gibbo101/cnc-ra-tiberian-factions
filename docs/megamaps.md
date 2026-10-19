# Mega maps: up to 255x255 cells

**Status:** Design; built on branch `megamaps-spike`, not in a release. The engine runs a 256x256 cell grid, a
200x200 skirmish map plays under the Remastered launcher, and every older map loads onto the new grid.
An official RA map and a TD-pack map play unchanged on the new grid.
**Open:** LAN with a joiner; `Zone_Span` as a loop;
a map editor that writes format 4; the lobby preview's start markers; the cost of the per-cell exports.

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
- The internal view (`TacLeptonWidth`) is 128 cells wide. On a bigger map `Adjust_Internal_View` takes the
  unconstrained path, the one EA uses for multiplayer with two humans, so clicks past it are not dropped.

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

Untimed. A 200x200 skirmish against the AI plays on the Deck with no slowdown felt, units selected included.
These are the costs the code shows.

- **Every map pays for the 65536-cell array**, not only big ones. Loops over `MAP_CELL_TOTAL` run four times
  longer: `Zone_Reset`, which is five flood fills each time walls or bridges change, the Tiberium growth scan
  (`MapClass::Logic` does a quarter more of the array per frame, so the growth cycle stays the same length),
  the naval AI's `AI_Base_Defense` and `Update_Spied_Power_Plants`.
- **The per-frame exports grow with the map's area.** `Get_Shroud_State` and `Get_Occupier_State` write an entry
  per cell. While units are selected, `Get_Player_Info_State` calls `What_Action` for every cell, about 40000 on a
  200x200 map against at most 16384 before. This is the likeliest frame-time cost on the Deck, and the first
  thing to time.
- **Long orders across a big map** may hit A*'s 4096-node budget (`ASTAR_MAX_EXPANSIONS`, `findpath.cpp`) and
  fall back.
- **`Zone_Span` is a recursive flood fill.** On an open map its depth stays small; on a maze-like 250x250 map it
  could exhaust InstanceServerG's stack. Converting it to an explicit stack is open.
- Memory rises by about 10 MB: the cell array, the two export arrays and `PlacementDistance`.

## Traps

- `MAP_REGION_HEIGHT` (`defines.h`) rounds with `REGION_WIDTH`. That is harmless while regions are square.
- `CarryoverObjectStruct::Cell` and the launcher editor's `CNC_Editor_Get_Cell_Data_By_Index` still pass
  128-stride cell numbers.
