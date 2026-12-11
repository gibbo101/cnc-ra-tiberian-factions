# Beta channel

**Status:** Design. Built, and the item is published Private as 3849742907 with 5.7.4 beta (TF Online,
compressed sprites), the build 5.8.0 releases.
**Open:** the owner's self-test of the published item; promoting it to Friends Only.

A second Workshop item, **Tiberian Factions BETA**, carries features to friends for testing before they reach
the public item. It is a lasting test bed: what it carries changes, the item stays.

## The item

- **Visibility.** Friends Only, always, so only the publisher's Steam friends can find and subscribe to it.
- **Name.** The Mods list shows **Tiberian Factions BETA** and keeps that name for good: the launcher knows a mod
  by its name and version, and the join check compares both, so a renamed beta looks like a different mod.
- **Version.** Always ahead of the public item: the beta carries the next release's number, so "Needs Tiberian
  Factions x.y.z" reads right and a beta never looks older than the release.
- **One at a time.** Two DLL mods can't run together, and the two would load the same front-end files, so
  testers untick the public mod while the beta is on. A new version unticks the beta; testers tick it again.
- **Between tests** the item stays on its last beta or is brought level with the public item, and its page says
  which.

## The TS-HD Assets beta

Art the beta needs before the public pack has it goes up as **Tiberian Sun HD Assets BETA**, its own Friends Only
item built from the same tree: `scripts/asset_pack_workshop.py --beta TS-HD-Assets` stages it to
`dist/asset-pack-uploads/TS-HD-Assets-BETA/` with its manifest `packs/TS-HD-Assets-BETA.json`. It keeps the public
pack's CCDATA marker, so the beta mod finds it; testers untick the public pack while it is on.

## The build

`package-for-workshop.sh --beta` runs the release packaging with three differences:

- it stages to `dist/beta-content/` and checks `tools/workshop-uploader/tf-beta.json` against EA's guidelines;
- the staged `ccmod.json` gets the beta's name and description;
- it builds with `TF_BETA_BUILD=1` (`redalert/tf_build.h`) as well as `TF_DEV_BUILD=0`, and writes no ModDB zips.

`TF_BETA_BUILD` keeps the logs of the features in test and nothing else: no dev cheats. Each log is rate-limited,
rolls over at launch, and goes when its feature reaches the public item. Today that is the online log,
`Documents/CnCRemastered/tf_online.log`, which moves to `tf_online.old.log` at launch once it passes 1 MB, and the
deploy key's `tf_deploy_key.log`, which moves to `tf_deploy_key.old.log` at every launch.
The beta's online version is its `ccmod.json` version with " beta" ("5.7.3 beta"), so beta players only see each
other's games as joinable.

## Publishing

As the main item (`workshop-publish-runbook.md`), with the beta's manifest:

```bash
./package-for-workshop.sh --beta
cd tools/workshop-uploader
dotnet run --no-build -- tf-beta.json "vX.Y.Z beta: what's in test"
```

The first upload creates the item and writes its id into `tf-beta.json`. Its page lists what's in test, how to
switch between it and the public mod, and which log to send.
