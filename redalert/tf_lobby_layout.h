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

// The LAN lobby manager's pointer, player vector, state (hosting or joined), the host's map pick and, joined, the
// game's map name; both names are MSVC strings.
#define TF_LAN_MANAGER  0x1FA8874
#define TF_LAN_PLAYERS  0x1F0
#define TF_LAN_STATE    0x224
#define TF_LAN_HOSTING  3
#define TF_LAN_JOINED   4
#define TF_LAN_MAP      0x220
#define TF_LAN_MAP_NAME 0x1C
#define TF_LAN_MAP_SEATS 0xD4
#define TF_LAN_GAME_MAP 0xD0

// The host's launch stage (0 none, 1 waiting for every player's lock), whether all have locked, and the open seats.
#define TF_LAN_LAUNCH   0x22C
#define TF_LAN_LAUNCHED 1
#define TF_LAN_LOCKED   0x4C
#define TF_LAN_SEATS    0x270
// +0x5E is a byte, set once a player has locked for the launch.
#define TF_LOBBY_OFF_LOCKED 0x5E

// A co-op seat's lobby colour: the colour Red Alert's house table gives Multi1, Multi2 and on.
static const int TF_COOP_SEAT_COLOR[8] = {0, 1, 2, 3, 4, 6, 5, 7};

#endif
