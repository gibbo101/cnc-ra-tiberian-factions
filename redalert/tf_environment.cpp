/*
**	Spills from silos and refineries, and one resource taking over another.
*/
#include "function.h"
#include "tf_asset_pack.h"
#include "tf_environment.h"
#include "tf_ts_maps.h"

#include <vector>

namespace
{

    const int SPILL_PERCENT = 50; // how much of what a building held falls out; the blast takes the rest
    const int LEAST_SPILL = 4;    // levels of Ore's worth out of a building that held next to nothing
    const int SPILL_DEPTH = 6;    // levels a cell takes on average before the spill reaches further
    const int MOST_CHUNKS = 16;   // chunks thrown out of one building; a bigger spill makes them heavier
    const int SHORT_FLIGHT = 14;  // frames a chunk flies: none lands before the blast's fireballs have burnt out
    const int LONG_FLIGHT = 24;
    const int DEATH_CHUNKS = 5;   // chunks out of a dying Tiberium healer, each to a cell of its own round it
    const int DEATH_LEVELS = 3;   // the most in one of them
    const int SPILL_REACH = 3;    // cells beyond the building it can reach

    const int TAKEOVER_CHANCE = 5; // percent, for each dense cell each growth pass

    bool Is_Store(BuildingClass const& building)
    {
        return building.HasOpened && building.Class->Capacity > 0;
    }

    // What a store holds while its owner has banked nothing: the map's Tiberium, or Ore in one of Red Alert's.
    TFResourceType Usual_Resource(BuildingClass const& building)
    {
        TFResourceType type = TF_Resource_Of(TF_Tiberium_To_Plant(Coord_Cell(building.Coord)));
        bool red_alerts = building == STRUCT_REFINERY || building == STRUCT_STORAGE;
        return type == TF_RESOURCE_TD_TIBERIUM && red_alerts ? TF_RESOURCE_ORE : type;
    }

    bool Is_Changing(CELL cell)
    {
        for (int i = 0; i < Anims.Count(); i++) {
            AnimClass const* anim = Anims.Ptr(i);
            if (anim->TFTakeover.Found > 0 && Coord_Cell(anim->Coord) == cell) {
                return true;
            }
        }
        return false;
    }

    // Whether a lower ranked resource lies in the cell that nothing is eating yet.
    bool Can_Eat(CellClass const& cell, TFResourceType type)
    {
        TFResourceType const other = TF_Resource_Of(cell.Overlay);
        return other != TF_RESOURCE_NONE && TF_Resource_Info(other).Rank < TF_Resource_Info(type).Rank
               && !Is_Changing(cell.Cell_Number());
    }

    // Whether the cell has room for one more level of the resource.
    bool Takes_Level(CellClass const& cell, TFResourceType type)
    {
        if (TF_Resource_Of(cell.Overlay) == type) {
            return cell.OverlayData < TF_Resource_Info(type).FullCell - 1;
        }
        return cell.Can_Tiberium_Germinate();
    }

    void Add_Level(CellClass& cell, TFResourceType type)
    {
        if (cell.Overlay != OVERLAY_NONE) {
            cell.OverlayData++;
        } else {
            TFResourceInfo const& info = TF_Resource_Info(type);
            OverlayType kind = Random_Pick(info.First, info.Last);
            new OverlayClass(kind, cell.Cell_Number());
            if (cell.Overlay != kind) {
                return;
            }
            cell.OverlayData = 0;
        }
        cell.Recalc_Attributes();
        cell.Redraw_Objects();
    }

    // What chunks still in the air will lay in a cell.
    struct Landing
    {
        CELL Cell;
        TFResourceType Type;
        int Levels;
    };

    // Whether a chunk can lie in the cell, with every chunk on its way there landed. One eats what is there.
    bool Has_Room(CellClass const& cell, TFResourceType type, std::vector<Landing> const& landings)
    {
        for (Landing const& landing : landings) {
            if (landing.Cell == cell.Cell_Number()) {
                int lying = cell.Overlay != OVERLAY_NONE ? cell.OverlayData + 1 : 0;
                return landing.Type == type && lying + landing.Levels < TF_Resource_Info(type).FullCell
                       && !Can_Eat(cell, type);
            }
        }
        return Takes_Level(cell, type) || Can_Eat(cell, type);
    }

