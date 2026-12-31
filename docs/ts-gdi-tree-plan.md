# TS GDI tree

**Status:** Reference; every TS GDI entity listed here is in the mod as of 5.5.0.
**Open:** the queue at the end.

What is built, how each piece is ported, and the traps. The faction itself (lobby
slot, crest, EVA, voices) is `ts-gdi-faction.md`. Art rules live in the `ts-to-ra-hd-art` and
`unit-art-placement` skills, launcher render rules in `launcher-render-contracts.md`, and the
Firestorm, EMP and subterranean arcs in `firestorm-design.md`, `emp-cannon-design.md` and
`subterranean-design.md`.

---

## How the tree is gated

- **The construction yard grants the tech tree, never the picked faction.**
  `HouseClass::Yard_Factions()` is the single source the ownership gates read, for buildings,
  units and production alike. A house holding a TS yard, built or captured, builds the TS tree.
- **Era door rule:** TS units exit only TS factories and vice versa (`Who_Can_Build_Me`). Power,
  refinery and repair satisfy prerequisites across all three eras; radar and the tech centre stay
  faction identity.
- **Every TS type ships a `Prerequisite=` chain from TSFACT,** and every new prerequisite token
  needs its `Can_Build` remap `continue`, or the type is silently unbuildable.
- **The `TS` IniName prefix dodges the TD building HP doubling,** which keys on a `TD` prefix
  (`BuildingTypeClass::Read_INI`).
- **TS cameos carry the TS badge** (bit 0x10, digit `G`) when a category is producible from two
  or more yards. `TF_Apply_Cameo_Badge` always appends `_<hex>` to the sidebar AssetName, so a
  TS-tree type (`TF_Is_TS_Tree_Type`) requests `RA_<IniName>_0`: every buildable needs that
  variant in `RABUILDABLES.XML`, not only its base entry. `cameo_variants_build.py` rewrites its
  block, so TS `_G` entries sit in their own appended block.
- **Stats are TS's own** (TS `RULES.INI`, OpenTS for behaviour), a generation ahead of RA and TD.
  A roster balance pass is a decision in `todo.md`.

## Roster

Live values from `CCDATA/rules.ini`. TL −1 means not buildable: deploy-only, crate-only, a
superweapon payload, or dormant.

**Base buildings**

| Ours | TS | TL | Cost | Str | Prereq | Notes |
|---|---|---|---|---|---|---|
| TSFACT | GACNST | −1 | 2500 | 1000 | (TSMCV deploy) | 3x2 |
| TSPOWR | GAPOWR | 1 | 300 | 750 | TSFACT | south-row footprint |
| TSTURB | GAPOWRUP | 7 | 100 | 100 | TSPOWR | power turbine plug |
| TSPROC | PROC | 1 | 2000 | 900 | TSFACT, TSPOWR | 4x3, free TSHARV |
| TSSILO | GASILO | 1 | 150 | 300 | TSPROC | |
| TSPILE | GAPILE | 1 | 300 | 800 | TSFACT, TSPOWR | barracks |
| TSWEAP | GAWEAP | 2 | 2000 | 1000 | TSPROC, TSPILE | 4x3, layered door |
| TSRADR | GARADR | 3 | 1000 | 1000 | TSPROC | south-row footprint |
| TSHPAD | GAHPAD | 5 | 500 | 600 | TSRADR | no free aircraft |
| TSTECH | GATECH | 6 | 1500 | 500 | TSWEAP, TSRADR | |
| TSDEPT | GADEPT | 7 | 1200 | 1100 | TSWEAP | service depot |
| TSDROP | GADROP (cut from TS) | 9 | 2000 | 800 | TSRADR, TSTECH | Dropship Bay, 3x2 |
| TSPLUG | GAPLUG | 10 | 1000 | 1000 | TSPROC, TSTECH | Upgrade Center |
| TSPION / TSPODS / TSSEEK | plugs | 10 | 1500 / 1000 / 1000 | 100 | TSPLUG | Ion Cannon Uplink, Drop Pod Node, Seeker Control |
| TSPULS | | 6 | 1000 | 500 | TSRADR | EMP Cannon (`emp-cannon-design.md`) |
| TSFGEN / TSFSDF | GAFIRE / GAFSDF | 9 | 2000 / 250 | 800 / 200 | TSTECH / TSFGEN | Firestorm (`firestorm-design.md`) |

**Defences and walls**

| Ours | TL | Cost | Str | Prereq | Notes |
|---|---|---|---|---|---|
| TSCTWR | 2 | 200 | 500 | TSPILE | bare component tower |
| TSVULC / TSCSAM / TSROCK | 2 / 5 / 9 | 150 / 300 / 600 | 500 | TSCTWR + TSPILE / TSRADR / TSPILE | the plug is the armed tower type |
| TSWALL | 6 | 50 | 1 | TSPILE | concrete wall |
| TSGATEH / TSGATEV | 6 | 250 | 350 | TSPILE | gates |
| TSNWALL, TSNGATEH / V | −1 | 50 / 250 | 1 / 350 | TSPILE | TS Nod pieces, dormant |

**Vehicles**

