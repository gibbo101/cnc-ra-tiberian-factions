/*
**	Which campaign, tab and number each mission shows under on the CAMPAIGNS page.
*/
#include "function.h"
#include "tf_campaigns.h"
#include "tf_test.h"

TF_TEST(Campaigns_own_their_mission_numbers)
{
    CHECK_EQ(TF_Campaign_Of_Mission(0), TF_CAMPAIGN_COUNT);
    CHECK_EQ(TF_Campaign_Of_Mission(1), TF_CAMPAIGN_TF);
    CHECK_EQ(TF_Campaign_Of_Mission(99), TF_CAMPAIGN_TF);
    CHECK_EQ(TF_Campaign_Of_Mission(100), TF_CAMPAIGN_COUNT);
    CHECK_EQ(TF_Campaign_Of_Mission(101), TF_CAMPAIGN_RA_DUST);
    CHECK_EQ(TF_Campaign_Of_Mission(299), TF_CAMPAIGN_RA_DUST);
    CHECK_EQ(TF_Campaign_Of_Mission(301), TF_CAMPAIGN_TD_DUST);
    CHECK_EQ(TF_Campaign_Of_Mission(401), TF_CAMPAIGN_TD);
    CHECK_EQ(TF_Campaign_Of_Mission(599), TF_CAMPAIGN_TD);
    CHECK_EQ(TF_Campaign_Of_Mission(600), TF_CAMPAIGN_COUNT);
}

TF_TEST(Campaigns_a_low_number_on_a_red_alert_side_is_red_alerts)
{
    CHECK_EQ(TF_Campaign_Of_Instance(5, false), TF_CAMPAIGN_RA);
    CHECK_EQ(TF_Campaign_Of_Instance(5, true), TF_CAMPAIGN_TF);
    CHECK_EQ(TF_Campaign_Of_Instance(405, false), TF_CAMPAIGN_TD);
}

TF_TEST(Campaigns_a_mission_shows_its_place_in_its_side)
{
    CHECK_EQ(TF_Campaign_Mission_Number(7), 7);
    CHECK_EQ(TF_Campaign_Mission_Number(101), 1);
    CHECK_EQ(TF_Campaign_Mission_Number(214), 14);
    CHECK_EQ(TF_Campaign_Mission_Number(415), 15);
    CHECK_EQ(TF_Campaign_Mission_Number(513), 13);
}

TF_TEST(Campaigns_td_bonus_sets_count_from_one_gdi_first)
{
    CHECK_EQ(TF_Campaign_Mission_Number(421), 1);
    CHECK_EQ(TF_Campaign_Mission_Number(427), 7);
    CHECK_EQ(TF_Campaign_Mission_Number(521), 8);
    CHECK_EQ(TF_Campaign_Mission_Number(441), 1);
    CHECK_EQ(TF_Campaign_Mission_Number(541), 7);
    CHECK_EQ(TF_Campaign_Mission_Number(461), 1);
    CHECK_EQ(TF_Campaign_Mission_Number(561), 6);
    CHECK_TEXT(TF_Campaign_Bonus_Label(421), "TEXT_TF_LABEL_COVERT");
    CHECK_TEXT(TF_Campaign_Bonus_Label(541), "TEXT_TF_LABEL_SPECIAL");
    CHECK_TEXT(TF_Campaign_Bonus_Label(461), "TEXT_TF_LABEL_FUNPARK");
    CHECK(TF_Campaign_Bonus_Label(415) == NULL);
    CHECK(TF_Campaign_Bonus_Label(121) == NULL);
}

TF_TEST(Campaigns_a_bonus_missions_tab_is_on_the_td_page)
{
    for (int mission = 401; mission <= 599; mission++) {
        int tab = TF_Campaign_Bonus_Tab(mission);
        CHECK(tab == 0 || TF_Campaign_Has_Tab(TF_CAMPAIGN_TD, tab));
        CHECK_EQ(tab != 0, TF_Campaign_Bonus_Label(mission) != NULL);
    }
    CHECK_EQ(TF_Campaign_Bonus_Tab(21), 0);
}

TF_TEST(Campaigns_each_opens_on_a_tab_it_has)
{
    for (int campaign = 0; campaign < TF_CAMPAIGN_COUNT; campaign++) {
        CHECK(TF_Campaign_Opens(campaign));
        CHECK(TF_Campaign_Has_Tab(campaign, TF_Campaign_First_Tab(campaign)));
    }
    CHECK(!TF_Campaign_Opens(-1));
    CHECK(!TF_Campaign_Opens(TF_CAMPAIGN_COUNT));
    CHECK(!TF_Campaign_Has_Tab(TF_CAMPAIGN_COUNT, 6));
    CHECK_TEXT(TF_Campaign_Id(TF_CAMPAIGN_COUNT), "");
}

TF_TEST(Campaigns_a_wrong_pick_is_ignored)
{
    TF_Campaign_Pick(TF_CAMPAIGN_TD);
    TF_Campaign_Pick(TF_CAMPAIGN_COUNT);
    TF_Campaign_Pick(-1);
    CHECK_EQ(TF_Campaign_Picked(), TF_CAMPAIGN_TD);
    TF_Campaign_Pick(TF_CAMPAIGN_TF);
}
