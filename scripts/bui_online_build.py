#!/usr/bin/env python3
"""Write the TIBERIAN FACTIONS ONLINE page, Data/ART/GUI/RA/TF_ONLINE.BUI, from the LAN Join screen as the mod's
lobby build left it, so it looks like the game's own JOIN MATCH screen; the layout is in docs/tf-online.md.
License: GPL v3.

Also writes TF_ON_MINIMAP.BUI, the page's copy of the map preview with every start position a plain white ring:
nobody is placed yet, so the stock slot colours would mean nothing. The loose LAN lobby gains the stock online lobby's
PRIVATE LOBBY box, and both it and the page carry the stock private-game dialog in the mod's steel buttons, hidden and
drawn last, so it opens over them. The loose LAN lobby and LAN Join screen gain a Co-op map tab beside Official, and
the lobby a list for a co-op map's briefing, with its row scene TF_BRIEF_ROW.BUI.

usage: bui_online_build.py <edited UI_LAN_MULTIPLAYERMENU.BUI> <loose RA_MISSIONSELECT.BUI> <RA_MAIN_MENU BUI>
                          <UI_MENU_MINIMAP base BUI> <edited UI_LAN_GAMELOBBY.BUI> <UI_GAMELOBBY base BUI>
                          <UI_PRIVATEGAME_DIALOG base BUI> <out GUI dir> <edited UI_LISTBOX_MAPSELECT_ENTRY.BUI>
"""
import copy
import os
import struct
import sys

from bui_addons_build import AMBER, BRIGHT, CENTRE, GREEN, LEFT, SMALL_TEXT, align, quad_at, tint
from bui_encyclopedia_build import set_hidden
from bui_mainmenu_pack_notice import element_in, set_header, set_label
from bui_tree import (chain_to, last_id, leaves, load, micro, rename_widget, renumber, replace_texture_set, string_body,
                      string_value, write_loose)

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
CODE_RECT = (0.635, 0.911, 0.17, 0.06)            # JOIN WITH CODE, left of JOIN in the bottom bar
PRIVATE_GROUP = b'PrivateGame_Group'
PRIVATE_RECT = (0.29, 0.891, 0.147, 0.052)        # the lobby's bottom bar, right of BACK
STOCK_BUTTONS, STEEL_BUTTONS = b'FlatGreenTextButton', b'TF_MainMenuSteelButton_Textures'
DIALOG_GROUP = b'TF_PV_Group'
# The lobby's map tabs, left to right, each a disabled quad, a label and a button; Coop is a copy of Official.
LOBBY_TABS = (b'Official', b'Coop', b'Custom', b'Details')
TAB_STEP, TAB_WIDTH = 0.249, 0.253               # four tabs where the stock three sit (0.331 apart, 0.337 wide)
COOP_LABEL = b'TEXT_TF_COOP_TAB'                 # written by coop_official_maps.py
# A co-op map's briefing, over the map preview's details: a copy of the map list, one text line per row.
BRIEF_RECT = (0.617, 0.2345, 0.213, 0.180)       # right of the preview's picture, above USER MAPS
BRIEF_ROW_HEIGHT = 0.0225                        # the list's row height (the map list's 0.0352), in setup group units
LIST_ROW_HEIGHT = 0x05                           # the micro-chunk holding it, in the list's leaf 4
MAP_LIST_SET, BRIEF_LIST_SET = b'MapListFrame', b'BriefingListFrame'  # EA's briefing set: no row highlight
MAP_ROW_BUI, BRIEF_ROW_BUI = b'Art\\GUI\\UI_ListBox_MapSelect_Entry.bui', b'Art\\GUI\\RA\\TF_Brief_Row.bui'
BRIEF_ROW_HIDE = (b'InstanceEntryBG', b'HeaderGroup', b'Legacy_UI', b'Map_Climate_Text', b'Map_Size_Text',
                  b'Map_Players_Text')
DIALOG_HOSTS = (b'Launch_Group', b'Enter_Password_Group')  # a hidden whole-screen group to copy as the dialog's
DIALOG_NAMES = ((b'Button_1', b'TF_PV_Confirm'), (b'Button_2', b'TF_PV_Cancel'), (b'PrivateHeader_Text', b'TF_PV_Header'),
                (b'PrivateDescription_Text', b'TF_PV_Desc'), (b'RandomCodeEditBox', b'TF_PV_Code'),
                (b'DialogOverlay_Quad', b'TF_PV_Overlay'), (b'Dialog_Group', b'TF_PV_Box'))
