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

#if TF_DEV_BUILD
// A line in tf_music_random.log with the tick it was written at; the first 300 a process writes.
static void TF_Music_Log(const char* format, ...)
{
    static int _lines = 0;
    char path[MAX_PATH];
    if (_lines >= 300 || !TF_Documents_Path("tf_music_random.log", path, sizeof(path))) {
        return;
    }
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    _lines++;
    fprintf(f, "t=%lu ", (unsigned long)GetTickCount());
    va_list args;
    va_start(args, format);
    vfprintf(f, format, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
#endif

namespace {

const SIZE_T AMBIENT_FIND_CALL = 0x169D018;
const SIZE_T MUSIC_FIND = 0xE92A90;
const SIZE_T LOBBY_FACTION = 0x20E0CF8;
const char SKIRMISH_EVENT[] = "_MUS_RA_MULTIPLAYER_MODE";
const size_t PREFIX_LENGTH = 3;
const char* const MUSIC_PROBES[TF_MUSIC_FAMILIES] = {"\\Data\\AUDIO\\MUSIC\\TS_MUS_VALVES.WAV",
                                                     "\\Data\\AUDIO\\MUSIC\\RA2_MUS_GRINDER.WAV"};
const char* const EXPANSION_PROBES[TF_MUSIC_FAMILIES] = {"\\Data\\AUDIO\\MUSIC\\TS_MUS_ELUSIVE.WAV",
                                                         "\\Data\\AUDIO\\MUSIC\\RA2_MUS_BRAIN_FREEZE.WAV"};
const char* const BASE_SUFFIXES[TF_MUSIC_FAMILIES] = {"_TSB", "_RA2B"};
const SIZE_T CLIENT_SESSION = 0x110F6E0;
const DWORD SESSION_INSTANCE = 0x44;
volatile LONG ResolvedHouse = HOUSE_NONE;
const int LOBBY_RANDOM = 42;
volatile LONG MusicDeferred = 0;
char DeferredPrefix[4] = "";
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
typedef void(__thiscall* MusicPlayFn)(void* manager, void* event, int, int, int, int, int, int, int, int);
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

bool Play_Playlist(const char* prefix);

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

void TF_Music_Resolve_House(int house)
{
#if TF_DEV_BUILD
    if (house != (int)ResolvedHouse) {
        TF_Music_Log("resolve house=%d key=%s", house, TF_House_Faction_Key(house) ? TF_House_Faction_Key(house) : "-");
    }
#endif
    InterlockedExchange(&ResolvedHouse, house);
    if (InterlockedExchange(&MusicDeferred, 0) != 0) {
        bool played = Play_Playlist(DeferredPrefix);
#if TF_DEV_BUILD
        TF_Music_Log("deferred music for house=%d played=%d", house, (int)played);
#else
        (void)played;
#endif
    }
}

void TF_Music_Lobby_Shown(void)
{
    void* session = Installed ? ((ClientSessionFn)CLIENT_SESSION)() : NULL;
    if (session != NULL && ((SessionInstanceFn)(*(void***)session)[SESSION_INSTANCE / 4])(session) == NULL) {
#if TF_DEV_BUILD
        if ((int)ResolvedHouse != HOUSE_NONE) {
            TF_Music_Log("lobby shown: forgot house=%d", (int)ResolvedHouse);
        }
#endif
        InterlockedExchange(&ResolvedHouse, HOUSE_NONE);
        InterlockedExchange(&MusicDeferred, 0);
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
**	The TF playlist for this skirmish: the lobby faction's own choice (a Random pick's once the host names its house),
**	MIX when unset, without the expansion of each soundtrack whose expansion isn't there; NULL keeps the stock rotation.
*/
const char* Wanted_Playlist(void)
{
    const char* key = TF_Faction_Key(*(const int*)LOBBY_FACTION);
    if (key == NULL) {
        key = TF_House_Faction_Key((int)ResolvedHouse);
    }
    char choice[16] = "MIX";
    if (key != NULL) {
        TF_Music_Choice(key, choice, sizeof(choice));
    }
    const char* playlist = Playlist_For(choice, TF_Music_Present(TF_MUSIC_TS), TF_Music_Present(TF_MUSIC_RA2));
    static char name[32];
    for (size_t i = 0; playlist != NULL && i < ARRAY_SIZE(PLAYLISTS); i++) {
        if (strcmp(PLAYLISTS[i].Name, playlist) != 0) {
            continue;
        }
        snprintf(name, sizeof(name), "%s", playlist);
        for (int family = 0; family < TF_MUSIC_FAMILIES; family++) {
            if (PLAYLISTS[i].Plays[family] && !TF_Music_Expansion_Present(family)) {
                strncat(name, BASE_SUFFIXES[family], sizeof(name) - strlen(name) - 1);
            }
        }
        return name;
    }
    return NULL;
}

/*
**	True while this player's Random lobby pick waits for the host to name its house.
*/
bool Random_Pick_Pending(void)
{
    return *(const int*)LOBBY_FACTION == LOBBY_RANDOM && (int)ResolvedHouse == HOUSE_NONE;
}

/*
**	Plays the TF playlist under prefix, the way the ambient music starts a skirmish event; false when none is found.
*/
bool Play_Playlist(const char* prefix)
{
    const char* playlist = Wanted_Playlist();
    void* manager = ((MusicManagerFn)MUSIC_MANAGER)();
    if (playlist == NULL || manager == NULL) {
        return false;
    }
    static char text[64];
    snprintf(text, sizeof(text), "%.3s_TF_MUS_%s", prefix, playlist);
    MsvcString ours = {};
    *(char**)ours.buf = text;
    ours.size = (unsigned)strlen(text);
    ours.capacity = sizeof(text) - 1;
    void* event = ((MusicFindFn)MUSIC_FIND)(manager, &ours);
    if (event == NULL) {
        return false;
    }
    ((MusicPlayFn)MUSIC_PLAY)(manager, event, 2, 0, 0, -1, 0, 0, 0, 0);
    return true;
}

/*
**	Stands in for the music manager's find-by-name at the ambient-music call: a skirmish event is swapped for the
**	wanted TF playlist under the same prefix; while a Random pick waits it is none, and the house's arrival plays it.
*/
void* __fastcall Ambient_Find(void* manager, void*, const MsvcString* name)
{
    const char* chars = TF_String_Chars(name);
    if (name->size == PREFIX_LENGTH + sizeof(SKIRMISH_EVENT) - 1
        && _stricmp(chars + PREFIX_LENGTH, SKIRMISH_EVENT) == 0) {
        if (Random_Pick_Pending()) {
            memcpy(DeferredPrefix, chars, 3);
            InterlockedExchange(&MusicDeferred, 1);
            return NULL;
        }
        const char* playlist = Wanted_Playlist();
#if TF_DEV_BUILD
        TF_Music_Log("skirmish lookup %.3s lobby=%d resolved=%d playlist=%s",
                     chars,
                     *(const int*)LOBBY_FACTION,
                     (int)ResolvedHouse,
                     playlist != NULL ? playlist : "stock");
#endif
        if (playlist != NULL) {
            static char text[64];
            snprintf(text, sizeof(text), "%.3s_TF_MUS_%s", chars, playlist);
            MsvcString ours = {};
            *(char**)ours.buf = text;
            ours.size = (unsigned)strlen(text);
            ours.capacity = sizeof(text) - 1;
            void* event = ((MusicFindFn)MUSIC_FIND)(manager, &ours);
            if (event != NULL) {
                return event;
            }
        }
    }
    return ((MusicFindFn)MUSIC_FIND)(manager, name);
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
