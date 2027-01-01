"""The memory screen's operations (api/storage.py) and the vault (vault.py): what the pedal holds, what uses it, and
that nothing is deleted without a copy that can be put back. No pedal. python tests/test_memory.py"""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import drums as D, favorites as F, vault, webapp, wvpreset as WP   # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def raises(fn, *args):
    try:
        fn(*args)
    except Exception as e:                                  # noqa: BLE001
        return e
    return None


def preset(name):
    pr = WP.Preset([])
    pr.name = name
    return pr.encode()


DRUM = D.record(dict(name='Groove', once=False, bpm=100, events=[1, 2, 3]))
FAV = F.encode(dict(name='Crunch', menu=3, index=0, id=0x57030001, knobs=[]))


class FakePedal:
    name = 'fake'

    def __init__(self):
        self.places = {0: preset('One'), 5: preset('Five')}
        self.drum = [None] * 20
        self.drum[2] = DRUM
        self.fav = {7: FAV}
        self.irs = [None] * 20
        self.irs[1] = dict(name='Cab', data=bytes(4096))
        self.protocol, self.captures = 17, {24: ('Amp', bytes(range(256)) * 16)}

    def info(self):
        return dict(protocol=self.protocol, version='v-test')

    def presets(self):
        return [dict(index=i, origin=0 if i in self.places else 2, name='x') for i in range(240)]

    def get(self, i):
        return (0, self.places[i]) if i in self.places else (2, preset(''))

    def put(self, i, data):
        self.places[i] = bytes(data)

    def erase(self, i):
        self.places.pop(i, None)

    def library_info(self):
        return dict(offset=0, capacity=1 << 20, total=0, crc=0)

    def library(self, progress=None):
        from waveod_studio import wvlib
        return wvlib.Library()

    def user_irs(self):
        return self.irs

    def write_ir(self, slot, name, data):
        self.irs[slot] = dict(name=name, data=bytes(data))

    def dump(self, at, size):
        return self.captures[24][1][:size].ljust(size, b'\0')

    def write_clone(self, slot, name, data):
        self.captures[slot] = (name, bytes(data))

    def delete_media(self, clone, slot):
        if clone:
            self.captures.pop(slot, None)
        else:
            self.irs[slot] = None

    def themes(self):
        return []

    def clones(self):
        return [dict(slot=0, kind=1, named=False, name='')] + [dict(slot=s, kind=2, named=True, name=n)
                                                              for s, (n, _d) in self.captures.items()]

    def drums(self):
        return dict(places=20, slots=[None if r is None else dict(place=i, name=D.parse_record(r)['name'],
                                                                 bpm=100) for i, r in enumerate(self.drum)])

    def drum_get(self, i):
        return self.drum[i] or b''

    def drum_put(self, i, rec):
        self.drum[i] = bytes(rec) or None

    def favorites(self):
        return [dict(key=k, name=F.decode(r)['name'], menu=3, id=0x57030001) for k, r in self.fav.items()]

    def favorite_get(self, k):
        return self.fav.get(k, b'')

    def favorite_put(self, k, rec):
        if k == 0xFFFFFFFF:
            k = max(self.fav, default=0) + 1
        if rec:
            self.fav[k] = bytes(rec)
        else:
            self.fav.pop(k, None)
        return k

    def catalog(self, menu):
        return []

    def close(self):
        pass


def main():
    folder = tempfile.mkdtemp()
    vault.root = lambda: folder                     # never the person's own copies, however the test is run
    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    p = api._pedal = FakePedal()
    api._info = dict(protocol=17)

    m = api.memory()
    check(m['presets'] == dict(used=2, total=240) and m['irs']['items'][0]['name'] == 'Cab'
          and [c['name'] for c in m['captures']['items']] == ['Amp'] and m['drums']['items'][0]['place'] == 2
          and m['favorites']['items'][0]['name'] == 'Crunch' and m['modules']['items'] == [], 'every kind listed')
    u = api.memory_usage()
    check(u['modules'][0x57030001]['favorites'] == ['Crunch'], 'a favorite uses its module')
    check(api.vault_list() == [], 'no copies yet')

    api.drum_empty(2)
    api.favorite_delete(7)
    api.erase(5)
    check(p.drum[2] is None and 7 not in p.fav and 5 not in p.places, 'deleted')
    v = {x['kind']: x for x in api.vault_list()}
    check(sorted(v) == ['drum', 'favorite', 'preset'] and v['drum']['name'] == D.parse_record(DRUM)['name']
          and v['preset']['name'] == 'Five', 'each with a copy, named')

    check(api.vault_restore(v['drum']['id'])['place'] == 2 and p.drum[2] == DRUM, 'the pattern back, byte for byte')
    check(api.vault_restore(v['favorite']['id'])['place'] == 7 and p.fav[7] == FAV, 'the favorite back')
    p.places[5] = preset('Other')
    r = api.vault_restore(v['preset']['id'])
    check(r['place'] == 1 and p.places[5] == preset('Other') and WP.Preset.decode(p.places[1]).name.strip() == 'Five',
          'a taken place is left alone: the preset goes to a free one')
    check(api.vault_restore(v['drum']['id'])['place'] == 0 and p.drum[2] == DRUM, 'so does a pattern')

    block = os.path.join(folder, v['drum']['id'] + '.bin')  # a file where the folder should be
    vault.root = lambda: block
    e = raises(api.drum_empty, 2)
    check(isinstance(e, vault.VaultError) and p.drum[2] == DRUM, 'no copy, no delete')
    vault.root = lambda: folder

    with open(block, 'wb') as f:
        f.write(b'junk')
    e = raises(api.vault_restore, v['drum']['id'])
    check(isinstance(e, vault.VaultError), 'a damaged copy is not written')
    check(raises(api.vault_restore, 'nothing') is not None, 'an unknown one neither')
    cab, amp = p.irs[1], p.captures[24]
    check(raises(api.ir_delete, 1) is not None and p.irs[1] == cab, 'an older firmware deletes no IR')
    p.protocol = 34
    api._info = dict(protocol=34)
    check(api.memory()['can_free'], 'protocol 34: IRs and captures can be freed')
    vault.root = lambda: block
    check(isinstance(raises(api.ir_delete, 1), vault.VaultError) and p.irs[1] == cab, 'no copy, no delete of an IR')
    vault.root = lambda: folder
    api.ir_delete(1)
    api.capture_delete(24)
    check(p.irs[1] is None and 24 not in p.captures, 'IR and capture slots emptied')
    check(raises(api.ir_delete, 1) is not None, 'an empty slot says so')
    v = {x['kind']: x for x in api.vault_list()}
    p.irs[1] = dict(name='New', data=bytes(4096))
    check(raises(api.vault_restore, v['ir']['id']) is not None and p.irs[1]['name'] == 'New',
          'an IR is not put over another')
    p.irs[1] = None
    check(api.vault_restore(v['ir']['id'])['place'] == 1 and p.irs[1] == cab, 'the IR back in its slot')
    check(api.vault_restore(v['capture']['id'])['place'] == 24 and p.captures[24][1][:len(amp[1])] == amp[1],
          'the capture back')
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
