# Tiberian Sun Nod, the sixth faction

**Status:** Design, in 6.0.0: the house, every building and the units are signed off in game.
**Open:** the Reaper, the Cyborgs' new models, the AI, TS Nod's own crest.

TS Nod joins the lobby as the sixth faction, on France, the way TS GDI joined on Germany
(`ts-gdi-faction.md`): its own yard and tree, Tiberian Sun's Nod army in HD, CABAL's EVA and a crest. Its art
goes into Tiberian Sun HD Assets (one pack for all of Tiberian Sun), as 1.3.

## Decisions

- **Shared TS types stay shared,** as in Tiberian Sun: the refinery, silo, harvester, Light Infantry, Engineer,
  EMP Cannon, Mobile Sensor Array and Limpet Drone gain France in `Owner=` and draw in Nod's colour from the same
  art.
- **TS Nod gets its own yard and MCV,** as TD's GDI and Nod do, because the yard grants the tree
  (`Yard_Factions`). Both use the TS GDI yard and MCV art: Tiberian Sun draws one yard for both sides.
- **Fist of Nod** uses the TS GDI Mobile War Factory's art, and deploys into its deployed war factory, which packs
  back into a Fist for a TS Nod owner.
- **The Artillery and Mobile Stealth Generator deploy** as in Tiberian Sun and Firestorm: each turns east and sets
  down on its cell as TSART2D (GAARTY: the gun in a turret, raised, with a tank's orders) or TSSGEND (MSTL: cloaks
  its side within 6 cells with no power, and detects cloaked units). The deploy order packs them back up. The
  Artillery deploys to fire (TS DeployToFire): an attack order in range sets it down, and it hands the target over.
  Like the Juggernaut, it first drives to ground a building could stand on, as TS requires.
- **The Mutant Hijacker steals as TS's VehicleThief does** (`tf_hijack.cpp`): sent at an enemy vehicle, or one
  within 6 cells while it guards, it walks into it and takes it; the vehicle drops its orders, its passengers stay
  aboard on their own side, and the Hijacker steps back out, hurt, when the vehicle dies. One per house, a vehicle
  it stole counting as it. It can't be crushed, and ants, visceroids, aircraft, ships and buildings can't be stolen.
- **The Cyborg, Cyborg Commando and Mutant Hijacker speak in their TS voice sets** (22, 23, 24), whoever owns them.
- **A house fields one Cyborg Commando at a time,** as it does the Ghost Stalker; a legless one still counts. At the
  cap its sidebar cameo shows the red X, as the Hijacker's does.
- **The Cyborg Reaper fights as Firestorm's:** a walker with standing and death frames, which dies on its cell over
  13 frames. Its missiles split 2 cells out into two homing rockets (`bullet.cpp`), and its net holds every soldier
  within 2 cells where they stand for 40 s, then lets them get up (`tf_web.cpp`); the Cyborg Commando shrugs it off.
  It nets only soldiers a net can hold, and fires missiles at everything else, force-fired ground included. A
  NonVehicle, it can't be stolen or mended by the Repair Vehicle; it heals in Tiberium, and speaks in voice set 60.
  TS's elite Reaper crushes infantry, and TF has no veterancy, so ours never does.
- **Vehicles move at TS's pace:** a crusher runs on tracks, as TS puts it. TS's drive goes 10/7 as far a frame as
  RA's for the same `Speed=`, and its clear ground costs 70% against our 80% tracked and 60% wheeled, so a drive
  vehicle's `Speed=` is TS's x 1.25 on tracks and x 5/3 on wheels. Infantry, aircraft, hover and walkers keep TS's.
- **Superweapons are TS's:** the Temple of Nod grants the Hunter Seeker, as TS GDI's Seeker Control does
  (`TF_Hunter_Seeker_Host`, `house.cpp`), and the Missile Silo the Multi-Missile. The Stealth Generator cloaks
  itself under its own field (`stealth-generator-spec.md`).
- **Each TS radar grants a Radar Scan,** GDI's and Nod's, which TS doesn't have: a click lifts the shroud 5 cells
  round the target for the house and its allies, and shows nothing cloaked. It recharges in `[Recharge] RadarScan=`
  minutes while the radar has power; `scripts/ts_radar_scan_cameos.py` draws the two cameos. It aims with the cameo's
  sweep as its cursor and pings with RA's sonar pulse, which only the scanning player hears.
- **Effects stay RA's and TD's,** as TS GDI's do: deaths, impacts, projectiles and damage smoke.
- **Weapons are Tiberian Sun's,** with TS's numbers and firing sounds. Rockets fly TD's rocket and lasers draw
  TD's Obelisk beam, as the Hover MLRS's missiles do. `scripts/ts_pack_nod_weapons.py` packs the reports
  the TS GDI weapons don't already ship.
