#ifndef TF_COOP_LOBBY_H
#define TF_COOP_LOBBY_H

// Starts the LAN lobby's co-op lock on the launcher's UI thread, on a launcher build it knows; runs once the main
// menu is built.
void TF_Coop_Lobby_Start(void);

// The LAN lobby's selected map, an entry or custom map name; NULL with no lobby or no map.
const char* TF_Lan_Map_Name(void);

#endif
