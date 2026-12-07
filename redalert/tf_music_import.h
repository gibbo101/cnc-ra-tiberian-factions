/*
**	Music imported from the player's own Tiberian Sun and Red Alert 2 installs (docs/music-import.md).
*/
#ifndef TF_MUSIC_IMPORT_H
#define TF_MUSIC_IMPORT_H

#include <cstddef>

enum TfMusicFamily
{
    TF_MUSIC_TS,  // Tiberian Sun and Firestorm
    TF_MUSIC_RA2, // Red Alert 2 and Yuri's Revenge
    TF_MUSIC_FAMILIES
};

enum TfMusicState
{
    TF_MUSIC_NO_INSTALL,   // the game isn't found on this machine
    TF_MUSIC_READY,        // found, not imported
    TF_MUSIC_UNRECOGNISED, // found, but its music matches no known release
    TF_MUSIC_IMPORTING,
    TF_MUSIC_OFF, // imported, switched off
    TF_MUSIC_ON
};

enum TfMusicPick
{
    TF_MUSIC_PICK_NONE,
    TF_MUSIC_PICK_OPEN,         // the folder picker is open
    TF_MUSIC_PICK_CHECKING,     // checking the picked folder's music
    TF_MUSIC_PICK_CANCELLED,
    TF_MUSIC_PICK_FOUND,        // the folder holds the family's known music, saved for the install search
    TF_MUSIC_PICK_FAILED,       // the folder picker couldn't open, or the folder couldn't be checked
    TF_MUSIC_PICK_OTHER_GAME,   // the folder holds the other family's game
    TF_MUSIC_PICK_NO_GAME,      // the folder holds neither game
    TF_MUSIC_PICK_UNRECOGNISED, // the family's music archive is there, but matches no known release
};

/*
**	The family's state on this machine; the install search runs once a session unless `rescan`.
*/
TfMusicState TF_Music_State(int family, bool rescan = false);

/*
**	Opens a folder picker for the family's install on its own thread; when one is already open, brings it to the
**	front and returns false.
*/
bool TF_Music_Browse(int family);

/*
**	The family's pick while it runs: OPEN or CHECKING, else NONE.
*/
TfMusicPick TF_Music_Pick_State(int family);

/*
**	The family's finished pick, handed over once, NONE until there is one; a found install is searched for again.
*/
TfMusicPick TF_Music_Take_Pick(int family);

/*
**	Starts converting the family's music on a worker thread; false when it is already running or the game isn't
**	found. The percentage done, 0 to 100, while it runs.
*/
bool TF_Music_Start_Import(int family);
int TF_Music_Import_Percent(int family);

/*
**	Stops the family's running import early; it then imports nothing.
*/
void TF_Music_Cancel_Import(int family);

/*
**	Switches imported music on or off for the next start of the game, and puts its tracks in place or takes them out.
*/
void TF_Music_Set_On(int family, bool on);

/*
**	True when the family's tracks were in the mod's music folder before this session's DLL loaded: the launcher
**	indexes loose files only as it starts.
*/
bool TF_Music_Loaded(int family);

/*
**	True when every track of the family's expansion was in place as this session's DLL loaded.
*/
bool TF_Music_Expansion_Loaded(int family);

/*
**	The family of an imported track named by its file, with or without the extension, and whether it is the
**	expansion's; -1 for any other file.
*/
int TF_Music_Track_Family(const char* file, bool* expansion);

/*
**	Puts each switched-on family's converted tracks in the mod's own music folder, and takes out the rest; run as
**	the launcher loads the DLL (`at_load`, any copying left to a worker), after an import and when one is switched.
*/
void TF_Music_Place(bool at_load);

#endif
