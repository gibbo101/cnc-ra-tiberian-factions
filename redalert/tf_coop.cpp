/*
**	Co-op missions: a LAN map flagged [Basic] IsCoopMode=yes runs its houses, teams and triggers as the campaign does,
**	for human players who win or lose together (docs/coop-missions-design.md).
*/
#include "function.h"
#include "tf_coop.h"
#include "tf_settings.h"

extern bool MPSuperWeaponDisable;

namespace
{

    const int MULTI_HOUSES = HOUSE_COUNT - HOUSE_MULTI1;

    bool Coop = false;
    int MapCredits[MULTI_HOUSES]; // each human house's Credits= from the map, -1 when its section has none
    int MapTech[MULTI_HOUSES];    // each human house's TechLevel= from the map, -1 when its section has none

    /*
**	The action types that act on the player alone, through PlayerPtr.
*/
    bool Is_Player_Action(TActionType action)
    {
        return action == TACTION_TEXT_TRIGGER || action == TACTION_PLAY_SPEECH || action == TACTION_PLAY_SOUND
               || action == TACTION_REVEAL_SOME || action == TACTION_REVEAL_ZONE || action == TACTION_REVEAL_ALL
               || action == TACTION_CREEP_SHADOW;
    }

    /*
**	Allies a house with the Multi houses its Allies= line names, which the stock owner list leaves out.
*/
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

    /*
**	The house of the lobby player at `index`, or NULL.
*/
    HouseClass* Player_House(int index)
    {
        return HouseClass::As_Pointer(Session.Players[index]->Player.ID);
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
        HouseClass* human = Player_House(index);
        for (int other = 0; other < Session.Players.Count(); other++) {
            HouseClass* friend_house = Player_House(other);
            if (other != index && human != NULL && friend_house != NULL && human->IsHuman && friend_house->IsHuman) {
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
        HouseClass* human = Player_House(index);
        if (human != NULL && human->IsHuman && (human->Is_Ally(house) || named->Is_Ally(human))) {
            return true;
        }
    }
    return false;
}

void TF_Coop_Flag_Humans(bool win)
{
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Player_House(index);
        if (human != NULL && human->IsHuman) {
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
        HouseClass* human = Player_House(index);
        if (human != NULL && human->IsHuman) {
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
        HouseClass* human = Player_House(index);
        if (human != NULL && human->IsHuman) {
            PlayerPtr = human;
            action(house, object, id, cell);
        }
    }
    PlayerPtr = kept;
    running = outer;
    return true;
}

void TF_Coop_Discovered(TechnoClass* techno, HouseClass* house)
{
    if (!Coop || ScenarioInit || house == NULL || !house->IsHuman || techno->House->IsHuman) {
        return;
    }
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* other = Player_House(index);
        if (other != NULL && other != house && other->IsHuman && techno->Is_Discovered_By_Player(other)) {
            return;
        }
    }
    HouseClass* owner = techno->House;
    if (techno->Trigger.Is_Valid()) {
        techno->Trigger->Spring(TEVENT_DISCOVERED, techno);
    }
    owner->IsDiscovered = true;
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
    if (!Coop) {
        return;
    }
    file.Get(MapCredits, sizeof(MapCredits));
    file.Get(MapTech, sizeof(MapTech));
    TF_Settings_Campaign_AI();
}
