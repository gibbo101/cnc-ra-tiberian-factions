/*
**	Sidebar styles (docs/ts-sidebar.md). Each country entry in FACTIONS.XML names its HUD scene in its alternate list
**	with its faction's own spelling of "Art/GUI/" (scripts/factions_build.py); file names ignore case, so every
**	spelling loads the same file. The worker finds those names in ClientG's faction records and rewrites the scene.
*/
#include "function.h"
#include "tf_sidebar_theme.h"
#include "tf_asset_pack.h"
#include "tf_settings.h"

#include <windows.h>
#include <cstdio>
#include <cstring>

namespace {

struct StyleFaction
{
    const char* Key;      // as TF_Faction_Key gives it
    const char* Spelling; // its scene name's first eight bytes, as factions_build.py writes them
    TFSidebarStyle Own;
};

const StyleFaction FACTIONS[] = {{"ALLIES", "ART/GUI/", TF_STYLE_RA},
                                 {"SOVIETS", "aRT/GUI/", TF_STYLE_RA},
                                 {"GDI", "Art/gui/", TF_STYLE_TD},
                                 {"NOD", "ART/gui/", TF_STYLE_TD},
                                 {"TSGDI", "art/GUI/", TF_STYLE_TS_GDI},
                                 {"TSNOD", "art/gui/", TF_STYLE_TS_NOD}};
const int FACTION_COUNT = (int)(sizeof(FACTIONS) / sizeof(FACTIONS[0]));

// Each style's scene file after "Art/GUI/", and its value in tf_settings.ini; every name is this long.
const char* const SCENES[TF_STYLE_COUNT] = {"RA_Tactical.bui",
                                            "Tactical_UI.bui",
                                            "TS_Tactical.bui",
                                            "TN_Tactical.bui"};
const char* const VALUES[TF_STYLE_COUNT] = {"RA", "TD", "TSGDI", "TSNOD"};
const size_t SPELLING_LEN = 8;
const size_t SCENE_LEN = 15;

const int MAX_RECORDS = 32;
SIZE_T RecordAt[MAX_RECORDS];
int RecordFaction[MAX_RECORDS];
int RecordCount = 0;
HANDLE Wake = NULL;
bool (*TS_Allowed)(void) = TF_TS_Pack_Present; // the launcher passes its own at install

const StyleFaction* Faction_Of(const char* key)
{
    for (int i = 0; key != NULL && i < FACTION_COUNT; i++) {
        if (_stricmp(FACTIONS[i].Key, key) == 0) {
            return &FACTIONS[i];
        }
    }
    return NULL;
}

// The faction whose spelling and scene name a 24-byte buffer holds, terminator included; -1 for any other.
int Record_Faction(const unsigned char* at)
{
    if (at[SPELLING_LEN + SCENE_LEN] != 0) {
        return -1;
    }
    for (int f = 0; f < FACTION_COUNT; f++) {
        if (memcmp(at, FACTIONS[f].Spelling, SPELLING_LEN) != 0) {
            continue;
        }
        for (int s = 0; s < TF_STYLE_COUNT; s++) {
            if (_strnicmp((const char*)at + SPELLING_LEN, SCENES[s], SCENE_LEN) == 0) {
                return f;
            }
        }
    }
    return -1;
}

// Finds every faction record's scene name in ClientG's writable heap; true when any was found.
bool Find_Records(void)
{
    static unsigned char chunk[1 << 20];
    const SIZE_T overlap = 32;
    HANDLE self = GetCurrentProcess();
    MEMORY_BASIC_INFORMATION mbi;
    SIZE_T addr = 0x10000;
    RecordCount = 0;
    while (RecordCount < MAX_RECORDS && VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        SIZE_T base = (SIZE_T)mbi.BaseAddress, size = mbi.RegionSize;
        addr = base + size;
        if (addr <= base) {
            break;
        }
        if (mbi.State != MEM_COMMIT || mbi.Type != MEM_PRIVATE || (mbi.Protect & PAGE_READWRITE) == 0
            || (mbi.Protect & PAGE_GUARD) != 0) {
            continue;
        }
        for (SIZE_T off = 0; off < size && RecordCount < MAX_RECORDS; off += sizeof(chunk) - overlap) {
            SIZE_T want = size - off < sizeof(chunk) ? size - off : sizeof(chunk);
            SIZE_T got = 0;
            if (!ReadProcessMemory(self, (LPCVOID)(base + off), chunk, want, &got) || got < overlap) {
                continue;
            }
            for (SIZE_T i = 0; i + SPELLING_LEN + SCENE_LEN < got && RecordCount < MAX_RECORDS; i++) {
                if ((chunk[i] | 0x20) != 'a' || chunk[i + 3] != '/' || chunk[i + 7] != '/') {
                    continue;
                }
                int f = Record_Faction(chunk + i);
                SIZE_T at = base + off + i;
                bool known = false;
                for (int r = 0; r < RecordCount; r++) {
                    known = known || RecordAt[r] == at;
                }
                if (f >= 0 && !known) {
                    RecordAt[RecordCount] = at;
                    RecordFaction[RecordCount] = f;
                    RecordCount++;
                }
            }
        }
    }
    return RecordCount > 0;
}

// Points each found record at its faction's style; false when a record no longer holds a faction's name.
bool Point_Records(void)
{
    HANDLE self = GetCurrentProcess();
    for (int r = 0; r < RecordCount; r++) {
        unsigned char now[SPELLING_LEN + SCENE_LEN + 1];
        SIZE_T got = 0;
        if (!ReadProcessMemory(self, (LPCVOID)RecordAt[r], now, sizeof(now), &got) || got != sizeof(now)
            || Record_Faction(now) != RecordFaction[r]) {
            return false;
        }
        const char* scene = SCENES[TF_Sidebar_Style(FACTIONS[RecordFaction[r]].Key)];
        if (memcmp(now + SPELLING_LEN, scene, SCENE_LEN) != 0) {
            SIZE_T put = 0;
            WriteProcessMemory(self, (LPVOID)(RecordAt[r] + SPELLING_LEN), scene, SCENE_LEN, &put);
        }
    }
    return true;
}

// Looks for the records at doubling gaps, 2 s to 64 s, until the launcher has read FACTIONS.XML, then re-points
// them each time a style is saved, searching again if they have moved.
DWORD WINAPI Theme_Thread(LPVOID)
{
    for (DWORD gap = 2000;;) {
        bool pointed = RecordCount > 0 && Point_Records();
        if (!pointed && Find_Records()) {
            pointed = Point_Records();
        }
        if (pointed || gap > 64000) {
            WaitForSingleObject(Wake, INFINITE);
            gap = 2000;
        } else {
            WaitForSingleObject(Wake, gap);
            gap *= 2;
        }
    }
    return 0;
}

bool Settings_Path(char* path, size_t size)
{
    return TF_Documents_Path(TF_SETTINGS_FILE, path, size);
}

} // namespace

