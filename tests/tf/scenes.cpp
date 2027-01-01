/*
**	Units and buildings put down in a real game to see what they do. The scenes share one game without computer
**	players, so nothing on the map acts but what a scene places; each scene clears up after itself.
*/
#include "host.h"
#include "tf_asset_pack.h"
#include "tf_environment.h"
#include "tf_test.h"
#include "tf_smoke.h"
#include "tf_ts_maps.h"

#include <algorithm>
#include <string>

namespace
{
    const int NOD = 0;
    const int GDI = 1;
    const int TS_GDI = 2;
    const int ALLIES = 3;
    const int BEATEN = 4; // loses in its scene, so no other scene gives it anything to own
    const int LONGEST_SALE = 300;

    struct Ground
    {
        OverlayType Overlay;
        unsigned char Data;
    };

    std::vector<Ground> Read_Ground(void)
    {
        std::vector<Ground> ground;
        for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
            ground.push_back({Map[cell].Overlay, Map[cell].OverlayData});
        }
        return ground;
    }

    void Lay(CELL cell, OverlayType overlay, int density)
    {
        Map[cell].Overlay = overlay;
        Map[cell].OverlayData = density;
        Map[cell].Recalc_Attributes();
    }

    /*
    **	Starts the shared game, on a map with sea and shore, or puts back the resources and walls it started with, which
    **	grow and spread while scenes run.
    */
    void Start(void)
    {
        static std::vector<Ground> ground;
        if (!ground.empty()) {
            for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
                if (Map[cell].Overlay != ground[cell].Overlay || Map[cell].OverlayData != ground[cell].Data) {
                    Lay(cell, ground[cell].Overlay, ground[cell].Data);
                }
            }
            return;
        }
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
        ground = Read_Ground();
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
        if (cell == 0) {
            return;
        }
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

    /*
    **	The levels of a resource lying round the cell.
    */
    int Levels_Round(CELL cell, TFResourceType type)
    {
        int levels = 0;
        for (int y = -SPILL_LOOK; y <= SPILL_LOOK; y++) {
            for (int x = -SPILL_LOOK; x <= SPILL_LOOK; x++) {
                CellClass const& at = Map[XY_Cell(Cell_X(cell) + x, Cell_Y(cell) + y)];
                if (TF_Resource_Of(at.Overlay) == type) {
                    levels += at.OverlayData + 1;
                }
            }
        }
        return levels;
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

    TFStoreStruct Mix(int ore, int gems, int tiberium, int blue = 0)
    {
        TFStoreStruct mix = {};
        mix.Part[TF_RESOURCE_ORE] = ore;
        mix.Part[TF_RESOURCE_GEMS] = gems;
        mix.Part[TF_RESOURCE_TD_TIBERIUM] = tiberium;
        mix.Part[TF_RESOURCE_TD_BLUE] = blue;
        return mix;
    }

    /*
    **	Puts the player's building up and lets it open, without the refinery's free harvester. NULL if it won't stand.
    */
    BuildingClass* Open_Store(StructType type, int player, CELL cell)
    {
        int units = Units.Count();
        BuildingClass* store = new BuildingClass(type, TF_Host_House(player)->Class->House);
        bool stands = cell != 0 && store->Unlimbo(Cell_Coord(cell), DIR_N);
        CHECK(stands);
        if (!stands) {
            delete store;
            return NULL;
        }
        store->IsSurvivorless = true;
        for (int i = 0; i < LONGEST_SALE && (!store->HasOpened || store->BState == BSTATE_CONSTRUCTION); i++) {
            TF_Host_Step();
        }
        while (Units.Count() > units) {
            delete Units.Ptr(Units.Count() - 1);
        }
        return store;
    }

    std::vector<BulletClass*> Chunks(void)
    {
        std::vector<BulletClass*> chunks;
        for (int i = 0; i < Bullets.Count(); i++) {
            if (*Bullets.Ptr(i) == BULLET_TFCHUNK) {
                chunks.push_back(Bullets.Ptr(i));
            }
        }
        return chunks;
    }

    /*
    **	Destroys the player's only store, half full, its credits made up as `stored`. Its chunks fly before anything lies
    **	on the ground, each lands where it was thrown, and `spilt` levels are left once the blast is over.
    */
    void Check_Spill(StructType type, int player, TFStoreStruct const& stored, TFStoreStruct const& spilt)
    {
        const int BLAST = 40;
        CELL cell = Find_Open(SPILL_LOOK + 1, LAND_CLEAR);
        BuildingClass* store = Open_Store(type, player, cell);
        if (store == NULL) {
            return;
        }
        bool growth = Rule.IsTGrowth, spread = Rule.IsTSpread;
        Rule.IsTGrowth = Rule.IsTSpread = false;
        HouseClass* house = TF_Host_House(player);
        house->Tiberium = house->Capacity / 2;
        house->TFStored = stored;
        int damage = store->Strength;
        store->Take_Damage(damage, 0, WARHEAD_AP, NULL, true);
        for (int i = 0; i < LONGEST_SALE && store->IsActive; i++) {
            TF_Host_Step();
        }
        CHECK(!store->IsActive);
        CHECK_EQ(house->Tiberium, 0);

        std::vector<std::pair<CELL, TFResourceType>> aims;
        for (BulletClass const* chunk : Chunks()) {
            int x = (int)(chunk->TFPosX + chunk->TFVelX * chunk->TFDwell);
            int y = (int)(chunk->TFPosY + chunk->TFVelY * chunk->TFDwell);
            aims.push_back({Coord_Cell(XY_Coord(x, y)), (TFResourceType)chunk->TFStage});
        }
        CHECK(aims.size() > 1);
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            CHECK_EQ(Levels_Round(cell, (TFResourceType)i), 0);
        }
        for (int i = 0; i < BLAST; i++) {
            TF_Host_Step();
        }
        CHECK(Chunks().empty());
        for (std::pair<CELL, TFResourceType> const& aim : aims) {
            CHECK_EQ(TF_Resource_Of(Map[aim.first].Overlay), aim.second);
        }
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            CHECK_EQ(Levels_Round(cell, (TFResourceType)i), spilt.Part[i]);
        }
        house->TFStored = TFStoreStruct();
        Rule.IsTGrowth = growth;
        Rule.IsTSpread = spread;
        Clear_Round(cell);
    }

    /*
    **	Fills the harvester where it stands, off a field of one resource laid under it.
    */
    void Harvest(UnitClass* harvester, OverlayType overlay, int bails)
    {
        CELL cell = Coord_Cell(harvester->Coord);
        for (int before = harvester->Tiberium; harvester->Tiberium < before + bails;) {
            Lay(cell, overlay, 2);
            harvester->Harvesting();
        }
        Lay(cell, OVERLAY_NONE, 0);
    }

    /*
    **	The crystals rising in the cell, or NULL.
    */
    AnimClass* Rising_Crystals(CELL cell)
    {
        for (int i = 0; i < Anims.Count(); i++) {
            if (Anims.Ptr(i)->TFTakeover.Found > 0 && Coord_Cell(Anims.Ptr(i)->Coord) == cell) {
                return Anims.Ptr(i);
            }
        }
        return NULL;
    }

    /*
    **	Plays the crystals rising in the cell, for at most so many frames, with the rest of the game standing still.
    */
    void Let_Rise(CELL cell, int frames = 1000)
    {
        int now = Frame;
        for (AnimClass* rising = Rising_Crystals(cell); rising != NULL && frames > 0; frames--) {
            Frame++;
            rising->AI();
            rising = Rising_Crystals(cell);
        }
        Frame = now;
    }

    /*
    **	Lets a cell of one resource reach out many times over beside another.
    */
    void Reach_Out(CELL cell)
    {
        for (int i = 0; i < 400; i++) {
            if (Map[cell].Can_Tiberium_Spread()) {
                TF_Takes_Over(Map[cell]);
            }
        }
    }

    /*
    **	What two levels of one resource become beside another, which leaves them as thick as they were.
    */
    OverlayType Beside(OverlayType taker, OverlayType other, int density)
    {
        CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
        Lay(cell, taker, density);
        Lay(cell + 1, other, 1);
        Reach_Out(cell);
        Let_Rise(cell + 1);
        OverlayType became = Map[cell + 1].Overlay;
        int full = TF_Resource_Info(TF_Resource_Of(became)).FullCell;
        int was_full = TF_Resource_Info(TF_Resource_Of(other)).FullCell;
        CHECK_EQ(Map[cell + 1].OverlayData, 2 * full / was_full - 1);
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

TF_TEST(Scene_a_destroyed_store_spills_half_its_owners_resource)
{
    Start();
    TFStoreStruct const nothing_banked = {};
    Check_Spill(STRUCT_STORAGE, ALLIES, nothing_banked, Mix(15, 0, 0));
    Check_Spill(STRUCT_REFINERY, ALLIES, nothing_banked, Mix(20, 0, 0));
    Check_Spill(STRUCT_TDSILO, GDI, nothing_banked, Mix(0, 0, 15));
    Check_Spill(STRUCT_TDPROC, GDI, nothing_banked, Mix(0, 0, 20));
    Check_Spill(STRUCT_TSSILO, TS_GDI, nothing_banked, Mix(0, 0, 15));
    Check_Spill(STRUCT_TSPROC, TS_GDI, nothing_banked, Mix(0, 0, 20));
}

// 500 credits fall out of a half full refinery: a level of gems is worth 200 of them, of blue
// Tiberium 50, one of the others 25.
TF_TEST(Scene_a_destroyed_store_spills_what_was_harvested)
{
    Start();
    Check_Spill(STRUCT_TDPROC, GDI, Mix(100, 0, 0), Mix(20, 0, 0));
    Check_Spill(STRUCT_REFINERY, ALLIES, Mix(0, 0, 100), Mix(0, 0, 20));
    Check_Spill(STRUCT_REFINERY, ALLIES, Mix(30, 40, 30), Mix(6, 1, 6));
    Check_Spill(STRUCT_TDPROC, GDI, Mix(0, 0, 50, 50), Mix(0, 0, 10, 5));
}

TF_TEST(Scene_a_load_is_banked_as_what_was_harvested)
{
    Start();
    HouseClass* house = TF_Host_House(GDI);
    BuildingClass* refinery = Open_Store(STRUCT_TDPROC, GDI, Find_Open(4, LAND_CLEAR));
    if (refinery == NULL) {
        return;
    }
    Vehicle harvester(UNIT_HARVESTER, GDI, Find_Open(4, LAND_CLEAR));
    harvester->Mission = MISSION_GUARD;
    int empty = house->Tiberium;
    int const* part = house->TFStored.Part;
    enum
    {
        NO_TIBERIUM,
        TIBERIUM_LAST,
        TIBERIUM_FIRST,
        CARGO_COUNT
    };
    for (int cargo = 0; cargo < CARGO_COUNT; cargo++) {
        int const tiberium = cargo == NO_TIBERIUM ? 0 : 8;
        house->Tiberium = 0;
        house->TFStored = TFStoreStruct();
        if (cargo == TIBERIUM_FIRST) {
            Harvest(harvester.Object, OVERLAY_TIB01, tiberium);
        }
        Harvest(harvester.Object, OVERLAY_GOLD2, 16 - tiberium);
        Harvest(harvester.Object, OVERLAY_GEMS3, 4);
        if (cargo == TIBERIUM_LAST) {
            Harvest(harvester.Object, OVERLAY_TIB01, tiberium);
        }
        CHECK_EQ(harvester->Tiberium, 20);
        while (harvester->Tiberium > 0) {
            TF_Bank_Bail(*house, *harvester.Object);
        }
        CHECK_EQ(house->Tiberium, 16 * Rule.GoldValue + 4 * Rule.GemValue);

        // Tiberium aboard has eaten the Ore and gems by the time the load is banked.
        int plain = part[tiberium > 0 ? TF_RESOURCE_TD_TIBERIUM : TF_RESOURCE_ORE];
        int rich = part[tiberium > 0 ? TF_RESOURCE_TD_BLUE : TF_RESOURCE_GEMS];
        CHECK(plain > 0 && rich > 0);
        CHECK_EQ((plain * 60LL + (plain + rich) / 2) / max(plain + rich, 1), 40);
        int all = 0;
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            all += part[i];
        }
        CHECK_EQ(all, plain + rich);
    }
    CHECK_EQ(TF_Harvested_As(OVERLAY_TIB01), OVERLAY_GOLD1);
    delete refinery;
    house->Tiberium = empty;
    house->TFStored = TFStoreStruct();
}

