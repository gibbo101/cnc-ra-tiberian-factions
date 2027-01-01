# Co-op missions

**Status:** Reference. A LAN match on a map flagged `[Basic] IsCoopMode=yes` plays the map as a campaign mission for
its human players, who win and lose together. The 41 Blue Alert missions and the 58 Tiberian Dawn
co-op missions ship on the LAN lobby's Co-op tab.
**Open:** the CnCNet lobby's lock; the lobby lock for a co-op map subscribed from the Workshop.

The flag follows the convention co-op map packs for Red Alert already use. A map without it plays exactly as
before. Co-op maps come two ways:

- **Bundled:** Blue Alert v2.2, shipped by permission with the author's maps on TF's faction buildings, lists as `Blue
  Alert: Allies 01` to `Soviets 14` and the expansions' twelve by name. In the LAN lobby, which CnCNet games use too,
  they have the Co-op tab to themselves, beside Official, under a header per campaign (Allied, Soviet, Expansion), in
  campaign order whatever the sort; the Official tab keeps the skirmish maps. A host whose selected map is a co-op map
  opens on the Co-op tab. `scripts/bui_online_build.py` adds the tab, a copy of the Official tab, to the lobby and to
  the LAN Join screen, where it is greyed out like Official and Custom, and the DLL's `BundledGroups` table names each
  campaign's first entry. The lobby screen ships the tab hidden and the DLL shows it once it has patched the list; on
  a launcher build it doesn't know, the tab stays hidden and the maps sort in with the Official list's. The Skirmish
  lobby's map list leaves them out, and opens on Keep off the Grass when the last map picked was one of them. The
  entries are 3001 to 3041, played as `CCDATA/TFBA<n>.INI` through the skirmish carrier (`td-base-art.md`), each with
  its own thumbnail, the map's briefing as its description, and a start cell per seat in its preview data, since the
  lobby counts distinct start cells as seats. `scripts/coop_official_maps.py` writes the maps, entries, preview data,
  text and thumbnails from the pack's `.mpr` files; the thumbnails are rendered by `cnc-map-editor`'s CLI. First its
  houses are fitted to TF's: GoodGuy, BadGuy, Germany and France play GDI, Nod, TS GDI and TS Nod in Tiberian
  Factions, so one that fields an Allied or Soviet force trades names with a house of that side that fields none,
  everywhere the map names it (its section, its objects' owners, `Allies=` and `Player=` lines, and the team types
  and triggers that name a house by number). Each map is written with Tiberian Factions' own construction yards, war
  factories, helipads and MCVs (`scripts/coop_faction_types.py`): a map house gets its country's side's, the players
  their campaign's side's, and each player's section gains a `Side=` line. Its objects, base lists, team types and
  the build events that name a building or unit type by number change; a building-exists event keeps the stock
  number, since each faction type sets its stock type's bit in the 32-bit mask that event tests. Every other line
  stays as the pack ships it, apart from the renamed houses.
- **Bundled, Tiberian Dawn:** the TD co-op pack, shipped by permission, lists as entries 4001 to 4058 under its own
  headers (GDI, Nod, Covert Operations, Special Operations, Funpark), played as `CCDATA/TFTC<n>.INI`.
  `scripts/td_coop_maps.py` converts each classic TD map with `td_coop_convert.py`, which adds a Win and Lose rule, and
  writes it through the same `write_pack`; thumbnails are drawn from TD's classic theatre art. Each map's `[Basic]
  BriefingTextID=` names its original mission's briefing in the game's own text, matched by the terrain the map keeps,
  so the briefing shows without the mod carrying the text.
- **A player's own co-op map:** a player copies a co-op map into `Documents/CnCRemastered/Local_Custom_Maps/Red_Alert/`
  (or `Custom_Maps/`) and picks it from the LAN lobby's Custom tab, where it plays as a co-op mission with the same
  lobby rules; the Co-op tab lists only the mod's maps and hides User Maps. Skirmish, Load and Restart refuse any
  co-op map with "Co-op missions are played in the LAN lobby, with a human in every seat."

## The match (`tf_coop.cpp`)

