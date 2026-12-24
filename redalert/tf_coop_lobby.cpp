/*
**	Co-op maps in ClientG.exe 1.153.745903's LAN lobby: each human shows their seat's side and team 1, wears a color
**	no other human or enemy map house wears, and one team may start (docs/coop-missions-design.md).
*/
#include "function.h"
#include "tf_coop_lobby.h"
#include "tf_launcher.h"
#include "tf_lobby_layout.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <windows.h>

namespace
{

    const int MAX_RECORDS = 16;

    // The manager's send of the lobby to every player; (1, 0, 0) sends it without unreadying the joiners.
    const SIZE_T SEND_LOBBY = 0x79F6A0;
    const unsigned char SEND_LOBBY_STOCK[] =
        {0x55, 0x8B, 0xEC, 0x51, 0x57, 0x8B, 0xF9, 0x83, 0xBF, 0x24, 0x02, 0x00, 0x00, 0x03};
    typedef void(__thiscall* SendLobbyFn)(void* manager, int send, int unready, int extra);

    // The Start button's launch: asks every player once to lock, and is false when one isn't ready.
    const SIZE_T LAUNCH_MATCH = 0x79A620;
    const unsigned char LAUNCH_MATCH_STOCK[] =
        {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x4C, 0xA1, 0x68, 0x80, 0xF8, 0x01, 0x33, 0xC5};
    typedef bool(__thiscall* LaunchMatchFn)(void* manager);
    const DWORD LOCK_RETRY_MS = 1000;
    const DWORD LOCK_GIVE_UP_MS = 10000;

    // Opens `more` of the lobby's seats, up to the map's, and sends the lobby when `send` is set.
    const SIZE_T OPEN_SEATS = 0x7936A0;
    const unsigned char OPEN_SEATS_STOCK[] =
        {0x55, 0x8B, 0xEC, 0x57, 0x8B, 0xF9, 0x83, 0xBF, 0x24, 0x02, 0x00, 0x00, 0x03};
    typedef void(__thiscall* OpenSeatsFn)(void* manager, int more, int send);

    const int ALLIES_ROW = HOUSE_ENGLAND + TF_LOBBY_HOUSE_BIAS;
    const int SOVIET_ROW = HOUSE_USSR + TF_LOBBY_HOUSE_BIAS;
    const int GDI_ROW = HOUSE_SPAIN + TF_LOBBY_HOUSE_BIAS;
    const int NOD_ROW = HOUSE_GREECE + TF_LOBBY_HOUSE_BIAS;
    const UINT LOBBY_POLL_MS = 250;

    // The lobby screen enables Start only when the players use more than one team: `cmp ebx, 1` before a `jg`.
    const SIZE_T START_TEAMS = 0x68DCB6;
    const unsigned char START_TEAMS_STOCK[] = {0x83, 0xFB, 0x01, 0x7F, 0x09};

    UINT_PTR LobbyTimer = 0;
    char MapName[64];
    bool MapIsCoop = false;
    const int SEATS = 8;
    int SeatRow[SEATS];                  // each seat's picker row, -1 when its map leaves the side open
    int SeatCount = 0;                   // the map's seats, each a human's
    unsigned EnemyColors = 0;            // the lobby colours of the map houses the humans fight
    bool CreditsOpen = false;            // a seat's section sets no Credits=, so the lobby's apply
    bool TechOpen = false;               // a seat's section sets no TechLevel=, so the lobby's apply
    bool SidesSet = false;               // the map gives every seat a side
    wchar_t Briefing[TF_BRIEFING_CHARS]; // the map's lobby description, else its [Briefing] lines
    wchar_t Title[64];                   // the map's lobby name, else its [Basic] Name
    bool CoopMatch = false;              // a co-op lobby closed last, until LAN is left or a non-LAN game starts

    // The map houses by HousesType, Spain to BadGuy, and the lobby colour each wears: its remap colour, or on the
    // mod's own maps the one TF_Campaign_Mission_Started gives it.
    const char* const MAP_HOUSES[] =
        {"Spain", "Greece", "USSR", "England", "Ukraine", "Germany", "France", "Turkey", "GoodGuy", "BadGuy"};
    const int MAP_HOUSE_COLOR[] = {0, 1, 2, 3, 4, 6, 5, 7, 1, 2};
    const int MOD_MAP_HOUSE_COLOR[] = {0, 1, 4, 3, 4, 6, 5, 7, 0, 2};
    const int MAP_HOUSE_COUNT = sizeof(MAP_HOUSES) / sizeof(MAP_HOUSES[0]);

