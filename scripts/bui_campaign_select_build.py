#!/usr/bin/env python3
"""Write the campaign selector, Data/ART/GUI/RA/TF_CAMPAIGNS.BUI, from the CAMPAIGNS page's frame.

usage: bui_campaign_select_build.py <loose RA_MISSIONSELECT.BUI> <RA_MAIN_MENU BUI> <out BUI>

The CAMPAIGNS page on ClientG's SplashScreen, as the ADD-ONS screen is (bui_addons_build.py), so the launcher layer
(redalert/tf_launcher.cpp) runs it. A row per campaign on the left, its logo, name and state, with the Bonus Gallery
glow when selected over the menu's invisible credits hot spot; on the right the selected campaign's name, logo,
description, credit and status. Start becomes OPEN. Rects are pixels of a 1280x800 Deck screenshot of the screen.
License: GPL v3.
"""
import sys

from bui_addons_build import (AMBER, BIG_TEXT, BRIGHT, CENTRE, FORMAT_GROUP, GET_RECT, GREEN, HIDE, LEFT,
                              SMALL_TEXT, quad, text)
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_tree import chain_to, last_id, load, micro, renumber, string_body, write_loose
from campaign_select_art import CAMPAIGN_LOGOS

ROW_TOP, ROW_STEP, ROW_HEIGHT = 356, 49, 44      # a row per campaign, TF_CAMPAIGN_COUNT in redalert/tf_campaigns.h
DETAIL_LINES = 4


def logo_texture(campaign):
    return b'tf_ui_campaign_logo_' + campaign.lower().encode()


def widgets(roots, menu):
    """The screen's added widgets, in draw order; ids not yet renumbered."""
    out = [text(roots, SMALL_TEXT, b'TF_CS_Intro', (222, 208, 840, 22), b'INTRO', GREEN, LEFT, hidden=False)]
    for row, campaign in enumerate(CAMPAIGN_LOGOS):
        y = ROW_TOP + row * ROW_STEP
        out.append(quad(menu, b'BonusButtonGlow_Quad', b'TF_CS_Glow%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None))
        out.append(quad(menu, b'Jurassic_Button_1', b'TF_CS_Row%d' % row, (209, y - 2, 407, ROW_HEIGHT + 4), None,
                        hidden=False))
        out.append(quad(menu, b'Button_BG', b'TF_CS_Logo%d' % row, (226, y + 3, 68, 38), logo_texture(campaign),
                        hidden=False))
        out.append(text(roots, SMALL_TEXT, b'TF_CS_Name%d' % row, (318, y + 2, 290, 22), b'NAME', BRIGHT, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_CS_State%d' % row, (318, y + 23, 290, 20), b'STATE', GREEN, LEFT))
        out.append(text(roots, SMALL_TEXT, b'TF_CS_Warn%d' % row, (318, y + 23, 290, 20), b'STATE', AMBER, LEFT))
    out.append(text(roots, BIG_TEXT, b'TF_CS_DName', (660, 312, 410, 28), b'NAME', BRIGHT, CENTRE))
    for row, campaign in enumerate(CAMPAIGN_LOGOS):
        out.append(quad(menu, b'Button_BG', b'TF_CS_DLogo%d' % row, (735, 356, 260, 100), logo_texture(campaign)))
    for line in range(DETAIL_LINES):
        out.append(text(roots, SMALL_TEXT, b'TF_CS_DLine%d' % line, (680, 462 + line * 18, 380, 18), b'LINE', GREEN,
                        LEFT))
    out += [text(roots, SMALL_TEXT, b'TF_CS_DCredit', (680, 534, 380, 18), b'CREDIT', BRIGHT, LEFT),
            text(roots, BIG_TEXT, b'TF_CS_Status', (690, 585, 350, 40), b'STATUS', BRIGHT, CENTRE),
            text(roots, BIG_TEXT, b'TF_CS_StatusW', (690, 585, 350, 40), b'STATUS', AMBER, CENTRE)]
    return out


def main(src, menu_src, out):
    base, roots = load(src)
    _, menu = load(menu_src)
    impl = next(c for c in roots[-1][1] if c[0] == 3)
    assert impl[1] == string_body(b'CNC_MissionSelect'), 'the CAMPAIGNS page no longer names CNC_MissionSelect'
    impl[1][:] = string_body(b'SplashScreen')
    for name in HIDE:
        element = element_in(roots, name)
        header = chain_to(element, name)[-1][1][0][1]
        header[micro(header, 0x09)[0]] = 1
    set_label(element_in(roots, b'UI_MissionSelect_Header_Text'), b'CAMPAIGNS')
    for name in (b'Start_Button', b'StartButton_Text'):
        set_header(element_in(roots, name), name, name, GET_RECT, hidden=False)
    set_label(element_in(roots, b'StartButton_Text'), b'OPEN')
    group = chain_to(next(r for r in roots if chain_to(r, FORMAT_GROUP)), FORMAT_GROUP)[-2]
    fresh = last_id(roots)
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
