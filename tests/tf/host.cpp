#include "host.h"
#include "clock.h"
#include "dllinterface.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

typedef void(__cdecl* Event_Callback)(const EventCallbackStruct& event);

extern "C" {
void __cdecl CNC_Init(const char* command_line, Event_Callback event_callback);
void __cdecl CNC_Config(const CNCRulesDataStruct& rules);
void __cdecl CNC_Add_Mod_Path(const char* mod_path);
bool __cdecl CNC_Set_Multiplayer_Data(int scenario_index,
                                      CNCMultiplayerOptionsStruct& game_options,
                                      int num_players,
                                      CNCPlayerInfoStruct* player_list,
                                      int max_players);
bool __cdecl CNC_Start_Instance_Variation(int scenario_index,
                                          int scenario_variation,
                                          int scenario_direction,
                                          int build_level,
                                          const char* faction,
                                          const char* game_type,
                                          const char* content_directory,
                                          int sabotaged_structure,
                                          const char* override_map_name);
void __cdecl CNC_Set_Difficulty(int difficulty);
bool __cdecl CNC_Advance_Instance(uint64_t player_id);
bool __cdecl CNC_Get_Game_State(GameStateRequestEnum state_type,
                                uint64_t player_id,
                                unsigned char* buffer_in,
                                unsigned int buffer_size);
}

namespace
{

    const int FRAME_MS = 66;
    const int EXPORT_GAP = 15;            // frames between reads of the launcher's state
    const unsigned EXPORT_SIZE = 4 << 20; // the launcher's own buffer
    const unsigned HANG_MS = 60000;       // a frame this long is a hang
    const uint64_t FIRST_PLAYER_ID = 1000;
    const int TOP_BUILD_LEVEL = 10;

    unsigned ClockSeed = 0;
    unsigned long long Sum = 14695981039346656037ull;
    std::vector<unsigned char> Exported(EXPORT_SIZE);
    volatile LONG Steps = 0;
    HANDLE GameThread = NULL;

    void Fold(const void* data, size_t size)
    {
        const unsigned char* at = (const unsigned char*)data;
        for (size_t i = 0; i < size; i++) {
            Sum = (Sum ^ at[i]) * 1099511628211ull;
        }
    }

    void Fold(long long value)
    {
        Fold(&value, sizeof(value));
    }

    void Fold_Text(const char* text)
    {
        Fold(text != NULL ? text : "", text != NULL ? strlen(text) + 1 : 1);
    }

    /*
**	Folds in what the launcher would play or show; the debug prints alone are left out.
*/
    void __cdecl On_Event(const EventCallbackStruct& event)
    {
        if (event.EventType == CALLBACK_EVENT_DEBUG_PRINT) {
            return;
        }
        Fold(event.EventType);
        Fold(event.GlyphXPlayerID);
        if (event.EventType == CALLBACK_EVENT_SOUND_EFFECT) {
            Fold_Text(event.SoundEffect.SoundEffectName);
            Fold(event.SoundEffect.PixelX);
            Fold(event.SoundEffect.PixelY);
        } else if (event.EventType == CALLBACK_EVENT_SPEECH) {
            Fold_Text(event.Speech.SpeechName);
        } else if (event.EventType == CALLBACK_EVENT_MESSAGE) {
            Fold_Text(event.Message.Message);
        }
    }

    template <class T> void Fold_Heap(T& heap)
    {
        Fold(heap.Count());
        for (int i = 0; i < heap.Count(); i++) {
            ObjectClass* object = (ObjectClass*)heap.Raw_Ptr(i);
            if (object == NULL || !object->IsActive) {
                continue;
            }
            Fold(object->Coord);
            Fold(object->Strength);
            if (object->Is_Techno()) {
                TechnoClass* techno = (TechnoClass*)object;
                Fold(techno->Mission);
                Fold(techno->TarCom);
                Fold(techno->PrimaryFacing.Current());
                Fold(techno->House->Class->House);
                Fold(techno->Cloak);
            }
        }
    }