    void Add_Landing(std::vector<Landing>& landings, CELL cell, TFResourceType type, int levels)
    {
        for (Landing& landing : landings) {
            if (landing.Cell == cell) {
                landing.Levels += levels;
                return;
            }
        }
        landings.push_back({cell, type, levels});
    }

    // The cells with room for a level, out of so many from the origin and up to `reach` cells round them.
    std::vector<CELL> Spill_Cells(CELL origin,
                                  int width,
                                  int height,
                                  int reach,
                                  TFResourceType type,
                                  std::vector<Landing> const& landings)
    {
        std::vector<CELL> cells;
        for (int y = Cell_Y(origin) - reach; y < Cell_Y(origin) + height + reach; y++) {
            for (int x = Cell_X(origin) - reach; x < Cell_X(origin) + width + reach; x++) {
                if (x >= 0 && y >= 0 && x < MAP_CELL_W && y < MAP_CELL_H
                    && Has_Room(Map[XY_Cell(x, y)], type, landings)) {
                    cells.push_back(XY_Cell(x, y));
                }
            }
        }
        return cells;
    }

    void Throw_Chunk(COORDINATE from, CELL to, TFResourceType type, int levels)
    {
        BulletClass* chunk = new BulletClass(BULLET_TFCHUNK, ::As_Target(to), NULL, 0, WARHEAD_SA, 0);
        if (chunk == NULL || !chunk->TF_Chunk_Launch(from, type, levels, Random_Pick(SHORT_FLIGHT, LONG_FLIGHT))) {
            delete chunk;
            TF_Land_Chunk(to, type, levels);
        }
    }

    int Levels_As(int levels, TFResourceType from, TFResourceType to)
    {
        int full = TF_Resource_Info(to).FullCell;
        return Bound(levels * full / TF_Resource_Info(from).FullCell, 1, full);
    }

    void Change_Resource(CellClass& cell, TFResourceType type, int levels)
    {
        cell.Overlay = TF_Resource_Info(type).First;
        cell.OverlayData = levels - 1;
        cell.Recalc_Attributes();
        cell.Redraw_Objects();
    }

    // The taker's crystals come up under what lies in the cell; one without such art takes it at once.
    void Start_Takeover(CellClass& cell, TFResourceType taker)
    {
        TFResourceType const other = TF_Resource_Of(cell.Overlay);
        TFTakeoverStruct const takeover = {taker, other, cell.OverlayData + 1, 0};
        COORDINATE const at = Cell_Coord(cell.Cell_Number());
        AnimClass* anim = TF_Resource_Info(taker).Rise >= 0 ? new AnimClass(ANIM_TIB_RISE, at) : NULL;
        if (anim != NULL) {
            anim->TFTakeover = takeover;
        } else {
            TFResourceType const result = takeover.Result();
            Change_Resource(cell, result, Levels_As(takeover.Found, other, result));
        }
    }

    // Levels of a resource fall on a lower ranked one, which it starts to eat, their worth added to what lies there.
    // False when there is nothing to eat.
    bool Eat(CellClass& cell, TFResourceType type, int levels)
    {
        if (!Can_Eat(cell, type)) {
            return false;
        }
        TFResourceType const other = TF_Resource_Of(cell.Overlay);
        int const level = max(TF_Resource_Level_Value(other), 1);
        int const worth = levels * TF_Resource_Level_Value(type);
        int const part = Random_Pick(1, level) <= worth % level ? 1 : 0; // part of a level is a chance of one
        int const added = worth / level + part;
        cell.OverlayData = min(cell.OverlayData + added, TF_Resource_Info(other).FullCell - 1);
        cell.Redraw_Objects();
        Start_Takeover(cell, type);
        return true;
    }

    int Total(TFSpillStruct const& spill)
    {
        int total = 0;
        for (int levels : spill.Levels) {
            total += levels;
        }
        return total;
    }

    // The resource of one of the levels, each as likely as another, so the kinds fall mixed.
    TFResourceType Any_Level(TFSpillStruct const& spill, int total)
    {
        int pick = Random_Pick(1, total);
        int type = 0;
        while (pick > spill.Levels[type]) {
            pick -= spill.Levels[type++];
        }
        return (TFResourceType)type;
    }

} // namespace

