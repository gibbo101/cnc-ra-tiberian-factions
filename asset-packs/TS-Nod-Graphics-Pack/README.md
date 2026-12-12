# TS-Nod-Graphics-Pack

Tiberian Sun Nod units, walls and gates, rebuilt as HD art, for Command & Conquer Remastered Collection mods (Red Alert). One of the asset packs from [Tiberian Factions](https://github.com/gibbo101/cnc-ra-tiberian-factions).

## Contents

**Units** (20): TSAPACHE, TSAPACHER, TSART2, TSBGGY, TSBIKE, TSCYBORG, TSCYC2, TSE3, TSMHIJACK, TSREAPER, TSREPAIR, TSSAPC, TSSCRIN, TSSCRINENG, TSSCRINLIFT, TSSGEN, TSSTNK, TSSUBTANK, TSTTNK, TSWEED

**Structures** (65): TSART2D, TSART2DMAKE, TSART2DT, TSNAPWR, TSNAPWRMAKE, TSNFNCE, TSNGATEH, TSNGATEHL, TSNGATEHMAKE, TSNGATEHX, TSNGATEV, TSNGATEVL, TSNGATEVMAKE, TSNGATEVX, TSNHAND, TSNHANDMAKE, TSNHPAD, TSNHPADMAKE, TSNLASR, TSNLASRMAKE, TSNLASRT, TSNMISL, TSNMISLMAKE, TSNOBEL, TSNOBELB, TSNOBELE, TSNOBELEB, TSNOBELEMAKE, TSNOBELMAKE, TSNOBELN, TSNOBELNB, TSNOBELNMAKE, TSNOBELW, TSNOBELWB, TSNOBELWMAKE, TSNPOST, TSNPOSTMAKE, TSNPOWR, TSNPOWRMAKE, TSNRADR, TSNRADRMAKE, TSNSAM, TSNSAMMAKE, TSNSAMT, TSNSTLH, TSNSTLHMAKE, TSNTECH, TSNTECHMAKE, TSNTMPL, TSNTMPLMAKE, TSNWALL, TSNWAST, TSNWASTMAKE, TSNWEAP, TSNWEAPDR, TSNWEAPMAKE, TSNWEAPNF, TSNWEAPNP, TSNWEAPNU, TSNWEAPUD, TSSGEND, TSSGENDMAKE, TSTICK, TSTICKMAKE, TSTICKT

**Sidebar cameos** (46): BuildIcon_TSNGATEH, BuildIcon_TSNGATEV, BuildIcon_TS_DevilsTongue, BuildIcon_TS_NWall, BuildIcon_TS_NodAdvPowerPlant, BuildIcon_TS_NodArtillery, BuildIcon_TS_NodBanshee, BuildIcon_TS_NodBike, BuildIcon_TS_NodBuggy, BuildIcon_TS_NodCyborg, BuildIcon_TS_NodCyborgCommando, BuildIcon_TS_NodEMPCannon, BuildIcon_TS_NodFist, BuildIcon_TS_NodHand, BuildIcon_TS_NodHarpy, BuildIcon_TS_NodHarvester, BuildIcon_TS_NodHelipad, BuildIcon_TS_NodHijacker, BuildIcon_TS_NodLaserPost, BuildIcon_TS_NodLaserTurret, BuildIcon_TS_NodLimpetDrone, BuildIcon_TS_NodMcv, BuildIcon_TS_NodMissileSilo, BuildIcon_TS_NodMobileStealth, BuildIcon_TS_NodObeliskEast, BuildIcon_TS_NodObeliskNorth, BuildIcon_TS_NodObeliskSouth, BuildIcon_TS_NodObeliskWest, BuildIcon_TS_NodPowerPlant, BuildIcon_TS_NodRadar, BuildIcon_TS_NodReaper, BuildIcon_TS_NodRefinery, BuildIcon_TS_NodRepair, BuildIcon_TS_NodSamSite, BuildIcon_TS_NodSensorArray, BuildIcon_TS_NodSilo, BuildIcon_TS_NodStealthGen, BuildIcon_TS_NodStealthTank, BuildIcon_TS_NodTechCenter, BuildIcon_TS_NodTemple, BuildIcon_TS_NodWarFactory, BuildIcon_TS_NodWasteFacility, BuildIcon_TS_NodWeedEater, BuildIcon_TS_RocketInfantry, BuildIcon_TS_SubAPC, BuildIcon_TS_TickTank

## Using it

1. Copy the files under this pack's `Data/` folder into your mod's `Data/` folder, keeping the paths.
2. Copy the entries you need from this pack's XML files into your mod's own XML files:

   - `Data/XML/TILESETS/TSNOD_UNITS.XML` into `Data/XML/TILESETS/RA_UNITS.XML`
   - `Data/XML/TILESETS/TSNOD_STRUCTURES.XML` into `Data/XML/TILESETS/RA_STRUCTURES.XML`
   - `Data/XML/TILESETS/TSNOD_VFX.XML` into `Data/XML/TILESETS/RA_VFX.XML`
   - `Data/XML/TILESETS/TSNOD_TERRAIN_TEMPERATE.XML` into `Data/XML/TILESETS/RA_TERRAIN_TEMPERATE.XML`
   - `Data/XML/TILESETS/TSNOD_TERRAIN_SNOW.XML` into `Data/XML/TILESETS/RA_TERRAIN_SNOW.XML`
   - `Data/XML/TILESETS/TSNOD_TERRAIN_INTERIOR.XML` into `Data/XML/TILESETS/RA_TERRAIN_INTERIOR.XML`
   - `Data/XML/OBJECTS/UNITS/TSNODBUILDABLES.XML` into `Data/XML/OBJECTS/UNITS/RABUILDABLES.XML`
   - `Data/XML/AUDIO/SFXEVENTSNONLOCALIZED_TSNOD.XML` into `Data/XML/AUDIO/SFXEVENTSNONLOCALIZED.XML`
   - `Data/XML/AUDIO/SFXEVENTSLOCALIZED_TSNOD.XML` into `Data/XML/AUDIO/SFXEVENTSLOCALIZED.XML`

   The launcher only reads the mod files on the right. This pack's own XML files are there to copy from, so enabling the pack by itself changes nothing in game.

3. The game also needs a classic-mode SHP for every sprite, with the same frame count. A transparent stub is enough: Tiberian Factions makes its stubs with `scripts/gen_stub_shp.py` ([repo](https://github.com/gibbo101/cnc-ra-tiberian-factions)).
4. Units with one frame per facing, plus a turret block where they have one, use the stock layout. Units with rolling treads, walking gaits or offset turrets use Tiberian Factions' own layouts and need the matching DLL code, which is in the repo.

## Credits

Original Tiberian Sun assets: Electronic Arts. Prepared for Remastered by gibbo101 for Tiberian Factions.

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
