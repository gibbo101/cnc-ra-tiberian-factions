#!/usr/bin/env python3
"""Write the loose tactical HUD scenes with the power button (docs/power-button.md) in the Repair and Sell row.

usage: bui_hud_power_build.py <TD TACTICAL_UI.BUI> <edited RA_TACTICAL_UI.BUI> <out GUI dir>

The row reads Repair, Sell, Power, Map. TD's scene (GDI, Nod and both TS sides) fits four plates where it had three,
on scripts/power_button_art.py's narrowed plates, over the four build tabs, with the power bar raised beside them;
RA's scene centres four tiles where its three were.
TF_BtnPower_Icon_Button and TF_BtnPower_Disabled_Quad are clones of the Map button and its quad, and the launcher
layer (redalert/tf_launcher.cpp) binds the click. A loose file overrides the CONFIG.MEG member at any size.
License: GPL v3.
"""
import copy
import os
import sys

from bui_mainmenu_pack_notice import element_in, rect_of, set_header, set_texture
from bui_tree import last_id, load, renumber, swap_strings, write_loose

GROUP = b'RepairSellButton_Group'
BUTTONS = (b'BtnRepair', b'BtnSell', b'BtnPower', b'BtnMap')  # the row, left to right
POWER = b'TF_BtnPower'
TOOLTIP = (b'TEXT_COMMAND_CNC_RADAR_MAP_TOGGLE', b'TEXT_TF_COMMAND_POWER_TOGGLE')
TD_PLATE = (260, 188)  # TD's plate width in pixels, stock and narrowed
TABS = (b'Structures_Tab_Button', b'Infantry_Tab_Button', b'Vehicle_Tab_Button', b'Super_Tab_Button')
RADAR_PANEL = b'SideBarRadar_BG'
POWER_BAR = b'PowerBar'

# Per scene: each button's texture set and disabled quad's texture, by the row's names; None keeps the stock one.
TD_ART = {
    b'BtnRepair': (b'TF_SideBar_Button_RepairN', b'tf_ui_sidebar_button_repairn_off'),
    b'BtnSell': (b'TF_SideBar_Button_SellN', b'tf_ui_sidebar_button_selln_off'),
    b'BtnPower': (b'TF_SideBar_Button_PowerN', b'tf_ui_sidebar_button_powern_off'),
    b'BtnMap': (b'TF_SideBar_Button_MapN', b'tf_ui_sidebar_button_mapn_off'),
}
RA_ART = {b'BtnPower': (b'TF_SideBar_RA_Button_Power', b'tf_ui_ra_sidebar_button_power_off')}


def parent_of(node, target):
    nid, body = node
    if isinstance(body, list):
        for c in body:
            if c is target:
                return node
            found = parent_of(c, target)
            if found:
                return found
    return None


def names(button):
    if button == b'BtnPower':
        return POWER + b'_Icon_Button', POWER + b'_Disabled_Quad'
    return button + b'_Icon_Button', button + b'_Disabled_Quad'


def add_power(roots):
    """Clones Map's button and quad as the power button's, each straight after its source."""
    fresh = last_id(roots)
    for source, clone_name in zip(names(b'BtnMap'), names(b'BtnPower')):
        element = element_in(roots, source)
        parent = next(p for p in (parent_of(r, element) for r in roots) if p)
        clone = copy.deepcopy(element)
        set_header(clone, source, clone_name, rect_of(element, source), hidden=False)
        counts = {}
        swap_strings(clone, dict([TOOLTIP]), counts)
        fresh = renumber(clone, fresh)
        parent[1].insert(next(i for i, c in enumerate(parent[1]) if c is element) + 1, clone)


def place_row(roots, slots, width, art):
    """Sets each button and quad to its slot (left edges in the sidebar's units) and art. Repair and Sell sit in
    their group, which spans them; the others sit in the sidebar."""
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
            if button != b'BtnPower':
                stock = b'SideBar_Button_' + button[3:]
                counts = {}
                swap_strings(element_in(roots, icon), {stock: texture_set}, counts)
                assert counts.get(stock) == 1, (button, counts)
            set_texture(element_in(roots, quad), off)


def td_scene(roots):
    """The four plates stand over the four build tabs, and the power bar runs up beside them to the crest's panel."""
    _, _, mw, _ = rect_of(element_in(roots, b'BtnMap_Icon_Button'), b'BtnMap_Icon_Button')
    width = mw * TD_PLATE[1] / TD_PLATE[0]
    slots = [rect_of(element_in(roots, tab), tab)[0] for tab in TABS]
    add_power(roots)
    swap_power_set(roots, b'SideBar_Button_Map')
    place_row(roots, slots, width, TD_ART)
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
    swap_power_set(roots, b'SideBar_RA_Button_Map')
    place_row(roots, [start + i * (width + gap) for i in range(4)], width, RA_ART)


def swap_power_set(roots, map_set):
    """The power button's clone still names Map's texture set: rename it to the power set the scene's art gives."""
    icon = names(b'BtnPower')[0]
    art = TD_ART if map_set == b'SideBar_Button_Map' else RA_ART
    counts = {}
    swap_strings(element_in(roots, icon), {map_set: art[b'BtnPower'][0]}, counts)
    assert counts.get(map_set) == 1, counts


def main(td_bui, ra_bui, out_dir):
    for src, build, name in ((td_bui, td_scene, 'TACTICAL_UI.BUI'), (ra_bui, ra_scene, 'RA_TACTICAL_UI.BUI')):
        base, roots = load(src)
        build(roots)
        out = os.path.join(out_dir, name)
        write_loose(base, roots, out)
        print('wrote', out)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
