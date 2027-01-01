# Author: Matt Lalumiere
"""The sound catalogue: what a block can be and its parameters (catalog.json, tools/gen_catalog.py), joined with what
one pedal holds (its installed modules; what its firmware does not have left out)."""
import json
import os

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'catalog.json')
FORMAT = 1
# the pedal's menus in its order (src/fw/library.h enum lib_menu)
MENUS = ('DYN', 'FX', 'WAH', 'DRV', 'AMP', 'CAB', 'IR', 'EQ', 'MOD', 'DLY', 'RVB', 'CLONE', 'LOOP', 'SND', 'RTN', 'VOL')
USER_MENUS = (6, 11)        # user IRs and Clone / NAM captures: their items are the pedal owner's
BLOCKS = 12                 # blocks in a preset (wvpreset.SLOTS)


def load(path=PATH):
    """dict(firmware, protocol, blocks, menus=[dict(menu, tag, user, params, items=[dict(id, name, type, params)])]),
    each `params` the parameters themselves: [dict(name, min, max, step, default, options | min_text, max_text)]"""
    with open(path, encoding='utf-8') as f:
        d = json.load(f)
    if d.get('format') != FORMAT:
        raise ValueError('catalog.json: format %r' % d.get('format'))
    sets = d['param_sets']

    def of(i):
        return [] if i is None else sets[i]
    menus = [dict(menu=m['menu'], tag=m['tag'], user=bool(m.get('user')), params=of(m.get('params')),
                  items=[dict(x, params=of(x['params'])) for x in m['items']]) for m in d['menus']]
    return dict(firmware=d['firmware'], protocol=d['protocol'], blocks=BLOCKS, menus=menus)


def module_params(q):
    """a module's parameter (api.views.module_view) in the catalogue's terms"""
    e = {k: q[k] for k in ('name', 'min', 'max', 'step', 'default')}
    if q.get('options'):
        e['options'] = list(q['options'])
    elif q.get('unit'):
        e['unit'] = q['unit']
    return e


def for_pedal(cat, items, modules):
    """the catalogue as one pedal has it. items: {menu: protocol.Pedal.catalog(menu)}; modules: its library's
    (api.views.module_view). A model the pedal lacks is left out; an installed module is added with its parameters; a
    model neither knows goes to `unknown` [dict(menu, id, name)] (a newer firmware's: no parameters to offer). The
    user menus get the pedal's own items."""
    mods = {(m['menu'], m['id']): m for m in modules}
    menus, unknown = [], []
    for m in cat['menus']:
        known = {x['id']: x for x in m['items']}
        out = []
        for it in items.get(m['menu'], []):
            if it['kind'] == 'missing':
                continue
            entry = dict(id=it['id'], name=it['name'], type=it['type'])
            mod = mods.get((m['menu'], it['id']))
            if mod:
                entry['params'] = [module_params(q) for q in mod['params']]
            elif m['user']:
                entry['params'] = m['params']
            elif it['id'] in known:
                entry['params'] = known[it['id']]['params']
            else:
                unknown.append(dict(menu=m['menu'], id=it['id'], name=it['name']))
                continue
            out.append(entry)
        menus.append(dict(m, items=out))
    return dict(cat, menus=menus, unknown=unknown)
