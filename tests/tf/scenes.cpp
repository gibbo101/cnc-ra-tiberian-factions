/*
**	Units and buildings put down in a real game to see what they do. The scenes share one game without computer
**	players, so nothing on the map acts but what a scene places; each scene clears up after itself.
*/
#include "host.h"
#include "tf_test.h"

#include <algorithm>

namespace
{
    const int NOD = 0;
    const int GDI = 1;
    const int TS_GDI = 2;

    /*
    **	Starts the shared game, on a map with sea and shore.
    */
    void Start(void)
    {
        static bool started = false;
        if (started) {
            return;
        }
        started = true;
        TfHostGame game;
        game.Map = "scm02ea.ini";
        TfHostPlayer nod = {HOUSE_GREECE, false, 0};
        TfHostPlayer gdi = {HOUSE_SPAIN, false, 1};
        TfHostPlayer ts_gdi = {HOUSE_GERMANY, false, 2};
        game.Players.push_back(nod);
        game.Players.push_back(gdi);
        game.Players.push_back(ts_gdi);
        if (!TF_Host_Start(game)) {
            TF_Host_Exit(2);
        }
        TF_Host_Step();
    }

    /*
    **	Are all cells within `reach` of `cell` on the map, free and of this land?
    */
    bool Is_Open(CELL cell, int reach, LandType land)
    {
        for (int y = -reach; y <= reach; y++) {
            for (int x = -reach; x <= reach; x++) {
                CELL at = XY_Cell(Cell_X(cell) + x, Cell_Y(cell) + y);
                if (!Map.In_Radar(at) || Map[at].Land_Type() != land || Map[at].Cell_Occupier() != NULL
                    || Map[at].Overlay != OVERLAY_NONE) {
                    return false;
                }
            }
        }
        return true;
    }

    CELL Find_Open(int reach, LandType land)
    {
        for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
            if (Is_Open(cell, reach, land)) {
                return cell;
            }
        }
        return 0;
    }

    /*
    **	A sea cell and a clear cell ashore at most three cells apart.
    */
    void Find_Shore(CELL& sea, CELL& shore)
    {
        for (sea = 0; sea < MAP_CELL_TOTAL; sea++) {
            for (int y = -3; y <= 3 && Is_Open(sea, 1, LAND_WATER); y++) {
                for (int x = -3; x <= 3; x++) {
                    shore = XY_Cell(Cell_X(sea) + x, Cell_Y(sea) + y);
                    if (Is_Open(shore, 0, LAND_CLEAR)) {
                        return;
                    }
                }
            }
        }
        sea = shore = 0;
    }

    /*
    **	An object standing on the map for as long as the scene lasts. It guards the area, as a person's cloaked unit on
    **	plain guard never picks a target, and one with no mission isn't picked as one.
    */
    template <class T, class E> class Placed
    {
    public:
        Placed(E type, int player, CELL cell)
            : Object(new T(type, TF_Host_House(player)->Class->House))
        {
            bool stands = cell != 0 && Object->Unlimbo(Cell_Coord(cell), DIR_N);
            CHECK(stands);
            Object->Mission = MISSION_GUARD_AREA;
        }
        ~Placed(void)
        {
            delete Object;
        }
        T* operator->(void)
        {
            return Object;
        }
        T* Object;
    };
    typedef Placed<VesselClass, VesselType> Ship;
    typedef Placed<UnitClass, UnitType> Vehicle;
    typedef Placed<BuildingClass, StructType> Building;

    // What an idle ship picks to fire at by itself.
    TARGET Own_Pick(Ship& ship)
    {
        return ship->Greatest_Threat(THREAT_RANGE);
    }

    // Does a vehicle parked on the bay answer that it stands there? The bay sends it off after a repair only then.
    void Check_Repair_Bay(StructType type, int player)
    {
        CELL cell = Find_Open(3, LAND_CLEAR);
        Vehicle parked(UNIT_JEEP, player, cell);
        parked->Mark(MARK_UP);
        Building bay(type, player, cell);
        parked->Coord = bay->Center_Coord();
        parked->Mark(MARK_DOWN);
        CHECK_EQ(parked->Transmit_Message(RADIO_HELLO, bay.Object), RADIO_ROGER);
        CHECK_EQ(bay->Transmit_Message(RADIO_ON_DEPOT, parked.Object), RADIO_ROGER);
        parked->Transmit_Message(RADIO_OVER_OUT);
    }

    /*
    **	Leaves one jeep of a team on its way and looks which building it falls back to: the bay, though the power plant
    **	on its other side is a little nearer.
    */
    void Check_Fall_Back(StructType bay_type, int player)
    {
        const int TO_BAY = 10;
        const int TO_PLANT = 8;
        CELL cell = 0;
        for (CELL at = 0; at < MAP_CELL_TOTAL && cell == 0; at++) {
            if (Is_Open(at, 1, LAND_CLEAR) && Is_Open(at + TO_BAY, 3, LAND_CLEAR)
                && Is_Open(at - TO_PLANT, 3, LAND_CLEAR)) {
                cell = at;
            }
        }
        CHECK(cell != 0);
        Building bay(bay_type, player, cell + TO_BAY);
        Building plant(STRUCT_POWER, player, cell - TO_PLANT);
        Vehicle jeep(UNIT_JEEP, player, cell);
        jeep->Mission = MISSION_GUARD;

        TeamTypeClass* type = new TeamTypeClass;
        type->IsReinforcable = true;
        type->ClassCount = 1;
        type->Members[0].Class = &UnitTypeClass::As_Reference(UNIT_JEEP);
        type->Members[0].Quantity = 9;
        TeamClass* team = new TeamClass(type, TF_Host_House(player));
        CHECK(team->Add(jeep.Object));
        team->IsMoving = true;
        team->AI();
        COORDINATE to = As_Coord(team->Target);
        CHECK(Distance(to, bay->Center_Coord()) < Distance(to, plant->Center_Coord()));
        team->Remove(jeep.Object);
        delete team;
        delete type;
    }

    /*
    **	Sells a power plant and looks for the announcer's line about it.
    */
    void Check_Sale(StructType type, int player, const char* line)
    {
        const int LONGEST_SALE = 300;
        BuildingClass* plant = new BuildingClass(type, TF_Host_House(player)->Class->House);
        CHECK(plant->Unlimbo(Cell_Coord(Find_Open(3, LAND_CLEAR)), DIR_N));
        for (int i = 0; i < LONGEST_SALE && !plant->Can_Demolish(); i++) {
            TF_Host_Step();
        }
        TF_Host_Speech();
        plant->Sell_Back(1);
        for (int i = 0; i < LONGEST_SALE && plant->IsActive; i++) {
            TF_Host_Step();
        }
        CHECK(!plant->IsActive);
        std::vector<std::string> lines = TF_Host_Speech();
        CHECK_EQ(std::count(lines.begin(), lines.end(), line), 1);
    }
} // namespace

