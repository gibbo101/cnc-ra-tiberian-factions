/*
**	The skirmish music and jukebox hooks inside ClientG.exe 1.153.745903, described in
**	docs/skirmish-music.md.
*/
#include "function.h"
#include "tf_music.h"
#include "tf_launcher.h"
#include "tf_music_import.h"
#include "tf_settings.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

const SIZE_T AMBIENT_FIND_CALL = 0x169D018;
const SIZE_T MUSIC_FIND = 0xE92A90;
const SIZE_T LOBBY_FACTION = 0x20E0CF8;
const char SKIRMISH_EVENT[] = "_MUS_RA_MULTIPLAYER_MODE";
const size_t PREFIX_LENGTH = 3;
const DWORD FALLBACK_MS = 5000;
const DWORD LOAD_GAP_MS = 3000;
const char* const MUSIC_PROBES[TF_MUSIC_FAMILIES] = {"\\Data\\AUDIO\\MUSIC\\TS_MUS_VALVES.WAV",
                                                     "\\Data\\AUDIO\\MUSIC\\RA2_MUS_GRINDER.WAV"};
const char* const EXPANSION_PROBES[TF_MUSIC_FAMILIES] = {"\\Data\\AUDIO\\MUSIC\\TS_MUS_ELUSIVE.WAV",
                                                         "\\Data\\AUDIO\\MUSIC\\RA2_MUS_BRAIN_FREEZE.WAV"};
const char* const BASE_SUFFIXES[TF_MUSIC_FAMILIES] = {"_TSB", "_RA2B"};
const char* const FACTION_KEYS[] = {"ALLIES", "SOVIETS", "GDI", "NOD", "TSGDI", "TSNOD"};
const SIZE_T CLIENT_SESSION = 0x110F6E0;
const DWORD SESSION_INSTANCE = 0x44;
volatile LONG ResolvedHouse = HOUSE_NONE;
volatile LONG MusicDeferred = 0;
volatile DWORD RandomServedTick = 0;
char MusicPrefix[PREFIX_LENGTH + 1] = "";
HANDLE FallbackTimer = NULL;
bool Installed = false;

const SIZE_T JUKEBOX_INIT_CALL = 0x15CF40E;
const SIZE_T JUKEBOX_INIT = 0xEA3530;
const SIZE_T JUKEBOX_TRACKS_BEGIN = 0x2038734;
const SIZE_T JUKEBOX_TRACKS_END = 0x2038738;
const size_t JUKEBOX_TRACK_SIZE = 0x5C;
const DWORD JUKEBOX_TRACK_STRINGS[] = {0x00, 0x1C, 0x34};
const DWORD JUKEBOX_TRACK_FILE = 0x1C;
const SIZE_T CLIENT_FREE = 0x950B20;

const SIZE_T MUSIC_MANAGER = 0x5FD430;
const SIZE_T MUSIC_PLAY = 0xE93FF0;
typedef void*(__thiscall* MusicFindFn)(void* manager, const MsvcString* name);
typedef void*(__cdecl* MusicManagerFn)(void);
typedef void(__thiscall* MusicPlayFn)(void* manager, void* event, int category, int, int, int loop, int, int, int, int);
typedef bool(__thiscall* JukeboxInitFn)(void* manager, bool start);
typedef void(__cdecl* ClientFreeFn)(void* block);
typedef void*(__cdecl* ClientSessionFn)(void);
typedef void*(__thiscall* SessionInstanceFn)(void* session);

/*
**	The full path of Documents/CnCRemastered/tf_music.ini; false without a user profile.
*/
bool Settings_Path(char* path, size_t size)
{
    return TF_Documents_Path("tf_music.ini", path, size);
}

/*
**	A folder path made absolute, with backslashes and no trailing separator, for comparing two paths.
*/
void Normal_Folder(const char* folder, char* out, DWORD size)
{
    DWORD length = GetFullPathNameA(folder, size, out, NULL);
    out[length < size ? length : 0] = 0;
    for (char* c = out; *c != 0; c++) {
        *c = *c == '/' ? '\\' : *c;
    }
    for (length = (DWORD)strlen(out); length > 0 && out[length - 1] == '\\'; length--) {
        out[length - 1] = 0;
    }
}

