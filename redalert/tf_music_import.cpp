/*
**	The music import, described in docs/music-import.md: finds the player's Tiberian Sun and Red Alert 2,
**	converts their known themes and keeps them in Documents/CnCRemastered/TF_Music for the mod's music folder.
*/
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0600 // the folder picker's interfaces are declared from Vista on
#include "tf_music_import.h"
#include "tf_launcher.h"
#include "tf_music_codec.h"
#include "tf_music_tracks.h"
#include "tf_settings.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <windows.h>
#include <shobjidl.h>

namespace {

const char* const FAMILY_KEYS[TF_MUSIC_FAMILIES] = {"TS", "RA2"};
const char* const BASE_GAMES[TF_MUSIC_FAMILIES] = {"TS", "RA2"};
const char* const EXPANSIONS[TF_MUSIC_FAMILIES] = {"FS", "YR"};
const char* const MARKERS[TF_MUSIC_FAMILIES] = {"SCORES.MIX", "THEME.MIX"};
const char* const STEAM_FOLDERS[TF_MUSIC_FAMILIES] = {"Command & Conquer Tiberian Sun",
                                                      "Command & Conquer Red Alert II"};
const char* const EA_KEYS[TF_MUSIC_FAMILIES] = {"SOFTWARE\\EA Games\\Command and Conquer Tiberian Sun",
                                                "SOFTWARE\\EA Games\\Command and Conquer Red Alert II"};
const char* const WESTWOOD_KEYS[TF_MUSIC_FAMILIES] = {"SOFTWARE\\Westwood\\Tiberian Sun",
                                                      "SOFTWARE\\Westwood\\Red Alert 2"};
const char MASTER_FOLDER[] = "TF_Music";
const char MANIFEST[] = "TF_Music\\tracks.ini";
const char SETTINGS[] = "tf_music.ini";
const int TRACK_COUNT = (int)(sizeof(TF_MUSIC_TRACKS) / sizeof(TF_MUSIC_TRACKS[0]));
const wchar_t* const PICK_TITLES[TF_MUSIC_FAMILIES] = {L"Where is Tiberian Sun installed? Pick its folder",
                                                       L"Where is Red Alert 2 installed? Pick its folder"};
const GUID FILE_OPEN_DIALOG = {0xDC1C5A9C, 0xE88A, 0x4DDE, {0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7}};

enum ImportResult
{
    RESULT_NONE,
    RESULT_DONE,
    RESULT_UNRECOGNISED,
    RESULT_FAILED
};

bool Searched[TF_MUSIC_FAMILIES];
char Found[TF_MUSIC_FAMILIES][MAX_PATH];
volatile LONG Running[TF_MUSIC_FAMILIES];
volatile LONG Converted[TF_MUSIC_FAMILIES];
volatile LONG Wanted[TF_MUSIC_FAMILIES];
volatile LONG Result[TF_MUSIC_FAMILIES];
volatile LONG Cancelled[TF_MUSIC_FAMILIES];
volatile LONG ImportedKnown[TF_MUSIC_FAMILIES] = {-1, -1};
bool Placed;
bool LoadedAtStart[TF_MUSIC_FAMILIES];
bool ExpansionAtStart[TF_MUSIC_FAMILIES];
SRWLOCK PlaceLock = SRWLOCK_INIT;
volatile LONG Pick[TF_MUSIC_FAMILIES];
HWND volatile PickOwner[TF_MUSIC_FAMILIES];
RECT PickArea[TF_MUSIC_FAMILIES];
volatile bool PickCentred[TF_MUSIC_FAMILIES];
char PickFolder[TF_MUSIC_FAMILIES][MAX_PATH];

int Family_Of(const TfMusicTrack& track)
{
    return (strcmp(track.Game, "TS") == 0 || strcmp(track.Game, "FS") == 0) ? TF_MUSIC_TS : TF_MUSIC_RA2;
}

/*
**	A file's size, or -1 when it isn't there.
*/
long long File_Size(const char* path)
{
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &info) || (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return -1;
    }
    return ((long long)info.nFileSizeHigh << 32) | info.nFileSizeLow;
}

bool Read_File(const char* path, std::vector<unsigned char>& data)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER size;
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart < 0x20000000;
    if (ok) {
        data.resize((size_t)size.QuadPart);
        size_t got = 0;
        while (ok && got < data.size()) {
            DWORD read = 0;
            ok = ReadFile(file, &data[got], (DWORD)(data.size() - got), &read, NULL) && read > 0;
            got += read;
        }
    }
    CloseHandle(file);
    return ok;
}