TF_TEST(Scene_nods_submarine_leaves_tanks_ashore_alone)
{
    Start();
    CELL sea, shore;
    Find_Shore(sea, shore);
    Ship sub(VESSEL_TDNSUB, NOD, sea);
    Vehicle tank(UNIT_MTANK, GDI, shore);
    CHECK(sub->In_Range(tank->As_Target()));
    CHECK_EQ(Own_Pick(sub), TARGET_NONE);
}

TF_TEST(Scene_nods_submarine_picks_a_ship)
{
    Start();
    CELL sea = Find_Open(3, LAND_WATER);
    Ship sub(VESSEL_TDNSUB, NOD, sea);
    Ship boat(VESSEL_PT, GDI, sea + 2);
    CHECK_EQ(Own_Pick(sub), boat->As_Target());
}

// The building is armed, as a person's units leave unarmed ones alone until told.
TF_TEST(Scene_nods_missile_sub_shells_any_building)
{
    Start();
    CELL sea, shore;
    Find_Shore(sea, shore);
    Ship sub(VESSEL_TDMSUB, NOD, sea);
    Building turret(STRUCT_TURRET, GDI, shore);
    CHECK_EQ(Own_Pick(sub), turret->As_Target());
}

TF_TEST(Scene_the_sonar_pulse_brings_up_every_submarine)
{
    Start();
    VesselType const subs[] = {VESSEL_SS, VESSEL_MISSILESUB, VESSEL_TDNSUB, VESSEL_TDOBLISUB, VESSEL_TDMSUB};
    HouseClass* gdi = TF_Host_House(GDI);
    for (VesselType type : subs) {
        Ship sub(type, NOD, Find_Open(1, LAND_WATER));
        sub->Cloak = CLOAKED;
        gdi->SuperWeapon[SPC_SONAR_PULSE].Enable(true, false);
        gdi->SuperWeapon[SPC_SONAR_PULSE].Forced_Charge(false);
        gdi->Place_Special_Blast(SPC_SONAR_PULSE, Coord_Cell(sub->Coord));
        CHECK_EQ(sub->Cloak, UNCLOAKING);
    }
}

TF_TEST(Scene_a_repaired_vehicle_makes_way_on_every_repair_bay)
{
    Start();
    Check_Repair_Bay(STRUCT_REPAIR, GDI);
    Check_Repair_Bay(STRUCT_TDFIX, GDI);
    Check_Repair_Bay(STRUCT_TSDEPT, TS_GDI);
}

TF_TEST(Scene_a_battered_team_falls_back_to_every_repair_bay)
{
    Start();
    Check_Fall_Back(STRUCT_REPAIR, GDI);
    Check_Fall_Back(STRUCT_TDFIX, GDI);
    Check_Fall_Back(STRUCT_TSDEPT, TS_GDI);
}

TF_TEST(Scene_the_announcer_says_a_building_is_sold)
{
    Start();
    Check_Sale(STRUCT_TDNUKE, NOD, "TDSTRUSLD1");
    Check_Sale(STRUCT_TSPOWR, TS_GDI, "TSSTRUSLD1");
}
