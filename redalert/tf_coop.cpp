/*
**	Co-op missions: a LAN map flagged [Basic] IsCoopMode=yes runs its houses, teams and triggers as the campaign does,
**	for human players who win or lose together (docs/coop-missions-design.md).
*/
#include "function.h"
#include "tf_coop.h"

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
        return action == TACTION_TEXT_TRIGGER || action == TACTION_PLAY_SPEECH || action == TACTION_REVEAL_SOME
               || action == TACTION_REVEAL_ZONE || action == TACTION_REVEAL_ALL || action == TACTION_CREEP_SHADOW;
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

void TF_Coop_Read(CCINIClass& ini, int lobby_tech)
{
    Coop = Session.Type == GAME_GLYPHX_MULTIPLAYER && ini.Get_Bool("Basic", "IsCoopMode", false);
    if (!Coop) {
        return;
    }
    Session.Options.Goodies = false;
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
#if TF_DEV_BUILD
    TF_Coop_Log_State("houses assigned");
#endif
}

void TF_Coop_Flag_Humans(bool win)
{
#if TF_DEV_BUILD
    TF_Coop_Log_State(win ? "win action" : "lose action");
#endif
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
#if TF_DEV_BUILD
    TF_Coop_Log_State("humans defeated");
#endif
}

bool TF_Coop_Each_Human(TActionClass& action, HousesType house, ObjectClass* object, int id, CELL cell)
{
    static bool running = false;
    if (!Coop || running || !Is_Player_Action(action.Action)) {
        return false;
    }
    running = true;
    HouseClass* kept = PlayerPtr;
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* human = Player_House(index);
        if (human != NULL && human->IsHuman) {
            PlayerPtr = human;
            action(house, object, id, cell);
        }
    }
    PlayerPtr = kept;
    running = false;
    return true;
}

void TF_Coop_Discovered(TechnoClass* techno, HouseClass* house)
{
    if (!Coop || ScenarioInit || house == NULL || !house->IsHuman || techno->House->IsHuman) {
        return;
    }
    if (techno->Trigger.Is_Valid()) {
        techno->Trigger->Spring(TEVENT_DISCOVERED, techno);
    }
    techno->House->IsDiscovered = true;
}

long long TF_Coop_Message_Key(long long id, HouseClass const* player)
{
    if (!Coop || player == NULL) {
        return id;
    }
    return id | ((long long)(player->Class->House + 1) << 40);
}

#if TF_DEV_BUILD
extern int MPlayerTeamIDs[];

void TF_Coop_Log_State(char const* why)
{
    static int lines = 0;
    char const* home = getenv("USERPROFILE");
    if (!Coop || home == NULL || lines > 400) {
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_coop.log", home);
    FILE* f = fopen(path, lines == 0 ? "w" : "a");
    if (f == NULL) {
        return;
    }
    fprintf(f, "frame %d: %s\n", (int)Frame, why);
    for (int index = 0; index < Session.Players.Count(); index++) {
        HouseClass* house = Player_House(index);
        if (house != NULL) {
            fprintf(f,
                    "  %s %s human=%d team=%d defeated=%d towin=%d tolose=%d allies=%08lx objects=%d\n",
                    Session.Players[index]->Name,
                    house->Class->IniName,
                    house->IsHuman,
                    MPlayerTeamIDs[index],
                    house->IsDefeated,
                    house->IsToWin,
                    house->IsToLose,
                    (unsigned long)house->Get_Allies(),
                    house->CurUnits + house->CurInfantry + house->CurVessels + house->CurAircraft
                        + house->CurBuildings);
            lines++;
        }
    }
    lines++;
    fclose(f);
}
#endif
