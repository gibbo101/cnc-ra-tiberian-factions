/*
**	Co-op missions: a LAN map flagged [Basic] IsCoopMode=yes runs its houses, teams and triggers as the campaign does,
**	for human players who win or lose together (docs/coop-missions-design.md).
*/
#include "function.h"
#include <climits>
#include <vector>
#include "tf_coop.h"
#include "tf_settings.h"

extern bool MPSuperWeaponDisable;

namespace
{

    const int MULTI_HOUSES = HOUSE_COUNT - HOUSE_MULTI1;

    bool Coop = false;
    int MapCredits[MULTI_HOUSES]; // each human house's Credits= from the map, -1 when its section has none
    int MapTech[MULTI_HOUSES];    // each human house's TechLevel= from the map, -1 when its section has none

    // The action types that act on the player alone, through PlayerPtr.
    bool Is_Player_Action(TActionType action)
    {
        return action == TACTION_TEXT_TRIGGER || action == TACTION_PLAY_SPEECH || action == TACTION_PLAY_SOUND
               || action == TACTION_REVEAL_SOME || action == TACTION_REVEAL_ZONE || action == TACTION_REVEAL_ALL
               || action == TACTION_CREEP_SHADOW;
    }

    // Allies a house with the Multi houses its Allies= line names, which the stock owner list leaves out.
    void Ally_Named_Players(CCINIClass& ini, HouseClass* house)
    {
        char buffer[128];
        if (!ini.Get_String(house->Class->IniName, "Allies", "", buffer, sizeof(buffer))) {
            return;
        }
        for (char* name = strtok(buffer, ","); name != NULL; name = strtok(NULL, ",")) {
            HousesType named = HouseTypeClass::From_Name(name);
            if (named >= HOUSE_MULTI1 && named <= HOUSE_MULTI8 && !house->Is_Ally(named)) {
                house->Make_Ally(named);
            }
        }
    }

    // The house of the lobby player at `index` while a human plays it, else NULL.
    HouseClass* Human_At(int index)
    {
        HouseClass* house = HouseClass::As_Pointer(Session.Players[index]->Player.ID);
        return house != NULL && house->IsHuman ? house : NULL;
    }

    // True for a lobby seat's house: a player still playing or one who has left.
    bool Seat_House(HousesType house)
    {
        HouseClass const* seat = HouseClass::As_Pointer(house);
        return seat != NULL && seat->Class->House >= HOUSE_MULTI1 && (seat->IsHuman || seat->WasHuman);
    }

    // True for an event that a unit springs by entering a cell, zone or line.
    bool Is_Entry_Event(TEventType event)
    {
        return event == TEVENT_PLAYER_ENTERED || event == TEVENT_ENTERS_ZONE || event == TEVENT_CROSS_HORIZONTAL
               || event == TEVENT_CROSS_VERTICAL;
    }

    // True when `event` belongs to a trigger that needs two different human players, both still playing, to enter.
    bool Needs_Both_Players(TEventClass const* event)
    {
        for (int index = 0; index < TriggerTypes.Count(); index++) {
            TriggerTypeClass const* type = TriggerTypes.Ptr(index);
            if (&type->Event1 != event && &type->Event2 != event) {
                continue;
            }
            if (type->EventControl != MULTI_AND || !Is_Entry_Event(type->Event1.Event)
                || !Is_Entry_Event(type->Event2.Event) || type->Event1.Data.House == type->Event2.Data.House) {
                return false;
            }
            HouseClass const* first = HouseClass::As_Pointer(type->Event1.Data.House);
            HouseClass const* second = HouseClass::As_Pointer(type->Event2.Data.House);
            return first != NULL && second != NULL && first->Class->House >= HOUSE_MULTI1
                   && second->Class->House >= HOUSE_MULTI1 && first->IsHuman && second->IsHuman;
        }
        return false;
    }

    // True when the two cells are no more than `across` columns and `down` rows apart.
    bool Within(CELL a, CELL b, int across, int down)
    {
        return abs(Cell_X(a) - Cell_X(b)) <= across && abs(Cell_Y(a) - Cell_Y(b)) <= down;
    }

    template <class T> void Add_Own_Cells(TFixedIHeapClass<T>& heap, HousesType house, std::vector<CELL>& cells)
    {
        for (int index = 0; index < heap.Count(); index++) {
            T* object = heap.Ptr(index);
            if (!object->IsInLimbo && object->House->Class->House == house) {
                cells.push_back(Coord_Cell(object->Coord));
            }
        }
    }

