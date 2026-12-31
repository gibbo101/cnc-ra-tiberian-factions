#ifndef TF_SETTINGS_H
#define TF_SETTINGS_H

#include <stddef.h>

/*
**	The player's switches in Documents/CnCRemastered/tf_settings.ini (docs/player-settings.md). The match reads the
**	file once at its start; per-frame sites ask the functions below and never read the file.
*/
const int TF_SETTINGS_MAX_HOUSES = 32;
const char TF_SETTINGS_FILE[] = "tf_settings.ini";

/*
**	A lobby faction value's key in the settings files (ALLIES, SOVIETS, GDI, NOD, TSGDI, TSNOD); the value is the
**	country row plus two. NULL for TD's own rows and anything unknown.
*/
const char* TF_Faction_Key(int lobby_faction);

/*
**	A house's key in the settings files, by the house it acts as: Spain and Greece are Allies here, unlike the
**	lobby rows of their names. NULL for any other house.
*/
const char* TF_House_Faction_Key(int house);

/*
**	The side's name as the player reads it, by the house it acts as.
*/
const char* TF_House_Side_Name(int house);

/*
**	The full path of a file in Documents/CnCRemastered; false without a user profile.
*/
bool TF_Documents_Path(const char* file, char* path, size_t size);

/*
**	Reads tf_settings.ini for the match and clears every house's sent choices; runs as a match starts or a save
**	loads. The campaign keeps every AI switch on.
*/
void TF_Settings_Load(bool campaign);

/*
**	Gives the computer houses the campaign's AI whatever the player's switches, for a mission found to be scripted.
*/
void TF_Settings_Campaign_AI(void);

/*
**	The AI switches, from the host's file as the match read it: Classic AI (vanilla's decisions, which turns the
**	others off), fair fog with scouting, staged attack waves, naval, an early radar.
*/
bool TF_AI_Classic(void);
bool TF_AI_Fair_Fog(void);
bool TF_AI_Staged_Waves(void);
bool TF_AI_Naval(void);
bool TF_AI_Early_Radar(void);

/*
**	The unit switches, from the host's file as the match read it, the campaign included: A* pathfinding, giving
**	way at chokepoints, the harvester fixes, cloaked objects drawn see-through for their own side.
*/
bool TF_Units_AStar(void);
bool TF_Units_Give_Way(void);
bool TF_Units_Harvesters(void);
bool TF_Units_See_Through(void);

/*
**	The environment switches, from the host's file as the match read it, the campaign included: silos and refineries
**	spilling what they held, and Tiberium taking over Ore.
*/
bool TF_Environment_Spills(void);
bool TF_Environment_Takeover(void);

/*
**	A launcher's sidebar switches travel to the host as mod command 4 at x = this mark, y = these bits.
*/
const int TF_SIDEBAR_CHOICE_MARK = 0x7E57;
const int TF_SIDEBAR_SORT_BY_PRICE = 0x1;
const int TF_SIDEBAR_RANGE_RINGS = 0x4;
const int TF_SIDEBAR_SENT = 0x100;

/*
**	This machine's sidebar switches as the bits a launcher sends, read from the file now.
*/
int TF_Settings_Sidebar_Bits(void);

/*
**	Host side: keeps a house's sidebar bits from its launcher, for this match.
*/
void TF_Settings_Take_Sidebar(int house, int bits);

/*
**	Whether a house's player sorts the sidebar by cost, wants faction badges, range rings and the power button: its
**	launcher's choice when sent this match, else the host's file as the match read it.
*/
bool TF_Sidebar_Sorts_By_Price(int house);
bool TF_Shows_Range_Rings(int house);

/*
**	One switch as the file holds it now: on unless its key says 0.
*/
bool TF_Setting_On(const char* section, const char* key);

/*
**	Saves one switch; on clears its key, the default. The match reads it at its next start.
*/
void TF_Setting_Set(const char* section, const char* key, bool on);

/*
**	A key's text as the file holds it now, empty when it is missing, and saving one.
*/
void TF_Setting_Text(const char* section, const char* key, char* out, size_t size);
void TF_Setting_Set_Text(const char* section, const char* key, const char* text);

#endif
