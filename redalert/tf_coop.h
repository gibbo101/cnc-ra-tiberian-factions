#ifndef TF_COOP_H
#define TF_COOP_H

// Co-op missions: a multiplayer map with [Basic] IsCoopMode=yes plays its script as in the campaign, with the
// humans as one team (docs/coop-missions-design.md). Include after function.h.

// True while the scenario is a co-op mission.
bool TF_Coop_Mission(void);

// True where a map's script runs as in the campaign: single player, or a co-op mission.
bool TF_Scripted(void);

// True for a house a co-op mission's map owns rather than a lobby player.
bool TF_Coop_Scenario_House(HouseClass const* house);

// True for a human player's house in a co-op mission.
bool TF_Coop_Human(HouseClass const* house);

// Forgets the last scenario's co-op state.
void TF_Coop_Clear(void);

// After the houses are read: notes a co-op map, its human houses' credits and tech, and the players its houses ally
// with; a co-op mission has no crates and evacuates civilians as the campaign does.
void TF_Coop_Read(CCINIClass& ini, int lobby_tech);

// A human house's starting credits and tech level in a co-op mission: the map's when its section sets them, else
// the lobby's.
int TF_Coop_Credits(HousesType house, int lobby);
int TF_Coop_Tech_Level(HousesType house, int lobby);

// Allies every human player with every other, whatever teams the lobby gave them.
void TF_Coop_Ally_Humans(void);

// Flags every human player to win, or to lose: a co-op mission's win and lose actions are the team's.
void TF_Coop_Flag_Humans(bool win);

// Marks every human player defeated, so the match's end reports each of them as having lost.
void TF_Coop_Defeat_Humans(void);

// Runs an action aimed at the player once for each human player in a co-op mission; false when it is not one.
bool TF_Coop_Each_Human(TActionClass& action, HousesType house, ObjectClass* object, int id, CELL cell);

// A human's first sight of a map house's object springs its discovery events, as the player's does in the campaign.
void TF_Coop_Discovered(TechnoClass* techno, HouseClass* house);

// The key a message is sent once by: per message, and in a co-op mission per player too.
long long TF_Coop_Message_Key(long long id, HouseClass const* player);

#if TF_DEV_BUILD
// Dev: writes each lobby player's house and end state to tf_coop.log, with why.
void TF_Coop_Log_State(char const* why);
#endif

#endif
