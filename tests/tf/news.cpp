/*
**	The WHAT'S NEW and CHANGELOG screens' text (docs/whats-new.md).
*/
#include "function.h"
#include "tf_changelog.h"
#include "tf_settings.h"
#include "tf_test.h"
#include "tf_updates.h"
#include "tf_whatsnew.h"

#include <string>

namespace
{
    const char OWN_NEWS[] = "[News]\nId=TF\nReleases=6.5.3,6.5.2,6.4.0\n"
                            "[6.5.3]\nLine1=Third\n[6.5.2]\nLine1=Second\nLine2=Second again\n[6.4.0]\nLine1=First\n";

    std::string Folder(const char* name)
    {
        return std::string(TF_Test_Folder()) + "\\" + name;
    }

    void Write_News(const char* folder, const std::string& text)
    {
        TF_Test_Write((std::string(folder) + "\\whatsnew.ini").c_str(), text.c_str());
    }
} // namespace

TF_TEST(News_a_new_player_sees_the_newest_release_alone)
{
    Write_News("Own", OWN_NEWS);
    TF_News_Begin(Folder("Own").c_str(), "Tiberian Factions");
    CHECK_EQ(TF_News_Count(), 1);
    const TfNewsItem* item = TF_News_Item(0);
    CHECK_TEXT(item->Version, "6.5.3");
    CHECK_TEXT(item->Name, "Tiberian Factions");
    CHECK_EQ(item->LineCount, 2);
    CHECK(item->Lines[0].Heading);
    CHECK_TEXT(item->Lines[0].Text, "VERSION 6.5.3");
    CHECK_TEXT(item->Lines[1].Text, "- Third");
    CHECK(TF_News_Item(1) == NULL);
    CHECK(TF_News_Item(-1) == NULL);
}

TF_TEST(News_a_returning_player_sees_every_release_missed)
{
    Write_News("Own", OWN_NEWS);
    TF_Setting_Set_Text("News", "TF", "6.4.0");
    TF_News_Begin(Folder("Own").c_str(), "Tiberian Factions");
    CHECK_EQ(TF_News_Count(), 1);
    CHECK_EQ(TF_News_Item(0)->LineCount, 5);
    CHECK_TEXT(TF_News_Item(0)->Lines[2].Text, "VERSION 6.5.2");
    TF_News_Seen();
    TF_News_Begin(Folder("Own").c_str(), "Tiberian Factions");
    CHECK_EQ(TF_News_Count(), 0);
}

TF_TEST(News_wraps_a_long_note_at_a_space)
{
    Write_News("Own",
               "[News]\nId=TF\nReleases=1.0\n[1.0]\n"
               "Line1=Fixed an issue where a repaired vehicle did not make way for the next one waiting\n");
    TF_News_Begin(Folder("Own").c_str(), "TF");
    const TfNewsItem* item = TF_News_Item(0);
    CHECK_EQ(item->LineCount, 3);
    CHECK_TEXT(item->Lines[1].Text, "- Fixed an issue where a repaired vehicle did not make");
    CHECK_TEXT(item->Lines[2].Text, "  way for the next one waiting");
}

TF_TEST(News_cuts_a_word_longer_than_a_line)
{
    Write_News("Own", "[News]\nId=TF\nReleases=1.0\n[1.0]\nLine1=" + std::string(120, 'x') + "\n");
    TF_News_Begin(Folder("Own").c_str(), "TF");
    const TfNewsItem* item = TF_News_Item(0);
    int letters = 0;
    for (int i = 1; i < item->LineCount; i++) {
        CHECK(wcslen(item->Lines[i].Text) <= 54);
        for (const wchar_t* at = item->Lines[i].Text; *at != 0; at++) {
            letters += *at == L'x';
        }
    }
    CHECK_EQ(letters, 120);
}

TF_TEST(News_writes_an_ampersand_twice_for_the_launcher)
{
    TfNewsLine line;
    TF_News_Set_Line(&line, "Q & A", 5, false);
    CHECK_TEXT(line.Text, "Q && A");
    TF_News_Set_Line(&line, "Caf\xC3\xA9 closed", 5, true);
    CHECK_TEXT(line.Text, "Caf\xC3\xA9");
    CHECK(line.Heading);
}

