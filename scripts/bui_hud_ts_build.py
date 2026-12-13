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

SIDEBAR = (868, 2085)  # the sidebar group's size in texture px: its children's rects are shares of it


def share(x, y, w, h):
    """A rect in sidebar texture px as shares of the sidebar group."""
    return (x / SIDEBAR[0], y / SIDEBAR[1], w / SIDEBAR[0], h / SIDEBAR[1])


def own_controls(button, tex, tag, side):
    """The names a TS side with its own controls swaps in: its action-button letter, texture prefix, tab and power
    bar tag and texture set side name."""
    return {
        'scene': {b'UI_Sidebar_TopButton': f'{tex}_sidebar_topbutton'.encode(),
                  **{f'TF_SideBar_Button_{b}N'.encode(): f'TF_SideBar_Button_{b}{button}'.encode()
                     for b in ('Repair', 'Sell', 'Power', 'Map')},
                  **{f'tf_ui_sidebar_button_{b}n_off'.encode(): f'tf_ui_sidebar_button_{b}{button.lower()}_off'.encode()
                     for b in ('repair', 'sell', 'power', 'map')},
                  **{f'SideBar_Button_{b}'.encode(): f'TF_SideBar_Button_{b}{button}'.encode()
                     for b in ('Menu', 'Players', 'Ping')},
                  b'SideBar_TD_BuildList': f'TF_SideBar_{tag}_BuildList'.encode()},
        'tab_entry': (f'{tag}_SIDEBAR_TAB_ENTRY.BUI',
                      {b'SideBar_TabButton_Base': f'TF_SideBar_TabButton_{tag}'.encode(),
                       b'ui_sidebar_tabbutton_disabled': f'{tex}_tabbutton_disabled'.encode(),
                       b'ui_sidebar_tabbutton_pulse': f'{tex}_tabbutton_pulse'.encode()}),
        'power_bar': (f'{tag}_SIDEBAR_POWERBAR.BUI',
                      {b'ui_sidebar_powerbg': f'{tex}_sidebar_powerbg'.encode(),
                       b'Powerbar_Segment': f'TF_{tag}_Powerbar_Segment'.encode(),
                       b'UI_Sidebar_PowerSegment_Empty': f'TF_{side}_PowerSegment_Empty'.encode(),
                       b'UI_Sidebar_PowerSegment_Filled': f'TF_{side}_PowerSegment_Filled'.encode()}),
    }


TG_RADAR = 739 / 763  # TS GDI's radar against TD's: shorter, for its full-width action row
TG_BUTTON, TG_BUTTON_CX, TG_BUTTON_CY = 112, (224, 364, 504, 644), (739 + 868) / 2  # its square action buttons, px


def tg_radar(rect):
    """A radar widget's rect shrunk with TS GDI's shorter radar, about the radar's top middle."""
    x, y, w, h = rect
    return (0.5 + (x - 0.5) * TG_RADAR, y * TG_RADAR, w * TG_RADAR, h * TG_RADAR)


def tg_button(i):
    return share(TG_BUTTON_CX[i] - TG_BUTTON / 2, TG_BUTTON_CY - TG_BUTTON / 2, TG_BUTTON, TG_BUTTON)


def tab_plate(x0, scale, dy):
    """Rect functions for the tab entry's widgets: each moved by dy and squeezed to scale from x0, shares of its
    slot; the icon keeps its width."""
    def plate(r):
        return (x0 + r[0] * scale, r[1] + dy, r[2] * scale, r[3])

    def icon(r):
        return (x0 + (r[0] + r[2] / 2) * scale - r[2] / 2, r[1] + dy, r[2], r[3])
    return {b'SidebarTab_Disabled_Quad': plate, b'SidebarTab_Button': plate, b'SidebarTabQueueFinished_Quad': plate,
            b'SidebarTabQueueProgress': plate, b'SidebarTabButtonIcon_Quad': icon}


TG_PAIR = (TG_BUTTON_CX[0] - TG_BUTTON / 2, TG_BUTTON_CX[1] + TG_BUTTON / 2)  # the Repair and Sell group's x span