    // True for a building no side is based on: a village's, an oil tanker, a hospital, a bio lab or a mission's own.
    bool Civilian_Building(BuildingClass const* building)
    {
        StructType type = building->Class->Type;
        return (type >= STRUCT_V01 && type <= STRUCT_BARREL3) || type == STRUCT_TDARCO || type == STRUCT_HOSPITAL
               || type == STRUCT_BIO_LAB || type == STRUCT_MISSION;
    }

    // Where the house's own forces stand, or with `civilians` its civilians; civilian buildings never count.
    std::vector<CELL> Own_Cells(HousesType house, bool civilians)
    {
        std::vector<CELL> cells;
        for (int index = 0; index < Infantry.Count(); index++) {
            InfantryClass* man = Infantry.Ptr(index);
            if (!man->IsInLimbo && man->House->Class->House == house && (bool)man->Class->IsCivilian == civilians) {
                cells.push_back(Coord_Cell(man->Coord));
            }
        }
        if (civilians) {
            return cells;
        }
        for (int index = 0; index < Buildings.Count(); index++) {
            BuildingClass* building = Buildings.Ptr(index);
            if (!building->IsInLimbo && building->House->Class->House == house && !Civilian_Building(building)) {
                cells.push_back(Coord_Cell(building->Coord));
            }
        }
        Add_Own_Cells(Units, house, cells);
        Add_Own_Cells(Vessels, house, cells);
        return cells;
    }

    // The cell with the most others in view of it, -1 when there are none.
    CELL Largest_Group(std::vector<CELL> const& cells)
    {
        CELL largest = -1;
        int most = 0;
        for (size_t index = 0; index < cells.size(); index++) {
            int group = 0;
            for (size_t other = 0; other < cells.size(); other++) {
                group += Within(cells[index], cells[other], 10, 6);
            }
            if (group > most) {
                most = group;
                largest = cells[index];
            }
        }
        return largest;
    }

    // Where a reinforcement team comes into play: its landing or drop, or the map edge when it walks in far from there.
    CELL Entry_Cell(TeamTypeClass const* team)
    {
        CELL origin = team->Origin >= 0 ? Scen.Waypoint[team->Origin] : -1;
        if (origin <= 0) {
            return -1;
        }
        for (int index = 0; index < team->ClassCount; index++) {
            RTTIType kind = team->Members[index].Class->What_Am_I();
            if (kind == RTTI_VESSELTYPE || kind == RTTI_AIRCRAFTTYPE) {
                return origin;
            }
        }
        CELL edge = Map.Calculated_Cell(SOURCE_NORTH, team->Origin, -1, SPEED_TRACK);
        return Within(edge, origin, 10, 6) ? origin : edge;
    }

    // Where the first team sent to the house by `latest` on the scenario clock comes into play, -1 when none is.
    CELL First_Arrival(HousesType house, int latest)
    {
        CELL cell = -1;
        int soonest = INT_MAX;
        for (int index = 0; index < TriggerTypes.Count(); index++) {
            TriggerTypeClass* trigger = TriggerTypes.Ptr(index);
            int time = trigger->Event1.Event == TEVENT_TIME ? trigger->Event1.Data.Value : INT_MAX - 1;
            TActionClass const* actions[] = {&trigger->Action1, &trigger->Action2};
            for (int slot = 0; slot < 2; slot++) {
                if (actions[slot]->Action != TACTION_REINFORCEMENTS || !actions[slot]->Team.Is_Valid()) {
                    continue;
                }
                TeamTypeClass const* team = actions[slot]->Team;
                if (team->House == house && time <= latest && time < soonest && Entry_Cell(team) != -1) {
                    soonest = time;
                    cell = Entry_Cell(team);
                }
            }
        }
        return cell;
    }

} // namespace

bool TF_Coop_Mission(void)
{
    return Coop;
}

bool TF_Scripted(void)
{
    return Session.Type == GAME_NORMAL || Coop;
}

bool TF_Coop_Scenario_House(HouseClass const* house)
{
    return Coop && house != NULL && house->Class->House < HOUSE_MULTI1;
}

bool TF_Coop_Human(HouseClass const* house)
{
    return Coop && house != NULL && house->IsHuman;
}

