/*
**	The player settings file, Documents/CnCRemastered/tf_settings.ini, described in docs/player-settings.md.
*/
#include "function.h"
#include "tf_settings.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>

namespace {

/*
**	Each lobby faction value's key: the lobby value is the country row plus two (GDI, Nod, Soviets, Allies, then the
**	duplicate rows, TS GDI on Germany's and TS Nod on France's).
*/
const char* const FACTION_KEYS[] = {NULL, NULL, "GDI", "NOD", "SOVIETS", "ALLIES", "SOVIETS", "TSGDI",
#if TF_TS_NOD_FACTION
                                    "TSNOD",
#else
                                    "ALLIES",
#endif
                                    "ALLIES"};

int HostSidebar = TF_SIDEBAR_SENT | TF_SIDEBAR_RANGE_RINGS;
int HouseSidebar[TF_SETTINGS_MAX_HOUSES];
bool AIClassic = false;
bool AIFairFog = true;
bool AIStagedWaves = true;
bool AINaval = true;
bool AIEarlyRadar = true;
bool UnitsAStar = true;
bool UnitsGiveWay = true;
bool UnitsHarvesters = true;
bool UnitsSeeThrough = true;
bool EnvironmentSpills = true;
bool EnvironmentTakeover = true;

/*
**	A house's sidebar bits: its launcher's when sent this match, else the host's file as the match read it.
*/
int Sidebar_Bits(int house)
{
    bool sent = house >= 0 && house < TF_SETTINGS_MAX_HOUSES && (HouseSidebar[house] & TF_SIDEBAR_SENT) != 0;
    return sent ? HouseSidebar[house] : HostSidebar;
}

} // namespace

const char* TF_Faction_Key(int lobby_faction)
{
    return (lobby_faction >= 0 && lobby_faction < (int)ARRAY_SIZE(FACTION_KEYS)) ? FACTION_KEYS[lobby_faction] : NULL;
}

const char* TF_House_Faction_Key(int house)
{
    switch (house) {
    case HOUSE_GOOD:
        return "GDI";
    case HOUSE_BAD:
        return "NOD";
    case HOUSE_SPAIN:
    case HOUSE_GREECE:
        return "ALLIES";
    default:
        return TF_Faction_Key(house + 2);
    }
}

const char* TF_House_Side_Name(int house)
{
    switch (house) {
    case HOUSE_GOOD:
        return "GDI";
    case HOUSE_BAD:
        return "Nod";
    case HOUSE_GERMANY:
        return "TS GDI";
    case HOUSE_FRANCE:
        return "TS Nod";
    case HOUSE_USSR:
    case HOUSE_UKRAINE:
        return "Soviet";
    default:
        return "Allied";
    }
}

bool TF_Documents_Path(const char* file, char* path, size_t size)
{
    const char* up = getenv("USERPROFILE");
    if (up == NULL) {
        return false;
    }
    snprintf(path, size, "%s\\Documents\\CnCRemastered\\%s", up, file);
    return true;
}

bool TF_Setting_On(const char* section, const char* key)
{
    char path[MAX_PATH];
    if (!TF_Documents_Path(TF_SETTINGS_FILE, path, sizeof(path))) {
        return true;
    }
    return GetPrivateProfileIntA(section, key, 1, path) != 0;
}

void TF_Setting_Set(const char* section, const char* key, bool on)
{
    char path[MAX_PATH];
    if (TF_Documents_Path(TF_SETTINGS_FILE, path, sizeof(path))) {
        WritePrivateProfileStringA(section, key, on ? NULL : "0", path);
    }
}

void TF_Setting_Text(const char* section, const char* key, char* out, size_t size)
{
    char path[MAX_PATH];
    out[0] = 0;
    if (TF_Documents_Path(TF_SETTINGS_FILE, path, sizeof(path))) {
        GetPrivateProfileStringA(section, key, "", out, (DWORD)size, path);
    }
}

void TF_Setting_Set_Text(const char* section, const char* key, const char* text)
{
    char path[MAX_PATH];
    if (TF_Documents_Path(TF_SETTINGS_FILE, path, sizeof(path))) {
        WritePrivateProfileStringA(section, key, text, path);
    }
}

void TF_Settings_Load(bool campaign)
{
    HostSidebar = TF_Settings_Sidebar_Bits();
    AIClassic = !TF_Setting_On("AI", "TFAI");
    AIFairFog = !AIClassic && TF_Setting_On("AI", "FairFog");
    AIStagedWaves = !AIClassic && TF_Setting_On("AI", "StagedWaves");
    AINaval = !AIClassic && TF_Setting_On("AI", "Naval");
    AIEarlyRadar = !AIClassic && TF_Setting_On("AI", "EarlyRadar");
    if (campaign) {
        TF_Settings_Campaign_AI();
    }
    UnitsAStar = TF_Setting_On("Units", "AStar");
    UnitsGiveWay = TF_Setting_On("Units", "GiveWay");
    UnitsHarvesters = TF_Setting_On("Units", "Harvesters");
    UnitsSeeThrough = TF_Setting_On("Units", "SeeThrough");
    EnvironmentSpills = TF_Setting_On("Environment", "Spills");
    EnvironmentTakeover = TF_Setting_On("Environment", "Takeover");
    for (int house = 0; house < TF_SETTINGS_MAX_HOUSES; house++) {
        HouseSidebar[house] = 0;
    }
}

void TF_Settings_Campaign_AI(void)
{
    AIClassic = false;
    AIFairFog = true;
    AIStagedWaves = true;
    AINaval = true;
    AIEarlyRadar = true;
}

int TF_Settings_Sidebar_Bits(void)
{
    return TF_SIDEBAR_SENT | (TF_Setting_On("Sidebar", "VanillaOrder") ? 0 : TF_SIDEBAR_SORT_BY_PRICE)
           | (TF_Setting_On("Battlefield", "RangeRings") ? TF_SIDEBAR_RANGE_RINGS : 0);
}

void TF_Settings_Take_Sidebar(int house, int bits)
{
    if (house >= 0 && house < TF_SETTINGS_MAX_HOUSES && (bits & TF_SIDEBAR_SENT) != 0) {
        HouseSidebar[house] = bits;
    }
}

bool TF_Sidebar_Sorts_By_Price(int house)
{
    return (Sidebar_Bits(house) & TF_SIDEBAR_SORT_BY_PRICE) != 0;
}

bool TF_Shows_Range_Rings(int house)
{
    return (Sidebar_Bits(house) & TF_SIDEBAR_RANGE_RINGS) != 0;
}

bool TF_AI_Classic(void)
{
    return AIClassic;
}

bool TF_AI_Fair_Fog(void)
{
    return AIFairFog;
}

bool TF_AI_Staged_Waves(void)
{
    return AIStagedWaves;
}

bool TF_AI_Naval(void)
{
    return AINaval;
}

bool TF_AI_Early_Radar(void)
{
    return AIEarlyRadar;
}

bool TF_Units_AStar(void)
{
    return UnitsAStar;
}

bool TF_Units_Give_Way(void)
{
    return UnitsGiveWay;
}

bool TF_Units_Harvesters(void)
{
    return UnitsHarvesters;
}

bool TF_Units_See_Through(void)
{
    return UnitsSeeThrough;
}

bool TF_Environment_Spills(void)
{
    return EnvironmentSpills;
}

bool TF_Environment_Takeover(void)
{
    return EnvironmentTakeover;
}
