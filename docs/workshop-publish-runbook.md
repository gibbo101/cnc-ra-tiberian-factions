# Steam Workshop publish runbook

**Status:** Reference. Publishing and updating the Workshop item and the asset packs.

How to publish or update `cnc-ra-tiberian-factions` on the Steam Workshop (App `1213210`).

The canonical tool is TF's own Linux-native uploader at `tools/workshop-uploader/`. No Wine, no Windows, no Deck needed.
It follows the SteamUGC sequence of EA's map editor (`SOURCECODE/CnCTDRAMapEditor/Utility/SteamworksUGC.cs` in the
game install), the one official publisher for this app that works.

The friends-only beta item is packaged with `./package-for-workshop.sh --beta` and published the same way with its
own manifest (`beta-channel.md`).

---

## Step 0 — RESTART STEAM (don't skip)

A Steam client that has been running a while hangs the upload silently at "preparing config" (Steam logs `Upload starting`, then nothing): see the field manual's [Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#traps), Traps.

`Steam → Exit` (a full exit, not closing the window), wait about 10 seconds for the background helpers to end,
relaunch and log in, and confirm Steam is up before continuing.

---

## Prerequisites (one-time)

- `.NET 8 SDK` on PATH. If you don't have it: `curl -sSL https://dot.net/v1/dotnet-install.sh | bash -s -- --channel 8.0 --install-dir "$HOME/.dotnet"`, then `export PATH="$HOME/.dotnet:$PATH"`.
- The uploader targets .NET 8; on a machine with only a newer .NET, run it with `DOTNET_ROLL_FORWARD=Major`.
- `tools/workshop-uploader/lib/Steamworks.NET.dll` and `tools/workshop-uploader/native/libsteam_api.so` — both extracted from the [Steamworks.NET Standalone release zip](https://github.com/rlabrecque/Steamworks.NET/releases/latest) (`OSX-Linux-x64/` folder). Do not use the NuGet `Steamworks.NET` package — ABI mismatch with current native lib.
- `tools/workshop-uploader/steam_appid.txt` containing the single line `1213210`.

---

## Per-release procedure

### 0. Get the release copy approved — BEFORE anything is published

The maintainer reviews and OKs the full public text first: the Workshop description changelog block, the
`CHANGELOG.md` section, and the GitHub release notes. Present the actual text, not a summary.

Check anything new in the release, a pack, a feature or a page, against EA's C&C modding guidelines
(`ea-modding-guidelines.md`): no C&C music files, the disclaimer at the top of every page, no EA logos in
promotion. The packagers run `scripts/ea_guidelines_check.py` and refuse a release that fails it.

Ask explicitly whether anything should stay **unannounced**. That is not derivable from the
CHANGELOG: easter eggs are meant to stay quiet, and some fixed surfaces are better left unmentioned.
The changelog is the engineering record, and players read it in the game: put what should stay quiet between
`<!-- repo only -->` marks (`whats-new.md`). The listing is the shopfront. Publishing first and
correcting after means editing a live public page, one re-upload per fix.

### 1. Prepare the release on main, in the main checkout

Package from the **main checkout**, not a worktree: two release files are gitignored and only the
main checkout is guaranteed to hold the current ones.

- **Version:** `resources/remaster_mods/Vanilla_RA/ccmod.json`, `version_high = X`,
  `version_low = Y*10 + Z` (5.0.0 is high 5, low 0). Update its `description` if the headline changed.
- **News:** the release's section in `resources/remaster_mods/Vanilla_RA/whatsnew.ini`, and in `scripts/pack_news/` for a
  pack that changed (`whats-new.md`); its text is approved with the rest. Left out, the update shows no news.
- **Copy:** the dated `## [X.Y.Z]` section in `CHANGELOG.md`, the one-line listing entry and any
  feature/limitation changes in `tools/workshop-uploader/workshop.json`'s description,
  `docs/moddb-page-copy.md`, and README.md ("Coming in the next release" folds into the feature list).
- **Gitignored inputs present:** the UI atlas
  `resources/remaster_mods/Vanilla_RA/Data/ART/TEXTURES/SRGB/MT_COMMANDBAR_COMMON.TGA` (regenerated
  by the front-end art scripts; compare its md5 with the copy last played) and the startup intro
  `Data/ART/MOVIES/RA/REDINTRO.BK2` (the packager refuses a cut that does not match
  `scripts/intro_work/REDINTRO.md5`), and the green stock screens' textures (`scripts/ui_green_textures.py` builds
  them; the packager refuses a set that doesn't match `scripts/ui_green_work/textures.md5`).
- **Asset packs clean:** `python3 scripts/asset_packs.py check` prints nothing.
- **Front-end screens open:** CHANGELOG, TIBERIAN FACTIONS ADD-ONS, TIBERIAN FACTIONS SETTINGS (every faction tab) and every
  Faction Encyclopedia tab, each entry's picture checked (TD art from the base game included), on the build being
  packaged.
- **Saves:** any enum growth since the last release (a new type, `MZONE_HOVER`, a widened
  `StructType` or `AnimType`) or a grown class (`BuildingClass::RallyPoint`; VC dropped CFE's
  padding) breaks saves made on an older build. That is accepted.
- **Docs closed out:** for each doc changed since the last tag (`git diff --stat vX.Y.Z -- docs/`),
  the text describes what ships and the status line names this release; finished work leaves
  `todo.md` and fixed bugs leave `known-issues.md`. `python3 scripts/docs_check.py` must pass; the
  packager runs it and stops on a failure (`docs/README.md` has the rules).
- **Field Manual:** for each line in this release's `CHANGELOG.md` entry, grep the Red Alert Remastered Modding
  Field Manual for the feature's name and update the "In Tiberian Factions" box on each page that mentions it.

### 2. Build and stage the release: `./package-for-workshop.sh`

The upload needs the mod in a named subfolder, `<workshop-item>/Vanilla_RA/ccmod.json`: see the field manual's [Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#traps), Upload a named subfolder.

```bash
./package-for-workshop.sh
```

It makes the release build itself (`TF_DEV_BUILD=0`: dev cheats compiled out; the fifth
faction ships), stages the mod folder from scratch (the mod's own tree, the asset packs, the DLL)
so files left in `build/` by earlier work cannot ship, builds the compressed sprite pack from the staged mod and
its required asset packs (`sprite-memory.md`), mirrors it into
`dist/workshop-content/Vanilla_RA` as a **real folder** (why: the field manual's Traps, Upload real files),
checks the intro and strips the DLL.

Check the staged package before going further:

```bash
P=dist/workshop-content/Vanilla_RA
grep -E '"version_(high|low)"' $P/ccmod.json             # the release version
strings -a $P/Data/RedAlert.dll | grep -c tf_dev_off.flag  # 0: no dev code
```

Every machine in a LAN test gets **this one package**: the DLL's md5 changes on every relink
(the PE timestamp), so two builds of the same source are not byte-identical.

### 3. Update `tools/workshop-uploader/workshop.json`

Schema (matches EA's original `.workshop.json` format so existing tutorials remain readable):

| Field | What to set |
|---|---|
| `publishedfileid` | Steam-allocated item ID. Leave empty for first publish — the tool calls `CreateItem` and persists the new ID back. |
| `contentfolder` | The folder that holds the named subfolder. Relative paths resolve from the JSON file's directory. `"../../dist/workshop-content"` is the canonical value. |
| `previewfile` | Path to preview JPG/PNG. < 1 MB. `""` or omitted = keep existing preview. |
| `visibility` | `0`=Public, `1`=Friends Only, `2`=Private, `3`=Unlisted. The mod's item is Public, so updates keep `0`. A **new** item (an asset pack) is created at `2` and promoted after a self-test. |
| `title` | Display title — keep consistent across versions. |
| `description` | Steam BBCode supported: `[b]…[/b]`, `[h2]…[/h2]`, `[list][*]…[/list]`, `[url=…]…[/url]`. |
| `tags` | Array. TF's are `RA`, `RedAlertMod`; the tags mods and maps use: the field manual's [Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#the-manifest), The manifest. |
| `metadata` | Leave `""`: the uploader writes the version from `ccmod.json` itself (`whats-new.md`). |

Change note is NOT persisted in JSON — passed on the command line per submission.

**Changelog heading style in the description:** underline is for **major** releases only.
`[b][u]Version 4.0.0[/u][/b]` for a major, `[b]Version 4.1.0[/b]` for a minor or patch. Getting
this wrong makes a point release read as a milestone in the listing.

**⚠️ The `description` field is capped at 8000 characters** (the field manual's
[Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#traps), Traps). Check before publishing:

```bash
python3 -c "import json;print(len(json.load(open('tools/workshop-uploader/workshop.json'))['description']))"
```

When a new version block pushes it over, collapse the oldest per-version changelog blocks to a one-line summary each; the listing already
links the full changelog on GitHub.

### 3b. (Optional) Refresh preview screenshot

Pull a fresh in-game shot from the Deck:

```bash
ssh deck@steamdeck "ls -t /home/deck/.steam/steam/userdata/*/760/remote/1213210/screenshots/*.jpg | head -1" \
  | xargs -I{} scp deck@steamdeck:{} tools/workshop-uploader/preview.jpg
```

Or omit (set `previewfile: ""`) to keep the existing preview unchanged.

### 4. Publish

```bash
cd tools/workshop-uploader
export PATH="$HOME/.dotnet:$PATH"
dotnet build  # if you've changed Program.cs; otherwise skip
dotnet run --no-build -- workshop.json "vX.Y.Z — one-line change summary"
```

Expected output:
```
submitting update...
  [    0s] preparing config
  [    1s] preparing content
  [    1s] uploading content
  [   20s] uploading content       100% 88.1 MB/88.1 MB
  [   21s] committing
SUCCESS — item NNNN updated.
```

Time scales with upload bandwidth. 89 MB takes ~21s on a ~50 Mbit upstream.

### 5. Verify

1. Visit `https://steamcommunity.com/sharedfiles/filedetails/?id=<itemid>` (logged into Steam).
2. Confirm File Size > 0, title/description render correctly, preview displays.
3. Subscribe via Steam and let it sync. Verify the mod folder appears at:
   - **Deck:** `/home/deck/.steam/steam/steamapps/compatdata/1213210/pfx/drive_c/users/steamuser/Documents/CnCRemastered/Mods/Red_Alert/<itemid>/`
4. Launch the game (on the Deck), enable the mod, smoke-test the headline feature.
5. For a new item, once the self-test passes: make it Public from the item's Owner Controls on the Workshop page (no need to re-run the uploader for a visibility-only change).

### 6. Tag, GitHub release, post-release bump

```bash
git tag vX.Y.Z && git push origin vX.Y.Z
(cd dist/workshop-content && zip -qr ../TiberianFactions-vX.Y.Z.zip Vanilla_RA)
gh release create vX.Y.Z dist/TiberianFactions-vX.Y.Z.zip --title "vX.Y.Z" --notes-file <the CHANGELOG section>
```

The zip has `Vanilla_RA/` at its root (ModDB links to it). Then bump the local `ccmod.json`
`version_low` by one patch so the working tree is always ahead of what is published.

---

## Asset packs

When a required pack's art changed, publish it with the same release: the mod's compressed sprite pack is
built from the staged pack, and a frame whose ZIP differs from it loads uncompressed (`sprite-memory.md`).

Each Workshop pack in `asset_packs.WORKSHOP` goes up as one item per game it is built for:
`<mod>` for Red Alert and `<mod>-TD` for Tiberian Dawn, because each game reads art only from its
own folder (`docs/asset-packs.md`).

```bash
python3 scripts/asset_pack_docs.py       # README.md and ccmod.json per source pack, from its contents
python3 scripts/asset_pack_workshop.py   # uploads, manifests and previews (one item: name it)
```

`asset_pack_workshop.py` builds each item with `scripts/workshop_packs.py` into
`dist/asset-pack-uploads/<Item>/<Item>/` (the named-subfolder layout, so it also shows in the
in-game mod list), writes `tools/workshop-uploader/packs/<Item>.json` with the item's README as
its BBCode description, and writes `tools/workshop-uploader/packs/<Item>.jpg` from the pack's
in-game shot in `resources/workshop-previews/<mod>.jpg`, or tiles its art when it has none. A
manifest that already exists keeps its `publishedfileid` and `visibility`; a new one starts
Private (`2`). The item's shape data, turret seats, frame layouts and file lists grow with the pack, so they
stay in the README in the item's folder and off the page. When a page would pass the Workshop's
8,000 characters, its long lists give their count.

Publish (Step 0 applies: restart Steam first):

```bash
cd tools/workshop-uploader
dotnet run --no-build -- packs/<Item>.json "v1.0.0: first release"
```

The first publish creates the item and writes its `publishedfileid` back into the manifest:
commit that. Self-test on the Deck (subscribe, check the files land), then make it Public from
the item's Owner Controls. A pack's own `ccmod.json` version follows the pack, not the mod.

The TS and RA2 Theatres add-ons go up the same way, from their builds (`ts-theatres.md`, `ra2-theatres.md`):

```bash
python3 scripts/theatres_workshop.py     # uploads, manifests and previews (one item: name it)
```

It refuses an add-on that isn't built or is older than its build scripts, stages it into
`dist/theatres-uploads/<Item>/<Item>/`, and writes the manifest and preview as above, the preview from
`resources/workshop-previews/<Item>.jpg`. Once an item is published, its `publishedfileid` also goes into
`PACKS` in `redalert/tf_launcher.cpp`, so the ADD-ONS screen can download it, and `TF_THEATRES` in
`redalert/defines.h` turns to 1, so the mod sees the add-ons at all.

---

## Troubleshooting

### Hang at "preparing config" with no progress

Did you restart Steam? Restart Steam.

If you definitely restarted Steam and still hang: kill the uploader (`pkill -9 -f WorkshopUploader`), then read Steam's log (`~/.local/share/Steam/logs/workshop_log.txt`) and check for a session on another device, as the field manual's [Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#traps), Read Steam's own log, describes.

### `Unable to load shared library 'steam_api'`

`tools/workshop-uploader/native/libsteam_api.so` missing or in the wrong place. Re-extract from the [Steamworks.NET Standalone zip](https://github.com/rlabrecque/Steamworks.NET/releases/latest), `OSX-Linux-x64/libsteam_api.so` → `tools/workshop-uploader/native/`. Rebuild.

### `EntryPointNotFoundException` on `SteamAPI_*` calls

Managed/native ABI mismatch. Make sure `tools/workshop-uploader/lib/Steamworks.NET.dll` is from the **same** standalone release as the `libsteam_api.so` in `native/`. Don't mix NuGet managed + standalone native.

### `m_bUserNeedsToAcceptWorkshopLegalAgreement` flag set on result

Accept the Workshop agreement: see the field manual's [Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#traps), Traps.

---

## Player crash reports

- **Triage as the field manual's [Crash triage](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/troubleshooting/crash-triage.md)
  describes:** ask for `<game install>/log/CrashLog.txt`.
- **A sim crash with a minidump:** `tools/dumpwalk.py <dmp> <RedAlert.dll>` prints the exception and
  the DLL return addresses on the faulting thread's stack.
- **A ClientG crash can still be ours** (the manual's Traps list the causes, and why a DLL reaches Direct3D only
  through the launcher). TF's does, through ClientG's own texture (`tf_launcher.cpp`: `GetDevice`,
  `UpdateSubresource`), and it patches ClientG's memory and code: the EVA cache patch writes into
  ClientG's heap (`td-audio-routing-recipe.md`).
- **There is no graphics or VRAM setting to offer.** `GAMECONSTANTS.XML` has none, and the
  mod's UI atlas is the same size as EA's (about 184 MB).
- **Workshop comments are capped at 1,000 characters.** Draft replies to fit.

---

## Don't-dos

- Don't re-create the item shell for an existing release — `publishedfileid` is allocated once per item.
- Don't pursue EA's `Uploader.exe` (the field manual's [Publishing to the Workshop from Linux](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/getting-started/publishing-to-the-workshop-from-linux.md#routes-that-dont-work), Routes that don't work). TF's tool is easier to diagnose.
- Don't commit `tools/workshop-uploader/preview.jpg` or per-release `workshop.json` if they contain machine-absolute paths or release-specific descriptions; prefer relative paths so the JSON is portable.

