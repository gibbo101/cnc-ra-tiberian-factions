#!/usr/bin/env python3
"""Rebuild a stock RA screen in Tiberian Dawn's green as a loose .BUI: each red or blue name (texture set,
texture, effect, text style, scene) becomes the name TD's copy of the screen uses.

usage: bui_green_build.py <out Data dir> [screen ...]
"""
import os
import re
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import meg_extract  # noqa: E402
import steam_library  # noqa: E402
from gui_texturesets_build import GREEN_SETS  # noqa: E402
from ui_green_textures import TEXTURES  # noqa: E402
from bui_tree import HEADER, parse_all, string_value, swap_strings, write_loose  # noqa: E402

# Swaps every screen shares, on top of the ones found by stripping RA's side marks.
COMMON = {
    'RA_Search_BTN_Red': 'MenuGreenTextButton', 'RA_Search_BTN_Blue': 'MenuGreenTextButton',
    'RA_Red_Refresh_Button': 'Green_Refresh_Button', 'RA_Blue_Refresh_Button': 'Green_Refresh_Button',
    'Scanline_Sheen_Red': 'Scanline_Sheen', 'Scanline_Sheen_Blue': 'Scanline_Sheen',
    'RA_UI_Scrollbar_Allied_Slider': 'UI_BonusItem_ScrollBar_Slider',
    'RA_UI_ScrollBar_Allied_Slider': 'UI_BonusItem_ScrollBar_Slider',
    'RA_UI_Scrollbar_Border_Allied_Left': 'UI_BonusItem_ScrollBar_Border_Left',
    'RA_UI_Scrollbar_Border_Allied_Mid': 'UI_BonusItem_ScrollBar_Border_Mid',
    'RA_UI_Scrollbar_Border_Allied_Right': 'UI_BonusItem_ScrollBar_Border_Right',
    'RA_UI_ScrollBar_Border_Allied_Left': 'UI_BonusItem_ScrollBar_Border_Left',
    'RA_UI_ScrollBar_Border_Allied_Mid': 'UI_BonusItem_ScrollBar_Border_Mid',
    'RA_UI_ScrollBar_Border_Allied_Right': 'UI_BonusItem_ScrollBar_Border_Right',
    'RA_ui_optionlistentry_soviet_selected_00': 'ui_optionlistentry_selected_00',
    'RA_ui_optionlistentry_allies_selected_00': 'ui_optionlistentry_selected_00',
    'UI_RA_ScoreProgress_Fill_Red_Left': 'UI_Jukebox_Music_Timer_Fill',
    'UI_RA_ScoreProgress_Fill_Red_Mid': 'UI_Jukebox_Music_Timer_Fill',
    'UI_RA_ScoreProgress_Fill_Red_Right': 'UI_Jukebox_Music_Timer_Fill'}

# RA's Load frames match TD's by layout, not by name.
LOAD = {'ra_ui_load_bg_allied': 'ui_loadgame_skirmish_bg',
        'ra_ui_load_bg_allied_scanlines': 'ui_loadgame_skirmish_scanlines',
        'ra_ui_load_bg_scanlines_red': 'ui_loadgame_skirmish_scanlines',
        'ra_ui_load_skirmish_bg': 'ui_loadgame_bg', 'ra_ui_load_skirmish_scanlines': 'ui_loadgame_bg_scanlines'}
REPLAY = {**LOAD, 'RA_Search_Box_Red': 'Frame_Tooltip_Sidebar', 'RA_Score_ProgressBar_Red': 'Jukebox_Timer_Fill',
          'RA_Multiplayer_MatchButton_Soviet': 'FlatGreenTextButton'}
ENTRY = {'RA_Observer_ListElement_RED': 'Mission_Select_ListElement',
         'ra_ui_observer_itemlist_red_normal': 'ui_missionselect_itemlist_off',
         'ra_ui_observer_itemlist_red_selected': 'ui_missionselect_itemlist_selected'}
JUKEBOX = {'ra_jukebox_bg': 'ui_jukebox_bg', 'ra_jukebox_bg_scanlinesred': 'ui_jukebox_scanlines',
           'ra_jukebox_bg_scanlinesblue': 'ui_jukebox_scanlines',
           'RA_UI_Jukebox_Sliderbar_Fill_Soviet': 'UI_Jukebox_Music_Timer_Fill',
           'RA_UI_Jukebox_Sliderbar_Fill_Allied': 'UI_Jukebox_Music_Timer_Fill'}
