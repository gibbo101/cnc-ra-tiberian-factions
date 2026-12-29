# To do

**Status:** Tracker. Open work and the backlog.

Bugs and limitations live in `known-issues.md`. Finished work is deleted from here once its lessons are in a
topic doc; the full old file is `git show b6d3b52c:docs/todo.md`.

---

## Next version: first jobs

Order: the Theatres rebuild, AI pass, campaigns.

- **TS and RA2 Theatres: rebuild RA style** (`theatres-ra-style.md`), mockup first.
- **Pack updates in ADD-ONS:** keep the hard minimum per pack (`PACK_NEEDS_*`, 1.0) and add the current
  version (TS-HD 1.3). An older installed pack shows its version and UPDATE AVAILABLE, and ADD-ONS asks Steam to
  download it at high priority; if it is still old once that finishes, unsubscribe and resubscribe it. Steam can
  sit on an update for hours.
- **The map editor on TD theatres,** after maps past 128x128. `cnc-map-editor` knows RA's three theatres only: it needs
  `Desert`, `TDTemperate` and `Winter` with TD's tilesets, and the desert terrain types (`T04`,
  `T09`, `T18`, `ROCK1` to `ROCK7`) in `mapeditor.json` (`td-base-art.md`).
- **Tech Center wedge shadow** (the `ts-to-ra-hd-art` canvas rule): whether it may be cut so the canvas fits
  the box. Every other TS HD building is on whole cells; Helipad, Silo, Firestorm Generator and section, Limpet
  Mine, Tick Tank and the big six are larger than their boxes, which keep today's placement grids.
- **Check `asset-packs/` for unused files** (its own instance checks it); the rest of the checkout is clean.
- **Shrink the package.** Players with 4 to 6 GB cards lag (`known-issues.md`: about 4.7 GB of video memory at the menu
  in TF against 2.3 GB in vanilla); compressed sprites (`sprite-memory.md`, shipped) took about 2 GB off. Other leads: `TSWEAP2.ZIP` (2.5 MB), the war factory overlay
  the game never draws, once the map editor's factory overlay (`editor_manifest.py`) reads the current layers.
  Movies (67 MB), lobby thumbnails (51 MB) and CONFIG.MEG (43 MB) are EA's sizes. Restage clean
  (`stage_asset_packs.py --full`) before measuring.
- **Check in play: a spy in TD and TS buildings.** In an enemy TD or TS power plant, refinery or silo, the
  spy's owner sees that enemy's power or money (any building that makes power or stores Tiberium counts).
  Decision: whether Nod's Airstrip or the TS Helipad give a bonus as RA's Airfield (parabombs) and Sub Pen do.
- **Save compatibility, before campaigns ship.** Autosave at every campaign mission start, so a layout-changing
  update costs at most the mission in progress (Load Game already greys out a save that needs the TS-HD-Assets pack
  while it is off, `pack-panel.md`). A reorder of equal length still passes the save version. Campaigns wait for a
  stable roster.
- **Map editor loads the TS-HD-Assets pack with Tiberian Factions,** after maps past 128x128. The pack carries
  the TS art TF's XML points at, so the editor must load it whenever TF is active (from the Mods folder or the
  Workshop cache) and look up art across every active mod. `cnc-map-editor` already merges several mods' manifests.
- **The Orca Bomber's five-bomb pass** (`known-issues.md`): find why a pass drops two or three
  bombs, and make each pass lay all five across the target, with a play test of a full sortie.
- **Light orange selection box on a limpeted unit.** TS draws a limpeted object's bracket from
  another frame set (OpenTS techno.cpp:1455). The launcher's box is `CNC_SELECT_BOX.TGA` (white,
  atlas 3027,4088 128x128), tinted as it is drawn, and no data lever reaches the tint. Route: find
  the tint in ClientG and patch it at the launcher's startup load, keyed on a field the DLL sets
  for limpeted objects (`launcher-vs-dll-ownership.md`, "Launcher-resident patches").

## Needs a LAN game with a second human

- **Online: the deploy key failed** for host and joiner (H?):
  beta builds log the key patch and the host's commands to `tf_deploy_key.log`; read both players' after a game.
- **Firestorm against an enemy:** shots fired across a live wall die at it in sparks, machine guns included; enemy
  units can't path across, aircraft over it die; eaten shots don't shorten the field, damage on a section does.
