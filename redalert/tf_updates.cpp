/*
**	Asks Steam for the version our uploader wrote in each Workshop item's metadata, as docs/whats-new.md describes.
*/
#include "function.h"
#include "tf_settings.h"
#include "tf_updates.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{

    const int MAX_ITEMS = 24;
    const DWORD ANSWER_MS = 5000;
    const int QUERY_COMPLETED = 3401; // SteamUGCQueryCompleted_t
    const char VERSION_KEY[] = "version=";

/*
**	SteamUGCQueryCompleted_t as steam_api.dll lays it out on Windows.
*/
#pragma pack(push, 8)
    struct QueryCompleted
    {
        unsigned long long Handle;
        int Result;
        unsigned Returned;
        unsigned Matching;
        bool Cached;
        char Cursor[256];
    };
#pragma pack(pop)

    struct UpdateItem
    {
        unsigned long long Id;
        int High, Low;
        int NewHigh, NewLow; // -1 until Steam names a version
    };

    UpdateItem Items[MAX_ITEMS];
    int ItemCount = 0;
    bool Asked = false;
    DWORD AskedAt = 0;
    unsigned long long Query = 0;
    unsigned long long Call = 0;

    void*(__cdecl* GetUgc)(void);
    void*(__cdecl* GetUtils)(void);
    void*(__cdecl* GetUser)(void);
    bool(__cdecl* LoggedOn)(void*);
    unsigned long long(__cdecl* CreateQuery)(void*, unsigned long long*, unsigned);
    bool(__cdecl* ReturnMetadata)(void*, unsigned long long, bool);
    unsigned long long(__cdecl* SendQuery)(void*, unsigned long long);
    bool(__cdecl* ReadResult)(void*, unsigned long long, unsigned, void*);
    bool(__cdecl* ReadMetadata)(void*, unsigned long long, unsigned, char*, unsigned);
    bool(__cdecl* ReleaseQuery)(void*, unsigned long long);
    bool(__cdecl* CallDone)(void*, unsigned long long, bool*);
    bool(__cdecl* CallResult)(void*, unsigned long long, void*, int, int, bool*);

    /*
**	Resolves the Steam calls the check uses; false without Steam or when it lacks one.
*/
    bool Find_Steam(void)
    {
        HMODULE api = GetModuleHandleA("steam_api.dll");
        if (api == NULL) {
            return false;
        }
#define STEAM_FN(var, name) (var = (decltype(var))GetProcAddress(api, name)) != NULL
        return STEAM_FN(GetUgc, "SteamAPI_SteamUGC_v018") && STEAM_FN(GetUtils, "SteamAPI_SteamUtils_v010")
               && STEAM_FN(GetUser, "SteamAPI_SteamUser_v023") && STEAM_FN(LoggedOn, "SteamAPI_ISteamUser_BLoggedOn")
               && STEAM_FN(CreateQuery, "SteamAPI_ISteamUGC_CreateQueryUGCDetailsRequest")
               && STEAM_FN(ReturnMetadata, "SteamAPI_ISteamUGC_SetReturnMetadata")
               && STEAM_FN(SendQuery, "SteamAPI_ISteamUGC_SendQueryUGCRequest")
               && STEAM_FN(ReadResult, "SteamAPI_ISteamUGC_GetQueryUGCResult")
               && STEAM_FN(ReadMetadata, "SteamAPI_ISteamUGC_GetQueryUGCMetadata")
               && STEAM_FN(ReleaseQuery, "SteamAPI_ISteamUGC_ReleaseQueryUGCRequest")
               && STEAM_FN(CallDone, "SteamAPI_ISteamUtils_IsAPICallCompleted")
               && STEAM_FN(CallResult, "SteamAPI_ISteamUtils_GetAPICallResult") && GetUgc() != NULL
               && GetUtils() != NULL && GetUser() != NULL;
#undef STEAM_FN
    }

    /*
**	The item with this Workshop ID; NULL when it wasn't added.
*/
    UpdateItem* Find_Item(unsigned long long id)
    {
        for (int i = 0; i < ItemCount; i++) {
            if (Items[i].Id == id) {
                return &Items[i];
            }
        }
        return NULL;
    }

    /*
**	Ends the check: gives Steam its query back.
*/
    void Finish(void)
    {
        if (Query != 0) {
            ReleaseQuery(GetUgc(), Query);
        }
        Query = 0;
        Call = 0;
    }

