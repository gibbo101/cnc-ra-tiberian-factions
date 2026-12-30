/*
**	Long lines and long team orders in a map's file.
*/
#include "function.h"
#include "tables.h"
#include "tf_grid.h"
#include "tf_test.h"
#include "xstraw.h"

#include <string>

namespace
{
    // A team's line in a map's [TeamTypes]: one jeep, with `count` orders, each `mission` with its own number.
    std::string Team_Line(int count, int mission)
    {
        std::string line = "2,0,7,0,0,1,-1,1,JEEP:1," + std::to_string(count);
        for (int i = 0; i < count; i++) {
            line += "," + std::to_string(mission) + ":" + std::to_string(i + 1);
        }
        return line;
    }

    // Reads a line into `team`, which strtok splits in place.
    void Fill(TeamTypeClass* team, std::string line)
    {
        line.push_back(0);
        team->Fill_In((char*)"TEAM", &line[0]);
    }
} // namespace

TF_TEST(Missions_a_team_keeps_the_orders_it_has_room_for)
{
    TF_Test_Tables();
    int format = NewINIFormat;
    NewINIFormat = 3;
    TeamTypeClass* team = new TeamTypeClass;
    TeamTypeClass* next = new TeamTypeClass;
    Fill(next, Team_Line(2, TMISSION_MOVE));
    Fill(team, Team_Line(TeamTypeClass::MAX_TEAM_MISSIONS + 30, TMISSION_MOVE));
    CHECK_EQ(team->MissionCount, TeamTypeClass::MAX_TEAM_MISSIONS);
    CHECK_EQ(team->MissionList[0].Mission, TMISSION_MOVE);
    CHECK_EQ(team->MissionList[TeamTypeClass::MAX_TEAM_MISSIONS - 1].Data.Value, TeamTypeClass::MAX_TEAM_MISSIONS);
    CHECK_EQ(team->ClassCount, 1);
    CHECK_EQ(team->Members[0].Quantity, 1);
    CHECK_EQ(next->MissionCount, 2);
    CHECK_EQ(next->MissionList[1].Data.Value, 2);
    CHECK_EQ(next->House, HOUSE_USSR);
    delete team;
    delete next;
    NewINIFormat = format;
}

TF_TEST(Missions_a_teams_cell_is_read_on_the_files_grid)
{
    TF_Test_Tables();
    int format = NewINIFormat;
    NewINIFormat = 3;
    TeamTypeClass* team = new TeamTypeClass;
    Fill(team, "2,0,7,0,0,1,-1,1,JEEP:1,1," + std::to_string(TMISSION_MOVECELL) + ":" + std::to_string(128 * 9 + 4));
    CHECK_EQ(team->MissionList[0].Data.Value, XY_Cell(4, 9));
    delete team;
    NewINIFormat = format;
}

TF_TEST(Missions_a_line_of_250_characters_is_read_whole)
{
    std::string value(240, 'x');
    value += "end";
    std::string text = "[Basic]\r\nLong=" + value + "\r\nAfter=1\r\n";
    CCINIClass ini;
    BufferStraw straw(&text[0], (int)text.size());
    ini.Load(straw, false);
    char read[512];
    ini.Get_String("Basic", "Long", "", read, sizeof(read));
    CHECK_TEXT(read, value.c_str());
    CHECK_EQ(ini.Get_Int("Basic", "After", 0), 1);
}
