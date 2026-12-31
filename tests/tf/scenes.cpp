/*
**	Units and buildings put down in a real game to see what they do. The scenes share one game without computer
**	players, so nothing on the map acts but what a scene places; each scene clears up after itself.
*/
#include "host.h"
#include "tf_environment.h"
#include "tf_settings.h"
#include "tf_test.h"

#include <algorithm>

namespace
{
    const int NOD = 0;
    const int GDI = 1;
    const int TS_GDI = 2;
    const int ALLIES = 3;
    const int BEATEN = 4; // loses in its scene, so no other scene uses it
    const int LONGEST_SALE = 300;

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
        TfHostPlayer allies = {HOUSE_ENGLAND, false, 3};
        TfHostPlayer beaten = {HOUSE_USSR, false, 4};
        game.Players.push_back(nod);
        game.Players.push_back(gdi);
        game.Players.push_back(ts_gdi);
        game.Players.push_back(allies);
        game.Players.push_back(beaten);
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

    /*
    **	A building going up. One put down on ground its owner has seen would open at once, without a builder.
    */
    class Rising
    {
    public:
        Rising(StructType type, int player)
            : Object(new BuildingClass(type, TF_Host_House(player)->Class->House))
        {
            CELL cell = Find_Open(3, LAND_CLEAR);
            Object->Mission = MISSION_CONSTRUCTION;
            CHECK(cell != 0 && Object->Unlimbo(Cell_Coord(cell), DIR_N));
            CHECK(!Object->HasOpened);
        }
        ~Rising(void)
        {
            delete Object;
        }
        BuildingClass* operator->(void)
        {
            return Object;
        }
        BuildingClass* Object;
    };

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
    **	Puts a building down with no crew to leave behind, ready to sell; NULL, with the check failed, without room.
    */
    BuildingClass* For_Sale(StructType type, int player)
    {
        BuildingClass* building = new BuildingClass(type, TF_Host_House(player)->Class->House);
        CELL cell = Find_Open(3, LAND_CLEAR);
        bool stands = cell != 0 && building->Unlimbo(Cell_Coord(cell), DIR_N);
        CHECK(stands);
        if (!stands) {
            delete building;
            return NULL;
        }
        building->IsSurvivorless = true;
        for (int i = 0; i < LONGEST_SALE && !building->Can_Demolish(); i++) {
            TF_Host_Step();
        }
        return building;
    }

    /*
    **	Sells the building, and checks that its owner alone hears the line, once.
    */
    void Check_Sale(BuildingClass* building, int player, const char* line)
    {
        TF_Host_Forget_Speech();
        building->Sell_Back(1);
        for (int i = 0; i < LONGEST_SALE && building->IsActive; i++) {
            TF_Host_Step();
        }
        CHECK(!building->IsActive);
        for (int i = 0; i < Session.Players.Count(); i++) {
            CHECK_EQ(TF_Host_Heard(i, line), i == player ? 1 : 0);
        }
    }

    void Check_Plant_Sale(StructType type, int player, const char* line)
    {
        BuildingClass* plant = For_Sale(type, player);
        if (plant != NULL) {
            Check_Sale(plant, player, line);
        }
    }

    const int SPILL_LOOK = 5; // cells round a fallen building a scene looks for its spill in
    const int DENSE = 11;     // OverlayData of a full cell

    bool Is_Ore(OverlayType overlay)
    {
        return overlay >= OVERLAY_GOLD1 && overlay <= OVERLAY_GOLD4;
    }

    /*
    **	The bails of Ore, or of Tiberium, lying round the cell.
    */
    int Bails_Round(CELL cell, bool ore)
    {
        int bails = 0;
        for (int y = -SPILL_LOOK; y <= SPILL_LOOK; y++) {
            for (int x = -SPILL_LOOK; x <= SPILL_LOOK; x++) {
                CellClass const& at = Map[XY_Cell(Cell_X(cell) + x, Cell_Y(cell) + y)];
                if (ore ? Is_Ore(at.Overlay) : TF_Is_Tiberium(at.Overlay)) {
                    bails += at.OverlayData + 1;
                }
            }
        }
        return bails;
    }

    void Lay(CELL cell, OverlayType overlay, int density)
    {
        Map[cell].Overlay = overlay;
        Map[cell].OverlayData = density;
        Map[cell].Recalc_Attributes();
    }

    void Clear_Round(CELL cell)
    {
        for (int y = -SPILL_LOOK; y <= SPILL_LOOK; y++) {
            for (int x = -SPILL_LOOK; x <= SPILL_LOOK; x++) {
                CellClass& at = Map[XY_Cell(Cell_X(cell) + x, Cell_Y(cell) + y)];
                at.Smudge = SMUDGE_NONE;
                Lay(at.Cell_Number(), OVERLAY_NONE, 0);
            }
        }
    }

