#include "function.h"
#include "tables.h"

void TF_Test_Tables(void)
{
    static bool filled = false;
    if (filled) {
        return;
    }
    filled = true;
    HouseTypes.Set_Heap(HOUSE_COUNT);
    BuildingTypes.Set_Heap(MAX_BUILDING_TYPES);
    AircraftTypes.Set_Heap(AIRCRAFT_COUNT);
    InfantryTypes.Set_Heap(INFANTRY_COUNT);
    BulletTypes.Set_Heap(BULLET_COUNT);
    AnimTypes.Set_Heap(ANIM_COUNT);
    UnitTypes.Set_Heap(MAX_UNIT_TYPES);
    VesselTypes.Set_Heap(VESSEL_COUNT);
    HouseTypeClass::Init_Heap();
    BuildingTypeClass::Init_Heap();
    AircraftTypeClass::Init_Heap();
    InfantryTypeClass::Init_Heap();
    BulletTypeClass::Init_Heap();
    AnimTypeClass::Init_Heap();
    UnitTypeClass::Init_Heap();
    VesselTypeClass::Init_Heap();
    CCPtr<TeamTypeClass>::Set_Heap(&TeamTypes);
    CCPtr<TriggerTypeClass>::Set_Heap(&TriggerTypes);
    TeamTypes.Set_Heap(8);
    TriggerTypes.Set_Heap(8);

    RawFileClass file(TF_TEST_RULES);
    if (RuleINI.Load(file, false)) {
        Rule.Process(RuleINI);
    }
}
