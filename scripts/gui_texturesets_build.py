#!/usr/bin/env python3
"""Build the mod's GUITEXTURESETS.XML from the base copy, same-size.

Adds the texture set the main-menu buttons draw with. The stock menu buttons use
TacticalSidebarSellRepairButton, which the in-game sidebar's sell/repair buttons share, so the
menu gets its own set instead: steel button art (menu_art.py paints it into TD main-menu
button regions that only TD's own main menu draws), with the stock transparent edges. It also
adds the CAMPAIGNS page's own row sets, drawn from campaigns_row_art.py's loose textures, the HUD row's sets
for the power button and TD's narrowed plates (bui_hud_power_build.py), drawn from power_button_art.py's, and the TS
sides' own sidebar sets (bui_hud_ts_build.py).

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
            ('TF_SideBar_Button_MapT', 'TF_UI_Sidebar_Button_MapT', 'On'),
            ('TF_SideBar_Button_RepairG', 'TF_UI_Sidebar_Button_RepairG', 'Pressed'),
            ('TF_SideBar_Button_SellG', 'TF_UI_Sidebar_Button_SellG', 'Pressed'),
            ('TF_SideBar_Button_PowerG', 'TF_UI_Sidebar_Button_PowerG', 'Pressed'),
            ('TF_SideBar_Button_MapG', 'TF_UI_Sidebar_Button_MapG', 'On')]


def ts_sets(button, tag, side):
    """A TS side's own sidebar sets (bui_hud_ts_build.py names them): copies of the stock sets, by name, with
    textures swapped, as {stock: (name, stock texture, ours)}."""
    return {
        'SideBar_Button_Menu': (f'TF_SideBar_Button_Menu{button}', 'UI_Sidebar_MenuButton',
                                f'TF_{side}_Sidebar_MenuButton'),
        'SideBar_Button_Players': (f'TF_SideBar_Button_Players{button}', 'UI_Sidebar_PlayerButton',
                                   f'TF_{side}_Sidebar_PlayerButton'),
        'SideBar_Button_Ping': (f'TF_SideBar_Button_Ping{button}', 'UI_Sidebar_PingButton',
                                f'TF_{side}_Sidebar_PingButton'),
        'SideBar_TabButton_Base': (f'TF_SideBar_TabButton_{tag}', 'UI_Sidebar_TabButton', f'TF_{side}_TabButton'),
        'SideBar_TD_BuildList': (f'TF_SideBar_{tag}_BuildList', 'UI_MissionSelect_ScrollBar_01_Fill',
                                 f'TF_{side}_ScrollBar_Fill'),
        'Powerbar_Segment': (f'TF_{tag}_Powerbar_Segment', 'UI_Sidebar_PowerSegment', f'TF_{side}_PowerSegment'),
    }


def ts_edits(side):
    """Edits to a TS side's set copies (old, new), made after their indentation goes: the tabs hover and press as the
    buttons do."""
    return {'SideBar_TabButton_Base': [
        (f'<Texture Quad="Mouse_Down"> TF_{side}_TabButton_Disabled.tga'.encode(),
         f'<Texture Quad="Mouse_Over"> TF_{side}_TabButton_Hover.tga </Texture>\r\n'
         f'<Texture Quad="Mouse_Down"> TF_{side}_TabButton_Press.tga'.encode())]}


TS_SIDES = [(ts_sets('T', 'TN', 'TSNod'), ts_edits('TSNod')), (ts_sets('G', 'TG', 'TSGDI'), ts_edits('TSGDI'))]

# RA's red and blue sets drawn with their Tiberian Dawn counterpart's textures: (RA set, TD set).
GREEN_SETS = [(f'RA_{part}_{side}', td) for side in ('Soviet', 'Allies')
              for part, td in (('OptionListBox', 'Option_Menu_List_Box'), ('OptionCheck', 'Option_Menu_Check'),
                               ('Option_Radio', 'Option_Menu_RadioButton'), ('JukeboxList', 'Option_Menu_List_Box'),
                               ('Jukebox_Timer_Fill', 'Jukebox_Timer_Fill'), ('UI_ChatFrame', 'UI_ChatFrame'))]
GREEN_SETS += [(f'RA_{part}_{side}', td) for side in ('Soviet', 'Allied')
               for part, td in (('Option_Menu_Slider', 'Option_Menu_Slider'),
                                ('Option_Menu_Slider_Fill', 'Option_Menu_Slider_Fill'),
                                ('Mission_Select_ListElement', 'Mission_Select_ListElement'))]
GREEN_SETS += [(f'RA_PauseMenu_{side}_TextButton', 'Option_Menu_TextButton') for side in ('Soviet', 'Allied')]
GREEN_SETS += [(f'RA_UI_Options_{t}_{side}', f'UI_Options_{t}') for side in ('Soviet', 'Allies')
               for t in ('PreviousTrack', 'NextTrack')]
GREEN_SETS += [('RA_Soviet_List', 'BonusItem_List'), ('RA_Soviet_BonusItem_List', 'BonusItem_List'),
               ('RA_Allied_BonusItem_List', 'BonusItem_List'),
               ('RA_Replay_Timer_Fill_Soviet', 'Replay_Timer_Fill'), ('RA_UI_ModsFrame_Soviet', 'UI_ModsFrame'),
               ('RA_RoundedDropdown_Allies_List_Box', 'RoundedDropdown_List_Box'),
               ('RA_RoundedDropdown_List_Box', 'RoundedDropdown_List_Box'),
               ('RA_Red_Refresh_Button', 'Green_Refresh_Button'), ('RA_Blue_Refresh_Button', 'Green_Refresh_Button')]


def green_sets(text, base):
    """Each RA set in GREEN_SETS, block by block, given its TD counterpart's body of the same GUIType."""
    def block(name, typ, src):
        return re.search(rb'<TextureSet GUIType="' + typ + rb'" Name="' + re.escape(name.encode()) +
                         rb'">(.*?)</TextureSet>', src, re.S)
    for ra, td in GREEN_SETS:
        types = re.findall(rb'<TextureSet GUIType="([^"]+)" Name="' + re.escape(ra.encode()) + rb'">', text)
        assert types, ('no RA set', ra)
        for typ in types:
            src = block(td, typ, base)
            assert src, ('no TD set', td, typ)
            m = block(ra, typ, text)
            text = text[:m.start(1)] + src.group(1) + text[m.end(1):]
    return text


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
    """The TS sides' sets, copied from base without indentation: the file is size-locked."""
    out = []
    for sets, edits in TS_SIDES:
        out += side_sets(base, sets, edits)
    return b'\r\n'.join(out) + b'\r\n'


