# Startup intro

The mod replaces Red Alert's startup movie (the metal logo slam and targeting scope) with its own,
51.8 s, 1920x1080, 30 fps:

Hell March (Remastered) plays from its first note, its opening march phrase (bars 2-3) twice, which makes
room for two more shots (`REPEAT` in `intro_cut.py`; the join is crossfaded just ahead of its downbeat):

1. **Logo (0-4.27 s).** The fire Tiberian Factions title slams in on Hell March's opening hit and
   the six faction emblems pop in, one per beat.
2. **Montage (from 4.27 s).** Two bars in, on the first big accent, a flash cuts to a Red Alert /
   Tiberian Dawn / Tiberian Sun FMV montage in a steel-framed window: 18 two-second shots (the band
   comes in, with a flash, on the cut into the 17th, the Orca strike, at 36.28 s), then eight half-second
   cuts. Each game has nine scenes.
3. **Finale (from 44.28 s).** On the next phrase a flash cuts to Nod's flame tanks; their flames
   engulf the street on the bar after (46.28 s), where Hell March starts to fade. Over the shot's
   last beat it dissolves into the title and emblems, which hold, then fade out into the main
   menu's own background, so the menu appears over the same picture, but for the parts of the
   soldiers its box covers. The menu fades in its own music, the Hell March Retaliation remix (`scripts/musicevents_build.py`).

## The Steam Deck freeze

On slower machines (the Steam Deck) the launcher freezes every startup movie, the stock one too,
for about a second some 3.85-4.1 s in: it handles its Workshop database reply as the movie starts
and then hashes every local custom map on the main thread (`log/EventsLog_0.txt`, `[pgugc]` lines;
backlog item in `docs/todo.md`). The freeze stops the movie's clock, so picture and sound pause
together and then carry on; on the Deck it lands in the logo, under Hell March. Desktop PCs do the
hashing too fast to notice.

## Files

- `shots.tsv` is the montage: movie, first frame, length in beats (one beat = 15 frames at 30 fps).
- `intro_cut.py` renders it: `preview <out.mp4>` for a 720p review copy, `frames <dir>` for the
  1080p frames and the music the Bink encode takes; `black` as a last argument fades the title to
  black instead of into the menu background. Timings (the opening hit, the montage's start, the
  band's entry, the finale's phrase, the fade) are constants at its top. The last shot in the list
  is the finale.
- `build_intro.sh` does the whole build and installs the result as
  `resources/remaster_mods/Vanilla_RA/Data/ART/MOVIES/RA/REDINTRO.BK2`. It reproduces the movie byte
  for byte.
- `REDINTRO.md5` is the checksum of the shipping cut. The movie is gitignored, like the UI atlas;
  `package-for-workshop.sh` stops if the staged copy doesn't match.
- `fetch_sources.py` rebuilds the source library (below) from the game installs in seconds.

## How the launcher plays it

`ClientG.exe` names the movie `RA/REDINTRO` with no extension and reads the format from the
header. A loose `Data/ART/MOVIES/RA/REDINTRO.BK2` in the mod replaces the stock one. Bink 1 and
Bink 2 both play; Theora data hangs startup on a black screen, and a loose `.OGV` beside it is
ignored. We encode Bink 1 at 1.5 MB/s (about the stock intro's rate), because RAD Video Tools (free)
makes it. The launcher shows the movie darker in the shadows than a texture of the same value (a
dark tone v displays as about 1.08 v - 9; from 112 up a tone displays as itself), so the movie's
backdrop and its last picture, the menu background, are brightened to show at the menu's shade.

The launcher fits the movie inside the screen and, about 10 s in, reveals the main menu wherever
the movie doesn't cover it. The movie is 16:9; elsewhere the menu background's margins show
beside it (above and below on 16:10, the Steam Deck; either side on wider screens). They hold only
the backdrop's smoke at the same scale, so they carry straight on from it. Until the reveal those
bands are black: every full-screen movie plays on one launcher screen, and campaign movies keep
their black bars (backlog item in `docs/todo.md`).

## The source library

The footage and music are not in the repo. `fetch_sources.py` builds what the cut needs at
`$TF_FMV_LIB` (default `~/Desktop/Tiberian Factions/tf-intro-lib`): a record per movie in
`shots.tsv` (Remastered Bink 2 movies read in place from their MEG, Tiberian Sun VQAs copied out of
their MIX), Hell March in `audio/`, and the decoding tools. `fmv_tools/` holds
their sources:

- `bk2dump.c`: decodes Bink 2 frames through the game's own `bink2w32.dll` under Wine (built with
  `i686-w64-mingw32-gcc`; the DLL comes from the game install and is not kept here).
- `fmvlib.py`, `meg.py`, `tsmix.py`: pull frames from the game archives (MEG for Remastered, MIX for
  Tiberian Sun).
- `radvideo.sh`: runs RAD Video Tools' `binkc`/`binkmix` unattended on a private Xvfb. RAD Video
  Tools itself is installed in a Wine prefix at `~/.local/opt/wine-fmv`.
