# Tiberium ecosystem

**Status:** Reference; shipped in 2.0.0. Tiberium on RA maps: its overlays, what it takes over, blossom trees, the
damage it does to infantry, and Visceroids. Takeovers, blue Tiberium, spills, silo and pip colours and
the TD shells' craters are built for 6.6.0.

## The overlay

Tiberium is its own overlay, `OVERLAY_TIB01`, after the vanilla overlays and before the TS walls (`defines.h`, `odata.cpp`), and
every rule below keys on it. `Can_Tiberium_Grow` and `Can_Tiberium_Spread` (`cell.cpp`) list TIB01 beside
the ore, so it grows and spreads as ore does. A field spreads into empty ground as its own type
(`CellClass::Spread_Tiberium`), and where the two meet Tiberium slowly takes over the Ore.

TD's Tiberium has a blue kind too, `OVERLAY_TIB02`, last in the enum as maps store overlays by index. It only comes from
gems Tiberium has eaten. It grows, spreads and takes over at half of green's pace (`TF_Keeps_Pace`), and no blossom tree
plants it, so a harvested field of it is gone for good. A level is worth 50 credits, which makes a full cell worth the
600 of the full gem cell it came from. TD's own theatres have no blue art, so there it draws as green.

TF exports TIB01 as `OVERLAY_GEMS3` with AssetName `TIB01`, and `Get_Map_Cell`'s `IsResource` names
TIB01. See the field manual's [The Tiberium ecosystem](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/tiberium-ecosystem.md#a-new-resource-is-its-own-overlay)
for why a new resource needs its own overlay, both launcher fixes, and how growth follows `GrowthRate` and the
lobby's Tiberium option.

## The resource table

None of this has a player setting: it's how the mod's battlefield works. Everything harvesters gather has a row in
`RESOURCES` (`tf_resource.cpp`): Ore, gems, TD's and TS's Tiberium in green and blue, and RA2's ore and gems.
Harvesting, storage, spills, takeovers and the silos' colours all read it.

| Column | Meaning |
| --- | --- |
| `First`, `Last` | its overlays on the ground |
| `IsRich` | paid as gems, else as Ore |
| `Bails` | what a harvester lifts off one level |
| `Rank` | the higher takes over the lower |
| `FullCell` | levels in a full cell: 3 for gems, 12 for the rest |
| `Fill` | the silo's colour for it |
| `Rise` | its set of rising crystals in `TIBRISE`, or -1 |
| `Pip` | the colour of its pips |

