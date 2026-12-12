# The TS sidebar

**Status:** Design. TS GDI and TS Nod each load their own HUD scene: TD's layout on Tiberian Sun's sidebar art.
**Open:** the buttons, tabs and the power rail still draw TD's texture sets; the art is a classical upscale.

Each Tiberian Sun side gets its own HUD scene beside RA's and TD's: `TS_TACTICAL.BUI` for TS GDI, `TN_TACTICAL.BUI`
for TS Nod. Each keeps TD's layout and buttons (Repair, Sell, Power, Map; Buildings, Infantry, Vehicles,
Superweapons) and draws its side's own art.

## How it works
- **The scene is data.** `factions_build.py` names each side's scene in its entry's `TopLevelGUIListAlt`, as long as
  TD's name, so `FACTIONS.XML` keeps its size in `CONFIG.MEG`. A loose scene under a new name loads (the manual's
  [The launcher's data for the row](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/engine/adding-a-faction.md#the-launchers-data-for-the-row)).
- **Same widgets, so same behaviour.** `bui_hud_ts_build.py` copies the loose TD scene that `bui_hud_power_build.py`
  writes, power button included. The launcher binds HUD behaviour to widget names, so every button, tab and the
  crest patch (`radar-crest-ram-spike.md`) work unchanged.
- **Own art.** Each quad names its texture directly. The quads drawing `ui_sidebar_radarbg`, `_sellrepairbg` and
  `_buildbarbg` draw `tf_tsgdi_sidebar_*` or `tf_tsnod_sidebar_*` instead: loose textures `ts_sidebar_art.py` writes,
  each the size of the stock region it replaces.
- **Where the art comes from.** `ts_sidebar_art.py` reads each side's sidebar from the Tiberian Sun install
  (`SIDEC01.MIX` for GDI, `SIDEC02.MIX` for Nod, inside `TIBSUN.MIX`).
  - The radar panel is TS's open-radar frame, upscaled with Scale2x twice on its palette indices, then fitted with
    its ends kept in shape. The crest and the radar map draw on its empty screen.
  - The button strip and the build grid keep TD's shapes, which line up with the scene's buttons and cameo cells.
    Each pixel takes the TS sidebar colour of the same brightness rank, darkened so the cells match TS's cameo wells.
- **Not yet.** Buttons, tabs, the cameo frame and the power rail draw from texture sets that both scenes share.
  Giving them TS art needs new sets in `gui_texturesets_build.py`, as the power button's are.

## More sidebars
Every faction entry names its own scene, so a fourth or fifth sidebar (Red Alert 2's sides) is one more scene
file, its textures and the entry's scene name: a row in `SIDES` (`bui_hud_ts_build.py`), its entry in `TD_HUD` and
`TS_HUD` (`factions_build.py`), and an art source of its own, since `ts_sidebar_art.py` reads Tiberian Sun's MIX and
SHP names. The launcher caps the factions, not the scenes: a side needs a picker row, and the rows are the
countries' entries (`faction-select-identity.md`).

## Verified in play
- A TS GDI skirmish drew TS GDI's radar frame and camo grid; building from the sidebar, the Sell button and the
  tabs worked.
- A TS Nod skirmish drew TS Nod's own scene: its black and red radar frame under the Nod crest and a dark grid.