bool Write_File(const char* path, const std::vector<unsigned char>& data)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(file, data.data(), (DWORD)data.size(), &written, NULL) && written == data.size();
    CloseHandle(file);
    if (!ok) {
        DeleteFileA(path);
    }
    return ok;
}

/*
**	True when `folder` holds the family's music archive.
*/
bool Is_Install(int family, const std::string& folder)
{
    return !folder.empty() && File_Size((folder + "\\" + MARKERS[family]).c_str()) > 0;
}

/*
**	A path from Steam's libraryfolders.vdf as this process opens it: Linux paths through Wine's Z: drive.
*/
std::string Steam_Path(std::string path)
{
    std::string out;
    for (size_t i = 0; i < path.size(); i++) {
        if (path[i] == '\\' && i + 1 < path.size() && path[i + 1] == '\\') {
            i++;
        }
        out += path[i] == '/' ? '\\' : path[i];
    }
    return (!path.empty() && path[0] == '/') ? "Z:" + out : out;
}

/*
**	Adds every library path named in a libraryfolders.vdf to `libraries`.
*/
void Read_Library_Folders(const std::string& vdf, std::vector<std::string>& libraries)
{
    FILE* f = fopen(vdf.c_str(), "r");
    if (f == NULL) {
        return;
    }
    char line[1024];
    while (fgets(line, sizeof(line), f) != NULL) {
        char* key = strstr(line, "\"path\"");
        if (key == NULL) {
            continue;
        }
        char* open = strchr(key + 6, '"');
        char* close = open != NULL ? strrchr(open + 1, '"') : NULL;
        if (close != NULL && close > open + 1) {
            libraries.push_back(Steam_Path(std::string(open + 1, close)) + "\\steamapps");
        }
    }
    fclose(f);
}

bool Registry_String(HKEY root, const char* key, const char* value, std::string& out)
{
    HKEY handle;
    if (RegOpenKeyExA(root, key, 0, KEY_READ, &handle) != ERROR_SUCCESS) {
        return false;
    }
    char text[MAX_PATH] = {};
    DWORD size = sizeof(text) - 1;
    DWORD type = 0;
    bool ok = RegQueryValueExA(handle, value, NULL, &type, (BYTE*)text, &size) == ERROR_SUCCESS && type == REG_SZ;
    RegCloseKey(handle);
    out = ok ? text : "";
    return ok && !out.empty();
}

