# TS-SFX-Pack

Tiberian Sun weapon, unit and structure sound effects, for Command & Conquer Remastered Collection mods (Red Alert). One of the asset packs from [Tiberian Factions](https://github.com/gibbo101/cnc-ra-tiberian-factions).

## Contents

**Sounds (Data/AUDIO)** (53): TS120MMF, TS120MMX9, TSBIGGGUN1, TSCHAINGN1, TSCLOAK5, TSCOMMUP1, TSCREDDWN1, TSCREDUP1, TSCYGUN1, TSDEPLOY, TSDROPDWN1, TSDROPUP1, TSEXPNEW10, TSEXPNEW13, TSEXPNEW14, TSFIREWEB1, TSFIRSTRM1, TSFLAMTNK1, TSGATEDWN1, TSGATEUP1, TSGLNCH4, TSGUN4, TSHEALER1, TSHOVRMIS1, TSHUNTR2, TSINFGUN3, TSION1, TSJUGGER1, TSJUMPJET1, TSLASTUR1, TSLIMPBOM1, TSLIMPC3, TSLIMPC4, TSLIMPQ3, TSLIMPQ4, TSMETEOR, TSMISL1, TSOBELPOWR, TSOBELRAY1, TSORCADWN1, TSORCAMIS1, TSORCAUP1, TSPLACE2, TSPLSECAN2, TSRADARDN1, TSRAILUSE5, TSREPAIR11, TSRKETINF1, TSSAMSHOT1, TSSCRIN5B, TSSONIC4, TSSPIDDIE1, TSSUBDRIL1

## Using it

1. Copy the files under this pack's `Data/` folder into your mod's `Data/` folder, keeping the paths.
2. Copy the entries you need from this pack's XML files into your mod's own XML files:

   - `Data/XML/TILESETS/TS_UNITS.XML` into `Data/XML/TILESETS/RA_UNITS.XML`
   - `Data/XML/TILESETS/TS_STRUCTURES.XML` into `Data/XML/TILESETS/RA_STRUCTURES.XML`
   - `Data/XML/TILESETS/TS_VFX.XML` into `Data/XML/TILESETS/RA_VFX.XML`
   - `Data/XML/TILESETS/TS_TERRAIN_TEMPERATE.XML` into `Data/XML/TILESETS/RA_TERRAIN_TEMPERATE.XML`
   - `Data/XML/TILESETS/TS_TERRAIN_SNOW.XML` into `Data/XML/TILESETS/RA_TERRAIN_SNOW.XML`
   - `Data/XML/TILESETS/TS_TERRAIN_INTERIOR.XML` into `Data/XML/TILESETS/RA_TERRAIN_INTERIOR.XML`
   - `Data/XML/OBJECTS/UNITS/TSBUILDABLES.XML` into `Data/XML/OBJECTS/UNITS/RABUILDABLES.XML`
   - `Data/XML/AUDIO/SFXEVENTSNONLOCALIZED_TS.XML` into `Data/XML/AUDIO/SFXEVENTSNONLOCALIZED.XML`
   - `Data/XML/AUDIO/SFXEVENTSLOCALIZED_TS.XML` into `Data/XML/AUDIO/SFXEVENTSLOCALIZED.XML`

   The launcher only reads the mod files on the right. This pack's own XML files are there to copy from, so enabling the pack by itself changes nothing in game.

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
