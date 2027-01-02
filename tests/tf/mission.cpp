/*
**	Plays a mission with a computer house's harvest boosted, and checks what every load pays, before and after the game
**	is saved and loaded: tf_mission <map> <frames> <house> [solo] [plain].
*/
#include "host.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

extern "C" void __cdecl CNC_Add_Mod_Path(const char* mod_path);

namespace
{
    const int BOOSTED_BAIL = 708;
    const char* const MAP_COPY = "TFTEST01.INI";

    int Failures = 0;

    void Expect(bool passed, const char* what)
    {
        if (!passed) {
            TF_Host_Say("FAIL  %s\n", what);
            Failures++;
        }
    }

    std::string Text(const wchar_t* argument)
    {
        char text[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, argument, -1, text, sizeof(text), NULL, NULL);
        return text;
    }

    // Puts a line first in a section of the map's file.
    bool Add_Line(std::string& map, const std::string& section, const std::string& line)
    {
        size_t at = map.find("[" + section + "]");
        size_t end = at == std::string::npos ? at : map.find('\n', at);
        if (end == std::string::npos) {
            return false;
        }
        map.insert(end + 1, line + "\r\n");
        return true;
    }

    std::string Read(const std::string& path)
    {
        std::ifstream from(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(from)), std::istreambuf_iterator<char>());
    }

    // A map by its full path, or by its name in tests/tf/maps or the mod.
    std::string Find_Map(const std::string& name)
    {
        for (const char* folder : {"", TF_TEST_MAPS "\\", TF_TEST_MOD "\\CCDATA\\"}) {
            std::string map = Read(folder + name);
            if (!map.empty()) {
                return map;
            }
        }
        return "";
    }

    // Does the map's file itself put the key in the house's section?
    bool Has_Key(const std::string& map, const char* house)
    {
        size_t at = map.find(std::string("\n[") + house + "]");
        return at != std::string::npos && map.find("\nHarvestBoost=yes", at) < map.find("\n[", at + 1);
    }

    // Only the houses whose sections have the key are boosted. A seat nobody took has no house.
    void Check_Flags(const std::string& map)
    {
        for (int i = HOUSE_FIRST; i < HOUSE_COUNT; i++) {
            const HouseClass* house = HouseClass::As_Pointer((HousesType)i);
            Expect((house != NULL && house->IsHarvestBoosted)
                       == Has_Key(map, HouseTypeClass::As_Reference((HousesType)i).IniName),
                   "the key reaches its house alone");
        }
    }

    // Plays on and tells what the house harvested, each frame's pay checked against the rate.
    unsigned Play(int frames, HousesType type, bool boosted)
    {
        unsigned first = HouseClass::As_Pointer(type)->HarvestedCredits;
        unsigned had = first;
        for (int i = 0; i < frames; i++) {
            TF_Host_Step();
            const HouseClass* house = HouseClass::As_Pointer(type);
            unsigned paid = (unsigned)house->HarvestedCredits - had;
            had = house->HarvestedCredits;
            if (boosted) {
                Expect(paid % BOOSTED_BAIL == 0, "a boosted house earns 708 a bail, and nothing but bails");
            } else {
                Expect(paid < (unsigned)BOOSTED_BAIL, "a plain bail pays its own worth");
            }
            Expect(house->Tiberium <= house->Capacity, "the store holds no more than its capacity");
        }
        return had - first;
    }
} // namespace

extern "C" int wmain(int argc, wchar_t** argv)
{
    if (argc < 4) {
        TF_Host_Say("tf_mission <map> <frames> <house> [solo] [plain]\n");
        return 2;
    }
    std::string name = Text(argv[1]), house = Text(argv[3]);
    int frames = _wtoi(argv[2]);
    TfHostGame game;
    game.Map = MAP_COPY;
    bool add = true; // plain keeps to the map's own keys
    for (int i = 4; i < argc; i++) {
        game.Campaign = game.Campaign || Text(argv[i]) == "solo";
        add = add && Text(argv[i]) != "plain";
    }

    std::string map = Find_Map(name);
    if ((add && !Add_Line(map, house, "HarvestBoost=yes"))
        || (game.Campaign && !Add_Line(map, "Basic", "Player=Multi1"))) {
        TF_Host_Say("%s has no house %s to boost\n", name.c_str(), house.c_str());
        return 2;
    }
    char folder[MAX_PATH];
    GetTempPathA(sizeof(folder) - 32, folder);
    snprintf(folder + strlen(folder), 32, "tf_mission_%lu\\", GetCurrentProcessId());
    CreateDirectoryA(folder, NULL);
    std::ofstream(std::string(folder) + MAP_COPY, std::ios::binary) << map;
    CNC_Add_Mod_Path(folder);

    for (int i = 0; i < 2 && !game.Campaign; i++) {
        TfHostPlayer player = {HOUSE_SPAIN, false, 0};
        game.Players.push_back(player);
    }
    if (!TF_Host_Start(game)) {
        TF_Host_Exit(2);
    }
    HousesType type = HouseTypeClass::From_Name(house.c_str());
    bool boosted = Has_Key(map, house.c_str());
    Check_Flags(map);
    unsigned before = Play(frames / 2, type, boosted);
    Expect(TF_Host_Reload(game, (std::string(folder) + "save").c_str()), "the game is saved and loaded");
    Check_Flags(map);
    unsigned after = Play(frames - frames / 2, type, boosted);
    Expect(before > 0 && after > 0, "the house harvests before and after the load");
    TF_Host_Say("mission %s %s harvested %u, %u after a load, %s\n",
                house.c_str(),
                boosted ? "boosted" : "plain",
                before,
                after,
                Failures == 0 ? "ok" : "failed");
    DeleteFileA((std::string(folder) + MAP_COPY).c_str());
    DeleteFileA((std::string(folder) + "save").c_str());
    RemoveDirectoryA(folder);
    TF_Host_Exit(Failures == 0 ? 0 : 1);
    return 0;
}