    // The map section of a seat: Multi1 for seat 0.
    void Seat_Section(int seat, char (&section)[8])
    {
        snprintf(section, sizeof(section), "Multi%d", seat + 1);
    }

    // Calls `each` with every house name on the section's Allies= line.
    template <typename Fn> void For_Each_Ally(const char* path, const char* section, Fn each)
    {
        char allies[256];
        GetPrivateProfileStringA(section, "Allies", "", allies, sizeof(allies), path);
        for (char* name = strtok(allies, ", "); name != NULL; name = strtok(NULL, ", ")) {
            each(name);
        }
    }

    // The picker row of a seat's side: its Side= line, else the side of the first map house its Allies= line names.
    int Seat_Row(const char* path, int seat)
    {
        static const char* const allied[] = {"Spain", "Greece", "England", "Germany", "France", "Turkey", "GoodGuy"};
        static const char* const soviet[] = {"USSR", "Ukraine", "BadGuy"};
        char section[8];
        char side[16];
        Seat_Section(seat, section);
        static const char* const sides[] = {"Allies", "Soviet", "GDI", "Nod"};
        static const int side_rows[] = {ALLIES_ROW, SOVIET_ROW, GDI_ROW, NOD_ROW};
        GetPrivateProfileStringA(section, "Side", "", side, sizeof(side), path);
        for (int i = 0; i < 4; i++) {
            if (_stricmp(side, sides[i]) == 0) {
                return side_rows[i];
            }
        }
        int row = -1;
        For_Each_Ally(path, section, [&](const char* name) {
            for (const char* house : allied) {
                row = row < 0 && _stricmp(name, house) == 0 ? ALLIES_ROW : row;
            }
            for (const char* house : soviet) {
                row = row < 0 && _stricmp(name, house) == 0 ? SOVIET_ROW : row;
            }
        });
        return row;
    }

