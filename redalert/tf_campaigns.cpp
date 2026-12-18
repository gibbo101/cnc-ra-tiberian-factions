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
    };

    int Picked = TF_CAMPAIGN_TF;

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
