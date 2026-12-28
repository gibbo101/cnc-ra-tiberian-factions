# The CAMPAIGNS page

**Status:** Reference. CAMPAIGNS on the main menu opens a campaign selector, and each campaign opens Mission Select
rebuilt as its own page. The mod's own missions play through the mission carrier.
**Open:** Continue and Start over in the bottom bar, greying Start on an empty tab, a ClientG category of TS Nod's own.

The stock Mission Select screen, rebuilt in data and steered by the DLL. ClientG still runs the
screen; the mod moves its widgets, repaints its art and hooks the few decisions that assume RA's
two sides. Addresses are ClientG.exe 1.153.745903 (`redalert/tf_launcher.cpp`). Each group of hooks checks its
sites first and is left off on any other build.

## What the player sees

- **CAMPAIGNS** on the main menu opens the selector: a row per campaign on the left; the picked one's logo,
  description and credit on the right.
- OPEN shows that campaign's page, titled with its name, in TD's green-on-gunmetal look: the mission list on the left;
  the mission's name, label, briefing, Introduction / Completion and difficulty on the right.
- Each page has a named tab per side and expansion, and opens on its first.
- Each mission row carries its faction's crest and a label (`GDI 1`, `Allies 3`, `Covert Ops 2`). Red Alert's own
  missions keep their stock labels.
- Saved games carry the campaign's name first (`Red Dust: Allies 3`), since every campaign numbers from one. The label
  is made when it is drawn, so older saves show it too.
- **Custom Missions** opens the page on ClientG's own custom list, with every tab hidden. No other page lists a
  player's downloaded missions.

## The campaigns

`CAMPAIGNS` in `redalert/tf_campaigns.cpp` lists them. A mission belongs to the campaign whose range its `<Mission>`
number falls in.

| Campaign | Tabs | `<Mission>` | Missions |
|---|---|---|---|
| Tiberian Factions | the six factions, under game banners | 1 to 99, house GDI or Nod | none yet: the selector and every tab read COMING SOON |
| Red Alert | Allies, Soviets, Counterstrike, Aftermath, Ants | 1 to 99, Red Alert's houses | the game's own 80 |
| Tiberian Dawn | GDI, Nod, Covert Ops, Special Ops, Funpark | 401 to 599 | 26 GDI, 25 Nod, 30 bonus, converted from the game's files |
| Red Dust | Allies, Soviets | 101 to 299 | 28 by TaxOwlbear, bundled with permission |
| Tiberian Dust | GDI | 301 to 399 | 5 by TaxOwlbear, bundled with permission |
| Custom Missions | none | none | the player's own |

Within a range, each side starts at the next hundred: Red Dust's Allies are 101 on, its Soviets 201 on. TD's bonus sets
sit at fixed places in each side's hundred (`BONUS_SETS` in `tf_campaigns.cpp`, `TD_CAMPAIGNS` in
`scripts/dust_campaigns.py`): change both together.

## Tabs

ClientG has six tab categories, and every page reuses them. `Mission_Tab` picks the category.

| Category | Tiberian Factions | Red Alert | Tiberian Dawn | Red Dust, Tiberian Dust |
|---|---|---|---|---|
| 6 | Allies | Allies | GDI | Allies; GDI |
| 7 | Soviets | Soviets | Nod | Soviets; none |
| 8 | GDI | Counterstrike | Covert Ops | none |
| 9 | Nod | Aftermath | Special Ops | none |
| 10 | TS GDI | Ants | Funpark | none |
| 11 | none | none | none | none (Custom Missions only) |

TS Nod's tab has no category left, so the DLL binds it (`TS_Nod_Tab_Click`): it opens TS GDI's and shows itself as the
open tab. TS Nod missions need a category of their own first.

The house is ClientG's ExternalFactionType: GDI 0, NOD 1, Jurassic 2, Spain 3, Greece 4, England 5,
France 6, USSR 7, Ukraine 8, Multi 9. GDI counts as an Allied side and Nod as a Soviet one.

