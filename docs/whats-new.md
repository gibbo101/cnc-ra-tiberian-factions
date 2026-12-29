# What's New and Changelog screens

**Status:** Design; ships in 6.5.1, the newer version's changes and the download bar in 6.5.3. The mod's own update is proven
under Proton.
**Open:** an add-on's news and update in ClientG, and the update to Steam's own copy on Windows.

After an update, the main menu opens a WHAT'S NEW screen once: what changed in the mod and in each of its add-ons since
the player last looked, with a button to each one's Workshop page. The same screen opens when Steam has a newer version of
the mod or of a loaded add-on than the player's. MODS CHANGELOG, on the main menu, has every version's changes at any
time.

## The news file

`whatsnew.ini` sits in a mod's folder beside `ccmod.json`, as plain ASCII:

```ini
[News]
Id=TiberianFactions
Workshop=3729834253
Releases=6.5.0,6.1.1

[6.5.0]
Line1=99 co-op missions for two players, over LAN or online
```

- **Id** is what the player's record is kept under, so it never changes. The launcher's own mod ID can't do that job: it
  changes with every version.
- **Workshop** is the item to open. A folder Steam downloaded opens its own item instead, so the beta opens the beta's page.
- **Releases** lists the releases that have news, newest first, as `X.Y.Z` or `X.Y`. A release with nothing to tell is
  left out, and its update shows nothing.
- **Line1 to Line12** are the release's notes, wrapped at 54 characters. The text scrolls; past 200 lines it ends in "And
  more, on the Workshop page."

The mod's file is `resources/remaster_mods/Vanilla_RA/whatsnew.ini`. An asset pack's is
`scripts/pack_news/<pack>.ini`, which `scripts/workshop_packs.py` copies into the pack it builds, and writes there as
`changelog.txt` too, for the pack's page; a pack without one has no news. `scripts/whatsnew_check.py` checks them, and `package-for-workshop.sh` runs it.

## When it shows

`redalert/tf_whatsnew.cpp` picks the news; `News_Tick` in `redalert/tf_launcher.cpp` opens the screen once per start, when the
main menu is in front: a movie, a dialog or a page the player has already opened comes first.

- The last release seen is `[News] <Id>` in `tf_settings.ini` (`player-settings.md`), saved when the player closes the
  screen. A player who skipped releases sees every one since.
- Nobody's record exists the first time, so everyone sees the newest release once, new players included.
- An add-on met for the first time after that is recorded and not shown: installing one isn't an update.
- An add-on that is switched off shows only once it has been recorded, with SWITCHED OFF on its row and SWITCH IT ON, which
  opens the ADD-ONS screen at it. The launcher switches a mod off when its version changes (`pack-panel.md`).
- The mod itself is switched off by its own update too, so its news shows on the first start with it back on.

## A newer version

`redalert/tf_updates.cpp` asks Steam for the metadata of each loaded item's Workshop page, in one request that never makes
the menu wait. `tools/workshop-uploader` writes it at every upload: `version=high.low` from the content's `ccmod.json`, then
the newest releases of its `changelog.txt`, as many whole ones as fit in Steam's 5000 bytes, or the start of the newest
when it alone is longer. The version stays on the first
line: 6.5.1 and 6.5.2 read the first 255 bytes alone, and Steam cuts the rest off for them.

- The request goes out when the main menu is built. The screen opens once Steam has answered.
- Offline or signed out of Steam, nothing is asked, and the news still shows. An error, five seconds without an answer or
  a page with no version in its metadata all mean no message.
- An out-of-date item shows on every start until it is updated: the newer version on its row, and beside it the player's
  own version and the changes in every release above that the page has room for, then any news the player hasn't seen.
- An item whose version is above the page's, such as a development copy, shows nothing.
- The Workshop item is the one its folder was downloaded as, `Workshop` in its `whatsnew.ini`, or the one the ADD-ONS
  screen gets that pack from.

DOWNLOAD AND RESTART subscribes to every out-of-date item and asks Steam for it at once, as the ADD-ONS screen does
(`pack-panel.md`). Meanwhile a bar in the button's place shows the whole download, and each row its own part. When all have
arrived, the old versions are switched off in the launcher's mod list, the new ones on, and the game restarts. A copy that
didn't come from Steam is left where it is, switched off, and the Workshop's takes over.

An update to Steam's own copy replaces files the running game holds. The new version is switched on ahead of its arrival,
since the launcher's ID for it follows from its name and version, so it also loads when Steam can only finish after the
game closes. The screen says so when Steam has stopped downloading for 30 seconds, and carries on if it starts again.
A change on the ADD-ONS screen keeps the new version switched on; one on the launcher's own Mods page doesn't, and the
mod then has to be ticked again there.

Without Steam, from another store's copy of the game for one, neither the news nor the check runs.

## The changelog

MODS CHANGELOG is in the main menu's right-hand column, under TF SETTINGS (`TF_Changelog`,
`scripts/bui_mainmenu_pack_notice.py`). It opens a list of every release with its date, newest first,
and the selected one's changes beside it. It reads the mod folder alone, so it works offline and without Steam.

The text is `CHANGELOG.md`: staging a build (`scripts/stage_asset_packs.py`) writes it as `changelog.txt` beside
`ccmod.json` with `scripts/changelog_build.py`, and `redalert/tf_changelog.cpp` reads it. The script drops the Markdown
marks, wraps the lines at 54 characters, and stops the build on layout it can't show or a character it has no plain ASCII
for. A public package is refused while the newest release there isn't the version being shipped, with its date and notes
(`scripts/whatsnew_check.py --release`).

Players read this list, so what should stay quiet is kept out of it: `### Internal` sections, and anything between
`<!-- repo only -->` and `<!-- /repo only -->`. GitHub shows those words and hides the marks.

## The screens

`scripts/bui_whatsnew_build.py` writes `TF_WHATSNEW.BUI` and `TF_CHANGELOG.BUI` from the CAMPAIGNS page's frame, as the
ADD-ONS screen is (`pack-panel.md`). WHAT'S NEW has a row per updated mod or add-on on the left, five at most; CHANGELOG has
the page's own mission list there, in the encyclopedia's rows. The text on the right is one list row per line, in a copy of
the lobby's briefing list (`tf-online.md`) with rows of its own (`TF_NEWS_ROW.BUI`). WORKSHOP PAGE opens the Steam overlay,
or the player's browser when the overlay is off.
