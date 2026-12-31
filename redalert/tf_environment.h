#ifndef TF_ENVIRONMENT_H
#define TF_ENVIRONMENT_H

#include "defines.h"

class BuildingClass;
class CellClass;

/*
**	What the battlefield does by itself (docs/tiberium-ecosystem.md): spills, and Tiberium's hold over Ore.
*/

// Takes a dying silo's or refinery's share of its owner's stored resource from them, and returns the bails that fall
// out: at least a few. None for any other building, one that never opened or is being sold, or with the switch off.
int TF_Take_Spill(BuildingClass& building);

// How many frames a destroyed building stands before it goes: a store waits out its own fireballs, which burn off
// whatever lies there.
int TF_Ruin_Frames(BuildingClass const& building, int frames);

// Lays the bails where the building stood and round it, Ore for Red Alert's and Tiberium for the rest. The building
// must be off the map.
void TF_Lay_Spill(BuildingClass const& building, int bails);

// Asked of every dense Tiberium cell once a growth pass: now and then it turns a neighbour's Ore into its own kind, at
// the same density. Gems are safe.
bool TF_Tiberium_Takes_Ore(CellClass& cell);

#endif
