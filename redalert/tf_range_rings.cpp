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
            return building.PrimaryWeapon->Range;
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

int TF_Range_Ring_Leptons(TechnoClass const* techno, bool* octagon)
{
    if (techno != NULL && techno->What_Am_I() == RTTI_BUILDING) {
        return TF_Range_Ring_Leptons(RTTI_BUILDING, ((BuildingClass const*)techno)->Class->Type, octagon);
    }
    if (techno != NULL && techno->What_Am_I() == RTTI_UNIT) {
        return TF_Range_Ring_Leptons(RTTI_UNIT, ((UnitClass const*)techno)->Class->Type, octagon);
    }
    if (octagon != NULL) {
        *octagon = false;
    }
    return 0;
}
