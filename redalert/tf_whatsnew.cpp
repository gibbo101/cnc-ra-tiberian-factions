/*
**	Reads each mod folder's whatsnew.ini and picks what the player hasn't seen, as docs/whats-new.md describes.
*/
#include "function.h"
#include "tf_settings.h"
#include "tf_whatsnew.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

namespace
{

    const char NEWS_FILE[] = "whatsnew.ini";
    const char NEWS_SECTION[] = "News";
    const char WORKSHOP_PATH[] = "\\workshop\\content\\1213210\\";
    const int LINE_WIDTH = 54; // characters that fit beside the text's scroll bar: WIDTH in scripts/changelog_build.py
    const int MAX_NOTES = 12;  // Line1 to Line12 of a release

    TfNewsItem Items[TF_NEWS_ITEMS];
    int ItemCount = 0;
    bool FirstVisit = false;

    /*
**	A version of up to three numbers as one that sorts; 0 when it isn't one.
*/
    int Version_Rank(const char* version)
    {
        int part[3] = {0, 0, 0};
        if (sscanf(version, "%d.%d.%d", &part[0], &part[1], &part[2]) < 1) {
            return 0;
        }
        for (int number : part) {
            if (number < 0 || number > 999) {
                return 0;
            }
        }
        return part[0] * 1000000 + part[1] * 1000 + part[2];
    }

    /*
**	Adds one line of the screen; false when the item is full.
*/
    bool Add_Line(TfNewsItem* item, const char* text, int length, bool heading)
    {
        if (item->LineCount >= TF_NEWS_LINES) {
            return false;
        }
        TF_News_Set_Line(&item->Lines[item->LineCount++], text, length, heading);
        return true;
    }

    /*
**	Adds a note as a dashed line, wrapped at spaces to the text's width; false when the item is full.
*/
    bool Add_Note(TfNewsItem* item, const char* note)
    {
        char text[256];
        snprintf(text, sizeof(text), "- %s", note);
        const char* at = text;
        while (*at != 0) {
            char line[LINE_WIDTH + 1];
            const char* indent = at == text ? "" : "  ";
            int room = LINE_WIDTH - (int)strlen(indent);
            int length = (int)strlen(at);
            if (length > room) {
                length = room;
                while (length > 0 && at[length] != ' ') {
                    length--;
                }
                length = length > 0 ? length : room;
            }
            int total = snprintf(line, sizeof(line), "%s%.*s", indent, length, at);
            if (!Add_Line(item, line, total, false)) {
                return false;
            }
            at += length;
            while (*at == ' ') {
                at++;
            }
        }
        return true;
    }

    /*
**	Adds a release's heading and notes; false when the item is full.
*/
    bool Add_Release(TfNewsItem* item, const char* path, const char* release)
    {
        char heading[32];
        snprintf(heading, sizeof(heading), "VERSION %s", release);
        if (!Add_Line(item, heading, (int)strlen(heading), true)) {
            return false;
        }
        for (int i = 1; i <= MAX_NOTES; i++) {
            char key[16], note[240];
            snprintf(key, sizeof(key), "Line%d", i);
            if (GetPrivateProfileStringA(release, key, "", note, sizeof(note), path) == 0) {
                break;
            }
            if (!Add_Note(item, note)) {
                return false;
            }
        }
        return true;
    }

    /*
**	The Workshop item a mod folder was downloaded as, from its path; false when it isn't in Steam's Workshop folder.
*/
    bool Folder_Item(const char* folder, char* out, size_t size)
    {
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s", folder);
        for (char* c = path; *c != 0; c++) {
            *c = *c == '/' ? '\\' : (char)tolower((unsigned char)*c);
        }
        const char* item = strstr(path, WORKSHOP_PATH);
        if (item == NULL) {
            return false;
        }
        item += sizeof(WORKSHOP_PATH) - 1;
        size_t digits = strspn(item, "0123456789");
        if (digits == 0 || digits >= size) {
            return false;
        }
        snprintf(out, size, "%.*s", (int)digits, item);
        return true;
    }

