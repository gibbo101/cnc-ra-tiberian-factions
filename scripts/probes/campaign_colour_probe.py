#!/usr/bin/env python3
"""Make custom missions that show the campaign team colours beside the player's start.

usage: campaign_colour_probe.py <Red Dust RDA09.mpr> <out dir>
Writes TFCLR09 (a mod-campaign name: Soviets orange) and RDCLR09 (any mission), each RDA09 with sleeping BadGuy and
USSR units and buildings by waypoint 98, for TF_Campaign_Team_Colour. Deleted when the campaign colours ship.
"""
import re
import shutil
import sys
from pathlib import Path

ADDED = {
    'UNITS': ['BadGuy,3TNK,256,{c0},64,Sleep,None', 'BadGuy,2TNK,256,{c1},64,Sleep,None',
              'USSR,3TNK,256,{c2},64,Sleep,None', 'USSR,V2RL,256,{c3},64,Sleep,None'],
    'INFANTRY': ['BadGuy,E1,256,{c4},0,Sleep,64,None', 'BadGuy,E1,256,{c4},1,Sleep,64,None',
                 'USSR,E1,256,{c5},0,Sleep,64,None', 'USSR,E1,256,{c5},1,Sleep,64,None'],
    'STRUCTURES': ['BadGuy,POWR,256,{c6},0,None,0,0', 'USSR,POWR,256,{c7},0,None,0,0'],
}


def add_lines(text, section, lines):
    """`text` with `lines` appended to [section], numbered after its last entry."""
    m = re.search(r'^\[%s\]\r?\n(.*?)(?=^\[|\Z)' % section, text, re.M | re.S)
    body = m.group(1).rstrip('\r\n')
    last = max(int(k) for k in re.findall(r'^(\d+)=', body, re.M))
    extra = ''.join(f'\r\n{last + 1 + i}={line}' for i, line in enumerate(lines))
    return text[:m.start(1)] + body + extra + '\r\n\r\n' + text[m.end(1):]


def main(src, out_dir):
    src, out = Path(src), Path(out_dir)
    text = src.read_text(encoding='latin-1')
    home = int(re.search(r'^98=(\d+)', text, re.M).group(1))
    cells = {f'c{i}': home + d for i, d in enumerate((-256, -254, -252, -250, -248, -246, -512, -508))}
    for section, lines in ADDED.items():
        text = add_lines(text, section, [line.format(**cells) for line in lines])
    for name in ('TFCLR09', 'RDCLR09'):
        named = re.sub(r'^Name=.*$', f'Name=Colour probe {name}', text, count=1, flags=re.M)
        (out / f'{name}.mpr').write_text(named, encoding='latin-1', newline='')
        for ext in ('json', 'tga'):
            shutil.copyfile(src.with_suffix('.' + ext), out / f'{name}.{ext}')
    print('wrote TFCLR09 and RDCLR09 in', out, 'home', home, cells)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