std::string Without_Last(std::string path)
{
    while (!path.empty() && (path[path.size() - 1] == '\\' || path[path.size() - 1] == '/')) {
        path.erase(path.size() - 1);
    }
    size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

/*
**	Every Steam library's steamapps folder, the one Remastered runs from first.
*/
void Steam_Libraries(std::vector<std::string>& libraries)
{
    char exe[MAX_PATH];
    DWORD length = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (length > 0 && length < sizeof(exe)) {
        std::string steamapps = Without_Last(Without_Last(Without_Last(exe)));
        libraries.push_back(steamapps);
        Read_Library_Folders(steamapps + "\\libraryfolders.vdf", libraries);
    }
    std::string steam;
    if (Registry_String(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", steam)) {
        steam = Steam_Path(steam);
        Read_Library_Folders(steam + "\\steamapps\\libraryfolders.vdf", libraries);
        Read_Library_Folders(steam + "\\config\\libraryfolders.vdf", libraries);
    }
}

/*
**	The family's install folder: the player's own path in tf_music.ini, then Steam's libraries, then the EA app's
**	and Westwood's registry keys; empty when none holds its music.
*/
std::string Search_Install(int family)
{
    char settings[MAX_PATH];
    if (TF_Documents_Path(SETTINGS, settings, sizeof(settings))) {
        char key[16], own[MAX_PATH] = "";
        snprintf(key, sizeof(key), "%sPath", FAMILY_KEYS[family]);
        GetPrivateProfileStringA("Import", key, "", own, sizeof(own), settings);
        if (Is_Install(family, own)) {
            return own;
        }
    }
    std::vector<std::string> libraries;
    Steam_Libraries(libraries);
    for (size_t i = 0; i < libraries.size(); i++) {
        std::string folder = libraries[i] + "\\common\\" + STEAM_FOLDERS[family];
        if (Is_Install(family, folder)) {
            return folder;
        }
    }
    std::string folder;
    if (Registry_String(HKEY_LOCAL_MACHINE, EA_KEYS[family], "Install Dir", folder) && Is_Install(family, folder)) {
        return folder;
    }
    if (Registry_String(HKEY_LOCAL_MACHINE, WESTWOOD_KEYS[family], "InstallPath", folder)) {
        if (Is_Install(family, folder)) {
            return folder;
        }
        if (Is_Install(family, Without_Last(folder))) {
            return Without_Last(folder);
        }
    }
    return std::string();
}

bool Master_Path(const char* name, char* path, size_t size)
{
    char file[96];
    snprintf(file, sizeof(file), "%s\\%s.WAV", MASTER_FOLDER, name);
    return TF_Documents_Path(file, path, size);
}

/*
**	The converted track's size as the manifest records it when its file is there at that size; 0 otherwise.
*/
long long Imported_Size(const TfMusicTrack& track)
{
    char manifest[MAX_PATH], master[MAX_PATH], text[32] = "";
    if (!TF_Documents_Path(MANIFEST, manifest, sizeof(manifest)) || !Master_Path(track.Name, master, sizeof(master))) {
        return 0;
    }
    GetPrivateProfileStringA(FAMILY_KEYS[Family_Of(track)], track.Name, "", text, sizeof(text), manifest);
    long long size = _atoi64(text);
    return size > 0 && File_Size(master) == size ? size : 0;
}

/*
**	True when every track of the family's game, or of its expansion, is converted and in place.
*/
bool All_Imported(int family, const char* game)
{
    for (int i = 0; i < TRACK_COUNT; i++) {
        const TfMusicTrack& track = TF_MUSIC_TRACKS[i];
        if (Family_Of(track) == family && strcmp(track.Game, game) == 0 && Imported_Size(track) == 0) {
            return false;
        }
    }
    return true;
}

/*
**	True when the family's base game is imported; kept until an import of the family ends.
*/
bool Imported(int family)
{
    LONG known = ImportedKnown[family];
    if (known < 0) {
        known = All_Imported(family, BASE_GAMES[family]) ? 1 : 0;
        InterlockedCompareExchange(&ImportedKnown[family], known, -1);
    }
    return known != 0;
}

bool Switched_On(int family)
{
    char settings[MAX_PATH];
    return !TF_Documents_Path(SETTINGS, settings, sizeof(settings))
           || GetPrivateProfileIntA("Import", FAMILY_KEYS[family], 1, settings) != 0;
}

void Hex_Bytes(const char* hex, std::vector<unsigned char>& out)
{
    out.clear();
    for (size_t i = 0; hex[i] != 0 && hex[i + 1] != 0; i += 2) {
        unsigned value = 0;
        sscanf(hex + i, "%2x", &value);
        out.push_back((unsigned char)value);
    }
}

/*
**	The offset of the track's entry in an archive: where its header signature sits and the bytes after it hash to
**	its fingerprint; -1 when it isn't there. The search starts at `hint` and wraps.
*/
long long Find_Entry(const std::vector<unsigned char>& blob, const TfMusicTrack& track, size_t hint)
{
    std::vector<unsigned char> signature;
    Hex_Bytes(track.Signature, signature);
    if (signature.empty() || blob.size() < track.Size) {
        return -1;
    }
    size_t last = blob.size() - track.Size;
    hint = hint <= last ? hint : 0;
    const size_t ranges[2][2] = {{hint, last + 1}, {0, hint}};
    for (int r = 0; r < 2; r++) {
        size_t at = ranges[r][0];
        while (at < ranges[r][1]) {
            const unsigned char* hit =
                (const unsigned char*)memchr(&blob[at], signature[0], ranges[r][1] - at);
            if (hit == NULL) {
                break;
            }
            at = hit - &blob[0];
            if (memcmp(hit, &signature[0], signature.size()) == 0) {
                char sha[65];
                TF_Sha256_Hex(hit, track.Size, sha);
                if (strcmp(sha, track.Sha256) == 0) {
                    return (long long)at;
                }
            }
            at++;
        }
    }
    return -1;
}

/*
**	Converts one entry to the mod's music format; false when its audio won't decode.
*/
bool Convert(const unsigned char* entry, size_t size, std::vector<unsigned char>& wav)
{
    TfPcm pcm;
    bool ok = (size >= 4 && memcmp(entry, "RIFF", 4) == 0) ? TF_Decode_Ima_Wav(entry, size, pcm)
                                                           : TF_Decode_Aud(entry, size, pcm);
    if (ok) {
        TF_Encode_Ms_Adpcm_Wav(pcm, wav);
    }
    return ok;
}

struct ImportJob
{
    int Family;
    std::string Folder;
};

/*
**	Converts every known track of the family it finds into a scratch folder, then, when the base game's tracks are
**	all there, moves them beside the manifest; stops early, importing nothing, when cancelled.
*/
ImportResult Import(int family, const std::string& folder)
{
    char master[MAX_PATH], scratch[MAX_PATH], manifest[MAX_PATH], own_scratch[32];
    snprintf(own_scratch, sizeof(own_scratch), "TF_Music\\import_%s", FAMILY_KEYS[family]);
    if (!TF_Documents_Path(MASTER_FOLDER, master, sizeof(master))
        || !TF_Documents_Path(own_scratch, scratch, sizeof(scratch))
        || !TF_Documents_Path(MANIFEST, manifest, sizeof(manifest))) {
        return RESULT_FAILED;
    }
    CreateDirectoryA(master, NULL);
    CreateDirectoryA(scratch, NULL);
    std::vector<int> done;
    bool base_complete = true;
    bool write_failed = false;
    std::string loaded;
    std::vector<unsigned char> blob;
    size_t hint = 0;
    for (int i = 0; i < TRACK_COUNT && !Cancelled[family]; i++) {
        const TfMusicTrack& track = TF_MUSIC_TRACKS[i];
        if (Family_Of(track) != family) {
            continue;
        }
        if (loaded != track.Archive) {
            loaded = track.Archive;
            hint = 0;
            if (!Read_File((folder + "\\" + track.Archive).c_str(), blob)) {
                blob.clear();
            }
        }
        long long at = Find_Entry(blob, track, hint);
        std::vector<unsigned char> wav;
        bool ok = at >= 0 && Convert(&blob[(size_t)at], track.Size, wav);
        if (ok) {
            hint = (size_t)at + track.Size;
            char path[MAX_PATH];
            snprintf(path, sizeof(path), "%s\\%s.WAV", scratch, track.Name);
            ok = Write_File(path, wav);
            write_failed |= !ok;
        }
        if (ok) {
            done.push_back(i);
        } else if (strcmp(track.Game, BASE_GAMES[family]) == 0) {
            base_complete = false;
        }
        InterlockedIncrement(&Converted[family]);
    }
    blob.clear();
    bool cancelled = Cancelled[family] != 0;
    if (base_complete && !cancelled) {
        WritePrivateProfileStringA(FAMILY_KEYS[family], NULL, NULL, manifest);
        for (size_t d = 0; d < done.size(); d++) {
            const TfMusicTrack& track = TF_MUSIC_TRACKS[done[d]];
            char from[MAX_PATH], to[MAX_PATH], size[32];
            snprintf(from, sizeof(from), "%s\\%s.WAV", scratch, track.Name);
            snprintf(to, sizeof(to), "%s\\%s.WAV", master, track.Name);
            if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
                snprintf(size, sizeof(size), "%lld", File_Size(to));
                WritePrivateProfileStringA(FAMILY_KEYS[family], track.Name, size, manifest);
            } else {
                write_failed = true;
            }
        }
    }
    for (size_t d = 0; d < done.size(); d++) {
        char from[MAX_PATH];
        snprintf(from, sizeof(from), "%s\\%s.WAV", scratch, TF_MUSIC_TRACKS[done[d]].Name);
        DeleteFileA(from);
    }
    RemoveDirectoryA(scratch);
    return cancelled ? RESULT_NONE : write_failed ? RESULT_FAILED : base_complete ? RESULT_DONE : RESULT_UNRECOGNISED;
}

/*
**	The import worker: runs the import, then switches the family on and places it when its base game came in
**	whole; running out of memory reads as a failed import.
*/
DWORD WINAPI Import_Thread(void* parameter)
{
    ImportJob* job = (ImportJob*)parameter;
    int family = job->Family;
    ImportResult result = RESULT_FAILED;
    try {
        result = Import(family, job->Folder);
    } catch (...) {
        result = RESULT_FAILED;
    }
    InterlockedExchange(&ImportedKnown[family], -1);
    bool imported = Imported(family);
    if (imported) {
        TF_Music_Set_On(family, true);
    }
    InterlockedExchange(&Result[family], imported ? RESULT_DONE : result);
    InterlockedExchange(&Running[family], 0);
    delete job;
    return 0;
}

/*
**	True when every base-game track of the family is in `folder`'s archives, matching its fingerprint.
*/
bool Recognised(int family, const std::string& folder)
{
    std::string loaded;
    std::vector<unsigned char> blob;
    size_t hint = 0;
    for (int i = 0; i < TRACK_COUNT; i++) {
        const TfMusicTrack& track = TF_MUSIC_TRACKS[i];
        if (Family_Of(track) != family || strcmp(track.Game, BASE_GAMES[family]) != 0) {
            continue;
        }
        if (loaded != track.Archive) {
            loaded = track.Archive;
            hint = 0;
            if (!Read_File((folder + "\\" + track.Archive).c_str(), blob)) {
                return false;
            }
        }
        long long at = Find_Entry(blob, track, hint);
        if (at < 0) {
            return false;
        }
        hint = (size_t)at + track.Size;
    }
    return true;
}

/*
**	True when `folder` holds a family's music archive other than `family`'s.
*/
bool Other_Game(int family, const std::string& folder)
{
    for (int other = 0; other < TF_MUSIC_FAMILIES; other++) {
        if (other != family && Is_Install(other, folder)) {
            return true;
        }
    }
    return false;
}

/*
**	What a picked folder holds for the family, looking in it, the folders inside it and the one above it; FOUND
**	sets `install` to the folder with the family's known music.
*/
TfMusicPick Check_Pick(int family, std::string folder, std::string& install)
{
    while (!folder.empty() && (folder[folder.size() - 1] == '\\' || folder[folder.size() - 1] == '/')) {
        folder.erase(folder.size() - 1);
    }
    std::vector<std::string> nearby(1, folder);
    WIN32_FIND_DATAA entry;
    HANDLE find = FindFirstFileA((folder + "\\*").c_str(), &entry);
    for (bool more = find != INVALID_HANDLE_VALUE; more; more = FindNextFileA(find, &entry) != 0) {
        bool dots = strcmp(entry.cFileName, ".") == 0 || strcmp(entry.cFileName, "..") == 0;
        if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !dots) {
            nearby.push_back(folder + "\\" + entry.cFileName);
        }
    }
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    nearby.push_back(Without_Last(folder));
    TfMusicPick result = TF_MUSIC_PICK_NO_GAME;
    for (size_t i = 0; i < nearby.size(); i++) {
        if (Is_Install(family, nearby[i])) {
            if (Recognised(family, nearby[i])) {
                install = nearby[i];
                return TF_MUSIC_PICK_FOUND;
            }
            result = TF_MUSIC_PICK_UNRECOGNISED;
        } else if (result == TF_MUSIC_PICK_NO_GAME && Other_Game(family, nearby[i])) {
            result = TF_MUSIC_PICK_OTHER_GAME;
        }
    }
    return result;
}