- **Joiners' credit tick** (`known-issues.md`).

## Loose ends on shipped features

- **Craters from cannon fire.** TD's tank guns explode as `VEH-HIT3`, which forms no crater, so
  only rockets, missiles and artillery leave them (MLRS craters on a TD slot, `td-base-art.md`).
  Decide whether TD cannons crater, and check every TS weapon's impact animation the same way.
- **TS Service Depot seat:** the drive-on to the pad's centre catches only some approaches. When
  the HD depot's pad ring is centred on the middle cell, `TS_DEPOT_SEAT_X_LEP`/`Y_LEP` go to
  0 and the drive-on rail comes out (`firestorm-design.md`).
- **The placing ring over cells a building can't take** (water, off the map, outside build range): check in play that
  the ghost's ring still follows it there (`range-rings.md`), and draw it there if not.
- **Wall line-fill placement preview:** the launcher reports the ghost's cell while its player places
  (`TF_RING_CURSOR_MARK`, `range-rings.md`), which a wall's line fill could use.
- **Jumpjet checks never made:** ground-only weapons refuse it; it bursts (S_BANG34) when shot down; its shadow.
- **Drop-pod targeting:** the AI aims its pods at the enemy's most valuable building
  (`Special_Weapon_AI`), which lands infantry on the strongest point of a base.
- **Component tower:** animations and weapon geometry for the Vulcan, RPG and SAM plugs. Confirm
  what is still wanted now the HD tower is in.
- **Skirmish music after a menu load with a fixed lobby pick:** the last lobby pick's list plays, not the save's
  faction's. A Random pick already takes the save's house from the @@TFL message (`skirmish-music.md`); decide
  whether a fixed pick should too.
- **Code tidy:** the rest of the dead-code pass, the comments left inside the
  ts-buildings-hd branch's ranges, and phase 2: `code-tidy.md`. Also `defines.h:579` rounds
  `MAP_REGION_HEIGHT` with `REGION_WIDTH` (harmless while both are equal).

## Investigate before touching

- **Zoomed-out art looks rough (after the next release):** compare one spot at full zoom-out on 5.7.2 and on a
  compressed-pack build (one mip, `sprite-memory.md`); rough only with the pack calls for mips in `TFBC7.PAK`.
- **The Nod SAM's missile flies at all:** `[TDNike]` `Speed=100` reads as light speed
  (`_Scale_To_256`), and `Unlimbo_TD` makes a visible light-speed missile immobile, yet play
  shows it flying and hitting. Look before changing any TD-port bullet speed.
- **The TD-port bullet path never damaged aircraft with `TSAAHeatSeeker`;** the cause was not
  found. Any other TD-port AA bullet (`BULLET_TDPATRIOT`) may share it.
- **The committed cameo-variant block is behind `cameo_variants_build.py`:** a re-run adds
  `RA_TSDPSA_0`, `RA_SG_TSFIRE_0` and `RA_SG_TSEMP_0`, reorders the block, and also emits doubled
  keys (`RA_C3MK3_0_0`, `RA_TSFGEN_0_0`) for pack entries that are already variants. Fix the
  generator's input before the next full re-run; new types are added by hand for now.

## UI polish

- **Full UI pass: a layout grid for every TF screen.** Text sits in hand-set rects, so a long line runs into its
  neighbour: a Settings description (`TF_ST_Desc`, x 708, 350 wide) runs under the buttons at x 905. Lay each screen
  out as a web page: columns and field areas set once, each text field sized to its column, text wrapped or fitted.
  Every `bui_*_build.py` screen, the CAMPAIGNS page and the HUD row; check each page, row and tab on Deck and desktop.
