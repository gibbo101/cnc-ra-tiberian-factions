#ifndef TF_CHANGELOG_H
#define TF_CHANGELOG_H

#include "tf_whatsnew.h"

/*
**	Every release's changes, for the launcher's CHANGELOG screen: the mod folder's changelog.txt, which
**	scripts/changelog_build.py writes from CHANGELOG.md (docs/whats-new.md).
*/
struct TfChangelogRelease
{
    char Version[16];
    char Date[16];    // YYYY-MM-DD; empty when the release has none
    int First, Count; // its lines
};

/*
**	Reads the file once; returns how many releases it holds, 0 when it is missing.
*/
int TF_Changelog_Load(const char* folder);

/*
**	A release, newest first; NULL past either end.
*/
const TfChangelogRelease* TF_Changelog_Release(int index);

/*
**	A release's lines, TfChangelogRelease::Count of them.
*/
const TfNewsLine* TF_Changelog_Lines(int index);

#endif
