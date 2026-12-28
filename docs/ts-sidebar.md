# The TS sidebars and sidebar styles

**Status:** Design. TS GDI and TS Nod each have their own sidebar, and any faction can play on any of the four
sidebars (Settings, GENERAL > SIDEBAR STYLE), in skirmish and in missions. A mission's `<House>` picks whose setting
it follows.
**Open:** more styles (Red Alert 2, C&C 3, Red Alert 3).

Each Tiberian Sun side has its own HUD scene beside RA's and TD's: `TS_TACTICAL.BUI` for TS GDI, `TN_TACTICAL.BUI`
for TS Nod. Each keeps TD's layout and widgets (Repair, Sell, Power, Map; Buildings, Infantry, Vehicles,
Superweapons) and draws its side's own art: TS Nod black steel with red accents, TS GDI a tan plate with slate stone
buttons and gold-on-slate tabs.

## The scenes
- **Same widgets, so same behaviour.** `bui_hud_ts_build.py` copies the loose TD scene that `bui_hud_power_build.py`
  writes, power button included. The launcher binds HUD behaviour to widget names, so every button and tab works
  unchanged.
- **Own controls.** Each side (`OWN_CONTROLS`) names its own texture sets (`ts_sets` in
  `gui_texturesets_build.py`), its own copies of the tab and power bar scenes, its own credits and tab-progress
  colours, its own power pips and its own header button places. The radar and action buttons are placed by the
  scene's rects.
- **Two rects the launcher ignores.** It places the build tabs and the credits number itself, whatever
  `BuildTabButtons_Group` and `Credits_Text` say. The tab plates move inside each side's tab scene (`tab_plate`),
  and the art framing the credits sits where the number prints (the manual's
  [Traps](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/front-end/bui-screens.md#traps)).
- **Tab icons and crest.** The launcher names the tab icons in code, so the DLL rewrites their prefix
  (`TF_Patch_ClientG_Tab_Prefix`: `TF_TN_` and `TF_TG_`). The radar crest is the crest patch
  (`radar-crest-ram-spike.md`).

## The art
- `ts_sidebar_art.py` draws both sides' sidebars in vector at the scenes' native sizes, one theme each (`THEMES`),
  and writes every texture they name as committed DDS. Run it by hand after changing it.
- Its helpers: `sidebar_hd_frame.py` (supersampled masks, bevels, brushed metal, plates), `sidebar_hd_pieces.py`
  (rivets and clamps) and `sidebar_hd_wear.py` (battle wear: grit, scratches, chips, dents, grime; painted metal).
  Icons, pips and the build grid are never worn.
- `ts_sidebar_mockup.py` composes a side's whole bar from those textures, clean beside worn, for review before a
  deploy.

## Sidebar styles
Settings, GENERAL > SIDEBAR STYLE: each faction's tab picks RED ALERT, TIBERIAN DAWN, TIBERIAN SUN GDI or
TIBERIAN SUN NOD, its own by default. The choice is saved in `tf_settings.ini` (`[SidebarStyle]`, keys `ALLIES`,
`SOVIETS`, `GDI`, `NOD`, `TSGDI`, `TSNOD`, values `RA`, `TD`, `TSGDI`, `TSNOD`) and stays on each machine, LAN games
included. The method is on the manual's
[Letting the player pick each faction's sidebar](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/clientg-ram/letting-players-pick-the-sidebar.md).
- `factions_build.py` (`SPELLINGS`, `STYLE`) spells each country's alternate scene name with its faction's own case
  of `Art/GUI/`, and points RA's countries at `RA_TACTICAL.BUI`, a copy of RA's scene that
  `bui_hud_power_build.py` writes under a name as long as TD's.
- `tf_sidebar_theme.cpp` runs in ClientG: a worker finds those names in the faction records and writes each
  faction's chosen scene, at start-up and on every change. The style reaches the next match.
- The tab icons follow the style; the crest follows the faction.

Without a current TS-HD-Assets add-on the TS GDI and TS Nod sidebars aren't offered: their rows are hidden, the TS
factions' tabs show a link to ADD-ONS instead of rows, and a faction saved on a TS sidebar plays its own. The saved
choice stays and returns with the add-on.

## More styles
A new style is a scene with its textures, a 15-character scene file name (`SCENES`), a row in `TFSidebarStyle`
and `STYLE_CHOICES` (the Settings page shows up to five), and a tab-icon prefix. A new side of its own is a scene
row in `SIDES` and `OWN_CONTROLS` (`bui_hud_ts_build.py`) and its entry in `TD_HUD` and `TS_HUD`
(`factions_build.py`); the launcher caps the factions, not the scenes (`faction-select-identity.md`).

## Verified in play
- TS GDI and TS Nod skirmishes on their own sidebars: building, Repair, Sell, Power, the radar button, the tabs and
  the power pips all work.
- Styles on the Steam Deck: TS GDI on TS Nod's sidebar, TS Nod and GDI on RA's, Allies on TS Nod's, each with its own
  crest and the style's tab icons.