# Scene names that point at the green copies built here.
SCENES = {'RA_UI_MatchDetails_Soviet', 'RA_UI_MatchDetails_Allies', 'RA_UI_ModList_Entry_Soviet',
          'RA_UI_ModList_Entry_Allies'}
# The Options screen's texture list names the frame pieces of sets gui_texturesets_build.py turns green.
OPTIONS_FRAMES = {f'RA_UI_Options_Frame_{side}_{p}' for side in ('Soviet', 'Allies')
                  for p in ('TL', 'TM', 'TR', 'ML', 'MR', 'BL', 'BM', 'BR')}

# RA screen: (TD screen, its own swaps, names kept). Names ui_green_textures.py replaces are always kept.
SCREENS = {
    'RA_UI_GAMEOPTIONSCONSOLIDATED': ('UI_GAMEOPTIONSCONSOLIDATED', {}, SCENES | OPTIONS_FRAMES),
    'RA_UI_TACTICALPAUSEMENU': ('UI_TACTICALPAUSEMENU', {
        'ra_ui_pause_redbtn_off': 'ui_missionselect_retangle_button_off',
        'ra_ui_pause_bluebtn_off': 'ui_missionselect_retangle_button_off'}, set()),
    'RA_UI_SAVEGAMEPOPUP': ('UI_SAVEGAMEPOPUP', {'ui_ra_savepopupbg': 'ui_ra_savepopup_bg',
                                                 'ra_ui_editbox_soviet': 'ui_edittext_box',
                                                 'ra_ui_editbox_allied': 'ui_edittext_box'}, set()),
    'RA_UI_LOADGAME': ('UI_LOADGAME', LOAD, SCENES),
    'RA_UI_LOADMISSION_LISTENTRY': ('UI_LOADGAME', {}, set()),
    'RA_UI_MATCHDETAILS': ('UI_MATCHDETAILS', {}, set()),
    'RA_UI_MATCHDETAILS_SOVIET': ('UI_MATCHDETAILS', {}, set()),
    'RA_UI_MATCHDETAILS_ALLIES': ('UI_MATCHDETAILS', {}, set()),
    'RA_UI_MUSICJUKEBOX_SOVIET': ('UI_MUSICJUKEBOX', JUKEBOX, set()),
    'RA_UI_MUSICJUKEBOX_ALLIED': ('UI_MUSICJUKEBOX', JUKEBOX, set()),
    'RA_UI_REPLAY_LOAD': ('UI_REPLAY_LOAD', REPLAY, SCENES),
    'RA_UI_OBSERVER_LOAD': ('UI_OBSERVER_LOAD', REPLAY, SCENES),
    'RA_UI_LOCAL_REPLAY_LOAD': ('UI_LOCAL_REPLAY_LOAD', REPLAY, SCENES),
    'RA_UI_LISTBOX_REPLAY_ENTRY': ('UI_LISTBOX_REPLAY_ENTRY', ENTRY, set()),
    'RA_UI_LISTBOX_OBSERVER_ENTRY': ('UI_LISTBOX_OBSERVER_ENTRY', ENTRY, set()),
    'RA_UI_MODLIST_ENTRY_SOVIET': ('UI_MODLIST_ENTRY', {}, set()),
    'RA_UI_MODLIST_ENTRY_ALLIES': ('UI_MODLIST_ENTRY', {}, set()),
}
SIDE = re.compile(r'(?i)_(soviet|allies|allied|red|blue)(?=_|$)')
STYLE = re.compile(r'^(\d+ Point .*) (?:Red|Blue)$')


def tree(bui):
    """The widget tree of a .BUI file's bytes."""
    return parse_all(zlib.decompress(bui[HEADER:]))


def widget_names(roots):
    """Every widget's name: the launcher shows and hides widgets by name, so these never change."""
    found = set()

    def walk(node):
        body = node[1]
        if isinstance(body, list):
            for child in body:
                if child[0] == 5 and not isinstance(child[1], list):
                    found.add((string_value(child[1]) or b'').decode('latin1'))
                walk(child)
    for root in roots:
        walk(root)
    return found


