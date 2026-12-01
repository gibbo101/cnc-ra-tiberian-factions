#!/usr/bin/env python3
"""Write the TIBERIAN FACTIONS ONLINE page and its game row, Data/ART/GUI/RA/TF_ONLINE.BUI and TF_ON_ROW.BUI, from
the CAMPAIGNS page's frame and its scrolling mission list; the layout is in docs/tf-online.md. License: GPL v3.

usage: bui_online_build.py <loose RA_MISSIONSELECT.BUI> <loose RA_MISSIONSELECT_LISTENTRY.BUI> <RA_MAIN_MENU BUI>
                           <out GUI/RA dir>
"""
import copy
import os
import sys

from bui_addons_build import (AMBER, BIG_TEXT, BRIGHT, CENTRE, GET_RECT, GREEN, LEFT, SMALL_TEXT, UNDO_RECT, align, quad,
                              text, tint)
from bui_encyclopedia_build import set_hidden
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_settings_build import HIDE
from bui_tree import chain_to, last_id, load, renumber, replace_texture_set, string_body, string_value, write_loose

FORMAT_GROUP = b'MissionSelectFormatGroup'
ROW_BUI = b'Art\\GUI\\RA\\TF_On_Row.bui'
STOCK_ROW_BUI = b'Art\\GUI\\RA\\RA_MissionSelect_ListEntry.bui'
REFRESH_RECT = (0.228, 0.0, 0.2, 1.0)          # in BottomNavButtons_Group, between Back and Host
PEOPLE_ROWS = 10                               # ONLINE_PEOPLE in redalert/tf_launcher.cpp
PEOPLE_TOP, PEOPLE_STEP = 364, 29
PALE = (0.85, 0.95, 0.8, 1)                    # a row's players, readable on the selected row's bright green


def nav_button(roots, source_button, source_text, name, rect, label):
    """A clone of a bottom-bar button and its label, both hidden until the page shows them."""
    button = copy.deepcopy(element_in(roots, source_button))
    set_header(button, source_button, name, rect, hidden=True)
    caption = copy.deepcopy(element_in(roots, source_text))
    set_header(caption, source_text, name + b'Text', rect, hidden=True)
    set_label(caption, label)
    return [button, caption]


