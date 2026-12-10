/*
**	The TS Mutant Hijacker's vehicle theft (TS VehicleThief=yes), as Tiberian Sun has it (docs/ts-nod-faction.md).
*/
#include "function.h"
#include "tf_hijack.h"

bool TF_Is_Hijacker(InfantryClass const* infantry)
{
    return (infantry != NULL && *infantry == INFANTRY_TSMHIJACK);
}

/*
**	TS steals only vehicles: ants, visceroids, the Cyborg Reaper (NonVehicle), aircraft, ships and buildings are not,
**	nor is one underground, dying or already driven by a Hijacker.
*/
bool TF_Can_Hijack(InfantryClass const* thief, ObjectClass const* object)
{
    if (!TF_Is_Hijacker(thief) || object == NULL || !object->IsActive || object->IsInLimbo
        || object->What_Am_I() != RTTI_UNIT) {
        return (false);
    }
    UnitClass const* unit = (UnitClass const*)object;
    UnitType type = unit->Class->Type;
    if (type == UNIT_ANT1 || type == UNIT_ANT2 || type == UNIT_ANT3 || type == UNIT_TDVICE
        || unit->Class->IsNonVehicle) {
        return (false);
    }
    return (!thief->House->Is_Ally(unit) && !unit->Is_Tunneling() && !unit->Is_Dying() && !unit->IsHijacked);
}

bool TF_Hijack_Here(InfantryClass* thief)
{
    UnitClass* unit = As_Unit(thief->NavCom);
    if (!TF_Is_Hijacker(thief) || unit == NULL) {
        return (false);
    }
    if (!TF_Can_Hijack(thief, unit)) {
        thief->Assign_Destination(TARGET_NONE);
        thief->Enter_Idle_Mode();
        return (false);
    }
    if (Coord_Cell(thief->Center_Coord()) != Coord_Cell(unit->Center_Coord())) {
        return (false);
    }
    if (unit->In_Radio_Contact()) {
        unit->Transmit_Message(RADIO_OVER_OUT);
    }
    unit->Unselect_All_Players();
    unit->Captured(thief->House);
    unit->IsHijacked = true;
    unit->Assign_Target(TARGET_NONE);
    unit->Assign_Destination(TARGET_NONE);
    unit->Enter_Idle_Mode();
    return (true);
}

void TF_Hijacker_Escape(UnitClass* unit, bool select)
{
    InfantryClass* thief = new InfantryClass(INFANTRY_TSMHIJACK, unit->House->Class->House);
    if (thief == NULL) {
        return;
    }
    if (!thief->Unlimbo(unit->Center_Coord(), DIR_N)) {
        delete thief;
        return;
    }
    thief->Strength = Random_Pick(5, (int)thief->Class->MaxStrength / 2);
    thief->Scatter(0, true);
    thief->Assign_Mission(unit->House->IsHuman ? MISSION_GUARD : MISSION_HUNT);
    if (select) {
        thief->Select();
    }
}

bool TF_Hijacker_At_Cap(HouseClass const* house)
{
    for (int index = 0; index < Infantry.Count(); index++) {
        InfantryClass const* infantry = Infantry.Ptr(index);
        if (infantry != NULL && infantry->IsActive && infantry->House == house && TF_Is_Hijacker(infantry)) {
            return (true);
        }
    }
    for (int index = 0; index < Units.Count(); index++) {
        UnitClass const* unit = Units.Ptr(index);
        if (unit != NULL && unit->IsActive && unit->House == house && unit->IsHijacked) {
            return (true);
        }
    }
    return (false);
}