    void Fold_World(void)
    {
        Fold(Frame);
        Fold(Scen.RandomNumber.Seed);
        Fold_Heap(Infantry);
        Fold_Heap(Units);
        Fold_Heap(Vessels);
        Fold_Heap(Aircraft);
        Fold_Heap(Buildings);
        Fold_Heap(Bullets);
        for (int i = 0; i < Houses.Count(); i++) {
            HouseClass* house = Houses.Ptr(i);
            Fold(house->Available_Money());
            Fold(house->Power);
            Fold(house->Drain);
            Fold(house->IsDefeated);
        }
    }

    /*
**	Reads one of the launcher's states and folds it in, but for the addresses it holds.
*/
    void Fold_State(GameStateRequestEnum state, size_t size)
    {
        memset(&Exported[0], 0, size);
        if (!CNC_Get_Game_State(state, FIRST_PLAYER_ID, &Exported[0], EXPORT_SIZE)) {
            return;
        }
        if (state == GAME_STATE_LAYERS) {
            CNCObjectListStruct* list = (CNCObjectListStruct*)&Exported[0];
            for (int i = 0; i < list->Count; i++) {
                Fold_Text(list->Objects[i].OverrideDisplayName);
                list->Objects[i].CNCInternalObjectPointer = NULL;
                list->Objects[i].OverrideDisplayName = NULL;
            }
            size = sizeof(int) + list->Count * sizeof(CNCObjectStruct);
        }
        Fold(&Exported[0], size);
    }

    /*
**	Prints an address of this program as addr2line takes it, and every likely caller on the stack after it.
*/
    void Say_Where(const CONTEXT* context)
    {
        unsigned char* base = (unsigned char*)GetModuleHandleA(NULL);
        IMAGE_NT_HEADERS* image = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
        DWORD_PTR first = (DWORD_PTR)base + image->OptionalHeader.BaseOfCode;
        DWORD_PTR last = first + image->OptionalHeader.SizeOfCode;
        // The loaded header's own ImageBase is where Windows put the program, not where the file says.
        TF_Host_Say("at %08lx base %08lx", context->Eip, (DWORD)(DWORD_PTR)base);
        const DWORD_PTR* stack = (const DWORD_PTR*)context->Esp;
        for (int i = 0, found = 0; i < 2048 && found < 24 && !IsBadReadPtr(stack + i, 4); i++) {
            if (stack[i] > first && stack[i] < last) {
                TF_Host_Say(" %08lx", (DWORD)stack[i]);
                found++;
            }
        }
        TF_Host_Say("\n");
    }

    LONG WINAPI On_Crash(EXCEPTION_POINTERS* info)
    {
        TF_Host_Say("CRASH %08lx in frame %ld ", info->ExceptionRecord->ExceptionCode, (long)Frame);
        Say_Where(info->ContextRecord);
        TF_Host_Exit(3);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    DWORD WINAPI Watch_For_Hang(void*)
    {
        for (LONG seen = -1; seen != Steps;) {
            seen = Steps;
            Sleep(HANG_MS);
        }
        CONTEXT context;
        context.ContextFlags = CONTEXT_FULL;
        SuspendThread(GameThread);
        GetThreadContext(GameThread, &context);
        TF_Host_Say("HANG in frame %ld ", (long)Frame);
        Say_Where(&context);
        TF_Host_Exit(4);
        return 0;
    }

    /*
**	Stands in for the TS-HD-Assets add-on, whose marker alone lets the Tiberian Sun sides play.
*/
    void Add_TS_Pack(void)
    {
        char folder[MAX_PATH], marker[MAX_PATH];
        GetTempPathA(sizeof(folder) - 32, folder);
        snprintf(folder + strlen(folder), 32, "tf_match_%lu", GetCurrentProcessId());
        CreateDirectoryA(folder, NULL);
        snprintf(marker, sizeof(marker), "%s\\TSHDPACK.INI", folder);
        FILE* file = fopen(marker, "w");
        if (file != NULL) {
            fputs("Version=99.0\n", file);
            fclose(file);
        }
        CNC_Add_Mod_Path(folder);
    }

} // namespace

void TF_Host_Say(const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
    fflush(stdout);
}

void TF_Host_Exit(int code)
{
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), code);
}

