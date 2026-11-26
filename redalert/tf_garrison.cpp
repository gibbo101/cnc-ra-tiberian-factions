/*
**	Garrisons in converted RA2 maps' civilian buildings, as RA2 has them (docs/ra2-theatres.md).
*/
#include "function.h"
#include "tf_garrison.h"
#include "tf_ts_maps.h"

#include <algorithm>
#include <vector>

#if TF_DEV_BUILD
#include <stdarg.h>
// Dev log of garrison targeting and fire, tf_garrison.log, at most 400 lines a session.
static void Garrison_Log(const char* fmt, ...)
{
    static int lines = 0;
    const char* home = getenv("USERPROFILE");
    if (home == NULL || lines >= 400) {
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_garrison.log", home);
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    lines++;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
#endif

enum
{
    GARRISON_RANGE = 5 * CELL_LEPTON_W + CELL_LEPTON_W / 2, // RA2 OccupyWeaponRange=5, from the centre cell
    GARRISON_RETARGET = 15,                                 // ticks between a garrison's looks for a new target
    AI_GARRISON_PERIOD = 60,                                // ticks between a computer house's garrison orders
    AI_GARRISON_BASE = 12 * CELL_LEPTON_W,                  // how far from its base a computer house garrisons
};

// RA2 [CombatDamage] OccupyDamageMultiplier=1.2 and OccupyROFMultiplier=1.2, as fractions.
static int const GARRISON_DAMAGE[2] = {6, 5};
static int const GARRISON_ROF[2] = {5, 6};

// Each building's garrison target, by heap index: the building's own TarCom is cleared by its AI every tick.
static std::vector<TARGET> GarrisonTargets;

static TARGET& Garrison_Target_Of(BuildingClass const* building)
{
    size_t id = (size_t)Buildings.ID(building);
    if (id >= GarrisonTargets.size()) {
        GarrisonTargets.resize(id + 1, TARGET_NONE);
    }
    return GarrisonTargets[id];
}

// Each soldier's garrison order, by heap index: the building it walks beside to garrison, and the cell it walks to.
static std::vector<std::pair<TARGET, CELL>> GarrisonOrders;

static std::pair<TARGET, CELL>& Garrison_Order_Of(InfantryClass const* infantry)
{
    size_t id = (size_t)Infantry.ID(infantry);
    if (id >= GarrisonOrders.size()) {
        GarrisonOrders.resize(id + 1, std::make_pair(TARGET_NONE, (CELL)0));
    }
    return GarrisonOrders[id];
}

// Hands building to house, out of the old owner's tallies and into the new one's, without counting a capture.
static void Garrison_Owner(BuildingClass* building, HouseClass* house)
{
    if (house == NULL || building->House == house) {
        return;
    }
    building->House->Active_Remove(building);
    building->House->Tracking_Remove(building);
    building->House->IsRecalcNeeded = true;
    house->Tracking_Add(building);
    house->Active_Add(building);
    house->IsRecalcNeeded = true;
    building->House = house;
    building->IsOwnedByPlayer = (house == PlayerPtr);
    building->Unselect_All_Players_Except_Owner();
    building->Mark(MARK_CHANGE);
}

// RA2's Occupier: each side's basic rifleman.
static bool Is_Garrison_Soldier(InfantryClass const* infantry)
{
    return *infantry == INFANTRY_E1 || *infantry == INFANTRY_TDE1 || *infantry == INFANTRY_TSE1;
}

bool TF_Can_Garrison(InfantryClass const* infantry, ObjectClass const* object)
{
    if (object == NULL || object->What_Am_I() != RTTI_BUILDING || !TF_Is_Ra2_Building(object) || object->IsInLimbo
        || object->Strength <= 0) {
        return false;
    }
    if (!Is_Garrison_Soldier(infantry)) {
        return false;
    }
    BuildingClass const* building = (BuildingClass const*)object;
    if (building->Owner() != HOUSE_NEUTRAL && building->House != infantry->House) {
        return false;
    }
    return building->How_Many() < TF_Garrison_Capacity(building);
}

bool TF_Garrison_Enter(InfantryClass* infantry, BuildingClass* building)
{
    if (!TF_Can_Garrison(infantry, building)) {
        return false;
    }
    infantry->Assign_Destination(TARGET_NONE);
    infantry->Assign_Target(TARGET_NONE);
    infantry->Assign_Mission(MISSION_GUARD);
    if (!infantry->Limbo()) {
        return false;
    }
    building->Attach(infantry);
    Garrison_Owner(building, infantry->House);
    return true;
}

void TF_Garrison_Leave(BuildingClass* building)
{
    CELL home = Coord_Cell(building->Center_Coord());
    while (building->Is_Something_Attached()) {
        FootClass* foot = building->Detach_Object();
        if (foot == NULL) {
            break;
        }
        CELL cell = Map.Nearby_Location(home, foot->Techno_Type_Class()->Speed);
        // Trap: a soldier with no cell to stand on is lost, as a sunk transport's are.
        if (!foot->Unlimbo(Cell_Coord(cell), DIR_S)) {
            delete foot;
            continue;
        }
        foot->Assign_Mission(MISSION_GUARD);
    }
    Garrison_Target_Of(building) = TARGET_NONE;
    Garrison_Owner(building, HouseClass::As_Pointer(HOUSE_NEUTRAL));
}

int TF_Garrison_Capacity(ObjectClass const* object)
{
    if (object == NULL || object->What_Am_I() != RTTI_BUILDING || !TF_Is_Ra2_Building(object)) {
        return 0;
    }
    return TF_Ra2_Garrison_Capacity(Coord_Cell(object->Coord));
}

bool TF_Garrison_Held(BuildingClass const* building)
{
    return TF_Is_Ra2_Building(building) && building->Is_Something_Attached();
}

bool TF_Garrison_Armed(ObjectClass const* object)
{
    return object != NULL && object->What_Am_I() == RTTI_BUILDING && TF_Garrison_Held((BuildingClass const*)object);
}

// The nearest enemy infantry, vehicle or vessel in a garrison's range of building, or NULL.
static TechnoClass* Garrison_Target(BuildingClass const* building)
{
    COORDINATE from = building->Center_Coord();
    TechnoClass* best = NULL;
    int best_distance = GARRISON_RANGE + 1;
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass* object = Logic[i];
        RTTIType rtti = object->What_Am_I();
        if ((rtti != RTTI_INFANTRY && rtti != RTTI_UNIT && rtti != RTTI_VESSEL) || !object->IsActive
            || object->IsInLimbo || object->Strength <= 0) {
            continue;
        }
        TechnoClass* techno = (TechnoClass*)object;
        if (building->House->Is_Ally(techno) || techno->Cloak == CLOAKED) {
            continue;
        }
        int distance = Distance(from, techno->Center_Coord());
        if (distance < best_distance) {
            best = techno;
            best_distance = distance;
        }
    }
    return best;
}

// Each soldier in building whose weapon is ready fires it from the building at its target.
static void Garrison_Fire(BuildingClass* building)
{
    COORDINATE from = building->Center_Coord();
    TARGET& held = Garrison_Target_Of(building);
    TechnoClass* target = As_Techno(held);
    if (target == NULL || target->IsInLimbo || target->Strength <= 0 || building->House->Is_Ally(target)
        || Distance(from, target->Center_Coord()) > GARRISON_RANGE) {
        held = TARGET_NONE;
        target = NULL;
        if (Frame % GARRISON_RETARGET == building->ID % GARRISON_RETARGET) {
            target = Garrison_Target(building);
#if TF_DEV_BUILD
            Garrison_Log("frame=%d bld=%d held=%d target=%s dist=%d", (int)Frame, building->ID, building->How_Many(),
                         target ? target->Techno_Type_Class()->IniName : "none",
                         target ? Distance(from, target->Center_Coord()) : -1);
#endif
            if (target != NULL) {
                held = target->As_Target();
            }
        }
    }
    if (target == NULL) {
        return;
    }
    for (FootClass* foot = building->Attached_Object(); foot != NULL; foot = (FootClass*)(ObjectClass*)foot->Next) {
        WeaponTypeClass const* weapon = foot->Techno_Type_Class()->PrimaryWeapon;
        if (weapon == NULL || weapon->Bullet == NULL || foot->Arm != 0) {
#if TF_DEV_BUILD
            Garrison_Log("frame=%d skip weapon=%p arm=%d", (int)Frame, (void*)weapon, (int)foot->Arm);
#endif
            continue;
        }
        int damage = weapon->Attack * GARRISON_DAMAGE[0] / GARRISON_DAMAGE[1];
        BulletClass* bullet = new BulletClass(weapon->Bullet->Type, target->As_Target(), building, damage,
                                              WarheadType(weapon->WarheadPtr->ID), weapon->MaxSpeed);
        bool flew = bullet != NULL && bullet->Unlimbo(from, Direction(from, target->Center_Coord()));
#if TF_DEV_BUILD
        Garrison_Log("frame=%d fire %s dmg=%d flew=%d", (int)Frame, weapon->Name(), damage, (int)flew);
#endif
        if (bullet != NULL && !flew) {
            delete bullet;
        }
        Sound_Effect(weapon->Sound, from);
        foot->Arm = std::max(1, weapon->ROF * GARRISON_ROF[0] / GARRISON_ROF[1]);
    }
}

// The building infantry is on its way to garrison, or NULL.
static BuildingClass* Garrison_Pending(InfantryClass const* infantry)
{
    return As_Building(Garrison_Order_Of(infantry).first);
}

// True when infantry stands in or next to one of building's cells.
static bool Garrison_Beside(InfantryClass const* infantry, BuildingClass const* building)
{
    CELL plot = Coord_Cell(building->Coord);
    CELL here = Coord_Cell(infantry->Center_Coord());
    for (short const* offset = TF_Ra2_Occupy_List(plot); offset != NULL && *offset != REFRESH_EOL; offset++) {
        CELL cell = plot + *offset;
        if (abs(Cell_X(cell) - Cell_X(here)) <= 1 && abs(Cell_Y(cell) - Cell_Y(here)) <= 1) {
            return true;
        }
    }
    return false;
}

// The open cell beside building's cells that infantry can walk to, nearest to it; 0 when there is none.
static CELL Garrison_Door(InfantryClass const* infantry, BuildingClass const* building)
{
    CELL plot = Coord_Cell(building->Coord);
    MZoneType mzone = infantry->Class->MZone;
    int zone = Map[Coord_Cell(infantry->Center_Coord())].Zones[mzone];
    CELL best = 0;
    int best_distance = 0;
    for (short const* offset = TF_Ra2_Occupy_List(plot); offset != NULL && *offset != REFRESH_EOL; offset++) {
        for (FacingType facing = FACING_FIRST; facing < FACING_COUNT; facing++) {
            CELL cell = Adjacent_Cell((CELL)(plot + *offset), facing);
            if (!Map.In_Radar(cell) || Map[cell].Cell_Building() != NULL || Map[cell].Zones[mzone] != zone
                || Ground[Map[cell].Land_Type()].Cost[SPEED_FOOT] == 0) {
                continue;
            }
            int distance = Distance(Cell_Coord(cell), infantry->Center_Coord());
            if (best == 0 || distance < best_distance) {
                best = cell;
                best_distance = distance;
            }
        }
    }
    return best;
}

bool TF_Garrison_Redirect(InfantryClass* infantry, TARGET target)
{
    BuildingClass* building = As_Building(target);
    if (building == NULL || !TF_Can_Garrison(infantry, building)) {
        return false;
    }
    CELL here = Coord_Cell(infantry->Center_Coord());
    CELL door = Garrison_Beside(infantry, building) ? here : Garrison_Door(infantry, building);
    if (door == 0) {
        return false;
    }
    Garrison_Order_Of(infantry) = std::make_pair(target, door);
    infantry->FootClass::Assign_Destination(door == here ? TARGET_NONE : ::As_Target(door));
#if TF_DEV_BUILD
    Garrison_Log("frame=%d redirect inf=%d bld=%d door=%d", (int)Frame, infantry->ID, building->ID, (int)door);
#endif
    return true;
}

// A soldier on its way garrisons the building once beside it; another order drops the order.
static void Garrison_Orders(void)
{
    for (int i = 0; i < Infantry.Count(); i++) {
        InfantryClass* infantry = Infantry.Ptr(i);
        std::pair<TARGET, CELL>& order = Garrison_Order_Of(infantry);
        if (order.first == TARGET_NONE || !infantry->IsActive || infantry->IsInLimbo) {
            continue;
        }
        BuildingClass* building = As_Building(order.first);
        bool going = infantry->Mission == MISSION_CAPTURE || infantry->MissionQueue == MISSION_CAPTURE;
        bool arrived =
            !Target_Legal(infantry->NavCom) && Coord_Cell(infantry->Center_Coord()) == order.second;
        if (building != NULL && (going || arrived) && TF_Can_Garrison(infantry, building)
            && Garrison_Beside(infantry, building)) {
            order = std::make_pair(TARGET_NONE, (CELL)0);
            TF_Garrison_Enter(infantry, building);
        } else if (!going) {
            order = std::make_pair(TARGET_NONE, (CELL)0);
        }
    }
}

// A computer house sends one idle rifleman into the nearest building it can garrison near its base, keeping at
// most half its riflemen inside so its teams still form.
static void Garrison_House_AI(HouseClass* house)
{
    HousesType owner = house->Class->House;
    int soldiers = 0;
    int inside = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const* building = Buildings.Ptr(i);
        if (building->Owner() == owner && TF_Is_Ra2_Building(building)) {
            inside += building->How_Many();
        }
    }
    for (int i = 0; i < Infantry.Count(); i++) {
        InfantryClass const* infantry = Infantry.Ptr(i);
        if (infantry->Owner() == owner && infantry->IsActive && !infantry->IsInLimbo && Is_Garrison_Soldier(infantry)) {
            soldiers++;
            if (Garrison_Pending(infantry) != NULL) {
                inside++;
            }
        }
    }
    if ((inside + 1) * 2 > soldiers + inside) {
        return;
    }

    InfantryClass* best_soldier = NULL;
    BuildingClass* best_building = NULL;
    int best_distance = 0;
    for (int b = 0; b < Buildings.Count(); b++) {
        BuildingClass* building = Buildings.Ptr(b);
        if (!TF_Is_Ra2_Building(building) || building->IsInLimbo
            || Distance(building->Center_Coord(), house->Center) > AI_GARRISON_BASE) {
            continue;
        }
        int room = TF_Ra2_Garrison_Capacity(Coord_Cell(building->Coord)) - building->How_Many();
        for (int i = 0; i < Infantry.Count() && room > 0; i++) {
            if (Garrison_Pending(Infantry.Ptr(i)) == building) {
                room--;
            }
        }
        if (room <= 0) {
            continue;
        }
        for (int i = 0; i < Infantry.Count(); i++) {
            InfantryClass* infantry = Infantry.Ptr(i);
            if (infantry->Owner() != owner || !infantry->IsActive || infantry->IsInLimbo || infantry->Team.Is_Valid()
                || (infantry->Mission != MISSION_GUARD && infantry->Mission != MISSION_GUARD_AREA)
                || !TF_Can_Garrison(infantry, building)) {
                continue;
            }
            int distance = Distance(infantry->Center_Coord(), building->Center_Coord());
            if (best_soldier == NULL || distance < best_distance) {
                best_soldier = infantry;
                best_building = building;
                best_distance = distance;
            }
        }
    }
    if (best_soldier != NULL) {
        best_soldier->Assign_Target(TARGET_NONE);
        best_soldier->Assign_Mission(MISSION_CAPTURE);
        best_soldier->Assign_Destination(best_building->As_Target());
#if TF_DEV_BUILD
        Garrison_Log("frame=%d ai house=%d sends soldier %d into bld=%d dist=%d", (int)Frame, (int)house->Class->House,
                     best_soldier->ID, best_building->ID, best_distance);
#endif
    }
}

void TF_Garrison_AI(void)
{
    Garrison_Orders();
    if (Session.Type != GAME_NORMAL && !TF_Dev_AI_Off() && Frame % AI_GARRISON_PERIOD == 0) {
        for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
            HouseClass* house = HouseClass::As_Pointer(h);
            if (house != NULL && !house->IsHuman && !house->IsDefeated && h != HOUSE_NEUTRAL) {
                Garrison_House_AI(house);
            }
        }
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass* building = Buildings.Ptr(i);
        if (building->IsActive && !building->IsInLimbo && TF_Garrison_Held(building)) {
            Garrison_Fire(building);
        }
    }
}
