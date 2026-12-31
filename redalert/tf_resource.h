#ifndef TF_RESOURCE_H
#define TF_RESOURCE_H

#include "defines.h"

class FootClass;
class HouseClass;

/*
**	What harvesters gather, one entry each in the table in tf_resource.cpp. A new resource is a new entry and its row.
*/
enum TFResourceType
{
    TF_RESOURCE_NONE = -1,
    TF_RESOURCE_ORE,
    TF_RESOURCE_GEMS,
    TF_RESOURCE_TD_TIBERIUM,
    TF_RESOURCE_TD_BLUE,
    TF_RESOURCE_TS_TIBERIUM,
    TF_RESOURCE_TS_BLUE,
    TF_RESOURCE_RA2_ORE,
    TF_RESOURCE_RA2_GEMS,
    TF_RESOURCE_COUNT
};

/*
**	The colours a silo's art fills with, a set of frames each.
*/
enum TFFillType
{
    TF_FILL_ORE,
    TF_FILL_GREEN,
    TF_FILL_COUNT
};

struct TFResourceInfo
{
    OverlayType First; // its overlays on the ground, First to Last
    OverlayType Last;
    bool IsRich;  // harvested and paid as Gems, else as Ore
    int Bails;    // what a harvester lifts off one level
    int Rank;     // the higher takes over the lower, on the ground and in a store
    int FullCell; // levels in a full cell
    TFFillType Fill;
    int Rise; // its set of ANIM_TIB_RISE's frames, crystals coming up at every density, or -1 for none
    PipEnum Pip;
};

/*
**	The bails of each resource aboard a harvester.
*/
struct TFLoadStruct
{
    unsigned char Bails[TF_RESOURCE_COUNT];
};

/*
**	What a house's stored credits are made of, each resource's part of them. All zero until the first is banked.
*/
struct TFStoreStruct
{
    int Part[TF_RESOURCE_COUNT];
};

/*
**	One resource taking over another in a cell while its crystals rise there.
*/
struct TFTakeoverStruct
{
    TFResourceType Taker;
    TFResourceType Other;
    int Found; // the levels it began with
    int Eaten; // the levels gone from the ground so far

    TFResourceType Result(void) const; // what lies there once it is done
    int Rise_Set(void) const;          // the taker's crystals in ANIM_TIB_RISE's frames, as dense as the result
};

TFResourceInfo const& TF_Resource_Info(TFResourceType type);
TFResourceType TF_Resource_Of(OverlayType overlay);

// What the taker turns the other resource into: its own kind, blue out of a rich resource and green out of any other.
TFResourceType TF_Taken_As(TFResourceType taker, TFResourceType other);

// The credits one level of it on the ground brings in.
int TF_Resource_Level_Value(TFResourceType type);

// The Red Alert overlay a harvester treats this one as: Ore or Gems for every resource, else the overlay itself.
OverlayType TF_Harvested_As(OverlayType overlay);

// Moves one bail from the harvester to the house's store.
void TF_Bank_Bail(HouseClass& house, FootClass& harvester);

// Whether a harvester has Tiberium aboard.
bool TF_Is_Tiberium_Load(TFLoadStruct const& load);

// The colour of a filled pip, `pips` of them showing what a load or a store is made of, resource by resource.
PipEnum TF_Load_Pip(TFLoadStruct const& load, int index, int pips);
PipEnum TF_Store_Pip(TFStoreStruct const& store, int index, int pips);

// A store of nothing but this resource.
TFStoreStruct TF_Store_Of(TFResourceType type);

// Adds credits made up as `mix` to the house's store.
void TF_Bank(HouseClass& house, TFStoreStruct const& mix, int credits);

// Turns a load the way of the highest ranked resource in it: with Tiberium aboard, all of it is Tiberium. The credits
// stay the same.
void TF_Take_Over_Load(TFLoadStruct& load);

// Asked of every house each frame: every GrowthRate minutes, while Tiberium grows, the highest ranked resource in its
// store takes over some of the lower. The credits stay the same.
void TF_Store_AI(HouseClass& house);

// The resource most of the store is made of; NONE when nothing was ever banked.
TFResourceType TF_Main_Resource(TFStoreStruct const& store);

#endif
