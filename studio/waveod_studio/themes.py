# Author: Matt Lalumiere
"""A custom theme's record as the pedal keeps it (src/fw/wv_theme.h, protocol 32): the built-in theme it starts
from, a name and one RGB colour per place of the palette. The pedal only stores and shows these; waveod Studio is
where they are made."""
import json
import os
import re
import struct

from waveod_studio.i18n import tr

PLACES = 8                          # themes the pedal holds
FIRST = 128                         # the pedal's theme setting holds FIRST + place
NAME_MAX = 17
BASES = 7                           # the built-in themes (enum theme_id)
ROLES, MENUS, HUES = 26, 16, 6
# the colours in the record's order: (group, how many)
GROUPS = (('roles', ROLES), ('bright', MENUS), ('dim', MENUS), ('ink', HUES), ('edge', HUES))
COLOURS = sum(n for _, n in GROUPS)
SIZE = 3 + NAME_MAX + 3 * COLOURS


def pack(name, base, colours):
    """the record of a theme; colours = {group: [0xRRGGBB, ...]} as GROUPS"""
    nb = name.encode('latin-1', 'replace')[:NAME_MAX]
    if not nb or not 0 <= base < BASES or any(len(colours[g]) != n for g, n in GROUPS):
        raise ValueError('not a theme')
    body = b''.join(struct.pack('>I', c)[1:] for g, _ in GROUPS for c in colours[g])
    return bytes((1, base, len(nb))) + nb.ljust(NAME_MAX, b'\0') + body


def unpack(record):
    """(name, base, {group: [colour, ...]}) of a record"""
    if len(record) != SIZE or record[0] != 1 or record[1] >= BASES or not 1 <= record[2] <= NAME_MAX:
        raise ValueError('not a theme')
    name = bytes(record[3:3 + record[2]]).decode('latin-1')
    at, colours = 3 + NAME_MAX, {}
    for group, n in GROUPS:
        colours[group] = [int.from_bytes(record[at + 3 * i:at + 3 * i + 3], 'big') for i in range(n)]
        at += 3 * n
    return name, record[1], colours


# ---------------------------------------------------------------- a theme as Studio edits it
# dict(name, author, base (a built-in's number), roles=[26 '#rrggbb'], bright=[16], dim=[16], ink=[6], edge=[6]),
# in the pedal's order (themes_builtin.json names them). Ink or edge whose first colour is black means "none".

FORMAT, VERSION = 'waveod-theme', 1
AUTHOR_MAX = 40


class ThemeError(RuntimeError):
    pass


_builtin = None


def builtin():
    """the built-in palettes (themes_builtin.json, tools/gen_themes.py): dict(roles=[names], menus=[names],
    themes=[dict(id, roles, bright, dim, ink, edge)])"""
    global _builtin
    if _builtin is None:
        with open(os.path.join(os.path.dirname(__file__), 'themes_builtin.json'), encoding='utf-8') as f:
            _builtin = json.load(f)
    return _builtin


def from_base(base, name='', author=''):
    """a theme holding a built-in's colours"""
    t = builtin()['themes'][base]
    return dict(name=name, author=author, base=base, **{g: list(t[g]) for g, _ in GROUPS})


def _colour(v):
    if not isinstance(v, str) or not re.fullmatch(r'#[0-9a-fA-F]{6}', v):
        raise ThemeError(tr('py.theme_bad'))
    return int(v[1:], 16)


def check(theme):
    """the theme with its values checked and normalised; ThemeError when it is not one"""
    try:
        name, base = str(theme['name']).strip(), theme['base']
        out = dict(name=name, author=str(theme.get('author') or '').strip()[:AUTHOR_MAX], base=int(base))
        for g, n in GROUPS:
            values = theme[g]
            if not isinstance(values, list) or len(values) != n:
                raise ThemeError(tr('py.theme_bad'))
            out[g] = ['#%06x' % _colour(v) for v in values]
    except (KeyError, TypeError, ValueError, AttributeError):
        raise ThemeError(tr('py.theme_bad')) from None
    if not 0 <= out['base'] < BASES:
        raise ThemeError(tr('py.theme_bad'))
    try:
        name.encode('latin-1')
    except UnicodeEncodeError:
        raise ThemeError(tr('py.theme_name', max=NAME_MAX)) from None
    if not 1 <= len(name) <= NAME_MAX or any(ord(c) < 32 for c in name):
        raise ThemeError(tr('py.theme_name', max=NAME_MAX))
    return out