/*
**	True when a loaded mod other than this one holds `file`, a path under a mod's folder.
*/
bool Other_Mod_Has(const char* file)
{
    char own[MAX_PATH];
    char folder[MAX_PATH];
    TF_Own_Mod_Folder(folder, sizeof(folder));
    Normal_Folder(folder, own, sizeof(own));
    const MsvcString* roots = NULL;
    int count = TF_Mod_Roots(&roots);
    for (const MsvcString* root = roots; root < roots + count; root++) {
        char path[MAX_PATH];
        snprintf(folder, sizeof(folder), "%.*s", (int)root->size, TF_String_Chars(root));
        Normal_Folder(folder, path, sizeof(path));
        if (own[0] != 0 && _stricmp(path, own) == 0) {
            continue;
        }
        strncat(path, file, sizeof(path) - strlen(path) - 1);
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            return true;
        }
    }
    return false;
}

void Play_Skirmish_Music(const char* prefix);
bool House_Playlist_Differs(int a, int b);

} // namespace

bool TF_Music_Present(int family)
{
    return family >= 0 && family < TF_MUSIC_FAMILIES
           && (TF_Music_Loaded(family) || Other_Mod_Has(MUSIC_PROBES[family]));
}

bool TF_Music_Expansion_Present(int family)
{
    return family >= 0 && family < TF_MUSIC_FAMILIES
           && (TF_Music_Expansion_Loaded(family) || Other_Mod_Has(EXPANSION_PROBES[family]));
}

