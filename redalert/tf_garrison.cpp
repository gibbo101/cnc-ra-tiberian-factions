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
// Dev log of garrison targeting and fire, tf_garrison.log, at most 3000 lines a session.
static void Garrison_Log(const char* fmt, ...)
{
    static int lines = 0;
    const char* home = getenv("USERPROFILE");
    if (home == NULL || lines >= 3000) {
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
    GARRISON_RANGE = 5,         // RA2 [CombatDamage] OccupyWeaponRange=5, in RA2 cells from the building's centre
    RA2_CELL = CELL_LEPTON_W * 707 / 1000, // an RA2 cell's length on the map: it has half an RA cell's area
    GARRISON_RETARGET = 15,     // ticks between a garrison's looks for a new target
    AI_GARRISON_PERIOD = 60,    // ticks between a computer house's garrison orders
    AI_GARRISON_BASE = 12 * CELL_LEPTON_W, // how far from its base a computer house garrisons
};

// RA2 [CombatDamage] OccupyDamageMultiplier=1.2 and OccupyROFMultiplier=1.2, as fractions.
static int const GARRISON_DAMAGE[2] = {6, 5};
static int const GARRISON_ROF[2] = {5, 6};

// RA2's OccupyWeapon beside the soldier's own gun, Allied then Soviet: the GI's UCPara has twice his M60's damage at
// ROF 15 for 20; the Conscript's UCM1Carbine 4/3 his M1Carbine's at 20 for 25.
static int const OCCUPY_DAMAGE[2][2] = {{2, 1}, {4, 3}};
static int const OCCUPY_ROF[2][2] = {{3, 4}, {4, 5}};

// A garrison's fire, by building heap index: its target, the soldier who fires next, and the ticks until he does.
// The building's own TarCom can't hold the target: its AI clears a target out of its own weapon's range.
struct GarrisonFireType
{
    TARGET Target;
    int Next;
    int Arm;
};
static std::vector<GarrisonFireType> GarrisonFires;

static GarrisonFireType& Garrison_Fire_Of(BuildingClass const* building)
{
    size_t id = (size_t)Buildings.ID(building);
    if (id >= GarrisonFires.size()) {
        GarrisonFires.resize(id + 1, GarrisonFireType{TARGET_NONE, 0, 0});
    }
    return GarrisonFires[id];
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
    if (building->Health_Ratio() <= Rule.ConditionRed) {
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
    Garrison_Fire_Of(building) = GarrisonFireType{TARGET_NONE, 0, 0};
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

int TF_Garrison_Risk(TechnoClass const* techno)
{
    if (!TF_Garrison_Armed(techno)) {
        return -1;
    }
    int risk = 0;
    for (FootClass const* foot = techno->Attached_Object(); foot != NULL;
         foot = (FootClass const*)(ObjectClass const*)foot->Next) {
        risk += foot->Risk();
    }
    return risk;
}

// True when target is within reach of building's garrison: RA2's range from the building's centre to the target's,
// to the nearest cell of an RA2 map building, and past an RA building's centre by a quarter of its sides.
static bool Garrison_In_Range(BuildingClass const* building, TechnoClass const* target)
{
    COORDINATE from = building->Center_Coord();
    int range = (GARRISON_RANGE + TF_Ra2_Garrison_Range_Bonus(Coord_Cell(building->Coord))) * RA2_CELL;
    if (target->What_Am_I() == RTTI_BUILDING && !TF_Is_Ra2_Building(target)) {
        BuildingClass const* other = (BuildingClass const*)target;
        range += (other->Class->Width() + other->Class->Height()) * (CELL_LEPTON_W / 4);
    }
    return Distance(from, TF_Ra2_Range_Coord(target, from, target->Center_Coord())) <= range;
}

// True when building's garrison may shoot object: an enemy on the ground in reach. As in RA2, a player's garrison
// picks a building for itself only when the building fights back; an order may name any enemy building.
static bool Garrison_Can_Target(BuildingClass const* building, ObjectClass const* object, bool ordered)
{
    if (object == NULL || !object->Is_Techno() || !object->IsActive || object->IsInLimbo || object->Strength <= 0) {
        return false;
    }
    TechnoClass const* techno = (TechnoClass const*)object;
    if (building->House->Is_Ally(techno) || techno->Owner() == HOUSE_NEUTRAL || techno->Cloak == CLOAKED) {
        return false;
    }
    RTTIType rtti = techno->What_Am_I();
    if (rtti == RTTI_BUILDING) {
        BuildingClass const* other = (BuildingClass const*)techno;
        if (other->Class->IsInsignificant) {
            return false;
        }
        if (!ordered && building->House->IsHuman && !other->Is_Weapon_Equipped() && !TF_Garrison_Armed(other)) {
            return false;
        }
    } else if (rtti != RTTI_INFANTRY && rtti != RTTI_UNIT && rtti != RTTI_VESSEL) {
        return false;
    }
    return Garrison_In_Range(building, techno);
}

// The nearest target building's garrison may pick for itself, or NULL.
static TechnoClass* Garrison_Target(BuildingClass const* building)
{
    COORDINATE from = building->Center_Coord();
    TechnoClass* best = NULL;
    int best_distance = 0;
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass* object = Logic[i];
        if (!Garrison_Can_Target(building, object, false)) {
            continue;
        }
        TechnoClass* techno = (TechnoClass*)object;
        int distance = Distance(from, TF_Ra2_Range_Coord(techno, from, techno->Center_Coord()));
        if (best == NULL || distance < best_distance) {
            best = techno;
            best_distance = distance;
        }
    }
    return best;
}

// The soldier at index in building's garrison, counting round from the first; NULL when it is empty.
static FootClass* Garrison_Soldier(BuildingClass const* building, int index)
{
    int count = building->How_Many();
    if (count <= 0) {
        return NULL;
    }
    FootClass* foot = building->Attached_Object();
    for (int i = index % count; i > 0 && foot != NULL; i--) {
        foot = (FootClass*)(ObjectClass*)foot->Next;
    }
    return foot;
}

// True for a garrison held by a Soviet or Nod house, which fires RA2's Soviet occupants' flash and sound.
static bool Garrison_Soviet(BuildingClass const* building)
{
    return ((1L << building->House->ActLike) & (HOUSEF_SOVIET | HOUSEF_NOD)) != 0;
}

// RA2's garrison shot as the player sees it: the firing soldier's window flash, and the occupants' shot sound.
static void Garrison_Fire_Effects(COORDINATE at, bool soviet)
{
    new AnimClass(soviet ? ANIM_R2_UCCONS : ANIM_R2_UCFLASH, at);
    Sound_Effect(VOC_R2_BAOCATT, at);
}

// RA2's garrison fire: one soldier at a time shoots his weapon from his muzzle-flash point, in turn round the
// garrison, the building rearming for the next one's weapon divided among them all.
static void Garrison_Fire(BuildingClass* building)
{
    GarrisonFireType& fire = Garrison_Fire_Of(building);
    if (fire.Arm > 0) {
        fire.Arm--;
    }
    TechnoClass* target = As_Techno(fire.Target);
    if (!Garrison_Can_Target(building, target, true)) {
        fire.Target = TARGET_NONE;
        target = NULL;
        if (Frame % GARRISON_RETARGET == building->ID % GARRISON_RETARGET) {
            target = Garrison_Target(building);
            if (target != NULL) {
                fire.Target = target->As_Target();
            }
        }
    }
    if (target == NULL || fire.Arm > 0) {
        return;
    }
    int count = building->How_Many();
    int index = fire.Next % count;
    FootClass* soldier = Garrison_Soldier(building, index);
    WeaponTypeClass const* weapon = soldier != NULL ? soldier->Techno_Type_Class()->PrimaryWeapon : NULL;
    fire.Next = (index + 1) % count;
    if (weapon == NULL || weapon->Bullet == NULL) {
        return;
    }
    COORDINATE from = TF_Ra2_Muzzle_Coord(Coord_Cell(building->Coord), index);
    COORDINATE at = target->Center_Coord();
    int side = Garrison_Soviet(building) ? 1 : 0;
    int damage = weapon->Attack * OCCUPY_DAMAGE[side][0] / OCCUPY_DAMAGE[side][1] * GARRISON_DAMAGE[0]
                 / GARRISON_DAMAGE[1];
    BulletClass* bullet = new BulletClass(weapon->Bullet->Type, target->As_Target(), building, damage,
                                          WarheadType(weapon->WarheadPtr->ID), weapon->MaxSpeed);
    bool flew = bullet != NULL && bullet->Unlimbo(from, Direction(from, at));
#if TF_DEV_BUILD
    Garrison_Log("frame=%d bld=%d fire soldier %d/%d %s at %s dmg=%d flew=%d", (int)Frame, building->ID, index, count,
                 weapon->Name(), target->Techno_Type_Class()->IniName, damage, (int)flew);
#endif
    if (bullet != NULL && !flew) {
        delete bullet;
    }
    Garrison_Fire_Effects(from, side == 1);
    FootClass* next = Garrison_Soldier(building, fire.Next);
    WeaponTypeClass const* rearm = next != NULL ? next->Techno_Type_Class()->PrimaryWeapon : weapon;
    if (rearm == NULL) {
        rearm = weapon;
    }
    fire.Arm = std::max(1, rearm->ROF * OCCUPY_ROF[side][0] / OCCUPY_ROF[side][1] * GARRISON_ROF[0] / GARRISON_ROF[1]
                               / count);
}

bool TF_Garrison_Order(BuildingClass* building)
{
    if (!TF_Garrison_Held(building)) {
        return false;
    }
    if (Target_Legal(building->TarCom) && Garrison_Can_Target(building, As_Techno(building->TarCom), true)) {
        Garrison_Fire_Of(building).Target = building->TarCom;
    }
    building->Assign_Target(TARGET_NONE);
    building->Assign_Mission(MISSION_GUARD);
    return true;
}

bool TF_Garrison_Can_Attack(BuildingClass const* building, ObjectClass const* object)
{
    return TF_Garrison_Held(building) && Garrison_Can_Target(building, object, true);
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
        if (!building->IsActive || building->IsInLimbo || !TF_Garrison_Held(building)) {
            continue;
        }
        if (building->Health_Ratio() <= Rule.ConditionRed) {
            TF_Garrison_Leave(building);
            continue;
        }
        if (Target_Legal(building->TarCom)) {
            TF_Garrison_Order(building);
        }
        Garrison_Fire(building);
    }
}
