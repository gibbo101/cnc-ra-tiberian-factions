/*
**	Which faction each house plays as, and the sidebar style that gives it.
*/
#include "function.h"
#include "tf_asset_pack.h"
#include "tf_settings.h"
#include "tf_sidebar_theme.h"
#include "tf_test.h"

TF_TEST(Houses_each_have_one_era)
{
    for (int house = 0; house < HOUSE_COUNT; house++) {
        HousesType type = (HousesType)house;
        CHECK(!(Is_TD_Era(type) && Is_TS_Era(type)));
        CHECK_EQ(Is_TS_Era(type), Is_TS_GDI(type) || Is_TS_Nod(type));
    }
    CHECK(Is_TD_Era(HOUSE_GOOD));
    CHECK(Is_TD_Era(HOUSE_BAD));
    CHECK(Is_TS_GDI(HOUSE_GERMANY));
    CHECK(Is_TS_Nod(HOUSE_FRANCE));
    CHECK(!Is_TD_Era(HOUSE_USSR));
    CHECK(!Is_TS_Era(HOUSE_ENGLAND));
}

TF_TEST(Houses_no_country_is_on_two_sides)
{
    const long sides[] = {HOUSEF_ALLIES, HOUSEF_SOVIET, HOUSEF_GDI, HOUSEF_NOD, HOUSEF_TSGDI, HOUSEF_TSNOD};
    long seen = 0;
    for (long side : sides) {
        CHECK_EQ(seen & side, 0);
        seen |= side;
    }
}

TF_TEST(Houses_have_their_settings_keys)
{
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_GOOD), "GDI");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_BAD), "NOD");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_SPAIN), "ALLIES");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_GREECE), "ALLIES");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_ENGLAND), "ALLIES");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_USSR), "SOVIETS");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_UKRAINE), "SOVIETS");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_GERMANY), "TSGDI");
    CHECK_TEXT(TF_House_Faction_Key(HOUSE_FRANCE), "TSNOD");
    CHECK(TF_House_Faction_Key(HOUSE_NEUTRAL) == NULL);
    CHECK(TF_House_Faction_Key(HOUSE_NONE) == NULL);
}

TF_TEST(Houses_have_the_name_the_player_reads)
{
    CHECK_TEXT(TF_House_Side_Name(HOUSE_GOOD), "GDI");
    CHECK_TEXT(TF_House_Side_Name(HOUSE_BAD), "Nod");
    CHECK_TEXT(TF_House_Side_Name(HOUSE_ENGLAND), "Allied");
    CHECK_TEXT(TF_House_Side_Name(HOUSE_USSR), "Soviet");
    CHECK_TEXT(TF_House_Side_Name(HOUSE_UKRAINE), "Soviet");
    CHECK_TEXT(TF_House_Side_Name(HOUSE_GERMANY), "TS GDI");
    CHECK_TEXT(TF_House_Side_Name(HOUSE_FRANCE), "TS Nod");
}

TF_TEST(Houses_lobby_rows_have_their_settings_keys)
{
    CHECK_TEXT(TF_Faction_Key(HOUSE_SPAIN + 2), "GDI");
    CHECK_TEXT(TF_Faction_Key(HOUSE_GREECE + 2), "NOD");
    CHECK(TF_Faction_Key(-1) == NULL);
    CHECK(TF_Faction_Key(0) == NULL);
    CHECK(TF_Faction_Key(1000) == NULL);
}

TF_TEST(Houses_each_have_their_own_sidebar_style)
{
    CHECK_EQ(TF_Sidebar_Own_Style("ALLIES"), TF_STYLE_RA);
    CHECK_EQ(TF_Sidebar_Own_Style("SOVIETS"), TF_STYLE_RA);
    CHECK_EQ(TF_Sidebar_Own_Style("GDI"), TF_STYLE_TD);
    CHECK_EQ(TF_Sidebar_Own_Style("NOD"), TF_STYLE_TD);
    CHECK_EQ(TF_Sidebar_Own_Style("TSGDI"), TF_STYLE_TS_GDI);
    CHECK_EQ(TF_Sidebar_Own_Style("TSNOD"), TF_STYLE_TS_NOD);
}

TF_TEST(Houses_a_picked_sidebar_style_saves)
{
    TF_Sidebar_Style_Set("GDI", TF_STYLE_RA);
    CHECK_EQ(TF_Sidebar_Style("GDI"), TF_STYLE_RA);
    CHECK_EQ(TF_Sidebar_Style("NOD"), TF_STYLE_TD);
    TF_Sidebar_Style_Set("GDI", TF_STYLE_TD);
    CHECK_EQ(TF_Sidebar_Style("GDI"), TF_STYLE_TD);
}

TF_TEST(Houses_an_add_ons_marker_gives_its_version)
{
    char path[MAX_PATH];
    int high = 0, low = 0;
    TF_Test_Write("Pack\\TSHDPACK.INI", "[Pack]\nVersion=1.4\n");
    TF_Test_Write("Broken\\TSHDPACK.INI", "[Pack]\nVersion=\n");
    snprintf(path, sizeof(path), "%s\\Pack\\TSHDPACK.INI", TF_Test_Folder());
    CHECK(TF_Read_Pack_Marker(path, &high, &low));
    CHECK_EQ(high, 1);
    CHECK_EQ(low, 4);
    snprintf(path, sizeof(path), "%s\\Broken\\TSHDPACK.INI", TF_Test_Folder());
    CHECK(!TF_Read_Pack_Marker(path, &high, &low));
    snprintf(path, sizeof(path), "%s\\None\\TSHDPACK.INI", TF_Test_Folder());
    CHECK(!TF_Read_Pack_Marker(path, &high, &low));
    CHECK(TF_Pack_Version_Current(1, 0));
    CHECK(TF_Pack_Version_Current(2, 0));
    CHECK(!TF_Pack_Version_Current(0, 9));
    CHECK(!TF_Pack_Version_Current(-1, -1));
}

TF_TEST(Houses_an_add_ons_folder_turns_it_on)
{
    char path[MAX_PATH];
    TF_Note_Mod_Path(NULL);
    TF_Note_Mod_Path("C:\\nowhere\\CCDATA\\");
    CHECK(!TF_TS_Pack_Present());
    TF_Test_Write("Pack\\CCDATA\\TSHDPACK.INI", "Version=1.4\n");
    snprintf(path, sizeof(path), "%s\\Pack\\CCDATA\\", TF_Test_Folder());
    TF_Note_Mod_Path(path);
    CHECK(TF_TS_Pack_Present());
}