- **Fire points follow the art:** the Laser Turret, SAM Site and Obelisk fire from their tips
  (`scripts/ts_nod_turret_muzzle.py`; the Artillery's barrel from `scripts/ts_art2d_muzzle.py`), the Devil's Tongue from its side cannons (its art's own `muzzle.txt`) and the
  Harpy from its chin gun (`scripts/ts_glb_muzzle.py`, from its HD model).

## Phases

1. **The house.** `HOUSEF_TSNOD (HOUSEF_FRANCE)` and `Is_TS_Nod()`, France out of `HOUSEF_ALLIES`, a release
   switch like `TF_TS_GDI_FACTION`. Picker row "TS Nod" with `tab_emblems/tsnod.png`, its own HUD scene (`ts-sidebar.md`), a crest
   (the atlas grows, `ui-atlas-modding.md`), a starting roster and MCV.
2. **Buildings,** in batches, each signed off in game before the next.
3. **Units and aircraft,** then **infantry.** The new mechanics: the Devil's Tongue and Subterranean APC
   (177 frames and their 177 trims), cloaking (Stealth Tank, both Stealth Generators), the Weed Eater, the
   Mobile Repair Vehicle, the Cyborg Reaper's net, the Mutant Hijacker, the Laser Fence.
4. **Voices:** CABAL from `SPEECH02.MIX` as TS Nod's EVA (`SpeechCABAL`, `ts_eva_build.py`) and as
   another `ERAS` entry for the launcher's lines (`eva_mailbox_build.py`), Nod's unit voice sets.
5. **AI:** the TS tree mirroring TS GDI's (`TF_TS_Equivalent`). The full AI pass follows later.

## Buildings

| TS | Ours | Art (`ts-nod-buildings-hd`) | Signed off |
|---|---|---|---|
| GACNST (Nod's) | TSNFACT | the TS GDI yard | yes |
| NAPOWR | TSNPOWR | power-plant | yes |
| NAAPWR | TSNAPWR | advanced-power-plant | yes |
| NAHAND | TSNHAND | hand-of-nod | yes |
| NAWEAP | TSNWEAP | war-factory | yes |
| NARADR | TSNRADR | radar | yes |
| NAHPAD | TSNHPAD | helipad | yes |
| NATECH | TSNTECH | tech-center | yes |
| NASTLH | TSNSTLH | stealth-generator | yes |
| NATMPL | TSNTMPL | temple-of-nod | yes |
| NAWAST | TSNWAST | waste-facility, off the sidebar until the TS maps |  |
| NAMISL | TSNMISL | missile-silo | yes |
| NAOBEL | TSNOBEL (facing south), TSNOBELN/E/W | obelisk without its fin; north, east and west turned by its renderer | yes |
| NALASR | TSNLASR | laser-turret | yes |
| NASAM | TSNSAM | sam-site | yes |
| NAPOST | TSNPOST | laser-fence | yes |
| NAWALL, NAGATE | TSNWALL, TSNGATE* | in | yes |
| shared | TSPROC, TSSILO, TSPULS | TS GDI's | yes |

Also delivered, and not in Tiberian Sun's buildable Nod list: the pyramid, the Kodiak and the Montauk.

The Nod Radar's HD cameo is its in-game frame with the dish on the cameo backdrop
(`resources/custom-art/ts-hd-cameos/src/nod_radar.py`): the delivered render left the dish out.

## Units and infantry

| TS | Ours | Art (`ts-nod-units-hd`) | Signed off |
|---|---|---|---|
| BGGY | TSBGGY | ts-bggy-hd | yes |
| BIKE | TSBIKE | ts-bike-hd | yes |
| TTNK | TSTTNK | in | yes |
| ART2 | TSART2 | ts-art2-hd, deployed GAARTY (TSART2D) | yes |
| STNK | TSSTNK | ts-stnk-hd | yes |
| REPAIR | TSREPAIR | ts-repair-hd | yes |
| WEED | TSWEED | ts-weed-hd | after the TS maps |
| SGEN | TSSGEN | ts-sgen-hd, deployed MSTL (TSSGEND) | yes |
| SUBTANK | TSSUBTANK | ts-subtank-hd (new layout) | yes |
| SAPC | TSSAPC | ts-sapc-hd (new layout) | yes |
| REAPER | TSREAPER | ts-reaper-hd | |
| APACHE | TSAPACHE | ts-apache-hd, its rotor a layer of its own | yes |
| SCRIN | TSSCRIN | ts-scrin-hd | yes |
| MOBWARN | TSFIST | the TS GDI Mobile War Factory | yes |
| CYBORG | TSCYBORG | ts-cyborg-hd-all | |
| CYC2 | TSCYC2 | ts-cyc2-hd-all | |
| MHIJACK | TSMHIJACK | ts-mhijack-hd-all | yes |
| E3 | TSE3 | in, dormant | |
| shared | TSHARV, TSE1, TSENGINEER, TSLPST, TSLIMP | TS GDI's | |


## Sidebar badges

TS Nod has its own badge bit (`TF_FACTION_TSNOD`), so its types carry its hexagon (`_GN`) and the shared types
carry the emblems of whichever TS sides the player builds them from: TS GDI's eagle (`_G`), TS Nod's hexagon (`_GN`),
or both (`_GB`). A type's TS sides come from its `Owner=` (Germany, France), a factory's from its tree.
