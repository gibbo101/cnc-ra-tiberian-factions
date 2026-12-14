# Skirmish music

**Status:** Reference. The mod's skirmish, jukebox and menu music: TF's playlists, music by faction, and the
Tiberian Sun and Red Alert 2 themes imported from the player's own copies (`music-import.md`, 6.0.0).

## What ships

- **Menu:** the Hell March Retaliation remix, fading in after the startup intro.
- **Skirmish, Mix (every faction's default):** the mod's RA and TD rotation for the player's audio setting, randomised. On
  Remastered that is every remastered RA track and the remastered TD tracks minus menu cues and score stingers;
  Classic and Bonus keep their own rotations. The imported Tiberian Sun and Red Alert 2 tracks join it while they
  are in place.
- **Skirmish, by faction:** each faction plays its own choice of Mix, Red Alert only, Tiberian Dawn only,
  Tiberian Sun only or Red Alert 2 only, so Allies can play Red Alert's tracks while GDI plays Tiberian Dawn's. In
  a LAN game each player hears their own faction's choice, from their own settings (each machine's pick at
  `0x20E0CF8`).
- **Jukebox:** the imported tracks listed as "(Tiberian Sun) <title>", "(Firestorm) <title>",
  "(Red Alert 2) <title>" and "(Yuri's Revenge) <title>", under the Red Alert game and Remastered track filters.
  Each family is listed only while its tracks are in place.

Any choice that needs a family that isn't imported plays the Mix rotation without it. The imported music is not a
mod, so it never stops a player joining a match; each player hears only what they have imported.

## Files

| File | Built by | Holds |
|---|---|---|
| `Data/XML/AUDIO/MUSICEVENTS.XML` (loose) | `musicevents_build.py loose` | the mod's music events plus `<RAR\|RAC\|RAB>_TF_MUS_<LIST>` |
| `Data/XML/AUDIO/AUDIO_SYSTEM_CONSTANTS.XML` (loose) | `music_jukebox_build.py` | the stock jukebox list plus the imported tracks' entries |
| `Data/ModText.csv` | `music_jukebox_build.py` | `TEXT_MUSIC_TS_MUS_<TITLE>` and `TEXT_MUSIC_RA2_MUS_<TITLE>`, the jukebox titles |
| `scripts/music_import/tracks.json` | `music_import_tracks.py` | each imported track's file, title, game, side and length |

`scripts/build_config_meg.sh` writes both loose XML files beside CONFIG.MEG. The lists are RA, TD, TS, RA2, MIX
(the rotation with Tiberian Sun), MIXRA2 (with Red Alert 2) and MIXALL (with both); the hook picks the Mix list
that matches the families in place. Each list with Tiberian Sun or Red Alert 2 also comes without its expansion,
suffixed `_TSB` or `_RA2B` (MIXALL has three such variants), picked when that expansion's tracks aren't all in
place. The tracks themselves are made on the player's machine (`music-import.md`).

## Settings

The TIBERIAN FACTIONS SETTINGS page (`TF_SETTINGS.BUI`, `player-settings.md`; under REPLAY / OBSERVER on the main
menu) sets the music,
in its GENERAL page's AUDIO category: a tab per faction, the faction's crest, and five rows (MIX, RED ALERT,
TIBERIAN DAWN, TIBERIAN SUN and RED ALERT 2), the saved one ticked. A click saves it at once; it plays from the
next track. While a family's tracks are missing, its row reads "Not imported: see ADD-ONS" and can't be picked, and a
faction saved on it plays MIX. DEFAULTS puts every faction
back on MIX. The rows' names and values are `MUSIC_CHOICES` in `redalert/tf_launcher.cpp`.

The page writes `Documents/CnCRemastered/tf_music.ini`, which the hook reads at every skirmish track:

```ini
[Music]
; each faction plays MIX, RA, TD, TS or RA2
ALLIES=RA
SOVIETS=RA
GDI=TD
NOD=TD
TSGDI=TS
TSNOD=TS
```

An unset faction plays MIX, and an inline `;` comment after a value is ignored.

## How the launcher picks the music

The skirmish event, its audio prefix and the lookup that runs at match start and after each track are on the field
manual's [Music by faction, and the jukebox](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/sound-and-music/music-by-faction-and-the-jukebox.md#how-the-launcher-picks-skirmish-music), How the launcher picks skirmish music and Addresses in this client.

