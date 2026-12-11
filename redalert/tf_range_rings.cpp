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

int TF_Range_Ring_Leptons(RTTIType what, int type, bool* octagon)
{
    if (octagon != NULL) {
        *octagon = false;
    }
    int cells = 0;
    if (what == RTTI_BUILDING && type >= 0 && type < STRUCT_COUNT) {
        BuildingTypeClass const& building = BuildingTypeClass::As_Reference((StructType)type);
        if (type == STRUCT_GAP) {
            cells = Rule.GapShroudRadius;
        } else if (type == STRUCT_TDSTEALTH || type == STRUCT_TSNSTLH) {
            cells = TF_STEALTH_RADIUS_CELLS;
        } else if (type == STRUCT_TSSGEND) {
            cells = TF_MOBILE_STEALTH_RADIUS_CELLS;
        } else if (type == STRUCT_TSDPSA) {
            cells = TF_SENSOR_RADIUS_CELLS;
        } else if (type == STRUCT_TSPULS) {
            cells = TF_EMP_CANNON_RANGE_CELLS;
        } else if (building.PrimaryWeapon != NULL) {
            if (octagon != NULL) {
                *octagon = true;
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

// The building a vehicle sets down as to fire, or STRUCT_NONE for one that fires as itself once set down.
static StructType Fires_Set_Down_As(UnitClass const* unit)
{
    return *unit == UNIT_TSART2 ? unit->TF_Deploys_Into() : STRUCT_NONE;
}

bool TF_Deploys_To_Fire(TechnoClass const* techno)
{
    if (techno->What_Am_I() == RTTI_UNIT) {
        UnitClass const* unit = (UnitClass const*)techno;
        return Fires_Set_Down_As(unit) != STRUCT_NONE || unit->Class->IsDeployToFire;
    }
    if (techno->What_Am_I() == RTTI_BUILDING) {
        StructType const type = ((BuildingClass const*)techno)->Class->Type;
        return type == STRUCT_TSART2D;
    }
    return false;
}

int TF_Range_Ring_Leptons(TechnoClass const* techno, bool* octagon, bool packed_reach)
{
    if (octagon != NULL) {
        *octagon = false;
    }
    if (techno == NULL) {
        return 0;
    }
    if (techno->What_Am_I() == RTTI_BUILDING) {
        return TF_Range_Ring_Leptons(RTTI_BUILDING, ((BuildingClass const*)techno)->Class->Type, octagon);
    }
    if (techno->What_Am_I() != RTTI_UNIT) {
        return 0;
    }
    UnitClass const* unit = (UnitClass const*)techno;
    StructType const set_down = Fires_Set_Down_As(unit);
    if (set_down != STRUCT_NONE) {
        return packed_reach ? TF_Range_Ring_Leptons(RTTI_BUILDING, set_down, octagon) : 0;
    }
    if (unit->Class->IsDeployToFire && unit->Class->PrimaryWeapon != NULL
        && (packed_reach || unit->DeployState == UnitClass::DEPLOY_DEPLOYED)) {
        if (octagon != NULL) {
            *octagon = true;
        }
        return unit->Class->PrimaryWeapon->Range + unit->Class->PrimaryOffset;
    }
    return TF_Range_Ring_Leptons(RTTI_UNIT, unit->Class->Type, octagon);
}

COORDINATE TF_Range_Ring_Centre(BuildingTypeClass const* type, COORDINATE centre, bool weapon)
{
    if (!weapon) {
        return centre;
    }
    return Coord_Move(Coord_Move(centre, DIR_N, type->VerticalOffset), DIR_E, type->HorizontalOffset);
}

COORDINATE TF_Range_Ring_Centre(TechnoClass const* techno, bool weapon, bool packed_reach)
{
    if (techno->What_Am_I() == RTTI_UNIT && packed_reach) {
        StructType const set_down = Fires_Set_Down_As((UnitClass const*)techno);
        if (set_down != STRUCT_NONE) {
            BuildingTypeClass const& building = BuildingTypeClass::As_Reference(set_down);
            COORDINATE const plot = building.Coord_Fixup(Cell_Coord(Coord_Cell(techno->Center_Coord())));
            return TF_Range_Ring_Centre(&building, BuildingClass::Center_Of_Plot(plot, building.Size), weapon);
        }
    }
    return weapon ? techno->Fire_Data(0).Center : techno->Center_Coord();
}