bool TF_Host_Start(const TfHostGame& game)
{
    const char* install = getenv("TF_TEST_INSTALL");
    if (install == NULL) {
        TF_Host_Say("TF_TEST_INSTALL isn't set\n");
        return false;
    }
    DuplicateHandle(
        GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &GameThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    SetUnhandledExceptionFilter(On_Crash);
    CreateThread(NULL, 0, Watch_For_Hang, NULL, 0, NULL);
    ClockSeed = game.Seed;
    TF_Clock_Set(ClockSeed);

    std::string content = std::string(install) + "\\AFTERMATH";
    CNC_Add_Mod_Path(TF_TEST_MOD "\\CCDATA\\");
    Add_TS_Pack();
    CNC_Add_Mod_Path((std::string(install) + "\\COMMUNITY\\").c_str());
    CNC_Init(("-CD\"" + content + "\"").c_str(), On_Event);

    CNCRulesDataStruct rules;
    memset(&rules, 0, sizeof(rules));
    for (CNCDifficultyDataStruct& level : rules.Difficulties) {
        level.FirepowerBias = level.GroundspeedBias = level.AirspeedBias = level.ArmorBias = 1.0f;
        level.ROFBias = level.CostBias = level.BuildSpeedBias = 1.0f;
        level.IsWallDestroyer = level.IsContentScan = true;
    }
    CNC_Config(rules);

    CNCMultiplayerOptionsStruct options;
    memset(&options, 0, sizeof(options));
    options.MPlayerCount = (int)game.Players.size();
    options.MPlayerBases = 1;
    options.MPlayerCredits = game.Credits;
    options.MPlayerTiberium = 1;
    options.MPlayerGoodies = 1;
    options.IsMCVDeploy = true;
    options.EnableSuperweapons = true;
    options.MPlayerAftermathUnits = true;
    options.ModernBalance = true;

    std::vector<CNCPlayerInfoStruct> players(game.Players.size());
    memset(&players[0], 0, players.size() * sizeof(players[0]));
    for (size_t i = 0; i < players.size(); i++) {
        snprintf(
            players[i].Name, sizeof(players[i].Name), "%s%d", game.Players[i].IsAI ? "AIPLAYER" : "Player", (int)i + 1);
        players[i].House = (unsigned char)game.Players[i].Country;
        players[i].ColorIndex = (int)i;
        players[i].GlyphxPlayerID = FIRST_PLAYER_ID + i;
        players[i].Team = game.Players[i].Team;
        players[i].StartLocationIndex = (int)i;
        players[i].IsAI = game.Players[i].IsAI;
    }
    if (!CNC_Set_Multiplayer_Data(1, options, (int)players.size(), &players[0], MAX_PLAYERS)
        || !CNC_Start_Instance_Variation(
            1, -1, 0, TOP_BUILD_LEVEL, "MULTI", "GAME_GLYPHX_MULTIPLAYER", content.c_str(), -1, game.Map.c_str())) {
        TF_Host_Say("the game wouldn't start %s\n", game.Map.c_str());
        return false;
    }
    CNC_Set_Difficulty(DIFF_HARD);
    return true;
}

void TF_Host_Step(void)
{
    TF_Clock_Set(ClockSeed + (unsigned)(Frame + 1) * FRAME_MS);
    CNC_Advance_Instance(0);
    PlayerWins = PlayerLoses = false;
    InterlockedIncrement(&Steps);
    Fold_World();
    if (Steps % EXPORT_GAP == 0) {
        Fold_State(GAME_STATE_LAYERS, EXPORT_SIZE);
        Fold_State(GAME_STATE_SIDEBAR, sizeof(CNCSidebarStruct));
        Fold_State(GAME_STATE_DYNAMIC_MAP, sizeof(CNCDynamicMapStruct));
        Fold_State(GAME_STATE_SHROUD, sizeof(CNCShroudStruct));
        Fold_State(GAME_STATE_OCCUPIER, sizeof(CNCOccupierHeaderStruct));
        Fold_State(GAME_STATE_PLAYER_INFO, sizeof(CNCPlayerInfoStruct));
    }
}

unsigned long long TF_Host_Checksum(void)
{
    return Sum;
}

HouseClass* TF_Host_House(int player)
{
    return HouseClass::As_Pointer(Session.Players[player]->Player.ID);
}