- **User Maps tiles:** the Workshop browser (TD's `UI_WORKSHOPMAP_BROWSE`) shows each tile under a light green title
  bar with white text. Darken the bar and give the title a green style, as in the lobbies (`lobby_art.py`,
  `fontlib_build.py`, `bui_lobby_build.py`; tile file `UI_WORKSHOPMAP_LISTBOX_ENTRY.BUI`).
- **Ultrawide screens:** black bars sit between the battlefield and the sidebar. Find what caps the tactical view's width
  (the launcher's layout or the DLL's view size) before changing anything; check 21:9 and 32:9.
- **Loading screen tip:** the gameplay tip along the bottom of the skirmish loading screen is still RA red. The BUI
  is not the lever: `Hint_Text` already carries TD's green tint and matches TD's widget byte for byte, and the tip
  string has no markup, so ClientG colours it at runtime (the loading screens set the tip through `0xf1d120`).
- **Nice to have: the power button's click sound** is the build tabs', not Repair's: `Hud_Power_Click` plays Repair's
  (group 2, 0x12 / 0x13) and Repair's widget flags changed nothing. Route: log every sound ClientG looks up (a snapshot
  hook at 0x60A600) over one power click to find the extra one; suspects are the aim path and a stock button click.
- **CAMPAIGNS page** (`campaigns-page.md`): Continue and Start over in the bottom bar; Start
  greyed on an empty tab; a New Game button with its own campaign-select screen; a ClientG
  category of TS Nod's own (its tab borrows category 10).
- **Spike: the intro freeze on the Deck.** About 4 s into any startup movie the launcher hashes every local custom map
  on its main thread (`[PGUGC::UGC::Recalculate_Values] SHA256`, about 17 ms a map, 0.8 s on the Deck), after its
  Workshop database reply. No data setting moves it. Route: a launcher-resident patch that holds the reply, or the
  hashing, until the movie dialog closes. Test the Workshop map browser, custom-map lists and a LAN game afterwards.
- **Spike: smoke beside the intro from its first frame.** On screens that aren't 16:9 the bands beside the intro stay
  black until the main menu is revealed behind it (about 10 s), then switch to the menu's smoke. Every Bink movie
  plays on `UI_FULL_SCREEN_MOVIE_BINK_DIALOG.BUI`, whose `Background_Quad` is a plain black tint, and campaign movies
  keep black bars, so no data edit can do it. Route: an intro-only in-process patch that gives that background the
  menu's smoke and restores it before any other movie.
- **Crest label colour on the TD plate** (only if asked): the launcher's "GDI"/"Nod" text under
  the radar crest reads dark on grey. Probe: find the cached text-style record ClientG draws it
  from (the `radar-crest-ram-spike.md` method).

## Tiberian Sun

- **The TS roster balance pass, after 6.1.** Every TS unit ships TS's exact stats at TS's bigger scale:
  the Mk. II railgun and Hover MLRS reach 8 cells, the Disruptor and Titan 6, against an RA heavy tank at 4.75 and a TD
  medium at about 4. Range first, then damage, ROF, HP, cost, speed and the Devil's Tongue stream. Known deviation:
  the Mk. II AA tusks carry RA MammothTusk stats (7.5 range) instead of TS's 6.
- **Yard logos:** the TS yard's in the `ts-yard-logos` hand-off; TD and RA yards and MCVs (sprites only) next.
- **TS Nod: the Cyborg and Cyborg Commando walks and crawls** want more work: the Cyborg scurries on short quick
  steps, the Commando walks upright where TS's crouches, and the legless crawls need polish. Fixes go to the art chat.
- **TS Nod review leftover:** the Reaper's tube flip.
- **TS Pavement (GAPAVE).** It turns cells into pavement: it keeps Tiberium off build space and blocks subterranean
  units. Costs: placement logic like the wall divert (the building becomes ground) and square-grid ground art, since
  TS's is isometric (as the HD Firestorm sections are, `scripts/ts_pack_hd_buildings.py`).
- **TS Barracks infantry appear left of the door:** they snap to the nearest of their cell's five spots
  (`Closest_Free_Spot`), and the exit point `XYP_COORD(32, 26)` in `ClassTsPile` still lands them off the
  door's centre line in play. Measure where one appears against the doorway before moving the point.
- **The Upgrade Center's plugs turning in their sockets:** the Ion Cannon Uplink's dish and the Seeker
  Control's camera have idle frames, but the TSPLUG loops bake each plug at frame 0, and the plug frames'
  128 px boxes clip the uplink's dish. Needs the art chat's idle frames on the Upgrade Center's own canvas
  at each socket, uncropped; the packer then plays them in the combinations' loops.
- **TS buildings' snow art:** TS ships per-theatre variants (GT/NT temperate, GA/NA arctic). We pack only temperate.
  Needs the theatre-specific-art flag, a second HD set per building and the arctic decode (UNITSNO.PAL). Cosmetic.