    /*
**	Ends a full item with where the rest is.
*/
    void Cut_Off(TfNewsItem* item)
    {
        item->LineCount = TF_NEWS_LINES - 1;
        const char more[] = "  And more, on the Workshop page.";
        Add_Line(item, more, sizeof(more) - 1, false);
    }

    /*
**	Fills `item` with the releases newer than `seen`, or the newest alone when `seen` is empty; false when there are
**	none or the folder has no news.
*/
    bool Read_News(TfNewsItem* item, const char* path, const char* seen)
    {
        char releases[256];
        GetPrivateProfileStringA(NEWS_SECTION, "Releases", "", releases, sizeof(releases), path);
        bool room = true;
        for (char* release = strtok(releases, ", "); release != NULL; release = strtok(NULL, ", ")) {
            int rank = Version_Rank(release);
            if (rank == 0 || rank <= Version_Rank(seen)) {
                break;
            }
            if (item->LineCount == 0) {
                snprintf(item->Version, sizeof(item->Version), "%s", release);
            }
            room = room && Add_Release(item, path, release);
            if (seen[0] == 0) {
                break;
            }
        }
        if (!room) {
            Cut_Off(item);
        }
        return item->LineCount > 0;
    }

    /*
**	Adds the lines of every release above `installed` from a text in changelog.txt's format; false when the item is
**	full. The newer version's own heading is left out: the caller has named it.
*/
    bool Add_Changes(TfNewsItem* item, const char* notes, const char* installed)
    {
        bool wanted = false;
        for (const char* at = notes; *at != 0;) {
            int length = (int)strcspn(at, "\r\n");
            if (*at == '@') {
                char release[16] = "", heading[32];
                sscanf(at + 1, "%15s", release);
                wanted = Version_Rank(release) > Version_Rank(installed);
                bool named = Version_Rank(release) == Version_Rank(item->Newer);
                snprintf(heading, sizeof(heading), "VERSION %s", release);
                if (wanted && !named && !Add_Line(item, heading, (int)strlen(heading), true)) {
                    return false;
                }
            } else if (wanted && length > 1 && !Add_Line(item, at + 1, length - 1, *at == '#')) {
                return false;
            }
            at += length;
            at += strspn(at, "\r\n");
        }
        return true;
    }

    void Set_Name(TfNewsItem* item, const char* name)
    {
        if (MultiByteToWideChar(CP_UTF8, 0, name, -1, item->Name, ARRAY_SIZE(item->Name)) == 0) {
            item->Name[0] = 0;
        }
    }

    /*
**	Reads a folder's news into the next free item; the rules on first meetings are TF_News_Add's.
*/
    void Collect(const char* folder, const char* name, bool loaded, bool own)
    {
        char path[MAX_PATH], id[32], seen[16];
        snprintf(path, sizeof(path), "%s\\%s", folder, NEWS_FILE);
        if (GetPrivateProfileStringA(NEWS_SECTION, "Id", "", id, sizeof(id), path) == 0) {
            return;
        }
        for (int i = 0; i < ItemCount; i++) {
            if (_stricmp(Items[i].Id, id) == 0) {
                return;
            }
        }
        TF_Setting_Text(NEWS_SECTION, id, seen, sizeof(seen));
        if (own) {
            FirstVisit = seen[0] == 0;
        }
        if (ItemCount >= TF_NEWS_ITEMS || (!loaded && seen[0] == 0)) {
            return;
        }
        TfNewsItem* item = &Items[ItemCount];
        memset(item, 0, sizeof(*item));
        if (!Read_News(item, path, seen)) {
            return;
        }
        if (!own && !FirstVisit && seen[0] == 0) {
            TF_Setting_Set_Text(NEWS_SECTION, id, item->Version);
            return;
        }
        snprintf(item->Id, sizeof(item->Id), "%s", id);
        snprintf(item->Folder, sizeof(item->Folder), "%s", folder);
        TF_News_Workshop(folder, item->Workshop, sizeof(item->Workshop));
        Set_Name(item, name);
        item->Loaded = loaded;
        ItemCount++;
    }

} // namespace

