#ifndef TF_WHATSNEW_H
#define TF_WHATSNEW_H

/*
**	What's new in the mod and its add-ons, for the launcher's WHAT'S NEW screen: each mod folder's whatsnew.ini
**	(docs/whats-new.md) against the version the player last saw.
*/
const int TF_NEWS_ITEMS = 5;   // ROWS in scripts/bui_whatsnew_build.py
const int TF_NEWS_LINES = 200; // the text scrolls; past this it ends with where the rest is

struct TfNewsLine
{
    bool Heading;
    wchar_t Text[80];
};

/*
**	Fills a line of a screen's text from UTF-8, & written as && for the launcher's font.
*/
void TF_News_Set_Line(TfNewsLine* line, const char* text, int length, bool heading);

struct TfNewsItem
{
    char Id[32];
    char Version[16]; // the newest unseen release in the file; empty when there is none
    char Newer[16];   // the version Steam has, when it is above the player's; empty otherwise
    char Installed[16];
    char Workshop[24];
    char Folder[260];
    wchar_t Name[72];
    bool Loaded;
    int LineCount;
    TfNewsLine Lines[TF_NEWS_LINES];
};

/*
**	Forgets the collected items; `own_folder` is the mod's own folder, whose news comes first.
*/
void TF_News_Begin(const char* own_folder, const char* own_name);

/*
**	Adds an add-on's news when it holds a release the player hasn't seen. An add-on met for the first time is only
**	recorded, unless the player is new to the screen; one switched off counts only once it has been recorded.
*/
void TF_News_Add(const char* folder, const char* name, bool loaded);

/*
**	Marks a mod's item as out of date, adding it when it has no unseen news. What `notes` (changelog.txt's format) says
**	of the releases above `installed` goes above the news. False when the screen is full.
*/
bool TF_News_Outdated(const char* folder,
                      const char* name,
                      const char* workshop,
                      const char* installed,
                      const char* newer,
                      const char* notes);

/*
**	The Workshop item a mod folder was downloaded as, or the one its whatsnew.ini names; false when neither says.
*/
bool TF_News_Workshop(const char* folder, char* out, size_t size);

/*
**	True for a folder Steam downloaded, which it also updates.
*/
bool TF_News_Steam_Copy(const char* folder);

int TF_News_Count(void);
const TfNewsItem* TF_News_Item(int index);

/*
**	Records every collected item as seen, so it isn't shown again.
*/
void TF_News_Seen(void);

#endif
