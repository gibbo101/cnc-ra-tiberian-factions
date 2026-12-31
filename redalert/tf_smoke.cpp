/*
**	Smoke over the chimneys of power plants and refineries.
*/
#include "function.h"
#include "tf_environment.h"
#include "tf_smoke.h"

namespace
{
    enum PlumeType
    {
        PLUME_SMALL,
        PLUME_BIG,
        PLUME_STEAM,
        PLUME_COUNT
    };

    const int PLUME_FRAMES = 48;

    // Sizes in HD pixels, as scripts/smoke_art.py draws them. X and Y lead from the chimney's mouth to the middle.
    struct PlumeInfo
    {
        char const* Art;
        char const* GreenArt;
        int X;
        int Y;
    };
    const PlumeInfo PLUMES[PLUME_COUNT] = {
        {"TFSMOKES", "TFSMOKESG", 23, -85},
        {"TFSMOKEB", "TFSMOKEBG", 33, -111},
        {"TFSTEAM", "TFSTEAM", 29, -78},
    };

    const int GONE = 999;

    // Where each chimney's mouth is from the middle of the building's art, in HD pixels: healthy, then damaged.
    struct ChimneyInfo
    {
        StructType Building;
        PlumeType Plume;
        int X;
        int Y;
        int HurtX;
        int HurtY;
    };
    const ChimneyInfo CHIMNEYS[] = {
        {STRUCT_POWER, PLUME_SMALL, 12, -120, 10, -104},
        {STRUCT_POWER, PLUME_SMALL, -42, -41, GONE, GONE},
        {STRUCT_ADVANCED_POWER, PLUME_SMALL, -72, -164, -71, -145},
        {STRUCT_ADVANCED_POWER, PLUME_SMALL, 118, -117, GONE, GONE},
        {STRUCT_ADVANCED_POWER, PLUME_SMALL, -107, -79, GONE, GONE},
        {STRUCT_ADVANCED_POWER, PLUME_SMALL, 82, -36, GONE, GONE},
        {STRUCT_REFINERY, PLUME_BIG, 49, -182, 51, -180},
        {STRUCT_REFINERY, PLUME_BIG, -23, -152, -24, -150},
        {STRUCT_TDNUKE, PLUME_STEAM, -66, -88, -66, -88},
        {STRUCT_TDNUK2, PLUME_STEAM, -67, -85, -67, -85},
        {STRUCT_TDNUK2, PLUME_STEAM, 55, 12, GONE, GONE},
        {STRUCT_TDPROC, PLUME_SMALL, -156, -184, -172, -179},
        {STRUCT_TSPOWR, PLUME_BIG, -64, -120, -65, -118},
        {STRUCT_TSPROC, PLUME_SMALL, -160, -179, -160, -178},
        {STRUCT_TSPROC, PLUME_SMALL, -55, -133, -55, -132},
    };

    bool Is_Refinery(BuildingClass const& building)
    {
        return building == STRUCT_REFINERY || building == STRUCT_TDPROC || building == STRUCT_TSPROC;
    }

    int To_Classic(int pixels)
    {
        return pixels * CELL_PIXEL_W / 128;
    }

    void const* Stub(PlumeType plume)
    {
        static void const* stubs[PLUME_COUNT];
        if (stubs[plume] == NULL) {
            char name[16];
            snprintf(name, sizeof(name), "%s.SHP", PLUMES[plume].Art);
            stubs[plume] = MFCD::Retrieve(name);
        }
        return stubs[plume];
    }
} // namespace

int TF_Smoke(BuildingClass const& building, TFSmokeStruct (&smoke)[TF_MOST_CHIMNEYS])
{
    if (building.Strength <= 0 || building.BState == BSTATE_CONSTRUCTION || building.Mission == MISSION_DECONSTRUCTION
        || building.IsPoweredDown) {
        return 0;
    }
    bool const refinery = Is_Refinery(building);
    if (refinery && building.House->Power_Fraction() < 1) {
        return 0;
    }
    bool const green = refinery && TF_Main_Resource(building.House->TFStored) != TF_RESOURCE_NONE
                       && TF_Fill_Shown(building) == TF_FILL_GREEN;
    bool const hurt = building.Health_Ratio() <= Rule.ConditionYellow;
    int count = 0;
    for (ChimneyInfo const& chimney : CHIMNEYS) {
        if (count == TF_MOST_CHIMNEYS) {
            break;
        }
        if (chimney.Building != building.Class->Type || (hurt && chimney.HurtX == GONE)) {
            continue;
        }
        PlumeInfo const& plume = PLUMES[chimney.Plume];
        TFSmokeStruct& out = smoke[count];
        out.Art = green ? plume.GreenArt : plume.Art;
        out.Stub = Stub(chimney.Plume);
        out.X = To_Classic((hurt ? chimney.HurtX : chimney.X) + plume.X);
        out.Y = To_Classic((hurt ? chimney.HurtY : chimney.Y) + plume.Y);
        out.Frame = (Frame / 2 + building.ID * 11 + count * 19) % PLUME_FRAMES;
        count++;
    }
    return count;
}

bool TF_Is_Smoke(char const* art)
{
    for (PlumeInfo const& plume : PLUMES) {
        if (strcmp(art, plume.Art) == 0 || strcmp(art, plume.GreenArt) == 0) {
            return true;
        }
    }
    return false;
}