## The launcher hooks

The stock code at each site is on the field manual's
[Custom campaigns](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/custom-campaigns.md#tabs-and-houses),
Tabs and houses.

| Where | What it does |
|---|---|
| Main menu binding `0x6B16FB` | CAMPAIGNS opens the selector, and OPEN runs the stock button's handler (`0x6B31D0`). |
| Tab sort `0x633597` | Files each mission onto the picked campaign's tab, or leaves it off the page. |
| Mission order `0x62D060` | Every page but Tiberian Factions' lists by side and number. |
| Tab switch `0x633E60` | Sets the page's title and tabs, and shows `TF_Coming_Soon` over an empty one. |
| Row style `0x632FFA` | Picks the row's crest group from the mission's house (stock: Allied-side or Soviet). |
| Row select `0x64E680` | Gives the added crest groups' buttons the selected look with the stock four. |
| Mission label `0x118D710` | GDI, Nod and bundled missions read `TEXT_TF_LABEL_*` plus their number. |
| Save labels `0x64CC8B`, `0x64DC8E`, `0x651970` | The load list, its details and the save box put the campaign's name first. |

Red Alert's own missions keep their rows, labels and launches.

## The mission carrier

The instance server only launches instances it knew at startup, so a new one lists but won't start. A `TF_<map>` instance
launches under the name of `MOBIUS_ALLIED_CAMPAIGN_1_MAP`, and the DLL plays the mod's own `CCDATA/<map>.INI`, handed
over in `Documents/CnCRemastered/tf_carrier_mission.txt`. If that file can't be written, the mission is refused with a
message.

- **Progress.** The medal and the next mission's unlock go to the mission's own instance.
- **Between missions.** A campaign's own map type replaces the stock one, so TD's play on TD's maps. A one-mission stage
  skips the map screen. The next mission starts as its own house's side.
- **Saves.** A save holds the carrier as its mission and the real one as its campaign mission; the load list and the load
  read the real one.
- **Refused launches.** A co-op map can't start from here or from Skirmish (`coop-missions-design.md`).
- **Credits.** Only a development build rolls the credits screen when a campaign ends.

In a mission whose file is named `TF*`, GoodGuy plays GDI in yellow, BadGuy plays Nod in TD's grey, and the Soviets are
orange.

## Adding missions

**A bundled campaign** comes from `scripts/dust_campaigns.py`: `CAMPAIGNS` for Red Dust and Tiberian Dust,
`TD_CAMPAIGNS` for TD's. It writes the maps, their instances, campaign files and text, and converts TD missions with
`td_sp_convert.py`. A new campaign also needs its entries in `tf_campaigns.cpp`, `PAGES` in `campaigns_screen.py`, its
`TEXT_TF_CAMPAIGN_<id>_*` rows in `ModText.csv` and a logo in `campaign_select_art.py`.

**A Tiberian Factions mission** is written by hand:

1. **The instance.** Add it to `scripts/campaigns_work/missions.xml`; `campaigns_instances.py` appends it to the loose
   `INSTANCES.XML` after every stock instance (why: the field manual's
   [Custom campaigns](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/maps-and-lobby/custom-campaigns.md#adding-a-mission-data-shows-it-but-launching-is-the-hard-part), Put it after its
   `Variant`). A misplaced instance's start markers log as `(0,0)`.

   ```xml
   <Instance Name="TF_TFGDI01" Variant="Mobius_Aftermath_Allied_Map_Base">
       <LocationNameTextID>TEXT_TF_GDI_1</LocationNameTextID>
       <MissionBriefingTextID network="client">TEXT_TF_GDI_1_DESC</MissionBriefingTextID>
       <Mission>1</Mission>
       <ExternalGameID>RedAlert</ExternalGameID>
       <House>GDI</House>
       <IsUnlockedAtStart>true</IsUnlockedAtStart>
       <ShowOnMissionSelect>true</ShowOnMissionSelect>
       <DefaultToLegacyGraphics>true</DefaultToLegacyGraphics>
   </Instance>
   ```

   | Tab | `Variant` | `<House>` |
   |---|---|---|
   | GDI | `Mobius_Aftermath_Allied_Map_Base` | `GDI` |
   | Nod | `Mobius_Aftermath_USSR_Map_Base` | `NOD` |
   | TS GDI | `Mobius_Ant_Map_Base` | `GDI` |

   `<Mission>` is the number in the label. A mission numbered 1 to 99 for one of Red Alert's houses lists on the Red
   Alert page, so the Allies and Soviets tabs need a number range of their own first. Only a campaign's first mission is
   `IsUnlockedAtStart`; the rest unlock through the campaign chain.
2. **The map.** `CCDATA/TFGDI01.INI`, the instance's name without its `TF_`. Its name starts `TF` so GoodGuy plays GDI.
3. **The text.** Add the name and briefing keys to `ModText.csv` (`"KEY",,,"English text",...`,
   matching the existing rows).
4. **The campaign.** A `ProgressiveCampaignTypeClass` listing the missions, and a `ProgressiveCampaignMissionTypeClass`
   for each naming its instance, with `MapStageUnlock` set to the next stage (`-1` ends it). They ship loose in
   `Data/XML/CAMPAIGNS/`, named in the two campaign manifests; `TF_DUST.XML` and `TF_DUST_MISSIONS.XML` are the
   pattern.
5. **Rebuild** with `scripts/campaigns_page_build.sh`.

A list of 30 missions on one tab lists and scrolls as the stock lists do; there is no cap.

## Adding a faction's row crest

A crest group is a hidden clone of the GDI group in the row file. One more needs:
`MOD_GROUPS` in `scripts/campaigns_rows.py` (group and button names fit 15 characters),
`ROWS` in `scripts/campaigns_row_art.py`, `ROW_SETS` in `scripts/gui_texturesets_build.py`, and
an `ExtraRowStyles` entry in `redalert/tf_launcher.cpp` naming the house and tab.

## Building it

`scripts/campaigns_page_build.sh` rebuilds the page from the stock copies in `scripts/campaigns_work/` and the game's
`TEXTURES_SRGB.MEG`. `build_config_meg.sh` builds the selector (`bui_campaign_select_build.py`,
`campaign_select_art.py`), the CAMPAIGNS text and the TS GDI texture set.

| Output (mod `Data/`) | Script |
|---|---|
| `ART/GUI/RA/RA_MISSIONSELECT.BUI` | `campaigns_screen.py` |
| `ART/GUI/RA/RA_MISSIONSELECT_LISTENTRY.BUI` | `campaigns_rows.py` |
| `RA_UI_MISSIONSELECT_BG*.DDS`, `RA_UI_MISSIONSELECT_SCANLINES_*.DDS` | `campaigns_backgrounds.py` |
| the briefing screen and `TF_UI_BRIEFING_BG.DDS` | `briefing_screen_build.py` |
| tab icons and crested rows in `MT_COMMANDBAR_COMMON.TGA` | `campaigns_atlas.py` |
| `TF_UI_MISSIONSELECT_ITEMLIST_TSGDI_*.DDS` | `campaigns_row_art.py` |
| `XML/INSTANCES.XML` | `campaigns_instances.py`, keeping the other scripts' marked blocks |

All of these ship loose, which overrides `CONFIG.MEG` at any size. The textures and the atlas are
gitignored; `scripts/campaigns_work/textures.md5` locks them, the build and
`package-for-workshop.sh` both check against it, and `campaigns_page_build.sh --lock` records new
art on purpose. The atlas painting runs on the existing atlas and can run again safely, so a
worktree builds from a copy of main's atlas. `scripts/bui_dump.py`
prints a screen file's widget tree.