def side_sets(base, sets, edits):
    out = []
    for stock, (name, texture, ours) in sets.items():
        blocks = re.findall(rb'<TextureSet[^>]*Name="' + stock.encode() + rb'">.*?</TextureSet>', base, re.S)
        assert blocks, ('no stock set', stock)
        for block in blocks:
            block = block.replace(f'Name="{stock}"'.encode(), f'Name="{name}"'.encode())
            block = block.replace(texture.encode(), ours.encode())
            block = re.sub(rb'\n[ \t]+', b'\n', block)
            for old, new in edits.get(stock, []):
                assert block.count(old) == 1, (stock, old)
                block = block.replace(old, new)
            out.append(block)
    return out


def main(base_path, out_path):
    assert len(MENU_SET) == len(STOCK_SET)
    base = open(base_path, 'rb').read()
    head = b'<TextureSets>\r\n'
    at = base.index(head) + len(head)
    text = base[:at] + menu_set() + row_sets() + hud_sets() + tn_sets(base) + base[at:]
    text = green_sets(text, base)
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
    ours = [MENU_SET] + [n for n, _ in ROW_SETS] + [n for n, _, _ in HUD_SETS]
    ours += [n for sets, _ in TS_SIDES for n, _, _ in sets.values()]
    for name in ours:
        assert root.find(f"TextureSet[@Name='{name}']") is not None
    open(out_path, 'wb').write(text)
    print(f'wrote {out_path}: {len(text)} bytes (base {len(base)})')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
