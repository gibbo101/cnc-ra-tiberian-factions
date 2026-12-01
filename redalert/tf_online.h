#ifndef TF_ONLINE_H
#define TF_ONLINE_H

#include <winsock2.h>

/*
**	TF Online (docs/tf-online.md): Steam lobbies for finding games and players, and a relay that carries the
**	launcher's LAN game to the players in a game lobby.
*/

const int TF_ONLINE_MAX_GAMES = 32;
const int TF_ONLINE_MAX_PEOPLE = 64;

/*
**	A game another player is hosting, as its Steam lobby describes it.
*/
struct TF_Online_Game
{
    unsigned long long Lobby;
    char Host[64];
    char Players[192];
    char Version[32];
    char Map[384];
    char Addons[256];
    int PlayerCount;
    bool Joinable;
    bool Mine;
    char Why[96];
};

/*
**	A player with the online page open or in an online game.
*/
struct TF_Online_Person
{
    char Name[64];
    char Doing[32];
};

/*
**	Hooks the launcher's connect and starts the Steam thread; runs once when the launcher loads the DLL. Dev and
**	beta builds write tf_online.log.
*/
const char* TF_Online_Install(void);

/*
**	Called for every datagram the launcher sends: forwards what belongs to a Steam player. True when it took the
**	datagram, so the caller must not send it.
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
**	The page opens and closes: while open, the player is in the who's-online lobby and the game list refreshes.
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
**	Leaves the game lobby, if any.
*/
void TF_Online_Leave(void);

/*
**	Copies the game list and the who's-online list; return how many were copied.
*/
int TF_Online_Games(TF_Online_Game* out, int max);
int TF_Online_People(TF_Online_Person* out, int max);

/*
**	A one-line status for the page: what the relay is doing, or what went wrong.
*/
void TF_Online_Status(char* out, int size);

/*
**	True while this player is hosting or has joined a game lobby.
*/
bool TF_Online_In_Game(void);

/*
**	True while match traffic is flowing for this player's online game.
*/
bool TF_Online_In_Match(void);

/*
**	True while this player hosts an online game.
*/
bool TF_Online_Hosting(void);

/*
**	The host's lobby map, mode, players, climate and size, tab-separated; published with its game.
*/
void TF_Online_Set_Map(const char* info);

/*
**	Counts finished Host and Join requests; `ok` says whether the last one worked.
*/
long TF_Online_Completed(bool* ok);

/*
**	Bumped whenever the game or people list changes, so the page knows to redraw.
*/
long TF_Online_Generation(void);

#endif