TF_TEST(News_an_add_on_first_met_is_only_recorded)
{
    Write_News("Own", OWN_NEWS);
    Write_News("Pack", "[News]\nId=PACK\nReleases=1.1,1.0\n[1.1]\nLine1=Newer\n[1.0]\nLine1=Old\n");
    TF_Setting_Set_Text("News", "TF", "6.5.3");
    TF_News_Begin(Folder("Own").c_str(), "TF");
    TF_News_Add(Folder("Pack").c_str(), "Pack", true);
    CHECK_EQ(TF_News_Count(), 0);
    char seen[16];
    TF_Setting_Text("News", "PACK", seen, sizeof(seen));
    CHECK_TEXT(seen, "1.1");
    TF_Setting_Set_Text("News", "PACK", "1.0");
    TF_News_Begin(Folder("Own").c_str(), "TF");
    TF_News_Add(Folder("Pack").c_str(), "Pack", true);
    CHECK_EQ(TF_News_Count(), 1);
}

TF_TEST(News_an_add_on_switched_off_and_never_met_says_nothing)
{
    Write_News("Own", OWN_NEWS);
    Write_News("Pack", "[News]\nId=PACK\nReleases=1.1\n[1.1]\nLine1=Newer\n");
    TF_News_Begin(Folder("Own").c_str(), "TF");
    TF_News_Add(Folder("Pack").c_str(), "Pack", false);
    CHECK_EQ(TF_News_Count(), 1);
    char seen[16];
    TF_Setting_Text("News", "PACK", seen, sizeof(seen));
    CHECK_TEXT(seen, "");
}

TF_TEST(News_one_mod_in_two_folders_shows_once)
{
    Write_News("Own", OWN_NEWS);
    Write_News("Copy", OWN_NEWS);
    TF_News_Begin(Folder("Own").c_str(), "TF");
    TF_News_Add(Folder("Copy").c_str(), "TF", true);
    CHECK_EQ(TF_News_Count(), 1);
}

TF_TEST(News_holds_no_more_items_than_the_screen)
{
    Write_News("Own", OWN_NEWS);
    TF_News_Begin(Folder("Own").c_str(), "TF");
    for (int i = 0; i < TF_NEWS_ITEMS + 3; i++) {
        std::string name = "Pack" + std::to_string(i);
        Write_News(name.c_str(), "[News]\nId=" + name + "\nReleases=1.0\n[1.0]\nLine1=Hello\n");
        TF_News_Add(Folder(name.c_str()).c_str(), name.c_str(), true);
    }
    CHECK_EQ(TF_News_Count(), TF_NEWS_ITEMS);
    CHECK(!TF_News_Outdated("C:\\Another", "Another", "1", "1.0", "1.1", ""));
}

TF_TEST(News_an_outdated_mod_lists_what_is_newer)
{
    TF_News_Begin(Folder("None").c_str(), "None");
    const char notes[] =
        "@6.5.4 2027-01-02\r\n#Fixed\r\n - One\r\n@6.5.3 2026-12-29\r\n - Two\r\n@6.5.2 2026-12-29\r\n - Old\r\n";
    CHECK(TF_News_Outdated(
        "C:\\Steam\\steamapps\\workshop\\content\\1213210\\3729834253", "TF", "3729834253", "6.5.2", "6.5.4", notes));
    CHECK_EQ(TF_News_Count(), 1);
    const TfNewsItem* item = TF_News_Item(0);
    CHECK_TEXT(item->Newer, "6.5.4");
    CHECK_TEXT(item->Installed, "6.5.2");
    CHECK_EQ(item->LineCount, 6);
    CHECK_TEXT(item->Lines[0].Text, "VERSION 6.5.4 IS AVAILABLE");
    CHECK_TEXT(item->Lines[1].Text, "- You have version 6.5.2.");
    CHECK_TEXT(item->Lines[2].Text, "Fixed");
    CHECK(item->Lines[2].Heading);
    CHECK_TEXT(item->Lines[4].Text, "VERSION 6.5.3");
    CHECK_TEXT(item->Lines[5].Text, "- Two");
}

