# Power button

**Status:** Reference; ships in 6.0.0.
**Open:** with the switch off the button hides and leaves its gap in the row, as the scene is a loose file loaded
before any setting and no runtime lever moves its widgets; no EVA line answers a power-down.

Tiberian Sun's power toggle, on every faction's sidebar. The SIDEBAR page's POWER BUTTON switch turns it off
(`player-settings.md`).

## What the player sees
- A **Power** button in the row under the radar, between Sell and the map: Repair, Sell, Power, Map. TD's scene
  (GDI, Nod and both TS sides) narrows its four plates to a build tab's width and stands each over a tab, both rows
  spread evenly over the cameo grid and its scroll bar, with the power bar raised beside them to the crest's panel;
  RA's scene adds a fourth tile on RA's own plate, its bolt in embossed gold like Sell's dollar.
- Click it, then click your buildings one after another: the aim stays up between them. It lights while it
  aims; a right click or a second click on it puts the aim away.
- It greys out with Repair and Sell while the player has no buildings (the DLL's `SellBtnEnabled`).
- While it aims, the cursor is TS's power bolt over a building it can switch and TS's crossed bolt elsewhere.
- A building that draws power **powers down**: its drain goes back to the grid, and TS's power-off sign blinks over
  it, seen by its owner only. Clicking it again powers it back up.
- Buildings that make power, or draw none, ignore the click, and so do the ones TS keeps on (`TogglePower=no`,
  `TF_Power_Stays_On`):
  construction yards, refineries, silos, tech centers (and RA's), the Tiberium Waste Facility, the deployed Sensor
  Array, Tick Tank and Artillery, and the laser fence and Firestorm wall sections.

## What a powered-down building does
- It acts as a building without power: defences don't fire or turn, gates stand open, the laser fence, stealth and
  gap fields drop.
- It counts as missing for what it unlocks, until another one stands or it is powered back up: a radar takes the
  minimap with it, a barracks its infantry and the structures it unlocks.
- A factory builds nothing.
- It still holds its special, as in TS. While every building holding a powered special is powered down, the special
  is on hold: its charge pauses, a ready one can't fire (EVA: insufficient power) and the GPS waits to launch. All
  of it runs on when one powers up. An airfield's specials keep charging. The Firestorm field drops, and its charge
  restarts, unless a powered generator stands.
- A captured building arrives powered up for its new owner.

## How it works
- The button is a clone of the Map button in both loose HUD scenes, `TACTICAL_UI.BUI` and `RA_TACTICAL_UI.BUI`,
  written by `scripts/bui_hud_power_build.py` on textures from `scripts/power_button_art.py`. The TS sides' scenes
  are copies of TD's and carry it too (`ts-sidebar.md`).
- The launcher layer (`tf_launcher.cpp`) binds its click as the HUD binds Map's, and shows it by the switch at the
  first sync. A click aims the launcher's input as a spy-plane special (`SPC_TF_POWER`); the click on the map comes
  back through `Place_Special_Blast`. The cursor is TS's, chosen in the launcher (`launcher-vs-dll-ownership.md`).
- Each sync enables the button, and shows its disabled quad, from the DLL's `SellBtnEnabled` (`[ebp-0xD4]+0x45`), as
  ClientG does for Sell. ClientG ends an aim after sending its order (`0x168AE9D`, `0x168BB7E`); for the power
  button `Aim_Sent` skips that, so the aim lasts until a right click.
- `Place_Special_Blast` finds the house's building whose foundation takes in the cell and calls
  `BuildingClass::TF_Toggle_Power`, which `TF_Power_Toggles` gates by type and drain. `SPC_TF_POWER` is never granted, so no cameo shows.
- `IsPoweredDown` on the building. `TF_Drain` is what the building draws now, and every powered check asks
  `TF_Has_Power`. `Recalc_Attributes` counts a powered-down building in `DownBScan` and `DownBQuantity` rather than
  `ActiveBScan`, and `Who_Can_Build_Me` skips it.
- `Super_Weapon_Handler` grants specials from `Held_BScan` and `Has_Building_Held`, which count both, and
  `TF_Special_Hosts_Down` suspends the charge. `Place_Special_Blast` refuses a special on hold.