TFSpillStruct TF_Take_Spill(BuildingClass& building)
{
    TFSpillStruct spill = {};
    if (!Is_Store(building) || building.Mission == MISSION_DECONSTRUCTION) {
        return spill;
    }
    HouseClass& house = *building.House;
    int held = 0;
    if (house.Capacity > 0) {
        held = min(house.Tiberium, (int)((long long)house.Tiberium * building.Class->Capacity / house.Capacity));
    }
    house.Tiberium -= held;

    long long value = max(held * SPILL_PERCENT / 100, LEAST_SPILL * Rule.GoldValue);
    TFStoreStruct const& stored = house.TFStored;
    TFResourceType main = TF_Main_Resource(stored);
    long long whole = 0;
    for (int part : stored.Part) {
        whole += part;
    }
    for (int i = 0; i < TF_RESOURCE_COUNT && main != TF_RESOURCE_NONE; i++) {
        long long level = max(TF_Resource_Level_Value((TFResourceType)i), 1) * whole;
        spill.Levels[i] = (int)((value * stored.Part[i] + level / 2) / level);
    }
    if (main == TF_RESOURCE_NONE) {
        main = Usual_Resource(building);
        spill.Levels[main] = (int)(value / max(TF_Resource_Level_Value(main), 1));
    }
    if (Total(spill) == 0) {
        spill.Levels[main] = 1;
    }
    return spill;
}

TFFillType TF_Fill_Of(TFStoreStruct const& store)
{
    int parts[TF_FILL_COUNT] = {};
    for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
        parts[TF_Resource_Info((TFResourceType)i).Fill] += store.Part[i];
    }
    return parts[TF_FILL_GREEN] > parts[TF_FILL_ORE] ? TF_FILL_GREEN : TF_FILL_ORE;
}

TFFillType TF_Fill_Shown(BuildingClass const& building)
{
    TFStoreStruct const& stored = building.House->TFStored;
    if (TF_Main_Resource(stored) == TF_RESOURCE_NONE) {
        return TF_Resource_Info(Usual_Resource(building)).Fill;
    }
    return TF_Fill_Of(stored);
}

PipEnum TF_Pip_Shown(TechnoClass const& techno, int index, int pips)
{
    if (techno.What_Am_I() != RTTI_BUILDING || ((BuildingClass const&)techno).Class->Capacity <= 0) {
        return PIP_FULL;
    }
    TFStoreStruct const& stored = techno.House->TFStored;
    if (TF_Main_Resource(stored) == TF_RESOURCE_NONE) {
        return TF_Store_Pip(TF_Store_Of(Usual_Resource((BuildingClass const&)techno)), index, pips);
    }
    return TF_Store_Pip(stored, index, pips);
}

int TF_Fill_Set(BuildingClass const& building)
{
    if (building == STRUCT_TSSILO && !TF_TS_Pack_Has_Ore_Silo()) {
        return 0;
    }
    TFFillType const own = building == STRUCT_STORAGE ? TF_FILL_ORE : TF_FILL_GREEN;
    return TF_Fill_Shown(building) == own ? 0 : 1;
}

void TF_Throw_Spill(BuildingClass const& building, TFSpillStruct spill)
{
    int reach = 1;
    int total = Total(spill);
    int const load = 1 + (total - 1) / MOST_CHUNKS;
    std::vector<Landing> landings;
    while (total > 0) {
        TFResourceType type = Any_Level(spill, total);
        std::vector<CELL> cells = Spill_Cells(
            Coord_Cell(building.Coord), building.Class->Width(), building.Class->Height(), reach, type, landings);
        if (reach < SPILL_REACH && (int)cells.size() * SPILL_DEPTH < spill.Levels[type]) {
            reach++;
            continue;
        }
        int levels = cells.empty() ? spill.Levels[type] : min(load, spill.Levels[type]);
        if (!cells.empty()) {
            CELL to = cells[Random_Pick(0, (int)cells.size() - 1)];
            Add_Landing(landings, to, type, levels);
            Throw_Chunk(building.Center_Coord(), to, type, levels);
        }
        spill.Levels[type] -= levels;
        total -= levels;
    }
}