`TF_Coop_Read` notes the flag when the scenario's houses are read; `TF_Coop_Clear` forgets it with the scenario.
`TF_Scripted()` is true in the campaign and in a co-op mission, and the single-player gates that make a map's
script run ask it instead of `Session.Type == GAME_NORMAL`.

- **Seats.** The humans play the map's Multi houses by lobby slot: the host Multi1, the first joiner Multi2 and
  on (`TF_Coop_Seat_Keys`, which reads the host's LAN lobby). If the lobby can't be read, the humans take the
  seats in lobby colour order. Lobby AI players are defeated at start.
- **Starting forces.** No MCV or starting units: the map places them or sends them in. A Multi house's
  `Credits=` and `TechLevel=` come from the map when its section sets them, else from the lobby. Map houses
  without a `TechLevel=` take the lobby's.
- **Tech tree.** Skirmish's, from the faction yards the map gives (see Bundled above); a map with the stock yard
  leaves its player nothing to build. The map houses can build everything, as a campaign's do.
- **Teams.** The humans are allied with each other. A map house's `Allies=` line keeps the Multi houses it names,
  which the stock owner list drops in multiplayer.
- **As the original.** Villagers are friendly or fair game as the mission's single-player original has them. A
  player's Temple of Nod arms one missile per mission after TD's 14-minute charge, at the campaign's strength, and a
  computer's fires only when a trigger says so. The single-player missions play the same missile.
- **The script.** The map houses build their team types' units, the briefing text shows at start, and civilian
  evacuation follows the map's `EnableEvac=`.
- **Who plays what.** An action aimed at the player (text, speech, sound, reveals, shroud) runs once for each human
  (`TF_Coop_Each_Human`). An object's discovery events fire the first time any human sees it, once.
  Messages are keyed per player, so each human sees each message.
  An entry trigger that names one player fires for any human's units, except one that needs two players who are
  both still playing to enter.
- **Winning and losing.** A Win action makes the humans win when the house it names is a human or allied with
  one, and lose otherwise; a Lose action the reverse, and every human loses together. The map's triggers decide
  defeat: neither losing every building nor having no units left knocks a player out. A trigger on a human's forces
  being destroyed ignores civilians, village buildings, TD's gunboat and ships not yet on the map
  (`TF_Coop_Wiped_Out`). A player who quits leaves their forces idle and the mission goes on.
- **Rules.** The campaign's, whatever the lobby set: ore grows and spreads at the rules' rate, the shroud doesn't
  grow back, the MCV redeploys as the rules say, superweapons are on, modern balance is off, the game type is the
  standard one, and no crate appears (random and truck crates are off, and the stock game never places a map's own
  crates in multiplayer). Game speed is the lobby's, and so are credits and tech level where a player's
  section leaves them out.
- **Settings.** The AI switches are ignored, as in a campaign mission (`player-settings.md`): the map houses pick
  targets, hunt and aim superweapons as the campaign's do, however the map was started.

## The lobby (`tf_coop_lobby.cpp`)

The joiner's launcher draws every unit in its own lobby colours, so colours are settled in the lobby rather than in
the DLL. Inside ClientG, a 250 ms timer on the launcher's UI thread watches the LAN lobby; the locks on players'
records run only on the host's. While its selected map is a co-op map:

- each human shows team 1 and the side the map gives their Multi house: its `Side=` line, else Allies when the
  map houses its `Allies=` line names are Allied and Soviet when they are Soviet, else the player's own pick;
- each human keeps the colour they pick unless another human or an enemy map house wears it, and then takes their
  seat's colour (Multi1 yellow, Multi2 cyan, Multi3 red and on, Red Alert's house table) or the first free one. An
  enemy is a map house that owns an object or a team type, that no seat's `Allies=` line names and whose own
  `Allies=` line names no seat;
- an AI on a human's colour moves to a free one;
- for host and joiners alike, the game mode and every rule but Game Speed are hidden, keeping Credits and Tech
  Level where a player's section leaves them out (see Rules above); the team pickers are greyed out, and the faction
  pickers too when the map gives every seat its side;