    // The host's copy of the selected map's file: a bundled map in this mod, or the player's own custom map.
    bool Map_File(const char* name, char* path, size_t size)
    {
        if (TF_Bundled_Map_File(name, path, size)) {
            return true;
        }
        const char* home = getenv("USERPROFILE");
        if (home == NULL || strpbrk(name, "/\\:.") != NULL) {
            return false;
        }
        static const char* const folders[] = {"Local_Custom_Maps", "Custom_Maps"};
        for (const char* folder : folders) {
            snprintf(path, size, "%s\\Documents\\CnCRemastered\\%s\\Red_Alert\\%s.mpr", home, folder, name);
            if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
                return true;
            }
        }
        return false;
    }

    // True when the map file is flagged [Basic] IsCoopMode=yes.
    bool Coop_Flag(const char* path)
    {
        char flag[8];
        GetPrivateProfileStringA("Basic", "IsCoopMode", "no", flag, sizeof(flag), path);
        return flag[0] == 'y' || flag[0] == 'Y' || flag[0] == '1' || flag[0] == 't' || flag[0] == 'T';
    }

    // The lobby colours of the map houses that own an object or a team type and that are no friend of the players:
    // no seat's Allies= line names them, nor do they name a seat.
    unsigned Enemy_Colors(const char* path, bool mod_map)
    {
        static char text[65536];
        bool owns[MAP_HOUSE_COUNT] = {};
        static const char* const objects[] = {"STRUCTURES", "UNITS", "INFANTRY", "SHIPS"};
        for (const char* section : objects) {
            GetPrivateProfileSectionA(section, text, sizeof(text), path);
            for (char* line = text; *line != 0; line += strlen(line) + 1) {
                const char* owner = strchr(line, '=');
                for (int h = 0; owner != NULL && h < MAP_HOUSE_COUNT; h++) {
                    size_t len = strlen(MAP_HOUSES[h]);
                    owns[h] |= _strnicmp(owner + 1, MAP_HOUSES[h], len) == 0 && owner[1 + len] == ',';
                }
            }
        }
        GetPrivateProfileSectionA("TeamTypes", text, sizeof(text), path);
        for (char* line = text; *line != 0; line += strlen(line) + 1) {
            const char* value = strchr(line, '=');
            int house = value != NULL ? atoi(value + 1) : -1;
            if (house >= 0 && house < MAP_HOUSE_COUNT) {
                owns[house] = true;
            }
        }
        for (int seat = 0; seat < SEATS; seat++) {
            char section[8];
            Seat_Section(seat, section);
            For_Each_Ally(path, section, [&](const char* name) {
                for (int h = 0; h < MAP_HOUSE_COUNT; h++) {
                    owns[h] &= _stricmp(name, MAP_HOUSES[h]) != 0;
                }
            });
        }
        const int* worn = mod_map ? MOD_MAP_HOUSE_COLOR : MAP_HOUSE_COLOR;
        unsigned colors = 0;
        for (int h = 0; h < MAP_HOUSE_COUNT; h++) {
            For_Each_Ally(path, MAP_HOUSES[h], [&](const char* name) { owns[h] &= _strnicmp(name, "Multi", 5) != 0; });
            colors |= owns[h] ? 1u << worn[h] : 0;
        }
        return colors;
    }

    // True when the map has a section for the seat.
    bool Has_Seat(const char* path, int seat)
    {
        char section[8];
        char keys[1024];
        Seat_Section(seat, section);
        return GetPrivateProfileStringA(section, NULL, "", keys, sizeof(keys), path) > 0;
    }

    // True when a seat's section leaves `key` to the lobby.
    bool Seat_Leaves(const char* path, const char* key)
    {
        for (int seat = 0; seat < SEATS; seat++) {
            char section[8];
            char value[16];
            Seat_Section(seat, section);
            if (Has_Seat(path, seat) && GetPrivateProfileStringA(section, key, "", value, sizeof(value), path) == 0) {
                return true;
            }
        }
        return false;
    }

    // The map's title and briefing: a bundled map's lobby name and description, after the game text its [Basic]
    // BriefingTextID names; else its [Basic] Name and its [Briefing] lines as one paragraph.
    void Read_Briefing(const char* name, const char* path)
    {
        if (!TF_Bundled_Map_Text(name, "MAP", Title, sizeof(Title) / sizeof(Title[0]))) {
            char title[64];
            GetPrivateProfileStringA("Basic", "Name", "", title, sizeof(title), path);
            MultiByteToWideChar(1252, 0, title, -1, Title, sizeof(Title) / sizeof(Title[0]));
        }
        static wchar_t description[TF_BRIEFING_CHARS];
        if (TF_Bundled_Map_Text(name, "DESC", description, TF_BRIEFING_CHARS)) {
            char key[64];
            GetPrivateProfileStringA("Basic", "BriefingTextID", "", key, sizeof(key), path);
            bool stock = key[0] != 0 && TF_Launcher_Text(key, Briefing, TF_BRIEFING_CHARS);
            size_t used = wcslen(Briefing);
            _snwprintf(Briefing + used, TF_BRIEFING_CHARS - used, L"%ls%ls", stock ? L" " : L"", description);
            Briefing[TF_BRIEFING_CHARS - 1] = 0;
            for (wchar_t* at = Briefing; *at != 0; at++) {
                *at = *at == L'\r' || *at == L'\n' ? L' ' : *at;
            }
            return;
        }
        static char section[8192];
        char text[TF_BRIEFING_CHARS] = "";
        size_t used = 0;
        GetPrivateProfileSectionA("Briefing", section, sizeof(section), path);
        for (char* line = section; *line != 0; line += strlen(line) + 1) {
            const char* value = strchr(line, '=');
            value = value != NULL ? value + 1 : line;
            used += snprintf(text + used, sizeof(text) - used, "%s%s", used > 0 ? " " : "", value);
            if (used >= sizeof(text) - 1) {
                break;
            }
        }
        for (char* at = text; *at != 0; at++) {
            *at = *at == '@' ? ' ' : *at;
        }
        MultiByteToWideChar(1252, 0, text, -1, Briefing, TF_BRIEFING_CHARS);
    }

    // Reads whether the selected map is a co-op map, its briefing, its seats' sides, its enemies' colours and the
    // rules it leaves to the lobby, from this machine's copy of its file.
    void Read_Map(const char* name)
    {
        strncpy(MapName, name, sizeof(MapName) - 1);
        MapName[sizeof(MapName) - 1] = 0;
        MapIsCoop = false;
        Briefing[0] = 0;
        Title[0] = 0;
        char path[MAX_PATH];
        if (!Map_File(name, path, sizeof(path))) {
            MapName[0] = 0; // looked for again on the next poll: a joiner's copy may still be on its way
            return;
        }
        MapIsCoop = Coop_Flag(path);
        if (!MapIsCoop) {
            return;
        }
        Read_Briefing(name, path);
        SidesSet = true;
        SeatCount = 0;
        for (int seat = 0; seat < SEATS; seat++) {
            bool has_seat = Has_Seat(path, seat);
            SeatRow[seat] = Seat_Row(path, seat);
            SidesSet &= SeatRow[seat] >= 0 || !has_seat;
            SeatCount += has_seat ? 1 : 0;
        }
        char bundled[MAX_PATH];
        EnemyColors = Enemy_Colors(path, TF_Bundled_Map_File(name, bundled, sizeof(bundled)));
        CreditsOpen = Seat_Leaves(path, "Credits");
        TechOpen = Seat_Leaves(path, "TechLevel");
    }

    // The first lobby colour `taken` doesn't hold, or -1.
    int First_Free_Color(unsigned taken)
    {
        for (int color = 0; color < TF_LOBBY_MAX_COLORS; color++) {
            if ((taken & (1u << color)) == 0) {
                return color;
            }
        }
        return -1;
    }

    // The seat's own colour when it is free, else the first free one, else -1; `taken` holds the colours in use.
    int Free_Color(int seat, unsigned taken)
    {
        return (taken & (1u << TF_COOP_SEAT_COLOR[seat])) == 0 ? TF_COOP_SEAT_COLOR[seat] : First_Free_Color(taken);
    }

    // Sets one field of a player record; true when it changed.
    bool Set_Field(SIZE_T record, DWORD field, int value)
    {
        if (*(int*)(record + field) == value) {
            return false;
        }
        *(int*)(record + field) = value;
        return true;
    }

    // The lobby's player records, or 0 when there are none to read; `count` holds how many.
    SIZE_T Lobby_Records(SIZE_T manager, int* count)
    {
        SIZE_T begin = TF_Read_Dword(manager + TF_LAN_PLAYERS);
        SIZE_T end = TF_Read_Dword(manager + TF_LAN_PLAYERS + 4);
        *count = end > begin ? (int)((end - begin) / TF_LOBBY_RECORD_STRIDE) : 0;
        if (*count == 0 || *count > MAX_RECORDS || (end - begin) % TF_LOBBY_RECORD_STRIDE != 0
            || !TF_Readable((const void*)begin, (SIZE_T)*count * TF_LOBBY_RECORD_STRIDE)) {
            return 0;
        }
        return begin;
    }

    // Asks again for the players' locks while a launch waits on them: the launcher broadcasts one request, and a
    // lost request or answer would leave the lobby waiting for good. Hands the lobby back when a player is gone.
    void Retry_Launch(SIZE_T manager)
    {
        static DWORD began = 0;
        static DWORD asked = 0;
        int* launch = (int*)(manager + TF_LAN_LAUNCH);
        if (*launch != TF_LAN_LAUNCHED || *(unsigned char*)(manager + TF_LAN_LOCKED) != 0) {
            began = 0;
            return;
        }
        DWORD now = GetTickCount();
        if (began == 0) {
            began = asked = now != 0 ? now : 1;
            return;
        }
        if (now - asked < LOCK_RETRY_MS) {
            return;
        }
        asked = now;
        int count = 0;
        int humans = 0;
        SIZE_T begin = Lobby_Records(manager, &count);
        for (int i = 0; i < count && begin != 0; i++) {
            humans += *(unsigned char*)(begin + i * TF_LOBBY_RECORD_STRIDE + TF_LOBBY_OFF_IS_AI) == 0;
        }
        *launch = 0;
        if (humans > 1 && now - began < LOCK_GIVE_UP_MS && ((LaunchMatchFn)LAUNCH_MATCH)((void*)manager)) {
            return;
        }
        began = 0;
        for (int i = 0; i < count && begin != 0; i++) {
            *(unsigned char*)(begin + i * TF_LOBBY_RECORD_STRIDE + TF_LOBBY_OFF_LOCKED) = 0;
        }
        TF_Lan_Lobby_Launch_Ended();
        ((SendLobbyFn)SEND_LOBBY)((void*)manager, 1, 0, 0);
    }

    // Opens every seat of a co-op map: a new lobby on the last map picked has only the host's, so shows as full.
    void Open_Coop_Seats(SIZE_T manager)
    {
        int seats = (int)TF_Read_Dword(manager + TF_LAN_SEATS);
        int most = (int)TF_Read_Dword(TF_Read_Dword(manager + TF_LAN_MAP) + TF_LAN_MAP_SEATS);
        if (seats > 0 && seats < SeatCount && SeatCount <= most && TF_Read_Dword(manager + TF_LAN_LAUNCH) == 0) {
            ((OpenSeatsFn)OPEN_SEATS)((void*)manager, SeatCount - seats, 1);
        }
    }

    // Gives each human the seat's side and team 1, moves a human off a colour another human or an enemy map house
    // wears, moves an AI off the humans' colours, and resends any change; true when humans fill every seat, no AI.
    bool Lock_Lobby(SIZE_T manager)
    {
        int count = 0;
        SIZE_T begin = Lobby_Records(manager, &count);
        if (begin == 0) {
            return false;
        }
        bool changed = false;
        bool ai_seated = false;
        unsigned used = 0;
        int seat = 0;
        for (int i = 0; i < count; i++) {
            SIZE_T record = begin + i * TF_LOBBY_RECORD_STRIDE;
            if (*(unsigned char*)(record + TF_LOBBY_OFF_IS_AI) != 0 || seat >= SEATS) {
                continue;
            }
            int color = *(int*)(record + TF_LOBBY_OFF_COLOR);
            if (color < 0 || color >= TF_LOBBY_MAX_COLORS || ((used | EnemyColors) & (1u << color)) != 0) {
                color = Free_Color(seat, used | EnemyColors);
                if (color < 0) {
                    color = Free_Color(seat, used);
                }
                changed |= Set_Field(record, TF_LOBBY_OFF_COLOR, color);
            }
            changed |= Set_Field(record, TF_LOBBY_OFF_TEAM, 0);
            if (SeatRow[seat] >= 0) {
                changed |= Set_Field(record, TF_LOBBY_OFF_HOUSE, SeatRow[seat]);
            }
            used |= 1u << color;
            seat++;
        }
        for (int i = 0; i < count; i++) {
            SIZE_T record = begin + i * TF_LOBBY_RECORD_STRIDE;
            int color = *(int*)(record + TF_LOBBY_OFF_COLOR);
            bool ai = *(unsigned char*)(record + TF_LOBBY_OFF_IS_AI) != 0;
            ai_seated |= ai;
            if (!ai || color < 0 || color >= TF_LOBBY_MAX_COLORS) {
                continue;
            }
            if ((used & (1u << color)) != 0) {
                int free_color = First_Free_Color(used);
                color = free_color >= 0 ? free_color : TF_LOBBY_MAX_COLORS - 1;
                changed |= Set_Field(record, TF_LOBBY_OFF_COLOR, color);
            }
            used |= 1u << color;
        }
        if (changed) {
            ((SendLobbyFn)SEND_LOBBY)((void*)manager, 1, 0, 0);
        }
        return !ai_seated && seat == SeatCount && SeatCount > 0;
    }

    // Sets the team count the lobby screen's Start must exceed: the stock 1, 0 for a full co-op lobby whose players
    // share one team, 127 (never) for a co-op lobby short of players.
    void Start_Teams_Above(unsigned char least)
    {
        if (*(unsigned char*)(START_TEAMS + 2) != least) {
            TF_Write_Own_Code(START_TEAMS + 2, &least, 1);
        }
    }

    // True when the launcher's code at `at` is this build's.
    template <size_t N> bool Stock_Bytes(SIZE_T at, const unsigned char (&stock)[N])
    {
        return TF_Readable((const void*)at, N) && memcmp((const void*)at, stock, N) == 0;
    }

    // True while the LAN lobby's selected map is a co-op map.
    bool Coop_Selected(void)
    {
        const char* name = TF_Lan_Map_Name();
        if (name == NULL || strlen(name) >= sizeof(MapName)) {
            return false;
        }
        if (strncmp(name, MapName, sizeof(MapName) - 1) != 0) {
            Read_Map(name);
        }
        return MapIsCoop;
    }

    // On the launcher's UI thread: sees a host's launch through, gives a co-op map's lobby its seats, lock and
    // briefing, and marks the match a co-op mission when the lobby closes on one, until LAN is left.
    void CALLBACK Lobby_Poll(HWND, UINT, UINT_PTR, DWORD)
    {
        SIZE_T manager = TF_Read_Dword(TF_LAN_MANAGER);
        bool coop_map = manager != 0 && Coop_Selected();
        bool hosting = manager != 0 && (int)TF_Read_Dword(manager + TF_LAN_STATE) == TF_LAN_HOSTING;
        bool coop = coop_map && hosting;
        TF_Lan_Lobby_Hide_Rules(coop_map, CreditsOpen, TechOpen);
        TF_Lan_Lobby_Lock_Pickers();
        TF_Lan_Lobby_Briefing(coop_map ? Briefing : NULL);
        if (TF_Lan_Lobby_Open()) {
            CoopMatch = coop_map;
        } else if (manager == 0 || TF_Lan_Screen_Open()) {
            CoopMatch = false;
        }
        if (hosting && TF_Lan_Lobby_Open()) {
            Retry_Launch(manager);
        }
        if (coop) {
            Open_Coop_Seats(manager);
        }
        bool full = coop && Lock_Lobby(manager);
        Start_Teams_Above(!coop ? 1 : full ? 0 : 127);
    }

} // namespace