    /*
    **	Destroys the player's only store, half full, and checks how many bails lie there, once the blast is over too.
    */
    void Check_Spill(StructType type, int player, bool ore, bool spills)
    {
        const int BLAST = 40;
        int units = Units.Count();
        CELL cell = Find_Open(SPILL_LOOK + 1, LAND_CLEAR);
        BuildingClass* store = new BuildingClass(type, TF_Host_House(player)->Class->House);
        bool stands = cell != 0 && store->Unlimbo(Cell_Coord(cell), DIR_N);
        CHECK(stands);
        if (!stands) {
            delete store;
            return;
        }
        store->IsSurvivorless = true;
        for (int i = 0; i < LONGEST_SALE && !store->HasOpened; i++) {
            TF_Host_Step();
        }
        while (Units.Count() > units) { // the refinery's free harvester
            delete Units.Ptr(Units.Count() - 1);
        }
        HouseClass* house = TF_Host_House(player);
        int held = store->Class->Capacity / 2;
        house->Tiberium = house->Capacity / 2;
        int damage = store->Strength;
        store->Take_Damage(damage, 0, WARHEAD_AP, NULL, true);
        for (int i = 0; i < LONGEST_SALE && store->IsActive; i++) {
            TF_Host_Step();
        }
        CHECK(!store->IsActive);
        int wanted = spills ? held / Rule.GoldValue : 0;
        CHECK_EQ(Bails_Round(cell, ore), wanted);
        CHECK_EQ(Bails_Round(cell, !ore), 0);
        CHECK_EQ(house->Tiberium, 0);
        for (int i = 0; i < BLAST; i++) {
            TF_Host_Step();
        }
        CHECK(Bails_Round(cell, ore) >= wanted);
        Clear_Round(cell);
    }