#if TF_DEV_BUILD
    /*
**	Documents/CnCRemastered/tf_update_test.ini, a stand-in while no Workshop item carries a version: [Latest]
**	<item>=high.low, and [Test] Hold=milliseconds to keep Steam's answer back.
*/
    void Test_Text(const char* section, const char* key, char* out, size_t size)
    {
        char path[MAX_PATH];
        out[0] = 0;
        if (TF_Documents_Path("tf_update_test.ini", path, sizeof(path))) {
            GetPrivateProfileStringA(section, key, "", out, (DWORD)size, path);
        }
    }
#endif

    /*
**	Reads every returned item's version. An item uploaded without one stays unknown.
*/
    void Read_Answer(unsigned count)
    {
        // SteamUGCDetails_t starts with the item's ID and is under 10 KB.
        static union
        {
            unsigned long long Id;
            char Bytes[16384];
        } details;
        for (unsigned i = 0; i < count; i++) {
            char metadata[256] = "";
            if (!ReadResult(GetUgc(), Query, i, &details)
                || !ReadMetadata(GetUgc(), Query, i, metadata, sizeof(metadata))) {
                continue;
            }
#if TF_DEV_BUILD
            char id[24], test[16];
            snprintf(id, sizeof(id), "%llu", details.Id);
            Test_Text("Latest", id, test, sizeof(test));
            if (test[0] != 0) {
                snprintf(metadata, sizeof(metadata), "%s%s", VERSION_KEY, test);
            }
#endif
            UpdateItem* item = Find_Item(details.Id);
            const char* version = strstr(metadata, VERSION_KEY);
            int high, low;
            if (item != NULL && version != NULL
                && sscanf(version + sizeof(VERSION_KEY) - 1, "%d.%d", &high, &low) == 2) {
                item->NewHigh = high;
                item->NewLow = low;
            }
        }
    }

} // namespace

void TF_Updates_Begin(void)
{
    Finish();
    ItemCount = 0;
    Asked = false;
}

void TF_Updates_Add(const char* workshop, int high, int low)
{
    unsigned long long id = strtoull(workshop, NULL, 10);
    if (id == 0 || ItemCount >= MAX_ITEMS || Find_Item(id) != NULL) {
        return;
    }
    UpdateItem* item = &Items[ItemCount++];
    item->Id = id;
    item->High = high;
    item->Low = low;
    item->NewHigh = item->NewLow = -1;
}

void TF_Updates_Ask(void)
{
    if (Asked || ItemCount == 0 || !Find_Steam() || !LoggedOn(GetUser())) {
        return;
    }
    Asked = true;
    unsigned long long ids[MAX_ITEMS];
    for (int i = 0; i < ItemCount; i++) {
        ids[i] = Items[i].Id;
    }
    void* ugc = GetUgc();
    Query = CreateQuery(ugc, ids, ItemCount);
    if (Query == ~0ull) {
        Query = 0;
        return;
    }
    ReturnMetadata(ugc, Query, true);
    Call = SendQuery(ugc, Query);
    AskedAt = GetTickCount();
    if (Call == 0) {
        Finish();
    }
}

bool TF_Updates_Ready(void)
{
    if (Call == 0) {
        return true;
    }
#if TF_DEV_BUILD
    char hold[16];
    Test_Text("Test", "Hold", hold, sizeof(hold));
    if (GetTickCount() - AskedAt < (DWORD)atoi(hold)) {
        return false;
    }
#endif
    bool failed = false;
    if (!CallDone(GetUtils(), Call, &failed)) {
        if (GetTickCount() - AskedAt < ANSWER_MS) {
            return false;
        }
        Finish();
        return true;
    }
    QueryCompleted answer;
    memset(&answer, 0, sizeof(answer));
    if (!failed && CallResult(GetUtils(), Call, &answer, sizeof(answer), QUERY_COMPLETED, &failed) && !failed
        && answer.Result == 1) {
        Read_Answer(answer.Returned);
    }
    Finish();
    return true;
}

bool TF_Updates_Newer(const char* workshop, int* high, int* low)
{
    const UpdateItem* item = Find_Item(strtoull(workshop, NULL, 10));
    if (item == NULL || item->NewHigh < item->High || (item->NewHigh == item->High && item->NewLow <= item->Low)) {
        return false;
    }
    *high = item->NewHigh;
    *low = item->NewLow;
    return true;
}