def record(theme):
    """the pedal's record of a theme"""
    t = check(theme)
    return pack(t['name'], t['base'], {g: [int(v[1:], 16) for v in t[g]] for g, _ in GROUPS})


def from_record(data):
    name, base, colours = unpack(data)
    return dict(name=name, author='', base=base, **{g: ['#%06x' % v for v in colours[g]] for g, _ in GROUPS})


# ---------------------------------------------------------------- the file (.wvtheme, JSON; colours by name)
def to_file(theme):
    t, b = check(theme), builtin()
    colours = {r: t['roles'][i] for i, r in enumerate(b['roles'])}
    colours['menus'] = {m: [t['bright'][i], t['dim'][i]] for i, m in enumerate(b['menus'])}
    colours['hues'] = dict(ink=t['ink'], edge=t['edge'])         # 'edge' is a role's name too
    return json.dumps(dict(format=FORMAT, version=VERSION, name=t['name'], author=t['author'],
                           base=b['themes'][t['base']]['id'], colours=colours), indent=1, ensure_ascii=False) + '\n'


def from_file(text):
    """a theme file; what it does not give comes from its base. ThemeError says why it is refused."""
    try:
        d = json.loads(text)
        if d['format'] != FORMAT:
            raise ThemeError(tr('py.theme_bad'))
        if d['version'] != VERSION:
            raise ThemeError(tr('py.theme_newer'))
        b = builtin()
        base = [t['id'] for t in b['themes']].index(d['base'])
        t = from_base(base, d['name'], d.get('author') or '')
        c = d.get('colours') or {}
        for i, r in enumerate(b['roles']):
            t['roles'][i] = c.get(r, t['roles'][i])
        for i, m in enumerate(b['menus']):
            if m in (c.get('menus') or {}):
                t['bright'][i], t['dim'][i] = c['menus'][m]
        hues = c.get('hues') or {}
        t['ink'], t['edge'] = hues.get('ink', t['ink']), hues.get('edge', t['edge'])
    except (KeyError, TypeError, ValueError, AttributeError):
        raise ThemeError(tr('py.theme_bad')) from None
    return check(t)


# ---------------------------------------------------------------- can it be read
def _lum(c):
    def lin(v):
        v /= 255
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return 0.2126 * lin(c >> 16) + 0.7152 * lin(c >> 8 & 255) + 0.0722 * lin(c & 255)


def contrast(a, b):
    """WCAG contrast ratio of two 0xRRGGBB colours, 1..21"""
    x, y = sorted((_lum(a), _lum(b)), reverse=True)
    return (x + 0.05) / (y + 0.05)


# (what, the colour, on which ground, the least ratio): the pairs the pedal's screens draw text or marks with.
# The thresholds are what the built-in themes meet (tests/test_themes.py).
PAIRS = (
    ('text', 'primary', 'bg', 4.5), ('card_text', 'primary', 'surface', 4.5), ('plain', 'text', 'bg', 4.5),
    ('labels', 'second', 'surface', 3.0), ('quiet', 'quiet', 'surface', 2.0), ('active', 'accent', 'bg', 3.0),
    ('active_card', 'accent', 'accent_bg', 3.0), ('on_accent', 'bg', 'accent', 3.0),
    ('tuned', 'tuned', 'bg', 2.5), ('clip', 'clip', 'bg', 2.5), ('warn', 'warn', 'bg', 2.0),
    ('problem', 'problem', 'problem_bg', 3.0),
)
FAMILY_MIN, INK_MIN = 2.5, 2.5


