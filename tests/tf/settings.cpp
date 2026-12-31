/*
**	The player's switches, their defaults and who they reach (docs/player-settings.md).
*/
#include "function.h"
#include "tf_settings.h"
#include "tf_test.h"

TF_TEST(Settings_are_on_without_a_file)
{
    TF_Settings_Load(false);
    CHECK(!TF_AI_Classic());
    CHECK(TF_AI_Fair_Fog());
    CHECK(TF_AI_Staged_Waves());
    CHECK(TF_AI_Naval());
    CHECK(TF_AI_Early_Radar());
    CHECK(TF_Units_AStar());
    CHECK(TF_Units_Give_Way());
    CHECK(TF_Units_Harvesters());
    CHECK(TF_Units_See_Through());
    CHECK(TF_Environment_Spills());
    CHECK(TF_Environment_Takeover());
}

TF_TEST(Settings_the_environment_switches_work_apart)
{
    TF_Test_Write("tf_settings.ini", "[Environment]\r\nSpills=0\r\n");
    TF_Settings_Load(false);
    CHECK(!TF_Environment_Spills());
    CHECK(TF_Environment_Takeover());
    TF_Test_Write("tf_settings.ini", "[Environment]\r\nTakeover=0\r\n");
    TF_Settings_Load(true);
    CHECK(TF_Environment_Spills());
    CHECK(!TF_Environment_Takeover());
}

TF_TEST(Settings_classic_ai_turns_every_ai_switch_off)
{
    TF_Test_Write("tf_settings.ini", "[AI]\r\nTFAI=0\r\nFairFog=1\r\n");
    TF_Settings_Load(false);
    CHECK(TF_AI_Classic());
    CHECK(!TF_AI_Fair_Fog());
    CHECK(!TF_AI_Staged_Waves());
    CHECK(!TF_AI_Naval());
    CHECK(!TF_AI_Early_Radar());
    CHECK(TF_Units_AStar());
}

TF_TEST(Settings_one_switch_leaves_the_rest_alone)
{
    TF_Test_Write("tf_settings.ini", "[AI]\r\nNaval=0\r\n[Units]\r\nGiveWay=0\r\n");
    TF_Settings_Load(false);
    CHECK(!TF_AI_Naval());
    CHECK(TF_AI_Fair_Fog());
    CHECK(!TF_Units_Give_Way());
    CHECK(TF_Units_AStar());
}

TF_TEST(Settings_a_campaign_keeps_its_ai_but_takes_the_unit_switches)
{
    TF_Test_Write("tf_settings.ini", "[AI]\r\nTFAI=0\r\n[Units]\r\nAStar=0\r\n");
    TF_Settings_Load(true);
    CHECK(!TF_AI_Classic());
    CHECK(TF_AI_Fair_Fog());
    CHECK(TF_AI_Naval());
    CHECK(!TF_Units_AStar());
}

TF_TEST(Settings_a_switch_saves_and_its_default_clears_it)
{
    char text[16];
    TF_Setting_Set("Units", "AStar", false);
    CHECK(!TF_Setting_On("Units", "AStar"));
    TF_Setting_Text("Units", "AStar", text, sizeof(text));
    CHECK_TEXT(text, "0");
    TF_Setting_Set("Units", "AStar", true);
    CHECK(TF_Setting_On("Units", "AStar"));
    TF_Setting_Text("Units", "AStar", text, sizeof(text));
    CHECK_TEXT(text, "");
}

TF_TEST(Settings_a_launchers_sidebar_choice_beats_the_hosts)
{
    TF_Test_Write("tf_settings.ini", "[Sidebar]\r\nVanillaOrder=0\r\n");
    TF_Settings_Load(false);
    CHECK(TF_Sidebar_Sorts_By_Price(HOUSE_MULTI1));
    CHECK(TF_Shows_Range_Rings(HOUSE_MULTI1));
    TF_Settings_Take_Sidebar(HOUSE_MULTI2, TF_SIDEBAR_SENT);
    CHECK(!TF_Sidebar_Sorts_By_Price(HOUSE_MULTI2));
    CHECK(!TF_Shows_Range_Rings(HOUSE_MULTI2));
    CHECK(TF_Sidebar_Sorts_By_Price(HOUSE_MULTI1));
}

TF_TEST(Settings_a_choice_without_the_sent_mark_is_ignored)
{
    TF_Settings_Load(false);
    TF_Settings_Take_Sidebar(HOUSE_MULTI1, TF_SIDEBAR_SORT_BY_PRICE);
    CHECK(!TF_Sidebar_Sorts_By_Price(HOUSE_MULTI1));
    TF_Settings_Take_Sidebar(-1, TF_SIDEBAR_SENT);
    TF_Settings_Take_Sidebar(TF_SETTINGS_MAX_HOUSES, TF_SIDEBAR_SENT);
}

TF_TEST(Settings_a_sent_sidebar_choice_ends_with_its_match)
{
    TF_Settings_Load(false);
    TF_Settings_Take_Sidebar(HOUSE_MULTI1, TF_SIDEBAR_SENT | TF_SIDEBAR_SORT_BY_PRICE);
    CHECK(TF_Sidebar_Sorts_By_Price(HOUSE_MULTI1));
    TF_Settings_Load(false);
    CHECK(!TF_Sidebar_Sorts_By_Price(HOUSE_MULTI1));
}