/*
**	Every house a map can name, with every harvester: only a computer house in a mission is paid the boosted rate.
*/
TF_TEST(Scene_a_maps_harvest_boost_pays_every_computer_house)
{
    Start();
    const int BOOSTED = 708;
    enum
    {
        BOOST,
        NO_KEY,
        HUMAN,
        PLAYER_CONTROLLED,
        SKIRMISH,
        CASE_COUNT
    };
    CELL cell = Find_Open(4, LAND_CLEAR);
    int harvesters = 0;
    for (int type = 0; type < UNIT_COUNT; type++) {
        if (!UnitTypeClass::As_Reference((UnitType)type).IsToHarvest) {
            continue;
        }
        harvesters++;
        Vehicle harvester((UnitType)type, GDI, cell);
        for (int index = HOUSE_FIRST; index < HOUSE_COUNT; index++) {
            HouseClass* house = HouseClass::As_Pointer((HousesType)index);
            // A seat nobody took has no house.
            if (house == NULL) {
                CHECK(index >= HOUSE_MULTI1 + Session.Players.Count());
                continue;
            }
            bool human = house->IsHuman, control = house->IsPlayerControl;
            int stored = house->Tiberium, capacity = house->Capacity;
            unsigned harvested = house->HarvestedCredits;
            TFStoreStruct store = house->TFStored;
            for (int at = 0; at < CASE_COUNT; at++) {
                house->IsHarvestBoosted = at != NO_KEY;
                house->IsHuman = at == HUMAN;
                house->IsPlayerControl = at == PLAYER_CONTROLLED;
                house->Capacity = 1000;
                house->Tiberium = 0;
                house->HarvestedCredits = 0;
                harvester->Tiberium = 2;
                harvester->Gold = harvester->Gems = 1;
                harvester->TFLoad = TFLoadStruct();
                harvester->TFLoad.Bails[TF_RESOURCE_ORE] = harvester->TFLoad.Bails[TF_RESOURCE_GEMS] = 1;
                GameType session = Session.Type;
                Session.Type = at == SKIRMISH ? session : GAME_NORMAL;
                TF_Bank_Bail(*house, *harvester.Object);
                TF_Bank_Bail(*house, *harvester.Object);
                Session.Type = session;
                int due = at == BOOST ? 2 * BOOSTED : Rule.GoldValue + Rule.GemValue;
                CHECK_EQ(house->HarvestedCredits, due);
                CHECK_EQ(house->Tiberium, min(due, house->Capacity));
                CHECK_EQ(harvester->Tiberium, 0);
            }
            house->IsHarvestBoosted = false;
            house->IsHuman = human;
            house->IsPlayerControl = control;
            house->Capacity = capacity;
            house->Tiberium = stored;
            house->HarvestedCredits = harvested;
            house->TFStored = store;
        }
    }
    CHECK(harvesters >= 3); // Red Alert's, Tiberian Dawn's and Tiberian Sun's
}

