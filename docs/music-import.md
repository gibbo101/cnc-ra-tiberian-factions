# Music imported from the player's own Tiberian Sun and Red Alert 2

**Status:** Design, built for 6.0.0. It replaces the TS-Music Workshop pack, which was withdrawn because EA's C&C
modding guidelines don't let a mod include music files from C&C games.
**Open:** Windows and EA app installs not yet tested in game.

The mod ships no music. On the ADD-ONS screen's MUSIC tab, TIBERIAN SUN MUSIC and RED ALERT 2 MUSIC find the
player's own copy of each game and convert its in-game themes on the player's machine. Each family covers its
expansion: Firestorm's themes join Tiberian Sun's, and Yuri's Revenge's join Red Alert 2's, when the expansion is
installed. The import is not a mod in the launcher's list, so it never changes the mod list a LAN or online match
compares: each player hears what they have imported.

## Where the games can be

Looked for in this order; the first folder holding the family's scores archive (`SCORES.MIX` for Tiberian Sun,
`THEME.MIX` for Red Alert 2) wins:

1. `Documents/CnCRemastered/tf_music.ini`, `[Import]` `TSPath=` or `RA2Path=`, for a copy anywhere else: BROWSE
   writes it (below), or the player can.
2. Steam: every library in `libraryfolders.vdf`, starting with the one Remastered runs from, under
   `steamapps/common/Command & Conquer Tiberian Sun` or `Command & Conquer Red Alert II`. Steam's own folder is read
   from the registry (`HKCU\Software\Valve\Steam`); under Proton a Linux library path is read as drive `Z:`.
3. The EA app: `HKLM\SOFTWARE\EA Games\Command and Conquer Tiberian Sun` or `...Red Alert II`, `Install Dir`.
4. The original Westwood install: `HKLM\SOFTWARE\Westwood\Tiberian Sun` or `...Red Alert 2`, `InstallPath`.

The Steam and EA app releases ship byte-identical music archives.

The search runs once a session; LOOK AGAIN runs it again, for a game installed while TF is open.

## Showing the mod where a game is

A row whose game isn't found, or whose music isn't recognised, shows BROWSE and LOOK AGAIN under its status, and
the detail panel says where the search looked and which file BROWSE looks for. BROWSE opens Windows' folder picker
(Proton's under Linux) on its own thread, starting in the first Steam library's games folder. It is owned by a
hidden topmost window, so the full-screen game can't cover it, and centred on the game's monitor. While it is open
the row reads WAITING FOR ITS FOLDER..., and BROWSE again brings it to the front.

The picked folder is checked on that thread, with the folders inside it and the one above it, so picking a games
folder or a game's subfolder still finds it (CHECKING THE FOLDER...). A folder counts only when its base game's
tracks all match the allow list, the same test the import makes. Then its path is saved as `TSPath=` or
`RA2Path=`, the row is ticked and a message says to press APPLY AND RESTART. Otherwise a message says what was
wrong and nothing is saved:

| The folder holds | The message |
|---|---|
| The other game (Red Alert 2 picked for Tiberian Sun) | That folder holds Red Alert 2, not Tiberian Sun. |
| The archive, music not on the allow list | Isn't music from a release the mod knows; for Tiberian Sun, that Tiberian Dawn and Red Alert keep a `SCORES.MIX` too |
| Neither game | No install there; pick the folder that holds `SCORES.MIX` or `THEME.MIX` |
| The picker couldn't open | Name the folder in `tf_music.ini` instead, as `TSPath=` or `RA2Path=` |

Cancelling says nothing. LOOK AGAIN says whether the game was found, and ticks its row when it was.

## Which tracks

`scripts/music_import_tracks.py` reads both games' theme lists once, on a development machine, and writes the
allow list the DLL ships: `scripts/music_import/tracks.json` and `redalert/tf_music_tracks.h`. A track is a theme
a player hears in game (`Normal=no` themes, the menu and score music, are left out), titled from the game's own
theme list (Tiberian Sun) or string table (Red Alert 2), named `TS_MUS_<TITLE>` or `RA2_MUS_<TITLE>`.

| Family | Base game | Expansion |
|---|---|---|
| Tiberian Sun | 18 themes from `SCORES.MIX` | Firestorm: 8 from `SCORES01.MIX` |
| Red Alert 2 | 13 themes from `THEME.MIX` | Yuri's Revenge: 8 from `thememd.mix` |

Each row holds the archive, the entry's size, its SHA-256 and a short signature: the entry's format header (the
first 20 bytes of a Westwood AUD, or a WAV up to its `data` chunk). The DLL finds each entry by its signature,
then accepts it only when its size and SHA-256 match. That way it reads Tiberian Sun's encrypted archives
without decrypting their index, and a file that doesn't belong, from another release or a mod, is never imported.

## The conversion

`redalert/tf_music_import.cpp` runs the import on a worker thread, with the codecs in `tf_music_codec.cpp`:

- Westwood AUD (IMA ADPCM, Tiberian Sun) and IMA ADPCM WAV (Red Alert 2) are decoded to 16-bit PCM;
- each track is encoded as MS-ADPCM WAV, the format Remastered's music uses, at its source rate (22,050 Hz, mono
  for Tiberian Sun and stereo for Red Alert 2);
