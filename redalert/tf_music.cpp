/*
**	The skirmish and mission music and jukebox hooks inside ClientG.exe 1.153.745903, described in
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
const char* const MISSION_EVENTS[] = {"_MUS_RA_CAMPAIGN", "_MUS_RA_EXPANSIONS"};
const size_t PREFIX_LENGTH = 3;
const DWORD FALLBACK_MS = 5000;
const DWORD REPLAY_DELAY_MS = 250;
const DWORD STALE_MS = 10000;
const char* const MUSIC_PROBES[TF_MUSIC_FAMILIES] = {"\\Data\\AUDIO\\MUSIC\\TS_MUS_VALVES.WAV",
                                                     "\\Data\\AUDIO\\MUSIC\\RA2_MUS_GRINDER.WAV"};
const char* const EXPANSION_PROBES[TF_MUSIC_FAMILIES] = {"\\Data\\AUDIO\\MUSIC\\TS_MUS_ELUSIVE.WAV",
                                                         "\\Data\\AUDIO\\MUSIC\\RA2_MUS_BRAIN_FREEZE.WAV"};
const char* const BASE_SUFFIXES[TF_MUSIC_FAMILIES] = {"_TSB", "_RA2B"};
const SIZE_T CLIENT_SESSION = 0x110F6E0;
const DWORD SESSION_INSTANCE = 0x44;
volatile LONG ResolvedHouse = HOUSE_NONE;
volatile LONG InMission = 0; // a single-player mission's side is its house's, never the lobby pick's
const char* volatile MissionEvent = MISSION_EVENTS[0]; // the one the launcher last asked for
volatile LONG WaitDue = 0;
const char* volatile ServedKey = NULL;
volatile LONG ServedTick = 0;
volatile LONG HouseLate = 0;
DWORD ReplayDue = 0;
char MusicPrefix[PREFIX_LENGTH + 1] = "";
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

void Play_Skirmish_Music(const char* prefix, const char* key);
bool Keys_Play_Different_Lists(const char* a, const char* b);
const char* Skirmish_Faction_Key(void);

/*
**	A nonzero stamp of a GetTickCount time.
*/
LONG Stamp(DWORD now)
{
    return now != 0 ? (LONG)now : 1;
}

/*
**	True when stamp is set and under STALE_MS old at now.
*/
bool Fresh(LONG stamp, DWORD now)
{
    return stamp != 0 && (LONG)(now - (DWORD)stamp) < (LONG)STALE_MS;
}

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
    InterlockedExchange(&WaitDue, 0);
    InterlockedExchange(&ResolvedHouse, HOUSE_NONE);
    InterlockedExchange(&InMission, 0);
    InterlockedExchange(&ServedTick, 0);
    InterlockedExchange(&HouseLate, 0);
    ReplayDue = 0;
}

void TF_Music_Lobby_Shown(void)
{
    void* session = Installed ? ((ClientSessionFn)CLIENT_SESSION)() : NULL;
    if (session != NULL && ((SessionInstanceFn)(*(void***)session)[SESSION_INSTANCE / 4])(session) == NULL) {
        TF_Music_Match_Launched();
    }
}

void TF_Music_Resolve_House(int house, bool mission)
{
    InterlockedExchange(&InMission, mission ? 1 : 0);
    InterlockedExchange(&ResolvedHouse, house);
    if (InterlockedExchange(&WaitDue, 0) != 0) {
        Play_Skirmish_Music(MusicPrefix, Skirmish_Faction_Key());
    } else if (Fresh(ServedTick, GetTickCount())) {
        ReplayDue = (DWORD)Stamp(GetTickCount() + REPLAY_DELAY_MS);
    }
}

