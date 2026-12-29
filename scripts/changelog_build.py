#!/usr/bin/env python3
"""Write the CHANGELOG screen's text from CHANGELOG.md (docs/whats-new.md): wrapped, plain ASCII, newest release first.

usage: changelog_build.py <CHANGELOG.md> <out changelog.txt>
Each line starts with what it is: @ a release and its date, # a section, a space a line of text. License: GPL v3.
"""
import configparser
import re
import sys
import textwrap

WIDTH = 54                        # LINE_WIDTH in redalert/tf_whatsnew.cpp
SKIPPED_SECTIONS = ('INTERNAL',)  # not about anything a player sees
REPO_ONLY = re.compile(r'<!-- repo only -->.*?<!-- /repo only -->\s?', re.S)
ASCII = {'\u2014': '-', '\u2013': '-', '\u00d7': 'x', '\u2019': "'", '\u2018': "'", '\u201c': '"', '\u201d': '"',
         '\u2026': '...'}


def plain(text):
    """Markdown's bold, italics, code and links as the bare words, in ASCII."""
    text = re.sub(r'\[([^\]]+)\]\([^)]+\)', r'\1', text)
    text = re.sub(r'\*\*(.+?)\*\*', r'\1', text)
    text = re.sub(r'(?<![\w\\])\*(\S.*?)\*(?!\w)', r'\1', text).replace('`', '').replace('\\*', '*')
    text = ''.join(ASCII.get(c, c) for c in text)
    if not text.isascii():
        raise SystemExit(f'changelog_build: no ASCII for {[c for c in text if ord(c) > 127]} in: {text}')
    return text


def wrap(text, lead='', indent=''):
    """The text's lines at the screen's width, broken at spaces only, and never before a dash: a line starting with
    one reads as a note of its own."""
    held = re.sub(r' (?=- )', '\u00a0', plain(text))
    lines = textwrap.wrap(held, WIDTH, initial_indent=lead, subsequent_indent=indent, break_on_hyphens=False)
    return [line.replace('\u00a0', ' ') for line in lines]


def blocks(body):
    """The release's sections, notes and paragraphs, each with its continuation lines joined."""
    block = ''
    for line in body.splitlines() + ['']:
        if not line.strip() or block.startswith('### ') or re.match(r'\s*- |### ', line):
            if block:
                yield block
            block = line.rstrip()
        else:
            block = f'{block} {line.strip()}' if block else line.strip()
    if block:
        yield block


def release(body):
    """A release's file lines, without the skipped sections."""
    out, skipping = [], False
    for block in blocks(body):
        if re.match(r'\s*(#### |\* |\d+\. |[|>])', block):
            raise SystemExit(f'changelog_build: only ### headings and - notes are laid out, not: {block}')
        if block.startswith('### '):
            title = block[4:].upper()
            skipping = title in SKIPPED_SECTIONS
            if not skipping:
                out += ['#' + line for line in wrap(title)]
        elif not skipping:
            indent, dash, note = re.match(r'(\s*)(- )?(.*)', block).groups()
            lead = indent + (dash or '')
            out += [' ' + line for line in wrap(note, lead, ' ' * len(lead))]
    return out


def build(text):
    """CHANGELOG.md as the file's lines, newest release first."""
    out = []
    text = REPO_ONLY.sub('', text)
    if '<!--' in text:
        raise SystemExit('changelog_build: a comment must be a <!-- repo only --> ... <!-- /repo only --> pair')
    for part in re.split(r'^## ', text, flags=re.M)[1:]:
        head, _, body = part.partition('\n')
        found = re.match(r'\[(\d+\.\d+\.\d+)\](?:\D*(\d{4}-\d{2}-\d{2}))?', head)
        if not found:
            raise SystemExit(f'changelog_build: a release heading must be [X.Y.Z], not: {head}')
        out += [f'@{found[1]} {found[2] or ""}'.rstrip()] + release(body)
    if not out:
        raise SystemExit('changelog_build: no release in the changelog')
    return out


def from_news(text):
    """A pack's whatsnew.ini as this file's text, which the uploader puts on the pack's page."""
    news = configparser.ConfigParser(interpolation=None)
    news.read_string(text)
    out = []
    for version in re.split(r'[, ]+', news['News']['Releases'].strip()):
        out.append(f'@{version}')
        for note in news[version].values():
            out += [' ' + line for line in wrap(note, '- ', '  ')]
    return '\n'.join(out) + '\n'


def write(src, out):
    """Writes the changelog `src` to the mod folder's file `out`."""
    with open(src, encoding='utf-8') as file:
        lines = build(file.read())
    with open(out, 'w', encoding='ascii', newline='\n') as file:
        file.write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    write(sys.argv[1], sys.argv[2])