/*
**	A picked path in the ANSI code page the import's file calls use, through its short name when a character
**	won't fit; empty when neither does.
*/
std::string Narrow_Path(const wchar_t* path)
{
    char out[MAX_PATH];
    BOOL lossy = FALSE;
    int length = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path, -1, out, sizeof(out), NULL, &lossy);
    if (length > 0 && !lossy) {
        return out;
    }
    wchar_t short_path[MAX_PATH];
    DWORD got = GetShortPathNameW(path, short_path, MAX_PATH);
    lossy = FALSE;
    length = got > 0 && got < MAX_PATH
                 ? WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, short_path, -1, out, sizeof(out), NULL, &lossy)
                 : 0;
    return length > 0 && !lossy ? out : "";
}

/*
**	Opens the picker in the first Steam library's games folder, where a Steam copy would be.
*/
void Start_In_Steam(IFileOpenDialog* dialog)
{
    std::vector<std::string> libraries;
    Steam_Libraries(libraries);
    for (size_t i = 0; i < libraries.size(); i++) {
        std::string common = libraries[i] + "\\common";
        DWORD attributes = GetFileAttributesA(common.c_str());
        wchar_t wide[MAX_PATH];
        if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)
            || MultiByteToWideChar(CP_ACP, 0, common.c_str(), -1, wide, MAX_PATH) == 0) {
            continue;
        }
        IShellItem* item = NULL;
        if (SUCCEEDED(SHCreateItemFromParsingName(wide, NULL, __uuidof(IShellItem), (void**)&item))) {
            dialog->SetFolder(item);
            item->Release();
            return;
        }
    }
}

