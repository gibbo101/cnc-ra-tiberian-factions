#ifndef TF_SMOKE_H
#define TF_SMOKE_H

class BuildingClass;

const int TF_MOST_CHIMNEYS = 4;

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

// Fills in the plumes over a power plant or refinery now and tells how many. A refinery's take the colour of what is
// stored, and stop with too little power. A chimney lost to damage smokes no more.
int TF_Smoke(BuildingClass const& building, TFSmokeStruct (&smoke)[TF_MOST_CHIMNEYS]);

// Whether a drawn piece is one of the plumes.
bool TF_Is_Smoke(char const* art);

#endif
