#!/usr/bin/env python3
"""Write the WHAT'S NEW screen, Data/ART/GUI/RA/TF_WHATSNEW.BUI, from the CAMPAIGNS page's frame; the layout is in
docs/whats-new.md. License: GPL v3.

usage: bui_whatsnew_build.py <loose RA_MISSIONSELECT.BUI> <RA_MAIN_MENU BUI> <out BUI>
"""
import copy
import sys

from bui_addons_build import (AMBER, BIG_TEXT, BRIGHT, CENTRE, FORMAT_GROUP, GET_RECT, GREEN, HIDE, LEFT, SMALL_TEXT,
                              UNDO_RECT, quad, text)
from bui_encyclopedia_build import set_hidden
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_tree import chain_to, last_id, load, renumber, string_body, write_loose

ROWS = 5                                         # TF_NEWS_ITEMS in redalert/tf_whatsnew.h
LINES = 14                                       # TF_NEWS_LINES in redalert/tf_whatsnew.h
ROW_TOP, ROW_STEP, ROW_HEIGHT = 356, 60, 54
LINE_TOP, LINE_STEP = 369, 20
UPDATE_RECT = (0.28, 0.0, 0.344, 1.0)            # in BottomNavButtons_Group, between CLOSE and WORKSHOP PAGE


def widgets(roots, menu):
    """The screen's added widgets, in draw order; ids not yet renumbered."""
    out = [text(roots, SMALL_TEXT, b'TF_WN_Intro1', (222, 196, 840, 22), b'INTRO', GREEN, LEFT, hidden=False),
           text(roots, SMALL_TEXT, b'TF_WN_Intro2', (222, 220, 840, 22), b'INTRO', GREEN, LEFT, hidden=False),
           text(roots, BIG_TEXT, b'TF_WN_ListHead', (207, 306, 411, 28), b'UPDATES', BRIGHT, CENTRE, hidden=False)]
    for row in range(ROWS):
        y = ROW_TOP + row * ROW_STEP
        out.append(quad(menu, b'BonusButtonGlow_Quad', b'TF_WN_Glow%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(quad(menu, b'Jurassic_Button_1', b'TF_WN_Row%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_Name%d' % row, (226, y + 5, 380, 22), b'NAME', BRIGHT, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_State%d' % row, (226, y + 28, 380, 20), b'STATE', GREEN, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_Warn%d' % row, (226, y + 28, 380, 20), b'STATE', AMBER, LEFT))
    out += [text(roots, BIG_TEXT, b'TF_WN_DName', (660, 312, 410, 28), b'NAME', BRIGHT, CENTRE),
            quad(menu, b'Button_BG', b'TF_WN_Plate', (657, 355, 417, 311), b'tf_ui_enc_stats', hidden=False)]
    for line in range(LINES):
        y = LINE_TOP + line * LINE_STEP
        out.append(text(roots, SMALL_TEXT, b'TF_WN_Line%d' % line, (676, y, 390, 20), b'LINE', GREEN, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_WN_Head%d' % line, (676, y, 390, 20), b'LINE', BRIGHT, LEFT))
    return out


def main(src, menu_src, out):
    base, roots = load(src)
    _, menu = load(menu_src)
    impl = next(c for c in roots[-1][1] if c[0] == 3)
    assert impl[1] == string_body(b'CNC_MissionSelect'), 'the CAMPAIGNS page no longer names CNC_MissionSelect'
    impl[1][:] = string_body(b'SplashScreen')
    for name in HIDE:
        set_hidden(roots, name)
    set_label(element_in(roots, b'UI_MissionSelect_Header_Text'), b"WHAT'S NEW")
    for name in (b'Start_Button', b'StartButton_Text'):
        set_header(element_in(roots, name), name, name, GET_RECT, hidden=False)
    set_label(element_in(roots, b'StartButton_Text'), b'WORKSHOP PAGE')
    set_label(element_in(roots, b'BackButton_Text'), b'CLOSE')
    back = element_in(roots, b'Back_Button')
    nav = next(n for n in chain_to(next(r for r in roots if chain_to(r, b'Back_Button')), b'Back_Button')
               if isinstance(n[1], list) and back in n[1])
    addons = []
    for source, name, rect in ((b'Back_Button', b'TF_WN_AddOns', UNDO_RECT),
                               (b'BackButton_Text', b'TF_WN_AddOnsText', UNDO_RECT),
                               (b'Start_Button', b'TF_WN_Update', UPDATE_RECT),
                               (b'StartButton_Text', b'TF_WN_UpdateText', UPDATE_RECT)):
        element = copy.deepcopy(element_in(roots, source))
        set_header(element, source, name, rect, hidden=True)
        addons.append(element)
    set_label(addons[1], b'SWITCH IT ON')
    set_label(addons[3], b'DOWNLOAD AND RESTART')
    group = chain_to(next(r for r in roots if chain_to(r, FORMAT_GROUP)), FORMAT_GROUP)[-2]
    fresh = last_id(roots)
    for widget in addons:
        fresh = renumber(widget, fresh)
        nav[1].append(widget)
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