/*
**	A CBT hook on a pick thread: centres the folder picker on the game's monitor as it first activates.
*/
LRESULT CALLBACK Centre_Picker(int code, WPARAM wparam, LPARAM lparam)
{
    HWND window = (HWND)wparam;
    HWND owner = code == HCBT_ACTIVATE ? GetWindow(window, GW_OWNER) : NULL;
    for (int family = 0; owner != NULL && family < TF_MUSIC_FAMILIES; family++) {
        RECT box, area = PickArea[family];
        if (owner == PickOwner[family] && !PickCentred[family] && GetWindowRect(window, &box)) {
            int x = (area.left + area.right - (box.right - box.left)) / 2;
            int y = (area.top + area.bottom - (box.bottom - box.top)) / 2;
            SetWindowPos(window, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            PickCentred[family] = true;
        }
    }
    return CallNextHookEx(NULL, code, wparam, lparam);
}

/*
**	Shows the folder picker over the game, owned by a hidden topmost window so the game can't cover it;
**	CHECKING with `folder` set when one was picked.
*/
TfMusicPick Ask_Folder(int family, std::string& folder)
{
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
        return TF_MUSIC_PICK_FAILED;
    }
    TfMusicPick result = TF_MUSIC_PICK_FAILED;
    RECT area = PickArea[family];
    HWND owner = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "STATIC", "", WS_POPUP, area.left, area.top,
                                 area.right - area.left, area.bottom - area.top, NULL, NULL, NULL, NULL);
    PickCentred[family] = false;
    PickOwner[family] = owner;
    HHOOK centre = SetWindowsHookExA(WH_CBT, Centre_Picker, NULL, GetCurrentThreadId());
    IFileOpenDialog* dialog = NULL;
    if (SUCCEEDED(CoCreateInstance(
            FILE_OPEN_DIALOG, NULL, CLSCTX_INPROC_SERVER, __uuidof(IFileOpenDialog), (void**)&dialog))) {
        DWORD options = 0;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
        dialog->SetTitle(PICK_TITLES[family]);
        dialog->SetOkButtonLabel(L"Use this folder");
        Start_In_Steam(dialog);
        HRESULT shown = dialog->Show(owner);
        IShellItem* item = NULL;
        wchar_t* path = NULL;
        if (shown == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            result = TF_MUSIC_PICK_CANCELLED;
        } else if (SUCCEEDED(shown) && SUCCEEDED(dialog->GetResult(&item))) {
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                folder = Narrow_Path(path);
                CoTaskMemFree(path);
                result = folder.empty() ? TF_MUSIC_PICK_NO_GAME : TF_MUSIC_PICK_CHECKING;
            }
            item->Release();
        }
        dialog->Release();
    }
    PickOwner[family] = NULL;
    if (centre != NULL) {
        UnhookWindowsHookEx(centre);
    }
    if (owner != NULL) {
        DestroyWindow(owner);
    }
    CoUninitialize();
    return result;
}

