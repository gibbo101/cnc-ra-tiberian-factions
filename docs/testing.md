# Testing

**Status:** Reference. The unit tests, scenes, missions and AI matches in `tests/tf/`, and how to run and add to them.

`scripts/run_tests.sh` builds and runs all four. They link the mod's own objects, built as players get them
(`TF_DEV_BUILD=0`), so a test calls the shipping code rather than a copy of it. On Linux they run under Wine with no
screen and no sound, in a home and prefix of their own under `build/tf-tests/`, so a run touches nothing of the
player's. `run_tests.sh --unit` runs the unit tests, scenes and missions, `--matches` the matches, and `--no-build`
skips the build.

Scenes, missions and matches need the game's own files, so they run only where the Remastered Collection is installed
and are skipped elsewhere. No game file is ever added to the repo.

The rest of `tests/` is Vanilla Conquer's.

## Unit tests

`tf_tests` holds one file per subject: settings, houses and faction equivalents, the 256 grid, campaigns, the update
news, type lists, missions, compressed textures and the music codec. They need no game files.

- `TF_TEST(name)` declares a test; `CHECK`, `CHECK_EQ` and `CHECK_TEXT` report and carry on (`tf_test.h`).
- Each test gets an empty user folder, so settings written by one never reach another.
- `TF_Test_Tables()` fills the type tables and reads the mod's `rules.ini`, for a test that needs unit or building data.

## Scenes

`tf_scenes` puts units and buildings down in a real game and asks what they do: what a submarine picks to fire at,
whether a repaired vehicle makes way. A bug in how something behaves gets its test here (`scenes.cpp`).

- `Ship`, `Vehicle` and `Building` place an object and take it away when the scene ends. `Find_Open` and `Find_Shore`
  find room for them.
- `TF_Host_Heard` tells how often a player was sent an announcer line.
- The scenes share one game of idle human players, so nothing acts but what a scene places.
- A person's units don't pick targets as a computer player's do: cloaked ones on plain guard pick none, and nobody
  picks an unarmed building. See that a new scene fails with its fix taken out.

## Missions

`tf_mission <map> <frames> <house> [solo] [plain]` plays a mission with a computer house's harvest boosted, and checks
what every load pays, before and after the game is saved and loaded. `solo` plays it as a single player mission, and
`plain` keeps to the map's own keys. Maps come from `tests/tf/maps/` or the mod.

## AI matches

`tf_match <map> <frames> <seed> <side>...` starts a skirmish as the launcher's server does and plays it between computer
players. A person who only builds a yard sits in the first slot, as the game takes its first player for the lobby's
host. Forty-five minutes of play take a few seconds.

It prints a checksum every 500 frames, over every object, house and random roll, the sounds, speech and messages the
launcher was sent, and every 15 frames all the launcher reads to draw the host's view: objects, sidebar, map, shroud,
occupied cells and player. The clock is the program's own, so the same seed always plays the same match.

The runner plays each match in its list twice, and fails one that crashes, hangs or comes out differently.

**A change that must not alter play** (a split, a move, a tidy-up) is checked against the code before it:

1. On the old code: `scripts/run_tests.sh --matches --save before.txt`
2. On the new code: `scripts/run_tests.sh --matches --compare before.txt`

**A change that should alter play** gets a new match or a check of its own; the checksums say only that something
changed.

A crash prints its address and callers, which the runner turns into source lines.

## What a test can't catch

Looks, sound, controls, the launcher's menus and online play. Those need a play test.
