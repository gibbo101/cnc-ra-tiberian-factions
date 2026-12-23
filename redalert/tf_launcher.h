#ifndef TF_LAUNCHER_H
#define TF_LAUNCHER_H

#include <windows.h>

/*
**	Patch helpers for code running inside ClientG.exe: write over the launcher's own code,
**	and encode a rel32 jump or call operand.
*/
bool TF_Write_Own_Code(SIZE_T at, const unsigned char* bytes, size_t len);
void TF_Put_Rel32(unsigned char* at, SIZE_T next, SIZE_T target);

/*
**	Reads of ClientG memory that never fault: whether `size` bytes at `at` are committed and readable, and a dword
**	that is 0 when it isn't.
*/
bool TF_Readable(const void* at, size_t size);
DWORD TF_Read_Dword(SIZE_T at);

const int TF_LOBBY_RANDOM = 0x2A; // the lobby's Random faction value

/*
**	An MSVC std::string as ClientG lays it out: inline when capacity is under 16, else a heap pointer
**	in the first four bytes.
*/
struct MsvcString
{
    char buf[16];
    unsigned size;
    unsigned capacity;
};

/*
**	The characters of an MSVC std::string, inline or on the heap.
*/
const char* TF_String_Chars(const MsvcString* s);

/*
**	This session's mod roots as ClientG lists them: their count, with the first in `first`; 0 when unreadable.
*/
int TF_Mod_Roots(const MsvcString** first);

/*
**	This mod's own folder, from the DLL's path; empty when unreadable.
*/
void TF_Own_Mod_Folder(char* out, size_t size);

/*
**	The path of a bundled map's file in this mod's CCDATA, from its official-list entry name; false for any other entry.
*/
bool TF_Bundled_Map_File(const char* entry, char* path, size_t size);

/*
**	A text key's string from the launcher's text table into `out`; false, and `out` empty, for a key it lacks.
*/
bool TF_Launcher_Text(const char* key, wchar_t* out, size_t size);

/*
**	A bundled map's lobby text into `out`: `kind` "MAP" for its name, "DESC" for its briefing and pack's credit;
**	false for any other entry.
*/
bool TF_Bundled_Map_Text(const char* entry, const char* kind, wchar_t* out, size_t size);

/*
**	True when the `call` at `site` in ClientG targets `stock_target`; TF_Redirect_Call then points it
**	at `hook`.
*/
bool TF_Call_Ready(SIZE_T site, SIZE_T stock_target);
bool TF_Redirect_Call(SIZE_T site, SIZE_T hook);

/*
**	Sends mod command 4 with x and y from this launcher's player to the host; false when nothing was sent.
*/
bool TF_Launcher_Send_Mod_Command_4(int x, int y);

/*
**	Installs the mod's launcher hooks; runs once when the launcher loads the DLL. Returns a
**	one-line result for the dev log.
*/
const char* TF_Launcher_Install(void);

/*
**	Takes, and consumes, the map a carrier launch asked for (under a minute old) when this launch is
**	a carrier's, named by its instance map and game type; false otherwise, or when the map isn't there.
*/
bool TF_Launcher_Take_Carrier_Map(char* map, size_t size, const char* launched_map, bool campaign);

/*
**	Hides the LAN lobby's game mode and rules while `hidden`, all but Game Speed and the credits and tech level a
**	co-op map leaves to the lobby; once no longer hidden, shows them again.
*/
void TF_Lan_Lobby_Hide_Rules(bool hidden, bool credits_open, bool tech_open);

/*
**	Greys out the team and faction pickers of the LAN lobby's slots as a co-op map asks; nothing on any other map.
*/
void TF_Lan_Lobby_Lock_Pickers(void);

const int TF_BRIEFING_CHARS = 2048;

/*
**	Shows `text` in the LAN lobby's briefing list in place of the map preview's details; NULL or empty shows the
**	details again.
*/
void TF_Lan_Lobby_Briefing(const wchar_t* text);

/*
**	True while the LAN screen (the Join list) is open.
*/
bool TF_Lan_Screen_Open(void);

/*
**	True while the LAN game lobby is open.
*/
bool TF_Lan_Lobby_Open(void);

/*
**	Ends the lobby's launching state, so its next refresh gives the host's Start and Back buttons back.
*/
void TF_Lan_Lobby_Launch_Ended(void);
#endif
