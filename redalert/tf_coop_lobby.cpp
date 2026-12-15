/*
**	Co-op maps in the LAN lobby, inside ClientG.exe 1.153.745903: while the host has a co-op map selected, each human
**	shows their seat's side, team 1 and colour, other picks are undone, and one team may start
**	(docs/coop-missions-design.md).
*/
#include "function.h"
#include "tf_coop_lobby.h"
#include "tf_launcher.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <windows.h>

namespace
{

    const SIZE_T LAN_MANAGER = 0x1FA8874; // LANMultiplayerManagerClass*
    const DWORD LAN_MAP = 0x220;          // the selected map's data; its name is an MsvcString at +0x1C
    const DWORD LAN_MAP_NAME = 0x1C;
    const DWORD LAN_STATE = 0x224; // 3 while this machine hosts
    const int LAN_HOSTING = 3;
    const DWORD LAN_PLAYERS = 0x1F0; // the player records, begin and end
    const DWORD RECORD = 0xA8;
    const DWORD RECORD_TEAM = 0x50;
    const DWORD RECORD_FACTION = 0x54; // the picker row: HousesType + 2
    const DWORD RECORD_IS_AI = 0x5C;
    const DWORD RECORD_COLOUR = 0x68;
    const int MAX_RECORDS = 16;
    const int COLOURS = 8;

    // The manager's send of the lobby to every player; (1, 0, 0) sends it without unreadying the joiners.
    const SIZE_T SEND_LOBBY = 0x79F6A0;
    const unsigned char SEND_LOBBY_STOCK[] =
        {0x55, 0x8B, 0xEC, 0x51, 0x57, 0x8B, 0xF9, 0x83, 0xBF, 0x24, 0x02, 0x00, 0x00, 0x03};
    typedef void(__thiscall* SendLobbyFn)(void* manager, int send, int unready, int unused);

    // Each Multi house's lobby colour, from Red Alert's house table: Multi1 yellow, Multi2 cyan, Multi3 red and on.
    const int SEAT_COLOUR[8] = {0, 1, 2, 3, 4, 6, 5, 7};
    const int ALLIES_ROW = HOUSE_ENGLAND + 2;
    const int SOVIET_ROW = HOUSE_USSR + 2;
    const UINT LOBBY_POLL_MS = 250;

    // The lobby screen enables Start only when the players use more than one team: `cmp ebx, 1` before a `jg`.
    const SIZE_T START_TEAMS = 0x68DCB6;
    const unsigned char START_TEAMS_STOCK[] = {0x83, 0xFB, 0x01, 0x7F, 0x09};

    UINT_PTR LobbyTimer = 0;
    char MapName[64];
    bool MapIsCoop = false;
    int SeatRow[8]; // each seat's picker row, -1 when its map leaves the side open

    // True when `len` bytes at `at` are committed, readable memory.
    bool Readable(SIZE_T at, SIZE_T len)
    {
        MEMORY_BASIC_INFORMATION mbi;
        if (at < 0x10000 || VirtualQuery((LPCVOID)at, &mbi, sizeof(mbi)) != sizeof(mbi) || mbi.State != MEM_COMMIT
            || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
            return false;
        }
        return at + len <= (SIZE_T)mbi.BaseAddress + mbi.RegionSize;
    }

    DWORD Read_Dword(SIZE_T at)
    {
        return Readable(at, 4) ? *(DWORD*)at : 0;
    }

    // The picker row of the side a seat's Allies= line joins: the side of the first map house it names.
    int Seat_Row(const char* path, int seat)
    {
        static const char* const allied[] = {"Spain", "Greece", "England", "Germany", "France", "Turkey", "GoodGuy"};
        static const char* const soviet[] = {"USSR", "Ukraine", "BadGuy"};
        char section[8];
        char allies[256];
        snprintf(section, sizeof(section), "Multi%d", seat + 1);
        GetPrivateProfileStringA(section, "Allies", "", allies, sizeof(allies), path);
        for (char* name = strtok(allies, ", "); name != NULL; name = strtok(NULL, ", ")) {
            for (const char* house : allied) {
                if (_stricmp(name, house) == 0) {
                    return ALLIES_ROW;
                }
            }
            for (const char* house : soviet) {
                if (_stricmp(name, house) == 0) {
                    return SOVIET_ROW;
                }
            }
        }
        return -1;
    }