TF_TEST(Scene_a_store_with_tiberium_in_it_turns_to_tiberium)
{
    Start();
    HouseClass* house = TF_Host_House(GDI);
    const int WHOLE = 1 << 20;
    int stored = house->Tiberium;
    int now = Frame;
    Frame = Rule.GrowthRate * TICKS_PER_MINUTE;
    house->TFStored = Mix(WHOLE / 2, WHOLE / 2, 0);
    TF_Store_AI(*house);
    CHECK_EQ(house->TFStored.Part[TF_RESOURCE_TD_TIBERIUM], 0);
    house->TFStored = Mix(WHOLE / 4, WHOLE / 4, WHOLE / 2);
    TF_Store_AI(*house);
    CHECK(house->TFStored.Part[TF_RESOURCE_TD_TIBERIUM] > WHOLE / 2);
    CHECK(house->TFStored.Part[TF_RESOURCE_TD_TIBERIUM] < WHOLE * 3 / 4);
    for (int i = 0; i < 10; i++) {
        TF_Store_AI(*house);
    }
    Frame = now;
    CHECK_EQ(house->TFStored.Part[TF_RESOURCE_TD_TIBERIUM], WHOLE * 3 / 4);
    CHECK_EQ(house->TFStored.Part[TF_RESOURCE_TD_BLUE], WHOLE / 4);
    CHECK_EQ(house->Tiberium, stored);
    house->TFStored = TFStoreStruct();
}

TF_TEST(Scene_a_captured_store_takes_its_resource_along)
{
    Start();
    HouseClass* old_owner = TF_Host_House(GDI);
    HouseClass* new_owner = TF_Host_House(ALLIES);
    Building silo(STRUCT_TDSILO, GDI, Find_Open(3, LAND_CLEAR));
    old_owner->Tiberium = old_owner->Capacity;
    old_owner->TFStored = Mix(0, 0, 100);
    new_owner->Tiberium = 0;
    new_owner->TFStored = TFStoreStruct();
    CHECK(silo->Captured(new_owner));
    CHECK(new_owner->Tiberium > 0);
    CHECK_EQ(TF_Main_Resource(new_owner->TFStored), TF_RESOURCE_TD_TIBERIUM);
    new_owner->Tiberium = old_owner->Tiberium = 0;
    new_owner->TFStored = old_owner->TFStored = TFStoreStruct();
}

TF_TEST(Scene_an_ore_mine_engulfed_by_tiberium_becomes_a_blossom_tree)
{
    Start();
    CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
    TerrainClass* mine = new TerrainClass(TERRAIN_MINE, cell);
    CHECK(Map[cell].Cell_Terrain() == mine);
    for (FacingType face = FACING_N; face < FACING_COUNT; face++) {
        Lay(Map[cell].Adjacent_Cell(face)->Cell_Number(), face == FACING_E ? OVERLAY_GOLD1 : OVERLAY_TIB01, DENSE);
    }
    int now = Frame;
    Frame = 5 * TICKS_PER_SECOND; // well before the map's growth
    mine->AI();
    CHECK(Map[cell].Cell_Terrain() == mine);
    Lay(cell + 1, OVERLAY_TIB01, DENSE);
    mine->AI();
    Frame = now;
    BuildingClass* blossom = Map[cell].Cell_Building();
    CHECK(Map[cell].Cell_Terrain() == NULL);
    CHECK(blossom != NULL && *blossom == STRUCT_TDBLOSSOM);
    delete blossom;
    Clear_Round(cell);
}

// A resource overlay with no row in the table would be harvested for nothing.
TF_TEST(Scene_every_resource_on_the_ground_has_its_row)
{
    Start();
    for (OverlayType overlay = OVERLAY_FIRST; overlay < OVERLAY_COUNT; overlay++) {
        CHECK_EQ(TF_Resource_Of(overlay) != TF_RESOURCE_NONE, OverlayTypeClass::As_Reference(overlay).IsTiberium);
    }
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
    CHECK(Chunks().empty());
    CHECK_EQ(Levels_Round(cell, TF_RESOURCE_TD_TIBERIUM), 0);
}

TF_TEST(Scene_a_store_lost_while_sold_or_going_up_spills_nothing)
{
    Start();
    HouseClass* house = TF_Host_House(NOD);
    for (int is_sale = 0; is_sale < 2; is_sale++) {
        BuildingClass* silo = NULL;
        if (is_sale) {
            silo = For_Sale(STRUCT_TDSILO, NOD);
        } else {
            silo = new BuildingClass(STRUCT_TDSILO, house->Class->House);
            silo->Mission = MISSION_CONSTRUCTION;
            CHECK(silo->Unlimbo(Cell_Coord(Find_Open(3, LAND_CLEAR)), DIR_N));
        }
        if (silo == NULL) {
            return;
        }
        silo->IsSurvivorless = true;
        CELL cell = Coord_Cell(silo->Coord);
        house->Tiberium = silo->Class->Capacity;
        if (is_sale) {
            silo->Sell_Back(1);
            TF_Host_Step();
        }
        CHECK_EQ(silo->HasOpened, is_sale == 1);
        int damage = silo->Strength;
        silo->Take_Damage(damage, 0, WARHEAD_AP, NULL, true);
        for (int i = 0; i < LONGEST_SALE && silo->IsActive; i++) {
            TF_Host_Step();
        }
        CHECK(!silo->IsActive);
        CHECK(Chunks().empty());
        CHECK_EQ(Levels_Round(cell, TF_RESOURCE_TD_TIBERIUM), 0);
    }
    house->Tiberium = 0;
}