def problems(theme):
    """the pairs hard to read: [dict(what, group ('roles' or a menu's name or 'ink'), ratio, need)]"""
    t, b = check(theme), builtin()
    c = {r: int(t['roles'][i][1:], 16) for i, r in enumerate(b['roles'])}
    out = []

    def test(what, group, fg, bg, need):
        ratio = contrast(fg, bg)
        if ratio < need:
            out.append(dict(what=what, group=group, ratio=round(ratio, 1), need=need))
    for what, fg, bg, need in PAIRS:
        test(what, 'roles', c[fg], c[bg], need)
    for i, m in enumerate(b['menus']):
        test('family', m, int(t['bright'][i][1:], 16), int(t['dim'][i][1:], 16), FAMILY_MIN)
    if int(t['ink'][0][1:], 16):
        for i, v in enumerate(t['ink']):
            test('hue', 'ink%d' % (i + 1), int(v[1:], 16), c['surface'], INK_MIN)
    return out


# ---------------------------------------------------------------- a whole palette from a few colours
def _mix(a, b, part):
    """part of b into a"""
    return sum(round((a >> s & 255) * (1 - part) + (b >> s & 255) * part) << s for s in (16, 8, 0))


def readable(fg, bg, need):
    """fg moved towards white or black until it reads on bg"""
    to = 0xFFFFFF if _lum(bg) < 0.18 else 0x000000
    for step in range(21):
        c = _mix(fg, to, step / 20)
        if contrast(c, bg) >= need:
            return c
    return to


def derive(name, ground, surface, text, accent, hues=(), outline=False, author=''):
    """a whole theme from its key colours (0xRRGGBB): the other roles mixed from them, everything with text on it
    made readable. A light ground starts from Light, a dark one from Dark; the blocks keep their colour families."""
    light = _lum(ground) > 0.35
    base = 3 if light else 0
    t = from_base(base, name, author)
    names = builtin()['roles']
    if contrast(surface, ground) > 3:                       # a card far from its ground: brought back
        surface = _mix(ground, surface, 0.25)
    text = readable(readable(text, ground, 7), surface, 5.5)
    accent = readable(accent, ground, 4)
    mix = lambda part: _mix(ground, text, part)
    c = {r: int(t['roles'][i][1:], 16) for i, r in enumerate(names)}
    c.update(bg=ground, surface=surface, primary=text, text=_mix(text, ground, 0.05),
             sunk=_mix(ground, surface, 0.6), raised=_mix(surface, text, 0.1), picked=_mix(surface, text, 0.15),
             line=_mix(ground, text, 0.1), deep=_mix(ground, text, 0.12), edge=mix(0.25), off=mix(0.38),
             faint=mix(0.42), quiet=readable(mix(0.5), surface, 2.6), mid=readable(mix(0.58), surface, 3),
             second=readable(mix(0.66), surface, 4), note=readable(mix(0.8), surface, 5), accent=accent,
             accent_bg=_mix(ground, accent, 0.18), accent_dim=_mix(ground, accent, 0.55),
             accent_low=_mix(surface, accent, 0.33), on_fill=readable(ground, accent, 4.5))
    c['accent'] = readable(c['accent'], c['accent_bg'], 3.2)
    for k in ('tuned', 'clip', 'warn'):
        c[k] = readable(c[k], ground, 3)
    c['problem'] = readable(c['problem'], c['problem_bg'], 4)
    t['roles'] = ['#%06x' % c[r] for r in names]
    bright = [readable(int(v[1:], 16), surface, 3) for v in t['bright']]
    dim = []
    for i, b in enumerate(bright):
        d = _mix(surface, b, 0.14)
        bright[i] = readable(b, d, 3)
        dim.append(d)
    t['bright'], t['dim'] = ['#%06x' % v for v in bright], ['#%06x' % v for v in dim]
    if hues:
        six = [readable(int(hues[i % len(hues)]), surface, 3.5) for i in range(HUES)]
        t['ink'] = ['#%06x' % v for v in six]
        t['edge'] = ['#%06x' % _mix(v, ground, 0.35) for v in six] if outline else ['#000000'] * HUES
    return check(t)