void TF_Music_Launcher_Tick(void)
{
    DWORD now = GetTickCount();
    if (ReplayDue != 0 && (LONG)(now - ReplayDue) >= 0) {
        ReplayDue = 0;
        const char* key = Skirmish_Faction_Key();
        if (Fresh(InterlockedExchange(&ServedTick, 0), now) && Keys_Play_Different_Lists(ServedKey, key)) {
            Play_Skirmish_Music(MusicPrefix, key);
        }
    }
    LONG due = WaitDue;
    if (due == 0 || (LONG)(now - (DWORD)due) < 0 || InterlockedCompareExchange(&WaitDue, 0, due) != due) {
        return;
    }
    if (Fresh(due, now)) {
        InterlockedExchange(&HouseLate, 1);
        const char* key = Skirmish_Faction_Key();
        ServedKey = key;
        InterlockedExchange(&ServedTick, Stamp(now));
        Play_Skirmish_Music(MusicPrefix, key);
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
**	expansion isn't there; false keeps the stock rotation. In a mission MIX keeps the mission's own music.
*/
bool Faction_Playlist(const char* key, char* name, size_t size)
{
    char choice[16] = "MIX";
    if (key != NULL) {
        TF_Music_Choice(key, choice, sizeof(choice));
    }
    const char* playlist = Playlist_For(choice, TF_Music_Present(TF_MUSIC_TS), TF_Music_Present(TF_MUSIC_RA2));
    if (InMission != 0 && playlist != NULL && strncmp(playlist, "MIX", 3) == 0) {
        return false;
    }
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
**	True when two faction keys' music choices play different lists (a NULL key plays MIX's).
*/
bool Keys_Play_Different_Lists(const char* a, const char* b)
{
    char first[32];
    char second[32];
    bool has_first = Faction_Playlist(a, first, sizeof(first));
    bool has_second = Faction_Playlist(b, second, sizeof(second));
    return has_first != has_second || (has_first && strcmp(first, second) != 0);
}

/*
**	True when a Random pick's music depends on its house: the lobby factions' choices play different lists. When
**	they don't, shared (if given) takes a faction key that plays the common list.
*/
bool Random_Music_Varies(const char** shared)
{
    const char* first = NULL;
    for (int pick = 0; pick < TF_LOBBY_RANDOM; pick++) {
        const char* key = TF_Faction_Key(pick);
        if (key == NULL) {
            continue;
        }
        if (first == NULL) {
            first = key;
        } else if (Keys_Play_Different_Lists(first, key)) {
            return true;
        }
    }
    if (shared != NULL) {
        *shared = first;
    }
    return false;
}

/*
**	The faction key whose music this match plays: the lobby pick's, or the house's of a Random pick or a mission once
**	known (any faction's while all play one list, MIX's while unknown).
*/
const char* Skirmish_Faction_Key(void)
{
    int pick = *(const int*)LOBBY_FACTION;
    if (pick != TF_LOBBY_RANDOM && InMission == 0) {
        return TF_Faction_Key(pick);
    }
    int house = (int)ResolvedHouse;
    if (house != HOUSE_NONE) {
        return TF_House_Faction_Key(house);
    }
    const char* shared = NULL;
    return Random_Music_Varies(&shared) ? NULL : shared;
}

/*
**	The music event under prefix: key's TF playlist, else the skirmish's or mission's stock event; NULL when neither
**	is found.
*/
void* Find_Skirmish_Event(void* manager, const char* prefix, const char* key)
{
    char text[64];
    MsvcString name = {};
    *(char**)name.buf = text;
    name.capacity = sizeof(text) - 1;
    char playlist[32];
    if (Faction_Playlist(key, playlist, sizeof(playlist))) {
        name.size = (unsigned)snprintf(text, sizeof(text), "%.3s_TF_MUS_%s", prefix, playlist);
        void* event = ((MusicFindFn)MUSIC_FIND)(manager, &name);
        if (event != NULL) {
            return event;
        }
    }
    const char* stock = InMission != 0 ? MissionEvent : SKIRMISH_EVENT;
    name.size = (unsigned)snprintf(text, sizeof(text), "%.3s%s", prefix, stock);
    return ((MusicFindFn)MUSIC_FIND)(manager, &name);
}

/*
**	Starts key's skirmish music under prefix the way the ambient music does.
*/
void Play_Skirmish_Music(const char* prefix, const char* key)
{
    void* manager = ((MusicManagerFn)MUSIC_MANAGER)();
    void* event = manager != NULL ? Find_Skirmish_Event(manager, prefix, key) : NULL;
    if (event != NULL) {
        ((MusicPlayFn)MUSIC_PLAY)(manager, event, 2, 0, 0, -1, 0, 0, 0, 0);
    }
}

/*
**	The single-player mission event a name past its prefix, `size` long with it, asks for, else NULL.
*/
const char* Mission_Event(const char* event, size_t size)
{
    for (const char* mission : MISSION_EVENTS) {
        if (size == PREFIX_LENGTH + strlen(mission) && _stricmp(event, mission) == 0) {
            return mission;
        }
    }
    return NULL;
}

/*
**	Stands in for the music manager's find-by-name at the ambient-music call. A Random pick or a mission whose house is
**	unknown gets no event, and the house's arrival, or its lateness, plays it (docs/skirmish-music.md).
*/
void* __fastcall Ambient_Find(void* manager, void*, const MsvcString* name)
{
    const char* chars = TF_String_Chars(name);
    const char* mission = name->size > PREFIX_LENGTH ? Mission_Event(chars + PREFIX_LENGTH, name->size) : NULL;
    if (mission == NULL
        && (name->size != PREFIX_LENGTH + sizeof(SKIRMISH_EVENT) - 1
            || _stricmp(chars + PREFIX_LENGTH, SKIRMISH_EVENT) != 0)) {
        return ((MusicFindFn)MUSIC_FIND)(manager, name);
    }
    if (mission != NULL) {
        MissionEvent = mission;
    }
    InterlockedExchange(&InMission, mission != NULL ? 1 : 0);
    memcpy(MusicPrefix, chars, PREFIX_LENGTH);
    bool random = InMission != 0 || *(const int*)LOBBY_FACTION == TF_LOBBY_RANDOM;
    DWORD now = GetTickCount();
    if (random && (int)ResolvedHouse == HOUSE_NONE && HouseLate == 0 && Random_Music_Varies(NULL)) {
        LONG old = WaitDue;
        if (old != 0 && !Fresh(old, now)) {
            InterlockedCompareExchange(&WaitDue, 0, old);
        }
        // Trap: a wait the house's arrival or the fallback takes is theirs to play; serving it here too plays twice.
        if (InterlockedExchange(&WaitDue, Stamp(now + FALLBACK_MS)) == 0) {
            if ((int)ResolvedHouse == HOUSE_NONE || InterlockedExchange(&WaitDue, 0) == 0) {
                return NULL;
            }
        } else if (InterlockedExchange(&WaitDue, 0) == 0) {
            return NULL;
        }
    }
    InterlockedExchange(&WaitDue, 0);
    const char* key = Skirmish_Faction_Key();
    ServedKey = key;
    InterlockedExchange(&ServedTick, Stamp(now));
    return Find_Skirmish_Event(manager, chars, key);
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
