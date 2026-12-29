#!/usr/bin/env python3
"""Write the WHAT'S NEW and CHANGELOG screens, TF_WHATSNEW.BUI and TF_CHANGELOG.BUI, from the CAMPAIGNS page's frame,
and their text's list row, TF_NEWS_ROW.BUI; the layout is in docs/whats-new.md. License: GPL v3.

usage: bui_whatsnew_build.py <loose RA_MISSIONSELECT.BUI> <RA_MAIN_MENU BUI> <loose UI_LAN_GAMELOBBY.BUI>
                             <TF_BRIEF_ROW.BUI> <out GUI/RA dir>
"""
import copy
import os
import sys

from bui_addons_build import (AMBER, BAR_SEGMENTS, BIG_TEXT, BRIGHT, CENTRE, FORMAT_GROUP, GET_RECT, GREEN, HIDE, LEFT,
                              SMALL_TEXT, UNDO_RECT, fit, quad, text)
from bui_encyclopedia_build import set_hidden, use_entry_rows
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_online_build import BRIEF_ROW_BUI, set_row_height
from bui_tree import chain_to, last_id, load, renumber, set_row_scene, string_body, write_loose

ROWS = 5                                         # TF_NEWS_ITEMS in redalert/tf_whatsnew.h
ROW_TOP, ROW_STEP, ROW_HEIGHT = 356, 60, 54
LIST_WIDGETS = (b'UI_CampaignSelect_Group', b'MissionList_Box')     # the page's own list, which CHANGELOG shows
PLATE_RECT, TEXT_RECT, LINE_HEIGHT = (657, 355, 417, 311), (668, 366, 396, 289), 20
INDENTS, INDENT_WIDTH = 3, 0.022     # TEXT_INDENTS in redalert/tf_launcher.cpp; of the row's width
NEWS_ROW_BUI = b'Art\\GUI\\RA\\TF_News_Row.bui'
UPDATE_RECT = (0.28, 0.0, 0.344, 1.0)            # in BottomNavButtons_Group, between CLOSE and WORKSHOP PAGE
BAR_LEFT, BAR_STEP, BAR_TOP = 452, 14, 706       # the download's bar, in the same place


def text_list(roots, menu, lobby):
    """The text on the right: its name, its plate, and the lobby's briefing list with its example row, which scrolls."""
    out = [text(roots, BIG_TEXT, b'TF_WN_DName', (660, 312, 410, 28), b'NAME', BRIGHT, CENTRE),
           quad(menu, b'Button_BG', b'TF_WN_Plate', PLATE_RECT, b'tf_ui_enc_stats', hidden=False)]
    row = (*TEXT_RECT[:3], LINE_HEIGHT)
    for source, name, rect, hidden in ((b'TF_Brief_List', b'TF_WN_Text', TEXT_RECT, False),
                                       (b'TF_Brief_Example', b'TF_WN_TextRow', row, True)):
        clone = copy.deepcopy(element_in(lobby, source))
        set_header(clone, source, name, fit(*rect), hidden)
        out.append(clone)
    set_row_height(out[-2], fit(*row)[3])
    set_row_scene(out[-1], BRIEF_ROW_BUI, NEWS_ROW_BUI)
    return out


def intro(roots, list_head):
    """The two lines under the title, and the left list's heading."""
    return [text(roots, SMALL_TEXT, b'TF_WN_Intro1', (222, 196, 840, 22), b'INTRO', GREEN, LEFT, hidden=False),
            text(roots, SMALL_TEXT, b'TF_WN_Intro2', (222, 220, 840, 22), b'INTRO', GREEN, LEFT, hidden=False),
            text(roots, BIG_TEXT, b'TF_WN_ListHead', (207, 306, 411, 28), list_head, BRIGHT, CENTRE, hidden=False)]


