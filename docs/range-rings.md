# Range rings

**Status:** Reference; ships in 6.0.0.
**Open:** rings while aiming the other superweapons (radar scans, spy planes, the Ion Cannons).

A thin ring shows how far a defence reaches, or a field or sensor covers. Only its owner sees it, and the
SIDEBAR page's RANGE RINGS switch turns the rings off (`player-settings.md`).

## When a ring shows
- **Selecting** a building or unit that has a ring draws its ring, and the ring of every other one of the same
  type its owner has. Selecting one Tesla Coil shows the reach of every Tesla Coil. The four facings of the TS
  Obelisk count as one type.
- **Placing** a building draws its ring round the ghost and the rings of the ones of that type already built, so a
  new tower can be spaced against the old.
- **Aiming the E.M. Pulse** from the superweapon tab draws the ring of every EMP Cannon its owner has.

## What has a ring
| What | Radius |
|---|---|
| Any building with a weapon (towers, coils, SAMs, the Obelisk) | its primary weapon's range |
| Gap Generator | `Rule.GapShroudRadius` |
| Nod Stealth Generator, TS Nod Stealth Generator | `TF_STEALTH_RADIUS_CELLS` (10) |
| TS Mobile Stealth Generator, deployed | `TF_MOBILE_STEALTH_RADIUS_CELLS` (6) |
| Mobile Sensor Array, deployed | `TF_SENSOR_RADIUS_CELLS` (25) |
| Mobile Gap Generator | 3 cells, its shroud table |
| Stealth Jammer | `TF_STEALTH_JAMMER_SENSE_CELLS` (5) |
| EMP Cannon | `TF_EMP_CANNON_RANGE_CELLS` (40) |

`TF_Range_Ring_Leptons` (`tf_range_rings.cpp`) holds the table; the cell counts live in `defines.h`, shared with
the fields and sensors themselves.

## How it is drawn
- Each frame `Gather_Range_Rings` (`dllinterface.cpp`) lists, per player, the types being placed
  (`PlacementType`) and the types selected. `Add_Range_Ring` then adds dots around every object of a listed type
  as it is exported.
- A dot is EA's `DOTSML` rally-line shape, sent as an object-layer entry visible to the owner only
  (`VisibleFlags`), unselectable, sorted above its layer.
- A weapon's ring is an octagon, the shape `Distance` measures (the longer side plus half the shorter): 8 corners.
  A field's or sensor's ring is a circle, as they measure true distance: a corner every 24 pixels, 16 to 48.
- Each corner is a dot carrying one launcher line to the next corner (`CNCObjectStruct::Lines`, white, frame 0),
  at most 384 corners a frame: EA notes that too many shapes in one frame crash the client.
- Placing and aiming happen in the launcher, which tells the sim nothing until the click. Each launcher hooks its
  own cursor update (`Cursor_Rings_Install`, `tf_launcher.cpp`) and, when it changes, sends the host its player's
  state on mod command 4 with `TF_RING_CURSOR_MARK`: placing, with the ghost's top-left cell as the place click
  sends it, aiming the pulse, or neither. `Take_Ring_Cursor` keeps it per player, and the first of a placing
  player's objects exported carries the ghost's ring, centred where the building would stand.
- Input mode 1 in the launcher is placing (its click sends the ghost's cell to place) and 4 is aiming.