TF_TEST(News_a_long_list_ends_with_where_the_rest_is)
{
    std::string notes = "@2.0\n";
    for (int i = 0; i < TF_NEWS_LINES + 50; i++) {
        notes += " - Line\n";
    }
    TF_News_Begin(Folder("None").c_str(), "None");
    CHECK(TF_News_Outdated("C:\\Mods\\TF", "TF", "1", "1.0", "2.0", notes.c_str()));
    CHECK_EQ(TF_News_Item(0)->LineCount, TF_NEWS_LINES);
    CHECK_TEXT(TF_News_Item(0)->Lines[TF_NEWS_LINES - 1].Text, "  And more, on the Workshop page.");
}

TF_TEST(News_a_mods_workshop_item_comes_from_its_folder)
{
    char item[24];
    CHECK(TF_News_Workshop("D:/Steam/steamapps/WORKSHOP/content/1213210/3729834253/Vanilla_RA", item, sizeof(item)));
    CHECK_TEXT(item, "3729834253");
    CHECK(TF_News_Steam_Copy("C:\\steamapps\\workshop\\content\\1213210\\123"));
    CHECK(!TF_News_Steam_Copy("C:\\steamapps\\workshop\\content\\999\\123"));
    CHECK(!TF_News_Steam_Copy("C:\\steamapps\\workshop\\content\\1213210\\Vanilla_RA"));
    CHECK(!TF_News_Steam_Copy("C:\\Documents\\CnCRemastered\\Mods\\Red_Alert\\Vanilla_RA"));
    Write_News("Own", "[News]\nId=TF\nWorkshop=42\n");
    CHECK(TF_News_Workshop(Folder("Own").c_str(), item, sizeof(item)));
    CHECK_TEXT(item, "42");
    CHECK(!TF_News_Workshop(Folder("None").c_str(), item, sizeof(item)));
}

TF_TEST(News_the_changelog_reads_releases_sections_and_lines)
{
    CHECK_EQ(TF_Changelog_Load(Folder("None").c_str()), 0);
    TF_Test_Write("Own\\changelog.txt",
                  " before any release\r\n@6.5.3 2026-12-29\r\n#Fixed\r\n - One\r\n\r\n   more\r\n@\r\n@6.5.2\r\n");
    CHECK_EQ(TF_Changelog_Load(Folder("Own").c_str()), 2);
    const TfChangelogRelease* newest = TF_Changelog_Release(0);
    CHECK_TEXT(newest->Version, "6.5.3");
    CHECK_TEXT(newest->Date, "2026-12-29");
    CHECK_EQ(newest->Count, 3);
    CHECK(TF_Changelog_Lines(0)[0].Heading);
    CHECK_TEXT(TF_Changelog_Lines(0)[0].Text, "Fixed");
    CHECK_TEXT(TF_Changelog_Lines(0)[1].Text, "- One");
    CHECK_TEXT(TF_Changelog_Release(1)->Date, "");
    CHECK(TF_Changelog_Lines(1) == NULL);
    CHECK(TF_Changelog_Release(2) == NULL);
    CHECK(TF_Changelog_Release(-1) == NULL);
}

TF_TEST(News_without_steam_nothing_is_out_of_date)
{
    int high = 7, low = 7;
    TF_Updates_Begin();
    TF_Updates_Add("3729834253");
    TF_Updates_Add("not a number");
    TF_Updates_Ask();
    CHECK(TF_Updates_Ready());
    CHECK(!TF_Updates_Newer("3729834253", 6, 53, &high, &low));
    CHECK(!TF_Updates_Newer("1", 0, 0, &high, &low));
    CHECK_EQ(high, 7);
    CHECK_TEXT(TF_Updates_Notes("3729834253"), "");
    CHECK_TEXT(TF_Updates_Notes("1"), "");
}