- **Decision: how RA and TD factions detect diggers.** Only the TS Sensor Array senses them; a
  Nod digger under an Allied or GDI base is invisible. The leaning is "they can't".

## Features and ideas

- **Try a co-op map alone (nice to have, after the co-op release):** a Settings switch, off by default, that lets one
  person start a co-op mission with seats empty, so a map's author can test it. The lobby's Start rule is TF's
  (`tf_launcher.cpp`). Check first what an empty seat's units do, and that its absence never ends the mission.
- **Repair a wall by placing over it:** placing the same wall on a damaged piece replaces it and pays back the old piece's sell
  value. Falcon's Nuclear Warfare has it (`CELL.CPP:485`, `BUILDING.CPP:1870`, credited to Nyerguds). Needs a switch.
- **See an ally's factory and money:** selecting an ally's building shows what it is making and the owner's credits, as if
  spied on; vanilla already shows an ally's power. Set it only in what `dllinterface.cpp` sends (`SpiedByFlags`,
  `SpiedMoneyFlags`), never in `SpiedBy`: that field also gives the spy's radar view and sonar pulse. ClientG shows credits on
  `PROC` and `SILO` and power on `POWR` and `APWR` only, so other factions' buildings need checking. Needs a switch.
- **TD Gunboat, HD:** a community TD Gunboat for RA (16-facing hull `PT.shp`, turret `mgun.shp`, built in
  Blender) is the base for an HD rebuild by an art chat; the zip is in the Desktop's `td-gunboat` folder. Credit
  its author, named in the zip's `Read_Me.txt`, in the release's credits.
- **Online, after 6.1: the best host hosts.** Only the host runs the game, so its connection sets every joiner's lag: in a
  three-way test one host lagged nobody, another lagged both joiners. Measure each seat and make the best one host at launch.
- **Online, after 6.1: joiners' clicks** reach the host as screen positions, resolved when they arrive, so a click on a moving
  unit can land on empty ground (`CNC_Handle_Input`). Spike: resolve a joiner's click against recent unit positions.
- **Online: a Deck joiner falls behind at max speed** once its ClientG main thread nears 95% (ping fine; normal speed keeps
  up). The launcher owns game speed, not the DLL: look for a CONFIG.MEG lobby speed lever, then cap online speed or tip.
- **Players online on the TF Online page** (`tf-online.md`): a count of players with the page open or in a game,
  no names. Steam's own player count covers all of Remastered, not TF, so it needs our own count, for example a
  hidden lobby each player on the page joins, summed with the members of the listed games. Probe it first.
- **Game rules editor** (`game-rules.md`): every faction's unit values and a short list of match
  rules (a Settings page tab), DEFAULT / CUSTOM and reset always shown. First: a
  hand-written `tf_rules.ini` changing one value in a skirmish, then the slider probe.
- **Player settings** (`player-settings.md`): the controls switches and the remaining units switches.
- **RA and TD campaign maps in the skirmish list.** After TD's multiplayer maps (`td-base-art.md`, build plan step 4),
  read from the players' own files: keep terrain, resources, trees, smudges and civilian buildings as neutral; strip
  triggers, teams, scripted units and the mission's bases; the player starts where the mission put them and the AI
  where the enemy base stood (single player, so no fairness pass). Each needs a rendered thumbnail; leave out maps
  that can't play, such as interior missions without ore. Listed as "Campaign: <mission name>".
- **TS chrono arrival at skirmish start.** A TS player's opening units are held back while a chrono vortex opens on
  their start, then come through one by one and fan out. The vortex is launcher-drawn and the DLL can place it
  (`launcher-render-contracts.md` 10: `VortexActive/X/Y` in `Get_Dynamic_Map_State`, about 350 px, one per map, so
  stagger two TS players). Send it only to players who see the start cell (`Get_Dynamic_Map_State` gets `player_id`).
  Voice: "Establishing battlefield control. Stand by." is `00-I200` in both EVA (SPEECH01) and CABAL (SPEECH02); EVA
  never recorded "established", CABAL has "Battle control established" as `01-N008`. Text as TS does it:
  `****ESTABLISHING BATTLEFIELD CONTROL****.........Standby!`, then `****BATTLEFIELD CONTROL ESTABLISHED****`. Keep it
  to about 5 s; AI TS players arrive the same way. Fallback look: the RA2 Chronosphere warp per unit.
