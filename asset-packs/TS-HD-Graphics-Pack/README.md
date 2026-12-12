# TS-HD-Graphics-Pack

Tiberian Sun GDI buildings, units, infantry, walls, gates and component towers, rebuilt as HD art, with Tiberian Sun's effects, for Command & Conquer Remastered Collection mods (Red Alert). One of the asset packs from [Tiberian Factions](https://github.com/gibbo101/cnc-ra-tiberian-factions).

## Contents

**Units** (28): TS4TNK, TSAPC, TSCARRY, TSE1, TSE2, TSENGINEER, TSGHOST, TSHARV, TSHMEC, TSHUNT, TSHVR, TSJUGG, TSJUGGBAY, TSJUMPJET, TSLIMP, TSLPST, TSMCV, TSMEDIC, TSMEMP, TSMWAR, TSORCA, TSORCAB, TSORCATRAN, TSSMEC, TSSONIC, TSTITN, TSTITNBAY, TSWEBGUY

**Structures** (70): TSCSAMT, TSCTWR, TSCTWRMAKE, TSCTWRX, TSDEPT, TSDEPTMAKE, TSDEPTRP, TSDLIMP, TSDLIMPMAKE, TSDPSA, TSDPSAMAKE, TSDROP, TSDROPMAKE, TSDWEAP, TSDWEAPDR, TSDWEAPMAKE, TSDWEAPNF, TSDWEAPNP, TSDWEAPNU, TSDWEAPUD, TSFACT, TSFACTMAKE, TSFGEN, TSFGENMAKE, TSFSDF, TSGATEH, TSGATEHL, TSGATEHMAKE, TSGATEHX, TSGATEV, TSGATEVL, TSGATEVMAKE, TSGATEVX, TSHPAD, TSHPADMAKE, TSPILE, TSPILEMAKE, TSPION, TSPLUG, TSPLUGMAKE, TSPLUGP, TSPODS, TSPOWR, TSPOWRMAKE, TSPROC, TSPROCFR, TSPROCMAKE, TSPROCNF, TSPULS, TSPULSMAKE, TSPULST, TSRADR, TSRADRMAKE, TSROCKT, TSSEEK, TSSILO, TSSILOMAKE, TSTECH, TSTECHMAKE, TSTURB, TSVULCT, TSWALL, TSWEAP, TSWEAP2, TSWEAPDR, TSWEAPMAKE, TSWEAPNF, TSWEAPNP, TSWEAPNU, TSWEAPUD

**Effects** (44): TSBANG34, TSCANIST, TSCLSN16, TSCLSN22, TSCLSN30, TSCLSN42, TSCLSN58, TSDIG, TSDISCUS, TSDPOD1, TSDPOD2, TSDRPEXP, TSDSHP, TSEMPFX, TSEXPSML, TSFIRE, TSFSAIR, TSFSGRND, TSFSIDLE, TSGUNFIRE, TSIONBM, TSIONRNG, TSMEMPFX, TSMGUNE, TSMGUNN, TSMGUNNE, TSMGUNNW, TSMGUNS, TSMGUNSE, TSMGUNSW, TSMGUNW, TSPIFF, TSPODBLT, TSPODRNG, TSPULSBL, TSPULSF1, TSPULSF2, TSSMOKEY, TSSMOKY2, TSSONICW, TSTORPED, TSWEB, TSXGRY1, TSXGRY2

**Terrain (temperate)** (3): TSDWEAPBB, TSPROCBB, TSWEAPBB

**Terrain (snow)** (3): TSDWEAPBB, TSPROCBB, TSWEAPBB

**Terrain (interior)** (3): TSDWEAPBB, TSPROCBB, TSWEAPBB

**Sidebar cameos** (51): BuildIcon_TS_AmphAPC, BuildIcon_TS_Carryall, BuildIcon_TS_Csam, BuildIcon_TS_Ctwr, BuildIcon_TS_Dept, BuildIcon_TS_Disruptor, BuildIcon_TS_Drop, BuildIcon_TS_E1, BuildIcon_TS_E2, BuildIcon_TS_Engineer, BuildIcon_TS_Fgen, BuildIcon_TS_Fsdf, BuildIcon_TS_GateH, BuildIcon_TS_GateV, BuildIcon_TS_Ghost, BuildIcon_TS_Harvester, BuildIcon_TS_HoverMLRS, BuildIcon_TS_Hpad, BuildIcon_TS_Juggernaut, BuildIcon_TS_Jumpjet, BuildIcon_TS_LimpetDrone, BuildIcon_TS_MCV, BuildIcon_TS_MammothMk1, BuildIcon_TS_MammothMk1Pair, BuildIcon_TS_MammothMk2, BuildIcon_TS_MechDivision, BuildIcon_TS_Medic, BuildIcon_TS_MobileEMP, BuildIcon_TS_MobileWarFactory, BuildIcon_TS_OrcaBomber, BuildIcon_TS_OrcaFighter, BuildIcon_TS_OrcaTransport, BuildIcon_TS_Pile, BuildIcon_TS_Pion, BuildIcon_TS_Plug, BuildIcon_TS_Pods, BuildIcon_TS_PowerPlant, BuildIcon_TS_Proc, BuildIcon_TS_Puls, BuildIcon_TS_Radr, BuildIcon_TS_Rock, BuildIcon_TS_Seek, BuildIcon_TS_SensorArray, BuildIcon_TS_Silo, BuildIcon_TS_Tech, BuildIcon_TS_Titan, BuildIcon_TS_Turb, BuildIcon_TS_Vulc, BuildIcon_TS_Wall, BuildIcon_TS_Weap, BuildIcon_TS_Wolverine