bool TF_Coop_Wiped_Out(HouseClass const* house)
{
    for (int index = 0; index < Units.Count(); index++) {
        if (Units.Ptr(index)->House == house) {
            return false;
        }
    }
    for (int index = 0; index < Vessels.Count(); index++) {
        VesselClass* vessel = Vessels.Ptr(index);
        if (vessel->House == house && *vessel != VESSEL_TDGUNBOAT && !vessel->IsInLimbo) {
            return false;
        }
    }
    for (int index = 0; index < Infantry.Count(); index++) {
        InfantryClass* man = Infantry.Ptr(index);
        if (man->House == house && (!man->Class->IsCivilian || *man == INFANTRY_EINSTEIN)) {
            return false;
        }
    }
    for (int index = 0; index < Buildings.Count(); index++) {
        BuildingClass* building = Buildings.Ptr(index);
        if (building->House == house && !building->IsInLimbo && building->Strength > 0
            && building->Class->IsLegalTarget && !building->Class->IsInsignificant && !Civilian_Building(building)) {
            return false;
        }
    }
    return true;
}

void TF_Coop_Clear(void)
{
    Coop = false;
}

bool TF_Coop_Map(CCINIClass& ini)
{
    return Session.Type == GAME_GLYPHX_MULTIPLAYER && ini.Get_Bool("Basic", "IsCoopMode", false);
}

void TF_Coop_Read(CCINIClass& ini, int lobby_tech)
{
    Coop = TF_Coop_Map(ini);
    if (!Coop) {
        return;
    }
    TF_Settings_Campaign_AI();
    Session.Options.Goodies = false;
    Scen.IsTruckCrate = false;
    Session.Options.Tiberium = 1;
    Special.IsShadowGrow = false;
    Special.UseMCVDeploy = false;
    Special.IsMCVDeploy = false;
    Special.ModernBalance = false;
    MPSuperWeaponDisable = false;
    TF_UnholyAlliance = false;
    Special.IsEarlyWin = false;
    Scen.EnableEvac = ini.Get_Bool("Basic", "EnableEvac", true);
    for (HousesType house = HOUSE_FIRST; house < HOUSE_COUNT; house++) {
        char const* name = HouseTypeClass::As_Reference(house).IniName;
        bool has_tech = ini.Is_Present(name, "TechLevel");
        HouseClass* hptr = HouseClass::As_Pointer(house);
        if (house >= HOUSE_MULTI1) {
            MapCredits[house - HOUSE_MULTI1] =
                ini.Is_Present(name, "Credits") ? ini.Get_Int(name, "Credits", 0) * 100 : -1;
            MapTech[house - HOUSE_MULTI1] = has_tech ? ini.Get_Int(name, "TechLevel", 0) : -1;
        } else if (!has_tech && hptr != NULL) {
            hptr->Control.TechLevel = lobby_tech;
        }
        if (hptr != NULL) {
            Ally_Named_Players(ini, hptr);
        }
    }
}

int TF_Coop_Credits(HousesType house, int lobby)
{
    if (!Coop || house < HOUSE_MULTI1 || MapCredits[house - HOUSE_MULTI1] < 0) {
        return lobby;
    }
    return MapCredits[house - HOUSE_MULTI1];
}

int TF_Coop_Tech_Level(HousesType house, int lobby)
{
    if (!Coop || house < HOUSE_MULTI1 || MapTech[house - HOUSE_MULTI1] < 0) {
        return lobby;
    }
    return MapTech[house - HOUSE_MULTI1];
}

void TF_Coop_Ally_Humans(void)
{
    if (!Coop) {
        return;
    }
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        for (int other = 0; other < Session.Players.Count(); other++) {
            HouseClass* friend_house = Human_At(other);
            if (other != index && human != NULL && friend_house != NULL) {
                human->Make_Ally(friend_house->Class->House);
            }
        }
    }
}

bool TF_Coop_Humans_Side(HousesType house)
{
    HouseClass* named = HouseClass::As_Pointer(house);
    if (named == NULL || named->IsHuman) {
        return true;
    }
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        if (human != NULL && (human->Is_Ally(house) || named->Is_Ally(human))) {
            return true;
        }
    }
    return false;
}

void TF_Coop_Flag_Humans(bool win)
{
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        if (human != NULL) {
            if (win) {
                human->Flag_To_Win();
            } else {
                human->Flag_To_Lose();
            }
        }
    }
}