- **Resource spill on destruction:** silos and refineries (TS and TD) spill Tiberium when
  destroyed, RA's spill Ore. Settle how much, where, and whether harvesters get TS's cargo
  scatter.
- **Hybrid maps: Tiberium eats Ore where fields meet.** Today neither converts the other (`CellClass::Spread_Tiberium`
  keeps them apart). To decide first: the rate (only full-density Tiberium, on the spread tick), whether gems are
  eaten, and whether a converted cell starts thin or keeps the Ore's value.
- **Superweapon power pass:** after the TS Ion Cannon (600 centre + 300 x 8 ring), the other superweapons should be
  more powerful too, each with its own identity. RA nuke, TD nuke, Chronosphere, Iron Curtain, paradrops, recon.
- **Era-scoped build times:** RA rules for RA buildings, TD for TD, TS for TS, like the era door
  rule. Read the TD and TS sources first (TS = a per-1000-credits rate plus a multi-factory bonus).
- **TS waypoint mode:** a hotkey mode for now. A HUD button bound as the power button's is (`power-button.md`)
  reaches the DLL with a cell, so it could switch the mode.
- **Crates that give another faction's construction yard,** so a wiped player can come back as a different faction.
  The faction MCVs exist now (AMCV, SMCV, TDGMCV, TDNMCV, TSMCV); the crate hands one out. `CrateType` (defines.h) is a plain enum.
- **Harvester cargo:** Tiberium banks as Gold (`unit.cpp`, the `OVERLAY_TIB01` case), so a
  harvester's load can't be told apart. A per-harvester Tiberium counter (one member, Save/Load,
  two reset sites) would allow cargo-coloured dock smoke: green for Tiberium, grey for Ore, maybe
  blue for gems. New HD anim names ship as loose VFX ZIPs registered in `RA_VFX.XML`.
- **Small behaviours in Falcon's Nuclear Warfare** (Workshop 3146807258), each needing a switch: sell a helicopter on its
  pad (`BUILDING.CPP:4971`); buildings obey Stop (`EVENT.CPP:850`); extra aircraft take a free pad or the nearest edge
  (`OBJECT.CPP:2441`); a human's idle harvester restarts (`UNIT.CPP:3861`); force-fire with defences (`BUILDING.CPP:4187`).
- **Observer mode:** a skirmish seat that only watches the AIs fight, map revealed; AI stress runs (`megamaps.md`).
- **Chimney smoke** on power plants and refineries: `ANIM_SMOKE_M` spawned from `BuildingClass::AI` at a per-type
  stack offset, off while building, selling or unpowered, deterministic.

## AI milestone (plan: `ai-upgrade-plan.md`)

- **Early pressure and wave size:** stock RA's AI pushes sooner than ours, and once its economy runs ours streams
  units in rather than attacking in big waves. Time the first attack and measure wave sizes against stock RA on
  the same map and difficulty, then retune W3 pacing and W4 staging.
- **Naval invasions don't land.** In the kept AI logs no crossing put its troops ashore. `ai-upgrade-plan.md` ("Why
  invasions don't land") has the five causes and the order to fix them, first: boats unload where they stand
  instead of at the beach. FERRY-DEPLOY and the FERRY-MCV forward base were never seen.
- **Ships that meet head-on** have nothing to free them. Falcon's Nuclear Warfare does it with new saved fields
  (`VESSEL.CPP:117`, `:342`, `:1093`, `FOOT.CPP:373`), so a copy would change saves.
- **AI transport helicopters** carrying troops to attack, once ferries land (the same mod, `HOUSE.CPP:10938`).
- **Ferry waits for sea control:** launch only when the house's armed hulls match the strongest
  enemy fleet seen on that water (or none seen and a patrol has crossed).
- **Tech ordering:** no house had a tech centre, advanced comm or temple after 12 sim-minutes of
  four-refinery income (W3, "tech when affordable").
- **One Hard 1v1 against a human** (Keep off the Grass, GDI vs Nod, `tf_dev_reveal.flag` only)
  reading ECO-HOLD / WAVE-STAGE / WAVE-RELEASE; both have fired only in AI-only Docklands games.
