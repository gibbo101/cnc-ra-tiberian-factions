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

int TF_Range_Ring_Leptons(TechnoClass const* techno)
{
    if (techno == NULL) {
        return 0;
    }
    int cells = 0;
    if (techno->What_Am_I() == RTTI_BUILDING) {
        BuildingClass const* building = (BuildingClass const*)techno;
        if (*building == STRUCT_GAP) {
            cells = Rule.GapShroudRadius;
        } else if (*building == STRUCT_TDSTEALTH || *building == STRUCT_TSNSTLH) {
            cells = TF_STEALTH_RADIUS_CELLS;
        } else if (*building == STRUCT_TSSGEND) {
            cells = TF_MOBILE_STEALTH_RADIUS_CELLS;
        } else if (*building == STRUCT_TSDPSA) {
            cells = TF_SENSOR_RADIUS_CELLS;
        } else if (building->Class->PrimaryWeapon != NULL) {
            return building->Weapon_Range(0);
        }
    } else if (techno->What_Am_I() == RTTI_UNIT) {
        UnitClass const* unit = (UnitClass const*)techno;
        if (unit->Class->IsGapper) {
            cells = TF_MOBILE_GAP_RADIUS_CELLS;
        } else if (*unit == UNIT_MRJ) {
            cells = TF_STEALTH_JAMMER_SENSE_CELLS;
        }
    }
    return cells * CELL_LEPTON_W;
}
