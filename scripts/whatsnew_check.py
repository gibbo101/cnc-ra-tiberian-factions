#!/usr/bin/env python3
"""Check the news files the WHAT'S NEW screen shows (docs/whats-new.md): the mod's and each asset pack's.

usage: whatsnew_check.py [--release]
--release also wants CHANGELOG.md's newest release to be the version being shipped, with its date. Prints each
problem and exits 1 when there is one. License: GPL v3.
"""
import configparser
import datetime
import itertools
import json
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
MOD = REPO / 'resources/remaster_mods/Vanilla_RA'
PACK_NEWS = REPO / 'scripts/pack_news'
MAX_NOTES = 12
MAX_NOTE = 230     # bytes of a note tf_whatsnew.cpp reads


def rank(version):
    return tuple(int(part) for part in (version.split('.') + ['0', '0'])[:3])


def problems(path, newest_allowed):
    """What is wrong with one news file; no release may be newer than `newest_allowed`."""
    text = path.read_text(encoding='utf-8')
    if not text.isascii():
        return [f'{path}: only plain ASCII, since Windows reads the file in the player\'s own code page']
    news = configparser.ConfigParser(interpolation=None, strict=True)
    news.optionxform = str
    news.read_string(text)
    head = news['News'] if 'News' in news else {}
    out = [f'{path}: [News] has no {key}' for key in ('Id', 'Workshop', 'Releases') if not head.get(key)]
    if out:
        return out
    releases = [r.strip() for r in head['Releases'].split(',')]
    if any(not re.fullmatch(r'\d+(\.\d+){1,2}', r) for r in releases):
        return [f'{path}: Releases must be versions such as 6.5.0, split by commas']
    if [rank(r) for r in releases] != sorted({rank(r) for r in releases}, reverse=True):
        out.append(f'{path}: Releases must run newest first, each once')
    if rank(releases[0]) > rank(newest_allowed):
        out.append(f'{path}: {releases[0]} is newer than the version being shipped, {newest_allowed}')
    for release in releases:
        notes = dict(news[release]) if release in news else {}
        if list(notes) != [f'Line{i}' for i in range(1, len(notes) + 1)] or not 0 < len(notes) <= MAX_NOTES:
            out.append(f'{path}: [{release}] needs Line1 up to Line{MAX_NOTES} at most, with no gaps')
        out += [f'{path}: [{release}] {key} is empty or too long' for key, note in notes.items()
                if not 0 < len(note.encode()) <= MAX_NOTE]
    return out


def changelog_problems(lines, shipped):
    """What stops the changelog's newest release from being the one shipped: its version, its date or no notes."""
    version, _, date = lines[0][1:].partition(' ')
    try:
        datetime.date.fromisoformat(date)
    except ValueError:
        date = ''
    out = []
    if version != shipped or not date:
        out.append(f'CHANGELOG.md: the newest release must be {shipped} with its date, not {lines[0][1:]}')
    if not any(line.startswith(' ') for line in itertools.takewhile(lambda line: line[0] != '@', lines[1:])):
        out.append(f'CHANGELOG.md: {version} has no notes')
    return out


def main():
    sys.path.insert(0, str(REPO / 'scripts'))
    import asset_packs
    import changelog_build
    manifest = json.loads((MOD / 'ccmod.json').read_text())
    high, low = manifest['version_high'], manifest['version_low']
    shipped = f'{high}.{low // 10}.{low % 10}'
    found = problems(MOD / 'whatsnew.ini', shipped)
    changelog = changelog_build.build((REPO / 'CHANGELOG.md').read_text(encoding='utf-8'))
    if '--release' in sys.argv:
        found += changelog_problems(changelog, shipped)
    for path in sorted(PACK_NEWS.glob('*.ini')):
        pack = asset_packs.WORKSHOP.get(path.stem)
        found += problems(path, '%d.%d' % pack['version']) if pack else [f'{path}: no Workshop pack of that name']
    print('\n'.join(found) if found else 'whatsnew_check: ok')
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