**3D models** (50): apc, apc-water, barracks, carryall, construction-yard, devils-tongue, disc-thrower, disruptor, dropship, dropship-bay, engineer, firestorm-generator, firestorm-wall, ghost-stalker, harvester, helipad, hover-mlrs, hunter-seeker, juggernaut, juggernaut-deployed, jumpjet-infantry, light-infantry, limpet-drone, limpet-mine, mammoth-mk1, mammoth-mk2, mcv, medic, mobile-emp-cannon, mobile-sensor-array, mobile-war-factory, orca-bomber, orca-fighter, orca-transport, power-plant, pulse-cannon, radar, refinery, rocket-infantry, sensor-array, service-depot, silo, subterranean-apc, tech-center, tick-tank, tick-tank-dug-in, titan, upgrade-center, war-factory, wolverine. The HD rebuilds as glTF models, in `3d/`; `3d/README.md` lists their parts and conventions. The game does not use them.

## Using it

1. Copy the files under this pack's `Data/` folder into your mod's `Data/` folder, keeping the paths.
2. Copy the entries you need from this pack's XML files into your mod's own XML files:

   - `Data/XML/TILESETS/TSHD_UNITS.XML` into `Data/XML/TILESETS/RA_UNITS.XML`
   - `Data/XML/TILESETS/TSHD_STRUCTURES.XML` into `Data/XML/TILESETS/RA_STRUCTURES.XML`
   - `Data/XML/TILESETS/TSHD_VFX.XML` into `Data/XML/TILESETS/RA_VFX.XML`
   - `Data/XML/TILESETS/TSHD_TERRAIN_TEMPERATE.XML` into `Data/XML/TILESETS/RA_TERRAIN_TEMPERATE.XML`
   - `Data/XML/TILESETS/TSHD_TERRAIN_SNOW.XML` into `Data/XML/TILESETS/RA_TERRAIN_SNOW.XML`
   - `Data/XML/TILESETS/TSHD_TERRAIN_INTERIOR.XML` into `Data/XML/TILESETS/RA_TERRAIN_INTERIOR.XML`
   - `Data/XML/OBJECTS/UNITS/TSHDBUILDABLES.XML` into `Data/XML/OBJECTS/UNITS/RABUILDABLES.XML`
   - `Data/XML/AUDIO/SFXEVENTSNONLOCALIZED_TSHD.XML` into `Data/XML/AUDIO/SFXEVENTSNONLOCALIZED.XML`
   - `Data/XML/AUDIO/SFXEVENTSLOCALIZED_TSHD.XML` into `Data/XML/AUDIO/SFXEVENTSLOCALIZED.XML`

   The launcher only reads the mod files on the right. This pack's own XML files are there to copy from, so enabling the pack by itself changes nothing in game.

3. The game also needs a classic-mode SHP for every sprite, with the same frame count. A transparent stub is enough: Tiberian Factions makes its stubs with `scripts/gen_stub_shp.py` ([repo](https://github.com/gibbo101/cnc-ra-tiberian-factions)).
4. Units with one frame per facing, plus a turret block where they have one, use the stock layout. Units with rolling treads, walking gaits or offset turrets use Tiberian Factions' own layouts and need the matching DLL code, which is in the repo.

## Credits

Original Tiberian Sun assets: Electronic Arts. Prepared for Remastered by gibbo101 for Tiberian Factions.

Built from Tiberian Sun's designs by gibbo101 for Tiberian Factions.

## My other C&C projects

- **Tiberian Factions** adds GDI and Nod as playable factions to Red Alert Remastered: [Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3729834253), [ModDB](https://www.moddb.com/mods/tiberian-factions-for-red-alert), [GitHub](https://github.com/gibbo101/cnc-ra-tiberian-factions)
- **Red Alert 2 HD Assets**: Red Alert 2 units, sounds and voices for Red Alert and Tiberian Dawn, in HD. [Steam Workshop, Red Alert](https://steamcommunity.com/sharedfiles/filedetails/?id=3819308290), [Steam Workshop, Tiberian Dawn](https://steamcommunity.com/sharedfiles/filedetails/?id=3819308459)
- **C&C3 Tiberium Wars Assets**: Command & Conquer 3 units, effects, sounds and voices for Red Alert and Tiberian Dawn, in HD. [Steam Workshop, Red Alert](https://steamcommunity.com/sharedfiles/filedetails/?id=3819308545), [Steam Workshop, Tiberian Dawn](https://steamcommunity.com/sharedfiles/filedetails/?id=3819308668)
- **Red Alert Remastered Modding Field Manual** is what building Tiberian Factions taught us, written up for anyone modding C&C Remastered: [Read it](https://gibbo101.github.io/remastered-modding-field-manual/)
- **OpenTS Pad** ports the OpenTS rebuild of Tiberian Sun to Linux and the Steam Deck, with controller play: [GitHub](https://github.com/gibbo101/opents-pad)
- **Renegade Pad** brings controller play to C&C Renegade (an OpenW3D fork, built for the Steam Deck): [GitHub](https://github.com/gibbo101/renegade-pad)
- **ra2-decomp** is a matching decompilation of Red Alert 2: Yuri's Revenge, C++ that builds back into the original game: [GitHub](https://github.com/gibbo101/ra2-decomp)
- **C&C Map Editor** is a Linux-native, mod-aware map editor for C&C Remastered (Red Alert and Tiberian Dawn): [GitHub](https://github.com/gibbo101/cnc-map-editor)
- **PS1 Link Cable** plays two-player link-cable PS1 games such as C&C Retaliation between two Steam Decks over LAN: [GitHub](https://github.com/gibbo101/ps1-lan-link)
- **Steam Workshop Uploader** publishes Workshop items natively on Linux; it is how these packs ship: [GitHub](https://github.com/gibbo101/steam-workshop-uploader)