- any other pick is undone at the next tick and the lobby is sent again, without unreadying the joiners;
- Start works only when humans fill every seat the map has (its `Multi` sections) and no AI is in the lobby, all
  on one team, which the launcher otherwise refuses.

The lobby's layout is in `tf_lobby_layout.h`, shared with the DLL's lobby reads; each patched site is checked
against ClientG 1.153's own bytes first and left alone on any other build. On a skirmish map nothing is touched,
and the launcher's two-team rule is back.

The host reads the selected map from its own copy: a bundled entry from the mod's `CCDATA`, by the upper-cased
entry name the lobby holds, or a custom map from the two custom map folders. A co-op map from a Workshop
subscription isn't read, so it isn't refused or locked, and plays as a co-op mission once started.

## The briefing

In a co-op lobby, the right-hand details panel (map, mode, players, climate, size) gives way to the map's briefing in
a scrolling list, for the host and joiners alike; any other map brings the details back. A bundled map shows the game
text its `BriefingTextID` names, then its lobby description; any other map shows its `[Briefing]` lines. In the
match, the pause menu shows the campaign briefing panel that multiplayer hides, with the map's title and the same
briefing, for every human.

## The launcher's own co-op campaign

ClientG holds a cut co-op campaign mode: code with no content (the field manual's
[What the launcher owns](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/engine/what-the-launcher-owns.md#the-walls-and-the-way-through),
the co-op campaign row). Its hosting runs through EA's online coordinator and mods play over LAN, so a working
co-op button would start an unmodded match. TF's co-op missions don't use it.

## Authoring

A co-op map is a multiplayer map (`SoloMission=false`, a start waypoint per human) with `IsCoopMode=yes` in
`[Basic]`, its enemy houses, team types and triggers, and Win and Lose actions. Both `cnc-map-editor/` and Mobius
write triggers into any map; the flag is added by hand. Bases use the faction types (`AFACT`, `SFACT`, `AWEAP`,
`SWEAP`, `AHPAD`, `SHPAD`, `AMCV`, `SMCV`, and TD's `TDGFACT`, `TDNFACT`, `TDGHPAD`, `TDNHPAD`, `TDGMCV`, `TDNMCV`), and
`[MultiN] Side=Allies`, `Soviet`, `GDI` or `Nod` sets each player's side; `scripts/coop_faction_types.py` converts a
map built with the stock ones. Of TD's story characters, Dr. Moebius is ported (`TDMOEBIUS`); Delphi and Dr. Chan
aren't, but would suit escort and rescue objectives in GDI or Nod missions.

`HarvestBoost=yes` in a house's section pays that house 708 credits a bail, as Tiberian Dawn's campaign does, while the
computer plays it. It works in campaign and co-op missions, for any side and resource.

The TD co-op pack places TD types that nothing builds: Dr. Moebius, the four dinosaurs (`TDTRIC`, `TDTREX`, `TDRAPT`,
`TDSTEG`) and the oil tanker (`TDARCO`). Their HD art comes from `bundle_unit.py`, the same way for each unit:

```
scripts/bundle_unit.py MOEBIUS TDMOEBIUS --tileset-donor E1 --build-icon BuildIcon_RA_E1 \
    --text-name TEXT_UNIT_TITLE_MOEBIUS --text-desc TEXT_UNIT_MOEBIUS_DESC
```

then `scripts/dedupe_tileset_frames.py`, which drops the duplicate frame in Dr. Moebius's tileset that the packager
refuses. The oil tanker comes from `bundle_assets.py`, with no buildup, since TD ships none:

```
scripts/bundle_assets.py TDARCO --td-asset ARCO --no-make --text-name TEXT_UNIT_TITLE_ARCO \
    --text-desc TEXT_UNIT_CIVILIAN_DESC --build-icon BuildIcon_RA_E1
```

## Cross-references
- `gdi-nod-campaign-story.md`: the planned GDI and Nod campaign.
- `launcher-vs-dll-ownership.md`: the launcher and DLL boundary.
- `lobby-difficulty-ram-spike.md`: how the lobby's player records were found.
