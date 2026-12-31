/*
**	Spills from silos and refineries, and Tiberium taking over Ore.
*/
#include "function.h"
#include "tf_environment.h"
#include "tf_settings.h"
#include "tf_ts_maps.h"

#include <vector>

namespace
{

    const int LEAST_SPILL = 4;     // bails out of a building that held next to nothing
    const int FULL_CELL = 12;      // bails in a full cell
    const int SPILL_DEPTH = 6;     // bails a cell takes on average before the spill reaches further
    const int FIREBALLS = 16;      // frames until the last fireball of a building's destruction has burnt the ground
    const int SPILL_REACH = 3;     // cells beyond the building it can reach
    const int TAKEOVER_CHANCE = 5; // percent, for each dense cell each growth pass

    bool Is_Ore(OverlayType overlay)
    {
        return overlay >= OVERLAY_GOLD1 && overlay <= OVERLAY_GOLD4;
    }

    bool Is_Red_Alerts(StructType type)
    {
        return type == STRUCT_REFINERY || type == STRUCT_STORAGE;
    }

    // Whether the cell has room for one more bail of Ore or of Tiberium.
    bool Takes_Bail(CellClass const& cell, bool ore)
    {
        bool same = ore ? Is_Ore(cell.Overlay) : TF_Is_Tiberium(cell.Overlay);
        return same ? cell.OverlayData < FULL_CELL - 1 : cell.Can_Tiberium_Germinate();
    }

    void Add_Bail(CellClass& cell, bool ore)
    {
        if (cell.Overlay != OVERLAY_NONE) {
            cell.OverlayData++;
        } else {
            OverlayType kind =
                ore ? Random_Pick(OVERLAY_GOLD1, OVERLAY_GOLD4) : TF_Tiberium_To_Plant(cell.Cell_Number());
            new OverlayClass(kind, cell.Cell_Number());
            if (cell.Overlay != kind) {
                return;
            }
            cell.OverlayData = 0;
        }
        cell.Recalc_Attributes();
        cell.Redraw_Objects();
    }

    // The cells with room for a bail under the building and up to `reach` cells round it.
    std::vector<CELL> Spill_Cells(BuildingClass const& building, int reach, bool ore)
    {
        std::vector<CELL> cells;
        CELL origin = Coord_Cell(building.Coord);
        for (int y = Cell_Y(origin) - reach; y < Cell_Y(origin) + building.Class->Height() + reach; y++) {
            for (int x = Cell_X(origin) - reach; x < Cell_X(origin) + building.Class->Width() + reach; x++) {
                if (x >= 0 && y >= 0 && x < MAP_CELL_W && y < MAP_CELL_H && Takes_Bail(Map[XY_Cell(x, y)], ore)) {
                    cells.push_back(XY_Cell(x, y));
                }
            }
        }
        return cells;
    }

} // namespace

int TF_Take_Spill(BuildingClass& building)
{
    if (!TF_Environment_Spills() || !building.HasOpened || building.Class->Capacity <= 0 || Rule.GoldValue <= 0
        || building.Mission == MISSION_DECONSTRUCTION) {
        return 0;
    }
    HouseClass& house = *building.House;
    int held = 0;
    if (house.Capacity > 0) {
        held = min(house.Tiberium, (int)((long long)house.Tiberium * building.Class->Capacity / house.Capacity));
    }
    house.Tiberium -= held;
    return max(held / Rule.GoldValue, LEAST_SPILL);
}

int TF_Ruin_Frames(BuildingClass const& building, int frames)
{
    bool spills = TF_Environment_Spills() && building.HasOpened && building.Class->Capacity > 0;
    return spills ? max(frames, FIREBALLS) : frames;
}

void TF_Lay_Spill(BuildingClass const& building, int bails)
{
    if (bails <= 0) {
        return;
    }
    bool ore = Is_Red_Alerts(building.Class->Type);
    std::vector<CELL> cells;
    for (int reach = 1; reach <= SPILL_REACH && (int)cells.size() * SPILL_DEPTH < bails; reach++) {
        cells = Spill_Cells(building, reach, ore);
    }
    while (bails > 0 && !cells.empty()) {
        int pick = Random_Pick(0, (int)cells.size() - 1);
        CellClass& cell = Map[cells[pick]];
        if (Takes_Bail(cell, ore)) {
            Add_Bail(cell, ore);
            bails--;
        } else {
            cells.erase(cells.begin() + pick);
        }
    }
}

bool TF_Tiberium_Takes_Ore(CellClass& cell)
{
    if (!TF_Environment_Takeover() || !TF_Is_Tiberium(cell.Overlay) || cell.Overlay == OVERLAY_RA2ORE
        || cell.Overlay == OVERLAY_RA2GEMS || !Percent_Chance(TAKEOVER_CHANCE)) {
        return false;
    }
    int first = Random_Pick(0, (int)FACING_COUNT - 1);
    for (int i = 0; i < FACING_COUNT; i++) {
        CellClass* beside = cell.Adjacent_Cell((FacingType)((first + i) % FACING_COUNT));
        if (beside != NULL && Is_Ore(beside->Overlay)) {
            beside->Overlay = cell.Overlay;
            beside->Recalc_Attributes();
            beside->Redraw_Objects();
            return true;
        }
    }
    return false;
}