void TF_Coop_Leave(HouseClass* house)
{
    house->WasHuman = true;
    house->IsHuman = false;
    house->IQ = 0;
    house->IsBaseBuilding = false;
}

void TF_Coop_Defeat_Humans(void)
{
    if (!Coop) {
        return;
    }
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        if (human != NULL) {
            human->IsDefeated = true;
        }
    }
}

bool TF_Coop_Each_Human(TActionClass& action, HousesType house, ObjectClass* object, int id, CELL cell)
{
    static TActionClass const* running = NULL;
    if (!Coop || running == &action || !Is_Player_Action(action.Action)) {
        return false;
    }
    TActionClass const* outer = running;
    running = &action;
    HouseClass* kept = PlayerPtr;
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        if (human != NULL) {
            PlayerPtr = human;
            action(house, object, id, cell);
        }
    }
    PlayerPtr = kept;
    running = outer;
    return true;
}

CELL TF_Coop_Start_Cell(HousesType house, CELL average)
{
    std::vector<CELL> forces = Own_Cells(house, false);
    for (size_t index = 0; index < forces.size(); index++) {
        if (Within(average, forces[index], 4, 4) && Map[average].Is_Mapped(house)) {
            return average;
        }
    }
    const int MINUTE = 10; // TEVENT_TIME counts tenths of a minute
    CELL cell = Largest_Group(forces);
    if (cell == -1) {
        cell = First_Arrival(house, MINUTE);
    }
    if (cell == -1) {
        cell = Largest_Group(Own_Cells(house, true));
    }
    if (cell == -1) {
        cell = First_Arrival(house, INT_MAX);
    }
    if (cell == -1) {
        cell = Scen.Waypoint[WAYPT_HOME];
    }
    return cell != -1 ? cell : average;
}

bool TF_Coop_Reveal(CELL cell, int range)
{
    if (!Coop) {
        return false;
    }
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        if (human != NULL) {
            Map.Sight_From(cell, range, human, false);
        }
    }
    return true;
}

void TF_Coop_Discovered(TechnoClass* techno, HouseClass* house)
{
    if (!Coop || house == NULL || !house->IsHuman || techno->House->IsHuman) {
        return;
    }
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* other = Human_At(index);
        if (other != NULL && other != house && techno->Is_Discovered_By_Player(other)) {
            return;
        }
    }
    techno->House->IsDiscovered = true;
    if (!ScenarioInit && techno->Trigger.Is_Valid()) {
        techno->Trigger->Spring(TEVENT_DISCOVERED, techno);
    }
}

bool TF_Coop_Seen_Unselected(TechnoClass const* techno)
{
    if (!Coop) {
        return !techno->Is_Selected_By_Player() && techno->Is_Discovered_By_Player();
    }
    bool seen = false;
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Human_At(index);
        if (human == NULL) {
            continue;
        }
        if (techno->Is_Selected_By_Player(human)) {
            return false;
        }
        seen = seen || techno->Is_Discovered_By_Player(human);
    }
    return seen;
}

bool TF_Coop_Enters_For(TEventClass const* event, ObjectClass const* object)
{
    if (!Coop || object == NULL || !Seat_House(event->Data.House)) {
        return false;
    }
    HouseClass const* owner = HouseClass::As_Pointer(object->Owner());
    return owner != NULL && owner->IsHuman && !Needs_Both_Players(event);
}

long long TF_Coop_Message_Key(long long id, HouseClass const* player)
{
    if (!Coop || player == NULL) {
        return id;
    }
    return id | ((long long)(player->Class->House + 1) << 40);
}

void TF_Coop_Save(Pipe& file)
{
    int coop = Coop ? 1 : 0;
    file.Put(&coop, sizeof(coop));
    file.Put(MapCredits, sizeof(MapCredits));
    file.Put(MapTech, sizeof(MapTech));
}

void TF_Coop_Load(Straw& file)
{
    int coop = 0;
    file.Get(&coop, sizeof(coop));
    Coop = coop == 1;
    // Trap: TF_Coop_Save always writes both tables; skipping them misreads every field Load_Game reads after.
    file.Get(MapCredits, sizeof(MapCredits));
    file.Get(MapTech, sizeof(MapTech));
    if (Coop) {
        TF_Settings_Campaign_AI();
    }
}
