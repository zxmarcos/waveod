# Author: Matt Lalumiere
"""waveod Studio's sound catalogue: every model a block can be and its parameters, as the firmware itself reports them.

    python tools/gen_catalog.py FIRMWARE.bin [--out studio/waveod_studio/catalog.json] [--check]

Runs the firmware in the emulator (tools/emu.py; needs unicorn), puts every item of every menu into a block of the
edited preset and reads what the pedal says about it: names, ranges, steps, defaults, named values, and how it
writes the smallest and largest value. FIRMWARE is an image as released (tools/portfw.py), with its ELF beside it,
so the effect library is the one pedals run. --check compares instead of writing (exit 1 when out of date).

Run it at each release and whenever a block or its parameters change (docs/releasing.md).
"""
import argparse
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'studio'))
from waveod_studio import catalog as C                                    # noqa: E402
from waveod_studio import protocol as P                                   # noqa: E402
from waveod_studio.emulated import EmuTransport                           # noqa: E402


def num(x):
    """a parameter's number as the file holds it"""
    x = float('%.6g' % x)
    return int(x) if x == int(x) else x


def one_block(p):
    """the edited preset down to one block (room for the heaviest model); its slot"""
    slots = [b['slot'] for b in p.rig()['blocks']]
    if not slots:
        r = p.edit(P.EDIT_PLACE, 0, 0, 0)
        if r['result'] < 0:
            sys.exit('cannot place a block: %d' % r['result'])
        return r['result']
    for s in slots[1:]:
        p.edit(P.EDIT_REMOVE, s)
    return slots[0]


def params(p, slot):
    out = []
    for q in p.block(slot):
        e = dict(name=q['name'], min=num(q['min']), max=num(q['max']), step=num(q['step']), default=num(q['default']))
        if q['options']:
            e['options'] = q['options']
        else:
            for key, v in (('min_text', q['min']), ('max_text', q['max'])):
                r = p.edit(P.EDIT_PARAM, slot, q['k'], 0, v)
                e[key] = r['param']['text']
        out.append(e)
    return out


def collect(p, progress=lambda text: None):
    info = p.info()
    slot = one_block(p)
    sets, menus = [], []
    for m, tag in enumerate(C.MENUS):
        items = p.catalog(m)
        progress('%s: %d' % (tag, len(items)))
        entries = []
        for it in items:
            if it['kind'] == 'missing':
                continue
            r = p.edit(P.EDIT_REPLACE, slot, m, it['index'])
            if r['result'] < 0:
                sys.exit('%s %s: the pedal refused it (%d)' % (tag, it['name'], r['result']))
            ps = params(p, slot)
            if ps not in sets:
                sets.append(ps)
            entries.append(dict(id=it['id'], name=it['name'], type=it['type'], params=sets.index(ps)))
            if m in C.USER_MENUS:
                break                                   # the pedal's owner fills these: one stands for the engine
        menu = dict(menu=m, tag=tag, items=entries)
        if m in C.USER_MENUS:
            menu.update(user=True, params=entries[0]['params'] if entries else None, items=[])
        menus.append(menu)
    return dict(format=C.FORMAT, firmware=info['version'], protocol=info['protocol'], menus=menus, param_sets=sets)


def render(data):
    """one item or parameter set per line: small, and a change reads well in a diff"""
    def line(x):
        return json.dumps(x, ensure_ascii=False, separators=(', ', ': '))
    menus = []
    for m in data['menus']:
        head = {k: v for k, v in m.items() if k != 'items'}
        items = ',\n'.join('   ' + line(i) for i in m['items'])
        menus.append('  %s, "items": [%s]}' % (line(head)[:-1], '\n' + items if items else ''))
    return '{\n "format": %d,\n "firmware": %s,\n "protocol": %d,\n "menus": [\n%s\n ],\n "param_sets": [\n%s\n ]\n}\n' % (
        data['format'], line(data['firmware']), data['protocol'], ',\n'.join(menus),
        ',\n'.join('  ' + line(s) for s in data['param_sets']))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('firmware')
    ap.add_argument('--out', default=C.PATH)
    ap.add_argument('--check', action='store_true', help='compare with --out, write nothing')
    a = ap.parse_args()
    with P.Pedal(transport=EmuTransport(a.firmware), timeout=60) as p:
        data = collect(p, lambda t: print(t, flush=True))
    if a.check:
        with open(a.out, encoding='utf-8') as f:
            old = json.load(f)
        same = all(old[k] == data[k] for k in ('format', 'protocol', 'menus', 'param_sets'))
        print('current' if same else 'out of date: run without --check')
        return 0 if same else 1
    with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
        f.write(render(data))
    print('%s: %d models, %d parameter sets' % (a.out, sum(len(m['items']) for m in data['menus']),
                                                len(data['param_sets'])))
    return 0


if __name__ == '__main__':
    sys.exit(main())