TFSidebarStyle TF_Sidebar_Own_Style(const char* faction)
{
    const StyleFaction* info = Faction_Of(faction);
    return info != NULL ? info->Own : TF_STYLE_RA;
}

bool TF_Sidebar_TS_Allowed(void)
{
    return TS_Allowed();
}

bool TF_Sidebar_Is_TS(int style)
{
    return style == TF_STYLE_TS_GDI || style == TF_STYLE_TS_NOD;
}

TFSidebarStyle TF_Sidebar_Style(const char* faction)
{
    TFSidebarStyle own = TF_Sidebar_Own_Style(faction);
    char path[MAX_PATH], value[16] = "";
    if (faction == NULL || !Settings_Path(path, sizeof(path))) {
        return own;
    }
    GetPrivateProfileStringA("SidebarStyle", faction, "", value, sizeof(value), path);
    for (int s = 0; s < TF_STYLE_COUNT; s++) {
        if (_stricmp(value, VALUES[s]) == 0) {
            return TF_Sidebar_Is_TS(s) && !TS_Allowed() ? own : (TFSidebarStyle)s;
        }
    }
    return own;
}

void TF_Sidebar_Style_Set(const char* faction, TFSidebarStyle style)
{
    char path[MAX_PATH];
    if (Faction_Of(faction) == NULL || style < 0 || style >= TF_STYLE_COUNT || !Settings_Path(path, sizeof(path))) {
        return;
    }
    WritePrivateProfileStringA(
        "SidebarStyle", faction, style == TF_Sidebar_Own_Style(faction) ? NULL : VALUES[style], path);
    if (Wake != NULL) {
        SetEvent(Wake);
    }
}

const char* TF_Sidebar_Theme_Install(bool (*ts_allowed)(void))
{
    TS_Allowed = ts_allowed != NULL ? ts_allowed : TF_TS_Pack_Present;
    Wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    HANDLE thread = Wake != NULL ? CreateThread(NULL, 0, Theme_Thread, NULL, 0, NULL) : NULL;
    if (thread == NULL) {
        return "sidebar styles: could not start, each faction keeps its own";
    }
    CloseHandle(thread);
    return "sidebar styles: on";
}