TF_TEST(Scene_the_higher_ranked_resource_takes_over_the_lower)
{
    Start();
    CHECK_EQ(Beside(OVERLAY_TIB01, OVERLAY_GOLD2, DENSE), OVERLAY_TIB01);
    CHECK_EQ(Beside(OVERLAY_TIB01, OVERLAY_GEMS1, DENSE), OVERLAY_TIB02);
    CHECK_EQ(Beside(OVERLAY_TIB02, OVERLAY_GEMS1, DENSE), OVERLAY_TIB02);
    CHECK_EQ(Beside(OVERLAY_TIB02, OVERLAY_GOLD2, DENSE), OVERLAY_TIB01);
    CHECK_EQ(Beside(OVERLAY_TIB01, OVERLAY_TIB02, DENSE), OVERLAY_TIB02);
    CHECK_EQ(Beside(OVERLAY_TIB02, OVERLAY_TIB01, DENSE), OVERLAY_TIB01);
    CHECK_EQ(Beside(OVERLAY_TSTIB, OVERLAY_GOLD2, DENSE), OVERLAY_TSTIB);
    CHECK_EQ(Beside(OVERLAY_TSTIB, OVERLAY_TIB01, DENSE), OVERLAY_TSTIB);
    CHECK_EQ(Beside(OVERLAY_TSTIB, OVERLAY_TIB02, DENSE), OVERLAY_TSTIBB);
    CHECK_EQ(Beside(OVERLAY_TIB01, OVERLAY_TSTIB, DENSE), OVERLAY_TSTIB);
    CHECK_EQ(Beside(OVERLAY_TSTIB, OVERLAY_TSTIBB, DENSE), OVERLAY_TSTIBB);
    CHECK_EQ(Beside(OVERLAY_GOLD2, OVERLAY_GEMS1, DENSE), OVERLAY_GEMS1);
    CHECK_EQ(Beside(OVERLAY_TIB01, OVERLAY_GOLD2, 3), OVERLAY_GOLD2);
}

// The crystals are the eater's. The gems thin out under them, and what a harvester lifts meanwhile is gone.
TF_TEST(Scene_crystals_rise_under_what_tiberium_eats)
{
    Start();
    CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
    Lay(cell, OVERLAY_TIB01, DENSE);
    Lay(cell + 1, OVERLAY_GEMS2, 2);
    Reach_Out(cell);
    AnimClass* rising = Rising_Crystals(cell + 1);
    CHECK(rising != NULL && rising->TFTakeover.Taker == TF_RESOURCE_TD_TIBERIUM);
    CHECK_EQ(Map[cell + 1].Overlay, OVERLAY_GEMS2);
    Let_Rise(cell + 1, 45);
    CHECK_EQ(Map[cell + 1].Overlay, OVERLAY_GEMS2);
    CHECK_EQ(Map[cell + 1].OverlayData, 0);
    Let_Rise(cell + 1);
    CHECK_EQ(Map[cell + 1].Overlay, OVERLAY_TIB02);
    CHECK_EQ(Map[cell + 1].OverlayData, 11);

    Lay(cell + 1, OVERLAY_GOLD1, 11);
    Reach_Out(cell);
    Let_Rise(cell + 1, 20);
    Map[cell + 1].Reduce_Tiberium(4);
    Let_Rise(cell + 1);
    CHECK_EQ(Map[cell + 1].Overlay, OVERLAY_TIB01);
    CHECK_EQ(Map[cell + 1].OverlayData + 1, 8);
    Clear_Round(cell);
}

TF_TEST(Scene_blue_tiberium_is_worth_the_gems_it_ate)
{
    Start();
    TFResourceInfo const& gems = TF_Resource_Info(TF_RESOURCE_GEMS);
    TFResourceInfo const& blue = TF_Resource_Info(TF_RESOURCE_TD_BLUE);
    CHECK_EQ(blue.FullCell * TF_Resource_Level_Value(TF_RESOURCE_TD_BLUE),
             gems.FullCell * TF_Resource_Level_Value(TF_RESOURCE_GEMS));

    HouseClass* house = TF_Host_House(GDI);
    int stored = house->Tiberium;
    Vehicle harvester(UNIT_TDHARV, GDI, Find_Open(4, LAND_CLEAR));
    harvester->Mission = MISSION_GUARD;
    Harvest(harvester.Object, OVERLAY_TIB02, 1);
    CHECK_EQ(harvester->Tiberium, 1);
    TF_Bank_Bail(*house, *harvester.Object);
    CHECK_EQ(TF_Main_Resource(house->TFStored), TF_RESOURCE_TD_BLUE);
    house->Tiberium = stored;
    house->TFStored = TFStoreStruct();
}

// It grows and spreads half as often as green, and no blossom tree plants it.
TF_TEST(Scene_blue_tiberium_keeps_half_the_pace_of_green)
{
    Start();
    const int TRIES = 2000;
    CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
    int grown[2] = {}, spread[2] = {};
    OverlayType const kinds[2] = {OVERLAY_TIB01, OVERLAY_TIB02};
    for (int kind = 0; kind < 2; kind++) {
        for (int i = 0; i < TRIES; i++) {
            Lay(cell, kinds[kind], 5);
            grown[kind] += Map[cell].Grow_Tiberium();
            Lay(cell, kinds[kind], DENSE);
            if (Map[cell].Spread_Tiberium()) {
                spread[kind]++;
                CHECK_EQ(Levels_Round(cell, TF_Resource_Of(kinds[kind])), DENSE + 2);
            }
            Clear_Round(cell);
        }
    }
    CHECK_EQ(grown[0], TRIES);
    CHECK_EQ(spread[0], TRIES);
    CHECK(grown[1] > TRIES * 45 / 100 && grown[1] < TRIES * 55 / 100);
    CHECK(spread[1] > TRIES * 45 / 100 && spread[1] < TRIES * 55 / 100);

    Lay(cell, OVERLAY_TIB02, DENSE);
    CHECK(!Map[cell].Spread_Tiberium(true));
    CHECK_EQ(TF_Tiberium_To_Plant(cell), OVERLAY_TIB01);
    CHECK_EQ(TF_Tiberium_To_Plant(cell + 1), OVERLAY_TIB01);
    Clear_Round(cell);
}

// The pips of a load or a store share out its resources: gold Ore, red gems, green Tiberium and blue. A store
// shows gems as Ore and blue Tiberium as green.
TF_TEST(Scene_the_pips_show_what_is_aboard_and_in_store)
{
    Start();
    HouseClass* house = TF_Host_House(GDI);
    Building silo(STRUCT_TDSILO, GDI, Find_Open(3, LAND_CLEAR));
    Vehicle tank(UNIT_JEEP, GDI, Find_Open(1, LAND_CLEAR));
    struct
    {
        TFStoreStruct Stored;
        PipEnum Pips[4];
    } const rows[] = {{Mix(100, 0, 0), {PIP_ENGINEER, PIP_ENGINEER, PIP_ENGINEER, PIP_ENGINEER}},
                      {Mix(50, 50, 0), {PIP_ENGINEER, PIP_ENGINEER, PIP_COMMANDO, PIP_COMMANDO}},
                      {Mix(0, 0, 75, 25), {PIP_FULL, PIP_FULL, PIP_FULL, PIP_TF_BLUE}},
                      {Mix(25, 25, 25, 25), {PIP_ENGINEER, PIP_COMMANDO, PIP_FULL, PIP_TF_BLUE}}};
    for (auto const& row : rows) {
        house->TFStored = row.Stored;
        TFLoadStruct load = {};
        for (int i = 0; i < TF_RESOURCE_COUNT; i++) {
            load.Bails[i] = row.Stored.Part[i];
        }
        for (int i = 0; i < 4; i++) {
            bool const ore = row.Pips[i] == PIP_ENGINEER || row.Pips[i] == PIP_COMMANDO;
            CHECK_EQ(TF_Pip_Shown(*silo.Object, i, 4), ore ? PIP_ENGINEER : PIP_FULL);
            CHECK_EQ(TF_Load_Pip(load, i, 4), row.Pips[i]);
            CHECK_EQ(TF_Pip_Shown(*tank.Object, i, 4), PIP_FULL);
        }
    }
    house->TFStored = TFStoreStruct();
    Building ra_silo(STRUCT_STORAGE, GDI, Find_Open(3, LAND_CLEAR));
    CHECK_EQ(TF_Pip_Shown(*ra_silo.Object, 0, 4), PIP_ENGINEER);
}

