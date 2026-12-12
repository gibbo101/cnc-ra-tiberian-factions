#!/usr/bin/env python3
"""Write the loose TS HUD scene, TS_TACTICAL.BUI, from the loose TD scene (docs/ts-sidebar.md).

usage: bui_hud_ts_build.py <loose TACTICAL_UI.BUI> <out GUI dir>

Both Tiberian Sun sides load this scene (factions_build.py). It is TD's scene, power button and all, so every widget
the launcher binds by name works unchanged; only its art differs. TEXTURES maps each stock texture a quad draws to
the TS texture ts_sidebar_art.py writes. A loose file is not size-locked.
License: GPL v3.
"""
import os
import sys

from bui_tree import load, string_body, string_value, write_loose

SCENE = 'TS_TACTICAL.BUI'
# Stock quad texture -> the TS scene's own texture (a loose DDS of that name, upper-cased, in ART/TEXTURES/SRGB).
TEXTURES = {
    b'ui_sidebar_radarbg': b'tf_ts_sidebar_radarbg',
}


def retexture(node, counts):
    """Points every quad whose texture is a TEXTURES key at its TS texture, counting the swaps by stock name."""
    nid, body = node
    if not isinstance(body, list):
        return
    if nid == 4:
        for t in body:
            if t[0] == 1 and isinstance(t[1], list):
                for leaf in t[1]:
                    if leaf[0] == 2 and not isinstance(leaf[1], list):
                        name = string_value(leaf[1])
                        if name in TEXTURES:
                            leaf[1][:] = string_body(TEXTURES[name])
                            counts[name] = counts.get(name, 0) + 1
    for child in body:
        retexture(child, counts)


def main(td_bui, out_dir):
    base, roots = load(td_bui)
    counts = {}
    for root in roots:
        retexture(root, counts)
    missing = [name for name in TEXTURES if name not in counts]
    assert not missing, ('textures not in the scene', missing)
    out = os.path.join(out_dir, SCENE)
    write_loose(base, roots, out)
    print('wrote', out, 'retextured', sum(counts.values()))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
