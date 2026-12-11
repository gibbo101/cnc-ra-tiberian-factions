# Power button

**Status:** Reference; ships in 6.0.0.
**Open:** powering down a superweapon's building removes its special and loses the charge, where TS only pauses it;
a TS-style sidebar button needs the launcher to bind a new HUD button, so the control is a special-tab cameo.

Tiberian Sun's power toggle, on every faction's sidebar. The SIDEBAR page's POWER BUTTON switch turns it off
(`player-settings.md`).

## What the player sees
- A **Power** cameo in the special tab from the start of a match, held until the player is defeated. It never
  charges: click it, then click one of your buildings.
- A building that draws power **powers down**: its drain goes back to the grid, and TS's power-off sign blinks over
  it, seen by its owner only. Clicking it again powers it back up.
- Buildings that make power, or draw none, ignore the click.

## What a powered-down building does
- It acts as a building without power: defences don't fire or turn, gates stand open, the laser fence, stealth and
  gap fields drop.
- It counts as missing. Whatever it unlocks goes until another one stands or it is powered back up: a radar takes
  the minimap and the Radar Scan with it, a barracks its infantry and the structures it unlocks.
- A factory builds nothing.
- A captured building arrives powered up for its new owner.

## How it works
- `SPC_TF_POWER` is a special weapon with a one-tick recharge, sent to the launcher as a spy-plane type so it aims
  with the plain crosshair. `Place_Special_Blast` finds the house's building whose foundation takes in the cell and
  calls `BuildingClass::TF_Toggle_Power`.
- `IsPoweredDown` on the building. `TF_Drain` is what the building draws now, and every powered check asks
  `TF_Has_Power`. `Recalc_Attributes` leaves a powered-down building out of `ActiveBScan`, and `Who_Can_Build_Me`
  skips it.
- The cameo follows the player's era: `SW_TFPower` (RA), `SW_TFPowerTD`, `SW_TFPowerTS` and `SW_TFPowerTSN`, drawn
  by `scripts/power_button_art.py` with the `TFPWROFF` sign.