def widgets(roots, menu):
    """The page's added widgets, in draw order; ids not yet renumbered."""
    out = [text(roots, SMALL_TEXT, b'TF_ON_Status1', (222, 196, 840, 22), b'STATUS', BRIGHT, LEFT, hidden=False),
           text(roots, SMALL_TEXT, b'TF_ON_Status2', (222, 222, 840, 22), b'STATUS', GREEN, LEFT, hidden=False),
           text(roots, SMALL_TEXT, b'TF_ON_Status3', (222, 248, 840, 22), b'STATUS', GREEN, LEFT, hidden=False),
           text(roots, BIG_TEXT, b'TF_ON_ListHead', (207, 306, 411, 28), b'GAMES', BRIGHT, CENTRE, hidden=False),
           text(roots, BIG_TEXT, b'TF_ON_Empty', (207, 470, 411, 40), b'NO GAMES YET', BRIGHT, CENTRE)]
    out += [text(roots, BIG_TEXT, b'TF_ON_PeopleHead', (660, 312, 410, 28), b'ONLINE NOW', BRIGHT, CENTRE,
                 hidden=False),
            quad(menu, b'Button_BG', b'TF_ON_Plate', (657, 355, 417, 311), b'tf_ui_enc_stats', hidden=False)]
    for row in range(PEOPLE_ROWS):
        y = PEOPLE_TOP + row * PEOPLE_STEP
        out.append(text(roots, SMALL_TEXT, b'TF_ON_Name%d' % row, (676, y, 210, 22), b'NAME', BRIGHT, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_ON_Doing%d' % row, (886, y, 176, 22), b'DOING', GREEN, LEFT))
    return out


def main(src, menu_src, out):
    base, roots = load(src)
    _, menu = load(menu_src)
    impl = next(c for c in roots[-1][1] if c[0] == 3)
    assert impl[1] == string_body(b'CNC_MissionSelect'), 'the CAMPAIGNS page no longer names CNC_MissionSelect'
    impl[1][:] = string_body(b'SplashScreen')
    for name in HIDE + (b'UI_CampaignSelect_ButtonGroup',):
        set_hidden(roots, name)
    set_hidden(roots, b'MissionList_Box', hidden=False)
    rows = []

    def find_row(node):
        if isinstance(node[1], list):
            for child in node[1]:
                find_row(child)
        elif string_value(node[1]) == STOCK_ROW_BUI:
            rows.append(node)

    find_row(element_in(roots, b'MissionList_SampleEntry'))
    assert len(rows) == 1, 'the sample entry no longer names the mission row'
    rows[0][1][:] = string_body(ROW_BUI)
    set_label(element_in(roots, b'UI_MissionSelect_Header_Text'), b'TIBERIAN FACTIONS ONLINE')
    for name, rect in ((b'Start_Button', GET_RECT), (b'StartButton_Text', GET_RECT)):
        set_header(element_in(roots, name), name, name, rect, hidden=True)
    set_label(element_in(roots, b'StartButton_Text'), b'JOIN GAME')
    back = element_in(roots, b'Back_Button')
    nav = next(n for n in chain_to(next(r for r in roots if chain_to(r, b'Back_Button')), b'Back_Button')
               if isinstance(n[1], list) and back in n[1])
    fresh = last_id(roots)
    added = (nav_button(roots, b'Back_Button', b'BackButton_Text', b'TF_ON_Refresh', REFRESH_RECT, b'REFRESH')
             + nav_button(roots, b'Back_Button', b'BackButton_Text', b'TF_ON_HostGame', UNDO_RECT, b'HOST GAME'))
    for widget in added:
        fresh = renumber(widget, fresh)
        nav[1].append(widget)
    group = chain_to(next(r for r in roots if chain_to(r, FORMAT_GROUP)), FORMAT_GROUP)[-2]
    for widget in widgets(roots, menu):
        fresh = renumber(widget, fresh)
        group[1].append(widget)
    write_loose(base, roots, out)
    print('wrote', out)


def row(src, out):
    """The list's game row: the mission row's green frame, the host's game, and its players or what it needs."""
    base, roots = load(src)
    for name in (b'MissionFrameBG_Allied_Group', b'MissionFrameBG_NOD_Group', b'TF_Row_TSGDI',
                 b'MissionFrameBG_Soviet_Group', b'MissionNumber_Text', b'IncompleteText_Group',
                 b'DifficultyCompletionGroup', b'Directory_Group'):
        set_hidden(roots, name)
    set_hidden(roots, b'MissionFrameBG_GDI_Group', hidden=False)
    button = element_in(roots, b'MissionElementButton_GDI')
    assert replace_texture_set(chain_to(button, b'MissionElementButton_GDI')[-1][1][0][1],
                               b'Mission_Select_ListElement_GDI', b'Mission_Select_ListElement') == 1
    title = element_in(roots, b'MissionTitle_Text')
    set_header(title, b'MissionTitle_Text', b'MissionTitle_Text', (0.04, 0.1, 0.92, 0.45), hidden=False)
    parent = next(n for n in chain_to(next(r for r in roots if chain_to(r, b'MissionTitle_Text')), b'MissionTitle_Text')
                  if isinstance(n[1], list) and title in n[1])
    fresh = last_id(roots)
    for name, colour in ((b'TF_On_Line', PALE), (b'TF_On_Warn', AMBER)):
        line = copy.deepcopy(element_in(roots, b'MissionNumber_Text'))
        set_header(line, b'MissionNumber_Text', name, (0.04, 0.55, 0.92, 0.38), hidden=True)
        set_label(line, b'LINE')
        tint(line, name, colour)
        assert align(line, LEFT) == 1, name
        fresh = renumber(line, fresh)
        parent[1].append(line)
    write_loose(base, roots, out)
    print('wrote', out)


if __name__ == '__main__':
    if len(sys.argv) != 5:
        print(__doc__)
        sys.exit(1)
    os.makedirs(sys.argv[4], exist_ok=True)
    main(sys.argv[1], sys.argv[3], os.path.join(sys.argv[4], 'TF_ONLINE.BUI'))
    row(sys.argv[2], os.path.join(sys.argv[4], 'TF_ON_ROW.BUI'))
