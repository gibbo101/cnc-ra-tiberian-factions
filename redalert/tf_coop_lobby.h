#ifndef TF_COOP_LOBBY_H
#define TF_COOP_LOBBY_H

// Starts the LAN lobby's co-op lock on the launcher's UI thread, on a launcher build it knows; runs once the main
// menu is built.
void TF_Coop_Lobby_Start(void);

// The LAN lobby's map as the host last picked it, an entry or custom map name; NULL with no lobby or no map.
const char* TF_Lan_Map_Name(void);

// True while the LAN lobby's selected map is a co-op map, for the host and the players who join; `sides_set` when
// the map also gives every seat its side.
bool TF_Lan_Coop_Selected(bool* sides_set);

// The co-op mission's title while the last LAN lobby closed on a co-op map; NULL otherwise.
const wchar_t* TF_Coop_Match_Title(void);

// The briefing of the co-op mission being played over LAN, with its title; NULL in any other match.
const wchar_t* TF_Coop_Match_Briefing(const wchar_t** title);

// True when `name`, an entry or custom map name, is a co-op map.
bool TF_Lobby_Coop_Map(const char* name);

// Forgets the co-op mission played last, so no later match's pause menu shows its briefing.
void TF_Coop_Match_Forget(void);

#endif