void TF_Tiberium_Spill(COORDINATE coord)
{
    TFResourceType const type = TF_Resource_Of(TF_Tiberium_To_Plant(Coord_Cell(coord)));
    std::vector<CELL> cells = Spill_Cells(Coord_Cell(coord), 1, 1, 1, type, std::vector<Landing>());
    for (int i = 0; i < DEATH_CHUNKS && !cells.empty(); i++) {
        int const pick = Random_Pick(0, (int)cells.size() - 1);
        Throw_Chunk(coord, cells[pick], type, Random_Pick(1, DEATH_LEVELS));
        cells.erase(cells.begin() + pick);
    }
}

void TF_Land_Chunk(CELL cell, TFResourceType type, int levels)
{
    int beside = Random_Pick(0, (int)FACING_COUNT - 1);
    for (int tries = 0; levels > 0 && tries <= FACING_COUNT;) {
        CellClass* at = &Map[cell];
        if (tries > 0) {
            at = at->Adjacent_Cell((FacingType)((beside + tries) % FACING_COUNT));
        }
        if (at != NULL && Takes_Level(*at, type)) {
            Add_Level(*at, type);
            levels--;
        } else if (at != NULL && Eat(*at, type, levels)) {
            levels = 0;
        } else {
            tries++;
        }
    }
}

bool TF_Keeps_Pace(OverlayType overlay)
{
    return overlay != OVERLAY_TIB02 || Percent_Chance(50);
}

bool TF_Takes_Over(CellClass& cell)
{
    TFResourceType type = TF_Resource_Of(cell.Overlay);
    if (type == TF_RESOURCE_NONE || TF_Resource_Info(type).Rank == 0 || !Percent_Chance(TAKEOVER_CHANCE)
        || !TF_Keeps_Pace(cell.Overlay)) {
        return false;
    }
    int first = Random_Pick(0, (int)FACING_COUNT - 1);
    for (int i = 0; i < FACING_COUNT; i++) {
        CellClass* beside = cell.Adjacent_Cell((FacingType)((first + i) % FACING_COUNT));
        if (beside != NULL && Can_Eat(*beside, type)) {
            Start_Takeover(*beside, type);
            return true;
        }
    }
    return false;
}

TFResourceType TFTakeoverStruct::Result(void) const
{
    return TF_Taken_As(Taker, Other);
}

int TFTakeoverStruct::Rise_Set(void) const
{
    if (Found <= 0) {
        return 0;
    }
    TFResourceInfo const& taker = TF_Resource_Info(Taker);
    return taker.Rise * taker.FullCell + Levels_As(Found, Other, Result()) - 1;
}

void TF_Takeover_AI(CELL cell, TFTakeoverStruct& takeover, int stage, int stages)
{
    CellClass& at = Map[cell];
    bool lies = TF_Resource_Of(at.Overlay) == takeover.Other;
    while (lies && at.OverlayData > 0 && takeover.Eaten < takeover.Found * stage / stages) {
        at.OverlayData--;
        takeover.Eaten++;
        at.Redraw_Objects();
    }
    if (stage != stages - 1) {
        return;
    }
    TFResourceType result = takeover.Result();
    if (lies) {
        Change_Resource(at, result, Levels_As(takeover.Eaten + at.OverlayData + 1, takeover.Other, result));
    } else if (takeover.Eaten > 0 && at.Can_Tiberium_Germinate()) {
        TF_Land_Chunk(cell, result, Levels_As(takeover.Eaten, takeover.Other, result));
    }
}

bool TF_Is_Engulfed(CELL cell)
{
    int tiberium = 0;
    for (FacingType face = FACING_N; face < FACING_COUNT; face++) {
        CellClass const* beside = Map[cell].Adjacent_Cell(face);
        if (beside == NULL) {
            continue;
        }
        TFResourceType type = TF_Resource_Of(beside->Overlay);
        if (type == TF_RESOURCE_NONE ? beside->Can_Tiberium_Germinate() : TF_Resource_Info(type).Rank == 0) {
            return false;
        }
        tiberium += type != TF_RESOURCE_NONE;
    }
    return tiberium >= FACING_COUNT / 2;
}
