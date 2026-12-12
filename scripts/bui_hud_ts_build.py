#!/usr/bin/env python3
"""Write the loose TS HUD scenes, one per Tiberian Sun side, from the loose TD scene (docs/ts-sidebar.md).

usage: bui_hud_ts_build.py <loose TACTICAL_UI.BUI> <out GUI dir>

Each TS side loads its own scene (factions_build.py). It is TD's scene, power button and all, so every widget the
launcher binds by name works unchanged; only its art differs: the quads drawing a stock piece in
ts_sidebar_art.PIECES draw the side's own texture instead. A loose file is not size-locked.
License: GPL v3.
"""
import os
import sys

from bui_tree import load, string_body, string_value, write_loose
from ts_sidebar_art import PIECES, SIDES

TEXTURE, NAME_LIST, NAME = 4, 1, 2  # a quad's texture node, its name list, the name's string leaf


def retexture(node, textures, counts):
    """Points every quad whose texture is a textures key at its TS texture, counting the swaps by stock name."""
    nid, body = node
    if not isinstance(body, list):
        return
    if nid == TEXTURE:
        for t in body:
            if t[0] == NAME_LIST and isinstance(t[1], list):
                for leaf in t[1]:
                    if leaf[0] == NAME and not isinstance(leaf[1], list):
                        name = string_value(leaf[1])
                        if name in textures:
                            leaf[1][:] = string_body(textures[name])
                            counts[name] = counts.get(name, 0) + 1
    for child in body:
        retexture(child, textures, counts)


def main(td_bui, out_dir):
    """Writes each TS side's scene into out_dir, failing if a piece's stock texture isn't in the TD scene."""
    for scene, (prefix, _) in SIDES.items():
        textures = {b'ui_sidebar_' + p.encode(): f'{prefix}_{p}'.encode() for p in PIECES}
        base, roots = load(td_bui)
        counts = {}
        for root in roots:
            retexture(root, textures, counts)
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
