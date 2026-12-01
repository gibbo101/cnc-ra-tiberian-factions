#!/usr/bin/env python3
"""Write the TIBERIAN FACTIONS ONLINE page, Data/ART/GUI/RA/TF_ONLINE.BUI, from the LAN Join screen as the mod's
lobby build left it, so it looks like the game's own JOIN MATCH screen; the layout is in docs/tf-online.md.
License: GPL v3.

Also writes TF_ON_MINIMAP.BUI, the page's copy of the map preview with every start position a plain white ring:
nobody is placed yet, so the stock slot colours would mean nothing.

usage: bui_online_build.py <edited UI_LAN_MULTIPLAYERMENU.BUI> <loose RA_MISSIONSELECT.BUI> <RA_MAIN_MENU BUI>
                          <UI_MENU_MINIMAP base BUI> <out GUI/RA dir>
"""
import copy
import os
import sys

from bui_addons_build import AMBER, BRIGHT, CENTRE, GREEN, LEFT, SMALL_TEXT, align, quad_at, tint
from bui_encyclopedia_build import set_hidden
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_tree import chain_to, last_id, load, renumber, string_body, string_value, write_loose

SETUP_GROUP = b'UI_Multiplayer_SetupGroup'
MINIMAP_BUI, PAGE_MINIMAP_BUI = b'Art\\GUI\\UI_Menu_MiniMap.bui', b'Art\\GUI\\RA\\TF_On_MiniMap.bui'
START_RINGS = 8
WHITE_RING = (1.0, 1.0, 1.0, 1.0)
RULES_TAB_RECT = (0.331, 0.0, 0.337, 0.984)       # the middle tab's slot, beside ADD-ONS
PANEL_LINES = 8                                   # ONLINE_LINES in redalert/tf_launcher.cpp
ADDON_LINES = PANEL_LINES - 1                     # the last line holds the match note and GO TO ADD-ONS
LINE_TOP, LINE_STEP, LINE_HEIGHT = 0.548, 0.0385, 0.03
MARK_X, MARK_WIDTH = 0.765, 0.035                 # a square mark beside each add-on line
ADDONS_RECT = (0.765, LINE_TOP + ADDON_LINES * LINE_STEP - 0.005, 0.18, 0.04)
HEADINGS = ((b'TF_ON_HeadHost', b'HOST', 0.104), (b'TF_ON_HeadMap', b'MAP', 0.253),
            (b'TF_ON_HeadPlayers', b'PLAYERS', 0.402))
HIDE = (b'FilterButtons_Group', b'Game_AlphaSort_Button', b'LoadingLobbiesGroup', b'MatchDetails_Scene',
        b'ModsEnabled_Scene', b'Lobby_Chat_Scene', b'JoinButtonDisabled_Quad', b'Group_Workshop',
        b'MultiplayerButtonDisabled_Quad', b'MultiplayerDisabledText', b'HostButtonDisabled_Quad', b'HostDisabledText',
        b'OfficialButtonDisabled_Quad', b'CustomButtonDisabled_Quad', b'DetailsButtonDisabled_Quad',
        b'Custom_Button', b'CustomButton_Text')


def small(mission, name, rect, label, colour, alignment, hidden=True):
    """A copy of the CAMPAIGNS page's small text at `rect` in the setup group's units."""
    element = copy.deepcopy(element_in(mission, SMALL_TEXT))
    set_header(element, SMALL_TEXT, name, rect, hidden)
    set_label(element, label)
    tint(element, name, colour)
    assert align(element, alignment) == 1, name
    return element


def widgets(roots, mission, menu):
    """The page's added widgets, in draw order; ids not yet renumbered."""
    out = [small(mission, b'TF_ON_Status', (0.03, 0.117, 0.94, 0.026), b'STATUS', BRIGHT, CENTRE)]
    for name, label, x in HEADINGS:
        out.append(small(mission, name, (x, 0.228, 0.14, 0.026), label, BRIGHT, LEFT, hidden=False))
    for line in range(PANEL_LINES):
        y = LINE_TOP + line * LINE_STEP
        out.append(small(mission, b'TF_ON_L%d' % line, (0.49, y, 0.27, LINE_HEIGHT), b'LINE', GREEN, LEFT))
        out.append(small(mission, b'TF_ON_LW%d' % line, (0.49, y, 0.27, LINE_HEIGHT), b'LINE', AMBER, LEFT))
        if line < ADDON_LINES:
            for mark in (b'TICK', b'CROSS'):
                out.append(quad_at(menu, b'Button_BG', b'TF_ON_%s%d' % (mark.title(), line),
                                   (MARK_X, y, MARK_WIDTH, LINE_HEIGHT), b'tf_ui_mark_' + mark.lower()))
    button = copy.deepcopy(element_in(roots, b'Join_Button'))
    set_header(button, b'Join_Button', b'TF_ON_AddOns', ADDONS_RECT, hidden=True)
    set_label(button, b'GO TO ADD-ONS')
    out.append(button)
    return out


def main(join_src, mission_src, menu_src, out):
    base, roots = load(join_src)
    _, mission = load(mission_src)
    _, menu = load(menu_src)
    impl = next(c for c in roots[-1][1] if c[0] == 3)
    assert impl[1] == string_body(b'LANJoinDialog'), 'the LAN Join screen no longer names LANJoinDialog'
    impl[1][:] = string_body(b'SplashScreen')
    for name in HIDE:
        set_hidden(roots, name)
    set_label(element_in(roots, b'Title_Text'), b'TIBERIAN FACTIONS ONLINE')
    set_label(element_in(roots, b'No_Matches_Text'), b'NO GAMES YET')
    set_label(element_in(roots, b'Official_Button'), b'ADD-ONS')
    set_label(element_in(roots, b'Details_Button'), b'RULES')
    for name in (b'Details_Button', b'DetailsButton_Text'):
        set_header(element_in(roots, name), name, name, RULES_TAB_RECT, hidden=False)
    paths = []

    def find_minimap(node):
        if isinstance(node[1], list):
            for child in node[1]:
                find_minimap(child)
        elif string_value(node[1]) == MINIMAP_BUI:
            paths.append(node)

    for root in roots:
        find_minimap(root)
    assert len(paths) == 1, 'the Join screen no longer names the map preview once'
    paths[0][1][:] = string_body(PAGE_MINIMAP_BUI)
    group = chain_to(next(r for r in roots if chain_to(r, SETUP_GROUP)), SETUP_GROUP)[-2]
    assert isinstance(group[1], list), 'the setup group has no children'
    fresh = last_id(roots)
    for widget in widgets(roots, mission, menu):
        fresh = renumber(widget, fresh)
        group[1].append(widget)
    write_loose(base, roots, out)
    print('wrote', out)


def minimap(src, out):
    """The page's map preview: the stock one with every start ring tinted white."""
    base, roots = load(src)
    for ring in range(START_RINGS):
        name = b'LocButton_%02d' % ring
        tint(element_in(roots, name), name, WHITE_RING)
    write_loose(base, roots, out)
    print('wrote', out)


if __name__ == '__main__':
    if len(sys.argv) != 6:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1], sys.argv[2], sys.argv[3], os.path.join(sys.argv[5], 'TF_ONLINE.BUI'))
    minimap(sys.argv[4], os.path.join(sys.argv[5], 'TF_ON_MINIMAP.BUI'))
