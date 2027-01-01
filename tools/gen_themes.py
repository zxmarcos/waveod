# Author: Matt Lalumiere
#!/usr/bin/env python3
"""The built-in themes' palettes for waveod Studio, read from the firmware's tables (src/ui/theme.c) into
studio/waveod_studio/themes_builtin.json.

    python tools/gen_themes.py [--src FIRMWARE_TREE] [--check]
"""
import argparse
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'studio', 'waveod_studio', 'themes_builtin.json')


def _read(src, *parts):
    with open(os.path.join(src, *parts), encoding='utf-8') as f:
        return re.sub(r'/\*.*?\*/', '', f.read(), flags=re.S)


def _enum(text, opening):
    body = text[text.index('{', text.index(opening)) + 1:]
    return [n.strip() for n in body[:body.index('}')].split(',') if n.strip()]


def _table(c, name):
    m = re.search(r'\b%s\[[^\]]*\](?:\[[^\]]*\])? = \{(.*?)\n\};' % name, c, re.S)
    if not m:
        sys.exit('theme.c: no table %s (a tree without the rainbow themes? see --src)' % name)
    return m.group(1)


def palettes(src):
    h = _read(src, 'src', 'ui', 'theme.h')
    c = _read(src, 'src', 'ui', 'theme.c')
    themes = _enum(h, 'enum theme_id')
    themes = [t for t in themes if t != 'THEME_COUNT']
    roles = [r for r in _enum(h, 'enum theme_role') if r != 'TR_COUNT']
    menus = _enum(_read(src, 'src', 'fw', 'library.h'), 'enum lib_menu')
    huen = int(re.search(r'#define HUES (\d+)', c).group(1))

    def rows(name):
        out = {}
        for m in re.finditer(r'\[(THEME_\w+)\]\s*=\s*\{(.*?)\}', _table(c, name), re.S):
            out[m.group(1)] = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{6}', m.group(2))]
        return out

    def family(name):
        have = {m: int(v, 16) for m, v in re.findall(r'\[(MENU_\w+)\] = (0x[0-9A-Fa-f]{6})', _table(c, name))}
        return [have[m] for m in menus]

    colours, inks, edges = rows('themes'), rows('inks'), rows('edges')

    def chooser(func, theme):
        body = re.search(r'%s\(int theme\)\s*\{(.*?)\n\}' % func, c, re.S).group(1)
        expr = body[body.index('return') + 6:body.index(';')]
        for cond, table in re.findall(r'(theme == \w+(?: \|\| theme == \w+)*)\s*\?\s*(\w+)', expr):
            if theme in re.findall(r'THEME_\w+', cond):
                return family(table)
        return family(expr.rsplit(':', 1)[1].strip())

    hexes = lambda values: ['#%06x' % v for v in values]
    out = []
    for t in themes:
        out.append(dict(id=t[len('THEME_'):].lower(), roles=hexes(colours[t]),
                        bright=hexes(chooser('bright_of', t)), dim=hexes(chooser('dim_of', t)),
                        ink=hexes(inks.get(t, [0] * huen)), edge=hexes(edges.get(t, [0] * huen))))
    return dict(roles=[r[3:].lower() for r in roles], menus=[m[5:].lower() for m in menus], themes=out)


def text(src):
    d = palettes(src)
    lines = ['{"roles": %s,' % json.dumps(d['roles']), ' "menus": %s,' % json.dumps(d['menus']), ' "themes": [']
    lines.append(',\n'.join('  ' + json.dumps(t) for t in d['themes']))
    return '\n'.join(lines) + '\n]}\n'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--src', default=ROOT, help='the firmware tree holding src/ui/theme.c')
    ap.add_argument('--check', action='store_true', help='fail when the file is not current')
    a = ap.parse_args()
    new = text(a.src)
    if a.check:
        with open(OUT, encoding='utf-8') as f:
            sys.exit(0 if f.read() == new else 'themes_builtin.json is stale: python tools/gen_themes.py')
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(new)
    print(OUT)


if __name__ == '__main__':
    main()
