#!/usr/bin/env python3
"""Write the loose TS HUD scenes, one per Tiberian Sun side, from the loose TD scene (docs/ts-sidebar.md).

usage: bui_hud_ts_build.py <loose TACTICAL_UI.BUI> <tab entry base BUI> <power bar base BUI> <out GUI dir>

Each TS side loads its own scene (factions_build.py). It is TD's scene, power button and all, so every widget the
launcher binds by name works unchanged; only its art differs: the quads drawing a stock piece in PIECES draw the
side's own texture, which ts_sidebar_art.py paints. A side with its own controls (OWN_CONTROLS) also names its own
texture sets (gui_texturesets_build.py), its own copies of the tab and power bar scenes, its own colours and its own
header button places. A loose file is not size-locked.
License: GPL v3.
"""
import copy
import os
import struct
import sys

from bui_mainmenu_pack_notice import element_in, rect_of, set_header
from bui_tree import chain_to, headers, last_id, load, micro_floats, renumber, swap_strings, write_loose

# Scene -> (its texture prefix, the TS side's sidebar MIX inside TIBSUN.MIX).
SIDES = {
    'TS_TACTICAL.BUI': ('tf_tsgdi_sidebar', 'SIDEC01.MIX'),
    'TN_TACTICAL.BUI': ('tf_tsnod_sidebar', 'SIDEC02.MIX'),
}
# The stock textures each scene replaces, by the part after ui_sidebar_.
PIECES = ('radarbg', 'sellrepairbg', 'buildbarbg')
TAB_ENTRY, POWER_BAR = b'Art\\GUI\\UI_Sidebar_Tab_Entry.bui', b'Art\\GUI\\UI_SideBar_PowerBar.bui'
CREDITS, TD_CREDITS = b'Credits_Text', (0.212, 0.749, 0.0, 1.0)
TAB_PROGRESS, TD_PROGRESS = b'SidebarTabQueueProgress', {5: (0.0, 1.0, 0.0, 1.0), 0xa: (0.2, 1.0, 0.2, 1.0)}
POWER_BARS, TD_SEGMENTS = (b'ProgressBar_Red', b'ProgressBar_Green', b'ProgressBar_Yellow'), 42
EMPTY_BAR = b'TF_ProgressBar_Empty'  # under the live bars, never filled, so every segment shows empty
EMPTY_PIP = (0.24, 0.22, 0.19, 1.0)  # an empty segment's tint over the filled pip art: the mockup's dark pip

OWN_CONTROLS = {
    'TN_TACTICAL.BUI': {
        'scene': {b'UI_Sidebar_TopButton': b'tf_tsnod_sidebar_topbutton',
                  **{f'TF_SideBar_Button_{b}N'.encode(): f'TF_SideBar_Button_{b}T'.encode()
                     for b in ('Repair', 'Sell', 'Power', 'Map')},
                  **{f'tf_ui_sidebar_button_{b}n_off'.encode(): f'tf_ui_sidebar_button_{b}t_off'.encode()
                     for b in ('repair', 'sell', 'power', 'map')},
                  **{f'SideBar_Button_{b}'.encode(): f'TF_SideBar_Button_{b}T'.encode()
                     for b in ('Menu', 'Players', 'Ping')},
                  b'SideBar_TD_BuildList': b'TF_SideBar_TN_BuildList'},
        'tab_entry': ('TN_SIDEBAR_TAB_ENTRY.BUI',
                      {b'SideBar_TabButton_Base': b'TF_SideBar_TabButton_TN',
                       b'ui_sidebar_tabbutton_disabled': b'tf_tsnod_tabbutton_disabled',
                       b'ui_sidebar_tabbutton_pulse': b'tf_tsnod_tabbutton_pulse'}),
        'power_bar': ('TN_SIDEBAR_POWERBAR.BUI',
                      {b'ui_sidebar_powerbg': b'tf_tsnod_sidebar_powerbg',
                       b'Powerbar_Segment': b'TF_TN_Powerbar_Segment',
                       b'UI_Sidebar_PowerSegment_Empty': b'TF_TSNod_PowerSegment_Empty',
                       b'UI_Sidebar_PowerSegment_Filled': b'TF_TSNod_PowerSegment_Filled'}),
        'segments': 78,  # the mockup's pips: 8 units apart up the power column
        'credits': (0.88, 0.2, 0.16, 1.0),
        'tab_progress': {5: (205 / 255, 205 / 255, 215 / 255, 1.0), 0xa: (1.0, 250 / 255, 248 / 255, 1.0)},  # the icons' SILVER, LIT
        # The header buttons' rects, as shares of the header: the mockup's 30 x 26 plates on the bar above the red
        # line, left of the right end block.
        'header': {b'Ping_Button': (0.681, 0.018, 0.0818, 0.767), b'Player_Button': (0.761, 0.018, 0.0818, 0.767),
                   b'Menu_Button': (0.842, 0.018, 0.0818, 0.767)},
    },
}


