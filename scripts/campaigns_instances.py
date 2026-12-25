#!/usr/bin/env python3
"""Write the mod's loose INSTANCES.XML (docs/campaigns-page.md): the stock missions hidden from the CAMPAIGNS page,
Red Alert's own and its expansions' aside, the first Ant mission unlocked, then other scripts' marked blocks
(replacing any stock instance they name) and the mod's own missions after every stock base they inherit from.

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


def without_instances(data, names):
    """The stock text less the instances named, each with its own line."""
    for name in names:
        data = re.sub(rb'[ \t]*<Instance Name="' + re.escape(name) + rb'"[^>]*>.*?</Instance>[ \t]*\r?\n', b'',
                      data, count=1, flags=re.S)
    return data


def main(src, missions, out):
    data = open(src, 'rb').read()
    data, hidden = hide_stock_missions(data)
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