| Ours | TS | TL | Cost | Str | Prereq | Notes |
|---|---|---|---|---|---|---|
| TSMCV | MCV | 10 | 2500 | 1000 | TSWEAP, TSTECH | deploys TSFACT |
| TSHARV | HARV | 1 | 1400 | 1000 | TSWEAP, TSPROC | `Tracked=yes`. Sidebar side, with TSSMEC's, TSSONIC's and TSAPC's, `scripts/ts_pack_units_wave.py` |
| TSSMEC | SMECH | 2 | 500 | 175 | TSWEAP | Wolverine |
| TSTITN | MMCH | 3 | 800 | 400 | TSWEAP | Titan |
| TSLIMP | | 3 | 550 | 100 | TSWEAP, TSRADR | Limpet Drone (deploys TSDLIMP). Sidebar side and sounds `scripts/ts_pack_limpet.py` |
| TSAPC | APC | 6 | 800 | 200 | TSWEAP, TSPILE | `SPEED_AMPHIBIOUS` |
| TSJUGG | | 6 | 950 | 350 | TSWEAP, TSRADR | Juggernaut, deploy-to-fire |
| TSMEMP | | 6 | 1000 | 800 | TSWEAP, TSPULS | Mobile EMP |
| TSLPST | | 6 | 950 | 600 | TSWEAP, TSRADR | Mobile Sensor Array (deploys TSDPSA) |
| TSHVR | HVR | 7 | 900 | 230 | TSWEAP, TSRADR | Hover MLRS |
| TSSONIC | SONIC | 9 | 1300 | 500 | TSWEAP, TSTECH | Disruptor |
| TS4TNK | 4TNK | −1 | 1700 | 600 | | Mammoth Mk. I: arrives only in pairs by dropship (TS4PAIR) |
| TSHMEC | HMEC | 10 | 3000 | 800 | TSDROP, TSTECH | Mammoth Mk. II, bay-delivered |
| TSMDIV | | 10 | 2800 | — | TSDROP, TSTECH | Mech Division token: 3 Titans + 2 Wolverines |
| TS4PAIR | | 10 | 3200 | — | TSDROP, TSTECH | Mk. I Reserve token: two reinstated Mk. Is |
| TSMWAR | | 10 | 1800 | 800 | TSWEAP, TSPLUG | Mobile War Factory (deploys TSDWEAP) |
| TSSUBTANK / TSSAPC | | −1 | 750 / 800 | 300 / 175 | | Devil's Tongue, Subterranean APC: crate finds. Sidebar side `scripts/ts_pack_subterranean.py` |
| TSTTNK | TTNK | −1 | 800 | 350 | | Tick Tank, Nod's: a crate find; digs in as TSTICK (TS [GATICK]). Sidebar side `scripts/ts_pack_ttnk.py`, fire points `scripts/ts_ttnk_muzzle.py` |
| TSHUNT | | −1 | | 500 | | Hunter Seeker, the Seeker Control's payload |

**Infantry and aircraft**

| Ours | TS | TL | Cost | Str | Prereq |
|---|---|---|---|---|---|
| TSE1 | E1 | 1 | 120 | 125 | TSPILE |
| TSE2 | E2 | 2 | 200 | 150 | TSPILE |
| TSENGINEER | ENGINEER | 2 | 500 | 100 | TSPILE |
| TSMEDIC | MEDIC | 4 | 600 | 125 | TSPILE |
| TSJUMPJET | JUMPJET | 6 | 600 | 120 | TSPILE, TSRADR |
| TSGHOST | GHOST | 10 | 1750 | 200 | TSPILE, TSTECH |
| TSORCA | ORCA | 5 | 1000 | 200 | TSHPAD |
| TSORCAB | ORCAB | 8 | 1600 | 260 | TSHPAD, TSTECH |
| TSCARRY | TRNSPORT | 9 | 750 | 175 | TSHPAD, TSDEPT |
| TSORCATRAN | ORCATRAN | 5 | 1200 | 200 | TSPILE, TSHPAD |

---

## Buildings

### Footprints and boxes

