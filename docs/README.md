# Docs

**Status:** Reference. The index of every doc in this folder, and the rules they are written to.

Start with `td-port-playbook.md` for any port, `launcher-vs-dll-ownership.md` before calling a
launcher behaviour impossible, `launcher-render-contracts.md` before shipping art, and `todo.md` /
`known-issues.md` for what is open.

Game-level facts (engine, launcher, data formats, ClientG) live in the Red Alert Remastered Modding Field Manual; these docs keep TF's own design and link there.

## Rules

1. **Four kinds.** Every doc is one of:
   - **Reference**: how something works as it ships.
   - **Design**: planned or partly built.
   - **Parked**: taken out of the mod, kept for revival.
   - **Tracker**: `todo.md` and `known-issues.md`.
2. **A status line under the title.** The first line under the `#` title is
   `**Status:** <kind>`, then what ships and since which release. An optional `**Open:**` line
   lists what is left. Update both whenever the doc's subject changes.
3. **Write what ships, not how it got there.** No session diaries, handover docs or blocks telling
   the next session where to resume. When something turns out wrong, rewrite or delete the text; don't append a correction.
   The history is in git.
4. **State decisions, not who made them or when.** No personal names, no "decided on <date>".
5. **Links:** a doc is cited as `` `<name>.md` `` and must exist. No links into Claude's memory files and no star markers.
6. **Trackers stay short.** `todo.md` stays under 300 lines: finished work is deleted once its
   lessons are in a topic doc. A fixed bug is deleted from `known-issues.md`.
7. **Close out the docs:**
   - **At a branch merge**, update every doc the branch's work touches.
   - **At a release**, review each doc changed since the last tag
     (`git diff --stat vX.Y.Z -- docs/`), and check that its status line names the release.
   - **A game-level finding** (true for any Remastered mod, not just TF) goes into the Red Alert
     Remastered Modding Field Manual first, written for strangers with nothing private; the TF doc
     links to it.
   - **When a change alters what TF does with a technique**, update that manual page's "In Tiberian
     Factions" box in the same piece of work.
8. **Every doc is listed below.** Subfolders hold data and are not checked.

`scripts/docs_check.py` enforces rules 2, 4, 5, 6 and 8, plus resume blocks and correction
sections, and `package-for-workshop.sh` runs it.

## Index

### Trackers
- `todo.md` — open work and the backlog.
- `known-issues.md` — open bugs and player-facing limitations.
- `code-tidy.md` — the code hygiene plan: the dead-code pass, comments left in branch ranges, phase 2.
- `testing.md` — the unit tests, scenes and AI matches: running them, adding to them, and checking a change leaves play alone.

### Porting TD units and buildings
- `td-port-playbook.md` — read first: architecture, recipe, every trap so far.
- `td-building-separation-recipe.md` — a TD building as its own `STRUCT_TDxxxx` type.
- `td-infantry-port-recipe.md` — the infantry pipeline.
- `td-vehicle-port-recipe.md` — the vehicle pipeline.
- `catalogue.md` — TD-source stats, wiring and footprints for every TD building, and TF's build times.
- `naval-and-air-units.md` — GDI and Nod fleets, the A-10, the support powers, 3D ship art.
- `cargo-plane-port.md` — the Nod Airstrip's cargo-plane delivery.
- `td-atwr-deep-dive.md` — the Advanced Guard Tower.
- `td-sam-deep-dive.md` — the SAM site.
- `td-obli-verification.md` — the Obelisk of Light.
- `td-gtwr-gun-verification.md` — the Guard Tower and Gun Turret.
- `td-tier1-verification.md` — power plants, barracks, silo.
- `td-mlrs-deep-dive.md` — the MLRS and SSM Launcher.
- `td-attack-heli-deep-dive.md` — the Orca and Apache.

### Tiberian Sun and other eras
- `ts-gdi-faction.md` — TS GDI as the fifth faction; TS Nod and the multi-era ceiling.
- `ts-gdi-tree-plan.md` — every TS GDI entity, the engine facts and the open queue.
- `ts-nod-faction.md` — TS Nod as the sixth faction: decisions, phases and the sign-off checklist.
- `ts-map-format.md` — what a TS map stores, what the game works out from it at load, and the editor and importer.
- `theatres-ra-style.md` — the TS and RA2 maps rebuilt as flat RA maps on a real tileset: why, the decisions, the plan.
- `ts-theatres.md` — TS's theatres and maps on RA's grid: the converter, height, the art routes, the tileset memory test.
- `ra2-theatres.md` — RA2's multiplayer maps through the same converter: YR's install, ore and gems, the RA2 Theatres add-on.
- `ts-asset-import-spike.md` — the TS asset pipeline: extraction, voxel renders, SHPs.
- `emp-cannon-design.md` — the EMP Pulse Cannon.
- `firestorm-design.md` — the Firestorm Defense.
- `subterranean-design.md` — the subterranean units.
- `stealth-generator-spec.md` — the Nod Stealth Generator.
- `stealth-see-through.md` — cloaked objects drawn see-through for their own side.
- `range-rings.md` — dotted rings for the reach of defences, fields and sensors, shown to their owner.
- `power-button.md` — TS's power toggle on every sidebar: a powered-down building frees its power and counts as missing.
- `cnc3-to-remastered-sprites.md` — C&C3 units as HD sprites.
- `cnc3-railgun-beam.md` — C&C3's railgun shot on the railguns (the Mammoth Mk. II, the Ghost Stalker).
- `asset-packs.md` — the TS, RA2 and C&C3 asset packs.
- `pack-panel.md` — the ADD-ONS screen, the main menu's add-ons notice, the lobby's TS GDI row and the Load Game check.
- `whats-new.md` — the WHAT'S NEW screen after an update and the CHANGELOG screen: their text, when they show, the links.
- `encyclopedia.md` — the FACTION ENCYCLOPEDIA: faction tabs, live stats, manual descriptions, in-game pictures.

