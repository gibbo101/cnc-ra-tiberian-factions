/*
**	The mod's lists of like buildings, vehicles and ships against what the game's own tables say of each.
*/
#include "function.h"
#include "tables.h"
#include "tf_test.h"

namespace
{
    // Every type sits at its own number under a name of its own that leads back to it.
    template <class T, class E> void Check_Names(int count)
    {
        for (int i = 0; i < count; i++) {
            T const& type = T::As_Reference((E)i);
            CHECK_EQ(type.Type, i);
            if (T::From_Name(type.IniName) != (E)i) {
                printf("    %s, number %d:\n", type.IniName, i);
                CHECK_EQ(T::From_Name(type.IniName), i);
            }
        }
    }

    BuildingTypeClass const& Building(int type)
    {
        return BuildingTypeClass::As_Reference((StructType)type);
    }

    // Fails with the building's name when the two answers differ.
    void Check_Building(BuildingTypeClass const& type, bool listed, bool wanted)
    {
        if (listed != wanted) {
            printf("    %s:\n", type.IniName);
            CHECK_EQ(listed, wanted);
        }
    }
} // namespace

TF_TEST(Types_every_name_leads_to_its_own_type)
{
    TF_Test_Tables();
    Check_Names<BuildingTypeClass, StructType>(STRUCT_COUNT);
    Check_Names<UnitTypeClass, UnitType>(UNIT_COUNT);
    Check_Names<InfantryTypeClass, InfantryType>(INFANTRY_COUNT);
    Check_Names<AircraftTypeClass, AircraftType>(AIRCRAFT_COUNT);
    Check_Names<VesselTypeClass, VesselType>(VESSEL_COUNT);
}

TF_TEST(Types_the_rules_were_read)
{
    TF_Test_Tables();
    CHECK(RuleINI.Is_Present("TDGFACT"));
    CHECK(Building(STRUCT_TDGFACT).MaxStrength > 0);
}

TF_TEST(Types_every_yard_that_builds_buildings_is_listed)
{
    TF_Test_Tables();
    for (int i = 0; i < STRUCT_COUNT; i++) {
        BuildingTypeClass const& type = Building(i);
        Check_Building(type, type.Is_Construction_Yard(), type.ToBuild == RTTI_BUILDINGTYPE);
    }
}

TF_TEST(Types_every_aircraft_factory_is_a_pad_or_a_strip)
{
    TF_Test_Tables();
    for (int i = 0; i < STRUCT_COUNT; i++) {
        BuildingTypeClass const& type = Building(i);
        Check_Building(type, type.Is_Helipad() || type.Is_Plane_Base(), type.ToBuild == RTTI_AIRCRAFTTYPE);
        CHECK(!(type.Is_Helipad() && type.Is_Airstrip()));
        CHECK(!type.Is_Plane_Base() || type.Is_Airstrip());
    }
}

TF_TEST(Types_nods_airstrip_delivers_vehicles)
{
    TF_Test_Tables();
    CHECK(Building(STRUCT_TDAFLD).Is_Airstrip());
    CHECK(!Building(STRUCT_TDAFLD).Is_Plane_Base());
    CHECK_EQ(Building(STRUCT_TDAFLD).ToBuild, RTTI_UNITTYPE);
}

TF_TEST(Types_every_refinery_stores_what_it_takes_in)
{
    TF_Test_Tables();
    for (int i = 0; i < STRUCT_COUNT; i++) {
        BuildingTypeClass const& type = Building(i);
        if (type.Is_Refinery()) {
            Check_Building(type, type.Capacity > 0, true);
            CHECK(!type.Is_Repair_Bay());
        }
    }
}

TF_TEST(Types_a_buildings_era_follows_its_name)
{
    TF_Test_Tables();
    for (int i = 0; i < STRUCT_COUNT; i++) {
        BuildingTypeClass const& type = Building(i);
        CHECK(!type.Is_TS_Era() || type.Is_Tiberian_Era());
        if (type.Is_TS_Era()) {
            Check_Building(type, strncmp(type.IniName, "TS", 2) == 0, true);
        }
    }
    CHECK(!Building(STRUCT_TESLA).Is_Tiberian_Era());
    CHECK(!Building(STRUCT_AFACT).Is_Tiberian_Era());
    CHECK(Building(STRUCT_TDOBLI).Is_Tiberian_Era());
    CHECK(!Building(STRUCT_TDOBLI).Is_TS_Era());
    CHECK(Building(STRUCT_TSNOBEL).Is_TS_Era());
    CHECK(Building(STRUCT_TSNGATEH).Is_TS_Era());
    CHECK(Building(STRUCT_TDNGATEH).Is_Tiberian_Era());
    CHECK(!Building(STRUCT_SVGATEH).Is_Tiberian_Era());
}

TF_TEST(Types_an_mcv_is_no_harvester)
{
    TF_Test_Tables();
    int mcvs = 0, harvesters = 0;
    for (int i = 0; i < UNIT_COUNT; i++) {
        UnitTypeClass const& type = UnitTypeClass::As_Reference((UnitType)i);
        CHECK(!(type.Is_MCV() && type.IsToHarvest));
        CHECK(!type.Is_TD_Dinosaur() || (!type.Is_MCV() && !type.IsToHarvest));
        mcvs += type.Is_MCV();
        harvesters += type.IsToHarvest;
    }
    // A mobile yard for each side's own construction yard, the campaigns' two included.
    int yards = 0;
    for (int i = 0; i < STRUCT_COUNT; i++) {
        yards += Building(i).Is_Construction_Yard();
    }
    CHECK_EQ(mcvs, yards);
    CHECK(harvesters > 0);
}

// Ships the mod's rules leave to the game's own files aren't checked: MSUB comes from Aftermath's.
TF_TEST(Types_every_ship_that_dives_is_a_submarine)
{
    TF_Test_Tables();
    for (int i = 0; i < VESSEL_COUNT; i++) {
        VesselTypeClass const& type = VesselTypeClass::As_Reference((VesselType)i);
        if (RuleINI.Is_Present(type.IniName) && type.Is_Submarine() != (type.IsCloakable != 0)) {
            printf("    %s:\n", type.IniName);
            CHECK_EQ(type.Is_Submarine(), type.IsCloakable);
        }
    }
}

TF_TEST(Types_a_building_type_past_the_scan_mask_sets_its_vanilla_twins_bit)
{
    TF_Test_Tables();
    for (int i = 0; i < STRUCT_COUNT; i++) {
        BuildingTypeClass const& type = Building(i);
        long bit = TF_Building_Scan_Bit(i);
        if (type.Is_Construction_Yard()) {
            Check_Building(type, bit == STRUCTF_CONST, true);
        }
        if (type.Is_Refinery()) {
            Check_Building(type, bit == STRUCTF_REFINERY, true);
        }
        if (type.Is_Helipad()) {
            Check_Building(type, bit == STRUCTF_HELIPAD, true);
        }
        if (type.Is_Airstrip()) {
            Check_Building(type, bit == STRUCTF_AIRSTRIP, true);
        }
        if (type.Is_Repair_Bay()) {
            Check_Building(type, bit == STRUCTF_REPAIR, true);
        }
        if (TF_Is_Radar((StructType)i)) {
            Check_Building(type, bit == STRUCTF_RADAR, true);
        }
    }
}