// Every silo has a set of frames for Ore and gems and one for Tiberium, its own game's first.
TF_TEST(Scene_a_silo_shows_what_its_owner_has_stored)
{
    Start();
    Building ra_silo(STRUCT_STORAGE, GDI, Find_Open(3, LAND_CLEAR));
    Building td_silo(STRUCT_TDSILO, GDI, Find_Open(3, LAND_CLEAR));
    Building ts_silo(STRUCT_TSSILO, GDI, Find_Open(3, LAND_CLEAR));
    HouseClass* house = TF_Host_House(GDI);
    struct
    {
        TFStoreStruct Stored;
        bool IsTiberium;
    } const stores[] = {{Mix(100, 0, 0), false},
                        {Mix(0, 100, 0), false},
                        {Mix(0, 0, 100), true},
                        {Mix(0, 0, 0, 100), true},
                        {Mix(20, 20, 30, 30), true},
                        {Mix(30, 30, 40), false}};
    for (auto const& store : stores) {
        house->TFStored = store.Stored;
        CHECK_EQ(TF_Fill_Set(*ra_silo.Object), store.IsTiberium ? 1 : 0);
        CHECK_EQ(TF_Fill_Set(*td_silo.Object), store.IsTiberium ? 0 : 1);
        CHECK_EQ(TF_Fill_Set(*ts_silo.Object), store.IsTiberium ? 0 : 1);
    }
    struct
    {
        char const* Version;
        int OreSet;
    } const packs[] = {{"Version=1.3\n", 0}, {"Version=1.4\n", 1}, {"Version=2.0\n", 1}, {"Version=99.0\n", 1}};
    house->TFStored = Mix(100, 0, 0);
    for (auto const& pack : packs) {
        TF_Test_Write("Silo\\TSHDPACK.INI", pack.Version);
        TF_Note_Mod_Path((std::string(TF_Test_Folder()) + "\\Silo").c_str());
        CHECK_EQ(TF_Fill_Set(*ts_silo.Object), pack.OreSet);
        CHECK_EQ(TF_Fill_Set(*td_silo.Object), 1);
    }
    house->TFStored = TFStoreStruct();
}

// Gives the house this store, its smoke long settled in that colour.
static void Settle_Smoke(HouseClass& house, TFStoreStruct const& mix)
{
    house.TFStored = mix;
    house.TFSmokeTurned = TF_NEVER_TURNED;
    TF_Smoke_AI(house);
    house.TFSmokeTurned = TF_NEVER_TURNED;
}

TF_TEST(Scene_the_chimneys_smoke)
{
    Start();
    HouseClass* house = TF_Host_House(GDI);
    TFSmokeStruct smoke[TF_MOST_CHIMNEYS];
    {
        Building plant(STRUCT_POWER, GDI, Find_Open(3, LAND_CLEAR));
        CHECK_EQ(plant->BState, BSTATE_CONSTRUCTION);
        CHECK_EQ(TF_Smoke(*plant.Object, smoke), 0);
    }
    BuildingClass* plant = Open_Store(STRUCT_ADVANCED_POWER, GDI, Find_Open(4, LAND_CLEAR));
    if (plant == NULL) {
        return;
    }
    CHECK_EQ(TF_Smoke(*plant, smoke), 4);
    CHECK_TEXT(smoke[0].Art, "TFSMOKES");
    Settle_Smoke(*house, Mix(0, 0, 100));
    CHECK_EQ(TF_Smoke(*plant, smoke), 4);
    CHECK_TEXT(smoke[3].Art, "TFSMOKESG");
    Settle_Smoke(*house, TFStoreStruct());
    int whole = plant->Strength;
    plant->Strength = whole / 4;
    CHECK_EQ(TF_Smoke(*plant, smoke), 1);
    plant->Strength = whole;
    plant->IsPoweredDown = true;
    CHECK_EQ(TF_Smoke(*plant, smoke), 0);
    plant->IsPoweredDown = false;
    MissionType mission = plant->Mission;
    plant->Mission = MISSION_DECONSTRUCTION;
    CHECK_EQ(TF_Smoke(*plant, smoke), 0);
    plant->Mission = mission;
    delete plant;

    // The TD refinery has a size of its own for the launcher, which its smoke doesn't take.
    struct
    {
        StructType Type;
        int Chimneys;
        char const* White;
        char const* Green;
        int Width;
        int Height;
    } const refineries[] = {{STRUCT_REFINERY, 2, "TFSMOKEB", "TFSMOKEBG", 42, 48},
                            {STRUCT_TDPROC, 1, "TFSMOKES", "TFSMOKESG", 30, 36},
                            {STRUCT_TSPROC, 1, "TFSMOKES", "TFSMOKESG", 30, 36}};
    int const power = house->Power;
    int const drain = house->Drain;
    for (auto const& row : refineries) {
        BuildingClass* refinery = Open_Store(row.Type, GDI, Find_Open(4, LAND_CLEAR));
        if (refinery == NULL) {
            return;
        }
        house->Power = house->Drain + 100;
        TFStoreStruct const stores[] = {TFStoreStruct(), Mix(100, 0, 0), Mix(0, 0, 100)};
        for (TFStoreStruct const& store : stores) {
            Settle_Smoke(*house, store);
            char const* art = store.Part[TF_RESOURCE_TD_TIBERIUM] > 0 ? row.Green : row.White;
            CHECK_EQ(TF_Smoke(*refinery, smoke), row.Chimneys);
            CHECK_TEXT(smoke[0].Art, art);
            int width = 0;
            int height = 0;
            CHECK(TF_Host_Drawn(GDI, art, width, height));
            CHECK_EQ(width, row.Width);
            CHECK_EQ(height, row.Height);
        }
        Settle_Smoke(*house, TFStoreStruct());
        house->Power = 0;
        CHECK_EQ(TF_Smoke(*refinery, smoke), 0);
        house->Power = power;
        delete refinery;
    }
    CHECK_EQ(house->Drain, drain);
}

