#include "function.h"
#include "tf_campaigns.h"
#include "tf_coop.h"
#include "tf_launcher.h"

#include <stdio.h>

namespace
{

    struct CampaignInfo
    {
        const char* Id; // the ModText keys' and the logo's id
        bool Opens;
        bool Ready;
        int FirstMission; // its missions' <Mission> numbers, FirstMission to LastMission; none when First > Last
        int LastMission;
        int FirstTab; // the launcher's tab categories its CAMPAIGNS page shows, opening on the first
        int LastTab;
    };

    const CampaignInfo CAMPAIGNS[TF_CAMPAIGN_COUNT] = {
        {"TF", true, false, 1, 99, 6, 10},
        {"RA", true, true, 1, 0, 6, 10},
        {"TD", true, true, 401, 599, 6, 10},
        {"RADUST", true, true, 101, 299, 6, 7},
        {"TDDUST", true, true, 301, 399, 6, 6},
        {"CUSTOM", true, true, 1, 0, 11, 11},
    };
    const int MISSIONS_PER_HUNDRED = 100; // a bundled campaign numbers each side's missions from the next hundred

    // TD's bonus missions by their place in a side's hundred (TD_CAMPAIGNS in scripts/dust_campaigns.py).
    struct BonusSet
    {
        int First;
        int Last;
        int Tab;
        int GdiMissions; // Nod's are numbered on from them
        const char* Label;
    };

    const BonusSet BONUS_SETS[] = {
        {21, 40, 8, 7, "TEXT_TF_LABEL_COVERT"},
        {41, 60, 9, 6, "TEXT_TF_LABEL_SPECIAL"},
        {61, 80, 10, 5, "TEXT_TF_LABEL_FUNPARK"},
    };

    int Picked = TF_CAMPAIGN_TF;
    const char* const MOD_MISSION_PREFIX = "TF"; // the mod's own campaign missions, TF*.INI

    // The remaps that mark a mod mission's houses for the launcher; a mission can't set a house's remap itself.
    const PlayerColorType SOVIET_ORANGE = PCOLOR_ORANGE;
    const PlayerColorType NOD_TD_LOOK = PCOLOR_GREY;
    const PlayerColorType NOD_TD_RED = PCOLOR_BROWN; // Nod's MCV and harvester, exported only, drawn as its buildings
    const PlayerColorType GDI_YELLOW = PCOLOR_GOLD;

    // The file name of the mission playing; a custom mission's scenario name is its path.
    const char* Mission_File(void)
    {
        const char* name = Scen.ScenarioName;
        for (const char* at = name; *at != 0; at++) {
            name = *at == '\\' || *at == '/' ? at + 1 : name;
        }
        return name;
    }

    // True when the mission playing is one of the mod's own, its file named TF*.
    bool Mod_Mission(void)
    {
        return _strnicmp(Mission_File(), MOD_MISSION_PREFIX, strlen(MOD_MISSION_PREFIX)) == 0;
    }

    // True when the mission playing is one of TD's or Tiberian Dust's, by its file's name.
    bool Td_Map(void)
    {
        static const char* const TD_PREFIXES[] = {"TFTG", "TFTN", "TFTX", "TFTC", "TFDU"};
        const char* name = Mission_File();
        for (const char* prefix : TD_PREFIXES) {
            if (_strnicmp(name, prefix, strlen(prefix)) == 0) {
                return true;
            }
        }
        return false;
    }

    bool Valid(int campaign)
    {
        return campaign >= 0 && campaign < TF_CAMPAIGN_COUNT;
    }

    // The bonus set mission `mission` is in, NULL for none.
    const BonusSet* Bonus_Set(int mission)
    {
        if (TF_Campaign_Of_Mission(mission) != TF_CAMPAIGN_TD) {
            return NULL;
        }
        int place = mission % MISSIONS_PER_HUNDRED;
        for (const BonusSet& set : BONUS_SETS) {
            if (place >= set.First && place <= set.Last) {
                return &set;
            }
        }
        return NULL;
    }

} // namespace

bool TF_Campaign_Opens(int campaign)
{
    return Valid(campaign) && CAMPAIGNS[campaign].Opens;
}

bool TF_Campaign_Ready(int campaign)
{
    return Valid(campaign) && CAMPAIGNS[campaign].Ready;
}

bool TF_Campaign_Text(int campaign, const char* part, wchar_t* out, size_t size)
{
    if (!Valid(campaign)) {
        if (size > 0) {
            out[0] = 0;
        }
        return false;
    }
    char key[64];
    snprintf(key, sizeof(key), "TEXT_TF_CAMPAIGN_%s_%s", CAMPAIGNS[campaign].Id, part);
    return TF_Launcher_Text(key, out, size);
}

int TF_Campaign_Of_Mission(int mission)
{
    for (int campaign = 0; campaign < TF_CAMPAIGN_COUNT; campaign++) {
        if (mission >= CAMPAIGNS[campaign].FirstMission && mission <= CAMPAIGNS[campaign].LastMission) {
            return campaign;
        }
    }
    return TF_CAMPAIGN_COUNT;
}

int TF_Campaign_Of_Instance(int mission, bool td_house)
{
    int campaign = TF_Campaign_Of_Mission(mission);
    return campaign == TF_CAMPAIGN_TF && !td_house ? TF_CAMPAIGN_RA : campaign;
}

