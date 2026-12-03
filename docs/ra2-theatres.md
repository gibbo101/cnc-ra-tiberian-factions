# Red Alert 2 maps in Red Alert

**Status:** Design, on main, off: built with `TF_THEATRES` 1 (`redalert/defines.h`), Yuri's Revenge's 107 distinct
multiplayer maps convert and play from the Official list through the RA2 Theatres add-on, with RA2's ore and gems and
walls that break; releases build it 0. Its per-map pictures are being replaced by flat RA-style maps
(`theatres-ra-style.md`).
**Open:** the rebuild in `theatres-ra-style.md`; the Secret Lab's bonus, which waits for RA2's units to join the mod;
each building's own strength. If a city map profiles slow, index the `TF_Ra2_*` lookups by cell; the maps build could
share one RA2 install across its workers (each loads 660 MB).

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
  `OVERLAY_RA2GEMS`. An ore mine (`SpawnsTiberium`, the `TIBTRE` terrain) is painted, so the cells its art covers are
  rock, as under a building's art: ore there would draw over the mine.
- **Walls** (every `Wall=yes` overlay: the Allied, Soviet and Yuri walls, the Kremlin wall, the civilian fences) are
  painted into the picture, and each RA cell one stands on becomes one of the DLL's wall cells (below). Where two wall
  cells touch only at a corner, the cell beside them joins the first, so nothing slips between.
- **Palettes:** walls draw in the unit palette with the remap range grey, as both games draw a wall in the viewing
  player's colours. A painted building is remapped grey unless its art says `Remapable=no`; a live building (below) is
  always remapped, as RA2 remaps every building in its owner's colour and ignores `Remapable` there.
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
RA2's ore (`TIB01`-`12`) and gems (`GEM01`-`12`) in the theatre's game palette, two clumps a cell, each centred by its
grown art on its point so a field stays on its cells, built into the mod by the add-on builder. The radar shows ore in
RA's ore colour and gems in its gem colour. A converted RA2 map plants RA2 ore where nothing grows nearby.

## Walls

`OVERLAY_RA2WALL` is a brick wall by RA's rules: it blocks, and takes damage in three levels of 70 from a force-fire
or any explosion beside it. The launcher draws nothing for it while the picture shows it whole.

Each wall cell belongs to a group, the RA cell its RA2 wall stood on. When one falls, its whole group goes
(`TF_Ts_Wall_Fallen`, `tf_ts_maps.cpp`), and every cell the group's painting covered draws a frame from the map's own
picture drawn without walls. A wall cell keeps the land under it, so a wall on a cliff's edge falls to rock. A cell
shows the painting of at most two groups, and holds a frame for each set of them
that can have fallen: frame = base + the mask of its fallen groups - 1 (`[TFWallPieces]`: cell, base, groups). The
frames are `TFWALL<n>.ZIP` in the add-on at 64 pixels; a cell takes them when 2% of it shows a wall. An empty cell
takes the overlay `OVERLAY_TSSPANC` to carry its art; a cell with ore or another wall keeps that.

The add-on's per-map art (bridges, walls) costs no video memory at start-up: with RA2 Theatres on or off, the game
measured 3,442 MB at the main menu on the desktop.

## Buildings

RA2's garrisonable and capturable buildings (`CanBeOccupied` or `Capturable` in its rules) are buildings of the DLL's,
drawn by their own sprites; the rest of the scenery stays painted.

- **The converter** draws each one's shadow into the picture and cuts its body out, lit as the map lights it. Its
  `ActiveAnim` loops (an oil derrick's pump and flag) are drawn over it as up to 32 phases, whole then damaged, the
  longest loop setting the phases and their pace (`Rate`, 900 a frame a tick); their shadows, half-transparent, are left
  out, as the launcher drops pixels under half alpha. It sits on the RA cell under its foundation's centre, as `RA2CIV`
  or, when RA2 can capture it, `RA2TECH`, owned by Neutral in `[STRUCTURES]`. Its cells stay blocked by the picture's
  land. It occupies the cells whose centre shows its RA2 foundation, then the rock cells its art covers, at most 31 and
  none shared with another building, so a click, a shell or an engineer anywhere on it reaches it.
- **The map** gives each its art and rectangle: `[TFCivilianArt]` (`TFCIV<n>.ZIP`, frames at the picture's own
  resolution), `[TFCivilians]` (plot, first frame, the rectangle in classic pixels from the plot's top-left, phases,
  game ticks a phase), `[TFCivilianNames]` (`RA2<type>`) and `[TFCivilianCells]` (the cells it occupies, as offsets from
  the plot). Its selection box is centred on the plot and reaches the farther edge of its art each way, so the health
  bar clears it.
- **The launcher** draws it from the DLL's export (`TF_Ra2_Civilian_Draw`): it centres an `RA2CIV`'s art half a cell
  right of and below the position it is handed, so the rectangle is moved from there. Its frame is the phase the game's
  frame count reaches, from the damaged phases once it's damaged. It goes out under its `RA2<type>` name, which
  `RABUILDABLES.XML` and `ModText.csv` name as RA2 does (McBurger Kong, Tech Oil Derrick), for the tooltip.
- **Tech buildings:** one engineer of any faction captures one outright, as in RA2. A tech building draws from
  object art, not its map's, since the game paints house green on map art one fixed red: the add-on's build bakes each
  type once per RA2 theatre a map uses it in (all its phases, house areas pure green, no map lighting) as
  `TFT<type><theatre letter>`, and the map names it in `[TFObjectArt]`. The launcher paints a captured one in its
  owner's colour. It leaves a neutral object's house green unpainted, so a neutral tech building goes out as the
  Special house, which the mod's `CNCRATEAMCOLORS.XML` paints grey with TD's Nod-unit shift. A captured Oil Derrick pays 1000 once and 20 every 100 frames; a Civilian
  Hospital heals its owner's infantry by a sixth of their strength every 50 frames, a Machine Shop their vehicles by
  5/400 every 75: RA2's `SelfHeal` amounts taken as a share of RA2's infantry (125) and tank strength. A Tech Airport
  grants RA's paratrooper drop, as RA2's grants `ParaDropSpecial`. A Tech Power Plant gives its owner one RA power
  plant's power, as RA2's `Power=200` is its Allied plant's. A Tech Outpost fires RA2's `HoverMissile` (25 HE, a
  burst of two every 50 frames, 1 to 6 RA2 cells out) as RA's Dragon missile, which flies RA2's projectile art at
  ground and air alike, at its owner's enemies' units, soldiers, ships and aircraft. As RA2's `UnitRepair`, it mends
  its owner's stopped vehicles within a cell and a half of it by 8 strength every 14 frames (`RepairStep`,
  `URepairRate`), a full repair costing 15% of the vehicle (`RepairPercent`). A Secret Lab captures but gives
  nothing: RA2's grants one of its own secret units, none of which is in the mod.
