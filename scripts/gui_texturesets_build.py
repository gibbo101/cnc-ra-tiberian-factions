#!/usr/bin/env python3
"""Build the mod's GUITEXTURESETS.XML from the base copy, same-size.

Adds the texture set the main-menu buttons draw with. The stock menu buttons use
TacticalSidebarSellRepairButton, which the in-game sidebar's sell/repair buttons share, so the
menu gets its own set instead: steel button art (menu_art.py paints it into TD main-menu
button regions that only TD's own main menu draws), with the stock transparent edges. It also
adds the CAMPAIGNS page's own row sets, drawn from campaigns_row_art.py's loose textures, the HUD row's sets
for the power button and TD's narrowed plates (bui_hud_power_build.py), drawn from power_button_art.py's, and TS Nod's
own sidebar sets (bui_hud_ts_build.py).

The set's name is exactly as long as the stock one so RA_MAIN_MENU.BUI can name it in place.
Every CONFIG.MEG member must keep its exact byte size (docs/config-meg-mod-delivery.md), so
whole comment blocks are dropped from the end of the file to make room, then line indentation if
that is not enough, and the remainder is padded with whitespace before the closing tag.

usage: gui_texturesets_build.py <base GUITEXTURESETS.XML> <out>
"""
import re
import sys
import xml.etree.ElementTree as ET

STOCK_SET = 'TacticalSidebarSellRepairButton'
MENU_SET = 'TF_MainMenuSteelButton_Textures'
EDGE = 'UI_Sidebar_SellRepairButton_On_Edge.tga'
NORMAL, HOVER, PRESSED = 'UI_Button_Main_06_Mid.tga', 'UI_Button_Main_07_Mid.tga', 'UI_Button_Main_Pressed_06_Mid.tga'

QUADS = (('Background', NORMAL), ('Mouse_Over', HOVER), ('Mouse_Down', PRESSED), ('Toggled_On', NORMAL))

# CAMPAIGNS page row sets: (set name, texture base); campaigns_rows.py names the sets.
ROW_SETS = [('TF_Mission_Select_ListElement_TSGDI', 'TF_UI_MissionSelect_ItemList_TSGDI')]

# HUD row sets: (set name, texture base, the state its Toggled_On quad shows); bui_hud_power_build.py names the sets.
HUD_SETS = [('TF_SideBar_Button_RepairN', 'TF_UI_Sidebar_Button_RepairN', 'Pressed'),
            ('TF_SideBar_Button_SellN', 'TF_UI_Sidebar_Button_SellN', 'Pressed'),
            ('TF_SideBar_Button_PowerN', 'TF_UI_Sidebar_Button_PowerN', 'Pressed'),
            ('TF_SideBar_Button_MapN', 'TF_UI_Sidebar_Button_MapN', 'On'),
            ('TF_SideBar_RA_Button_Power', 'TF_UI_RA_Sidebar_Button_Power', 'Pressed'),
            ('TF_SideBar_Button_RepairT', 'TF_UI_Sidebar_Button_RepairT', 'Pressed'),
            ('TF_SideBar_Button_SellT', 'TF_UI_Sidebar_Button_SellT', 'Pressed'),
            ('TF_SideBar_Button_PowerT', 'TF_UI_Sidebar_Button_PowerT', 'Pressed'),
            ('TF_SideBar_Button_MapT', 'TF_UI_Sidebar_Button_MapT', 'On')]

# TS Nod's own sidebar sets (bui_hud_ts_build.py names them): copies of the stock sets, by name, with textures swapped.
TN_SETS = {
    'SideBar_Button_Menu': ('TF_SideBar_Button_MenuT', 'UI_Sidebar_MenuButton', 'TF_TSNod_Sidebar_MenuButton'),
    'SideBar_Button_Players': ('TF_SideBar_Button_PlayersT', 'UI_Sidebar_PlayerButton', 'TF_TSNod_Sidebar_PlayerButton'),
    'SideBar_Button_Ping': ('TF_SideBar_Button_PingT', 'UI_Sidebar_PingButton', 'TF_TSNod_Sidebar_PingButton'),
    'SideBar_TabButton_Base': ('TF_SideBar_TabButton_TN', 'UI_Sidebar_TabButton', 'TF_TSNod_TabButton'),
    'SideBar_TD_BuildList': ('TF_SideBar_TN_BuildList', 'UI_MissionSelect_ScrollBar_01_Fill', 'TF_TSNod_ScrollBar_Fill'),
    'Powerbar_Segment': ('TF_TN_Powerbar_Segment', 'UI_Sidebar_PowerSegment', 'TF_TSNod_PowerSegment'),
}
# Edits to a TS Nod set's copy (old, new), made after its indentation goes: the tabs hover and press as the buttons do.
TN_EDITS = {'SideBar_TabButton_Base': [
    (b'<Texture Quad="Mouse_Down"> TF_TSNod_TabButton_Disabled.tga',
     b'<Texture Quad="Mouse_Over"> TF_TSNod_TabButton_Hover.tga </Texture>\r\n'
     b'<Texture Quad="Mouse_Down"> TF_TSNod_TabButton_Press.tga')]}


