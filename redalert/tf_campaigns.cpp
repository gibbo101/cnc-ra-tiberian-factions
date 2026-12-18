#include "function.h"
#include "tf_campaigns.h"
#include "tf_launcher.h"

#include <stdio.h>

namespace
{

    struct CampaignInfo
    {
        const char* Id; // the ModText keys' and the logo's id
        bool Opens;
        bool Ready;
    };

    const CampaignInfo CAMPAIGNS[TF_CAMPAIGN_COUNT] = {
        {"TF", true, false},
        {"RA", false, false},
        {"TD", false, false},
        {"RADUST", false, false},
        {"TDDUST", false, false},
        {"CUSTOM", true, true},
    };

    int Picked = TF_CAMPAIGN_TF;
    const char* const MOD_MISSION_PREFIX = "TF"; // the mod's own campaign missions, TF*.INI

    // The remaps that mark a mod mission's houses for the launcher; a mission can't set a house's remap itself.
    const PlayerColorType SOVIET_ORANGE = PCOLOR_ORANGE;
    const PlayerColorType NOD_TD_LOOK = PCOLOR_GREY;

    // True when the mission playing is one of the mod's own, its file named TF*; a custom mission's name is its path.
    bool Mod_Mission(void)
    {
        const char* name = Scen.ScenarioName;
        for (const char* at = name; *at != 0; at++) {
            name = *at == '\\' || *at == '/' ? at + 1 : name;
        }
        return _strnicmp(name, MOD_MISSION_PREFIX, strlen(MOD_MISSION_PREFIX)) == 0;
    }

    bool Valid(int campaign)
    {
        return campaign >= 0 && campaign < TF_CAMPAIGN_COUNT;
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

int TF_Campaign_Picked(void)
{
    return Picked;
}

void TF_Campaign_Pick(int campaign)
{
    if (Valid(campaign)) {
        Picked = campaign;
    }
}

void TF_Campaign_Mission_Started(void)
{
    if (Session.Type != GAME_NORMAL || !Mod_Mission()) {
        return;
    }
    HouseClass* soviets = HouseClass::As_Pointer(HOUSE_USSR);
    HouseClass* nod = HouseClass::As_Pointer(HOUSE_BAD);
    if (soviets != NULL) {
        soviets->RemapColor = SOVIET_ORANGE;
    }
    if (nod != NULL) {
        nod->RemapColor = NOD_TD_LOOK;
    }
}

const char* TF_Campaign_Team_Colour(int owner, int remap, bool building)
{
    if (owner == HOUSE_BAD && remap == NOD_TD_LOOK) {
        return building ? "BAD_STRUCTURE" : "BAD_UNIT";
    }
    if (owner == HOUSE_USSR && remap == SOVIET_ORANGE) {
        return "TF_USSR";
    }
    return NULL;
}
