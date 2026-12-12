#!/usr/bin/env python3
"""Write the loose TS HUD scenes, one per Tiberian Sun side, from the loose TD scene (docs/ts-sidebar.md).

usage: bui_hud_ts_build.py <loose TACTICAL_UI.BUI> <tab entry base BUI> <power bar base BUI> <out GUI dir>

Each TS side loads its own scene (factions_build.py). It is TD's scene, power button and all, so every widget the
launcher binds by name works unchanged; only its art differs: the quads drawing a stock piece in PIECES draw the
side's own texture, which ts_sidebar_art.py paints. A side with its own controls also names its own texture sets
(gui_texturesets_build.py) and its own copies of the tab and power bar scenes. A loose file is not size-locked.
License: GPL v3.
"""
import os
import sys

from bui_tree import load, swap_strings, write_loose

# Scene -> (its texture prefix, the TS side's sidebar MIX inside TIBSUN.MIX).
SIDES = {
    'TS_TACTICAL.BUI': ('tf_tsgdi_sidebar', 'SIDEC01.MIX'),
    'TN_TACTICAL.BUI': ('tf_tsnod_sidebar', 'SIDEC02.MIX'),
}
# The stock textures each scene replaces, by the part after ui_sidebar_.
PIECES = ('radarbg', 'sellrepairbg', 'buildbarbg')
TAB_ENTRY, POWER_BAR = b'Art\\GUI\\UI_Sidebar_Tab_Entry.bui', b'Art\\GUI\\UI_SideBar_PowerBar.bui'
# A side drawing its own controls: scene -> (its scene swaps, its tab entry's, its power bar's, its sub-scenes' names).
OWN_CONTROLS = {
    'TN_TACTICAL.BUI': (
        {b'UI_Sidebar_TopButton': b'tf_tsnod_sidebar_topbutton',
         **{f'TF_SideBar_Button_{b}N'.encode(): f'TF_SideBar_Button_{b}T'.encode()
            for b in ('Repair', 'Sell', 'Power', 'Map')},
         **{f'tf_ui_sidebar_button_{b}n_off'.encode(): f'tf_ui_sidebar_button_{b}t_off'.encode()
            for b in ('repair', 'sell', 'power', 'map')},
         **{f'SideBar_Button_{b}'.encode(): f'TF_SideBar_Button_{b}T'.encode() for b in ('Menu', 'Players', 'Ping')},
         b'SideBar_TD_BuildList': b'TF_SideBar_TN_BuildList'},
        {b'SideBar_TabButton_Base': b'TF_SideBar_TabButton_TN',
         b'ui_sidebar_tabbutton_disabled': b'tf_tsnod_tabbutton_disabled',
         b'ui_sidebar_tabbutton_pulse': b'tf_tsnod_tabbutton_pulse'},
        {b'ui_sidebar_powerbg': b'tf_tsnod_sidebar_powerbg'},
        ('TN_SIDEBAR_TAB_ENTRY.BUI', 'TN_SIDEBAR_POWERBAR.BUI')),
}


def swapped(src, mapping, out):
    """Writes src to out with every name in mapping swapped, failing if any name isn't there."""
    base, roots = load(src)
    counts = {}
    for root in roots:
        swap_strings(root, mapping, counts)
    missing = [name for name in mapping if name not in counts]
    assert not missing, (src, 'names not found', missing)
    write_loose(base, roots, out)
    print('wrote', out, 'swapped', sum(counts.values()))


def main(td_bui, tab_bui, power_bui, out_dir):
    """Writes each TS side's scene, and the sub-scenes of a side with its own controls, into out_dir."""
    for scene, (prefix, _) in SIDES.items():
        mapping = {b'ui_sidebar_' + p.encode(): f'{prefix}_{p}'.encode() for p in PIECES}
        if scene in OWN_CONTROLS:
            scene_swaps, tab_swaps, power_swaps, (tab_out, power_out) = OWN_CONTROLS[scene]
            mapping.update(scene_swaps)
            mapping[TAB_ENTRY] = f'Art\\GUI\\{tab_out}'.encode()
            mapping[POWER_BAR] = f'Art\\GUI\\{power_out}'.encode()
            swapped(tab_bui, tab_swaps, os.path.join(out_dir, tab_out))
            swapped(power_bui, power_swaps, os.path.join(out_dir, power_out))
        swapped(td_bui, mapping, os.path.join(out_dir, scene))


if __name__ == '__main__':
    if len(sys.argv) != 5:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
