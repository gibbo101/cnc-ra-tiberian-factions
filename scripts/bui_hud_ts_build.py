#!/usr/bin/env python3
"""Write the loose TS HUD scenes, one per Tiberian Sun side, from the loose TD scene (docs/ts-sidebar.md).

usage: bui_hud_ts_build.py <loose TACTICAL_UI.BUI> <out GUI dir>

Each TS side loads its own scene (factions_build.py). It is TD's scene, power button and all, so every widget the
launcher binds by name works unchanged; only its art differs: the quads drawing a stock piece in PIECES draw the
side's own texture, which ts_sidebar_art.py paints. A loose file is not size-locked.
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


def main(td_bui, out_dir):
    """Writes each TS side's scene into out_dir, failing if a piece's stock texture isn't in the TD scene."""
    for scene, (prefix, _) in SIDES.items():
        textures = {b'ui_sidebar_' + p.encode(): f'{prefix}_{p}'.encode() for p in PIECES}
        base, roots = load(td_bui)
        counts = {}
        for root in roots:
            swap_strings(root, textures, counts)
        missing = [name for name in textures if name not in counts]
        assert not missing, ('textures not in the scene', missing)
        out = os.path.join(out_dir, scene)
        write_loose(base, roots, out)
        print('wrote', out, 'retextured', sum(counts.values()))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
