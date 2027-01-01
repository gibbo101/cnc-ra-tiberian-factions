#ifndef TF_TEST_HOST_H
#define TF_TEST_HOST_H

#include "function.h"

#include <string>
#include <vector>

/*
**	Plays the mod without the launcher (docs/testing.md): starts a skirmish as InstanceServerG does and steps it a
**	frame at a time. One game a run, as the game's own code keeps state from one to the next.
*/
struct TfHostPlayer
{
    HousesType Country; // the lobby row: HOUSE_SPAIN plays GDI and HOUSE_GREECE Nod
    bool IsAI;
    int Team;
};

struct TfHostGame
{
    TfHostGame(void)
        : Seed(1)
        , Credits(5000)
        , Campaign(false)
    {
    }

    std::string Map; // the scenario file's name
    std::vector<TfHostPlayer> Players;
    unsigned Seed;
    int Credits;
    bool Campaign; // a single player mission, which has no Players
};

/*
**	Starts the game; false, with the reason printed, when the game's files are missing or it refuses the map.
**	TF_TEST_INSTALL is the RED_ALERT folder of the Remastered Collection's data.
*/
bool TF_Host_Start(const TfHostGame& game);

/*
**	Plays one frame. A side wiped out doesn't end the game, which goes on until the caller stops.
*/
void TF_Host_Step(void);

/*
**	Saves the game to the file and loads it again, as the launcher does.
*/
bool TF_Host_Reload(const TfHostGame& game, const char* file);

/*
**	A checksum of every object, house and random number so far, folded with what the launcher was sent: the same for
**	two runs only when both played out alike.
*/
unsigned long long TF_Host_Checksum(void);

/*
**	The house a player of the game plays, by its place in TfHostGame::Players.
*/
HouseClass* TF_Host_House(int player);

/*
**	The size the launcher is told to draw a piece of art at in a player's view: false when it isn't drawn.
*/
bool TF_Host_Drawn(int player, const char* art, int& width, int& height);

/*
**	How often the launcher was told to say the announcer's line, by event name, to this player.
*/
int TF_Host_Heard(int player, const char* line);

/*
**	Forgets the announcer's lines so far, so a scene counts only its own.
*/
void TF_Host_Forget_Speech(void);

/*
**	How many times the launcher was told that a player is beaten.
*/
int TF_Host_Defeats(void);

/*
**	Prints a text at once, so a crash later doesn't lose it.
*/
void TF_Host_Say(const char* format, ...);

/*
**	Ends the program with `code`, without the mod's exit handlers, which expect the launcher.
*/
void TF_Host_Exit(int code);

#endif