### Art and rendering
- `launcher-render-contracts.md` — how the launcher draws art; house rules for TS art.
- `td-base-art.md` — reading TD art from the base game's MEG instead of shipping copies.
- `cameo-dds.md` — sidebar cameos as DXT1 DDS, and why the badges stay baked.
- `sprite-memory.md` — video memory: sprites as ZIPs and why not DDS, the UI atlas as DDS, the always-on splash preload, compressed sprites (BC7).
- `td-tile-hd-loose-art-investigation.md` — what loose art can add to terrain templates in HD.
- `classic-mode-palette-remap.md` — classic graphics mode, locked out.
- `tiberium-ecosystem.md` — Tiberium, blossom trees, infantry damage and Visceroids.
- `building-smoke.md` — the smoke over power plants and refineries.

### Audio
- `td-audio-routing-recipe.md` — routing a sound from the DLL to the launcher; sample formats; the launcher's own EVA lines by faction.
- `building-sound-routing.md` — TD building, credit and UI sounds for GDI and Nod.
- `skirmish-music.md` — skirmish, jukebox and menu music: the playlists, music by faction, the imported tracks.
- `ea-modding-guidelines.md` — EA's C&C modding guidelines: what they forbid, the required disclaimer, and the check the packagers run.
- `music-import.md` — Tiberian Sun's and Red Alert 2's soundtracks converted from the player's own copies, replacing the TS-Music pack.

### Launcher and front end
- `launcher-vs-dll-ownership.md` — the launcher/DLL boundary map.
- `own-client-design.md` — a client of our own that replaces ClientG: the hand-off, requirements, risks and first spikes.
- `config-meg-mod-delivery.md` — the mod's own CONFIG.MEG.
- `config-meg-lever-audit.md` — CONFIG.MEG data levers: in use, untried, dead.
- `bui-front-end-modding.md` — editing the `.bui` screens.
- `ui-atlas-modding.md` — the UI atlas.
- `faction-select-identity.md` — the lobby picker, HUD scenes and `ModText.csv` names.
- `ts-sidebar.md` — the TS sides' own sidebars and the per-faction sidebar styles.
- `radar-crest-ram-spike.md` — the per-faction radar crest.
- `main-menu-restyle-guide.md` — the main-menu restyle, written for other modders.
- `lobby-difficulty-ram-spike.md` — reading lobby difficulty from ClientG.
- `lobby-ambiguity-findings.md` — telling a stale lobby copy from the live one.
- `lobby-colours.md` — a joiner taking an AI's colour in a LAN or TF Online lobby.
- `lan-over-internet.md` — the LAN lobby protocol, and carrying it to players on other networks.
- `tf-online.md` — the mod's own online play: a public Steam lobby per game, carried by Steam's relay.
- `megamaps.md` — maps up to 255x255 on a 256x256 grid: the launcher contract, file formats and limits.
- `mix-file-format.md` — the MIX and MEG formats and tools.

### AI, pathfinding and economy
- `ai-upgrade-plan.md` — the AI milestone: what shipped and what is left.
- `ai-improvements.md` — the AI problem inventory: the stock skirmish AI's gaps and what TF does about each.
- `path-failure-livelock-design.md` — units retrying a doomed path.
- `chokepoint-reservation-design.md` — vehicles meeting in a one-cell gap: give-way and corridor claims.
- `harvester-recovery-design.md` — harvesters stuck in walled fields.
- `harvester-docking-rework-plan.md` — harvester docking across factions.
- `cfe-port-plan.md` — the CFE Patch Redux features ported.

### Balance
- `balance-deep-dive.md` — the stat audit and the playtest log.
- `game-rules.md` — the in-game editor for unit values and match rules, and `tf_rules.ini`.
- `player-settings.md` — switches for every non-balance behaviour change, and `tf_settings.ini`.

### Maps, campaign and co-op
- `official-map-hybrids.md` — official maps as Tiberium/Ore hybrids.
- `official-map-hybrids-list.md` — the generated list of every map.
- `campaigns-page.md` — the campaign selector and the CAMPAIGNS page: tabs, bundled campaigns, the mission carrier, saves, adding missions.
- `campaign-tabs-research.md` — the Mission Select pipeline and hijacked slots.
- `gdi-nod-campaign-story.md` — the GDI and Nod campaign story.
- `coop-missions-design.md` — co-op missions.

### Release
- `workshop-publish-runbook.md` — publishing the Workshop item and the asset packs.
- `beta-channel.md` — the friends-only beta item: how it's built, named and published.
- `moddb-page-copy.md` — the ModDB page text.
