/*
**	Range rings: the reach of a defence's weapon or of a field or sensor, shown to its owner while one of its
**	type is selected or placed (docs/range-rings.md). The export draws them (DLLExportClass::Add_Range_Ring).
*/
#include "function.h"
#include "tf_range_rings.h"

enum
{
    TF_MOBILE_GAP_RADIUS_CELLS = 3 // the Mobile Gap Generator's shroud table (UnitClass::Shroud_Regen)
};

int TF_Range_Ring_Type(RTTIType what, int type)
{
    if (what == RTTI_BUILDING && (type == STRUCT_TSNOBELN || type == STRUCT_TSNOBELE || type == STRUCT_TSNOBELW)) {
        return STRUCT_TSNOBEL;
    }
    return type;
}

int TF_Range_Ring_Leptons(RTTIType what, int type, bool* octagon, bool* weapon)
{
    if (octagon != NULL) {
        *octagon = !(what == RTTI_BUILDING && type == STRUCT_TSPULS);
    }
    if (weapon != NULL) {
        *weapon = false;
    }
    int cells = 0;
    if (what == RTTI_BUILDING && type >= 0 && type < STRUCT_COUNT) {
        BuildingTypeClass const& building = BuildingTypeClass::As_Reference((StructType)type);
        if (type == STRUCT_GAP) {
            cells = Rule.GapShroudRadius;
        } else if (TF_Stealth_Field_Cells((StructType)type) > 0) {
            cells = TF_Stealth_Field_Cells((StructType)type);
        } else if (type == STRUCT_TSDPSA) {
            cells = TF_SENSOR_RADIUS_CELLS;
        } else if (type == STRUCT_TSPULS) {
            cells = TF_EMP_CANNON_RANGE_CELLS;
        } else if (building.PrimaryWeapon != NULL) {
            if (weapon != NULL) {
                *weapon = true;
            }
            return building.PrimaryWeapon->Range + building.PrimaryOffset;
        }
    } else if (what == RTTI_UNIT && type >= 0 && type < UNIT_COUNT) {
        if (UnitTypeClass::As_Reference((UnitType)type).IsGapper) {
            cells = TF_MOBILE_GAP_RADIUS_CELLS;
        } else if (type == UNIT_MRJ) {
            cells = TF_STEALTH_JAMMER_SENSE_CELLS;
        }
    }
    return cells * CELL_LEPTON_W;
}

int TF_Range_Ring_Leptons(TechnoClass const* techno, bool* octagon, bool* weapon)
{
    if (octagon != NULL) {
        *octagon = true;
    }
    if (weapon != NULL) {
        *weapon = false;
    }
    if (techno == NULL) {
        return 0;
    }
    if (techno->What_Am_I() == RTTI_BUILDING) {
        return TF_Range_Ring_Leptons(RTTI_BUILDING, ((BuildingClass const*)techno)->Class->Type, octagon, weapon);
    }
    if (techno->What_Am_I() != RTTI_UNIT) {
        return 0;
    }
    UnitClass const* unit = (UnitClass const*)techno;
    if (unit->Class->IsDeployToFire && unit->Class->PrimaryWeapon != NULL
        && unit->DeployState == UnitClass::DEPLOY_DEPLOYED) {
        if (weapon != NULL) {
            *weapon = true;
        }
        return unit->Class->PrimaryWeapon->Range + unit->Class->PrimaryOffset;
    }
    return TF_Range_Ring_Leptons(RTTI_UNIT, unit->Class->Type, octagon, weapon);
}

// True for a type whose reach the game measures from the centre of the cell it stands on.
static bool TF_Ring_From_Cell(RTTIType what, int type)
{
    if (what == RTTI_BUILDING) {
        return type == STRUCT_GAP || type == STRUCT_TSPULS;
    }
    return what == RTTI_UNIT && type >= 0 && type < UNIT_COUNT && UnitTypeClass::As_Reference((UnitType)type).IsGapper;
}

COORDINATE TF_Range_Ring_Centre(BuildingTypeClass const* type, COORDINATE centre, bool weapon)
{
    if (TF_Ring_From_Cell(RTTI_BUILDING, type->Type)) {
        return Cell_Coord(Coord_Cell(centre));
    }
    if (!weapon) {
        return centre;
    }
    return Coord_Move(Coord_Move(centre, DIR_N, type->VerticalOffset), DIR_E, type->HorizontalOffset);
}

COORDINATE TF_Range_Ring_Centre(TechnoClass const* techno, bool weapon)
{
    RTTIType const what = techno->What_Am_I();
    int const type = (what == RTTI_BUILDING) ? (int)((BuildingClass const*)techno)->Class->Type
                     : (what == RTTI_UNIT)   ? (int)((UnitClass const*)techno)->Class->Type
                                             : -1;
    if (TF_Ring_From_Cell(what, type)) {
        return Cell_Coord(Coord_Cell(techno->Center_Coord()));
    }
    return weapon ? techno->Fire_Data(0).Center : techno->Center_Coord();
}
