#!/usr/bin/env python3
"""Write the loose skirmish lobby, Data/ART/GUI/UI_SKIRMISH_GAMELOBBY.BUI: the CONFIG.MEG lobby from
bui_lobby_build.py with its top tab bar (Skirmish, Quickmatch, Join, Host) hidden. With a mod loaded the launcher
greys out every tab but Skirmish, and TF's online play has its own page (docs/tf-online.md). License: GPL v3.

usage: bui_skirmish_tabs.py <edited UI_SKIRMISH_GAMELOBBY.BUI> <out loose BUI>
"""
import sys

from bui_encyclopedia_build import set_hidden
from bui_tree import load, write_loose

TAB_BAR = b'TopTabButtons_Group'


def main(src, out):
    base, roots = load(src)
    set_hidden(roots, TAB_BAR)
    write_loose(base, roots, out)
    print('wrote', out)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
