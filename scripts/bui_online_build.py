#!/usr/bin/env python3
"""Write the TIBERIAN FACTIONS ONLINE page, Data/ART/GUI/RA/TF_ONLINE.BUI, from the CAMPAIGNS page's frame; the
layout is in docs/tf-online.md. License: GPL v3.

usage: bui_online_build.py <loose RA_MISSIONSELECT.BUI> <RA_MAIN_MENU BUI> <out BUI>
"""
import copy
import sys

from bui_addons_build import AMBER, BIG_TEXT, BRIGHT, CENTRE, GET_RECT, GREEN, LEFT, SMALL_TEXT, UNDO_RECT, quad, text
from bui_encyclopedia_build import set_hidden
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_settings_build import HIDE
from bui_tree import chain_to, last_id, load, renumber, string_body, write_loose

FORMAT_GROUP = b'MissionSelectFormatGroup'
REFRESH_RECT = (0.228, 0.0, 0.2, 1.0)          # in BottomNavButtons_Group, between Back and Host
GAME_ROWS = 4                                  # ONLINE_ROWS in redalert/tf_launcher.cpp
PEOPLE_ROWS = 10                               # ONLINE_PEOPLE in redalert/tf_launcher.cpp
ROW_TOP, ROW_STEP, ROW_HEIGHT = 353, 70, 64
PEOPLE_TOP, PEOPLE_STEP = 364, 29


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
           text(roots, BIG_TEXT, b'TF_ON_Empty', (207, 470, 411, 40), b'NO GAMES YET', BRIGHT, CENTRE),
           text(roots, SMALL_TEXT, b'TF_ON_More', (207, 636, 411, 20), b'MORE', GREEN, CENTRE)]
    for row in range(GAME_ROWS):
        y = ROW_TOP + row * ROW_STEP
        out.append(quad(menu, b'BonusButtonGlow_Quad', b'TF_ON_Glow%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(quad(menu, b'Jurassic_Button_1', b'TF_ON_Row%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(text(roots, SMALL_TEXT, b'TF_ON_Host%d' % row, (226, y + 8, 380, 22), b'HOST', BRIGHT, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_ON_Line%d' % row, (226, y + 33, 380, 20), b'LINE', GREEN, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_ON_Warn%d' % row, (226, y + 33, 380, 20), b'LINE', AMBER, LEFT))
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
    for name in HIDE + (b'UI_CampaignSelect_Group',):
        set_hidden(roots, name)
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


if __name__ == '__main__':
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