- **Medium AI on a connected map** must log zero FERRY lines.
- **Naval:** a funding floor (a house fire-sold its yard while fielding a fleet); stop land attack teams at
  land-unreachable enemies; a transient `SYRD/APWR no-location` PLACE-FAIL about once a match, always self-recovered.
- **Air doctrine against siege hulls** (CA/TDCA/MSUB/TDMSUB): a weighted aircraft target bias once
  intel has seen one. **Gap-generator fairness:** AI aircraft attack things under a gap field.
  **Sub detection:** a choice between B (sonar radius) and C (a detector hull).
- **Minelayer brain:** where to lay (approaches, chokepoints, its own ring), when to reload, not
  walking its own field (W5 special units).
- **TS GDI AI** builds no transports or navy and never uses the Firestorm or the EMP Cannon.
- **Pathfinding cost** (`path-failure-livelock-design.md`): A* skipping a destination in another zone on every map
  waits on the maintainer's OK; nothing ends differently, and the harvesters' direct A* calls need it too. AI guard
  spots in a base cost only when A* hits its cap: look again if a match logs tens of thousands of fallbacks.
- Pathfinding and AI bugs: `known-issues.md`.

## Bigger arcs

- **Campaign, "The Inheritance War"** (`gdi-nod-campaign-story.md`, `campaigns-page.md`): waits behind the AI
  milestone. The mission carrier is its launch route. First task: GDI mission 1 for real on the GDI tab, with a map,
  briefing and win/lose conditions, before committing to all nine. With it, flatten the difficulty stat
  multipliers: `resources/remaster_mods/Vanilla_RA/CCDATA/rules.ini` `[Easy]`/`[Difficult]` still carry the stock spread (Easy Firepower 1.2 / Armor
  1.2 / ROF .8 / Cost .8), and difficulty is meant to be behavioural only. Skirmish never reads them: every house
  gets `Assign_Handicap(Scen.Difficulty)`, Normal, and `CNC_Set_Difficulty` acts only in `GAME_NORMAL`.
- **Co-op missions** (`coop-missions-design.md`): the CnCNet lobby's lock, and the lobby lock for a co-op map
  subscribed from the Workshop.
  - **Map houses fitted to TF's in the vanilla campaigns.** The bundled co-op maps carry the fit
    (`coop_faction_types.py`); the vanilla campaigns need the same.
- **Maps past 128x128,** up to 253x253: built on branch `ts-maps` with the TS maps, its doc megamaps.md. Left: a
  253x253 AI match to measure its sector routing, LAN with a joiner, and format 4 in `cnc-map-editor`.
- **A client of our own (an interest, not started).** An open-source client that replaces ClientG: ClientG loads the
  mod's DLL once, the DLL starts the client and ClientG closes, so no launcher patch or RAM write is left. One core
  plays any remaster DLL (TF, stock RA and TD, other mods) with HD art from the player's own install, or classic RA's
  art standalone. It redoes the launcher's jobs, not its code: ClientG is a reference to compare screenshots against.
  Lockstep over RA's own network code; online through CnCNet's client, opened from the game's Online button.
  - Requirements: at least today's performance on the Deck (fps, frame time, load, click delay, a megamap start)
    before it replaces anything; UI and features as data, with a versioned mod interface for other modders; nothing
    that exposes players (no credentials handled, relayed IPs, fuzzed packet and map parsers, no telemetry).
  - Settle first: lockstep determinism in TF's code, and playing Remastered's Bink 2 movies. Spikes: our program
    draws one HD skirmish frame; the hand-off on the Deck in Game Mode. The patch table in
    `launcher-vs-dll-ownership.md` is the list it must match before ClientG retires.

## Decided: not doing

- Fleet-wide naval naming in ModText.csv, and classic SHPs for the RA-art naval clones.
- The Nod defensive economy (AGT against Obelisk plus SAM): stood down. The facts are in
  `balance-deep-dive.md`. A Tesla chain to nearby targets is parked; RA's Tesla does not chain.
- Controller support: parked.
- A live era-wide audio flip on a TS MCV deploy: rejected. The voice follows the picked faction.
- Veterancy: if it ever comes in, it comes in for every faction, never TS alone.
- Porting TS's hierarchical pathfinder: no (`path-failure-livelock-design.md`).
- The Mammoth Mk. III's four-rocket pod volley (it fires RA's pair): a crate easter egg, not worth the time.