To add a resource: an entry at the end of `TFResourceType`, its row, three chunk shapes in `scripts/resource_art.py`
(`chunk_sources`, in the enum's order) and the new frame count of `TFCHUNK` in `scripts/build_tfassets.sh`.
`scripts/resource_art.py` draws all of this page's art from the resources' own.

## One resource takes over another

The ranking is TS's Tiberium, then TD's, then Ore and gems. Each growth pass, about a minute, a Tiberium cell dense
enough to spread has a 5% chance (`TAKEOVER_CHANCE`) of taking one neighbour of a lower rank (`TF_Takes_Over`,
`tf_environment.cpp`, asked from `MapClass::Logic`). Beside a dense field, an Ore field six cells wide is a quarter
gone in 20 minutes, half in 40 and three quarters in an hour. Those times are at a lobby Tiberium option of 1; a
higher one speeds up every pass, and none stops it with the rest of the growth.

- **What it becomes** (`TF_Taken_As`): a rich resource turns blue, any other green, whichever colour does the eating.
  Green and blue have the same rank, so neither takes the other.
- **How dense:** as full as the cell was, so a third of a gem cell becomes a third of a blue one. Gems and TD's blue
  are worth the same cell for cell. TS's blue is worth four times that, so eating gems would enrich a field; no map
  has both.
- **The transition:** the eater's crystals come up under the resource (`ANIM_TIB_RISE`, 10 stages of 6 frames) while
  it thins out, and the cell changes on the last stage. What a harvester lifts meanwhile is not in the result. TS's
  Tiberium has no such frames, so its takeovers happen at once.
- **Thrown onto it** (`TF_Land_Chunk`): Tiberium out of a destroyed silo or refinery, or a dying Tiberium healer, starts the
  same transition where it falls on a lower rank, its worth added to what lies there up to a full cell.
- **In a harvester** (`TF_Take_Over_Load`): as soon as Tiberium comes aboard, the rest of the load turns, in the same
  colours.
- **In a store** (`TF_Store_AI`): every `GrowthRate` minutes, while Tiberium grows, the highest rank in it takes a
  tenth of the whole from the lower ones, in the same colours. The credits stay the same.

## Pips

The pips of a harvester share out what is aboard: gold for Ore, red for gems, green for Tiberium and blue for blue
Tiberium (`TF_Load_Pip`). A refinery breaks the rich ones down, so the pips of refineries and silos are gold for Ore and
gems and green for any Tiberium (`TF_Pip_Shown`). The launcher has no blue pip, so the mod ships its `COMMON_UI.XML`
with one more `UI_PIP` shape, `PIP_TF_BLUE`'s number (`scripts/resource_art.py`).

## What a store is made of

A harvester's load remembers its bails by resource (`UnitClass::TFLoad`), and a house what its credits are made of
(`HouseClass::TFStored`, a share for each resource). Spending takes from all of them alike, and a captured silo or
refinery brings its old owner's mix along.

Silos show green for Tiberium and gold for Ore and gems, whichever their owner has more of (`TF_Fill_Set`). Storage is
shared, so all of a player's silos look alike. Each silo has two sets of frames in its art, its own game's colour
first: `SILO` and `TDSILO` in the mod (`scripts/resource_art.py`) and TS's silo in the TS HD pack.
Tiberium lies still in RA's silo, without the Ore's swirl. A TS HD pack older than 1.4 lacks the TS silo's second
set, so with one of those the silo stays green whatever it holds (`TF_TS_Pack_Has_Ore_Silo`).

## Spills from silos and refineries

A destroyed silo or refinery throws out what it held (`TF_Take_Spill` and `TF_Throw_Spill`, `tf_environment.cpp`).

- **How much:** the building's share of its owner's stored credits, by its part of their storage. The owner loses all
  of it, as in Tiberian Sun, and half of it falls out (`SPILL_PERCENT`). An empty building still spills 100 credits'
  worth, 4 levels of Ore. A harvester gets a little less out of it, as the last level of an Ore or Tiberium cell pays
  nothing.
- **What:** each resource by its part of the store, blue Tiberium and gems too. A store nothing was banked in holds
  the map's Tiberium, or Ore if it's one of Red Alert's.
- **Where:** in chunks (`BULLET_TFCHUNK`, about 16 at most) that fly out and tumble for 14 to 24 frames. Each one's
  resource lies where it lands: under the building or up to three cells round it, never two resources in a cell, nor
  on buildings or on ground that can't grow it. Tiberium may fall on Ore or gems, one piece to a cell, and eats them.
- A building sold, destroyed while being sold, or lost before it opened spills nothing. Harvesters don't spill.
- **The crew:** survivors step out onto the spill, and Tiberium hurts them as it does any infantry.
- Campaign missions spill too. In vanilla the owner loses only what no longer fits in their storage.

## Spills from the dying

What heals in Tiberium (`TiberiumHeal=yes`: the Cyborgs, the Ghost Stalker, the Mutant Hijacker and the Reaper) throws
up to five of the same chunks out when it dies, 1 to 3 levels each, onto its own cell and the eight round it
(`TF_Tiberium_Spill`). It is the Tiberium a blossom tree would grow there.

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
An ore mine with Tiberium on every cell beside it that can hold a resource, at least four of them, becomes a blossom
tree as well (`TF_Is_Engulfed`), within five seconds.
The blossom tree's frame comes from `Frame` plus an ID-based stagger, so it needs
no saved state and never conflicts with the building's static (rate-0) animation.

## Damage to infantry

Infantry standing in Tiberium take 2 damage (`WARHEAD_SA`) every 50 frames, so a minigunner
survives about 28 tiles, as in TD; a 16-frame cadence killed in about 9. Every infantry type is hurt,
with no chem-warrior exemption, and A* steers infantry around Tiberium (`cfe-port-plan.md`, item 7).
The Ghost Stalker is immune: it heals a point every 9 ticks in Tiberium below green health, snapping
to full past green.

## Visceroids

About 1% of infantry killed by Tiberium become a Visceroid (`UNIT_TDVICE`). TF uses `HOUSE_JP`,
`Scan_Place_Object` and `MISSION_HUNT`; see the field manual's
[The Tiberium ecosystem](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/behaviours/tiberium-ecosystem.md#visceroids) for why each is needed.
Visceroids are immune to the EMP.