int TF_Campaign_Mission_Number(int mission)
{
    int place = mission > MISSIONS_PER_HUNDRED ? mission % MISSIONS_PER_HUNDRED : mission;
    const BonusSet* set = Bonus_Set(mission);
    if (set == NULL) {
        return place;
    }
    bool nod = mission >= CAMPAIGNS[TF_CAMPAIGN_TD].FirstMission + MISSIONS_PER_HUNDRED;
    return place - set->First + 1 + (nod ? set->GdiMissions : 0);
}

const char* TF_Campaign_Bonus_Label(int mission)
{
    const BonusSet* set = Bonus_Set(mission);
    return set != NULL ? set->Label : NULL;
}

int TF_Campaign_Bonus_Tab(int mission)
{
    const BonusSet* set = Bonus_Set(mission);
    return set != NULL ? set->Tab : 0;
}

int TF_Campaign_Picked(void)
{
    return Picked;
}

int TF_Campaign_First_Tab(int campaign)
{
    return CAMPAIGNS[Valid(campaign) ? campaign : TF_CAMPAIGN_TF].FirstTab;
}

bool TF_Campaign_Has_Tab(int campaign, int tab)
{
    return Valid(campaign) && tab >= CAMPAIGNS[campaign].FirstTab && tab <= CAMPAIGNS[campaign].LastTab;
}

const char* TF_Campaign_Id(int campaign)
{
    return Valid(campaign) ? CAMPAIGNS[campaign].Id : "";
}

void TF_Campaign_Pick(int campaign)
{
    if (Valid(campaign)) {
        Picked = campaign;
    }
}

bool TF_Campaign_Td_Mission(void)
{
    return TF_Scripted() && Td_Map();
}

bool TF_Campaign_Td_Allies(CCINIClass& ini)
{
    return (Session.Type == GAME_NORMAL || TF_Coop_Map(ini)) && Td_Map();
}

const char* TF_Campaign_Type_Name(const char* name)
{
    static const char* const TD_NAMES[][2] = {{"C10", "TDC10"}, {"MISS", "TDMISS"}};
    for (const char* const* pair : TD_NAMES) {
        if (_stricmp(name, pair[0]) == 0) {
            return TF_Campaign_Td_Mission() ? pair[1] : NULL;
        }
    }
    return NULL;
}

int TF_Campaign_Unit_Remap(HouseClass const* house, bool mcv_or_harvester)
{
    bool red = mcv_or_harvester && house->Class->House == HOUSE_BAD && house->RemapColor == NOD_TD_LOOK
               && TF_Scripted() && Mod_Mission();
    return red ? NOD_TD_RED : house->RemapColor;
}

// RA allies every house with Neutral, where TD follows the map: a house with a team sent to attack civilians isn't.
static void Free_Civilian_Hunters(void)
{
    for (int index = 0; index < TeamTypes.Count(); index++) {
        TeamTypeClass const* team = TeamTypes.Ptr(index);
        HouseClass* house = HouseClass::As_Pointer(team->House);
        for (int step = 0; step < team->MissionCount && house != NULL && !house->IsHuman; step++) {
            TeamMissionClass const& order = team->MissionList[step];
            if (order.Mission == TMISSION_ATTACK && order.Data.Quarry == QUARRY_TD_CIVILIANS) {
                house->Make_Enemy(HOUSE_NEUTRAL);
            }
        }
    }
}

void TF_Campaign_Houses_Read(void)
{
    if (Session.Type != GAME_NORMAL || !Mod_Mission()) {
        return;
    }
    HouseClass* gdi = HouseClass::As_Pointer(HOUSE_GOOD);
    HouseClass* nod = HouseClass::As_Pointer(HOUSE_BAD);
    if (gdi != NULL) {
        gdi->ActLike = HOUSE_GOOD;
    }
    if (nod != NULL) {
        nod->ActLike = HOUSE_BAD;
    }
}

void TF_Campaign_Mission_Started(void)
{
    if ((Session.Type != GAME_NORMAL && !TF_Coop_Mission()) || !Mod_Mission()) {
        return;
    }
    Free_Civilian_Hunters();
    HouseClass* soviets = HouseClass::As_Pointer(HOUSE_USSR);
    HouseClass* nod = HouseClass::As_Pointer(HOUSE_BAD);
    HouseClass* gdi = HouseClass::As_Pointer(HOUSE_GOOD);
    if (soviets != NULL) {
        soviets->RemapColor = SOVIET_ORANGE;
    }
    if (nod != NULL) {
        nod->RemapColor = NOD_TD_LOOK;
    }
    if (gdi != NULL) {
        gdi->RemapColor = GDI_YELLOW;
    }
}

const char* TF_Campaign_Team_Colour(int owner, int remap, bool building)
{
    if (owner == HOUSE_BAD && remap == NOD_TD_LOOK) {
        return building ? "BAD_STRUCTURE" : "BAD_UNIT";
    }
    if (owner == HOUSE_BAD && remap == NOD_TD_RED) {
        return "BAD_STRUCTURE";
    }
    if (owner == HOUSE_USSR && remap == SOVIET_ORANGE) {
        return "MULTI5";
    }
    if (owner == HOUSE_GOOD && remap == GDI_YELLOW) {
        return "MULTI1";
    }
    return NULL;
}
