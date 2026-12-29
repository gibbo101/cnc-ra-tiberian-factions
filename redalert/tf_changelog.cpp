/*
**	Reads changelog.txt: a line's first character says what it is, @ a release, # a section, a space its text.
*/
#include "function.h"
#include "tf_changelog.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

    const char CHANGELOG_FILE[] = "changelog.txt";

    std::vector<TfChangelogRelease> Releases;
    std::vector<TfNewsLine> Lines;

    /*
**	Starts a release from its version and date; a line without a version is skipped.
*/
    void Add_Release(const char* text)
    {
        TfChangelogRelease release;
        memset(&release, 0, sizeof(release));
        if (sscanf(text, "%15s %15s", release.Version, release.Date) < 1) {
            return;
        }
        release.First = (int)Lines.size();
        Releases.push_back(release);
    }

} // namespace

int TF_Changelog_Load(const char* folder)
{
    if (!Releases.empty()) {
        return (int)Releases.size();
    }
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\%s", folder, CHANGELOG_FILE);
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    char text[160];
    while (fgets(text, sizeof(text), file) != NULL) {
        text[strcspn(text, "\r\n")] = 0;
        if (text[0] == '@') {
            Add_Release(text + 1);
        } else if (text[0] != 0 && !Releases.empty()) {
            TfNewsLine line;
            TF_News_Set_Line(&line, text + 1, (int)strlen(text + 1), text[0] == '#');
            Lines.push_back(line);
            Releases.back().Count++;
        }
    }
    fclose(file);
    return (int)Releases.size();
}

const TfChangelogRelease* TF_Changelog_Release(int index)
{
    return index >= 0 && index < (int)Releases.size() ? &Releases[index] : NULL;
}

const TfNewsLine* TF_Changelog_Lines(int index)
{
    const TfChangelogRelease* release = TF_Changelog_Release(index);
    return release != NULL && release->Count > 0 ? &Lines[release->First] : NULL;
}
