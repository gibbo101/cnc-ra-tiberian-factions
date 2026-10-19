/*
**	Probe for maps past 128x128 under the Remastered launcher (docs/megamaps-feasibility.md).
*/
#include "function.h"
#include "tf_megamap.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if TF_DEV_BUILD

namespace {

// InstanceServerG 1.153.745903: `lea edi,[ebp-0x90294]`, the StaticCells base of the static-map copy loop.
const SIZE_T SERVER_CELLS_LEA = 0x59235A;
const unsigned char SERVER_CELLS_STOCK[6] = {0x8D, 0xBD, 0x6C, 0xFD, 0xF6, 0xFF};
// InstanceServerG 1.153.745903: `lea ecx,[edi+0x1ed]`, the ActionWithSelected base handed to the player-info copy.
const SIZE_T SERVER_ACTIONS_LEA = 0x5982A4;
const unsigned char SERVER_ACTIONS_STOCK[6] = {0x8D, 0x8F, 0xED, 0x01, 0x00, 0x00};
const int FAKE_MAX = 250;

CNCStaticCellStruct Cells[255 * 255];
DllActionTypeEnum Actions[255 * 255];
bool Patched = false;
bool ActionsPatched = false;
int RealX, RealY, RealWidth = 1, RealHeight = 1;
int FakeX, FakeY, FakeWidth, FakeHeight;

bool Docs_Path(char* out, size_t size, const char* file)
{
    const char* home = getenv("USERPROFILE");
    if (home == NULL) {
        home = getenv("HOME");
    }
    if (home == NULL) {
        return false;
    }
    snprintf(out, size, "%s/Documents/CnCRemastered/%s", home, file);
    return true;
}

int Fake_Size(void)
{
    static int cached = -1;
    if (cached < 0) {
        cached = 0;
        char path[512];
        if (Docs_Path(path, sizeof(path), "tf_megamap.flag")) {
            FILE* f = fopen(path, "r");
            if (f != NULL) {
                int size = 0;
                if (fscanf(f, "%d", &size) == 1 && size > 0) {
                    cached = (size < FAKE_MAX) ? size : FAKE_MAX;
                }
                fclose(f);
            }
        }
    }
    return cached;
}

bool In_Process(const char* exe_name)
{
    char exe[MAX_PATH] = "";
    GetModuleFileNameA(NULL, exe, sizeof(exe));
    const char* name = strrchr(exe, '\\');
    name = (name != NULL) ? name + 1 : exe;
    return _stricmp(name, exe_name) == 0;
}

} // namespace

void TF_Megamap_Log(const char* fmt, ...)
{
    static int lines = 0;
    if (lines >= 400) {
        return;
    }
    char path[512];
    if (!Docs_Path(path, sizeof(path), "tf_megamap.log")) {
        return;
    }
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

// Rewrites a 6-byte `lea reg,[...]` at the given address to `mov reg,target; nop`.
static bool Patch_Lea(const char* name, SIZE_T address, const unsigned char (&stock)[6], unsigned char mov_opcode, void* target)
{
    unsigned char* at = (unsigned char*)address;
    unsigned char ours[6] = {mov_opcode, 0, 0, 0, 0, 0x90};
    DWORD value = (DWORD)(SIZE_T)target;
    memcpy(ours + 1, &value, 4);

    bool is_stock = memcmp(at, stock, sizeof(stock)) == 0;
    bool is_older = at[0] == mov_opcode && at[5] == 0x90;
    if (!is_stock && !is_older) {
        TF_Megamap_Log("server: unknown bytes at %08X (%s), left alone", (unsigned)address, name);
        return false;
    }
    DWORD old_protect = 0;
    if (!VirtualProtect(at, sizeof(ours), PAGE_EXECUTE_READWRITE, &old_protect)) {
        TF_Megamap_Log("server: VirtualProtect failed (%s)", name);
        return false;
    }
    memcpy(at, ours, sizeof(ours));
    DWORD tmp = 0;
    VirtualProtect(at, sizeof(ours), old_protect, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, sizeof(ours));
    TF_Megamap_Log("server: patched %s (%s) to %08X", name, is_stock ? "stock" : "older", value);
    return true;
}

void TF_Megamap_Patch_Server(void)
{
    if (Fake_Size() == 0 || !In_Process("InstanceServerG.exe")) {
        return;
    }
    Patched = Patch_Lea("cells", SERVER_CELLS_LEA, SERVER_CELLS_STOCK, 0xBF, Cells);
    ActionsPatched = Patched && Patch_Lea("actions", SERVER_ACTIONS_LEA, SERVER_ACTIONS_STOCK, 0xB9, Actions);
    TF_Megamap_Log("server: fake size %d", Fake_Size());
}

DllActionTypeEnum* TF_Megamap_Actions(void)
{
    return ActionsPatched ? Actions : NULL;
}

CNCStaticCellStruct* TF_Megamap_Cells(void)
{
    return Patched ? Cells : NULL;
}

bool TF_Megamap_Area(int& x, int& y, int& width, int& height)
{
    if (!Patched) {
        return false;
    }
    RealX = x;
    RealY = y;
    RealWidth = (width > 0) ? width : 1;
    RealHeight = (height > 0) ? height : 1;
    int size = Fake_Size();
    int max_width = 255 - x;
    int max_height = 255 - y;
    width = (size < max_width) ? size : max_width;
    height = (size < max_height) ? size : max_height;
    if (width < RealWidth) {
        width = RealWidth;
    }
    if (height < RealHeight) {
        height = RealHeight;
    }
    FakeX = x;
    FakeY = y;
    FakeWidth = width;
    FakeHeight = height;
    return true;
}

bool TF_Megamap_Playable(int& x, int& y, int& width, int& height)
{
    if (!Patched || FakeWidth == 0) {
        return false;
    }
    x = FakeX + 1;
    y = FakeY + 1;
    width = FakeWidth - 2;
    height = FakeHeight - 2;
    return true;
}

bool TF_Megamap_Is_Fake(int x, int y)
{
    return Patched && (x >= RealWidth || y >= RealHeight);
}

CELL TF_Megamap_Real_Cell(int x, int y)
{
    return XY_Cell(RealX + (x % RealWidth), RealY + (y % RealHeight));
}

#else

void TF_Megamap_Log(const char*, ...)
{
}

void TF_Megamap_Patch_Server(void)
{
}

CNCStaticCellStruct* TF_Megamap_Cells(void)
{
    return NULL;
}

bool TF_Megamap_Area(int&, int&, int&, int&)
{
    return false;
}

DllActionTypeEnum* TF_Megamap_Actions(void)
{
    return NULL;
}

bool TF_Megamap_Playable(int&, int&, int&, int&)
{
    return false;
}

bool TF_Megamap_Is_Fake(int, int)
{
    return false;
}

CELL TF_Megamap_Real_Cell(int x, int y)
{
    return XY_Cell(x, y);
}

#endif