def menu_set():
    lines = [f'  <TextureSet GUIType="Text_Button" Name="{MENU_SET}">']
    for state, middle in QUADS:
        for side, tex in (('Left', EDGE), ('Middle', middle), ('Right', EDGE)):
            lines.append(f'    <Texture Quad="{state}_{side}"> {tex} </Texture>')
    lines += ['    <Float Value="Mouse_Over_Modifier"> 0.0 </Float>',
              '    <Float Value="Mouse_Down_Modifier"> 0.0 </Float>',
              '    <Float Value="Disabled_Button_Alpha"> 0.1 </Float>',
              '  </TextureSet>', '', '']
    return '\r\n'.join(lines).encode('ascii')


def icon_set(name, background, toggled, over, down):
    """An Icon_Button texture set: its four quads' textures, no clock, no fades."""
    return [f'  <TextureSet GUIType="Icon_Button" Name="{name}">',
            f'    <Texture Quad="Background"> {background} </Texture>',
            '    <Texture Quad="Clock"> Empty.tga </Texture>',
            f'    <Texture Quad="Toggled_On"> {toggled} </Texture>',
            f'    <Texture Quad="Mouse_Over"> {over} </Texture>',
            f'    <Texture Quad="Mouse_Down"> {down} </Texture>',
            '    <Float Value="Disabled_Button_Alpha"> 0.0 </Float>',
            '    <Float Value="Mouse_Over_Modifier"> 0.0 </Float>',
            '    <Float Value="Mouse_Down_Modifier"> 0.0 </Float>',
            '  </TextureSet>', '', '']


def row_sets():
    lines = []
    for name, texture in ROW_SETS:
        lines += icon_set(name, f'{texture}_Off.tga', f'{texture}_Selected.tga', 'UI_MissionSelect_ItemList_Hover.tga',
                          'Empty.tga')
    return '\r\n'.join(lines).encode('ascii')


def hud_sets():
    lines = []
    for name, texture, toggled in HUD_SETS:
        lines += icon_set(name, f'{texture}_On.tga', f'{texture}_{toggled}.tga', f'{texture}_Hover.tga',
                          f'{texture}_Press.tga')
    return '\r\n'.join(lines).encode('ascii')


def tn_sets(base):
    """TS Nod's sets, copied from base without indentation: the file is size-locked."""
    out = []
    for stock, (name, texture, ours) in TN_SETS.items():
        blocks = re.findall(rb'<TextureSet[^>]*Name="' + stock.encode() + rb'">.*?</TextureSet>', base, re.S)
        assert blocks, ('no stock set', stock)
        for block in blocks:
            block = block.replace(f'Name="{stock}"'.encode(), f'Name="{name}"'.encode())
            block = block.replace(texture.encode(), ours.encode())
            block = re.sub(rb'\n[ \t]+', b'\n', block)
            for old, new in TN_EDITS.get(stock, []):
                assert block.count(old) == 1, (stock, old)
                block = block.replace(old, new)
            out.append(block)
    return b'\r\n'.join(out) + b'\r\n'


def main(base_path, out_path):
    assert len(MENU_SET) == len(STOCK_SET)
    base = open(base_path, 'rb').read()
    head = b'<TextureSets>\r\n'
    at = base.index(head) + len(head)
    text = base[:at] + menu_set() + row_sets() + hud_sets() + tn_sets(base) + base[at:]
    comments = list(re.finditer(rb'[ \t]*<!--.*?-->(\r\n)?', text, re.S))
    while len(text) > len(base) and comments:
        c = comments.pop()
        text = text[:c.start()] + text[c.end():]
    if len(text) > len(base):
        text = re.sub(rb'\n[ \t]+', b'\n', text)
    assert len(text) <= len(base), ('GUITEXTURESETS.XML is still too long by', len(text) - len(base))
    close = text.rindex(b'</TextureSets>')
    text = text[:close] + b' ' * (len(base) - len(text)) + text[close:]
    assert len(text) == len(base)
    root = ET.fromstring(text)
    ours = [MENU_SET] + [n for n, _ in ROW_SETS] + [n for n, _, _ in HUD_SETS] + [n for n, _, _ in TN_SETS.values()]
    for name in ours:
        assert root.find(f"TextureSet[@Name='{name}']") is not None
    open(out_path, 'wb').write(text)
    print(f'wrote {out_path}: {len(text)} bytes (base {len(base)})')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
