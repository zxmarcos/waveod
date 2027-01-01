"""The sound catalogue (catalog.py, catalog.json): the shipped file makes sense, and what one pedal's looks like. No
pedal, no firmware (tools/gen_catalog.py --check compares the file with a built one). python tests/test_catalog.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import catalog as C, webapp, wvpreset as WP            # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class FakePedal:
    name = 'fake'

    def __init__(self, items):
        self.items = items

    def info(self):
        return dict(protocol=4, version='v-test')

    def catalog(self, menu):
        return self.items.get(menu, [])

    def close(self):
        pass


def bad_params(params):
    names = [q['name'] for q in params]
    return len(names) != len(set(names)) or not names or any(
        not q['min'] <= q['default'] <= q['max'] or (q.get('options') and len(q['options']) != q['max'] - q['min'] + 1)
        for q in params)


def main():
    cat = C.load()
    check([m['tag'] for m in cat['menus']] == list(C.MENUS) and cat['blocks'] == WP.SLOTS, 'every menu, 12 blocks')
    check(sum(len(m['items']) for m in cat['menus']) > 200, 'the models are there')
    bad = ['%s %s' % (m['tag'], x['name']) for m in cat['menus'] for x in m['items'] if bad_params(x['params'])]
    bad += [m['tag'] for m in cat['menus'] if m['user'] and bad_params(m['params'])]
    check(not bad, 'every model: named parameters, defaults in range; wrong: %s' % bad[:5])
    check(all(len({x['id'] for x in m['items']}) == len(m['items']) for m in cat['menus']), 'ids unique in their menu')
    check([m['menu'] for m in cat['menus'] if m['user']] == list(C.USER_MENUS)
          and not any(m['items'] for m in cat['menus'] if m['user']), "no one's own IRs or captures shipped")

    drive = cat['menus'][3]['items']
    items = {3: [dict(id=drive[0]['id'], name=drive[0]['name'], type='', kind='library'),
                 dict(id=0x57030099, name='Mine', type='', kind='module'),
                 dict(id=0x57030098, name='Newer', type='', kind='builtin'),
                 dict(id=drive[1]['id'], name=drive[1]['name'], type='', kind='missing')],
             6: [dict(id=1, name='My IR', type='', kind='library')]}
    module = dict(menu=3, id=0x57030099, params=[dict(name='Gain', min=0, max=10, step=1, default=5, unit='%.0f dB',
                                                      options=[], knob=0, sync=False)])
    d = C.for_pedal(cat, items, [module])
    got = d['menus'][3]['items']
    check([x['name'] for x in got] == [drive[0]['name'], 'Mine'], 'only what the pedal has')
    check(got[0]['params'] == drive[0]['params'] and got[1]['params'] == [
        dict(name='Gain', min=0, max=10, step=1, default=5, unit='%.0f dB')], 'its modules, with their parameters')
    check(d['unknown'] == [dict(menu=3, id=0x57030098, name='Newer')], "a model Studio does not know is named")
    check(d['menus'][6]['items'][0]['params'] == cat['menus'][6]['params'], "the owner's IRs, with the engine's")
    check(len(cat['menus'][3]['items']) == len(drive), 'the shipped catalogue is left as it was')

    webapp.Api._watch = lambda self: None                      # no port search
    api = webapp.Api()
    r = api.sound_catalog()
    check(not r['pedal'] and r['menus'] == cat['menus'], 'no pedal: the shipped one')
    api._pedal = FakePedal(items)
    api._info = dict(protocol=4)
    r = api.sound_catalog()
    check(r['pedal'] and r['version'] == 'v-test' and [x['name'] for x in r['menus'][3]['items']] == [drive[0]['name']],
          "a pedal: its own (one without a module library offers no modules')")
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
