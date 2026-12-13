#!/usr/bin/env python3
"""Write the loose tactical HUD scenes with the power button (docs/power-button.md) in the Repair and Sell row.

usage: bui_hud_power_build.py <TD TACTICAL_UI.BUI> <edited RA_TACTICAL_UI.BUI> <out GUI dir>

The row reads Repair, Sell, Power, Map. TD's scene (GDI, Nod and both TS sides) fits four plates where it had three,
on scripts/power_button_art.py's narrowed plates, over the four build tabs, both rows spread evenly over the cameo
grid and its scroll bar, with the power bar raised beside them;
RA's scene centres four tiles where its three were.
TF_BtnPower_Icon_Button and TF_BtnPower_Disabled_Quad are clones of the Map button and its quad, and the launcher
layer (redalert/tf_launcher.cpp) binds the click. A loose file overrides the CONFIG.MEG member at any size.
License: GPL v3.
"""
import copy
import os
import sys

from bui_mainmenu_pack_notice import element_in, element_of, rect_of, set_header, set_texture
from bui_tree import chain_to, last_id, load, renumber, swap_strings, write_loose

GROUP = b'RepairSellButton_Group'
BUTTONS = (b'BtnRepair', b'BtnSell', b'BtnPower', b'BtnMap')  # the row, left to right
POWER = b'TF_BtnPower'
TOOLTIP = (b'TEXT_COMMAND_CNC_RADAR_MAP_TOGGLE', b'TEXT_TF_COMMAND_POWER_TOGGLE')
TABS = (b'Structures_Tab_Button', b'Infantry_Tab_Button', b'Vehicle_Tab_Button', b'Super_Tab_Button')
RADAR_PANEL = b'SideBarRadar_BG'
BUILD_LIST = b'Structures_Group'  # the cameo grid and its scroll bar
TAB_FILL, PLATE_FILL = 80 / 91.2, 84 / 91.0  # the drawn art's share of its widget's width, measured in game
GAP = 8 / 83  # the gap between two drawn buttons, as a share of one's width
POWER_BAR = b'PowerBar'
RA_SHORT = 'RA_TACTICAL.BUI'  # RA's scene again, named as long as TD's for the sidebar styles (factions_build.py)

# Per scene: each button's texture set and disabled quad's texture, by the row's names; None keeps the stock one.
TD_ART = {
    b'BtnRepair': (b'TF_SideBar_Button_RepairN', b'tf_ui_sidebar_button_repairn_off'),
    b'BtnSell': (b'TF_SideBar_Button_SellN', b'tf_ui_sidebar_button_selln_off'),
    b'BtnPower': (b'TF_SideBar_Button_PowerN', b'tf_ui_sidebar_button_powern_off'),
    b'BtnMap': (b'TF_SideBar_Button_MapN', b'tf_ui_sidebar_button_mapn_off'),
}
RA_ART = {b'BtnPower': (b'TF_SideBar_RA_Button_Power', b'tf_ui_ra_sidebar_button_power_off')}


def names(button):
    if button == b'BtnPower':
        return POWER + b'_Icon_Button', POWER + b'_Disabled_Quad'
    return button + b'_Icon_Button', button + b'_Disabled_Quad'


def add_power(roots):
    """Clones Map's button and quad as the power button's, each straight after its source."""
    fresh = last_id(roots)
    for source, clone_name in zip(names(b'BtnMap'), names(b'BtnPower')):
        element = element_in(roots, source)
        chain = chain_to(next(r for r in roots if chain_to(r, source)), source)
        parent = chain[next(i for i, node in enumerate(chain) if node is element) - 1]
        clone = copy.deepcopy(element)
        set_header(clone, source, clone_name, rect_of(element, source), hidden=False)
        swap_strings(clone, dict([TOOLTIP]), {})
        fresh = renumber(clone, fresh)
        parent[1].insert(next(i for i, c in enumerate(parent[1]) if c is element) + 1, clone)


