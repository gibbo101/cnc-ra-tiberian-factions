/*
**	The resources harvesters gather, and what a house's store is made of.
*/
#include "function.h"
#include "tf_resource.h"
#include "tf_coop.h"

namespace
{

    const int WHOLE = 1 << 20;             // the parts of a store add up to this
    const int STORE_TAKEOVER = WHOLE / 10; // how much of a store changes hands at a time
    const int BOOSTED_BAIL = 708;          // what TD's campaign pays a computer house for a bail

    const TFResourceInfo RESOURCES[] = {
        {OVERLAY_GOLD1, OVERLAY_GOLD4, false, 1, 0, 12, TF_FILL_ORE, -1, PIP_ENGINEER},    // TF_RESOURCE_ORE
        {OVERLAY_GEMS1, OVERLAY_GEMS4, true, 4, 0, 3, TF_FILL_ORE, -1, PIP_COMMANDO},      // TF_RESOURCE_GEMS
        {OVERLAY_TIB01, OVERLAY_TIB01, false, 1, 1, 12, TF_FILL_GREEN, 0, PIP_FULL},       // TF_RESOURCE_TD_TIBERIUM
        {OVERLAY_TIB02, OVERLAY_TIB02, true, 1, 1, 12, TF_FILL_GREEN, 1, PIP_TF_BLUE},     // TF_RESOURCE_TD_BLUE
        {OVERLAY_TSTIB, OVERLAY_TSTIB, false, 1, 2, 12, TF_FILL_GREEN, -1, PIP_FULL},      // TF_RESOURCE_TS_TIBERIUM
        {OVERLAY_TSTIBB, OVERLAY_TSTIBB, true, 4, 2, 12, TF_FILL_GREEN, -1, PIP_TF_BLUE},  // TF_RESOURCE_TS_BLUE
        {OVERLAY_RA2ORE, OVERLAY_RA2ORE, false, 1, 0, 12, TF_FILL_ORE, -1, PIP_ENGINEER},  // TF_RESOURCE_RA2_ORE
        {OVERLAY_RA2GEMS, OVERLAY_RA2GEMS, true, 4, 0, 12, TF_FILL_ORE, -1, PIP_COMMANDO}, // TF_RESOURCE_RA2_GEMS
    };
    static_assert(sizeof(RESOURCES) / sizeof(RESOURCES[0]) == TF_RESOURCE_COUNT, "every resource has its row");

    /*
    **	The highest ranked resource there is any of, by how much there is of each.
    */
    template <class T> TFResourceType Highest_Ranked(T const (&amounts)[TF_RESOURCE_COUNT])
    {
        int highest = TF_RESOURCE_NONE;
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            if (amounts[i] > 0 && (highest == TF_RESOURCE_NONE || RESOURCES[i].Rank > RESOURCES[highest].Rank)) {
                highest = i;
            }
        }
        return (TFResourceType)highest;
    }

    /*
    **	The colour in the middle of the pip's share of the whole, the resources laid side by side in the table's order.
    */
    template <class T> PipEnum Pip_At(T const (&amounts)[TF_RESOURCE_COUNT], int index, int pips)
    {
        long long whole = 0;
        for (T amount : amounts) {
            whole += amount;
        }
        long long passed = 0;
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            passed += amounts[i];
            if (passed * 2 * pips > whole * (2 * index + 1)) {
                return RESOURCES[i].Pip;
            }
        }
        return PIP_FULL;
    }

    /*
    **	Mixes `credits` made up as `mix` into a store that holds `had`.
    */
    void Mix_In(TFStoreStruct& store, long long had, TFStoreStruct const& mix, int credits)
    {
        if (TF_Main_Resource(store) == TF_RESOURCE_NONE) {
            had = 0;
        }
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            long long part = store.Part[i] * had + (long long)mix.Part[i] * credits;
            store.Part[i] = (int)(part / (had + credits));
        }
    }

    /*
    **	The highest ranked resource in the store takes over some of the lower.
    */
    void Take_Over_Some(TFStoreStruct& store)
    {
        TFResourceType const taker = Highest_Ranked(store.Part);
        int left = STORE_TAKEOVER;
        for (int i = 0; i < TF_RESOURCE_COUNT && taker != TF_RESOURCE_NONE; i++) {
            if (RESOURCES[i].Rank < RESOURCES[taker].Rank) {
                int taken = min(store.Part[i], left);
                store.Part[i] -= taken;
                store.Part[TF_Taken_As(taker, (TFResourceType)i)] += taken;
                left -= taken;
            }
        }
    }

    /*
    **	Does a mission's map boost this house's harvest, and does no human play it?
    */
    bool Is_Boosted(HouseClass const& house)
    {
        return house.IsHarvestBoosted && !house.IsHuman && !house.IsPlayerControl && TF_Scripted();
    }
} // namespace

