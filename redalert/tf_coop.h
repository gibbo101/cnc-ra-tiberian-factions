#ifndef TF_COOP_H
#define TF_COOP_H

// Co-op missions: a multiplayer map with [Basic] IsCoopMode=yes plays its script as in the campaign, with the
// humans as one team (docs/coop-missions-design.md). Include after function.h.

// True while the scenario is a co-op mission.
bool TF_Coop_Mission(void);

const int TF_COOP_AI_ORDER = 256; // added to a lobby AI's colour in a co-op mission, so houses go to the humans first

// True where a map's script runs as in the campaign: single player, or a co-op mission.
bool TF_Scripted(void);

// True for a house a co-op mission's map owns rather than a lobby player.
bool TF_Coop_Scenario_House(HouseClass const* house);

// True for a human player's house in a co-op mission.
bool TF_Coop_Human(HouseClass const* house);

// True when a co-op player has nothing left to fight with: no unit, soldier, ship or base building, arriving ones
// included. Civilians and civilian buildings don't count, but Einstein does; a TD gunboat doesn't, as in TD.
bool TF_Coop_Wiped_Out(HouseClass const* house);

// Forgets the last scenario's co-op state.
void TF_Coop_Clear(void);

// True when `ini` is a co-op map started from a multiplayer lobby.
bool TF_Coop_Map(CCINIClass& ini);

// After the houses are read: notes a co-op map, its human houses' credits and tech, and the players its houses ally
// with; a co-op mission has the campaign's AI and rules rather than the lobby's, and no crates.
void TF_Coop_Read(CCINIClass& ini, int lobby_tech);

// A human house's starting credits and tech level in a co-op mission: the map's when its section sets them, else
// the lobby's.
int TF_Coop_Credits(HousesType house, int lobby);
int TF_Coop_Tech_Level(HousesType house, int lobby);

// Allies every human player with every other, whatever teams the lobby gave them.
void TF_Coop_Ally_Humans(void);

// True for a house on the humans' side of a co-op mission: a human, a house allied with one, or none named.
bool TF_Coop_Humans_Side(HousesType house);

// Flags every human player to win, or to lose: a co-op mission's win and lose actions are the team's.
void TF_Coop_Flag_Humans(bool win);

// A player who leaves a co-op mission: their house stays, under no one's control, and builds or attacks nothing.
void TF_Coop_Leave(HouseClass* house);

// Marks every human player defeated, so the match's end reports each of them as having lost.
void TF_Coop_Defeat_Humans(void);

// Runs an action aimed at the player once for each human player in a co-op mission; false when it is not one.
bool TF_Coop_Each_Human(TActionClass& action, HousesType house, ObjectClass* object, int id, CELL cell);

// Where a human's camera starts in a co-op mission: `average` when it is in sight beside their own units, else their
// largest group, else where their first team arrives, else the map's home cell, else `average`.
CELL TF_Coop_Start_Cell(HousesType house, CELL average);

// Shows every human the map within `range` cells of `cell`; false, doing nothing, outside a co-op mission.
bool TF_Coop_Reveal(CELL cell, int range);

// The humans' first sight of a map house's object springs its discovery events once, as the player's does in the
// campaign. Call last: the events may destroy the object.
void TF_Coop_Discovered(TechnoClass* techno, HouseClass* house);

// True when `object` belongs to a human whose unit stands in for the player that entry event names: in a co-op mission
// any human counts, unless the event's trigger needs two players who are both still playing to enter.
bool TF_Coop_Enters_For(TEventClass const* event, ObjectClass const* object);

// True when a human has seen `techno` and none has it selected: the player alone outside a co-op mission.
bool TF_Coop_Seen_Unselected(TechnoClass const* techno);

// The key a message is sent once by: per message, and in a co-op mission per player too.
long long TF_Coop_Message_Key(long long id, HouseClass const* player);

// Writes the co-op state into a saved game.
void TF_Coop_Save(Pipe& file);

// Reads what TF_Coop_Save wrote, giving a co-op mission the campaign's AI again.
void TF_Coop_Load(Straw& file);

#endif