HEADINGS = ((b'TF_ON_HeadHost', b'HOST', 0.104), (b'TF_ON_HeadMap', b'MAP', 0.253),
            (b'TF_ON_HeadPlayers', b'PLAYERS', 0.402))
HIDE = (b'FilterButtons_Group', b'Game_AlphaSort_Button', b'LoadingLobbiesGroup', b'MatchDetails_Scene',
        b'ModsEnabled_Scene', b'Lobby_Chat_Scene', b'JoinButtonDisabled_Quad', b'Icon_Button_BrowseWorkshop',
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
    button = copy.deepcopy(element_in(roots, b'Join_Button'))
    set_header(button, b'Join_Button', b'TF_ON_Code', CODE_RECT, hidden=False)
    set_label(button, b'JOIN WITH CODE')
    out.append(button)
    return out


def root_element(roots):
    """The screen's root widget, whose children are drawn in order."""
    return roots[1][1][0]


def embed_dialog(roots, dialog_src):
    """Appends the stock private-game dialog to the screen's root, hidden, in a group spanning the whole display."""
    _, dialog = load(dialog_src)
    swapped = sum(replace_texture_set(leaf[1], STOCK_BUTTONS, STEEL_BUTTONS) for r in dialog for leaf in leaves(r))
    assert swapped == 2, f'{swapped} buttons restyled, expected 2'
    host = next(name for name in DIALOG_HOSTS if chain_to(root_element(roots), name))
    group = copy.deepcopy(element_in(roots, host))
    header = root_element(roots)[1][0]
    widget = header[1][0][1]
    at, _ = micro(widget, 0x02)
    x, y, w, h = struct.unpack_from('<4f', widget, at)
    set_header(group, host, DIALOG_GROUP, (-x / w, -y / h, 1 / w, 1 / h), hidden=True)
    element = chain_to(group, DIALOG_GROUP)[-2]
    element[1][1:] = [copy.deepcopy(slot) for slot in root_element(dialog)[1][1:]]
    for old, new in DIALOG_NAMES:
        assert rename_widget(group, old, new) == 1, old
    renumber(group, last_id(roots))
    root_element(roots)[1].append(group)


def main(join_src, mission_src, menu_src, dialog_src, out):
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
    embed_dialog(roots, dialog_src)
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


def tab_widgets(tab):
    return (tab + b'ButtonDisabled_Quad', tab + b'Button_Text', tab + b'_Button')


def coop_tab(roots, hidden):
    """Adds the Co-op map tab, a copy of the Official tab, after it, and narrows the four tabs to share the row. The
    lobby's ships hidden for the DLL to show once it binds the tab."""
    stock = [element_in(roots, name) for name in tab_widgets(b'Official')]
    chain = chain_to(next(r for r in roots if chain_to(r, b'Official_Button')), b'Official_Button')
    parent = next(n for n in chain if isinstance(n[1], list) and any(c is stock[-1] for c in n[1]))
    at = max(i for i, c in enumerate(parent[1]) if any(c is e for e in stock))
    fresh = last_id(roots)
    for offset, (name, element) in enumerate(zip(tab_widgets(b'Official'), stock)):
        clone = copy.deepcopy(element)
        fresh = renumber(clone, fresh)
        assert rename_widget(clone, name, name.replace(b'Official', b'Coop', 1)) == 1, name
        if offset > 0:
            set_label(clone, COOP_LABEL)
        parent[1].insert(at + 1 + offset, clone)
    for slot, tab in enumerate(LOBBY_TABS):
        for name in tab_widgets(tab):
            widget = chain_to(element_in(roots, name), name)[-1][1][0][1]
            at_rect, size = micro(widget, 0x02)
            assert size == 16, name
            _, y, _, h = struct.unpack_from('<4f', widget, at_rect)
            struct.pack_into('<4f', widget, at_rect, slot * TAB_STEP, y, TAB_WIDTH, h)
            if tab == b'Coop':
                at_hidden, _ = micro(widget, 0x09)
                widget[at_hidden] = 1 if hidden else 0


def set_row_height(list_element, height):
    """Sets a list's row height, in its parent's units."""
    body = next(c[1] for c in list_element[1] if c[0] == 4 and isinstance(c[1], list))
    leaf = next(c[1] for c in body if c[0] == 4 and not isinstance(c[1], list))
    at, size = micro(leaf, LIST_ROW_HEIGHT)
    assert size == 4, 'the list no longer holds its row height as a float'
    struct.pack_into('<f', leaf, at, height)


def set_row_scene(example, old, new):
    """Makes a list's example row show the scene `new` instead of `old`."""
    scenes = [leaf for leaf in leaves(example) if string_value(leaf[1]) == old]
    assert len(scenes) == 1, "the list's example row no longer names its scene once"
    scenes[0][1][:] = string_body(new)


def briefing(roots, group):
    """Adds the briefing list and its example row, hidden, to the lobby's setup group for the DLL to fill."""
    fresh = last_id(roots)
    example_rect = (0.0, 0.0, BRIEF_RECT[2], BRIEF_ROW_HEIGHT)
    for name, new, rect in ((b'List_Instances', b'TF_Brief_List', BRIEF_RECT),
                            (b'List_Box_Entry_Example', b'TF_Brief_Example', example_rect)):
        clone = copy.deepcopy(element_in(roots, name))
        set_header(clone, name, new, rect, hidden=True)
        fresh = renumber(clone, fresh)
        group[1].append(clone)
    brief_list = group[1][-2]
    swapped = sum(replace_texture_set(leaf[1], MAP_LIST_SET, BRIEF_LIST_SET) for leaf in leaves(brief_list))
    assert swapped > 0, 'the map list no longer names its texture set'
    set_row_height(brief_list, BRIEF_ROW_HEIGHT)
    set_row_scene(group[1][-1], MAP_ROW_BUI, BRIEF_ROW_BUI)


def brief_row(src, out):
    """The briefing list's row: the map list's row with only its name text, across the whole row."""
    base, roots = load(src)
    for name in BRIEF_ROW_HIDE:
        set_hidden(roots, name)
    set_header(element_in(roots, b'Map_Name_Text'), b'Map_Name_Text', b'Map_Name_Text', (0.0, 0.0, 1.0, 1.0),
               hidden=False)
    write_loose(base, roots, out)
    print('wrote', out)


def lobby(src, online_src, dialog_src, out):
    """The LAN lobby with a Co-op map tab, the stock online lobby's PRIVATE LOBBY box in its bottom bar, hidden until
    hosting online, the co-op briefing list and the private-game dialog."""
    base, roots = load(src)
    coop_tab(roots, hidden=True)
    _, online = load(online_src)
    box = copy.deepcopy(element_in(online, PRIVATE_GROUP))
    set_header(box, PRIVATE_GROUP, PRIVATE_GROUP, PRIVATE_RECT, hidden=True)
    group = chain_to(next(r for r in roots if chain_to(r, SETUP_GROUP)), SETUP_GROUP)[-2]
    renumber(box, last_id(roots))
    group[1].append(box)
    briefing(roots, group)
    embed_dialog(roots, dialog_src)
    write_loose(base, roots, out)
    print('wrote', out)


def join_screen(src, out):
    """The LAN Join screen with the lobby's Co-op map tab, so its tab row matches the lobby's."""
    base, roots = load(src)
    coop_tab(roots, hidden=False)
    write_loose(base, roots, out)
    print('wrote', out)


if __name__ == '__main__':
    if len(sys.argv) != 10:
        print(__doc__)
        sys.exit(1)
    gui = sys.argv[8]
    main(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[7], os.path.join(gui, 'RA', 'TF_ONLINE.BUI'))
    minimap(sys.argv[4], os.path.join(gui, 'RA', 'TF_ON_MINIMAP.BUI'))
    lobby(sys.argv[5], sys.argv[6], sys.argv[7], os.path.join(gui, 'UI_LAN_GAMELOBBY.BUI'))
    join_screen(sys.argv[1], os.path.join(gui, 'UI_LAN_MULTIPLAYERMENU.BUI'))
    brief_row(sys.argv[9], os.path.join(gui, 'RA', 'TF_BRIEF_ROW.BUI'))