void TF_Music_Choice(const char* faction, char* value, DWORD size)
{
    snprintf(value, size, "MIX");
    char path[MAX_PATH];
    if (!Settings_Path(path, sizeof(path))) {
        return;
    }
    GetPrivateProfileStringA("Music", faction, "MIX", value, size, path);
    char* end = strchr(value, ';');
    end = (end != NULL) ? end : value + strlen(value);
    while (end > value && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
}

void TF_Music_Match_Launched(void)
{
    InterlockedExchange(&MusicDeferred, 0);
    InterlockedExchange(&ResolvedHouse, HOUSE_NONE);
    RandomServedTick = 0;
}

void TF_Music_Lobby_Shown(void)
{
    void* session = Installed ? ((ClientSessionFn)CLIENT_SESSION)() : NULL;
    if (session != NULL && ((SessionInstanceFn)(*(void***)session)[SESSION_INSTANCE / 4])(session) == NULL) {
        TF_Music_Match_Launched();
    }
}

void TF_Music_Resolve_House(int house)
{
    int previous = (int)InterlockedExchange(&ResolvedHouse, house);
    if (InterlockedExchange(&MusicDeferred, 0) != 0) {
        Play_Skirmish_Music(MusicPrefix);
    } else if (previous != HOUSE_NONE && RandomServedTick != 0 && GetTickCount() - RandomServedTick < LOAD_GAP_MS
               && House_Playlist_Differs(previous, house)) {
        Play_Skirmish_Music(MusicPrefix);
    }
}

void TF_Music_Set_Choice(const char* faction, const char* choice)
{
    char path[MAX_PATH];
    if (Settings_Path(path, sizeof(path))) {
        WritePrivateProfileStringA("Music", faction, _stricmp(choice, "MIX") == 0 ? NULL : choice, path);
    }
}

namespace {

/*
**	The TF playlists in MUSICEVENTS.XML and the imported soundtracks each plays (scripts/musicevents_build.py).
*/
const struct
{
    const char* Name;
    bool Plays[TF_MUSIC_FAMILIES];
} PLAYLISTS[] = {{"RA", {false, false}},
                 {"TD", {false, false}},
                 {"TS", {true, false}},
                 {"RA2", {false, true}},
                 {"MIX", {true, false}},
                 {"MIXRA2", {false, true}},
                 {"MIXALL", {true, true}}};

/*
**	The TF playlist a soundtrack choice (RA, TD, TS, RA2 or MIX) asks for, given which imported soundtracks are
**	there; a choice needing a missing soundtrack gets MIX, and NULL keeps the stock rotation.
*/
const char* Playlist_For(const char* choice, bool ts, bool ra2)
{
    if (_stricmp(choice, "RA") == 0) {
        return "RA";
    }
    if (_stricmp(choice, "TD") == 0) {
        return "TD";
    }
    if (_stricmp(choice, "TS") == 0 && ts) {
        return "TS";
    }
    if (_stricmp(choice, "RA2") == 0 && ra2) {
        return "RA2";
    }
    return ts && ra2 ? "MIXALL" : ts ? "MIX" : ra2 ? "MIXRA2" : NULL;
}

/*
**	The TF playlist a faction key's choice plays (MIX for a NULL key), without the expansion of each soundtrack whose
**	expansion isn't there; false keeps the stock rotation.
*/
bool Faction_Playlist(const char* key, char* name, size_t size)
{
    char choice[16] = "MIX";
    if (key != NULL) {
        TF_Music_Choice(key, choice, sizeof(choice));
    }
    const char* playlist = Playlist_For(choice, TF_Music_Present(TF_MUSIC_TS), TF_Music_Present(TF_MUSIC_RA2));
    for (size_t i = 0; playlist != NULL && i < ARRAY_SIZE(PLAYLISTS); i++) {
        if (strcmp(PLAYLISTS[i].Name, playlist) != 0) {
            continue;
        }
        snprintf(name, size, "%s", playlist);
        for (int family = 0; family < TF_MUSIC_FAMILIES; family++) {
            if (PLAYLISTS[i].Plays[family] && !TF_Music_Expansion_Present(family)) {
                strncat(name, BASE_SUFFIXES[family], size - strlen(name) - 1);
            }
        }
        return true;
    }
    return false;
}

/*
**	True when a Random pick's music depends on its house: the factions' choices play different lists.
*/
bool Random_Music_Varies(void)
{
    char first[32];
    bool has_first = Faction_Playlist(FACTION_KEYS[0], first, sizeof(first));
    for (size_t i = 1; i < ARRAY_SIZE(FACTION_KEYS); i++) {
        char name[32];
        bool has = Faction_Playlist(FACTION_KEYS[i], name, sizeof(name));
        if (has != has_first || (has && strcmp(name, first) != 0)) {
            return true;
        }
    }
    return false;
}

/*
**	True when two houses' music choices play different lists.
*/
bool House_Playlist_Differs(int a, int b)
{
    char first[32];
    char second[32];
    bool has_first = Faction_Playlist(TF_House_Faction_Key(a), first, sizeof(first));
    bool has_second = Faction_Playlist(TF_House_Faction_Key(b), second, sizeof(second));
    return has_first != has_second || (has_first && strcmp(first, second) != 0);
}

/*
**	The faction key whose music this skirmish plays: the lobby pick's, or a Random pick's house once known (any
**	faction's while all play one list, MIX's while unknown).
*/
const char* Skirmish_Faction_Key(void)
{
    int pick = *(const int*)LOBBY_FACTION;
    if (pick != TF_LOBBY_RANDOM) {
        return TF_Faction_Key(pick);
    }
    int house = (int)ResolvedHouse;
    if (house != HOUSE_NONE) {
        return TF_House_Faction_Key(house);
    }
    return Random_Music_Varies() ? NULL : FACTION_KEYS[0];
}

/*
**	The skirmish music event under prefix: the wanted TF playlist's, else the stock event; NULL when neither is found.
*/
void* Find_Skirmish_Event(void* manager, const char* prefix)
{
    char text[64];
    MsvcString name = {};
    *(char**)name.buf = text;
    name.capacity = sizeof(text) - 1;
    char playlist[32];
    if (Faction_Playlist(Skirmish_Faction_Key(), playlist, sizeof(playlist))) {
        name.size = (unsigned)snprintf(text, sizeof(text), "%.3s_TF_MUS_%s", prefix, playlist);
        void* event = ((MusicFindFn)MUSIC_FIND)(manager, &name);
        if (event != NULL) {
            return event;
        }
    }
    name.size = (unsigned)snprintf(text, sizeof(text), "%.3s%s", prefix, SKIRMISH_EVENT);
    return ((MusicFindFn)MUSIC_FIND)(manager, &name);
}

/*
**	Starts the skirmish music under prefix the way the ambient music does.
*/
void Play_Skirmish_Music(const char* prefix)
{
    void* manager = ((MusicManagerFn)MUSIC_MANAGER)();
    void* event = manager != NULL ? Find_Skirmish_Event(manager, prefix) : NULL;
    if (event != NULL) {
        ((MusicPlayFn)MUSIC_PLAY)(manager, event, 2, 0, 0, -1, 0, 0, 0, 0);
    }
}

/*
**	Plays a waiting Random pick's music when its house hasn't arrived in time, as MIX's choice.
*/
VOID CALLBACK Fallback_Play(PVOID, BOOLEAN)
{
    if (InterlockedExchange(&MusicDeferred, 0) != 0) {
        Play_Skirmish_Music(MusicPrefix);
    }
}

/*
**	Stands in for the music manager's find-by-name at the ambient-music call. A Random pick whose house is unknown
**	gets no event, and the house's arrival, or a timer, plays it (docs/skirmish-music.md).
*/
void* __fastcall Ambient_Find(void* manager, void*, const MsvcString* name)
{
    const char* chars = TF_String_Chars(name);
    if (name->size != PREFIX_LENGTH + sizeof(SKIRMISH_EVENT) - 1
        || _stricmp(chars + PREFIX_LENGTH, SKIRMISH_EVENT) != 0) {
        return ((MusicFindFn)MUSIC_FIND)(manager, name);
    }
    memcpy(MusicPrefix, chars, PREFIX_LENGTH);
    if (*(const int*)LOBBY_FACTION == TF_LOBBY_RANDOM && (int)ResolvedHouse == HOUSE_NONE && Random_Music_Varies()) {
        if (FallbackTimer != NULL) {
            DeleteTimerQueueTimer(NULL, FallbackTimer, NULL);
            FallbackTimer = NULL;
        }
        // Trap: the second exchange takes the wait back only if the house's arrival hasn't, or both would play.
        if (InterlockedExchange(&MusicDeferred, 1) == 0
            && ((int)ResolvedHouse == HOUSE_NONE || InterlockedExchange(&MusicDeferred, 0) == 0)) {
            CreateTimerQueueTimer(&FallbackTimer, NULL, Fallback_Play, NULL, FALLBACK_MS, 0, WT_EXECUTEONLYONCE);
            return NULL;
        }
    }
    InterlockedExchange(&MusicDeferred, 0);
    RandomServedTick = *(const int*)LOBBY_FACTION == TF_LOBBY_RANDOM ? GetTickCount() : 0;
    return Find_Skirmish_Event(manager, chars);
}

/*
**	True when a parsed jukebox track is an imported one whose game or expansion no loaded mod supplies.
*/
bool Track_Missing(const char* file)
{
    bool expansion = false;
    int family = TF_Music_Track_Family(file, &expansion);
    return family >= 0 && !(expansion ? TF_Music_Expansion_Present(family) : TF_Music_Present(family));
}

/*
**	The jukebox manager's setup, after dropping the imported tracks no loaded mod supplies from the parsed list;
**	never after setup, which must see the same length (docs/skirmish-music.md).
*/
bool __fastcall Jukebox_Init(void* manager, void*, bool start)
{
    bool all = true;
    for (int family = 0; family < TF_MUSIC_FAMILIES; family++) {
        all &= TF_Music_Expansion_Present(family) && TF_Music_Present(family);
    }
    if (!all) {
        char* begin = *(char**)JUKEBOX_TRACKS_BEGIN;
        char* end = *(char**)JUKEBOX_TRACKS_END;
        char* kept = begin;
        for (char* track = begin; track != NULL && track < end; track += JUKEBOX_TRACK_SIZE) {
            if (Track_Missing(TF_String_Chars((const MsvcString*)(track + JUKEBOX_TRACK_FILE)))) {
                for (size_t i = 0; i < ARRAY_SIZE(JUKEBOX_TRACK_STRINGS); i++) {
                    MsvcString* text = (MsvcString*)(track + JUKEBOX_TRACK_STRINGS[i]);
                    if (text->capacity >= 16) {
                        ((ClientFreeFn)CLIENT_FREE)(*(void**)text->buf);
                    }
                }
                continue;
            }
            if (kept != track) {
                memmove(kept, track, JUKEBOX_TRACK_SIZE);
            }
            kept += JUKEBOX_TRACK_SIZE;
        }
        if (begin != NULL) {
            *(char**)JUKEBOX_TRACKS_END = kept;
        }
    }
    return ((JukeboxInitFn)JUKEBOX_INIT)(manager, start);
}

} // namespace

const char* TF_Music_Install(void)
{
    TF_Music_Place(true);
    if (!TF_Call_Ready(AMBIENT_FIND_CALL, MUSIC_FIND) || !TF_Call_Ready(JUKEBOX_INIT_CALL, JUKEBOX_INIT)) {
        return "music: launcher calls not as expected, left alone";
    }
    Installed = TF_Redirect_Call(AMBIENT_FIND_CALL, (SIZE_T)&Ambient_Find)
                && TF_Redirect_Call(JUKEBOX_INIT_CALL, (SIZE_T)&Jukebox_Init);
    return Installed ? "music installed" : "music: write failed";
}
