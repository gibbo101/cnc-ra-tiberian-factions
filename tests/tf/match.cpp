/*
**	Plays a match between computer players and prints its checksum as it goes:
**	tf_match <map> <frames> <seed> <side>... with sides gdi, nod, allies, soviets, tsgdi and tsnod.
*/
#include "host.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>

namespace
{
    const int REPORT_GAP = 500;

    const struct
    {
        const char* Name;
        HousesType Country;
    } SIDES[] = {{"gdi", HOUSE_SPAIN},
                 {"nod", HOUSE_GREECE},
                 {"allies", HOUSE_ENGLAND},
                 {"soviets", HOUSE_USSR},
                 {"tsgdi", HOUSE_GERMANY},
                 {"tsnod", HOUSE_FRANCE}};

    std::string Text(const wchar_t* argument)
    {
        char text[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, argument, -1, text, sizeof(text), NULL, NULL);
        return text;
    }

    // What each side made of the match, so a run in which nothing happened can be told from a good one.
    void Say_Result(const std::vector<std::string>& names)
    {
        for (size_t i = 0; i < names.size(); i++) {
            const HouseClass* house = TF_Host_House((int)i + 1);
            TF_Host_Say("side %s buildings %d units %d infantry %d vessels %d aircraft %d harvested %u score %d %s\n",
                        names[i].c_str(),
                        house->CurBuildings,
                        house->CurUnits,
                        house->CurInfantry,
                        house->CurVessels,
                        house->CurAircraft,
                        (unsigned)house->HarvestedCredits,
                        house->PointTotal,
                        house->IsDefeated ? "defeated" : "alive");
        }
    }
} // namespace

extern "C" int wmain(int argc, wchar_t** argv)
{
    if (argc < 6) {
        TF_Host_Say("tf_match <map> <frames> <seed> <side> <side>...\n");
        return 2;
    }
    TfHostGame game;
    game.Map = Text(argv[1]);
    int frames = _wtoi(argv[2]);
    game.Seed = (unsigned)_wtoi(argv[3]);
    // The game takes its first player for the lobby's host, a person, so one sits there and the sides follow.
    TfHostPlayer host = {HOUSE_ENGLAND, false, 0};
    game.Players.push_back(host);
    std::vector<std::string> names;
    for (int i = 4; i < argc; i++) {
        names.push_back(Text(argv[i]));
        bool known = false;
        for (const auto& side : SIDES) {
            if (names.back() == side.Name) {
                TfHostPlayer player = {side.Country, true, i};
                game.Players.push_back(player);
                known = true;
            }
        }
        if (!known) {
            TF_Host_Say("no side is called %s\n", names.back().c_str());
            return 2;
        }
    }
    if (!TF_Host_Start(game)) {
        TF_Host_Exit(2);
    }
    // The host builds a yard, so there is a sidebar to read and a base to raid.
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass* unit = Units.Ptr(i);
        if (unit->House == TF_Host_House(0) && unit->Class->Is_MCV()) {
            unit->Assign_Mission(MISSION_UNLOAD);
        }
    }
    for (int i = 1; i <= frames; i++) {
        TF_Host_Step();
        if (i % REPORT_GAP == 0 || i == frames) {
            TF_Host_Say("frame %d %016llx\n", i, TF_Host_Checksum());
        }
    }
    Say_Result(names);
    TF_Host_Exit(0);
    return 0;
}
