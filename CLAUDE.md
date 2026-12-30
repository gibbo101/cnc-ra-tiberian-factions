# Tiberian Factions: code rules

A fork of Vanilla Conquer (`upstream`) with our code interleaved into EA's and VC's. These
rules keep ours easy to find, easy to read and easy to merge. Machine and deploy notes live in
the workspace `../CLAUDE.md`.

## EA's modding guidelines
Everything we publish follows `docs/ea-modding-guidelines.md`: no C&C music files from any game, EA's disclaimer
at the top of every page, no EA logos in promotion. The packagers enforce the first two; check new features and
packs against the rest before building them.

## Ours and theirs
- EA and VC code and comments are never edited for tidiness. Touch them only for a
  behaviour change the mod needs, with the smallest diff. `git merge-base HEAD
  upstream/vanilla` and `git blame` tell the two apart.
- Every change inside EA or VC code carries a `// TF:` comment saying why. One marker form,
  so `git grep "TF:"` finds them all.
- A new subsystem that isn't a method of an EA class goes in its own
  `redalert/tf_<topic>.cpp` / `.h` (listed in `redalert/CMakeLists.txt`). The EA file gets
  a marked call.
- Existing code of ours moves out only when it is being reworked anyway: a move-only commit
  first, then the change. Hot per-frame paths (pathfinding, the map export, the draw
  intercept) stay inline, and a file an open branch is editing waits for that branch.

## Comments (C++, rules.ini, scripts)
- A function or method gets a comment on what it is meant to do: two lines at most.
- Inside a function, only two kinds of comment, two lines at most:
  - the `// TF:` marker on our change to EA or VC code;
  - a trap warning, where changing the line would crash the game or corrupt state.
- Anything longer goes in a doc, and the comment names the doc by file name only
  (`docs/firestorm-design.md`), never a section or line.
- No personal names in code or comments. A port of third-party code may name the project
  it came from.
- No dates, history ("was / now / fixed / reverted"), test narration, restating the code,
  or apology. History goes in the commit message.
- rules.ini entries and script docstrings keep to two lines too. Reference values from the
  source game are data: `TS [RedEye2] Damage=33`.
- Change the code, change its comment in the same commit. Older comments are not a style
  to copy.

## Conventions
- C++ follows the repo's `.clang-format` (Vanilla Conquer's, clang-format 14). Format only
  the lines you changed (`git clang-format`); never reformat EA or VC lines. With Ubuntu's
  `clang-format-14` package, run `git-clang-format-14 --binary clang-format-14`.
- Naming follows the surrounding code: `Class::Method_Name`, `IsX` / `HasX` members, `TF_`
  on our free functions and globals. Python follows PEP 8.
- DRY within our code: use an existing helper before writing one, and two TF blocks doing
  the same job share a helper. EA and VC duplication stays as it is.
- The repo's own `min`/`max` (`jshell.h`) take ints: floats passed through them are
  truncated without a warning. Float code uses `std::min`/`std::max` or its own templates.
- git clang-format re-indents a whole anonymous namespace when an edit deletes lines at its top. Check the staged
  diff's size after formatting, and drop any re-indent of untouched lines.

## Player settings
- Every behaviour change from vanilla Red Alert, other than balance, content and bug fixes,
  ships with a switch on the Settings page (`docs/player-settings.md`), in the same branch.
- A bug fix never gets a switch, and a new switch waits on the maintainer's OK before it is built.
- New AI and unit behaviour branches from vanilla's code instead of replacing it, so the
  switch turning it off gives vanilla's behaviour exactly.
- A switch is on by default. A site asks `tf_settings.h` and never reads the file. Sim
  switches (AI, units, controls) follow the host in LAN; only a client-side choice is per player.

## Dead code
- No commented-out code and no `#if 0` blocks in our code. Delete it; git keeps it.
- When a feature goes, its helpers, statics, `tf_*.flag` checks and log files go in the
  same change. Before deleting, confirm no caller in `redalert/` and no reference in
  `scripts/`, data or docs.

## Diagnostics
- A diagnostic (log, probe, counter) compiles only under `#if TF_DEV_BUILD`, or
  `TF_BETA_BUILD` while its feature is in the beta (`docs/beta-channel.md`), so the public
  Workshop build has none.
- `#if TF_DEV_BUILD` above `#include "function.h"` is always false: `defines.h` sets it. Put
  dev-only includes after it.
- It lives only while its feature or bug is open, and is deleted in the branch that ships
  the feature or fixes the bug.
- It writes `Documents/CnCRemastered/tf_<topic>.log` and is rate-limited. Heavy work runs
  off the game thread. It never reads an object after `Take_Damage`: a kill deletes it.
- Dev toggles and flags (`TF_DEV_BUILD`, `tf_dev_off.flag`, any `#if` dev switch) change
  only with the maintainer's OK.

## Scripts
- Scripts live in the repo, never only in a scratch folder.
- `scripts/` holds tools. A doc, a build script or another script names each one, so its
  purpose can be found.
- Probes and previews for open work go in `scripts/probes/` and are deleted when that work
  ships or the bug is fixed, like diagnostics. A probe worth keeping moves to `scripts/`,
  and a doc names it.

## Docs
`docs/README.md` is the index and the rules: a status line under every title, what ships rather
than how it got there, no names or dated decisions. `scripts/docs_check.py` checks them.
Game-level findings go into the Field Manual first (`docs/README.md`, rule 7); TF's docs link to it.

## Review and testing
- Tests are written with the work, in the same branch. A new feature gets tests for every part that can be tested
  without a player, and a bug fix gets one that fails without the fix, wherever a test can catch it.
- `tests/tf/` holds TF's tests: unit tests for self-contained code, scenes for how units and buildings behave, and
  matches between computer players (`docs/testing.md`). The rest of `tests/` is Vanilla Conquer's.
- `scripts/run_tests.sh` passes before a branch merges. Looks, sound, controls and EA's launcher still need a play test.
- A review asks for a missing test where one could have been written.
- Every branch gets `/dev-code-review` before it merges to main, and each finding is fixed
  or answered.

## Commits
- One kind of change per commit: comments, dead code, or behaviour. Never mix a tidy-up
  with a behaviour change.
- Comment-only commits touch no code line (check the diff) and still build green.
- Parallel branches collide in `defines.h`, `bdata.cpp`, `udata.cpp`, `house.cpp`,
  `dllinterface.cpp` and `rules.ini`. Changes to those go in their own commits.