`redalert/tf_music.cpp` redirects that one lookup (the call at `0x169D018`). For a skirmish event it asks for
`<prefix>_TF_MUS_<LIST>`, and returns the stock event when that is missing. A choice whose family isn't present
gets the Mix list. The lobby faction is read from
`0x20E0CF8`: the picker row plus two (GDI 2, Nod 3, Soviets 4, Allies 5, TS GDI 7, TS Nod 8; the duplicate rows play
Soviets' choice at 6 and Allies' at 9, `FACTION_KEYS` in `tf_settings.cpp`).

A Random pick (42) has no faction when the ambient music asks for its first event: ClientG learns the rolled house
from the server after the music has started, and the manager asks again only a minute later. So the hook answers
that lookup with no event, and the arrival of the host's `@@TFL` message (`launcher-vs-dll-ownership.md`), about a
second and a half in, plays that house's choice through ClientG's own play call (`0xE93FF0`, manager from
`0x5FD430`). The house then serves every later track of the match. When every faction's choice plays the same list,
nothing waits.

- **Forgetting the house:** each launch this launcher sends (a new match, a restart, a lobby's start) forgets the
  last house (`TF_Music_Match_Launched`, from `Launch_Send` and `Lobby_Ipc_Send`), and so does a lobby slot showing
  its faction outside a match (`TF_Music_Lobby_Shown`).
- **Loading a save:** a load, from the menu or mid-match, sends no launch, so its first track plays the last match's
  house. Its `@@TFL` arrives after that lookup (2 ms to about a second), and a house whose choice plays another list
  than the one served in the last 10 seconds replaces it a quarter second later, after the ambient's own play.
- **Fallbacks:** a house still missing 5 seconds after the lookup gets Mix's choice, as do the match's later tracks
  without waiting, and the house replaces it if it arrives within 10 seconds of the fallback. A wait left from a
  match quit before its house came is dropped, not played in the next. When no TF list fits, the stock event plays.
- **Threads:** the lookup runs on ClientG's music thread; the `@@TFL` play, the replacement and the fallback run on
  its main thread at launcher events (`TF_Music_Launcher_Tick`), which come many times a second in a match.

A family counts as present when its import was in TF's own music folder before the DLL loaded
(`TF_Music_Loaded`), or when its probe track (`Data\AUDIO\MUSIC\TS_MUS_VALVES.WAV` or `RA2_MUS_GRINDER.WAV`) exists
under another enabled mod's folder (the launcher's mod roots, `0x1FE4C28`). The launcher indexes loose files only as
it starts, so a track put in place later doesn't play until the next start.

### The jukebox

`tf_music.cpp` drops the imported entries whose game or expansion isn't present from the parsed vector before the
jukebox manager's setup. How the list is parsed, the addresses and the filters are on the field manual's
[Music by faction, and the jukebox](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/sound-and-music/music-by-faction-and-the-jukebox.md#the-jukebox), The jukebox.

## Traps

One copy of each list wins and `RandomizePlayList` shuffles the first track: see the field manual's
[Music by faction, and the jukebox](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/sound-and-music/music-by-faction-and-the-jukebox.md#traps), Traps. The unused `<MusicMap>` and the DLL's
inert theme player are in its [How the launcher picks skirmish music](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/sound-and-music/music-by-faction-and-the-jukebox.md#how-the-launcher-picks-skirmish-music) section.

- **TF owns the lists.** Only one copy is read, so the import writes only the WAVs.
- **Classic and Bonus playlists carry mod edits.** The skirmish builder's base is the `MUSICEVENTS.XML` already
  in the mod's CONFIG.MEG; rebasing on the stock file reverts them. The CONFIG.MEG copy keeps its exact byte
  length (`config-meg-mod-delivery.md`); the loose copy has no such limit.
- **When testing a music change**, check the deployed files' md5s: another session's deploy can replace them.

## Cross-references
- `music-import.md`: how the tracks are found, converted and put in place.
- `config-meg-mod-delivery.md`: shipping the mod's own CONFIG.MEG.
- `launcher-vs-dll-ownership.md`: what the launcher owns.
