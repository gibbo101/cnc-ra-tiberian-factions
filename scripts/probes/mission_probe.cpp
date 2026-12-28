// Runs a mission in the mod's RedAlert.dll with no launcher and prints its objects (scripts/probes/mission_probe.sh).
// usage: mission_probe <install> <mod dir> <map.INI> <coop|USSR|GREECE> <seconds> <TYPE,TYPE|*> [order ..]
// An order is <second>:<player 1 or 2>:<kind>:<object id>:<cell>[:force], the cell counted from the map's own corner,
// kind an object type number from dllinterface.h. Kind 0 fires the special weapon <object id> (defines.h) at the cell.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "dllinterface.h"

namespace
{
const int TICKS = 15;
const int CELL_PIXELS = 24;
const unsigned HOST_VERSION = CNC_DLL_API_VERSION;
int Tick = 0;

typedef unsigned(__cdecl* VersionFn)(unsigned);
typedef void(__cdecl* EventFn)(const EventCallbackStruct&);
typedef void(__cdecl* InitFn)(const char*, EventFn);
typedef void(__cdecl* ConfigFn)(const CNCRulesDataStruct&);
typedef void(__cdecl* PathFn)(const char*);
typedef bool(__cdecl* PlayersFn)(int, CNCMultiplayerOptionsStruct&, int, CNCPlayerInfoStruct*, int);
typedef bool(__cdecl* StartFn)(int, int, int, int, const char*, const char*, const char*, int, const char*);
typedef bool(__cdecl* AdvanceFn)(unsigned __int64);
typedef bool(__cdecl* StateFn)(GameStateRequestEnum, unsigned __int64, unsigned char*, unsigned);
typedef void(__cdecl* DifficultyFn)(int);
typedef bool(__cdecl* SelectFn)(unsigned __int64, int, int);
typedef bool(__cdecl* ClearFn)(unsigned __int64);
typedef void(__cdecl* SpecialFn)(SuperWeaponRequestEnum, unsigned __int64, int, int, int, int);
typedef void(__cdecl* InputFn)(InputRequestEnum, unsigned char, unsigned __int64, int, int, int, int);

static const int RTTI_SPECIAL_TYPE = 19; // RTTI_SPECIAL in defines.h, which this can't include

struct Order
{
    int Second, Player, Kind, Id, Cell;
    bool Force;
};

void __cdecl On_Event(const EventCallbackStruct& e)
{
    if (e.EventType == CALLBACK_EVENT_MESSAGE) {
        printf("  %5.1fs message to %d: %s\n", Tick / 15.0, (int)e.GlyphXPlayerID, e.Message.Message);
    } else if (e.EventType == CALLBACK_EVENT_SPEECH) {
        printf("  %5.1fs speech to %d: %s\n", Tick / 15.0, (int)e.GlyphXPlayerID, e.Speech.SpeechName);
    } else if (e.EventType == CALLBACK_EVENT_GAME_OVER) {
        printf("  %5.1fs game over, player %d wins=%d\n", Tick / 15.0, (int)e.GlyphXPlayerID, e.GameOver.PlayerWins);
    }
}

template <class T> T Entry(HMODULE dll, const char* name)
{
    T fn = (T)GetProcAddress(dll, name);
    if (fn == NULL) {
        printf("no %s\n", name);
        exit(2);
    }
    return fn;
}

// Prints when each cell listed in TF_PROBE_CELLS first comes into a player's sight.
void Show_Sight(StateFn state, const unsigned __int64* ids, unsigned char* buffer, unsigned size)
{
    static std::map<int, bool> sighted[2];
    const char* list = getenv("TF_PROBE_CELLS");
    for (int i = 0; list != NULL && i < 2; i++) {
        if (!state(GAME_STATE_STATIC_MAP, ids[i], buffer, size)) {
            continue;
        }
        const CNCMapDataStruct* map = (const CNCMapDataStruct*)buffer;
        int left = map->MapCellX, top = map->MapCellY, width = map->MapCellWidth;
        state(GAME_STATE_SHROUD, ids[i], buffer, size);
        for (const char* at = list; at != NULL; at = strchr(at, ',') ? strchr(at, ',') + 1 : NULL) {
            int cell = atoi(at);
            int entry = (cell / 128 - top) * width + cell % 128 - left;
            if (!sighted[i][cell] && ((const CNCShroudStruct*)buffer)->Entries[entry].IsMapped) {
                sighted[i][cell] = true;
                printf("  %5.1fs player %d sees cell %d\n", Tick / 15.0, i + 1, cell);
            }
        }
    }
}

// Prints each player's camera cell once, and the second its ground is first in sight.
void Show_Cameras(StateFn state, const unsigned __int64* ids, unsigned char* buffer, unsigned size)
{
    static int home[2] = {-1, -1};
    static bool sighted[2] = {false, false};
    for (int i = 0; i < 2; i++) {
        if (home[i] < 0 && state(GAME_STATE_PLAYER_INFO, ids[i], buffer, size)) {
            const CNCPlayerInfoStruct* info = (const CNCPlayerInfoStruct*)buffer;
            home[i] = info->HomeCellY * 256 + info->HomeCellX;
            printf("  %5.1fs player %d camera at %d,%d\n", Tick / 15.0, i + 1, info->HomeCellX, info->HomeCellY);
        }
        if (!state(GAME_STATE_STATIC_MAP, ids[i], buffer, size)) {
            continue;
        }
        CNCMapDataStruct map = *(const CNCMapDataStruct*)buffer;
        int x = home[i] % 256 - map.MapCellX, y = home[i] / 256 - map.MapCellY;
        if (!sighted[i] && x >= 0 && y >= 0 && x < map.MapCellWidth && y < map.MapCellHeight
            && state(GAME_STATE_SHROUD, ids[i], buffer, size)
            && ((const CNCShroudStruct*)buffer)->Entries[y * map.MapCellWidth + x].IsMapped) {
            sighted[i] = true;
            printf("  %5.1fs player %d sees the camera's ground\n", Tick / 15.0, i + 1);
        }
    }
}
} // namespace