OWN_CONTROLS = {
    'TN_TACTICAL.BUI': {
        **own_controls('T', 'tf_tsnod', 'TN', 'TSNod'),
        'segments': 78,  # the mockup's pips: 8 units apart up the power column
        'credits': (0.88, 0.2, 0.16, 1.0),
        'tab_progress': {5: (205 / 255, 205 / 255, 215 / 255, 1.0), 0xa: (1.0, 250 / 255, 248 / 255, 1.0)},  # the icons' SILVER, LIT
        # The header buttons' rects, as shares of the header: the mockup's 30 x 26 plates on the bar above the red
        # line, left of the right end block.
        'header': {b'Ping_Button': (0.681, 0.018, 0.0818, 0.767), b'Player_Button': (0.761, 0.018, 0.0818, 0.767),
                   b'Menu_Button': (0.842, 0.018, 0.0818, 0.767)},
    },
    'TS_TACTICAL.BUI': {
        **own_controls('G', 'tf_tsgdi', 'TG', 'TSGDI'),
        'segments': 78,  # TS Nod's pip spacing down GDI's power track
        'credits': (240 / 255, 196 / 255, 72 / 255, 1.0),
        'tab_progress': {5: (228 / 255, 182 / 255, 72 / 255, 1.0), 0xa: (1.0, 226 / 255, 130 / 255, 1.0)},  # GOLD, LIT
        # With no accent line under the bar, the header buttons fill most of its height.
        'header': {b'Ping_Button': (0.6375, 0.043, 0.0955, 0.915), b'Player_Button': (0.733, 0.043, 0.0955, 0.915),
                   b'Menu_Button': (0.828, 0.043, 0.0955, 0.915)},
        # TS GDI's layout (docs/ts-sidebar.md): a shorter radar over a full-width row of square buttons, and the
        # power bar from the tab row down, as wide as the border, track and border beside the grid.
        'rects': {b'SideBarRadar_BG': share(0, 0, 868, 739), b'Sidebar_SellReapirBG': share(0, 737, 868, 131),
                  **{n: tg_radar for n in (b'SideBar_FactionLogo_GDI', b'SideBar_FactionLogo_NOD',
                                           b'SideBar_FactionLogo_DINO', b'RadarMap', b'RadarMapAnimate_Quad',
                                           b'RadarMapStatic_Quad', b'RadarMap_Border', b'RadarMap_Screen')},
                  b'BtnRepair_Disabled_Quad': tg_button(0), b'BtnSell_Disabled_Quad': tg_button(1),
                  b'TF_BtnPower_Disabled_Quad': tg_button(2), b'BtnMap_Disabled_Quad': tg_button(3),
                  b'TF_BtnPower_Icon_Button': tg_button(2), b'BtnMap_Icon_Button': tg_button(3),
                  b'RepairSellButton_Group': share(TG_PAIR[0], TG_BUTTON_CY - TG_BUTTON / 2, TG_PAIR[1] - TG_PAIR[0],
                                                   TG_BUTTON),
                  b'BtnRepair_Icon_Button': (0.0, 0.0, TG_BUTTON / (TG_PAIR[1] - TG_PAIR[0]), 1.0),
                  b'BtnSell_Icon_Button': (1 - TG_BUTTON / (TG_PAIR[1] - TG_PAIR[0]), 0.0,
                                           TG_BUTTON / (TG_PAIR[1] - TG_PAIR[0]), 1.0),
                  b'PowerBar': share(0, 868, 112, 1217)},
        # Each tab's plate inside its slot, as the launcher keeps the tab row where TD's scene has it: raised to sit
        # midway between the panel's top and the grid, and narrowed to leave the same gap at both ends of the panel.
        'tab_rects': tab_plate(0.008, 0.929, -0.102),
        # The pips filling the power track, the same margin all round as drawn (the game draws them a little right
        # of and wider than their rect): shares of the bar.
        'power_rects': {n: (18.5 / 112, -1.5 / 1217, 55 / 112, 1196.5 / 1217) for n in POWER_BARS},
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


def place_rects(roots, rects):
    """Sets each named widget's rect: a rect, or a function of its current one."""
    for name, rect in rects.items():
        (header,) = headers(roots, name)
        widget, at = micro_floats(header, 2)
        if callable(rect):
            rect = rect(struct.unpack_from('<4f', widget, at))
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
        def tab_edit(roots):
            colour_progress(roots, own['tab_progress'])
            place_rects(roots, own.get('tab_rects', {}))
        swapped(tab_bui, tab_swaps, os.path.join(out_dir, tab_out), tab_edit)
        def power_edit(roots):
            place_rects(roots, own.get('power_rects', {}))
            segment_power(roots, own['segments'])
        swapped(power_bui, power_swaps, os.path.join(out_dir, power_out), power_edit)

        def edit(roots):
            tint_credits(roots, own['credits'])
            place_rects(roots, own['header'])
            place_rects(roots, own.get('rects', {}))
        swapped(td_bui, mapping, os.path.join(out_dir, scene), edit)


if __name__ == '__main__':
    if len(sys.argv) != 5:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