// The smoke keeps its colour while the store runs empty, and what goes in next sets it, as it does the pips.
TF_TEST(Scene_the_smoke_follows_what_is_in_store)
{
    Start();
    const int TURN = 200; // frames a change takes at the most
    HouseClass* house = TF_Host_House(GDI);
    int const stored = house->Tiberium;
    int const now = Frame;
    Settle_Smoke(*house, Mix(0, 0, 100));
    CHECK(house->TFIsSmokeGreen);
    for (TFResourceType type : {TF_RESOURCE_ORE, TF_RESOURCE_TD_TIBERIUM, TF_RESOURCE_GEMS, TF_RESOURCE_TD_BLUE}) {
        bool const green = TF_Resource_Info(type).Fill == TF_FILL_GREEN;
        house->Tiberium = 0;
        Frame += TURN;
        TF_Smoke_AI(*house);
        CHECK_EQ(house->TFIsSmokeGreen, !green);
        TF_Bank(*house, TF_Store_Of(type), Rule.GoldValue);
        TF_Smoke_AI(*house);
        CHECK_EQ(house->TFIsSmokeGreen, green);
        CHECK_EQ(TF_Store_Pip(house->TFStored, 0, 1), green ? PIP_FULL : PIP_ENGINEER);
    }
    Frame = now;
    house->Tiberium = stored;
    Settle_Smoke(*house, TFStoreStruct());
}

TF_TEST(Scene_the_cooling_water_turns_green_with_tiberium)
{
    Start();
    HouseClass* house = TF_Host_House(NOD);
    TFSmokeStruct smoke[TF_MOST_CHIMNEYS];
    for (StructType type : {STRUCT_TDNUKE, STRUCT_TDNUK2}) {
        BuildingClass* plant = Open_Store(type, NOD, Find_Open(4, LAND_CLEAR));
        if (plant == NULL) {
            return;
        }
        int const whole = plant->Strength;
        for (int strength : {whole, whole / 4}) {
            plant->Strength = strength;
            Settle_Smoke(*house, Mix(100, 0, 0));
            int const blue = plant->Shape_Number();
            CHECK(TF_Smoke(*plant, smoke) > 0);
            CHECK_TEXT(smoke[0].Art, "TFSTEAM");
            Settle_Smoke(*house, Mix(0, 0, 100));
            CHECK_EQ(plant->Shape_Number(), blue + 9 * TF_WATER_STEPS);
            TF_Smoke(*plant, smoke);
            CHECK_TEXT(smoke[0].Art, "TFSTEAMG");
        }
        Settle_Smoke(*house, TFStoreStruct());
        delete plant;
    }
}

// The smoke in the air keeps its colour and the new one follows it up, one loop of the plume long, either way.
TF_TEST(Scene_the_smoke_changes_colour_from_the_chimney_up)
{
    Start();
    const int LOOP = 48;
    HouseClass* house = TF_Host_House(NOD);
    BuildingClass* plant = Open_Store(STRUCT_TDNUKE, NOD, Find_Open(4, LAND_CLEAR));
    if (plant == NULL) {
        return;
    }
    TFSmokeStruct smoke[TF_MOST_CHIMNEYS];
    int const now = Frame;
    Settle_Smoke(*house, Mix(100, 0, 0));
    for (bool green : {true, false}) {
        std::string const before = green ? "TFSTEAM" : "TFSTEAMG";
        std::string const after = green ? "TFSTEAMG" : "TFSTEAM";
        house->TFStored = green ? Mix(0, 0, 100) : Mix(100, 0, 0);
        int turning = 0;
        int water = TF_Water_Step(*house);
        TF_Smoke(*plant, smoke);
        int last = smoke[0].Frame;
        for (int i = 0; i < 4 * LOOP; i++, Frame++) {
            if (i == LOOP) {
                house->TFStored = green ? Mix(100, 0, 0) : Mix(0, 0, 100); // it has to finish this change first
            } else if (i == LOOP + 1) {
                house->TFStored = green ? Mix(0, 0, 100) : Mix(100, 0, 0);
            }
            TF_Smoke_AI(*house);
            CHECK_EQ(house->TFIsSmokeGreen, green);
            TF_Smoke(*plant, smoke);
            bool const is_turning = smoke[0].Frame >= LOOP;
            CHECK(!is_turning || smoke[0].Art == before);
            CHECK(smoke[0].Art == (turning > 0 && !is_turning ? after : before));
            CHECK((smoke[0].Frame % LOOP - last % LOOP + LOOP) % LOOP <= 1);
            last = smoke[0].Frame;
            turning += is_turning;
            CHECK(abs(TF_Water_Step(*house) - water) <= 1);
            water = TF_Water_Step(*house);
        }
        CHECK_EQ(turning, 2 * LOOP);
        CHECK_TEXT(smoke[0].Art, after.c_str());
        CHECK_EQ(TF_Water_Step(*house), green ? TF_WATER_STEPS : 0);
    }
    Frame = now;
    Settle_Smoke(*house, TFStoreStruct());
    delete plant;
}

TF_TEST(Scene_the_ts_refinerys_empty_corner_is_open_ground)
{
    Start();
    const int CORNER = 3;
    CELL cell = Find_Open(6, LAND_CLEAR);
    BuildingTypeClass const& type = BuildingTypeClass::As_Reference(STRUCT_TSPROC);
    for (short const* at = type.Occupy_List(true); *at != REFRESH_EOL; at++) {
        CHECK(*at != CORNER);
    }
    Lay(cell + CORNER, OVERLAY_TIB01, 3);
    CHECK(type.Legal_Placement(cell));
    BuildingClass* refinery = Open_Store(STRUCT_TSPROC, TS_GDI, cell);
    if (refinery == NULL) {
        return;
    }
    CHECK_EQ(Map[cell + CORNER].Overlay, OVERLAY_TIB01);
    Lay(cell + CORNER, OVERLAY_NONE, 0);
    CHECK(Map[cell + CORNER].Can_Tiberium_Germinate());
    CHECK(Map[cell + CORNER].Is_Clear_To_Build(SPEED_NONE));
    CHECK(!Map[cell + CORNER - 1].Can_Tiberium_Germinate());
    CHECK(!Map[cell + CORNER + MAP_CELL_W].Is_Clear_To_Build(SPEED_NONE));
    delete refinery;
}

