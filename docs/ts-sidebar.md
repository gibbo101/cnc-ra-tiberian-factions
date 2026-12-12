# The TS sidebar

**Status:** Design. The TS sides load their own HUD scene, TD's on their own textures; the radar panel is a
placeholder.
**Open:** Tiberian Sun's own sidebar art, upscaled and fitted to the scene's buttons.

TS GDI and TS Nod get a third HUD scene, `TS_TACTICAL.BUI`, beside RA's and TD's. It keeps TD's layout and buttons
(Repair, Sell, Power, Map; Buildings, Infantry, Vehicles, Superweapons) and gets its own art.

## How it works
- **The scene is data.** `factions_build.py` names `Art/GUI/TS_Tactical.bui` in the TS entries'
  `TopLevelGUIListAlt` (as long as TD's name, so `FACTIONS.XML` keeps its size in `CONFIG.MEG`). The launcher loads a
  loose scene of any name; see the manual's [BUI screens](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/front-end/bui-screens.md).
- **Same widgets, so same behaviour.** `bui_hud_ts_build.py` copies the loose TD scene that `bui_hud_power_build.py`
  writes, power button included. The launcher binds HUD behaviour to widget names, so every button, tab and the
  crest patch (`radar-crest-ram-spike.md`) work unchanged.
- **Own art.** Each quad names its texture directly; `TEXTURES` in `bui_hud_ts_build.py` points the chrome quads at
  `TF_TS_SIDEBAR_*` textures that `ts_sidebar_art.py` writes loose, each the size of the stock region it replaces.
  Buttons draw from texture sets, which go in `gui_texturesets_build.py`, as the power button's do.

## More sidebars
Every faction entry names its own scene, so a fourth or fifth sidebar (Red Alert 2's sides) is one more scene
file, its textures and the entry's scene name. The launcher caps the factions, not the scenes: a side needs a
picker row, and the rows are the countries' entries (`faction-select-identity.md`).

## Verified in play
- A TS GDI skirmish drew the placeholder radar panel with the TS GDI crest; building from the sidebar, the Sell
  button and the tabs worked.