- **The selection box is centred on the BSIZE plot** (the field manual's
  [Building selection boxes](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/building-selection-boxes.md#the-rule)), so TSFACT and TSDROP sit
  on 3x2 plots: a 3x3 plot's empty top row would hold their boxes off the art.
- **TSPOWR (2x2 box) and TSRADR (2x4 box) use a south-row footprint**: the rows behind it are art
  that units walk behind and buildings may stand on. The ghost is the south row and the bib
  (`Placement_Ghost_Rows_Above`), and the rows behind need only be on the map.
- **Damage states use frame 1**, the frame TS shows, across the tree; the bay keeps its weathered heavy art.
- **Aprons draw under everything:** the renderer derives them from the owning building's
  footprint (the `_aprons` table in `dllinterface.cpp`), not from map state. Ore and bibs draw
  over them, nothing erases them, and they vanish with the building.
- **`Target_Coord` anchors TSPROC (the dock-lane gap) and the tall towers (the art-spill row) to
  occupied cells,** or the Mk. II's railgun sweep could not damage them.

### The Upgrade Center's superweapons

Nine Upgrade Center art blocks cover every state (`BuildingClass::Shape_Number`): the
one-of-each rule bars two superweapon plugs of one type, so no other combination can occur.
Resource plugs stack by design (`Can_Upgrade`): the power plant takes two turbines.

- **Drop pods** (`SPC_TS_DROPPODS`): altitude draws as a northward screen shift (the field manual's
  [How the launcher draws sprites](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/how-the-launcher-draws-sprites.md#height-is-a-shift-north)),
  so only east and west approaches read as a 45° fall; from the south a pod would draw two
  drop-heights off-screen and pop in late. The spawn sits one drop-height back along the approach so the slide lands on the
  target cell, and PODRING flashes at the shifted entry point, as TS's AtmosphereEntry does. Each
  pod (`TSPODDROP`, `bullet.cpp`) spawns one drop-height to the side of the landing zone and falls
  at equal horizontal and vertical speed, so it arrives as it grounds. It trails SMOKEY every 6
  frames, drawn north by altitude; touchdown spawns the trooper, a DROPPOD1/2 husk and DROPEXP. TS keeps husks forever; ours fade after
  5 loops, by choice. Each pod's strafe does `TF_POD_STRAFE_DAMAGE` (25), because at 50
  five pods' strafes one-shot power plants and barracks. The
  5-minute recharge was chosen to sit between the paratroops and the Ion Cannon (not a TS value).
- **The Hunter Seeker** (`SPC_TS_HUNTSEEK`) flies as an `AircraftClass`, not a bullet. One left click launches it (`launcher-vs-dll-ownership.md`); only the
  AI fires it on ready.

### Walls and component towers

- A TS yard builds its own concrete wall and gates (TSWALL, TSGATEH/V), and no sandbags; every wall
  placement line-fills (`house.cpp`).
- **Component towers are standalone defences:** a wall run stops at one rather than binding into
  it, a tower can't be placed on a wall segment, and wall arms end flush on the cell boundary.
- **The plug is the armed tower type.** Placing TSVULC, TSCSAM or TSROCK replaces the bare TSCTWR
  in place, restores full health as in TS and installs rather than builds; selling an armed tower refunds
both the tower and the plug (`Refund_Amount`). Weapons
  are TS verbatim (`[TSVulcanTower]`/`[TSSA]`, `[TSRPGTower]`/`[TSRPG]`, `[TSRedEye2]`/`[TSSAMWH]`).
  The AI builds them as a two-step (`TF_AI_Tower_Step`: a bare tower, then the plug, counting plugs
  in production against bare towers; `TF_Plug_Host`).
- **The tower is TS's own sprite; the turrets are TS's `GTCTWR_B/_C/_D`,** packed by
  `scripts/ts_pack_ctwr_hd.py`. The armed towers have no body art of their own: `Image=TSCTWR` in
  rules.ini, and `BuildingClass::Draw_It` draws the bare tower's healthy or damaged frame, then the
  turret (`TSVULCT`, `TSROCKT`, `TSCSAMT`) at the turret frame `Shape_Number` gives. Walls come from
  `scripts/ts_pack_walls.py` (16 joins x 3 damage).
- Traps: each turret set rotates about its own pivot (`_B` 23.08,13.69 / `_C` 23.99,11.37 / `_D`
  24.03,11.12); turret scale is about 0.75 of the body width (measured in TS); `GTCTWRMK`'s tail
  frames are debris cels, not build stages; the SAM's odd pixels are TS's own art, not ours to
  repaint.
- **HD rebuilds** (TS-HD-Graphics-Pack): `scripts/ts_blender_tower.py` models the tower with its
  connectors on N/E/S/W; `scripts/ts_render_tower_glb.py` renders a generated 3D tower, repainting
  it by geometry because such models bake their lighting into the texture.
  `scripts/gate_cameos.py` makes the gates' sidebar cameos and their badged variants.

### War factory (TSWEAP)

**The layers** (`building.cpp`'s TS war factory draw; the Mobile War Factory's are the same under
`TSDWEAP*`): the body `TSWEAP` is the bay interior, the opening's back wall. While unloading, the
under-door floor `TSWEAPUD` (TS's `UnderDoorAnim=GAWEAP_1`) draws over it. The near face, the whole
hangar minus the opening at the idle phase (`TSWEAPNF`, or `TSWEAPNU` while unloading), stands in
front of a vehicle in the bay, and the roll-up shutter `TSWEAPDR` (`DoorAnim=GAWEAP_D`,
`DoorStages=9`; the damaged run repeats the nine stages) draws over that. GTWEAP frames 0/1/2 are
healthy / damaged / a more wrecked look TS never draws, and `GTWEAP_D` frames 9-17 are TS's shadows of stages 0-8 (frame n +
count/2), which decode as magenta silhouettes: TS ships no damaged door art.

- **Exit seats** (`tsweap_exit_seats.inc`): on the door's centre line, `TSWEAP3_SEAT` for tracked
  and wheeled hulls (half a cell inside the threshold) and `TSWEAP3_SEAT_MECH` for walkers (deeper,
  their feet on it), because a walker's sprite centre sits well above its feet. The Mobile War
  Factory's door is 20 leptons deeper, so `TSDWEAP_SEAT` and `TSDWEAP_SEAT_MECH` are too.
- **Bay pulls:** a unit whose HD art shows past the shut door or over the roof waits deeper by a pull of its
  own (`building.cpp`), and the Titan and Juggernaut draw antenna-less bay frames until clear of the roof
  (`UnitClass::TF_Hides_Antenna`). `scripts/wf_bay_sim.py` measures both from the packed art, for each factory.
- **Exit rails:** the vehicle leaves its seat on `Rail_To`, straight south onto the exit cell's
  centre, plot cell (1,2) (`TS_Weap_Exit_Offset`), for both factories.
- **Exit sort clamp:** a unit on the rail sorts just under the near face and the door until its body
  has cleared the threshold (`dllinterface.cpp`, `TSWEAP3_WALKER_CLEAR` / `TSDWEAP_WALKER_CLEAR` for
  walkers), so the doorway's frame keeps drawing over the part still inside.
- **The factory keeps its centred sort** (`Sort_Y`): sorting the whole factory south covers every
  poke-through but hides a vehicle in the bay.
- **Sort** (`dllinterface.cpp`'s draw intercept): the near face and shutter sort just south of the
  door's threshold (`NF`/`NU` at Sort_Y + 192, `DR` at + 200; + 212 / + 220 for the Mobile War
  Factory), so the shut door covers a seated vehicle and the rising door reveals it. The back wall
  sorts half a row north of the plot (Sort_Y − 512), under anything in the bay.
- **Four coupled constraints** for any resize, solved on paper before one build: containment (art
  at least as tall as the tallest exiting unit; the Titan is 52.2 classic px), the box (centred on
  the plot), ghost honesty (the ghost covers every cell the ground art touches; hard-clipping the
  pad looks wrong), and spawning inside (units spawn behind the shut door and drive out;
  materialising at the open door was rejected).
- The Mobile War Factory deploys into `STRUCT_TSDWEAP`, a TS war factory to the code on the same
  3x3 plot, layers, exits and box, with its own art and a 12-stage door 20 leptons deeper. The truck
  stands in the hall's middle cell, plot cell (1,1), where the build-up's first frame draws it
  (`TF_Deploy_Origin`, `TF_Pack_Up`; `emp-cannon-design.md`).

### Refinery (TSPROC) and its dock

- **Footprint 4x3 less its north-east cell**, which is open ground: units cross it, resources grow on it and
  other buildings may stand on it. Two building rows plus the apron row; tall art overhangs the passable row north
  of the plot. The centre cell (BSIZE_43 row 1, col 2) is the bay-mouth pad, so every
  `Center_Coord`-keyed dock geometry indexes itself. TSPROC's pad is the apron-row cell
  `Coord + 3*MAP_CELL_W + 2`.
- **Dock geometry, dialled live and final:** line-up on the SE plate cell centre, a dead-straight
  reverse at facing 92 (TSHARV) / 94 (TDHARV), park at pad + (40,74) / pad + (3,23), a settling
  pivot to true SE, and a motionless unload. Do not re-derive these from reference PNGs. The
  roll-off seats ride `ROLL_OFF_DOCK_SEAT` (`DriveClass::Track21`), as do the war factory exit and the
  depot; each unit steps its own rail (`DriveClass::Rail_Step`, `drive.cpp`), so rails running at once
  never share waypoints. Pairings and dock time:
  `harvester-docking-rework-plan.md`.
- **TSHARV.ZIP has 64 frames** (`scripts/ts_pack_hd_buildings.py`): 0-31 the harvester, 32-63 TS's
  unloading truck with its bed lowered, not drawn.
- **The refinery radio protocol gates on literal `STRUCT_REFINERY || STRUCT_TDPROC` in about 15
  sites;** all take TSPROC. Repair (`STRUCT_REPAIR || STRUCT_TDFIX`, ~17 sites) and radar
  (`STRUCT_RADAR || TDHQ || TDEYE`, 7 chains) take the TS types the same way.

**Aprons** (`SMUDGE_TSWEAPBB`, `SMUDGE_TSPROCBB`, 5 wide x 3 tall over each 4x3 plot):
- They draw as terrain: the TD-template ground entry (`IsOverlay`, `IsTheaterShape`,
  `Type=OVERLAY_V12`, `SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_GHOST`), so their tiles live in the terrain
  tileset (the field manual's [HD tilesets and ZIPs](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/hd-tilesets-and-zips.md#traps)). A mod
  tileset replaces the base file, so the mod ships a full `RA_TERRAIN_SNOW.XML`.
- `Is_Clear_To_Build` refuses to build over any bib; aprons are exempt (`Is_TS_Apron_Cell` vetoes
  the plot and leaves the 5th column free, where the concrete tapers past the plot). The whole apron
  row is vetoed because the placement preview claims the full bottom row of the 4x3 refinery.
- **The hazard stripes are baked gold:** ground art gets no house colour (the field manual's
  [HD tilesets and ZIPs](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/hd-tilesets-and-zips.md#traps)).
- **A third apron moves five things together:** `SmudgeType` in `defines.h` and its class in
  `sdata.cpp`, the `Bib_And_Offset` branch in `bdata.cpp`, `Is_TS_Apron_Smudge` in `building.cpp`,
  `Is_TS_Apron_Cell`'s offset table, and `aprons` in `ts_pack_tree.py` (which fails the build if
  the art outgrows its grid).

### The Dropship Bay (TSDROP)

The TS Dropship (DSHP.VXL at TS's 6.4 px/voxel) descends vertically over the deck: a three-stage
machine in `BulletClass::AI` (descend and flare, 4 s dwell, climb out), with no map motion, so its
shadow sits on the pad and grows (shapes 1-3, pre-scaled silhouettes picked by Height). TS's
DROPDWN1 and DROPUP1 play at touchdown and liftoff. The landing point is the pad drawn on the deck,
(+139, +43) leptons from the 3x2 plot centre; the cargo sets down at the foot of the ramp, on the row
south of the plot (`TF_Bay_Ramp_Foot`), and walks to the bay's rally point (`Rally_Unit`; the bay is
a real factory) or two rows out. The art is drawn on a 3x3 whose north row holds only antennas, so
the plot is the deck's 3x2 and the canvas is padded to centre on it.

- **Group orders** are tokens the pod expands, single file every 9 frames (`TF_Group_Manifest`):
  the Mech Division (`UNIT_TSMDIV`) into 3 Titans + 2 Wolverines, the Mk. I Reserve
  (`UNIT_TS4PAIR`) into two Mammoth Mk. Is, the only way a Mk. I is fielded. **The Mk. II field
  cap** (`TF_MK2_CAP` in `house.cpp`) is heap-counted: the CSII quantity fold aliases mod-unit
  `UQuantity` slots.
- **The cooldown arms at pod launch, per house,** through one list (`TF_Is_Dropship_Delivered`:
  the factory binding, both order gates, the sidebar keep-alive and the locked cameo). Through the
  cooldown every unit it delivers shows its `_LK` cameo (dimmed, red X; `scripts/ts_mk2_cooldown_cameos.py`,
  an AssetName swap), as the Mk. II does at its field cap; both sidebar click handlers ask
  `TF_Delivery_Order_Refused` before speaking, so a refused click says "Cannot comply". When the
  cooldown runs out with a bay standing, the player gets a "Dropship Bay ready" message.
- **`TFDropBayTimer` must be initialised in the HouseClass constructor;** uninitialised it reads as
  a live cooldown and looks like a broken binding.
- **The one-bay cap counts standing bays** (`Has_Building_Active(STRUCT_TSDROP)`), and the sidebar
  never evicts an entry with `Factory != -1`: both are the field manual's
  [production contracts](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/troubleshooting/known-engine-traps.md#production-contracts-that-catch-new-code-out).
  A trunk merge can drop the eviction guard, so after any merge `git log -S` the known one-line guards.
- **Deliberately not a helipad:** outside `Is_Helipad` (a free helicopter on build, a general
  rearm target) and `STRUCTF_HELIPAD` (prerequisites). Its rim takes house colour; the emblem has
  no remap pixels and stays GDI gold.
- **Bay WAVs are MS-ADPCM:** plain PCM crashed ClientG on takeoff (the field manual's
  [TD sounds from the base game](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/using-what-the-player-owns/td-sounds-from-the-base-game.md#samples-of-your-own)).
- Art: the HD rebuild's four frames (TSDSHP, VFX), packed by `ts_pack_hd_buildings.py`. The canvas
  stays 656 so the classic stub (123) and drawn scale never move.

---

## Units

**Voxel lighting:** `vxl_render.py --shade ts` (the default) ports TS's lighting, as
`launcher-render-contracts.md` §11 sets out. If units ever read too bright, the lever is one multiplier on
`TS_VPL_SCALE`.

**Shadows:** EA's throw is a fixed pixel distance, not a fraction of the sprite: `EA_DX = 4`,
`EA_DY = 22` canvas px (at 8 canvas px per classic px), alpha 191, Gaussian blur 3, for every unit
(`scripts/ts_reshadow.py`). The script's docstring cites EA's Mammoths throwing about 4.8 classic px
across and 3.8 down; that doesn't convert to (4, 22), so the constants in the script are authoritative.
Never express it as a fraction:
our TS sprites run to 301 px wide against RA's 228, and a fraction gave the Mk. II a 41 px overhang.
The Hover MLRS keeps its own float.

**Hover MLRS (TSHVR).**
- The rack's frames turn about its pivot, and `Hover_Rack_Seat(hull)` in `udata.cpp` puts the pivot
  on the pad drawn in the hull frame, 12.54 voxels aft. The table is per hull frame drawn
  (`BodyShape`), from the HD art's README; the rack's own facing adds nothing. The fire point uses
  the same seat. `Sonic_Turret_Seat` seats the Disruptor's turret 0.43 cell aft, on its rear deck.
- The rack seats from the hull facing the hull frame is drawn with, never a smoothed copy: the pad
  is in the hull frame, so any other facing slides the rack off it. The rack swings 3 directions a
  tick so sweeps read as rotation.

**Mammoth Mk. II (TSHMEC) railgun.** TS has no railgun art: `[MechRailgun]` drives
`LargeRailgunSys`, a particle system with no `Image=`. Ours draws C&C3's railgun shot
(`cnc3-railgun-beam.md`) from the `IsRailgun` branch in `techno.cpp`. It
damages units within 128 leptons of the line, any building whose cell it crosses, and the aimed
target always: a building's aim cell can be an occupancy hole (the TSPROC dock lane) or walkable
apron, which the sweep never finds. The Disruptor's aimed target rides its last disc. The muzzle flash is TS's `gunfire.shp`
(`ANIM_TS_GUNFIRE`, `Anim=TSGUNFIRE`) under the shot's own.

**Disruptor (TSSONIC).** TS's wave is a screen-space pixel displacement (OpenTS `wave.cpp`), which
the launcher can't do, and TS ships no sonic-wave art.
- **The band is a chain of ownerless discs** 32 leptons apart, `SHAPE_FADING` plus a stage-keyed scale
  throb (12%, period 6, in `dllinterface.cpp`'s draw intercept), 25 stages x 5 ticks: the field manual's
  [worked example](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/how-the-launcher-draws-sprites.md#worked-example-a-beam-the-launcher-cant-draw)
  has why each.
- **The band is the weapon:** per-cell anchor discs (`AnimClass::SonicDamage`) hit every techno in
  their cell nine times within ~1 s of the crest, every second stage (`SONIC_DAMAGE_PERIOD` = 2: at 4
  a tank could drive into its own wave). The firer is exempt (`SonicFirer`), and so are the firing
  house's own Disruptors.
- **Firing behaviour is OpenTS's `WaveClass` tether:** each disc keeps its place on the live
  muzzle-to-target line (`SonicT`, `SonicTether`); a broken tether (firer dead, `TarCom` changed,
  or the target beyond `SONIC_TETHER_RANGE`, 2172 leptons) retracts the band from the tank end and
  stops its damage; `SonicBandEnd` holds the next shot until the band is gone.
- `PrimaryOffset` 0x50 is read only for range (`Fire_Data`, `In_Range`); `Fire_Coord` ignores it for
  the Disruptor. `NoMovingFire=yes`, as TS's `[SONIC]` requires.
  The turret renders came from the opposite camera side, so the packer maps
  `turret[j] = render[(16-j)%32]`.

**Amphibious APC (TSAPC).** TS's APC is the drive locomotor with `SpeedType=Amphibious`: ours is
`SPEED_AMPHIBIOUS` (rules `Amphibious=yes`, its own land column: Clear 80, Rough 40, Road 100,
Water 80, Ore 50, Beach 60, River 80, Rock and Wall 0), sharing `MZONE_HOVER`. On water it draws
TS's water hull (frames 32-63, packed by `scripts/ts_pack_hd_buildings.py`). It skips RA's APC door
frames, which it has no art for.

**Wolverine (TSSMEC).** TS's firing animation is a sprite block (art.ini `FiringFrames=4`, SMECH
104-135); `[AssaultCannon]` has no `Anim=`. The canopy dot is TS's palette ramp tail, tamed with
`ts_shp.py --pal-override`.

**TS infantry and Juggernaut fire points** are generated per facing from the art. Every TS infantry whose
fire frames show a muzzle flash (Light Infantry, Rocket Infantry, Ghost Stalker, Cyborg, Cyborg Commando, Jumpjet)
fires from that flash, standing and prone, the Jumpjet also in flight: `redalert/<unit>_muzzle.h` by
`scripts/ts_infantry_fire_points.py`. The Disc Thrower's throw shows no flash, so it keeps the generic point.
`redalert/tsjugg_muzzle.h` comes off the Juggernaut's packed barrels.

---

## Sign-off ledger

A unit here is done: no open art, geometry or behaviour work.

| Unit | Notes |
|---|---|
| Hover MLRS | HD v2: rack on a pad on its back, seated per hull frame |
| Mammoth Mk. II | HD v3: railgun from the side pods, missiles from the rear pods, alternating sides (`scripts/ts_hmec_muzzle.py`); hull keeps 40% of TS's walk roll; bay-delivered, capped |
| Titan | fixed 6 px shadow throw, not a width fraction |
| Wolverine | cameo, TS firing animation, TSGUN4, canopy dot |
| TS MCV | 32° render; `Speed=5` to match the TD MCV family |
| Amphibious APC | unload fix, water hull, `SPEED_AMPHIBIOUS` |
| TS Harvester | docks at the TS, TD and RA refineries; war factory door seat |

## Dead ends — do not re-chase

- **The TS attach-dock** (harvester limbo'd and baked into the refinery's frames): a baked duplicate
  is a permanent sync surface. Deleted.
- `BACKUP_INTO_REFINERY` at any facing but SW snaps (the field manual's
  [Exits and rails](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/units/exits-and-rails.md)). Detour approach cells oscillate (the RADIO_DOCKING loop re-orders the truck
  to its MOVE_HERE cell every tick). Any post-turn coordinate seat, a single nudge or a 1 px/tick
  creep, reads as a slide; trucks park at cell centre.
- **Sort-based hiding at TSPROC:** even a half hide reads as full, because the bay mouth's dark art
  covers the whole truck. The truck backs up to the entrance and stays fully visible.
- **Apron rectangle-clip to the plot:** slices the stripes.
- **Selection box probes:** the export fields in the field manual's
  [Building selection boxes](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/building-selection-boxes.md#what-the-dll-exports) table, and dims
  anchoring, were all ignored or wrong; art-sized dims make the brackets float. Fix the plot instead.
  A 4x5 refinery height trick was built, played and reverted.
- **Hover MLRS rack shapes rejected:** a hull-locked draw, an instant snap, a rack-keyed seat, a raw
  two-part seat. At the 32° camera: canvas-centred pods (they flew), content-centred pods (they
  towered: cos32 draws heights 1.44x cos54), a squashed rack, and a 54-pods-on-32-hull hybrid.
- **Disruptor ripple:** every mechanism and launcher lever tried on the discs is in the field manual's
  [worked example](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/how-the-launcher-draws-sprites.md#worked-example-a-beam-the-launcher-cant-draw);
  TS's lit patch is 2-4% of the band. Whether `SHAPE_GHOST` (`IsTranslucent`) darkens the discs is unsettled: check
  it in game before either this doc or the code claims it.
- **A tower with N/E/S/W connectors:** voxel splats, two procedural Blender towers, an image-model
  redraw and a third-party STL were all rejected; the tower is TS's own sprite. Running TRELLIS
  locally needs 24 GB of VRAM (the dev machine has 12).

## Engine facts, traps, lessons

**Engine:** the fuse cap, the production contracts (`Can_Build` never asked on order, `Get_Quantity`, the eviction
guard, a builder freed after a skipped `MISSION_CONSTRUCTION`, the free harvester's `Raw_Cost` test), heap order,
save versions, the NULL `shape_file_name`, `Find_Exit_Cell` and `Tracked=` are game-level and on the field manual
([Known engine traps](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/troubleshooting/known-engine-traps.md#production-contracts-that-catch-new-code-out),
[Adding a unit](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/units/adding-a-unit.md#2-registration-keep-heap-order-and-enum-order-the-same),
[Save versions](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/engine/save-versions.md#every-class-size-is-the-version),
[Exits and rails](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/units/exits-and-rails.md),
[Jumpjets, deployers, mines and bouncing discs](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/jumpjets-deployers-and-more.md#a-bouncing-disc)). TF's side:
- **A unit set down on building-occupied cells can't be rescued:** it renders under the building and
  can't path off. Set cargo down outside the occupy list.
- **Caps and cooldowns refuse in `Begin_Production`.** A pause expressed in `Can_Build` makes the cameo
  vanish instead of greying, and a bay rebuilt during a pause re-offered its cargo through it, so
  cameos never came back. Order refusal lives in `TF_Delivery_Order_Refused` (`Begin_Production` and
  both click handlers), and the sidebar fill paints the locked dress.
- **The locked cameo is an AssetName swap,** since `Busy` draws nothing (the field manual's
  [Sidebar cameos](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/sidebar-cameos.md#cameos-that-change-at-runtime)). A fake `Constructing` +
  `Progress` reads as a build and miscounts queue clicks.
- **The plug install bypasses `MISSION_CONSTRUCTION`,** so `tf_plug_swap` (`building.cpp`) frees the
  builder and runs `Grand_Opening` itself; without it every later placement built then cancelled.
- **Every literal `STRUCT_X || Y` role chain must include new TS types;** a missed chain shows as a
  behaviour bug, not a crash.
- **Append new types at the marked `Init_Heap` tail** (heap order is enum order).
- **A hit keyed to an anim's start stage never fires** (the field manual's
  [first-stage trap](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/troubleshooting/known-engine-traps.md#an-animations-first-stage-runs-none-of-its-stage-work)).
- **The rich start lever is `tf_cheap.flag`** (1,000,000 credits at skirmish start), not a $1 price,
  which loses the free harvester.
- **Grep a new vehicle's rules for `Tracked=`** before its first drive.
- **A helipad-built aircraft exits by the stock path:** `sidebarglyphx.cpp` queues `EventClass::PLACE`,
  `HouseClass::Place_Object` runs the live `#else` of `FIXIT_HELI_LANDING` (the field manual's
  [A fix in an `#ifdef` that never compiles](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/troubleshooting/known-engine-traps.md#a-fix-in-an-ifdef-that-never-compiles)),
  and that builder's `Exit_Object` `RTTI_AIRCRAFT` branch places it.

**TS art conventions:**
- **Every TS anim SHP packs healthy frames then damaged frames** in its usable window; full-cycle
  exceptions exist (GTCNST_B's rotating light, NTREFN_B's plume), so check each.
- **Base frames:** 0 healthy, 1 damaged, 2 a more wrecked look, 3-5 the shadows of 0-2. OpenTS's
  `BuildingClass::Shape_Number` adds 1 at or below `ConditionYellow` and never picks frame 2. Frame 1 is the damaged look
  and never a free variant, and the second half of an SHP is shadows (the field manual's
  [Porting art from other C&C games](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun); OpenTS's
  `TechnoClass::Techno_Draw_Object` via `BuildingClass::Draw_It`, and `AnimClass::Draw_It` for the
  burning-infantry anim). The packer cuts the shadows. Donor `Init_Anim` counts apply only when the
  building has no MAKE stub of its own.
- **The packers' working model: the launcher maps the HD canvas onto the classic stub box centred
  on the BSIZE box centre,** stub height beyond the box splitting into equal halos above and below,
  which is how apron and overhang rows are placed. The stub setting the drawn size is proven
  (`ts-asset-import-spike.md`), and pads sliced through the same geometry meet their buildings in
  game to within a pixel. Untested: whether stub and canvas geometry explain the selection boxes
  that sit a tile off (`launcher-render-contracts.md` §7).
- **More detail at the same size:** `scripts/ts_import_hires_frames.py` swaps redrawn frames into a
  packed zip at an integer multiple of the canvas, framed the same, so the stub stays as it is.
- **Canvas and classic stub move together:** `ts_pack_tree.py` writes `scripts/ts_stub_dims.json`
  and `build_tfassets.sh` refuses a stub that disagrees. A partial pack run truncates that file to
  the packed subset; a full run drops the entries other packers own (towers, walls, the Hunter
  Seeker), reorders `RA_STRUCTURES.XML` and rewrites every ZIP's timestamps. Restore from HEAD
  unless a frame count changed, and compare ZIP member bytes, not file hashes.
- **Every overlay has its own stub in TFASSETS.MIX** (the field manual's
  [HD tilesets and ZIPs](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/hd-tilesets-and-zips.md#size-comes-from-the-classic-shape)).
- **Voxel renders start east and run counter-clockwise;** RA frame 0 is north, so the vehicle
  packers rotate by 8. Aircraft renders already start north (no rotation).
- Verify packed art by the meta crop, not the TGA bbox (packed TGAs are content-cropped), and leave
  real canvas headroom.
- **Hand-made cameos in `resources/custom-cameos/` win:** both packers prefer them, and
  `scripts/apply_custom_cameos.py` re-asserts every override; run it after any SRGB-touching packer
  and before `ts_mk2_cooldown_cameos.py`.
- **TS's blank cameo scene** (rock wall, dark band, dirt floor) is rebuilt from 21 TS cameos by
  `scripts/ts_cameo_background.py`: TS ships no empty one. New cameos are composed on it.
- **Anything inserted after the last ObjectTypeClass in `RABUILDABLES.XML` lands inside the
  locked-cameo generator's block,** and its next run eats it; insert before the BEGIN marker.
- **Two Blender traps:** a world made through the API has a near-black default colour, so
  everything the sun misses renders black; bevelling a box with non-uniform object scale makes
  degenerate geometry that also renders black.

**Pipeline:**
- `scripts/ts_rebuild_art.sh` regenerates `$TS_ART_DIR` from the Steam TS install. The chain is
  TIBSUN.MIX → `tools/ts_extract.py` → `ts_shp.py`.
- Diagnostics land in `MOD_DEBUG_TSUNITS.txt`, sometimes under
  `pfx/drive_c/users/steamuser/` instead of `Documents/CnCRemastered/`; check both.
- The gitignored UI atlas differs per checkout; main's is canonical (`ui-atlas-modding.md`).

**Method:**
- **Measure which art owns the pixels before changing a render flag:** the occluder was the bay
  door, not the apron, and four rounds were lost.
- **Occlusion-biased measurement:** measuring a docked composite by visible stripe centroid doubles
  the apparent depth; measure against unoccluded landmarks.
- **Ship a positive control with any negative result.**
- **Re-measure the source on a rejected round, and restore the art to the pre-pass checkpoint**
  before re-applying, or the rejected round's fringe is baked into the next.
- **The placement rule:** art matches the build grid; grow the grid to fit big art; a full-width RA
  slab spans the building; no baked pads.

**TS infantry, Firestorm units and aircraft:**
- **Aircraft art** (`scripts/ts_pack_aircraft.py`): the Orca Fighter, Orca Bomber and Carryall pack
  as 32 facings with no baked shadow (the engine draws the air shadow), plus cameos, XML and ModText.
- **The selection box, the health bar and the checks that assume only aircraft fly** are in the field
  manual's [Jumpjets, deployers, mines and bouncing discs](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/jumpjets-deployers-and-more.md#jumpjet-infantry).
  The export Type and Altitude do nothing for the box. An airborne jumpjet draws its body before its
  shadow and lifts `CenterCoordY` by Height. TF exempts jumpjets in each check: `MissionClass::AI`,
  target maintenance (and the attack-move check), the move click's pull into the zone
  (`Nearby_Location`), and the SAM state machines (the airborne test at `building.cpp:191`).
- **The Disc Thrower's disc (`TS_Disc_Launch`, `TS_Disc_AI` in `bullet.cpp`)** follows the manual's
  [bouncing disc](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/jumpjets-deployers-and-more.md#a-bouncing-disc). The hand height is
  `VerticalOffset`. Launch speed is sqrt(range × gravity × 1.2), capped at half the distance; a flat
  answer pointing down is caught by solving again one lepton further out. A collision near the target
  is moved onto the target, as TS does.
- **TS infantry facings port with no reorder** (the field manual's [Porting art](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun); TF's
  `HumanShape` is in `infantry.cpp`).
- **The jumpjet flight model (`Jumpjet_AI`)** follows TS. It eases to half speed inside two cells of
  its destination and 3/10 inside one; with no target its flight level drops to 3/4 over the last
  cell. It bobs on a sine of `JUMPJET_WOBBLE` over `JUMPJET_WOBBLE_TICKS`, reset outside hover and
  cruise. Speed follows TS's step: it gains the acceleration, sheds 1.5x, and loses a tenth below half
  and below a quarter of flight level outside the destination cell. It flies along its turning
  facing except while firing or drifting onto its landing spot, and reserves the closest free
  landing spot in its cell, else in the nearest cell a soldier can stand in.
- **`Good_Fire_Location` finds nothing for a weapon of 2 cells or less** (the Orca Bomber's 1.5-cell
  bomb; the field manual's [Air delivery and fleets](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/air-delivery-and-fleets.md#traps)).
  TF returns the target's own cell for any weapon under 3 cells, so short weapons fire from above the
  target.
- **Ballistic shots use the true distance,** not `::Distance()` (the Juggernaut's arc landed long).
- **TS rests barrels level** (pitch 64, the field manual's [Porting art](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun)) and raises them
  only while aiming.
- **The landing-zone rewrite clears the Carryall's NavCom,** so the vehicle it was sent for is
  remembered separately.
- **The Carryall's set-down (`TF_Carryall_Exchange`)** places the load at the carrier's exact
  coordinate with the carrier lifted off the map, as the field manual's
  [Air delivery and fleets](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/air-delivery-and-fleets.md#traps) says.
- **TSPILE has its own exit pixel and list (`ExitTsPile`):** the RA tent's spawned infantry a cell below
  the door (the field manual's [Exits and rails](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/units/exits-and-rails.md)).
- **Decode TS cameos with `--no-remap`:** the house-colour remap turns palette 16-31 green.
- **`ts_mk2_cooldown_cameos.py` rewrites its whole block** and wipes any hand-written entry inside
  it; keep hand entries outside.
- **The Firestorm expansion's units are in `expand01.mix`,** laid out as the field manual's
  [Porting art](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun) says: here the build-up `MWARMK`
  at the top level, the Mobile EMP's cameo `MEMPICON` in `ECACHE01.MIX`, the Mobile War Factory's in
  `E01SC01.MIX`, AUDs in `SOUNDS01.MIX`
  (`scripts/ts_rebuild_art.sh`). The Firestorm Defense isn't: `GTFSDF`/`GTFIRE` are in
  `TIBSUN.MIX`'s `TEMPERAT.MIX`, `FSIDLE` and the `FSPICON`/`FSDICON` cameos in `CONQUER.MIX`,
  `FIRSTRM1` in `SOUNDS.MIX`.
- **Railgun colours are TS's own** (the field manual's [Porting art](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun)), each drawn as one
  thin line in palette index 0x9F and 0x0A, under C&C3's railgun shot in the same colour
  (`cnc3-railgun-beam.md`). The Disruptor draws no `Lines[]` beam: the launcher's
  endpoint bursts made it read as a laser with stars on it.

---

## The Stealth Recipe — the per-building port

TS-authentic art with build-up animations, damaged states and TS sidebar icons, sized to match the
TD counterpart. Baseline: the Nod Stealth Generator. Per building:

1. **Extract** (temperate `T` names): base `GT<X>.SHP`, active anims `GT<X>_A/_B/_C.SHP` (art.ini
   `ActiveAnim*=`; damaged variants are usually the second half of the same SHP, or empty, as
   GAFIRE's, in which case the damaged run is the damaged base with the anims stopped). `Rate=` as
   the field manual's [Porting art](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun) says
   (OpenTS `animtype.cpp`). Buildup `GT<X>MK.SHP` (ISOTEMP.MIX); cameo per art.ini `Cameo=`
   (SIDEC01.MIX, CAMEO.PAL). Bases and anims decode with UNITTEM.PAL.
2. **Compose:** N healthy frames = healthy base + anim frame i (shorter anims loop), then N damaged
   frames = damaged base + the anim's damaged half. Ship real buildup frames only, resampled to the
   donor's construction-anim count.
3. **One affine for every frame** of a building (base, anims, MK), content-anchored: scale so the
   healthy composite matches the TD counterpart's proportions, centred. Canvas = classic donor dims
   x 5.33 (the manual's [size rule](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/hd-tilesets-and-zips.md#size-comes-from-the-classic-shape)).
   Never full-canvas scale.
4. **Donor** (`_td_bdonors` in `bdata.cpp`, matching footprint and construction-anim count):
   TSPOWR → RA POWER, TSFACT → TDFACT, TSPILE → TDPYLE, TSPROC → TDPROC, TSWEAP → TDWEAP,
   TSRADR → TDHQ, TSHPAD → TDHPAD, TSTECH → TDEYE, TSDEPT → TDFIX, TSSILO → TDSILO; towers →
   TDGTWR / TDSAM / TDATWR-class 1x1s.
5. **Engine:** an IniName no other tileset uses (grep `RA_*.XML` and TFASSETS: `TSFIRE` was already
   the fire-stream particle's), the enum appended inside the TS block (move
   `STRUCT_TS_TREE_LAST`), the heap `new` at the marked `Init_Heap` tail, the `_td_bdonors` entry,
   the `TF_Building_Scan_Bit` shadow, role tests, and an `_anims[]` entry
   `{STRUCT_TSX, BSTATE_IDLE, 0, N, 3}` (damaged run = shapes N..2N-1).
6. **Data:** a rules.ini section (TS stats, tree prereqs), a `RABUILDABLES.XML` entry before the
   BEGIN marker, ModText rows, and a BuildIcon TGA from the TS cameo (NEAREST 8x, then LANCZOS to
   341x256), unless a hand-made cameo exists in `resources/custom-cameos/`.

---

## Open queue

1. **`ts_pack_tree.py`'s blank-apron warning is stale:** aprons draw from building geometry, so a
   blank tile no longer stamps over a neighbour's bib; it is only a wasted entry.
2. **NTREFN_C** (Nod's refinery anim, a 144-canvas anim on a 192x168 building, needs offset
   compositing) is unported; it comes with TS Nod.
3. Component tower animations and weapon geometry (`todo.md`).
