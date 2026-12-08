#ifndef TF_ONLINE_H
#define TF_ONLINE_H

#include <winsock2.h>

/*
**	TF Online (docs/tf-online.md): Steam lobbies for finding games and players, and a relay that carries the
**	launcher's LAN game to the players in a game lobby.
*/

const int TF_ONLINE_MAX_GAMES = 32;
const int TF_ONLINE_MAP_SIZE = 1024; // a game's published map, rules, map key and hash

/*
**	A game another player is hosting, as its Steam lobby describes it.
*/
struct TF_Online_Game
{
    unsigned long long Lobby;
    char Host[64];
    char Players[192];
    char Version[32];
    char Map[TF_ONLINE_MAP_SIZE];
    char Addons[256];
    int PlayerCount;
    bool Joinable;
    bool Mine;
    char Why[96];
};

/*
**	Hooks the launcher's connect and starts the Steam thread; runs once when the launcher loads the DLL. Dev and
**	beta builds write tf_online.log.
*/
const char* TF_Online_Install(void);

/*
**	Called for every datagram the launcher sends: forwards what belongs to a Steam player and echoes a lobby broadcast
**	back to the launcher, as on a LAN. True when it took the datagram, so the caller must not send it.
*/
bool TF_Online_Sendto(SOCKET s, const char* buf, int len, const sockaddr_in* to);

/*
**	True once Steam is running in the launcher with a logged-in user; the online page exists only then.
*/
bool TF_Online_Available(void);

/*
**	This machine's TF version and add-ons, as the lobbies compare them; set before hosting or listing.
*/
void TF_Online_Set_Identity(const char* version, const char* addons);

/*
**	The page opens and closes: while open, the game list refreshes.
*/
void TF_Online_Page_Open(void);
void TF_Online_Page_Close(void);

/*
**	Asks Steam for the current games; the list fills in a moment later.
*/
void TF_Online_Refresh(void);

/*
**	Opens a public game lobby for this player, or joins the listed game; the launcher's LAN screen does the rest.
*/
void TF_Online_Host(void);
void TF_Online_Join(unsigned long long lobby);

/*
**	Looks up the private game with a lobby code and joins it; Steam answers as for a Join.
*/
void TF_Online_Join_Code(const char* code);

/*
**	The host's lobby code: four digits make the game private and keep it off the list, empty makes it public.
*/
void TF_Online_Set_Code(const char* code);
void TF_Online_Code(char* out, int size);

/*
**	The host's name of the game this player last joined.
*/
void TF_Online_Joined_Host(char* out, int size);

/*
**	Leaves the game lobby, if any.
*/
void TF_Online_Leave(void);

/*
**	Copies the game list; returns how many were copied.
*/
int TF_Online_Games(TF_Online_Game* out, int max);

/*
**	A one-line status for the page: what the relay is doing, or what went wrong.
*/
void TF_Online_Status(char* out, int size);

/*
**	True while this player is hosting or has joined a game lobby.
*/
bool TF_Online_In_Game(void);

/*
**	True once match traffic has flowed in the game this player last hosted or joined, even after leaving it.
*/
bool TF_Online_Match_Played(void);

/*
**	True while this player hosts an online game.
*/
bool TF_Online_Hosting(void);

/*
**	The host's lobby map details, rules, map key, sliders and Workshop map hash, tab-separated; published with
**	its game.
*/
void TF_Online_Set_Map(const char* info);

/*
**	Counts finished Host and Join requests; `ok` says whether the last one worked.
*/
long TF_Online_Completed(bool* ok);

/*
**	Bumped whenever the game list or the status changes, so the page knows to redraw.
*/
long TF_Online_Generation(void);

#endif
