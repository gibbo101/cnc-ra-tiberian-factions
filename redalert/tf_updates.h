#ifndef TF_UPDATES_H
#define TF_UPDATES_H

/*
**	Asks Steam which version of each Workshop item is the newest, without waiting (docs/whats-new.md). Offline, or
**	without an answer in time, no item has a newer version.
*/
void TF_Updates_Begin(void);
void TF_Updates_Add(const char* workshop);
void TF_Updates_Ask(void);

/*
**	True once Steam has answered, or won't.
*/
bool TF_Updates_Ready(void);

/*
**	True when the item's newest version is above `high` and `low`, a copy's ccmod.json version.
*/
bool TF_Updates_Newer(const char* workshop, int high, int low, int* new_high, int* new_low);

/*
**	The changes the item's page carries, newest release first in changelog.txt's format; empty when it has none.
*/
const char* TF_Updates_Notes(const char* workshop);

#endif
