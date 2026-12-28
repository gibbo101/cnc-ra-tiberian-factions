#!/usr/bin/env python3
"""Build the mod's FACTIONS.XML (lobby faction picker) from the base copy, same-size.

The RA launcher populates the picker from the ObjectTypeClass entries in FACTIONS.XML (in the
shipped CONFIG.MEG). These edits, all byte-length-neutral because CONFIG.MEG members must not
change size (offsets resolve against the base archive):

  * ICONS: Spain (Faction3, GDI) and Turkey (Faction10, an Allied duplicate) point at their
    own 150x80 plates (_03 / _10), as stock does, where factions_work/FACTIONS.base.XML gives them
    the 66x56 _00 / _01 icons, so all picker rows share one size. scripts/picker_emblems_paint.py paints the plates.
  * TD_HUD: every entry names both tactical scenes, TD's Tactical_UI.bui in TopLevelGUIList and
    RA's RA_Tactical_UI.bui in TopLevelGUIListAlt; the launcher picks one list per game. In the
    GDI (Faction3), Nod (Faction4), TS GDI (Faction8) and TS Nod (Faction9) entries, and the GDI and Nod
    missions' (Faction1 and Faction2), the two scene names are swapped, so those factions
    load TD's HUD scene (wide sell/repair/map bar, TD power meter, no side label) while the RA
    sides keep RA's. Same bytes, just exchanged.
  * TS_HUD: the TS GDI and TS Nod entries then name their own scenes (TS_ and TN_Tactical.bui, as long as
    TD's name) in TopLevelGUIListAlt instead of TD's, so the TS sides get their own HUD art (bui_hud_ts_build.py).
  * STYLE: each country's alternate scene is then spelt with its faction's own case of "Art/GUI/", which the DLL
    finds to point it at the player's sidebar style (redalert/tf_sidebar_theme.cpp); RA's countries name RA's scene
    by its copy as long as TD's name, RA_Tactical.bui (bui_hud_power_build.py), padded after the tag.
  * FRONT_END: the RA front end takes its screens from the Soviet entry's (Faction5) GUIFileNames.
    Its skirmish lobby, LAN lobby, LAN match list and Workshop map browser are pointed at Tiberian
    Dawn's own screens, green where RA's are red; each value is shorter, and its line is padded
    with spaces after the closing tag.
  * DIALOG: every faction opens the Soviet entry's dialog box, which bui_dialogbox_build.py turns green, in place of
    the blue Allied one.
  * HIDE (optional, off by default): entries named on the command line are wrapped in XML
    comments; the launcher keeps a blank, still-selectable row for each, which is why it is off.

usage: factions_build.py <base FACTIONS.XML> <out FACTIONS.XML> [--hide Faction6 ...]
"""
import os
import re
import sys

ICONS = {'Faction3': '03', 'Faction10': '10'}
# A mission takes its instance's House: GDI is Faction1 and Nod Faction2.
TD_HUD = ['Faction1', 'Faction2', 'Faction3', 'Faction4']
# Faction8 = Germany = TS GDI, and only when the fifth faction is switched on; with
# TF_TS_GDI_FACTION=0 the row is an Allied duplicate and keeps RA's HUD scene.
if os.environ.get('TF_TS_GDI_FACTION', '1') != '0':
    TD_HUD.append('Faction8')
# Faction9 = France = TS Nod, likewise with TF_TS_NOD_FACTION.
if os.environ.get('TF_TS_NOD_FACTION', '1') != '0':
    TD_HUD.append('Faction9')
# Each TS side's own HUD scene (bui_hud_ts_build.py), named as long as TD's.
TS_HUD = {name: scene for name, scene in (('Faction8', b'Art/GUI/TS_Tactical.bui'),
                                          ('Faction9', b'Art/GUI/TN_Tactical.bui')) if name in TD_HUD}
FRONT_END = {'Faction5': [(b'<Value>RA/RA_UI_%s</Value>' % s, b'<Value>UI_%s</Value>' % s)
                          for s in (b'Skirmish_GameLobby', b'LAN_GameLobby', b'LAN_MultiplayerMenu',
                                    b'WorkshopMap_Browse')]}
DIALOG = (b'<Value>RA/RA_DialogBox_Allied</Value>', b'<Value>RA/RA_DialogBox_Soviet</Value>')
assert len(DIALOG[0]) == len(DIALOG[1])
SCENE_TD = b'Art/GUI/Tactical_UI.bui'
SCENE_RA = b'Art/GUI/RA_Tactical_UI.bui'
assert all(len(scene) == len(SCENE_TD) for scene in TS_HUD.values())
# Each faction's spelling of the scene's folder, as tf_sidebar_theme.cpp's FACTIONS table has it.
SPELLINGS = {'ALLIES': b'ART/GUI/', 'SOVIETS': b'aRT/GUI/', 'GDI': b'Art/gui/', 'NOD': b'ART/gui/',
             'TSGDI': b'art/GUI/', 'TSNOD': b'art/gui/'}
