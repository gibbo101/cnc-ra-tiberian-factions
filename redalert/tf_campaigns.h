#ifndef TF_CAMPAIGNS_H
#define TF_CAMPAIGNS_H

#include <stddef.h>

// The campaigns the CAMPAIGNS selector lists, in its order (CAMPAIGN_LOGOS in scripts/campaign_select_art.py).
enum TFCampaign
{
    TF_CAMPAIGN_TF,
    TF_CAMPAIGN_RA,
    TF_CAMPAIGN_TD,
    TF_CAMPAIGN_RA_DUST,
    TF_CAMPAIGN_TD_DUST,
    TF_CAMPAIGN_CUSTOM,
    TF_CAMPAIGN_COUNT
};

// True when the selector's OPEN shows the CAMPAIGNS page for `campaign`.
bool TF_Campaign_Opens(int campaign);

// True when `campaign` has missions to play; false shows its state as a warning.
bool TF_Campaign_Ready(int campaign);

// A campaign's text, the ModText key TEXT_TF_CAMPAIGN_<id>_<part> (NAME, TITLE, STATE, DESC1..4, CREDIT), into
// `out`; false, and `out` empty, for a key the mod lacks.
bool TF_Campaign_Text(int campaign, const char* part, wchar_t* out, size_t size);

// The campaign the CAMPAIGNS page shows: the selector's last pick, Tiberian Factions' own before any.
int TF_Campaign_Picked(void);
void TF_Campaign_Pick(int campaign);

// In the game, once a mission's houses are set up: in a single-player mission of the mod's own campaign, its file
// named TF*, marks the Soviets and Nod (BadGuy) by remap, which reaches the launchers with every object.
void TF_Campaign_Mission_Started(void);

// In a launcher: the colour name (CNCRATEAMCOLORS.XML) for an object `owner` owns, exported with `remap`: in the mod's
// own campaign, Nod as TD paints it (red buildings, white units) and the Soviets orange; NULL keeps stock.
const char* TF_Campaign_Team_Colour(int owner, int remap, bool building);

#endif