/*
**	The pick worker: asks for a folder, checks it and, when it holds the family's known music, saves it in
**	tf_music.ini for the install search; running out of memory while checking reads as FAILED.
*/
DWORD WINAPI Pick_Thread(void* parameter)
{
    int family = (int)(INT_PTR)parameter;
    std::string folder, install;
    TfMusicPick result = Ask_Folder(family, folder);
    if (result == TF_MUSIC_PICK_CHECKING) {
        InterlockedExchange(&Pick[family], TF_MUSIC_PICK_CHECKING);
        try {
            result = Check_Pick(family, folder, install);
        } catch (...) {
            result = TF_MUSIC_PICK_FAILED;
        }
    }
    char settings[MAX_PATH], key[16];
    if (result == TF_MUSIC_PICK_FOUND) {
        snprintf(PickFolder[family], MAX_PATH, "%s", install.c_str());
        snprintf(key, sizeof(key), "%sPath", FAMILY_KEYS[family]);
        if (TF_Documents_Path(SETTINGS, settings, sizeof(settings))) {
            WritePrivateProfileStringA("Import", key, install.c_str(), settings);
        }
    }
    InterlockedExchange(&Pick[family], result);
    return 0;
}

} // namespace

TfMusicState TF_Music_State(int family, bool rescan)
{
    if (family < 0 || family >= TF_MUSIC_FAMILIES) {
        return TF_MUSIC_NO_INSTALL;
    }
    if (Running[family]) {
        return TF_MUSIC_IMPORTING;
    }
    if (Imported(family)) {
        return Switched_On(family) ? TF_MUSIC_ON : TF_MUSIC_OFF;
    }
    if (rescan || !Searched[family]) {
        Searched[family] = true;
        std::string found = Search_Install(family);
        Result[family] = rescan && found != Found[family] ? RESULT_NONE : Result[family];
        snprintf(Found[family], MAX_PATH, "%s", found.c_str());
    }
    if (Found[family][0] == 0) {
        return TF_MUSIC_NO_INSTALL;
    }
    return Result[family] == RESULT_UNRECOGNISED ? TF_MUSIC_UNRECOGNISED : TF_MUSIC_READY;
}