const char* TF_Lan_Map_Name(void)
{
    SIZE_T manager = TF_Read_Dword(TF_LAN_MANAGER);
    SIZE_T text_at = 0;
    if (manager != 0 && (int)TF_Read_Dword(manager + TF_LAN_STATE) == TF_LAN_JOINED) {
        text_at = manager + TF_LAN_GAME_MAP;
    } else if (manager != 0) {
        SIZE_T map = TF_Read_Dword(manager + TF_LAN_MAP);
        text_at = map == 0 ? 0 : map + TF_LAN_MAP_NAME;
    }
    if (text_at == 0 || !TF_Readable((const void*)text_at, sizeof(MsvcString))) {
        return NULL;
    }
    const MsvcString* text = (const MsvcString*)text_at;
    const char* name = TF_String_Chars(text);
    return text->size < 128 && TF_Readable(name, text->size + 1) ? name : NULL;
}

bool TF_Lobby_Coop_Map(const char* name)
{
    char path[MAX_PATH];
    return Map_File(name, path, sizeof(path)) && Coop_Flag(path);
}

void TF_Coop_Match_Forget(void)
{
    CoopMatch = false;
}

const wchar_t* TF_Coop_Match_Title(void)
{
    return CoopMatch && MapIsCoop && Title[0] != 0 ? Title : NULL;
}

const wchar_t* TF_Coop_Match_Briefing(const wchar_t** title)
{
    if (!CoopMatch || !MapIsCoop || Briefing[0] == 0) {
        return NULL;
    }
    *title = Title;
    return Briefing;
}

bool TF_Lan_Coop_Selected(bool* sides_set)
{
    bool coop = Coop_Selected();
    *sides_set = coop && SidesSet;
    return coop;
}

void TF_Coop_Lobby_Start(void)
{
    if (LobbyTimer != 0 || !Stock_Bytes(SEND_LOBBY, SEND_LOBBY_STOCK) || !Stock_Bytes(START_TEAMS, START_TEAMS_STOCK)
        || !Stock_Bytes(LAUNCH_MATCH, LAUNCH_MATCH_STOCK) || !Stock_Bytes(OPEN_SEATS, OPEN_SEATS_STOCK)) {
        return;
    }
    LobbyTimer = SetTimer(NULL, 0, LOBBY_POLL_MS, Lobby_Poll);
}