    /*
    **	Lets a cell of Tiberium reach out many times over beside another resource, and tells what the other became.
    */
    OverlayType Beside_Tiberium(OverlayType other, int density)
    {
        CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
        Lay(cell, OVERLAY_TIB01, density);
        Lay(cell + 1, other, 5);
        for (int i = 0; i < 200; i++) {
            if (Map[cell].Can_Tiberium_Spread()) {
                TF_Tiberium_Takes_Ore(Map[cell]);
            }
        }
        OverlayType became = Map[cell + 1].Overlay;
        CHECK_EQ(Map[cell + 1].OverlayData, 5);
        Clear_Round(cell);
        return became;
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
    Check_Plant_Sale(STRUCT_TDNUKE, NOD, "TDSTRUSLD1");
    Check_Plant_Sale(STRUCT_TSPOWR, TS_GDI, "TSSTRUSLD1");
}

TF_TEST(Scene_a_yard_with_no_room_for_its_mcv_is_paid_for)
{
    Start();
    BuildingClass* yard = For_Sale(STRUCT_TDNFACT, NOD);
    if (yard == NULL) {
        return;
    }
    CELL place = Coord_Cell(Adjacent_Cell(yard->Coord, DIR_SE));
    Map[place].Overlay = OVERLAY_BRICK_WALL;
    Map[place].Recalc_Attributes();
    yard->ArchiveTarget = ::As_Target(place);
    int credits = TF_Host_House(NOD)->Available_Money();
    int refund = yard->Refund_Amount();
    Check_Sale(yard, NOD, "TDSTRUSLD1");
    CHECK(refund > 0);
    CHECK_EQ(TF_Host_House(NOD)->Available_Money(), credits + refund);
    // The wall kept this cell's piece of the yard's concrete from being cleared.
    Map[place].Overlay = OVERLAY_NONE;
    Map[place].Smudge = SMUDGE_NONE;
    Map[place].Owner = HOUSE_NONE;
    Map[place].Recalc_Attributes();
}

// Sold from the bay it stands on. Only the RA announcer has the line, and the Allies aren't the game's first player.
TF_TEST(Scene_the_announcer_says_a_unit_is_sold_to_its_owner_once)
{
    Start();
    CELL cell = Find_Open(3, LAND_CLEAR);
    UnitClass* jeep = new UnitClass(UNIT_JEEP, TF_Host_House(ALLIES)->Class->House);
    CHECK(jeep->Unlimbo(Cell_Coord(cell), DIR_N));
    jeep->Mark(MARK_UP);
    Building bay(STRUCT_REPAIR, ALLIES, cell);
    jeep->Coord = bay->Center_Coord();
    jeep->Mark(MARK_DOWN);
    CHECK_EQ(jeep->Transmit_Message(RADIO_HELLO, bay.Object), RADIO_ROGER);
    int credits = TF_Host_House(ALLIES)->Available_Money();
    int refund = jeep->Refund_Amount();
    TF_Host_Forget_Speech();
    bay->Status = 0;
    bay->Mission = MISSION_DECONSTRUCTION;
    bay->Mission_Deconstruction();
    CHECK(!jeep->IsActive);
    CHECK_EQ(TF_Host_House(ALLIES)->Available_Money(), credits + refund);
    for (int i = 0; i < Session.Players.Count(); i++) {
        CHECK_EQ(TF_Host_Heard(i, "UNITSLD1"), i == ALLIES ? 1 : 0);
    }
}

TF_TEST(Scene_a_store_spills_what_it_held)
{
    Start();
    Check_Spill(STRUCT_STORAGE, ALLIES, true, true);
    Check_Spill(STRUCT_REFINERY, ALLIES, true, true);
    Check_Spill(STRUCT_TDSILO, GDI, false, true);
    Check_Spill(STRUCT_TDPROC, GDI, false, true);
    Check_Spill(STRUCT_TSSILO, TS_GDI, false, true);
    Check_Spill(STRUCT_TSPROC, TS_GDI, false, true);
}

TF_TEST(Scene_a_store_spills_nothing_with_the_switch_off)
{
    Start();
    TF_Test_Write("tf_settings.ini", "[Environment]\r\nSpills=0\r\n");
    TF_Settings_Load(true);
    Check_Spill(STRUCT_TDSILO, GDI, false, false);
    TF_Test_Write("tf_settings.ini", "");
    TF_Settings_Load(true);
}

TF_TEST(Scene_a_sold_store_spills_nothing)
{
    Start();
    BuildingClass* silo = For_Sale(STRUCT_TDSILO, NOD);
    if (silo == NULL) {
        return;
    }
    CELL cell = Coord_Cell(silo->Coord);
    TF_Host_House(NOD)->Tiberium = silo->Class->Capacity;
    Check_Sale(silo, NOD, "TDSTRUSLD1");
    CHECK_EQ(Bails_Round(cell, false), 0);
}

TF_TEST(Scene_dense_tiberium_takes_over_ore)
{
    Start();
    CHECK_EQ(Beside_Tiberium(OVERLAY_GOLD2, DENSE), OVERLAY_TIB01);
    CHECK_EQ(Beside_Tiberium(OVERLAY_GOLD2, 3), OVERLAY_GOLD2);
    CHECK_EQ(Beside_Tiberium(OVERLAY_GEMS1, DENSE), OVERLAY_GEMS1);
    TF_Test_Write("tf_settings.ini", "[Environment]\r\nTakeover=0\r\n");
    TF_Settings_Load(true);
    CHECK_EQ(Beside_Tiberium(OVERLAY_GOLD2, DENSE), OVERLAY_GOLD2);
    TF_Test_Write("tf_settings.ini", "");
    TF_Settings_Load(true);
}

// Each shell flies its last cells to the ground. TD's take nothing from the Tiberium there.
TF_TEST(Scene_every_tank_shell_leaves_a_crater)
{
    Start();
    const int LONGEST_FLIGHT = 60;
    char const* const guns[] = {"75mm", "90mm", "105mm", "120mm", "TD75mm", "TD105mm", "TD120mm", "TS90mm", "TS120mm"};
    for (char const* gun : guns) {
        WeaponTypeClass const* weapon = NULL;
        for (int i = 0; i < Weapons.Count(); i++) {
            if (stricmp(Weapons.Ptr(i)->IniName, gun) == 0) {
                weapon = Weapons.Ptr(i);
            }
        }
        CHECK(weapon != NULL);
        CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
        if (weapon == NULL || cell == 0) {
            continue;
        }
        BulletType type = weapon->Bullet->Type;
        Lay(cell, OVERLAY_TIB01, DENSE);
        BulletClass* shell = new BulletClass(
            type, ::As_Target(cell), NULL, weapon->Attack, (WarheadType)weapon->WarheadPtr->ID, weapon->MaxSpeed);
        CHECK(shell->Unlimbo(Cell_Coord(cell - 3), DIR_E));
        for (int i = 0; i < LONGEST_FLIGHT; i++) {
            TF_Host_Step();
        }
        CHECK(Map[cell].Smudge >= SMUDGE_CRATER1 && Map[cell].Smudge <= SMUDGE_CRATER6);
        if (type == BULLET_TDAPDS) {
            CHECK_EQ(Map[cell].OverlayData, DENSE);
        }
        Clear_Round(cell);
    }
}

TF_TEST(Scene_a_building_lost_while_going_up_leaves_power_and_storage_alone)
{
    Start();
    HouseClass* house = TF_Host_House(GDI);
    int drain = house->Drain;
    int capacity = house->Capacity;
    {
        Rising silo(STRUCT_TDSILO, GDI);
    }
    CHECK_EQ(house->Drain, drain);
    CHECK_EQ(house->Capacity, capacity);
}

TF_TEST(Scene_a_building_captured_while_going_up_counts_once_for_its_new_owner)
{
    Start();
    HouseClass* old_owner = TF_Host_House(GDI);
    HouseClass* new_owner = TF_Host_House(NOD);
    int old_drain = old_owner->Drain, old_capacity = old_owner->Capacity;
    int new_drain = new_owner->Drain, new_capacity = new_owner->Capacity;
    {
        Rising silo(STRUCT_TDSILO, GDI);
        CHECK(silo->Captured(new_owner));
        CHECK_EQ(old_owner->Drain, old_drain);
        CHECK_EQ(old_owner->Capacity, old_capacity);
        CHECK_EQ(new_owner->Capacity, new_capacity + silo->Class->Capacity);
    }
    CHECK_EQ(new_owner->Drain, new_drain);
    CHECK_EQ(new_owner->Capacity, new_capacity);
}

// The turbine is given a drain, as the real one has none.
TF_TEST(Scene_a_plug_fitted_while_its_host_goes_up_draws_power_once)
{
    Start();
    HouseClass* house = TF_Host_House(TS_GDI);
    int drain = house->Drain;
    BuildingTypeClass& turbine = BuildingTypeClass::As_Reference(STRUCT_TSTURB);
    int real = turbine.Drain;
    turbine.Drain = 10;
    {
        Rising plant(STRUCT_TSPOWR, TS_GDI);
        CELL cell = Coord_Cell(plant->Coord) + *plant->Occupy_List();
        BuildingClass* plug = new BuildingClass(STRUCT_TSTURB, house->Class->House);
        CHECK(plug->Unlimbo(Cell_Coord(cell), DIR_N));
        CHECK_EQ(plant->UpgradeLevel, 1);
        CHECK_EQ(house->Drain, drain);
        plant->Grand_Opening();
        CHECK_EQ(house->Drain, drain + 10);
    }
    CHECK_EQ(house->Drain, drain);
    turbine.Drain = real;
}

// The map is closed in round the jeep, so there's nowhere else to go.
TF_TEST(Scene_a_vehicle_with_nowhere_to_scatter_stays_put)
{
    Start();
    CELL cell = Find_Open(2, LAND_CLEAR);
    Vehicle jeep(UNIT_JEEP, GDI, cell);
    jeep->Mission = MISSION_GUARD;
    int x = Map.MapCellX, y = Map.MapCellY, width = Map.MapCellWidth, height = Map.MapCellHeight;
    Map.MapCellX = Cell_X(cell);
    Map.MapCellY = Cell_Y(cell);
    Map.MapCellWidth = Map.MapCellHeight = 1;
    jeep->Scatter(0, true, true);
    Map.MapCellX = x;
    Map.MapCellY = y;
    Map.MapCellWidth = width;
    Map.MapCellHeight = height;
    CHECK_EQ(jeep->NavCom, TARGET_NONE);
}

// Its last units go while it waits to be blown up.
TF_TEST(Scene_a_beaten_player_is_announced_once)
{
    Start();
    HouseClass* house = TF_Host_House(BEATEN);
    int before = TF_Host_Defeats();
    house->IsToDie = true;
    house->BorrowedTime = 10;
    for (int i = Units.Count() - 1; i >= 0; i--) {
        if (Units.Ptr(i)->House == house) {
            delete Units.Ptr(i);
        }
    }
    for (int i = Infantry.Count() - 1; i >= 0; i--) {
        if (Infantry.Ptr(i)->House == house) {
            delete Infantry.Ptr(i);
        }
    }
    for (int i = 0; i < 30; i++) {
        TF_Host_Step();
    }
    CHECK(house->IsDefeated);
    CHECK(!house->IsToDie);
    CHECK_EQ(TF_Host_Defeats() - before, 1);
}

// Left to the map's own growth, with the Ore walled in by the Tiberium beside it.
TF_TEST(Scene_dense_tiberium_takes_over_ore_as_the_map_grows)
{
    Start();
    const int LONGEST_WAIT = 200000;
    CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
    Lay(cell, OVERLAY_GOLD1, 5);
    for (FacingType face = FACING_N; face < FACING_COUNT; face++) {
        Lay(Map[cell].Adjacent_Cell(face)->Cell_Number(), OVERLAY_TIB01, DENSE);
    }
    for (int i = 0; i < LONGEST_WAIT && Map[cell].Overlay != OVERLAY_TIB01; i++) {
        Map.MapClass::Logic();
    }
    CHECK_EQ(Map[cell].Overlay, OVERLAY_TIB01);
    Clear_Round(cell);
}

// The run stops at the map's edge, but not before the bomb meant for the target.
TF_TEST(Scene_the_orca_bomber_hits_a_target_on_the_maps_edge)
{
    Start();
    const int LONGEST_PASS = 400;
    CELL cell = 0;
    for (int y = 3; y < Map.MapCellHeight - 3 && cell == 0; y++) {
        CELL at = XY_Cell(Map.MapCellX + Map.MapCellWidth - 1, Map.MapCellY + y);
        if (Is_Open(at, 0, LAND_CLEAR)) {
            cell = at;
        }
    }
    Building target(STRUCT_STORAGE, NOD, cell);
    AircraftClass* orca = new AircraftClass(AIRCRAFT_TSORCAB, TF_Host_House(TS_GDI)->Class->House);
    orca->Height = ObjectClass::FLIGHT_LEVEL;
    ScenarioInit++;
    CHECK(orca->Unlimbo(Cell_Coord(cell - 9), DIR_E));
    ScenarioInit--;
    orca->Assign_Target(target->As_Target());
    orca->Assign_Mission(MISSION_ATTACK);
    orca->Commence();
    int nearest = 9999;
    for (int i = 0; i < LONGEST_PASS && orca->Ammo > 7; i++) {
        int ammo = orca->Ammo;
        target->Strength = target->Class->MaxStrength;
        TF_Host_Step();
        if (orca->Ammo < ammo) {
            nearest = std::min(nearest, Distance(orca->Center_Coord(), As_Coord(target->As_Target())));
        }
    }
    CHECK_EQ(orca->Ammo, 7);
    CHECK(nearest < CELL_LEPTON_W / 2);
    delete orca;
}

// Each of the bomber's two passes lays its five bombs in a line across the target, about a cell apart.
TF_TEST(Scene_the_orca_bomber_lays_five_bombs_across_the_target_each_pass)
{
    Start();
    const int LONGEST_SORTIE = 1500;
    int const from[][2] = {{-9, 0}, {0, -9}, {8, 8}, {-8, 5}, {3, 0}};
    for (auto const& start : from) {
        CELL cell = 0;
        for (CELL at = 0; at < MAP_CELL_TOTAL && cell == 0; at++) {
            int x = Cell_X(at) - Map.MapCellX, y = Cell_Y(at) - Map.MapCellY;
            if (x >= 12 && y >= 12 && x < Map.MapCellWidth - 12 && y < Map.MapCellHeight - 12
                && Is_Open(at, 2, LAND_CLEAR)) {
                cell = at;
            }
        }
        Building target(STRUCT_POWER, NOD, cell);
        COORDINATE centre = As_Coord(target->As_Target());
        CELL off = XY_Cell(Cell_X(cell) + start[0], Cell_Y(cell) + start[1]);
        AircraftClass* orca = new AircraftClass(AIRCRAFT_TSORCAB, TF_Host_House(TS_GDI)->Class->House);
        orca->Height = ObjectClass::FLIGHT_LEVEL;
        ScenarioInit++; // in the air, whatever is on the ground
        CHECK(orca->Unlimbo(Cell_Coord(off), DIR_N));
        ScenarioInit--;
        orca->Assign_Target(target->As_Target());
        orca->Assign_Mission(MISSION_ATTACK);
        orca->Commence();
        std::vector<COORDINATE> bombs;
        for (int i = 0; i < LONGEST_SORTIE && orca->Ammo > 0; i++) {
            int ammo = orca->Ammo;
            target->Strength = target->Class->MaxStrength;
            TF_Host_Step();
            if (orca->Ammo < ammo) {
                bombs.push_back(orca->Center_Coord());
            }
        }
        CHECK_EQ(bombs.size(), 10);
        for (size_t i = 0; i < bombs.size(); i++) {
            if (i % 5 != 0) {
                CHECK(Distance(bombs[i - 1], bombs[i]) > CELL_LEPTON_W * 3 / 4);
            }
            if (i % 5 == 2) {
                CHECK(Distance(bombs[i], centre) < CELL_LEPTON_W * 3 / 4);
            }
        }
        delete orca;
    }
}
