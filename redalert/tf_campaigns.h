#ifndef TF_CAMPAIGNS_H
#define TF_CAMPAIGNS_H

#include <stddef.h>

class CCINIClass;
class HouseClass;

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

// The campaign whose missions carry <Mission> number `mission`; TF_CAMPAIGN_COUNT for none.
int TF_Campaign_Of_Mission(int mission);

// The campaign whose page lists a mission: RA's own Allied and Soviet missions, its expansions' among them, are the
// Red Alert campaign's.
int TF_Campaign_Of_Instance(int mission, bool td_house);

// The number a mission's label shows: a campaign numbering a side's missions from 101 or 201 shows 1 on, and each of
// TD's bonus sets counts from 1, GDI's missions first.
int TF_Campaign_Mission_Number(int mission);

// The ModText key naming the bonus set (Covert Ops, Special Ops, Funpark) mission `mission` is in; NULL for none.
const char* TF_Campaign_Bonus_Label(int mission);

// The tab category TD's bonus mission `mission` is listed on; 0 for any other mission.
int TF_Campaign_Bonus_Tab(int mission);

// The campaign the CAMPAIGNS page shows: the selector's last pick, Tiberian Factions' own before any.
int TF_Campaign_Picked(void);
void TF_Campaign_Pick(int campaign);

// The launcher's tab category the campaign's page opens on, and whether the page has tab category `tab` (6 to 11).
int TF_Campaign_First_Tab(int campaign);
bool TF_Campaign_Has_Tab(int campaign, int tab);

// The id naming the campaign in its ModText keys and its page's tab widgets.
const char* TF_Campaign_Id(int campaign);

// In the game, once a scenario's houses are read: in a single-player mission of the mod's own, its file named TF*,
// GoodGuy acts as GDI and BadGuy as Nod, where every other mission casts them as Greece and the USSR.
void TF_Campaign_Houses_Read(void);

// True in a Tiberian Dawn or Tiberian Dust mission, single player or co-op.
bool TF_Campaign_Td_Mission(void);

// True as a Tiberian Dawn or Tiberian Dust mission's map is read, single player or co-op: it alone names the
// civilians' friends. TF_Campaign_Td_Mission knows a co-op one only once its houses are in.
bool TF_Campaign_Td_Allies(CCINIClass& ini);

// The name an object of type `name` goes out to the launchers under, for its tooltip: TD's Nikoomba and Prison in a
// Tiberian Dawn mission, else NULL.
const char* TF_Campaign_Type_Name(const char* name);

// The remap a unit of `house` goes out under: its house's, but TD paints Nod's MCV and harvester as it does buildings.
int TF_Campaign_Unit_Remap(HouseClass const* house, bool mcv_or_harvester);

// In the game, once a mission's houses are set up: in a single-player or co-op mission of the mod's own, its file
// named TF*, marks the Soviets, Nod (BadGuy) and GDI (GoodGuy) by remap, for the launchers, and sets the houses with teams
// that attack civilians against them.
void TF_Campaign_Mission_Started(void);

// In a launcher: the colour name (CNCRATEAMCOLORS.XML) of an object `owner` owns, exported with `remap`: in the
// mod's own missions Nod's red buildings and white units, orange Soviets and yellow GDI; NULL keeps stock.
const char* TF_Campaign_Team_Colour(int owner, int remap, bool building);

#endif