bool TF_Music_Browse(int family)
{
    if (family < 0 || family >= TF_MUSIC_FAMILIES) {
        return false;
    }
    if (TF_Music_Pick_State(family) != TF_MUSIC_PICK_NONE) {
        HWND owner = PickOwner[family];
        HWND popup = owner != NULL ? GetWindow(owner, GW_ENABLEDPOPUP) : NULL;
        if (popup != NULL) {
            SetForegroundWindow(popup);
        }
        return false;
    }
    MONITORINFO screen = {};
    screen.cbSize = sizeof(screen);
    HMONITOR monitor = MonitorFromWindow(GetForegroundWindow(), MONITOR_DEFAULTTOPRIMARY);
    if (GetMonitorInfoA(monitor, &screen)) {
        PickArea[family] = screen.rcMonitor;
    } else {
        SetRect(&PickArea[family], 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    }
    InterlockedExchange(&Pick[family], TF_MUSIC_PICK_OPEN);
    HANDLE thread = CreateThread(NULL, 0, Pick_Thread, (void*)(INT_PTR)family, 0, NULL);
    if (thread == NULL) {
        InterlockedExchange(&Pick[family], TF_MUSIC_PICK_FAILED);
        return false;
    }
    CloseHandle(thread);
    return true;
}

TfMusicPick TF_Music_Pick_State(int family)
{
    LONG now = family >= 0 && family < TF_MUSIC_FAMILIES ? Pick[family] : TF_MUSIC_PICK_NONE;
    return now == TF_MUSIC_PICK_OPEN || now == TF_MUSIC_PICK_CHECKING ? (TfMusicPick)now : TF_MUSIC_PICK_NONE;
}

TfMusicPick TF_Music_Take_Pick(int family)
{
    if (family < 0 || family >= TF_MUSIC_FAMILIES) {
        return TF_MUSIC_PICK_NONE;
    }
    LONG now = Pick[family];
    bool running = now == TF_MUSIC_PICK_OPEN || now == TF_MUSIC_PICK_CHECKING;
    if (now == TF_MUSIC_PICK_NONE || running
        || InterlockedCompareExchange(&Pick[family], TF_MUSIC_PICK_NONE, now) != now) {
        return TF_MUSIC_PICK_NONE;
    }
    if (now == TF_MUSIC_PICK_FOUND) {
        Searched[family] = true;
        snprintf(Found[family], MAX_PATH, "%s", PickFolder[family]);
        Result[family] = RESULT_NONE;
    }
    return (TfMusicPick)now;
}

bool TF_Music_Start_Import(int family)
{
    if (TF_Music_State(family) != TF_MUSIC_READY || InterlockedCompareExchange(&Running[family], 1, 0) != 0) {
        return false;
    }
    int total = 0;
    for (int i = 0; i < TRACK_COUNT; i++) {
        total += Family_Of(TF_MUSIC_TRACKS[i]) == family;
    }
    Wanted[family] = total;
    Converted[family] = 0;
    Cancelled[family] = 0;
    Result[family] = RESULT_NONE;
    ImportJob* job = new ImportJob;
    job->Family = family;
    job->Folder = Found[family];
    HANDLE thread = CreateThread(NULL, 0, Import_Thread, job, 0, NULL);
    if (thread == NULL) {
        delete job;
        Running[family] = 0;
        return false;
    }
    CloseHandle(thread);
    return true;
}

void TF_Music_Cancel_Import(int family)
{
    if (family >= 0 && family < TF_MUSIC_FAMILIES && Running[family]) {
        InterlockedExchange(&Cancelled[family], 1);
    }
}

int TF_Music_Import_Percent(int family)
{
    LONG wanted = family >= 0 && family < TF_MUSIC_FAMILIES ? Wanted[family] : 0;
    return wanted > 0 ? (int)(Converted[family] * 100 / wanted) : 0;
}

void TF_Music_Set_On(int family, bool on)
{
    char settings[MAX_PATH];
    if (family >= 0 && family < TF_MUSIC_FAMILIES && TF_Documents_Path(SETTINGS, settings, sizeof(settings))) {
        WritePrivateProfileStringA("Import", FAMILY_KEYS[family], on ? NULL : "0", settings);
        TF_Music_Place(false);
    }
}

bool TF_Music_Loaded(int family)
{
    return family >= 0 && family < TF_MUSIC_FAMILIES && LoadedAtStart[family];
}

bool TF_Music_Expansion_Loaded(int family)
{
    return family >= 0 && family < TF_MUSIC_FAMILIES && ExpansionAtStart[family];
}

int TF_Music_Track_Family(const char* file, bool* expansion)
{
    for (int i = 0; file != NULL && i < TRACK_COUNT; i++) {
        const TfMusicTrack& track = TF_MUSIC_TRACKS[i];
        size_t length = strlen(track.Name);
        if (_strnicmp(file, track.Name, length) == 0 && (file[length] == 0 || file[length] == '.')) {
            *expansion = strcmp(track.Game, EXPANSIONS[Family_Of(track)]) == 0;
            return Family_Of(track);
        }
    }
    return -1;
}

namespace {

typedef std::vector<std::pair<std::string, std::string> > CopyList;

/*
**	Copies each converted track to its place in the mod's music folder, where a hard link couldn't be made; a file
**	already there is left alone.
*/
void Copy_Tracks(const CopyList& copies)
{
    AcquireSRWLockExclusive(&PlaceLock);
    for (size_t i = 0; i < copies.size(); i++) {
        CopyFileA(copies[i].first.c_str(), copies[i].second.c_str(), TRUE);
    }
    ReleaseSRWLockExclusive(&PlaceLock);
}

/*
**	The worker for the copies a placement at load leaves.
*/
DWORD WINAPI Copy_Thread(void* parameter)
{
    CopyList* copies = (CopyList*)parameter;
    Copy_Tracks(*copies);
    delete copies;
    return 0;
}

} // namespace

void TF_Music_Place(bool at_load)
{
    char own[MAX_PATH];
    TF_Own_Mod_Folder(own, sizeof(own));
    if (own[0] == 0) {
        return;
    }
    std::string music = std::string(own) + "\\Data\\AUDIO";
    CreateDirectoryA(music.c_str(), NULL);
    music += "\\MUSIC";
    CreateDirectoryA(music.c_str(), NULL);
    AcquireSRWLockExclusive(&PlaceLock);
    bool on[TF_MUSIC_FAMILIES];
    bool missing[TF_MUSIC_FAMILIES] = {};
    for (int family = 0; family < TF_MUSIC_FAMILIES; family++) {
        on[family] = Imported(family) && Switched_On(family);
    }
    CopyList copies;
    for (int i = 0; i < TRACK_COUNT; i++) {
        const TfMusicTrack& track = TF_MUSIC_TRACKS[i];
        std::string placed = music + "\\" + track.Name + ".WAV";
        long long size = on[Family_Of(track)] ? Imported_Size(track) : 0;
        long long there = File_Size(placed.c_str());
        if (size > 0 && there == size) {
            continue;
        }
        if (there >= 0) {
            DeleteFileA(placed.c_str());
        }
        char master[MAX_PATH];
        if (size > 0 && Master_Path(track.Name, master, sizeof(master))) {
            missing[Family_Of(track)] = true;
            if (!CreateHardLinkA(placed.c_str(), master, NULL)) {
                copies.push_back(std::make_pair(std::string(master), placed));
            }
        }
    }
    for (int family = 0; family < TF_MUSIC_FAMILIES && !Placed; family++) {
        LoadedAtStart[family] = on[family] && !missing[family];
        ExpansionAtStart[family] = LoadedAtStart[family] && All_Imported(family, EXPANSIONS[family]);
    }
    Placed = true;
    ReleaseSRWLockExclusive(&PlaceLock);
    if (copies.empty()) {
        return;
    }
    if (!at_load) {
        Copy_Tracks(copies);
        return;
    }
    CopyList* later = new CopyList(copies);
    HANDLE thread = CreateThread(NULL, 0, Copy_Thread, later, 0, NULL);
    if (thread != NULL) {
        CloseHandle(thread);
    } else {
        delete later;
    }
}
