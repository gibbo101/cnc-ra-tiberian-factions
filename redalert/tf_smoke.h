#ifndef TF_SMOKE_H
#define TF_SMOKE_H

class BuildingClass;
class HouseClass;

const int TF_MOST_CHIMNEYS = 4;
const int TF_WATER_STEPS = 3; // from blue cooling water to green
const int TF_NEVER_TURNED = -100000;

/*
**	One chimney's plume: its art's name and stub, and where its middle lies from the building's, in classic pixels.
*/
struct TFSmokeStruct
{
    char const* Art;
    void const* Stub;
    int X;
    int Y;
    int Frame;
};

// Asked of every house each frame: its smoke turns green once most of what it has brought in lately is Tiberium, and
// white again for Ore and gems, one change at a time.
void TF_Smoke_AI(HouseClass& house);

// How green the house's cooling water is now, 0 for blue to TF_WATER_STEPS.
int TF_Water_Step(HouseClass const& house);

// Fills in the plumes over a power plant or refinery now and tells how many. A refinery's stop with too little power,
// and a chimney lost to damage smokes no more.
int TF_Smoke(BuildingClass const& building, TFSmokeStruct (&smoke)[TF_MOST_CHIMNEYS]);

// Whether a drawn piece is one of the plumes.
bool TF_Is_Smoke(char const* art);

#endif