- **Garrisons** (`redalert/tf_garrison.cpp`): a building RA2 lets soldiers occupy (`CanBeOccupied`) holds its
  `MaxNumberOccupants`, listed in the map's `[TFGarrisons]`. As in RA2, only each side's basic soldier goes in: RA's
  Rifle Infantry, TD's Minigunner and TS's Light Infantry, and none once the building is at red health. One sent to a
  building held by nobody or its own side, by a click anywhere on its drawn art, walks to the nearest open cell beside
  it, since its cells are rock the path can't cross, and goes in from there; the building turns to that side.
- **Held**, it draws RA2's garrisoned picture (sandbags, wire, boarded windows) with its house areas in the owner's
  lobby colour, baked once per colour (`[TFGarrisons]`'s second number); on a dense city map that adds up to about
  160 MB of art. Selected, it shows every player a pip for each place, filled for each soldier inside.
- **Fire, as RA2's:** one soldier shoots at a time, in turn round the garrison, his own weapon made RA2's
  `OccupyWeapon` (an Allied or GDI side's at twice its damage and 3/4 its delay, as the GI's UCPara beside his M60; a
  Soviet or Nod side's at 4/3 and 4/5, as the Conscript's UCM1Carbine), then at 1.2 times its damage,
  from his window (art.ini `MuzzleFlash<n>`, RA2's pixels on the ground from the base cell, projected into the map's
  `[TFMuzzles]`), with RA2's window flash (`UCFLASH` for an Allied or GDI side, `UCCONS` for a Soviet or Nod one) and
  shot sound (`AlliedOccupiedAttack`, one of three takes), which the add-on ships (`scripts/r2_pack_garrison_fx.py`). The building rearms for the
  next soldier's weapon, its rate of fire divided by the soldiers inside and by 1.2. It reaches RA2's
  `OccupyWeaponRange`, 5 RA2 cells plus half its shorter side (`[TFGarrisons]`'s third number), from its centre; an RA2
  cell is 0.71 of an RA cell across. It picks the nearest enemy infantry, vehicle, vessel or building in reach; a
  player's garrison picks a building only when it fights back (a weapon or a garrison), as in RA2, and an AI's any.
- **Orders:** selected, it takes an attack order on any enemy in reach, and its soldiers fire on that until it dies or
  leaves reach. The deploy key sends them out onto the cells around it, as do red health and its destruction, unharmed;
  the empty building goes back to Neutral.
- **The AI** counts a garrison as armed when choosing targets, worth its soldiers' `Risk` on every difficulty, and
  answers one shooting its harvester or base as it answers infantry and vehicles. Every 60 ticks a computer house sends
  one idle rifleman into the nearest building it can garrison within 12 cells of its base, keeping at most half its
  riflemen inside so its teams still form.

## The add-on

`scripts/ts_official_maps.py --game ra2` builds `build/RA2-Theatres` as it builds TS Theatres:

- **Entries from 2001**, in title order, played by the carrier from `CCDATA/TFR2<n>.INI`, each map's tiles in
  `Data/RA2_TFR2<n>.MEG`, marker `CCDATA/RA2THEATRES.INI`.
- **Theatres:** RA2's snow maps play in RA's snow theatre, the rest in temperate. The lobby names the climate as RA2
  does ("RA2 Urban", "RA2 Lunar") from the map's `[TFClimate]`.
- **The launcher** (`tf_launcher.cpp`) treats both add-ons from one table: each is listed, mounted and turned away
  without its add-on by its own range, marker, archives and message. The ADD-ONS screen lists both on its THEATRES
  tab (`pack-panel.md`). LAN and online joiners load and play RA2 maps as they do TS's (`ts-theatres.md`).
