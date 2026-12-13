#ifndef TF_MUSIC_H
#define TF_MUSIC_H

#include <windows.h>

/*
**	Installs the skirmish music and jukebox hooks; runs once when the launcher loads the DLL.
**	Returns a one-line result for the dev log.
*/
const char* TF_Music_Install(void);

/*
**	A lobby faction value's key in the settings files (ALLIES, SOVIETS, GDI, NOD, TSGDI, TSNOD); the value is the
**	country row plus two, so a house's is its HousesType plus two. NULL for TD's own rows and anything unknown.
*/
const char* TF_Faction_Key(int lobby_faction);

/*
**	A faction's music choice (MIX, RA, TD, TS or RA2) from tf_music.ini, MIX when unset; `faction` is its key there:
**	ALLIES, SOVIETS, GDI, NOD or TSGDI.
*/
void TF_Music_Choice(const char* faction, char* value, DWORD size);

/*
**	Saves a faction's music choice; MIX clears its key, the default.
*/
void TF_Music_Set_Choice(const char* faction, const char* choice);

/*
**	True when the launcher can play the family's tracks: TF's import was in place as the game started
**	(tf_music_import.h), or another loaded mod's music folder holds them.
*/
bool TF_Music_Present(int family);

/*
**	True when the launcher can play every track of the family's expansion, the same two ways.
*/
bool TF_Music_Expansion_Present(int family);

#endif
