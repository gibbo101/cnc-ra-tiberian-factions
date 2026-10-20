#include "function.h"
#include "tf_megamap.h"
#include "tf_grid.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// InstanceServerG 1.153.745903: `lea edi,[ebp-0x90294]`, the StaticCells base of the static-map copy loop.
const SIZE_T SERVER_CELLS_LEA = 0x59235A;
const unsigned char SERVER_CELLS_STOCK[6] = {0x8D, 0xBD, 0x6C, 0xFD, 0xF6, 0xFF};
// InstanceServerG 1.153.745903: `lea ecx,[edi+0x1ed]`, the ActionWithSelected base handed to the player-info copy.
const SIZE_T SERVER_ACTIONS_LEA = 0x5982A4;
const unsigned char SERVER_ACTIONS_STOCK[6] = {0x8D, 0x8F, 0xED, 0x01, 0x00, 0x00};

CNCStaticCellStruct Cells[MAP_CELL_TOTAL];
DllActionTypeEnum Actions[MAP_CELL_TOTAL];
bool CellsPatched = false;
bool ActionsPatched = false;

#if TF_DEV_BUILD
void Log(const char* fmt, ...)
{
    static int lines = 0;
    const char* home = getenv("USERPROFILE");
    if (home == NULL || lines >= 2000) {
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_megamap.log", home);
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    lines++;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
#else
void Log(const char*, ...)
{
}
#endif

bool In_Process(const char* exe_name)
{
    char exe[MAX_PATH] = "";
    GetModuleFileNameA(NULL, exe, sizeof(exe));
    const char* name = strrchr(exe, '\\');
    name = (name != NULL) ? name + 1 : exe;
    return _stricmp(name, exe_name) == 0;
}

// Writes 6 bytes of code at address.
bool Write_Code(SIZE_T address, const unsigned char (&bytes)[6])
{
    unsigned char* at = (unsigned char*)address;
    DWORD old_protect = 0;
    if (!VirtualProtect(at, sizeof(bytes), PAGE_EXECUTE_READWRITE, &old_protect)) {
        return false;
    }
    memcpy(at, bytes, sizeof(bytes));
    DWORD tmp = 0;
    VirtualProtect(at, sizeof(bytes), old_protect, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, sizeof(bytes));
    return true;
}

// Rewrites a 6-byte `lea reg,[...]` at the given address to `mov reg,target; nop`, if the bytes are stock or an
// earlier load's patch.
bool Patch_Lea(const char* name, SIZE_T address, const unsigned char (&stock)[6], unsigned char mov_opcode, void* target)
{
    unsigned char* at = (unsigned char*)address;
    unsigned char ours[6] = {mov_opcode, 0, 0, 0, 0, 0x90};
    DWORD value = (DWORD)(SIZE_T)target;
    memcpy(ours + 1, &value, 4);

    if (IsBadReadPtr(at, sizeof(ours))) {
        Log("server: %s site unreadable", name);
        return false;
    }
    if (memcmp(at, ours, sizeof(ours)) == 0) {
        return true;
    }
    bool earlier_load = at[0] == mov_opcode && at[5] == 0x90;
    if (memcmp(at, stock, sizeof(stock)) != 0 && !earlier_load) {
        Log("server: unknown bytes at %08X (%s), left alone", (unsigned)address, name);
        return false;
    }
    if (!Write_Code(address, ours)) {
        Log("server: VirtualProtect failed (%s)", name);
        return false;
    }
    Log("server: patched %s to %08X", name, value);
    return true;
}

} // namespace

void TF_Megamap_Patch_Server(void)
{
    if (!In_Process("InstanceServerG.exe")) {
        return;
    }
    CellsPatched = Patch_Lea("cells", SERVER_CELLS_LEA, SERVER_CELLS_STOCK, 0xBF, Cells);
    ActionsPatched = Patch_Lea("actions", SERVER_ACTIONS_LEA, SERVER_ACTIONS_STOCK, 0xB9, Actions);
}

void TF_Megamap_Unpatch_Server(void)
{
    if (CellsPatched) {
        Write_Code(SERVER_CELLS_LEA, SERVER_CELLS_STOCK);
        CellsPatched = false;
    }
    if (ActionsPatched) {
        Write_Code(SERVER_ACTIONS_LEA, SERVER_ACTIONS_STOCK);
        ActionsPatched = false;
    }
}

CNCStaticCellStruct* TF_Megamap_Static_Cells(CNCMapDataStruct* map_data, int width, int& height)
{
    if (CellsPatched) {
        return Cells;
    }
    if (width > 0 && width * height > MAX_EXPORT_CELLS) {
        Log("static map: %dx%d does not fit an unpatched server, cut to %dx%d", width, height, width, MAX_EXPORT_CELLS / width);
        height = MAX_EXPORT_CELLS / width;
    }
    return map_data->StaticCells;
}

short TF_Megamap_Launcher_Offset(int offset)
{
    int dy = (offset + MAP_CELL_W / 2) >= 0 ? (offset + MAP_CELL_W / 2) / MAP_CELL_W
                                             : -((MAP_CELL_W / 2 - 1 - offset) / MAP_CELL_W);
    int dx = offset - dy * MAP_CELL_W;
    return (short)(dy * 128 + dx);
}

DllActionTypeEnum* TF_Megamap_Actions(CNCPlayerInfoStruct* player_info, int count)
{
    if (ActionsPatched) {
        return Actions;
    }
    return (count <= MAX_EXPORT_CELLS) ? player_info->ActionWithSelected : NULL;
}

#if TF_DEV_BUILD
namespace {

const int TIMER_SLOTS = 19;
const char* const TIMER_NAMES[TIMER_SLOTS] = {"tick",    "static", "dynamic", "layers", "sidebar", "placement",
                                              "shroud",  "occupier", "player", "objects", "map",    "house",
                                              "zones",   "teams",  "astar",   "path",   "hroute", "hunreach",
                                              "hbuild"};
long long TimerTotal[TIMER_SLOTS];
long long TimerWorst[TIMER_SLOTS];
const char* TimerWorstLabel[TIMER_SLOTS];
int TimerCount[TIMER_SLOTS];
long long TimerReported;

long long Now(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

void Report_Timers(long long now)
{
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    if (TimerReported == 0) {
        TimerReported = now;
        return;
    }
    if (now - TimerReported < frequency.QuadPart * 10) {
        return;
    }
    TimerReported = now;
    char line[1024];
    int len = snprintf(line, sizeof(line), "frame %d map %d,%d %dx%d |", (int)Frame, Map.MapCellX, Map.MapCellY,
                       Map.MapCellWidth, Map.MapCellHeight);
    double ms = 1000.0 / (double)frequency.QuadPart;
    int ticks = (TimerCount[0] > 0) ? TimerCount[0] : 1;
    for (int slot = 0; slot < TIMER_SLOTS && len < (int)sizeof(line); slot++) {
        if (TimerCount[slot] > 0) {
            len += snprintf(line + len, sizeof(line) - len, " %s %.2f ms/tick (%d calls, worst %.2f%s%s) |",
                            TIMER_NAMES[slot], TimerTotal[slot] * ms / ticks, TimerCount[slot], TimerWorst[slot] * ms,
                            TimerWorstLabel[slot] ? " " : "", TimerWorstLabel[slot] ? TimerWorstLabel[slot] : "");
        }
        TimerTotal[slot] = TimerWorst[slot] = 0;
        TimerCount[slot] = 0;
        TimerWorstLabel[slot] = NULL;
    }
    Log("%s", line);
}

} // namespace

TF_Megamap_Timer::TF_Megamap_Timer(int slot, const char* label)
    : Slot(slot)
    , Label(label)
    , Start(Now())
{
}

TF_Megamap_Timer::~TF_Megamap_Timer()
{
    if (Slot < 0 || Slot >= TIMER_SLOTS) {
        return;
    }
    long long now = Now();
    long long spent = now - Start;
    TimerTotal[Slot] += spent;
    TimerCount[Slot]++;
    if (spent > TimerWorst[Slot]) {
        TimerWorst[Slot] = spent;
        TimerWorstLabel[Slot] = Label;
    }
    if (Slot == 0) {
        Report_Timers(now);
    }
}
static int Stress = -1;

bool TF_Megamap_Stress_Spares(HouseClass* house)
{
    if (Stress != 1 || house != PlayerPtr) {
        return false;
    }
    static int logged = 0;
    if (logged++ < 5) {
        Log("stress: frame %d spared the human's defeat (units %u, infantry %u, buildings %u, aircraft %u, vessels %u)",
            (int)Frame, house->CurUnits, house->CurInfantry, house->CurBuildings, house->CurAircraft, house->CurVessels);
    }
    return true;
}

void TF_Megamap_Stress_Tick(void)
{
    int& stress = Stress;
    if (stress < 0) {
        const char* home = getenv("USERPROFILE");
        char path[512];
        snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_megamap_stress.flag", home ? home : ".");
        FILE* f = fopen(path, "r");
        stress = (f != NULL) ? 1 : 0;
        if (f != NULL) {
            fclose(f);
            Log("stress: the human player is kept under an Iron Curtain, and every AI treats it as an ally");
        }
    }
    if (stress == 0 || PlayerPtr == NULL) {
        return;
    }
    if (Frame == 30) {
        Log("stress: map %dx%d, internal view %ux%u leptons, legacy buffer %dx%d px, past it %d", Map.MapCellWidth,
            Map.MapCellHeight, (unsigned)Map.TacLeptonWidth, (unsigned)Map.TacLeptonHeight, SeenBuff.Get_Width(),
            SeenBuff.Get_Height(), TF_Map_Past_Internal_View());
    }
    if (PlayerPtr->IsToDie) {
        Log("stress: frame %d the human was flagged to die (units %u, infantry %u, buildings %u); cleared", (int)Frame,
            PlayerPtr->CurUnits, PlayerPtr->CurInfantry, PlayerPtr->CurBuildings);
        PlayerPtr->IsToDie = false;
    }
    if ((Frame % 60) != 0) {
        return;
    }
    static unsigned defeated_logged = 0;
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass* house = Houses.Ptr(i);
        if (house != PlayerPtr && !house->IsHuman && !house->Is_Ally(PlayerPtr)) {
            house->Make_Ally(PlayerPtr->Class->House);
        }
        if (house->IsDefeated && i < 32 && !(defeated_logged & (1u << i))) {
            defeated_logged |= 1u << i;
            Log("stress: frame %d house %s defeated (%s, units %u, infantry %u, buildings %u)", (int)Frame,
                house->IniName, house->IsHuman ? "human" : "AI", house->CurUnits, house->CurInfantry,
                house->CurBuildings);
        }
    }
    if (PlayerPtr->CurBuildings == 0) {
        for (int i = 0; i < Units.Count(); i++) {
            UnitClass* unit = Units.Ptr(i);
            if (unit->House == PlayerPtr && unit->Class->IsToHarvest == false && unit->Try_To_Deploy()) {
                Log("stress: frame %d deployed the human's %s", (int)Frame, unit->Class->IniName);
                break;
            }
        }
    }
    int cover = TICKS_PER_MINUTE * 2;
    for (int i = 0; i < Units.Count(); i++) {
        if (Units.Ptr(i)->House == PlayerPtr) {
            Units.Ptr(i)->IronCurtainCountDown = cover;
        }
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        if (Buildings.Ptr(i)->House == PlayerPtr) {
            Buildings.Ptr(i)->IronCurtainCountDown = cover;
        }
    }
    for (int i = 0; i < Infantry.Count(); i++) {
        if (Infantry.Ptr(i)->House == PlayerPtr) {
            Infantry.Ptr(i)->IronCurtainCountDown = cover;
        }
    }
}
#else
bool TF_Megamap_Stress_Spares(HouseClass*)
{
    return false;
}

void TF_Megamap_Stress_Tick(void)
{
}

TF_Megamap_Timer::TF_Megamap_Timer(int slot, const char* label)
    : Slot(slot)
    , Label(label)
    , Start(0)
{
}

TF_Megamap_Timer::~TF_Megamap_Timer()
{
}
#endif