// A harvester's cloud at a refinery is green for Tiberium and the dust's colour for Ore and gems, to its last wisp.
TF_TEST(Scene_the_unloading_cloud_shows_what_is_unloaded)
{
    Start();
    const int LONGEST_DOCK = 1500;
    const int FIRST_DUST = 104; // of the RA harvester's art, seven frames, then the same in green
    const int FIRST_GREEN = 111;
    HouseClass* house = TF_Host_House(ALLIES);
    int const stored = house->Tiberium;
    for (StructType dock : {STRUCT_REFINERY, STRUCT_TDPROC}) {
        BuildingClass* refinery = Open_Store(dock, ALLIES, Find_Open(6, LAND_CLEAR));
        if (refinery == NULL) {
            return;
        }
        for (UnitType type : {UNIT_HARVESTER, UNIT_TDHARV, UNIT_TSHARV}) {
            if (type == UNIT_TDHARV && dock == STRUCT_TDPROC) {
                continue; // it unloads inside, in the building's own art
            }
            for (OverlayType cargo : {OVERLAY_GOLD2, OVERLAY_GEMS3, OVERLAY_TIB01, OVERLAY_TIB02}) {
                bool const green = cargo == OVERLAY_TIB01 || cargo == OVERLAY_TIB02;
                Vehicle harvester(type, ALLIES, Coord_Cell(refinery->Center_Coord()) + 4 * MAP_CELL_W);
                Harvest(harvester.Object, cargo, Rule.BailCount);
                harvester->Assign_Mission(MISSION_HARVEST);
                AnimClass* old = new AnimClass(green ? ANIM_ORE_FUMES : ANIM_TIB_FUMES, refinery->Center_Coord());
                old->Attach_To(refinery); // left by a harvester lost at the dock
                old->Loops = 100;
                int const frames = Get_Build_Frame_Count(harvester->Class->Get_Image_Data());
                bool docked = false;
                int plumes[2] = {}, dust[2] = {}, wisps = 0;
                for (int i = 0; i < LONGEST_DOCK && (!docked || harvester->IsDumping); i++) {
                    TF_Host_Step();
                    docked = docked || harvester->IsDumping;
                    for (int a = 0; harvester->IsDumping && a < Anims.Count(); a++) {
                        plumes[0] += *Anims.Ptr(a) == ANIM_ORE_FUMES;
                        plumes[1] += *Anims.Ptr(a) == ANIM_TIB_FUMES;
                    }
                    CHECK(harvester->Shape_Number() < frames);
                    int const shape = harvester->TF_Drawn_Shape();
                    if (type == UNIT_HARVESTER && harvester->IsDumping && shape >= FIRST_DUST) {
                        dust[shape >= FIRST_GREEN]++;
                        wisps += shape == (green ? FIRST_GREEN : FIRST_DUST) + 6;
                    }
                }
                CHECK(docked && !harvester->IsDumping);
                CHECK_EQ(harvester->Tiberium, 0);
                CHECK_EQ(plumes[green] > 0, type != UNIT_HARVESTER);
                CHECK_EQ(dust[green] > 0, type == UNIT_HARVESTER);
                CHECK_EQ(wisps > 0, type == UNIT_HARVESTER);
                CHECK_EQ(plumes[!green] + dust[!green], 0);
                for (int a = Anims.Count() - 1; a >= 0; a--) {
                    if (*Anims.Ptr(a) == ANIM_ORE_FUMES || *Anims.Ptr(a) == ANIM_TIB_FUMES) {
                        delete Anims.Ptr(a);
                    }
                }
            }
        }
        delete refinery;
    }
    house->Tiberium = stored;
    Settle_Smoke(*house, TFStoreStruct());
}

// Tiberium thrown onto Ore or gems eats them, its worth added: half a gem level's is a level every other time. A
// second chunk lies beside, and Ore eats nothing.
TF_TEST(Scene_thrown_tiberium_eats_what_it_lands_on)
{
    Start();
    const int THROWN = 8; // worth a level of gems
    const int TRIES = 200;
    CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
    for (OverlayType other : {OVERLAY_GOLD1, OVERLAY_GEMS1}) {
        TFResourceType const type = TF_Resource_Of(other);
        TFResourceType const result = TF_Taken_As(TF_RESOURCE_TD_TIBERIUM, type);
        int const added = THROWN * TF_Resource_Level_Value(TF_RESOURCE_TD_TIBERIUM) / TF_Resource_Level_Value(type);
        CHECK(added > 0);
        Lay(cell, other, 0);
        TF_Land_Chunk(cell, TF_RESOURCE_TD_TIBERIUM, THROWN);
        CHECK(Rising_Crystals(cell) != NULL);
        TF_Land_Chunk(cell, TF_RESOURCE_TD_TIBERIUM, 1);
        CHECK_EQ(Levels_Round(cell, TF_RESOURCE_TD_TIBERIUM), 1);
        Let_Rise(cell);
        CHECK_EQ(TF_Resource_Of(Map[cell].Overlay), result);
        CHECK_EQ(Map[cell].OverlayData + 1,
                 (1 + added) * TF_Resource_Info(result).FullCell / TF_Resource_Info(type).FullCell);
        Clear_Round(cell);

        Lay(cell, OVERLAY_TIB01, 0);
        TF_Land_Chunk(cell, type, 1);
        CHECK(Rising_Crystals(cell) == NULL);
        CHECK_EQ(Map[cell].Overlay, OVERLAY_TIB01);
        Clear_Round(cell);
    }
    int grown = 0;
    for (int i = 0; i < TRIES; i++) {
        Lay(cell, OVERLAY_GEMS1, 0);
        TF_Land_Chunk(cell, TF_RESOURCE_TD_TIBERIUM, THROWN / 2);
        grown += Map[cell].OverlayData;
        Let_Rise(cell);
        Clear_Round(cell);
    }
    CHECK(grown > TRIES * 35 / 100 && grown < TRIES * 65 / 100);
}

// Every kind that heals in Tiberium throws five pieces of it out when it dies, each onto a cell of its own. On open
// ground they lie there, and in an Ore field they eat it.
TF_TEST(Scene_a_dying_tiberium_healer_throws_out_tiberium)
{
    Start();
    const int CHUNKS = 5;
    const int DONE = 100; // frames for the flight and the crystals' rise
    CELL cell = Find_Open(SPILL_LOOK, LAND_CLEAR);
    bool const growth = Rule.IsTGrowth, spread = Rule.IsTSpread;
    Rule.IsTGrowth = Rule.IsTSpread = false;
    for (InfantryType type : {INFANTRY_TSCYBORG, INFANTRY_TSCYC2, INFANTRY_TSGHOST, INFANTRY_TSMHIJACK}) {
        for (bool in_ore : {false, true}) {
            for (int i = 0; in_ore && i < 9; i++) {
                Lay(cell + (i / 3 - 1) * MAP_CELL_W + i % 3 - 1, OVERLAY_GOLD1, 1);
            }
            InfantryClass* healer = new InfantryClass(type, TF_Host_House(NOD)->Class->House);
            CHECK(healer->Unlimbo(Cell_Coord(cell), DIR_N));
            CHECK(healer->Class->IsTiberiumHeal);
            int damage = healer->Strength;
            healer->Take_Damage(damage, 0, WARHEAD_AP, NULL, true);
            CHECK_EQ(Chunks().size(), CHUNKS);
            CHECK_EQ(Levels_Round(cell, TF_RESOURCE_TD_TIBERIUM), 0);
            for (int i = 0; i < DONE; i++) {
                TF_Host_Step();
            }
            int turned = 0;
            for (int i = 0; i < 9; i++) {
                CellClass const& at = Map[(CELL)(cell + (i / 3 - 1) * MAP_CELL_W + i % 3 - 1)];
                turned += at.Overlay == OVERLAY_TIB01;
                CHECK(!in_ore || at.Overlay != OVERLAY_NONE);
            }
            int const levels = Levels_Round(cell, TF_RESOURCE_TD_TIBERIUM);
            CHECK_EQ(turned, CHUNKS);
            CHECK(levels >= CHUNKS * (in_ore ? 3 : 1) && levels <= CHUNKS * (in_ore ? 5 : 3));
            Clear_Round(cell);
        }
    }
    UnitClass* reaper = new UnitClass(UNIT_TSREAPER, TF_Host_House(NOD)->Class->House);
    CHECK(reaper->Unlimbo(Cell_Coord(cell), DIR_N));
    int damage = reaper->Strength;
    reaper->Take_Damage(damage, 0, WARHEAD_AP, NULL, true);
    CHECK_EQ(Chunks().size(), CHUNKS);
    for (int i = 0; i < DONE; i++) {
        TF_Host_Step();
    }
    Clear_Round(cell);
    Rule.IsTGrowth = growth;
    Rule.IsTSpread = spread;
}