def place_row(roots, slots, width, art, map_set):
    """Sets each button and quad to its slot (left edges in the sidebar's units) and art; the power clone still names
    Map's set, `map_set`. Repair and Sell sit in their group, which spans them; the others sit in the sidebar."""
    _, y, _, h = rect_of(element_in(roots, GROUP), GROUP)
    group_w = slots[1] + width - slots[0]
    group = element_in(roots, GROUP)
    set_header(group, GROUP, GROUP, (slots[0], y, group_w, h), hidden=False)
    for button, x in zip(BUTTONS, slots):
        icon, quad = names(button)
        if button in (b'BtnRepair', b'BtnSell'):
            inner_x = 0.0 if button == b'BtnRepair' else 1.0 - width / group_w
            set_header(element_in(roots, icon), icon, icon, (inner_x, 0.0, width / group_w, 1.0), hidden=False)
        else:
            set_header(element_in(roots, icon), icon, icon, (x, y, width, h), hidden=False)
        set_header(element_in(roots, quad), quad, quad, (x, y, width, h), hidden=False)
        if button in art:
            texture_set, off = art[button]
            stock = map_set if button == b'BtnPower' else b'SideBar_Button_' + button[3:]
            counts = {}
            swap_strings(element_in(roots, icon), {stock: texture_set}, counts)
            assert counts.get(stock) == 1, (button, counts)
            set_texture(element_in(roots, quad), off)


def even_row(roots):
    """The four drawn buttons' left edges and width, spread evenly from the grid's left edge to its scroll bar's right."""
    group = element_in(roots, BUILD_LIST)
    gx, _, gw, _ = rect_of(group, BUILD_LIST)
    cx = rect_of(element_of(group, b'Column1_0'), b'Column1_0')[0]
    sx, _, sw, _ = rect_of(element_of(group, b'Scroll_Bar'), b'Scroll_Bar')
    left, right = gx + cx * gw, gx + (sx + sw) * gw
    width = (right - left) / (4 + 3 * GAP)
    return [left + i * width * (1 + GAP) for i in range(4)], width


def td_scene(roots):
    """The four plates stand over the four build tabs, both rows spread evenly over the grid and its scroll bar, and
    the power bar runs up beside them to the crest's panel."""
    lefts, drawn = even_row(roots)
    for tab, x in zip(TABS, lefts):
        _, y, _, h = rect_of(element_in(roots, tab), tab)
        set_header(element_in(roots, tab), tab, tab, (x - drawn * (1 / TAB_FILL - 1) / 2, y, drawn / TAB_FILL, h),
                   hidden=False)
    width = drawn / PLATE_FILL
    add_power(roots)
    place_row(roots, [x - (width - drawn) / 2 for x in lefts], width, TD_ART, b'SideBar_Button_Map')
    _, panel_y, _, panel_h = rect_of(element_in(roots, RADAR_PANEL), RADAR_PANEL)
    bar = element_in(roots, POWER_BAR)
    x, y, w, h = rect_of(bar, POWER_BAR)
    top = panel_y + panel_h
    set_header(bar, POWER_BAR, POWER_BAR, (x, top, w, y + h - top), hidden=False)


def ra_scene(roots):
    gx, _, gw, _ = rect_of(element_in(roots, GROUP), GROUP)
    mx, _, width, _ = rect_of(element_in(roots, b'BtnMap_Icon_Button'), b'BtnMap_Icon_Button')
    gap = mx - (gx + gw)
    start = (gx + mx + width) / 2 - (4 * width + 3 * gap) / 2
    add_power(roots)
    place_row(roots, [start + i * (width + gap) for i in range(4)], width, RA_ART, b'SideBar_RA_Button_Map')


def main(td_bui, ra_bui, out_dir):
    for src, build, name in ((td_bui, td_scene, 'TACTICAL_UI.BUI'), (ra_bui, ra_scene, 'RA_TACTICAL_UI.BUI')):
        base, roots = load(src)
        build(roots)
        out = os.path.join(out_dir, name)
        write_loose(base, roots, out)
        if name == 'RA_TACTICAL_UI.BUI':
            write_loose(base, roots, os.path.join(out_dir, RA_SHORT))
        print('wrote', out)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
