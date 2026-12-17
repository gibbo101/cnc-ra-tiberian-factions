#ifndef TF_LOBBY_LAYOUT_H
#define TF_LOBBY_LAYOUT_H

/*
**	ClientG 1.153.745903's lobby player records, one per slot with the host's first, and its LAN lobby manager
**	(docs/lobby-difficulty-ram-spike.md). Read in-process by the launcher hooks and cross-process by the DLL.
*/
#define TF_LOBBY_RECORD_STRIDE 0xA8
// +0x50 is the team: 0-7, or 8 for a random pick. Range-checked only.
#define TF_LOBBY_OFF_TEAM 0x50
#define TF_LOBBY_MAX_TEAM 8
#define TF_LOBBY_OFF_DIFF 0x64
// +0x68 is the lobby colour, which ties a record array to this match.
#define TF_LOBBY_OFF_COLOR 0x68
// +0x5C is a byte, non-zero in an AI's record and 0 in a human's.
#define TF_LOBBY_OFF_IS_AI  0x5C
#define TF_LOBBY_MAX_COLORS 8

// +0x54 is the country in the client's numbering, HousesType + 2, or 42 for a random pick.
#define TF_LOBBY_OFF_HOUSE    0x54
#define TF_LOBBY_HOUSE_BIAS   2
#define TF_LOBBY_HOUSE_RANDOM 42

// The LAN lobby manager's fixed pointer; its player vector's begin and end; its state, TF_LAN_HOSTING or
// TF_LAN_JOINED; the host's selected map, whose name is an MSVC string at TF_LAN_MAP_NAME; and in a joined lobby the
// game's map name, an MSVC string at TF_LAN_GAME_MAP that follows the host's picks.
#define TF_LAN_MANAGER  0x1FA8874
#define TF_LAN_PLAYERS  0x1F0
#define TF_LAN_STATE    0x224
#define TF_LAN_HOSTING  3
#define TF_LAN_JOINED   4
#define TF_LAN_MAP      0x220
#define TF_LAN_MAP_NAME 0x1C
#define TF_LAN_GAME_MAP 0xD0

// A co-op seat's lobby colour: the colour Red Alert's house table gives Multi1, Multi2 and on.
static const int TF_COOP_SEAT_COLOR[8] = {0, 1, 2, 3, 4, 6, 5, 7};

#endif