TFResourceInfo const& TF_Resource_Info(TFResourceType type)
{
    return RESOURCES[type];
}

TFResourceType TF_Resource_Of(OverlayType overlay)
{
    for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
        if (overlay >= RESOURCES[i].First && overlay <= RESOURCES[i].Last) {
            return (TFResourceType)i;
        }
    }
    return TF_RESOURCE_NONE;
}

TFResourceType TF_Taken_As(TFResourceType taker, TFResourceType other)
{
    for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
        if (RESOURCES[i].Rank == RESOURCES[taker].Rank && RESOURCES[i].IsRich == RESOURCES[other].IsRich) {
            return (TFResourceType)i;
        }
    }
    return taker;
}

int TF_Resource_Level_Value(TFResourceType type)
{
    return RESOURCES[type].Bails * (RESOURCES[type].IsRich ? Rule.GemValue : Rule.GoldValue);
}

OverlayType TF_Harvested_As(OverlayType overlay)
{
    TFResourceType type = TF_Resource_Of(overlay);
    if (type == TF_RESOURCE_NONE) {
        return overlay;
    }
    return RESOURCES[type].IsRich ? OVERLAY_GEMS1 : OVERLAY_GOLD1;
}

void TF_Bank_Bail(HouseClass& house, FootClass& harvester)
{
    TFResourceType type = harvester.What_Am_I() == RTTI_UNIT ? ((UnitClass&)harvester).TF_Take_Bail() : TF_RESOURCE_ORE;
    int credits = harvester.Offload_Tiberium_Bail();
    if (credits > 0) {
        credits = Is_Boosted(house) ? BOOSTED_BAIL : credits;
        TF_Bank(house, TF_Store_Of(type), credits);
    }
}

bool TF_Is_Tiberium_Load(TFLoadStruct const& load)
{
    for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
        if (load.Bails[i] > 0 && RESOURCES[i].Fill == TF_FILL_GREEN) {
            return true;
        }
    }
    return false;
}

PipEnum TF_Load_Pip(TFLoadStruct const& load, int index, int pips)
{
    return Pip_At(load.Bails, index, pips);
}

PipEnum TF_Store_Pip(TFStoreStruct const& store, int index, int pips)
{
    PipEnum const pip = Pip_At(store.Part, index, pips);
    // The refinery breaks the rich ones down: gems show as Ore, and blue Tiberium as green.
    return pip == PIP_COMMANDO ? PIP_ENGINEER : pip == PIP_TF_BLUE ? PIP_FULL : pip;
}

TFStoreStruct TF_Store_Of(TFResourceType type)
{
    TFStoreStruct store = {};
    store.Part[type] = WHOLE;
    return store;
}

void TF_Bank(HouseClass& house, TFStoreStruct const& mix, int credits)
{
    if (credits > 0 && TF_Main_Resource(mix) != TF_RESOURCE_NONE) {
        Mix_In(house.TFStored, house.Tiberium, mix, credits);
    }
    house.Harvested(credits);
}

void TF_Take_Over_Load(TFLoadStruct& load)
{
    TFResourceType const taker = Highest_Ranked(load.Bails);
    for (int i = 0; i < TF_RESOURCE_COUNT && taker != TF_RESOURCE_NONE; i++) {
        if (RESOURCES[i].Rank < RESOURCES[taker].Rank) {
            load.Bails[TF_Taken_As(taker, (TFResourceType)i)] += load.Bails[i];
            load.Bails[i] = 0;
        }
    }
}

void TF_Store_AI(HouseClass& house)
{
    bool grows = Rule.IsTGrowth && Rule.GrowthRate > 0 && (Session.Type == GAME_NORMAL || Session.Options.Tiberium);
    if (!grows || Frame % (Rule.GrowthRate * TICKS_PER_MINUTE) != 0) {
        return;
    }
    Take_Over_Some(house.TFStored);
}

TFResourceType TF_Main_Resource(TFStoreStruct const& store)
{
    int main = TF_RESOURCE_NONE;
    for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
        if (store.Part[i] > (main == TF_RESOURCE_NONE ? 0 : store.Part[main])) {
            main = i;
        }
    }
    return (TFResourceType)main;
}