STYLE = {'Faction1': 'GDI', 'Faction2': 'NOD', 'Faction3': 'GDI', 'Faction4': 'NOD',
         'Faction5': 'SOVIETS', 'Faction6': 'ALLIES', 'Faction7': 'SOVIETS',
         'Faction8': 'TSGDI' if 'Faction8' in TD_HUD else 'ALLIES',
         'Faction9': 'TSNOD' if 'Faction9' in TD_HUD else 'ALLIES', 'Faction10': 'ALLIES'}
SCENE_RA_SHORT = b'Art/GUI/RA_Tactical.bui'
assert len(SCENE_RA_SHORT) == len(SCENE_TD)


def blocks_of(data):
    out = {}
    for m in re.finditer(rb'\t<ObjectTypeClass Name="(Faction\d+)".*?</ObjectTypeClass>\r?\n', data, re.S):
        out[m.group(1).decode()] = (m.start(), m.end(), m.group(0))
    return out


def main(base, out, hide):
    data = open(base, 'rb').read()
    size = len(data)
    blocks = blocks_of(data)
    order = sorted(blocks, key=lambda n: blocks[n][0])
    missing = [n for n in list(ICONS) + TD_HUD + list(FRONT_END) if n not in blocks]
    if missing:
        sys.exit('entries not found: %s' % missing)
    # Rebuild entry by entry; the text between entries (comments, whitespace) stays as it is.
    orig = sorted(blocks.values(), key=lambda b: b[0])
    first, last = orig[0][0], orig[-1][1]
    head, tail = data[:first], data[last:]
    gaps = [data[orig[i][1]:orig[i + 1][0]] for i in range(len(orig) - 1)] + [b'']
    parts = []
    for slot, name in enumerate(order):
        block = blocks[name][2]
        if name in ICONS:
            old = re.search(rb'<SmallIconName>UI_Multiplayer_PlayerSlot_Faction_(\d\d)\.tga</SmallIconName>', block)
            new = b'<SmallIconName>UI_Multiplayer_PlayerSlot_Faction_' + ICONS[name].encode() + b'.tga</SmallIconName>'
            assert old and len(new) == len(old.group(0))
            block = block[:old.start()] + new + block[old.end():]
        if name in TD_HUD:
            assert block.count(SCENE_TD) == 1 and block.count(SCENE_RA) == 1, name
            swapped = block.replace(SCENE_TD, b'\0SWAP\0').replace(SCENE_RA, SCENE_TD).replace(b'\0SWAP\0', SCENE_RA)
            assert len(swapped) == len(block), name
            block = swapped
        if name in TS_HUD:
            alt = re.search(rb'<TopLevelGUIListAlt[^>]*>.*?</TopLevelGUIListAlt>', block, re.S)
            assert alt and alt.group(0).count(SCENE_TD) == 1, name
            block = block[:alt.start()] + alt.group(0).replace(SCENE_TD, TS_HUD[name]) + block[alt.end():]
        if name in STYLE:
            alt = re.search(rb'<TopLevelGUIListAlt[^>]*>.*?</TopLevelGUIListAlt>', block, re.S)
            scene = re.search(rb'<SceneName>([^<]*)</SceneName>', alt.group(0))
            old = scene.group(1)
            assert old in (SCENE_TD, SCENE_RA) or old in TS_HUD.values(), (name, old)
            new = SPELLINGS[STYLE[name]] + (SCENE_RA_SHORT if old == SCENE_RA else old)[len(b'Art/GUI/'):]
            at = alt.start() + scene.start()
            tag = b'<SceneName>' + new + b'</SceneName>' + b' ' * (len(old) - len(new))
            block = block[:at] + tag + block[at + len(scene.group(0)):]
        for old, new in FRONT_END.get(name, []):
            assert block.count(old) == 1, (name, old)
            block = block.replace(old, new + b' ' * (len(old) - len(new)))
        block = block.replace(*DIALOG)
        if name in hide:
            inner = block.replace(b'<!--', b'<!  ').replace(b'-->', b'  >').replace(b'--', b'- ')
            wrapped = b'<!--' + inner + b'-->'
            extra = len(wrapped) - len(block)
            block2 = wrapped.replace(b'\t\t\t\t', b'\t\t\t', extra)
            assert len(block2) == len(block), name
            block = block2
        parts.append(block + gaps[slot])
    data = head + b''.join(parts) + tail
    assert len(data) == size, (len(data), size)
    assert DIALOG[0] in head + b''.join(blocks[n][2] for n in order) and DIALOG[0] not in data, 'dialog box swap'
    open(out, 'wb').write(data)
    print('%s: %d bytes, hidden %s' % (out, len(data), hide or 'none'))


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)
    args = sys.argv[3:]
    hide = args[args.index('--hide') + 1:] if '--hide' in args else []
    main(sys.argv[1], sys.argv[2], hide)