- the tracks are written to the family's own scratch folder, `Documents/CnCRemastered/TF_Music/import_TS/` or
  `import_RA2/`, and moved to `TF_Music/` only when every base-game track converted. `TF_Music/tracks.ini` records
  each track's size.

An expansion track that is missing doesn't stop the import; a base-game track that is missing or doesn't match
leaves nothing imported, and the row reads that the game's music isn't recognised. A failed import unticks its row.
CANCEL stops an import between tracks and imports nothing. Running out of memory reads as a failed import.

Where TS and RA2 keep their scores and theme lists, and their formats, are in the field manual's
[Porting art from other C&C games](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/porting-art-from-other-games.md#tiberian-sun);
the Remastered track format is in
[Music by faction, and the jukebox](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/sound-and-music/music-by-faction-and-the-jukebox.md#how-the-launcher-picks-skirmish-music).

## Putting the tracks in place

`TF_Music_Place` fills the mod's own `Data/AUDIO/MUSIC/` from `TF_Music/`: a hard link to each track of a family
that is imported and switched on, or a copy where a link can't be made (the mod and Documents on different
drives). It deletes the tracks of a family that is off, and replaces a placed file whose size doesn't match the
record. Files there with other names are left alone; the launcher only opens the names its playlists list. One
placement runs at a time, and a copy never writes over a file already there. As the DLL loads, the copies wait for
a worker thread, so loading never stalls on them.

The launcher indexes the mod's loose files as it starts, before it loads the DLL
([Per-map art with tile patches](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/per-map-art-with-tile-patches.md#what-a-mod-can-do)).
So the tracks go in place when an import finishes and when a family is switched, before the restart that follows,
and again as the DLL loads. A family only plays in a session that started with all its tracks already there: when
the DLL has to put any back (a Workshop update that emptied the mod's folder, say), the family's row reads READY:
RESTART TO LOAD IT, its Settings row reads "Not imported: see TF ADD-ONS", and the next start plays it. The game's own
install is not read again after the import, so uninstalling or moving it changes nothing.

## The ADD-ONS rows

| State | Row reads | Checkbox |
|---|---|---|
| Not found | TIBERIAN SUN NOT FOUND | can't be ticked |
| Folder picker open | WAITING FOR ITS FOLDER... | can't be ticked |
| Checking a picked folder | CHECKING THE FOLDER... | can't be ticked |
| Found, not imported | READY TO IMPORT | ticking it imports |
| Importing | IMPORTING n%, with the progress bar | locked |
| Found, no match | MUSIC NOT RECOGNISED | can't be ticked |
| Imported, on, loaded this session | LOADED | unticking switches it off |
| Imported, on, not loaded this session | READY: RESTART TO LOAD IT | unticking switches it off |
| Imported, switched off this session | SWITCHED OFF: GONE AFTER A RESTART | ticking keeps it on |
| Imported, off | IMPORTED, SWITCHED OFF | ticking switches it on |

While boxes are changed and not yet applied, a row reads what APPLY will do (WILL IMPORT AND SWITCH ON, WILL
SWITCH ON, WILL SWITCH OFF, WILL STAY ON).

APPLY AND RESTART runs any import, then restarts once it finishes, as switching on any add-on does. Switching a
family off or on writes `[Import]` `TS=0` or `RA2=0` in `tf_music.ini` (on by default) and takes effect at the
next start; the converted tracks stay in `TF_Music/`. The main menu's add-ons notice counts a music row from when its game
is found until it is imported and on, unless the player dismisses it (`pack-panel.md`). A copy whose music isn't
recognised reads as found until an import tries it, so it counts again at each start until dismissed.

## Cross-references
- `skirmish-music.md`: the playlists and the Settings page's music rows that play the imported tracks.
- `pack-panel.md`: the ADD-ONS screen.
- `ea-modding-guidelines.md`: why the mod ships no music.
