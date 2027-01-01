"""Custom themes: the file and record formats, the readability check, the colours taken from the firmware, the theme
operations (api/themes.py) and the assistant's proposals (assistant/looks.py). No pedal. python tests/test_themes.py"""
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
from waveod_studio import themes as T, vault, webapp     # noqa: E402
from waveod_studio.assistant import looks as L           # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def raises(kind, fn, *args):
    try:
        fn(*args)
    except kind as e:
        return e
    return None


class FakePedal:
    name = 'fake'

    def __init__(self, protocol=34):
        self.protocol, self.places, self.shown, self.theme_setting = protocol, {}, None, 0

    def info(self):
        return dict(protocol=self.protocol, version='v-test')

    def themes(self):
        return [dict(place=i, base=T.unpack(r)[1], name=T.unpack(r)[0]) for i, r in sorted(self.places.items())]

    def theme(self, place):
        return self.places.get(place)

    def put_theme(self, place, record):
        if record:
            self.places[place] = bytes(record)
        else:
            self.places.pop(place, None)

    def show_theme(self, record=b''):
        self.shown = record or None

    def settings(self):
        return dict(theme=dict(value=self.theme_setting))

    def set_settings(self, changes):
        self.theme_setting = changes['theme']

    def screen(self):
        return bytes(480 * 272 * 4)

    def close(self):
        pass


def main():
    folder = tempfile.mkdtemp()
    vault.root = lambda: folder                     # never the person's own copies, however the test is run
    pal = T.builtin()
    check(len(pal['roles']) == 26 and len(pal['menus']) == 16 and len(pal['themes']) == 7, 'the built-in palettes')
    bad = {t['id']: T.problems(T.from_base(i, 'x')) for i, t in enumerate(pal['themes'])}
    check(not any(bad.values()), 'no built-in theme is marked hard to read: %s' % {k: v for k, v in bad.items() if v})

    mine = T.from_base(2, 'Mine', 'me')
    mine['roles'][0] = '#400080'
    check(T.from_file(T.to_file(mine)) == mine, 'a theme file and back')
    record = T.record(mine)
    check(len(record) == T.SIZE and T.from_record(record) == dict(mine, author=''), 'a pedal record and back')
    for what, text in (('not JSON', '{'), ('another file', '{"format": "x"}'),
                       ('a newer file', json.dumps(dict(json.loads(T.to_file(mine)), version=2))),
                       ('a bad colour', T.to_file(mine).replace('#400080', 'red'))):
        check(raises(T.ThemeError, T.from_file, text) is not None, '%s refused' % what)
    for what, change in (('no name', dict(name=' ')), ('a long name', dict(name='x' * 18)),
                         ('a short palette', dict(roles=mine['roles'][:-1]))):
        check(raises(T.ThemeError, T.record, dict(mine, **change)) is not None, '%s refused' % what)

    dim = T.from_base(0, 'Dim')
    dim['roles'][pal['roles'].index('primary')] = dim['roles'][0]
    check({'text', 'card_text'} <= {p['what'] for p in T.problems(dim)}, 'titles in the ground colour are marked')
    for ground, surface, text, accent in ((0x101020, 0x202038, 0x8888aa, 0x303060), (0xfafafa, 0xeeeeee, 0xbbbbbb, 0xffee88)):
        made = T.derive('D', ground, surface, text, accent, hues=[accent] * 6, outline=True)
        check(T.problems(made) == [], 'colours mixed from weak ones are still readable: %s' % T.problems(made))

    tree = os.environ.get('WAVEOD_FIRMWARE', os.path.join(HERE, '..', '..'))
    with open(os.path.join(tree, 'src', 'ui', 'theme.c'), encoding='utf-8') as f:
        has = 'rainbow' in f.read().lower()
    if has:
        gen = os.path.join(HERE, '..', '..', 'tools', 'gen_themes.py')
        r = subprocess.run([sys.executable, gen, '--src', tree, '--check'], capture_output=True, text=True)
        check(r.returncode == 0, 'themes_builtin.json matches the firmware %s' % r.stdout)
    else:
        print('skip  themes_builtin.json against the firmware: this tree has no seven themes')

    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    p = api._pedal = FakePedal()
    api._info = dict(protocol=34)
    st = api.theme_install(mine, 2)
    check(st['themes'] == [dict(place=2, base=2, name='Mine')] and api.theme_read(2)['roles'][0] == '#400080',
          'installed and read back')
    check(api.vault_list() == [], 'an empty place needs no copy')
    api.theme_install(dict(mine, name='Other'), 2)
    check([v['name'] for v in api.vault_list()] == ['Mine'], 'what is replaced is copied')
    check(api.theme_use(130)['chosen'] == 130, 'chosen')
    api.theme_preview(dict(mine, name=''))
    check(p.shown is not None and len(p.places) == 1, 'a preview stores nothing')
    api.theme_preview_end()
    check(p.shown is None, 'and ends')
    st = api.theme_remove(2)
    check(st['themes'] == [] and st['chosen'] == 0 and len(api.vault_list()) == 2, 'removed: a copy, and Dark again')
    old = next(v for v in api.vault_list() if v['name'] == 'Mine')
    check(api.vault_restore(old['id'])['place'] == 2 and p.places[2] == record, 'put back, byte for byte')
    other = next(v for v in api.vault_list() if v['name'] == 'Other')
    check(api.vault_restore(other['id'])['place'] == 0 and p.places[2] == record, 'a taken place is left alone')

    real = vault.root
    block = os.path.join(real(), old['id'] + '.bin')
    vault.root = lambda: block
    e = raises(vault.VaultError, api.theme_remove, 2)
    check(e is not None and p.places[2] == record, 'no copy, no removal')
    vault.root = real

    p.protocol = 29
    api._info = dict(protocol=29)
    check(api.theme_pedal()['supported'] is False and raises(Exception, api.theme_install, mine, 1) is not None,
          'an older firmware: said so, nothing written')

    look = dict(name='Sea', why='calm', ground='#08141c', surface='#10242f', text='#dff6ff', accent='#2ad1c8',
                hues=[], outline=False)
    got = L.validate(dict(note='', options=[look, dict(look, name='Deep'), dict(look, name='Foam', hues=['#2ad1c8'] * 6)]))
    check(len(got['options']) == 3 and all(T.problems(o['theme']) == [] for o in got['options']),
          'three proposals, complete and readable')
    check(L.validate(dict(note='what sound?', options=[]))['options'] == [], 'a note alone')
    for what, options in (('two options', [look] * 2), ('a long name', [dict(look, name='x' * 18)] * 3),
                          ('a bad colour', [dict(look, accent='teal')] * 3), ('five hues', [dict(look, hues=['#ffffff'] * 5)] * 3)):
        check(raises(L.Invalid, L.validate, dict(note='', options=options)) is not None, '%s refused' % what)
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