def tint_credits(roots, tint):
    """Sets the credits text's colour, TD's green in the stock scene."""
    (header,) = headers(roots, CREDITS)
    widget, at = micro_floats(header, 3)
    assert tuple(round(v, 3) for v in struct.unpack_from('<4f', widget, at)) == TD_CREDITS
    struct.pack_into('<4f', widget, at, *tint)


def progress_props(element):
    """A progress bar's property micro-chunks: 02 its value, 05 / 0a its colours, 09 its segment count, 0b its
    empty part's colour."""
    leaf = next(c for c in element[1] if c[0] == 4 and isinstance(c[1], list))
    return next(c[1] for c in leaf[1] if c[0] == 1 and not isinstance(c[1], list))


def prop_at(props, tag):
    p = 0
    while p + 2 <= len(props):
        if props[p] == tag:
            return p + 2
        p += 2 + props[p + 1]
    raise KeyError(tag)


def colour_progress(roots, colours):
    """Sets the tab's build progress bar's colours (fill and its light edge), TD's greens in the stock scene."""
    props = progress_props(element_in(roots, TAB_PROGRESS))
    for tag, rgba in colours.items():
        at = prop_at(props, tag)
        assert tuple(round(v, 3) for v in struct.unpack_from('<4f', props, at)) == TD_PROGRESS[tag], tag
        struct.pack_into('<4f', props, at, *rgba)


def segment_power(roots, segments):
    """Gives the power bars segments pips, and clones the first as an always-empty bar beneath them whose empty
    segments draw opaque in EMPTY_PIP, so the column shows dark pips where no bar is filled."""
    for bar in POWER_BARS:
        props = progress_props(element_in(roots, bar))
        at = prop_at(props, 9)
        assert struct.unpack_from('<I', props, at)[0] == TD_SEGMENTS, bar
        struct.pack_into('<I', props, at, segments)
    first = element_in(roots, POWER_BARS[0])
    chain = chain_to(next(r for r in roots if chain_to(r, POWER_BARS[0])), POWER_BARS[0])
    parent = chain[next(i for i, node in enumerate(chain) if node is first) - 1]
    empty = copy.deepcopy(first)
    set_header(empty, POWER_BARS[0], EMPTY_BAR, rect_of(first, POWER_BARS[0]), hidden=False)
    props = progress_props(empty)
    struct.pack_into('<f', props, prop_at(props, 2), 0.0)
    struct.pack_into('<4f', props, prop_at(props, 0xb), *EMPTY_PIP)
    renumber(empty, last_id(roots))
    parent[1].insert(next(i for i, c in enumerate(parent[1]) if c is first), empty)


def place_header(roots, rects):
    """Sets each header button's rect."""
    for name, rect in rects.items():
        (header,) = headers(roots, name)
        widget, at = micro_floats(header, 2)
        struct.pack_into('<4f', widget, at, *rect)


def swapped(src, mapping, out, edit=None):
    """Writes src to out with every name in mapping swapped, failing if any name isn't there; edit(roots) runs
    first."""
    base, roots = load(src)
    if edit:
        edit(roots)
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
        own = OWN_CONTROLS.get(scene)
        if not own:
            swapped(td_bui, mapping, os.path.join(out_dir, scene))
            continue
        mapping.update(own['scene'])
        (tab_out, tab_swaps), (power_out, power_swaps) = own['tab_entry'], own['power_bar']
        mapping[TAB_ENTRY] = f'Art\\GUI\\{tab_out}'.encode()
        mapping[POWER_BAR] = f'Art\\GUI\\{power_out}'.encode()
        swapped(tab_bui, tab_swaps, os.path.join(out_dir, tab_out), lambda r: colour_progress(r, own['tab_progress']))
        swapped(power_bui, power_swaps, os.path.join(out_dir, power_out), lambda r: segment_power(r, own['segments']))

        def edit(roots):
            tint_credits(roots, own['credits'])
            place_header(roots, own['header'])
        swapped(td_bui, mapping, os.path.join(out_dir, scene), edit)


if __name__ == '__main__':
    if len(sys.argv) != 5:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