    // Reads whether the selected map is a co-op map, and its seats' sides, from the host's copy of its file.
    void Read_Map(const char* name)
    {
        strncpy(MapName, name, sizeof(MapName) - 1);
        MapName[sizeof(MapName) - 1] = 0;
        MapIsCoop = false;
        const char* home = getenv("USERPROFILE");
        if (home == NULL || strpbrk(name, "/\\:.") != NULL) {
            return;
        }
        static const char* const folders[] = {"Local_Custom_Maps", "Custom_Maps"};
        for (const char* folder : folders) {
            char path[MAX_PATH];
            snprintf(path, sizeof(path), "%s\\Documents\\CnCRemastered\\%s\\Red_Alert\\%s.mpr", home, folder, name);
            if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
                continue;
            }
            char flag[8];
            GetPrivateProfileStringA("Basic", "IsCoopMode", "no", flag, sizeof(flag), path);
            MapIsCoop = flag[0] == 'y' || flag[0] == 'Y' || flag[0] == '1' || flag[0] == 't' || flag[0] == 'T';
            for (int seat = 0; seat < 8; seat++) {
                SeatRow[seat] = Seat_Row(path, seat);
            }
            return;
        }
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

    // Gives each human the seat's side, team 1 and colour, moves an AI off a seat's colour, and resends the lobby
    // when anything changed.
    void Lock_Lobby(SIZE_T manager)
    {
        SIZE_T begin = Read_Dword(manager + LAN_PLAYERS);
        SIZE_T end = Read_Dword(manager + LAN_PLAYERS + 4);
        int count = end > begin ? (int)((end - begin) / RECORD) : 0;
        if (count == 0 || count > MAX_RECORDS || !Readable(begin, (SIZE_T)count * RECORD)) {
            return;
        }
        bool changed = false;
        unsigned used = 0;
        int seat = 0;
        for (int i = 0; i < count; i++) {
            SIZE_T record = begin + i * RECORD;
            if (*(unsigned char*)(record + RECORD_IS_AI) != 0 || seat >= 8) {
                continue;
            }
            changed |= Set_Field(record, RECORD_COLOUR, SEAT_COLOUR[seat]);
            changed |= Set_Field(record, RECORD_TEAM, 0);
            if (SeatRow[seat] >= 0) {
                changed |= Set_Field(record, RECORD_FACTION, SeatRow[seat]);
            }
            used |= 1u << SEAT_COLOUR[seat];
            seat++;
        }
        for (int i = 0; i < count; i++) {
            SIZE_T record = begin + i * RECORD;
            int colour = *(int*)(record + RECORD_COLOUR);
            bool ai = *(unsigned char*)(record + RECORD_IS_AI) != 0;
            if (!ai || colour < 0 || colour >= COLOURS) {
                continue;
            }
            if ((used & (1u << colour)) != 0) {
                int free_colour = 0;
                while (free_colour < COLOURS - 1 && (used & (1u << free_colour)) != 0) {
                    free_colour++;
                }
                changed |= Set_Field(record, RECORD_COLOUR, free_colour);
                colour = free_colour;
            }
            used |= 1u << colour;
        }
        if (changed) {
            ((SendLobbyFn)SEND_LOBBY)((void*)manager, 1, 0, 0);
        }
    }

    // Lets the lobby screen start a co-op map whose players all share one team, and only then.
    void Allow_One_Team(bool allow)
    {
        unsigned char least = allow ? 0 : 1;
        if (*(unsigned char*)(START_TEAMS + 2) != least) {
            TF_Write_Own_Code(START_TEAMS + 2, &least, 1);
        }
    }

    // True while this machine hosts the LAN lobby with a co-op map selected.
    bool Hosting_Coop(SIZE_T manager)
    {
        if (manager == 0 || (int)Read_Dword(manager + LAN_STATE) != LAN_HOSTING) {
            return false;
        }
        SIZE_T map = Read_Dword(manager + LAN_MAP);
        if (map == 0 || !Readable(map + LAN_MAP_NAME, sizeof(MsvcString))) {
            return false;
        }
        const char* name = TF_String_Chars((const MsvcString*)(map + LAN_MAP_NAME));
        if (!Readable((SIZE_T)name, 1)) {
            return false;
        }
        if (strncmp(name, MapName, sizeof(MapName) - 1) != 0) {
            Read_Map(name);
        }
        return MapIsCoop;
    }

    // Runs on the launcher's UI thread, which also draws the lobby: locks a co-op lobby and lets it start.
    void CALLBACK Lobby_Poll(HWND, UINT, UINT_PTR, DWORD)
    {
        SIZE_T manager = Read_Dword(LAN_MANAGER);
        bool coop = Hosting_Coop(manager);
        Allow_One_Team(coop);
        if (coop) {
            Lock_Lobby(manager);
        }
    }

} // namespace

void TF_Coop_Lobby_Start(void)
{
    if (LobbyTimer != 0 || memcmp((const void*)SEND_LOBBY, SEND_LOBBY_STOCK, sizeof(SEND_LOBBY_STOCK)) != 0
        || memcmp((const void*)START_TEAMS, START_TEAMS_STOCK, sizeof(START_TEAMS_STOCK)) != 0) {
        return;
    }
    LobbyTimer = SetTimer(NULL, 0, LOBBY_POLL_MS, Lobby_Poll);
}
