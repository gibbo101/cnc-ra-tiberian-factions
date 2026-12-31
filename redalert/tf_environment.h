#ifndef TF_ENVIRONMENT_H
#define TF_ENVIRONMENT_H

#include "tf_resource.h"

class BuildingClass;
class CellClass;

/*
**	What the battlefield does by itself: spills, and one resource taking over another.
*/

/*
**	The levels of each resource that fall out of a building.
*/
struct TFSpillStruct
{
    int Levels[TF_RESOURCE_COUNT];
};

// Takes a dying silo's or refinery's share of its owner's stored resource from them, and returns the part of it that
// falls out: at least a little. Nothing for any other building, or one that never opened or is being sold.
TFSpillStruct TF_Take_Spill(BuildingClass& building);

// Throws the spill out of where the building stood. It lies wherever each chunk lands, a cell holding one resource.
// The building must be off the map.
void TF_Throw_Spill(BuildingClass const& building, TFSpillStruct spill);

// Lays what a chunk carried in its cell, or beside it once the cell is full. A lower ranked resource there is eaten.
void TF_Land_Chunk(CELL cell, TFResourceType type, int levels);

// The colour of what the building's owner has stored more of: Tiberium's, or that of Ore and gems.
TFFillType TF_Fill_Shown(BuildingClass const& building);

// The same for any store. An empty one counts as Ore.
TFFillType TF_Fill_Of(TFStoreStruct const& store);

// The colour of a filled pip: a refinery's or silo's shows what its owner has stored, anything else's is green.
PipEnum TF_Pip_Shown(TechnoClass const& techno, int index, int pips);

// Which of a silo's two sets of frames shows what its owner has stored more of, Tiberium or Ore and gems. The first is
// the one its game drew, and the only one of a TS silo whose HD pack is too old for the second.
int TF_Fill_Set(BuildingClass const& building);

// Throws the map's Tiberium out of a dying Tiberium healer (TS TechnoClass::Take_Damage), onto the cells round it.
void TF_Tiberium_Spill(COORDINATE coord);

// Whether the overlay grows, spreads or takes over this time: TD's blue Tiberium does all three half as often.
bool TF_Keeps_Pace(OverlayType overlay);

// Asked of every dense cell once a growth pass: now and then it turns a neighbour's lower ranked resource into its own
// kind, as thick as it was: Ore into green Tiberium and gems into blue, TD's into TS's.
bool TF_Takes_Over(CellClass& cell);

// Asked at each stage of the crystals' rise: thins what lies in the cell, then puts the result there.
void TF_Takeover_AI(CELL cell, TFTakeoverStruct& takeover, int stage, int stages);

// Whether Tiberium lies on every cell beside this one that can hold a resource, and on at least half of the eight.
bool TF_Is_Engulfed(CELL cell);

#endif
