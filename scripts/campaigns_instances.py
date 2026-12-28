#!/usr/bin/env python3
"""Write the mod's loose INSTANCES.XML (docs/campaigns-page.md) from the stock one: only Red Alert's missions listed,
Allied and custom ones given England's house, then other scripts' marked blocks and the mod's own missions.

usage: campaigns_instances.py <stock INSTANCES.XML> <mod missions .xml> <out INSTANCES.XML>
"""
import os
import re
import sys
import xml.dom.minidom
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from td_official_maps import BEGIN as TD_MAPS_BEGIN, CARRIER  # noqa: E402

SHOWN = b'<ShowOnMissionSelect>true</ShowOnMissionSelect>'
HIDDEN = b'<ShowOnMissionSelect>false</ShowOnMissionSelect>'
RA_MISSION = re.compile(rb'<Instance Name="[^"]+" Variant="Mobius_(?:(?:Allied|USSR)_Campaign_Base'
                        rb'|(?:Allied|USSR)_Counterstrike_Map_Base|Aftermath_(?:Allied|USSR)_Map_Base|Ant_Map_Base)"')
FIRST_ANT_MISSION = b'<Instance Name="Mobius_Ant_Campaign_1_Map"'
# A mission takes its house's faction entry, and Greece's is the lobby's Nod (factions_build.py); England's is Allied.
ALLIED_BASE = re.compile(rb'<Instance Name="Mobius_(?:(?:Allied_Campaign|Ant_Map)_Base|Allied_Counterstrike_Map_Base'
                         rb'|Aftermath_Allied_Map_Base)"')
GREECE = b'<House>Greece</House>'
ENGLAND = b'<House>England</House>'
# A player's own mission names no house, which would give it GDI's entry.
CUSTOM_MISSION = re.compile(rb'(<Instance Name="Base_SimpleRTS_Custom_CNC_RA_Solo_Map_Instance_Template"[^>]*>\r?\n)')
LOCKED = b'<IsUnlockedAtStart>false</IsUnlockedAtStart>'
UNLOCKED = b'<IsUnlockedAtStart>true</IsUnlockedAtStart>'
BLOCKS = re.compile(rb'\t<!-- TF_\w+ BEGIN -->.*\t<!-- TF_\w+ END -->\r?\n', re.S)
FIRST_MULTIPLAYER = re.compile(rb'\t<Instance Name="Mobius_Red_Alert_Multiplayer_\w+_Map"')


def spliced_blocks(path):
    """The current file's marked blocks, from the first BEGIN to the last END; empty when there are none."""
    if not os.path.exists(path):
        return b''
    found = BLOCKS.search(open(path, 'rb').read())
    return found.group(0) if found else b''


def hide_stock_missions(data):
    """The stock text with every mission but Red Alert's own and its expansions' hidden, and the count hidden."""
    parts = re.split(rb'(?=<Instance Name=)', data)
    hidden = 0
    for index, part in enumerate(parts):
        if part.startswith(FIRST_ANT_MISSION):
            assert LOCKED in part, 'the first Ant mission has no lock to open'
            parts[index] = part.replace(LOCKED, UNLOCKED)
        if not RA_MISSION.match(part):
            hidden += part.count(SHOWN)
            parts[index] = part.replace(SHOWN, HIDDEN)
    return b''.join(parts), hidden


def allied_missions_as_england(data):
    """The stock text with the house every stock Allied mission inherits, Greece, as England."""
    parts = re.split(rb'(?=<Instance Name=)', data)
    bases = [i for i, part in enumerate(parts) if ALLIED_BASE.match(part)]
    assert len(bases) == 4, 'the stock Allied mission bases have changed'
    for i in bases:
        assert parts[i].count(GREECE) == 1, 'a stock Allied mission base has no house to change'
        parts[i] = parts[i].replace(GREECE, ENGLAND)
    return b''.join(parts)


def custom_missions_as_england(data):
    """The stock text with England as the house of the instance every custom Red Alert mission starts from."""
    data, count = CUSTOM_MISSION.subn(rb'\1    ' + ENGLAND + b'\r\n', data)
    assert count == 1, 'the stock custom mission template has changed'
    return data


def without_instances(data, names):
    """The stock text less the instances named, each with its own line."""
    for name in names:
        data = re.sub(rb'[ \t]*<Instance Name="' + re.escape(name) + rb'"[^>]*>.*?</Instance>[ \t]*\r?\n', b'',
                      data, count=1, flags=re.S)
    return data


def main(src, missions, out):
    data = open(src, 'rb').read()
    data, hidden = hide_stock_missions(data)
    data = custom_missions_as_england(allied_missions_as_england(data))
    blocks = spliced_blocks(out)
    if blocks:
        names = re.findall(rb'<Instance Name="([^"]+)"', blocks)
        if TD_MAPS_BEGIN.strip().encode() in blocks:
            names.append(CARRIER.encode())
        data = without_instances(data, names)
        at = FIRST_MULTIPLAYER.search(data).start()
        data = data[:at] + blocks + data[at:]
    mod = open(missions, 'rb').read()
    count = len(ET.fromstring(mod).findall('Instance'))
    body = mod[mod.index(b'>', mod.index(b'<Missions')) + 1:mod.rindex(b'</Missions>')].strip(b'\r\n')
    if body:
        close = data.rindex(b'</')
        data = data[:close] + body + b'\r\n' + data[close:]
    open(out, 'wb').write(data)
    xml.dom.minidom.parse(out)
    print('wrote', out, '(%d stock missions hidden, %d spliced blocks kept, %d mod missions)'
          % (hidden, blocks.count(b' BEGIN -->'), count))


if __name__ == '__main__':
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