void TF_News_Set_Line(TfNewsLine* line, const char* text, int length, bool heading)
{
    line->Heading = heading;
    char escaped[80];
    int used = 0;
    for (int i = 0; i < length && used < (int)sizeof(escaped) - 2; i++) {
        escaped[used++] = text[i];
        if (text[i] == '&') {
            escaped[used++] = '&';
        }
    }
    escaped[used] = 0;
    if (MultiByteToWideChar(CP_UTF8, 0, escaped, -1, line->Text, ARRAY_SIZE(line->Text)) == 0) {
        line->Text[0] = 0;
    }
}

void TF_News_Begin(const char* own_folder, const char* own_name)
{
    ItemCount = 0;
    FirstVisit = false;
    Collect(own_folder, own_name, true, true);
}

void TF_News_Add(const char* folder, const char* name, bool loaded)
{
    Collect(folder, name, loaded, false);
}

bool TF_News_Workshop(const char* folder, char* out, size_t size)
{
    if (Folder_Item(folder, out, size)) {
        return true;
    }
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\%s", folder, NEWS_FILE);
    return GetPrivateProfileStringA(NEWS_SECTION, "Workshop", "", out, (DWORD)size, path) != 0;
}

bool TF_News_Steam_Copy(const char* folder)
{
    char item[24];
    return Folder_Item(folder, item, sizeof(item));
}

bool TF_News_Outdated(const char* folder,
                      const char* name,
                      const char* workshop,
                      const char* installed,
                      const char* newer,
                      const char* notes)
{
    int at = 0;
    while (at < ItemCount && _stricmp(Items[at].Folder, folder) != 0) {
        at++;
    }
    TfNewsItem news;
    memset(&news, 0, sizeof(news));
    if (at < ItemCount) {
        news = Items[at];
    } else if (ItemCount < TF_NEWS_ITEMS) {
        ItemCount++;
        snprintf(news.Folder, sizeof(news.Folder), "%s", folder);
        Set_Name(&news, name);
        news.Loaded = true;
    } else {
        return false;
    }
    TfNewsItem* item = &Items[at];
    *item = news;
    snprintf(item->Workshop, sizeof(item->Workshop), "%s", workshop);
    snprintf(item->Installed, sizeof(item->Installed), "%s", installed);
    snprintf(item->Newer, sizeof(item->Newer), "%s", newer);
    item->LineCount = 0;
    char text[96];
    int length = snprintf(text, sizeof(text), "VERSION %s IS AVAILABLE", newer);
    Add_Line(item, text, length, true);
    snprintf(text, sizeof(text), "You have version %s.", installed);
    Add_Note(item, text);
    if (!TF_News_Steam_Copy(folder)) {
        Add_Note(item,
                 "This copy didn't come from Steam. DOWNLOAD AND RESTART gets the Workshop's copy and uses that.");
    }
    if (!Add_Changes(item, notes, installed)) {
        Cut_Off(item);
    }
    for (int i = 0; i < news.LineCount; i++) {
        if (item->LineCount == TF_NEWS_LINES) {
            Cut_Off(item);
            break;
        }
        item->Lines[item->LineCount++] = news.Lines[i];
    }
    return true;
}

int TF_News_Count(void)
{
    return ItemCount;
}

const TfNewsItem* TF_News_Item(int index)
{
    return index >= 0 && index < ItemCount ? &Items[index] : NULL;
}

void TF_News_Seen(void)
{
    for (int i = 0; i < ItemCount; i++) {
        if (Items[i].Version[0] != 0) {
            TF_Setting_Set_Text(NEWS_SECTION, Items[i].Id, Items[i].Version);
        }
    }
}