// Prints what each player's sidebar offers, whenever that changes.
static void Show_Sidebars(StateFn state, const unsigned __int64* ids, int players, unsigned char* buffer, unsigned size)
{
    static std::string last[2] = {"?", "?"};
    for (int i = 0; i < players; i++) {
        if (!state(GAME_STATE_SIDEBAR, ids[i], buffer, size)) {
            printf("  %5.1fs player %d has no sidebar\n", Tick / 15.0, i + 1);
            continue;
        }
        const CNCSidebarStruct* bar = (const CNCSidebarStruct*)buffer;
        std::string offers;
        for (int e = 0; e < bar->EntryCount[0] + bar->EntryCount[1]; e++) {
            offers += std::string(" ") + bar->Entries[e].AssetName;
        }
        if (offers != last[i]) {
            printf("  %5.1fs player %d sidebar:%s\n", Tick / 15.0, i + 1, offers.empty() ? " nothing" : offers.c_str());
            last[i] = offers;
        }
    }
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 7) {
        printf("usage: see the top of mission_probe.cpp\n");
        return 2;
    }
    std::string install = argv[1], mod = argv[2], map = argv[3], side = argv[4];
    int seconds = atoi(argv[5]);
    std::string watch = std::string(",") + argv[6] + ",";
    HMODULE dll = LoadLibraryA((mod + "\\Data\\RedAlert.dll").c_str());
    if (dll == NULL) {
        printf("can't load the DLL: %lu\n", GetLastError());
        return 2;
    }
    char const* disc = getenv("TF_PROBE_DISC");
    std::string data = install + "\\DATA\\CNCDATA\\RED_ALERT\\", content = data + (disc ? disc : "Aftermath");
    Entry<VersionFn>(dll, "CNC_Version")(HOST_VERSION);
    PathFn path = Entry<PathFn>(dll, "CNC_Add_Mod_Path");
    path((mod + "\\CCDATA").c_str());
    path((data + "COMMUNITY\\").c_str());
    Entry<InitFn>(dll, "CNC_Init")(("-CD\"" + content + "\"").c_str(), &On_Event);
    static CNCRulesDataStruct rules;
    for (size_t i = 0; i < 3; i++) {
        CNCDifficultyDataStruct& d = rules.Difficulties[i];
        d.FirepowerBias = d.GroundspeedBias = d.AirspeedBias = d.ArmorBias = d.ROFBias = d.CostBias = d.BuildSpeedBias = 1;
    }
    Entry<ConfigFn>(dll, "CNC_Config")(rules);
    bool coop = side == "coop";
    unsigned __int64 ids[2] = {1001, 1002};
    if (coop) {
        static CNCMultiplayerOptionsStruct options;
        options.MPlayerCount = 2;
        options.MPlayerBases = 1;
        options.MPlayerCredits = 5000;
        options.MPlayerTiberium = 1;
        options.MPlayerGhosts = 0;
        options.EnableSuperweapons = true;
        options.DestroyStructures = getenv("TF_PROBE_STRUCTURES") != NULL;
        options.MPlayerAftermathUnits = true;
        static CNCPlayerInfoStruct players[8];
        for (int i = 0; i < 2; i++) {
            snprintf(players[i].Name, sizeof(players[i].Name), "Player%d", i + 1);
            players[i].House = 2;
            players[i].ColorIndex = i + 1;
            players[i].GlyphxPlayerID = ids[i];
            players[i].Team = 0;
            players[i].StartLocationIndex = i;
        }
        if (!Entry<PlayersFn>(dll, "CNC_Set_Multiplayer_Data")(1, options, 2, players, 8)) {
            printf("players refused\n");
            return 1;
        }
    }
    if (!Entry<StartFn>(dll, "CNC_Start_Instance_Variation")(1, -1, 0, coop ? 10 : 3, coop ? "MULTI" : side.c_str(),
            coop ? "GAME_GLYPHX_MULTIPLAYER" : "GAME_NORMAL", content.c_str(), -1, map.c_str())) {
        printf("%s didn't start\n", map.c_str());
        return 1;
    }
    Entry<DifficultyFn>(dll, "CNC_Set_Difficulty")(1);
    AdvanceFn advance = Entry<AdvanceFn>(dll, "CNC_Advance_Instance");
    StateFn state = Entry<StateFn>(dll, "CNC_Get_Game_State");
    SelectFn select = Entry<SelectFn>(dll, "CNC_Select_Object");
    ClearFn clear = Entry<ClearFn>(dll, "CNC_Clear_Object_Selection");
    InputFn input = Entry<InputFn>(dll, "CNC_Handle_Input");
    SpecialFn special = Entry<SpecialFn>(dll, "CNC_Handle_SuperWeapon_Request");
    std::vector<Order> orders;
    for (int i = 7; i < argc; i++) {
        Order o = {};
        if (sscanf(argv[i], "%d:%d:%d:%d:%d", &o.Second, &o.Player, &o.Kind, &o.Id, &o.Cell) == 5) {
            o.Force = strstr(argv[i], ":force") != NULL;
            orders.push_back(o);
        }
    }
    std::vector<unsigned char> buffer(16 << 20);
    std::map<std::string, int> seen;
    for (; Tick < seconds * TICKS; Tick++) {
        if (coop && Tick % TICKS == 0) {
            Show_Cameras(state, ids, &buffer[0], (unsigned)buffer.size());
            Show_Sight(state, ids, &buffer[0], (unsigned)buffer.size());
        }
        static const bool sidebar = getenv("TF_PROBE_SIDEBAR") != NULL;
        static const unsigned __int64 solo[1] = {0};
        if (sidebar && Tick % TICKS == 0) {
            Show_Sidebars(state, coop ? ids : solo, coop ? 2 : 1, &buffer[0], (unsigned)buffer.size());
        }
        static const bool moves = getenv("TF_PROBE_MOVES") != NULL;
        static const bool pixels = getenv("TF_PROBE_PIXELS") != NULL;
        std::map<std::string, int> now;
        if (state(GAME_STATE_LAYERS, coop ? ids[0] : 0, &buffer[0], (unsigned)buffer.size())) {
            const CNCObjectListStruct* list = (const CNCObjectListStruct*)&buffer[0];
            for (int i = 0; i < list->Count; i++) {
                const CNCObjectStruct& o = list->Objects[i];
                std::string type = std::string(",") + o.TypeName + ",";
                if (o.SubObject || (watch != ",*," && watch.find(type) == std::string::npos)) {
                    continue;
                }
                char key[96];
                snprintf(key, sizeof(key), "%s#%d owner %d", o.TypeName, o.ID, o.Owner);
                now[key] = o.Strength;
                if (pixels && Tick % 3 == 0) {
                    printf("  %5.1fs px %s %d,%d sort %d on %d\n", Tick / 15.0, key, o.PositionX, o.PositionY,
                        o.SortOrder, o.BaseObjectID);
                }
                if (seen.find(key) == seen.end()) {
                    printf("  %5.1fs + %s at %d,%d strength %d/%d remap %d\n", Tick / 15.0, key, o.CellX, o.CellY,
                        o.Strength, o.MaxStrength, o.RemapColor);
                } else if (seen[key] != o.Strength || (moves && Tick % TICKS == 0)) {
                    printf("  %5.1fs   %s at %d,%d strength %d\n", Tick / 15.0, key, o.CellX, o.CellY, o.Strength);
                }
            }
        }
        for (std::map<std::string, int>::iterator it = seen.begin(); it != seen.end(); ++it) {
            if (now.find(it->first) == now.end()) {
                printf("  %5.1fs - %s gone\n", Tick / 15.0, it->first.c_str());
            }
        }
        seen = now;
        for (size_t i = 0; i < orders.size(); i++) {
            const Order& o = orders[i];
            if (Tick != o.Second * TICKS) {
                continue;
            }
            unsigned __int64 id = coop ? ids[o.Player - 1] : 0;
            int x = (o.Cell % 128) * CELL_PIXELS + CELL_PIXELS / 2, y = (o.Cell / 128) * CELL_PIXELS + CELL_PIXELS / 2;
            if (o.Kind == 0) {
                special(SUPERWEAPON_REQUEST_PLACE_SUPER_WEAPON, id, RTTI_SPECIAL_TYPE, o.Id, x, y);
                printf("  %5.1fs player %d fires special %d at %d\n", Tick / 15.0, o.Player, o.Id, o.Cell);
                continue;
            }
            clear(id);
            bool took = select(id, o.Kind, o.Id);
            unsigned char keys = o.Force ? INPUT_SPECIAL_KEY_CTRL : 0;
            input(INPUT_REQUEST_SPECIAL_KEYS, keys, id, 0, 0, 0, 0);
            input(INPUT_REQUEST_COMMAND_AT_POSITION, keys, id, x, y, 0, 0);
            input(INPUT_REQUEST_SPECIAL_KEYS, 0, id, 0, 0, 0, 0);
            printf("  %5.1fs player %d orders %d/%d to %d%s: %s\n", Tick / 15.0, o.Player, o.Kind, o.Id, o.Cell,
                o.Force ? " (force)" : "", took ? "selected" : "NOT selectable");
        }
        if (!advance(0)) {
            printf("  %5.1fs the mission ended\n", Tick / 15.0);
            break;
        }
    }
    printf("done at %.1fs\n", Tick / 15.0);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
}