def tinted_widgets(roots):
    """(name, widget header leaf, offset of its RGBA tint) for every widget with a tint."""
    out = []

    def walk(node):
        body = node[1]
        if not isinstance(body, list):
            return
        name = next(((string_value(c[1]) or b'').decode('latin1') for c in body
                     if c[0] == 5 and not isinstance(c[1], list)), None)
        widget = body[0][1] if body and not isinstance(body[0][1], list) else None
        if name and widget is not None:
            p = 0
            while p + 2 <= len(widget):
                tag, size = widget[p], widget[p + 1]
                if tag == 3 and size == 16:
                    out.append((name, widget, p + 2))
                p += 2 + size
        for child in body:
            walk(child)
    for root in roots:
        walk(root)
    return out


def side_coloured(rgba):
    """Whether a tint is a colour, red or blue, rather than a grey."""
    return max(rgba[:3]) - min(rgba[:3]) > 0.2


def retint(roots, td_roots):
    """Each widget whose tint carries a side colour takes the tint of TD's widget of the same name, side marks
    dropped."""
    td = {}
    for name, widget, at in tinted_widgets(td_roots):
        td.setdefault(name.lower(), bytes(widget[at:at + 16]))
    done = {}
    for name, widget, at in tinted_widgets(roots):
        key = next((k for k in (name.lower(), SIDE.sub('', name).lower()) if k in td), None)
        if key and side_coloured(struct.unpack('<4f', widget[at:at + 16])):
            widget[at:at + 16] = td[key]
            done[name] = done.get(name, 0) + 1
    return done


def names(roots):
    """Every name-like string in the tree: texture sets, textures, effects, text styles, scenes and widgets."""
    found = set()

    def walk(n):
        if isinstance(n, list):
            for c in n:
                walk(c)
        elif isinstance(n, (bytes, bytearray)):
            found.update(m.decode() for m in re.findall(rb'[A-Za-z0-9][A-Za-z0-9_ ]{3,}', bytes(n)))
    walk(roots)
    return found


def mapping(ra_names, td_names, explicit, keep):
    """Every RA-only name with a TD counterpart: explicit, a red or blue text style's green twin, or the name with
    its RA_ prefix and side marks dropped, matched case-insensitively against TD's names."""
    keep = keep | {n for n in ra_names if n.upper() in TEXTURES}
    td_lower = {n.lower(): n for n in td_names}
    out = {}
    for name in sorted(ra_names - td_names - keep):
        new = explicit.get(name)
        if new is None and STYLE.match(name):
            new = STYLE.sub(r'\1 Green', name)
        if new is None:
            bare = SIDE.sub('', re.sub(r'(?i)^ra_', '', name))
            new = td_lower.get(bare.lower())
        if new and new != name:
            out[name.encode()] = new.encode()
    return out


def main(out_dir, screens):
    """Write each screen loose under out_dir, and name what still carries a side colour."""
    meg = steam_library.path('common/CnCRemastered/Data/CONFIG.MEG')
    for screen in screens or SCREENS:
        td_screen, own, keep = SCREENS[screen]
        explicit = {**COMMON, **own}
        base = meg_extract.read_member(meg, f'DATA\\ART\\GUI\\RA\\{screen}.BUI')
        td = meg_extract.read_member(meg, f'DATA\\ART\\GUI\\{td_screen}.BUI')
        roots = tree(base)
        swaps = mapping(names(roots), names(tree(td)), explicit, keep | widget_names(roots))
        counts = {}
        for root in roots:
            swap_strings(root, swaps, counts)
        tints = retint(roots, tree(td))
        stale = sorted(k for k in explicit if k in names(tree(base)) and k.encode() not in counts and k not in keep)
        covered = {ra for ra, _ in GREEN_SETS}
        left = sorted(n for n in names(roots) - widget_names(roots) - keep - covered
                      if (SIDE.search(n) or STYLE.match(n)) and n.upper() not in TEXTURES)
        out = os.path.join(out_dir, 'ART', 'GUI', 'RA', screen + '.BUI')
        os.makedirs(os.path.dirname(out), exist_ok=True)
        write_loose(base, roots, out)
        print(f'wrote {screen}: {len(counts)} names swapped, {sum(tints.values())} tints from TD')
        if left:
            print('  still side-coloured:', ', '.join(left))
        if stale:
            print('  explicit swaps not made:', ', '.join(stale))


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1], sys.argv[2:])
