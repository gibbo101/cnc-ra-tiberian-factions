# Tiberium ecosystem

**Status:** Reference; shipped in 2.0.0. Tiberium on RA maps: the overlay, blossom trees, the
damage it does to infantry, and Visceroids. Spills, Tiberium's hold over Ore and the
TD shells' craters are built for 6.6.0.

## The overlay

Tiberium is its own overlay, `OVERLAY_TIB01`, after the vanilla overlays and before the TS walls (`defines.h`, `odata.cpp`), and
every rule below keys on it. `Can_Tiberium_Grow` and `Can_Tiberium_Spread` (`cell.cpp`) list TIB01 beside
the ore, so it grows and spreads as ore does. A field spreads into empty ground as its own type
(`CellClass::Spread_Tiberium`), and where the two meet Tiberium slowly takes over the Ore.

TF exports TIB01 as `OVERLAY_GEMS3` with AssetName `TIB01`, and `Get_Map_Cell`'s `IsResource` names
TIB01. See the field manual's [The Tiberium ecosystem](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/tiberium-ecosystem.md#a-new-resource-is-its-own-overlay)
for why a new resource needs its own overlay, both launcher fixes, and how growth follows `GrowthRate` and the
lobby's Tiberium option.

## Tiberium takes over Ore

Each growth pass, about a minute, a Tiberium cell dense enough to spread has a 5% chance (`TAKEOVER_CHANCE`) of
turning one neighbour's Ore into its own type (`TF_Tiberium_Takes_Ore`, `tf_environment.cpp`, asked from
`MapClass::Logic`). Beside a dense field, an Ore field six cells wide is a quarter gone in 20 minutes, half in 40 and
three quarters in an hour; at 10% it is all gone in 40. Those times are at a lobby Tiberium option of 1; a higher one
speeds up every pass. The Ore's density carries over. Gems are never taken, Ore never takes Tiberium, and RA2's ore
and gems take nothing. The lobby's Tiberium option stops it with the rest of the growth. Switch: ENVIRONMENT, TIBERIUM
TAKES ORE (`player-settings.md`).

## Spills from silos and refineries

A destroyed silo or refinery of any faction spills the resource it held: Ore from Red Alert's, Tiberium from the rest
(`TF_Take_Spill` and `TF_Lay_Spill`, `tf_environment.cpp`).

- **How much:** the building's share of its owner's stored resource, by its part of their storage, one bail for each
  `GoldValue` credits. The owner loses that share, as in Tiberian Sun. An empty building still spills 4 bails.
- **Where:** under the building and one cell round it, up to three cells round when there is more than 6 bails a cell.
  It adds to its own resource, and never lands on the other one, on buildings or on ground that can't grow it.
- **When:** as the ruin goes, which for a store is 16 frames after its destruction instead of vanilla's 8, so that its own
  fireballs don't burn the spill off.
- A building sold, destroyed while being sold, or lost before it opened spills nothing. Harvesters don't spill.
- **The crew:** survivors step out onto the spill, and Tiberium hurts them as it does any infantry.
- Switch: ENVIRONMENT, SPILLS (`player-settings.md`). Off, the owner loses only what no longer fits, as in vanilla.

## Craters from tank guns

Every tank gun marks the ground where its shell lands. RA's guns and TS's 90mm burst with an explosion that forms a
crater, and burn resource off the cell as they do in vanilla. TD's tank shell (`TDAPDS`, the Titan's and the Mammoths' too)
bursts as `VEH-HIT3`, which forms none, so `BulletClass::AI_TD` lays the crater itself and takes no resource.

## Blossom trees

A blossom tree is a building, `STRUCT_TDBLOSSOM`, owned by `HOUSE_NEUTRAL`, drawn with TD's SPLIT2
sprite (`build_tiberium_hd.py`). It takes SPLIT2's own box: 2x2, holding only the lower-left cell, where the
trunk is drawn, so the launcher, which centres the art on the box, stands the trunk on the cell the tree holds and
Tiberium grows under the rest of the canopy. A map's blossom line names the box's top-left cell, as TD's terrain
line does. Its growth-tick spread, round the trunk, is in `building.cpp`, and the rule that turns an
ordinary tree with Tiberium in six or more of its eight neighbours into one is in `terrain.cpp`: see the field
manual's [The Tiberium ecosystem](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/tiberium-ecosystem.md#blossom-trees).
The blossom tree's frame comes from `Frame` plus an ID-based stagger, so it needs
no saved state and never conflicts with the building's static (rate-0) animation.

## Damage to infantry

Infantry standing in Tiberium take 2 damage (`WARHEAD_SA`) every 50 frames, so a minigunner
survives about 28 tiles, as in TD; a 16-frame cadence killed in about 9. Every infantry type is hurt,
with no chem-warrior exemption, and A* steers infantry around Tiberium (`cfe-port-plan.md`, item 7).
The Ghost Stalker is immune: it heals a point every 9 ticks in Tiberium below green health, snapping
to full past green, and spills Tiberium into its cell and the four beside it when it dies.

## Visceroids

About 1% of infantry killed by Tiberium become a Visceroid (`UNIT_TDVICE`). TF uses `HOUSE_JP`,
`Scan_Place_Object` and `MISSION_HUNT`; see the field manual's
[The Tiberium ecosystem](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/tiberium-ecosystem.md#visceroids) for why each is needed.
Visceroids are immune to the EMP.