// A silo of Tiberium destroyed in an Ore field turns the Ore its pieces fall on.
TF_TEST(Scene_a_destroyed_silos_tiberium_eats_the_ore_round_it)
{
    Start();
    const int DONE = 150; // frames for the blast, the flight and the crystals' rise
    CELL cell = Find_Open(SPILL_LOOK + 1, LAND_CLEAR);
    BuildingClass* silo = Open_Store(STRUCT_TDSILO, GDI, cell);
    if (silo == NULL) {
        return;
    }
    bool const growth = Rule.IsTGrowth, spread = Rule.IsTSpread;
    Rule.IsTGrowth = Rule.IsTSpread = false;
    std::vector<CELL> field;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 2; x++) {
            CELL const at = cell + y * MAP_CELL_W + x;
            if (Map[at].Cell_Building() == NULL) {
                Lay(at, OVERLAY_GOLD1, 5);
                field.push_back(at);
            }
        }
    }
    HouseClass* house = TF_Host_House(GDI);
    house->Tiberium = house->Capacity;
    house->TFStored = Mix(0, 0, 100);
    int damage = silo->Strength;
    silo->Take_Damage(damage, 0, WARHEAD_AP, NULL, true);
    for (int i = 0; i < DONE; i++) {
        TF_Host_Step();
    }
    CHECK(Chunks().empty());
    int eaten = 0;
    for (CELL at : field) {
        eaten += Map[at].Overlay == OVERLAY_TIB01;
    }
    CHECK(eaten > 0);
    house->Tiberium = 0;
    house->TFStored = TFStoreStruct();
    Rule.IsTGrowth = growth;
    Rule.IsTSpread = spread;
    Clear_Round(cell);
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
        Let_Rise(cell);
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

// Every type of vehicle, soldier, aircraft and ship moves its own counter, and not the enemy the house has picked.
TF_TEST(Scene_a_house_counts_every_type_apart)
{
    Start();
    HouseClass* house = TF_Host_House(NOD);
    HousesType const enemy = house->Enemy;
    house->Enemy = TF_Host_House(ALLIES)->Class->House;
    auto counts = [](HouseClass* of) {
        std::vector<int> all;
        for (int i = 0; i < UNIT_COUNT; i++) {
            all.push_back(of->QuantityU(i));
        }
        for (int i = 0; i < INFANTRY_COUNT; i++) {
            all.push_back(of->QuantityI(i));
        }
        for (int i = 0; i < AIRCRAFT_COUNT; i++) {
            all.push_back(of->QuantityA(i));
        }
        for (int i = 0; i < VESSEL_COUNT; i++) {
            all.push_back(of->QuantityV(i));
        }
        all.push_back(of->Enemy);
        return all;
    };
    // The place in the list that moved by `step`, -1 if any other did or none.
    auto moved = [&counts](HouseClass* of, std::vector<int> const& before, int step) {
        std::vector<int> const now = counts(of);
        int place = -1;
        for (size_t i = 0; i < now.size(); i++) {
            if (now[i] != before[i]) {
                if (place >= 0 || now[i] != before[i] + step) {
                    return -1;
                }
                place = i;
            }
        }
        return place;
    };
    std::vector<int> const before = counts(house);
    HousesType const owner = house->Class->House;
    int counter = 0;
    auto check = [&](TechnoClass* object) {
        CHECK_EQ(moved(house, before, 1), counter);
        delete object;
        CHECK(counts(house) == before);
        counter++;
    };
    for (int i = 0; i < UNIT_COUNT; i++) {
        check(new UnitClass((UnitType)i, owner));
    }
    for (int i = 0; i < INFANTRY_COUNT; i++) {
        check(new InfantryClass((InfantryType)i, owner));
    }
    for (int i = 0; i < AIRCRAFT_COUNT; i++) {
        check(new AircraftClass((AircraftType)i, owner));
    }
    for (int i = 0; i < VESSEL_COUNT; i++) {
        check(new VesselClass((VesselType)i, owner));
    }

    // A captured vehicle leaves one house's count for the other's.
    HouseClass* taker = TF_Host_House(GDI);
    std::vector<int> const takers = counts(taker);
    {
        Vehicle tank(UNIT_TSHARV, NOD, Find_Open(1, LAND_CLEAR));
        CHECK_EQ(moved(house, before, 1), UNIT_TSHARV);
        CHECK(tank->Captured(taker));
        CHECK(counts(house) == before);
        CHECK_EQ(moved(taker, takers, 1), UNIT_TSHARV);
    }
    CHECK(counts(taker) == takers);
    house->Enemy = enemy;
    house->Recalc_Attributes();
}

// Showing a coil with its last bolt still in the air leaves the charge it's building up alone.
TF_TEST(Scene_drawing_the_tesla_bolt_leaves_the_charge_alone)
{
    Start();
    BuildingClass* coil = For_Sale(STRUCT_TESLA, ALLIES);
    if (coil == NULL) {
        return;
    }
    coil->ElectricZapDelay = 3;
    coil->ElectricZapTarget = Coord_Move(coil->Center_Coord(), DIR_E, 3 * CELL_LEPTON_W);
    coil->ElectricZapWhich = 0;
    coil->IsCharging = true;
    int width, height;
    CHECK(TF_Host_Drawn(ALLIES, "TSLA", width, height));
    CHECK(coil->IsCharging);
    delete coil;
}

// Each of the eight players' gap generators marks the ground it covers apart from the others'.
TF_TEST(Scene_a_gap_generator_marks_its_ground_for_every_player)
{
    Start();
    CELL cell = Find_Open(0, LAND_CLEAR);
    CHECK(cell != 0);
    std::vector<bool> seen;
    for (int i = 0; i < Session.Players.Count(); i++) {
        seen.push_back(Map[cell].Is_Mapped(TF_Host_House(i)));
    }
    HouseClass* first = TF_Host_House(NOD);
    HouseClass* fifth = TF_Host_House(BEATEN);
    CHECK_EQ(fifth->Class->House, HOUSE_MULTI5);
    Map.Jam_Cell(cell, first);
    CHECK(!Map[cell].Is_Jamming(fifth));
    Map.Jam_Cell(cell, fifth);
    CHECK(Map[cell].Is_Jamming(first));
    CHECK(Map[cell].Is_Jamming(fifth));
    Map.UnJam_Cell(cell, first);
    CHECK(!Map[cell].Is_Jamming(first));
    CHECK(Map[cell].Is_Jamming(fifth));
    Map.UnJam_Cell(cell, fifth);
    CHECK(!Map[cell].Is_Jamming(fifth));
    for (int i = 0; i < Session.Players.Count(); i++) {
        if (seen[i]) {
            Map.Map_Cell(cell, TF_Host_House(i));
        }
    }
}
