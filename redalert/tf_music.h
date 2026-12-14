#ifndef TF_MUSIC_H
#define TF_MUSIC_H

#include <windows.h>

/*
**	Installs the skirmish music and jukebox hooks; runs once when the launcher loads the DLL.
**	Returns a one-line result for the dev log.
*/
const char* TF_Music_Install(void);

/*
**	A faction's music choice (MIX, RA, TD, TS or RA2) from tf_music.ini, MIX when unset; `faction` is its key there:
**	ALLIES, SOVIETS, GDI, NOD, TSGDI or TSNOD.
*/
void TF_Music_Choice(const char* faction, char* value, DWORD size);

/*
**	This launcher sending a match launch (a new match, restart or load): a Random pick's music waits for its house.
*/
void TF_Music_Match_Launched(void);

/*
**	A lobby slot showing its faction: outside a match, forgets the house the last match resolved.
*/
void TF_Music_Lobby_Shown(void);

/*
**	Records the house the host's message names for this launcher's player: a Random pick's first track, waiting or
**	just served under another house's list (a save loaded mid-match), plays that house's choice.
*/
void TF_Music_Resolve_House(int house);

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