def item_rows(roots, menu):
    """WHAT'S NEW's rows on the left, one per updated mod or add-on."""
    out = []
    for row in range(ROWS):
        y = ROW_TOP + row * ROW_STEP
        out.append(quad(menu, b'BonusButtonGlow_Quad', b'TF_WN_Glow%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(quad(menu, b'Jurassic_Button_1', b'TF_WN_Row%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_Name%d' % row, (226, y + 5, 380, 22), b'NAME', BRIGHT, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_State%d' % row, (226, y + 28, 380, 20), b'STATE', GREEN, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_Warn%d' % row, (226, y + 28, 380, 20), b'STATE', AMBER, LEFT))
    return out


def extra_buttons(roots):
    """WHAT'S NEW's SWITCH IT ON and DOWNLOAD AND RESTART, hidden, between CLOSE and WORKSHOP PAGE."""
    out = []
    for source, name, rect, label in ((b'Back_Button', b'TF_WN_AddOns', UNDO_RECT, None),
                                      (b'BackButton_Text', b'TF_WN_AddOnsText', UNDO_RECT, b'SWITCH IT ON'),
                                      (b'Start_Button', b'TF_WN_Update', UPDATE_RECT, None),
                                      (b'StartButton_Text', b'TF_WN_UpdateText', UPDATE_RECT, b'DOWNLOAD AND RESTART')):
        element = copy.deepcopy(element_in(roots, source))
        set_header(element, source, name, rect, hidden=True)
        if label is not None:
            set_label(element, label)
        out.append(element)
    return out


def download_bar(roots, menu):
    """The download's percentage and its bar, a dim track under the lit segments, in DOWNLOAD AND RESTART's place."""
    out = [text(roots, SMALL_TEXT, b'TF_WN_BarText', (446, 683, 292, 20), b'DOWNLOADING', BRIGHT, CENTRE)]
    for i in range(BAR_SEGMENTS):
        rect = (BAR_LEFT + i * BAR_STEP, BAR_TOP, BAR_STEP - 1, 9)
        out.append(quad(menu, b'Button_BG', b'TF_WN_Track%d' % i, rect, b'tf_ui_enc_stats'))
        out.append(quad(menu, b'Button_BG', b'TF_WN_Bar%d' % i, rect, b'tf_ui_addons_bar'))
    return out


def append(roots, parent, added):
    """Adds the widgets to `parent`, each with ids of its own."""
    fresh = last_id(roots)
    for widget in added:
        fresh = renumber(widget, fresh)
        parent[1].append(widget)


def screen(src, menu, lobby, title, changelog, out):
    """Writes one screen: CHANGELOG when `changelog` is set, WHAT'S NEW otherwise."""
    base, roots = load(src)
    impl = next(c for c in roots[-1][1] if c[0] == 3)
    assert impl[1] == string_body(b'CNC_MissionSelect'), 'the CAMPAIGNS page no longer names CNC_MissionSelect'
    impl[1][:] = string_body(b'SplashScreen')
    for name in HIDE:
        set_hidden(roots, name, hidden=not (changelog and name in LIST_WIDGETS))
    set_label(element_in(roots, b'UI_MissionSelect_Header_Text'), title)
    for name in (b'Start_Button', b'StartButton_Text'):
        set_header(element_in(roots, name), name, name, GET_RECT, hidden=False)
    set_label(element_in(roots, b'StartButton_Text'), b'WORKSHOP PAGE')
    set_label(element_in(roots, b'BackButton_Text'), b'CLOSE')
    if changelog:
        for name in (b'UI_CampaignSelect_Header_Text', b'UI_CampaignSelect_ButtonGroup'):
            set_hidden(roots, name)
        use_entry_rows(roots)
        left = intro(roots, b'VERSIONS')
    else:
        back = element_in(roots, b'Back_Button')
        nav = next(n for n in chain_to(next(r for r in roots if chain_to(r, b'Back_Button')), b'Back_Button')
                   if isinstance(n[1], list) and back in n[1])
        append(roots, nav, extra_buttons(roots))
        left = intro(roots, b'UPDATES') + item_rows(roots, menu) + download_bar(roots, menu)
    group = chain_to(next(r for r in roots if chain_to(r, FORMAT_GROUP)), FORMAT_GROUP)[-2]
    append(roots, group, left + text_list(roots, menu, lobby))
    write_loose(base, roots, out)
    print('wrote', out)


def text_row(src, page, out):
    """A line of the text: the briefing list's row with this screen's small text, plain and as a heading."""
    base, roots = load(src)
    name = b'Map_Name_Text'
    title = element_in(roots, name)
    parent = next(n for n in chain_to(next(r for r in roots if chain_to(r, name)), name)
                  if isinstance(n[1], list) and title in n[1])
    set_hidden(roots, name)
    lines = []
    for line_name, indent, colour in ([(b'TF_News_Line%d' % depth, depth, GREEN) for depth in range(INDENTS)]
                                      + [(b'TF_News_Head', 0, BRIGHT)]):
        line = text(page, SMALL_TEXT, line_name, (0, 0, 0, 0), b'LINE', colour, LEFT)
        left = 0.012 + indent * INDENT_WIDTH
        set_header(line, line_name, line_name, (left, 0.0, 0.992 - left, 1.0), hidden=True)
        lines.append(line)
    append(roots, parent, lines)
    write_loose(base, roots, out)
    print('wrote', out)


def main(src, menu_src, lobby_src, row_src, out):
    """Writes both screens and their text's row into `out`."""
    _, menu = load(menu_src)
    _, lobby = load(lobby_src)
    screen(src, menu, lobby, b"WHAT'S NEW", False, os.path.join(out, 'TF_WHATSNEW.BUI'))
    screen(src, menu, lobby, b'CHANGELOG', True, os.path.join(out, 'TF_CHANGELOG.BUI'))
    text_row(row_src, load(src)[1], os.path.join(out, 'TF_NEWS_ROW.BUI'))


if __name__ == '__main__':
    if len(sys.argv) != 6:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
