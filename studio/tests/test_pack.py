"""Preset packs (waveod_studio/pack.py): export, reading, the import plan, the preset's references changed to the
slots chosen, and the import itself.

    python tests/test_pack.py                        against a pedal made of Python (fast)
    python tests/test_pack.py --emu WAVEOD.bin       also two emulated pedals: one exports, the other imports

The effect module comes from tools/wvfx.py (new + build: needs the Arm Toolchain for Embedded); without it the
module cases are left out.
"""
import argparse
import io
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
WAVEOD = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio import irs, nam, pack, wvlib   # noqa: E402
from waveod_studio import protocol as P            # noqa: E402
from waveod_studio import wvpreset as WP           # noqa: E402

failed = 0
CABS = 61
CLONE_ID, IR_ID, CAB_ID = 0x0F000000, 0x0A100000, 0x0A000000


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


# ---------------------------------------------------------------------- data
def nam_capture(seed, flags=0, rate=48000.0, loud=-18.0):
    """a NAM capture's bytes (src/nam/capture.h) with small weights"""
    w = struct.pack('<%df' % nam.NUM_WEIGHTS, *(((seed * 7919 + k * 104729) % 1000 - 500) * 1e-6
                                                   for k in range(nam.NUM_WEIGHTS)))
    hdr = struct.pack('<IHHffII', nam.MAGIC, nam.VERSION, nam.NUM_WEIGHTS, loud, rate, zlib.crc32(w), flags)
    return hdr.ljust(nam.HEADER, b'\0') + w


def original_capture(seed):
    return (b'VTSI' + bytes((seed + k) & 0xff for k in range(irs.CLONE_DATA - 4)))


def ir_bytes(seed):
    return struct.pack('<%di' % irs.SAMPLES, *(((seed * 31 + k * 17) % 2000 - 1000) * 100 for k in range(irs.SAMPLES)))


def module_elf(tmp):
    """a module of waveod's own built by tools/wvfx.py (once), or None when it cannot be built here"""
    src, elf = os.path.join(tmp, 'pack_test.c'), os.path.join(tmp, 'pack_test.elf')
    if os.path.exists(elf):
        return open(elf, 'rb').read()
    tool = os.path.join(WAVEOD, 'tools', 'wvfx.py')
    try:
        subprocess.run([sys.executable, tool, 'new', 'Pack Test', '--menu', 'DRV', '-o', src], check=True,
                       capture_output=True)
        subprocess.run([sys.executable, tool, 'build', src, '-o', elf], check=True, capture_output=True)
    except (subprocess.CalledProcessError, OSError) as e:
        print('     (no module: %s)' % (getattr(e, 'stderr', b'') or e))
        return None
    return open(elf, 'rb').read()


def preset_bytes(module_id, builtin_id, missing_id, ir_b=5):
    """a preset using Clone 12 (a NAM), Clone 3 (factory), User IR 4 with MIC B on user IR ir_b + 1, a Cab with MIC
    B on the same cab, a module of the library, a built-in block and a block of waveod's nobody has; a scene
    parameter moving the User IR block's MIC B"""
    pr = WP.Preset()
    pr.name = 'PACK TEST'
    order = list(range(7))
    pr.set_chunk(WP.MAIN, struct.pack('<BbHBBB', 80, 0, 120, 0, 0, len(order)) +
                 bytes((o & 0xff) for o in order + [-1] * (WP.SLOTS - len(order))))

    def slot(n, menu, index, id_, knobs):
        pr.chunks.append((WP.SLOT, struct.pack('<BBbhIB', n, 1, menu, index, id_, len(knobs)) +
                          struct.pack('<%df' % len(knobs), *knobs)))
    k15 = [0.0] * 15
    slot(0, pack.MENU_CLONE, 11, CLONE_ID + 11, k15)
    slot(1, pack.MENU_CLONE, 2, CLONE_ID + 2, k15)
    kir = list(k15)
    kir[pack.KNOB_B_SOURCE] = float(pack.B_FIRST + CABS + ir_b)
    slot(2, pack.MENU_IR, 3, IR_ID + 3, kir)
    kcab = list(k15)
    kcab[pack.KNOB_B_SOURCE] = 1.0
    slot(3, pack.MENU_CAB, 7, CAB_ID + 7, kcab)
    slot(4, 3, 30, module_id, [50.0, 50.0])
    slot(5, 3, 25, builtin_id, [1.0])
    slot(6, 8, 40, missing_id, [1.0])
    vals = [pack.B_FIRST + CABS + ir_b, 0.0, pack.B_FIRST + CABS + 3, 1.0]
    sc = bytes([0, 4]) + b''.join(struct.pack('<HB', 0x7f, 0) for _ in range(4))
    sc += bytes([1, 2, pack.KNOB_B_SOURCE]) + struct.pack('<4f', *vals)
    pr.set_chunk(WP.SCENES, sc)
    return pr.encode()


# ---------------------------------------------------------------------- a pedal made of Python
def clone_fs(slots):
    """the Clone file system (fw/ir_store.c clone_fs): one directory sector, entries {'Z', u16 block @2, name @8},
    data blocks of 0x2000 after three directory sectors"""
    sector, esize = 0x1000, 0x20
    area = bytearray(b'\xff' * irs.CLONE_FS_SIZE)
    struct.pack_into('<H', area, 0, irs.FS_MAGIC)
    struct.pack_into('<H', area, 4, sector)
    area[7], area[8], area[0x0c] = 0, esize, 10
    struct.pack_into('<H', area, 0x0a, irs.CLONE_DATA)
    for n, (name, data) in slots.items():
        e = 0x10 + n * esize
        area[e] = ord('Z')
        struct.pack_into('<H', area, e + 2, n)
        area[e + 8:e + 8 + 17] = name.encode('latin-1').ljust(17, b'\0')
        at = irs.CLONE_DATA * n + 3 * sector
        area[at:at + len(data)] = data
    return bytes(area)


class FakePedal:
    def __init__(self, builtin=None, capacity=0x40000):
        self.store, self.clone, self.factory, self.ir = {}, {}, set(), {}
        self.lib, self.capacity, self.builtin = wvlib.Library(), capacity, dict(builtin or {})
        self.update = {}
        self.writes = []

    def info(self):
        return dict(protocol=15, version='test')

    def get(self, i):
        return 0, self.store[i]

    def put(self, i, data):
        self.store[i] = bytes(data)
        self.writes.append(('preset', i))

    def catalog(self, menu):
        if menu == pack.MENU_CAB:
            return [dict(index=k, id=CAB_ID + k, kind='library', name='Cab %d' % k) for k in range(CABS)]
        if menu == pack.MENU_IR:
            return [dict(index=k, id=IR_ID + k, kind='library', name='User IR %d' % (k + 1)) for k in range(irs.SLOTS)]
        if menu == pack.MENU_CLONE:
            return [dict(index=k, id=CLONE_ID + k, kind='library', name='Clone %d' % (k + 1))
                    for k in range(irs.CLONE_SLOTS)]
        out = [dict(index=k, id=i, kind='builtin', name='Built-in %x' % i)
               for k, i in enumerate(self.builtin.get(menu, []))]
        out += [dict(index=len(out) + k, id=m.id, kind='module', name=m.name)
                for k, m in enumerate(x for x in self.lib if x.menu == menu)]
        # modules the update file's effect library brings: listed as modules, not in the flash library
        out += [dict(index=len(out) + k, id=i, kind='module', name='Update %x' % i)
                for k, i in enumerate(self.update.get(menu, []))]
        return out

    def clones(self):
        out = []
        for n in range(irs.CLONE_SLOTS):
            e = dict(slot=n, kind=P.CLONE_EMPTY, named=False, name='Clone %d' % (n + 1))
            if n in self.clone:
                name, d = self.clone[n]
                e.update(named=bool(name), name=name or e['name'])
                if nam.is_capture(d):
                    loud, rate, crc, flags = struct.unpack_from('<ffII', d, 8)
                    e.update(kind=P.CLONE_NAM, sample_rate=rate, loudness=loud, crc=crc, flags=flags)
                else:
                    e['kind'] = P.CLONE_ORIGINAL
            elif n in self.factory:
                e['kind'] = P.CLONE_ORIGINAL
            out.append(e)
        return out

    def dump(self, off, n):
        ext = irs.clone_ext_at(irs.CLONE_FS_SLOTS)
        if ext <= off < ext + (irs.CLONE_SLOTS - irs.CLONE_FS_SLOTS) * irs.CLONE_DATA:     # slots 25..33
            k = irs.CLONE_FS_SLOTS + (off - ext) // irs.CLONE_DATA
            block = (self.clone[k][1] if k in self.clone else b'').ljust(irs.CLONE_DATA, b'\xff')
            at = (off - ext) % irs.CLONE_DATA
            return block[at:at + n]
        if not irs.CLONE_FS_BASE <= off < irs.CLONE_FS_BASE + irs.CLONE_FS_SIZE:
            raise AssertionError('dump %#x' % off)
        img = clone_fs({k: v for k, v in self.clone.items() if k < irs.CLONE_FS_SLOTS})
        return img[off - irs.CLONE_FS_BASE:off - irs.CLONE_FS_BASE + n]

    def user_irs(self):
        return [dict(name=self.ir[n][0], data=self.ir[n][1]) if n in self.ir else None for n in range(irs.SLOTS)]

    def ir_names(self):
        return [self.ir[n][0] if n in self.ir else 'User IR %d' % (n + 1) for n in range(irs.SLOTS)]

    def library(self, progress=None):
        return wvlib.Library(list(self.lib.modules))

    def library_info(self):
        return dict(capacity=self.capacity, total=len(self.lib.pack()) if len(self.lib) else 0, crc=0, offset=0)

    def write_library(self, img, progress=None):
        self.lib = wvlib.Library.parse(img)
        self.writes.append(('library', len(self.lib)))

    def write_clone(self, slot, name, data):
        self.clone[slot] = (name, bytes(data))
        self.writes.append(('clone', slot))

    def write_ir(self, slot, name, data):
        self.ir[slot] = (name, bytes(data))
        self.writes.append(('ir', slot))


def by(items, key):
    return next(it for it in items if it['key'] == key)


def slot_of(data, n):
    return next(s for s in WP.Preset.decode(data).slots() if s.slot == n)


def scene_mic(data):
    pr = WP.Preset.decode(data)
    return [round(v) for v in next(p['values'] for p in pr.scenes()['params'] if p['knob'] == pack.KNOB_B_SOURCE)]


# ---------------------------------------------------------------------- the cases
def test_python(tmp):
    elf = module_elf(tmp)
    mod = wvlib.describe(elf) if elf else None
    builtin_id, missing_id = 0x57030001, 0x57080999
    lead, other = nam_capture(1), nam_capture(2)
    v30, green, v30b = ir_bytes(1), ir_bytes(2), ir_bytes(3)

    a = FakePedal(builtin={3: [builtin_id]})
    a.clone[11] = ('Lead NAM', lead)
    a.factory.add(2)
    a.ir[3], a.ir[5] = ('V30', v30), ('Greenback', green)
    if elf:
        a.lib.add(elf)
    a.store[0] = preset_bytes(mod.id if mod else 0x57030abc, builtin_id, missing_id)

    path = os.path.join(tmp, 'lead.wvpack')
    man = pack.export(a, 0, path)
    kinds = {(c['slot'], c['kind']) for c in man['clones']}
    check(kinds == {(11, 'nam'), (2, 'factory')}, 'export: Clone 12 packed as NAM, Clone 3 named as factory: %s' % kinds)
    check([(c['slot'], c['kind'], c['used_by']) for c in man['irs']] == [(3, 'user', [2]), (5, 'user', [2])],
          'export: User IR 4 (the block) and 6 (its MIC B) packed: %s' % man['irs'])
    mk = {m['id']: m['kind'] for m in man['modules']}
    check(mk.get(builtin_id) == 'firmware' and mk.get(missing_id) == 'missing' and
          (not elf or mk.get(mod.id) == 'module'), 'export: modules %s' % {hex(k): v for k, v in mk.items()})
    with zipfile.ZipFile(path) as z:
        names = set(z.namelist())
    want = {'manifest.json', 'preset.wvp', 'clone/12.bin', 'ir/04.bin', 'ir/06.bin'} | (
        {'modules/%08x.elf' % mod.id} if elf else set())
    check(names == want, 'export: the files %s' % sorted(names))
    pk = pack.read(path)
    check(pk.data(man['clones'][1] if man['clones'][1]['slot'] == 11 else man['clones'][0]) == lead,
          'read: the NAM capture as it was (%d bytes)' % len(lead))

    # the receiving pedal: Clone 12 holds another NAM, the lead is in Clone 16; Clone 3 still factory; User IR 4
    # holds another IR, Greenback is in User IR 10; no module installed
    b = FakePedal(builtin={3: [builtin_id]})
    b.clone[11], b.clone[15] = ('Other', other), ('Lead copy', lead)
    b.factory.add(2)
    b.ir[3], b.ir[9] = ('Other IR', v30b), ('Green', green)
    b.ir.update({n: ('x%d' % n, ir_bytes(100 + n)) for n in (0, 1)})
    items = pack.plan(pk, pack.survey(b, pk))
    acts = {it['key']: (it['action'], it['dst']) for it in items}
    check(acts['clone:11'] == ('reuse', 15), 'plan: the lead NAM found in Clone 16: %s' % (acts['clone:11'],))
    check(acts['clone:2'] == ('factory', 2), 'plan: factory Clone 3 still there')
    check(acts['ir:3'] == ('write', 2), 'plan: V30 into the first free user IR (3): %s' % (acts['ir:3'],))
    check(acts['ir:5'] == ('reuse', 9), 'plan: Greenback found in User IR 10')
    if elf:
        check(acts['module:%08x' % mod.id] == ('skip', None), 'plan: the module not installed unless asked')
    check(acts['module:%08x' % builtin_id][0] == 'firmware' and acts['module:%08x' % missing_id][0] == 'missing',
          'plan: built-in and missing blocks')
    check(pack.ready(items), 'plan: ready')

    # a choice that replaces a slot another thing reuses is a conflict; one onto a free slot is a write
    bad = pack.plan(pk, pack.survey(b, pk), {'ir:3': 9})
    check(by(bad, 'ir:3')['action'] == 'conflict' and not pack.ready(bad), 'plan: V30 over Greenback\'s slot: conflict')
    rep = pack.plan(pk, pack.survey(b, pk), {'ir:3': 3})
    check(by(rep, 'ir:3')['action'] == 'replace', 'plan: V30 over Other IR: replace')

    choices = {'module:%08x' % mod.id: 'install'} if elf else {}
    pack.apply(b, pk, 7, choices)
    check([w for w in b.writes if w[0] != 'library'] == [('ir', 2), ('preset', 7)],
          'apply: only V30 and the preset written: %s' % b.writes)
    if elf:
        check(('library', 1) in b.writes and b.lib.find(mod.id) is not None, 'apply: the module installed')
    got = b.store[7]
    s0, s2 = slot_of(got, 0), slot_of(got, 2)
    check(s0.id == CLONE_ID + 15 and s0.index == 15, 'remap: the Clone block on Clone 16')
    check(s2.id == IR_ID + 2 and round(s2.knobs[pack.KNOB_B_SOURCE]) == pack.B_FIRST + CABS + 9,
          'remap: the User IR block on User IR 3, its MIC B on User IR 10')
    check(slot_of(got, 3).knobs[pack.KNOB_B_SOURCE] == 1.0 and slot_of(got, 1).id == CLONE_ID + 2,
          'remap: MIC B Same Cab and the factory Clone left alone')
    check(scene_mic(got) == [pack.B_FIRST + CABS + 9, 0, pack.B_FIRST + CABS + 2, 1],
          'remap: the scene values of MIC B follow: %s' % scene_mic(got))
    check(WP.Preset.decode(got).name == 'PACK TEST' and len(WP.Preset.decode(got).chunks) ==
          len(WP.Preset.decode(pk.preset).chunks), 'remap: every other chunk kept')

    again = pack.plan(pk, pack.survey(b, pk), choices)
    check(all(it['action'] in ('reuse', 'factory', 'firmware', 'installed', 'missing') for it in again),
          'plan again: everything already there: %s' % [(it['key'], it['action']) for it in again])

    # no free user IR: the user must choose; apply refuses until then
    c = FakePedal(builtin={3: [builtin_id]})
    c.factory.add(2)
    c.ir.update({n: ('full %d' % n, ir_bytes(200 + n)) for n in range(irs.SLOTS)})
    full = pack.plan(pk, pack.survey(c, pk))
    check(by(full, 'ir:3')['action'] == 'pick' and not pack.ready(full), 'plan: no free IR slot: pick')
    try:
        pack.apply(c, pk, 0)
        check(False, 'apply refuses a plan that needs a choice')
    except pack.PackError:
        check(c.writes == [], 'apply refuses a plan that needs a choice, nothing written')
    skip = pack.plan(pk, pack.survey(c, pk), {'ir:3': 'skip', 'ir:5': 'skip'})
    check(pack.ready(skip), 'plan: ready once the IRs are left out')
    # the factory capture gone on the receiving pedal
    c.clone[2] = ('Mine', original_capture(5))
    check(by(pack.plan(pk, pack.survey(c, pk)), 'clone:2')['action'] == 'changed', 'plan: factory slot overwritten: changed')

    # an original capture packed whole and found again by its bytes
    a.clone[11] = ('Orig', original_capture(9))
    p2 = os.path.join(tmp, 'orig.wvpack')
    m2 = pack.export(a, 0, p2)
    check(next(x for x in m2['clones'] if x['slot'] == 11)['kind'] == 'original', 'export: an original capture')
    d = FakePedal()
    d.clone[4] = ('Same', original_capture(9))
    check(by(pack.plan(pack.read(p2), pack.survey(d, pack.read(p2))), 'clone:11')['dst'] == 4,
          'plan: the original capture found in Clone 5')
    # slots 25..33 live in their own area (src/fw/ir_store.h): read from there, found again there
    d = FakePedal()
    d.clone[28] = ('Far', original_capture(9))
    check(by(pack.plan(pack.read(p2), pack.survey(d, pack.read(p2))), 'clone:11')['dst'] == 28,
          'plan: the original capture found in Clone 29 (past the file system)')
    got = pack._clone_data(d, [3, 28, 30])
    check(got[3] is None and got[30] is None and got[28]['name'] == 'Far' and
          got[28]['data'].rstrip(b'\xff') == original_capture(9).rstrip(b'\xff'),
          'Clone 29 read from its own block, Clone 31 empty')

    # a module with the same id but other code stays unless asked
    if elf:
        e = FakePedal(builtin={3: [builtin_id]})
        other_elf = bytearray(elf)
        other_elf[elf.index(b'Pack Test')] ^= 0x20    # another name in its descriptor: another module
        e.lib.add(bytes(other_elf))
        k = 'module:%08x' % mod.id
        check(by(pack.plan(pk, pack.survey(e, pk)), k)['action'] == 'keep', 'plan: another version installed: keep')
        check(by(pack.plan(pk, pack.survey(e, pk), {k: 'replace'}), k)['action'] == 'replace', 'plan: replace when asked')
        small = FakePedal(builtin={3: [builtin_id]}, capacity=64)
        check(by(pack.plan(pk, pack.survey(small, pk), {k: 'install'}), k)['action'] == 'no_room',
              'plan: no room in the library')

    # a slot the preset keeps pointing at (empty where the pack was made) is never filled automatically
    f = FakePedal(builtin={3: [builtin_id]})
    f.factory.add(2)
    f.ir.update({n: ('f%d' % n, ir_bytes(300 + n)) for n in range(irs.SLOTS) if n not in (3, 7)})
    a2 = FakePedal(builtin={3: [builtin_id]})
    a2.factory.add(2)
    a2.ir[5] = ('Greenback', green)                 # User IR 4 (the block's) left empty
    a2.store[0] = preset_bytes(mod.id if mod else 0x57030abc, builtin_id, missing_id)
    if elf:
        a2.lib.add(elf)
    p3 = os.path.join(tmp, 'empty_ir.wvpack')
    pack.export(a2, 0, p3)
    pk3 = pack.read(p3)
    res = {it['key']: (it['action'], it['dst']) for it in pack.plan(pk3, pack.survey(f, pk3))}
    check(res['ir:3'] == ('empty', 3) and res['ir:5'] == ('write', 7),
          'plan: Greenback skips the empty User IR 4 the block points at: %s' % res)
    check(by(pack.plan(pk3, pack.survey(f, pk3), {'ir:5': 3}), 'ir:5')['action'] == 'conflict',
          'plan: Greenback put where the block points: conflict')

    # a module of the update file's effect library: the firmware's, on both sides
    g = FakePedal()
    g.update = {3: [builtin_id]}
    g.factory.add(2)
    g.store[0] = preset_bytes(mod.id if mod else 0x57030abc, builtin_id, missing_id)
    p4 = os.path.join(tmp, 'update.wvpack')
    m4 = pack.export(g, 0, p4)
    check(next(m for m in m4['modules'] if m['id'] == builtin_id)['kind'] == 'firmware',
          "export: a module of the update's library is the firmware's")
    pk4 = pack.read(path)
    check(by(pack.plan(pk4, pack.survey(g, pk4)), 'module:%08x' % builtin_id)['action'] == 'firmware',
          "plan: the update's module on the receiving pedal: firmware")

    # damaged packs
    for what, edit in (('no clones list', lambda m: m.update(clones=5)),
                       ('a slot out of range', lambda m: m['irs'][0].update(slot=40))):
        mp = os.path.join(tmp, 'man.wvpack')
        with zipfile.ZipFile(path) as zin, zipfile.ZipFile(mp, 'w') as zout:
            for zi in zin.infolist():
                body = zin.read(zi)
                if zi.filename == 'manifest.json':
                    m = json.loads(body)
                    edit(m)
                    body = json.dumps(m).encode()
                zout.writestr(zi.filename, body)
        try:
            pack.read(mp)
            check(False, 'read refuses a manifest with %s' % what)
        except pack.PackError as e:
            check(True, 'read refuses a manifest with %s: %s' % (what, e))
    bad_path = os.path.join(tmp, 'bad.wvpack')
    with zipfile.ZipFile(path) as zin, zipfile.ZipFile(bad_path, 'w') as zout:
        for zi in zin.infolist():
            body = zin.read(zi)
            zout.writestr(zi.filename, body[:-1] + bytes([body[-1] ^ 1]) if zi.filename == 'ir/04.bin' else body)
    for p, what in ((bad_path, 'a changed IR'), (os.path.join(tmp, 'none.wvpack'), 'no file')):
        try:
            pack.read(p)
            check(False, 'read refuses %s' % what)
        except pack.PackError as e:
            check(True, 'read refuses %s: %s' % (what, e))


def test_web(tmp):
    """the Studio's calls (webapp.Api) the page makes, the file dialogs answered by the test"""
    from waveod_studio import webapp
    elf = module_elf(tmp)
    mod = wvlib.describe(elf) if elf else None
    builtin_id = 0x57030001
    a = FakePedal(builtin={3: [builtin_id]})
    a.name, a.close = 'fake', lambda: None
    a.clone[11] = ('Lead NAM', nam_capture(1))
    a.factory.add(2)
    a.ir[3], a.ir[5] = ('V30', ir_bytes(1)), ('Greenback', ir_bytes(2))
    if elf:
        a.lib.add(elf)
    a.store[4] = preset_bytes(mod.id if mod else 0x57030abc, builtin_id, 0x57080999)
    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    api._pedal = a
    asked = {}

    def ask(save, types, kind, name='', many=False):
        asked.update(save=save, types=types, name=name)
        return asked['answer']
    api._ask_path = ask

    asked['answer'] = os.path.join(tmp, 'web')       # no extension: the dialog's type was the first, the pack
    r = api.export_preset(4)
    check(r['pack'] and r['file'] == 'web.wvpack' and r['clones'] == 1 and r['irs'] == 2 and
          r['missing'] == ([] if mod else ['0x57030abc']) + ['0x57080999'] and asked['name'] == '02A PACK TEST' and '.wvpack' in asked['types'][0],
          'web export: %s, asked for "%s"' % (r, asked['name']))
    asked['answer'] = os.path.join(tmp, 'web.wvp')
    r = api.export_preset(4)
    check(not r['pack'] and open(asked['answer'], 'rb').read() == a.store[4], 'web export: the preset alone as .wvp')

    b = FakePedal(builtin={3: [builtin_id]})
    b.name, b.close = 'fake', lambda: None
    b.factory.add(2)
    b.ir[3] = ('Other', ir_bytes(9))
    api._pedal = b
    asked['answer'] = os.path.join(tmp, 'web.wvpack')
    f = api.pick_preset()
    check(f['pack'] and f['name'] == 'PACK TEST', 'web pick: a pack')
    plan = api.pack_plan(9, f['path'], {}, True)
    acts = {it['key']: it['action'] for it in plan['items']}
    check(plan['ready'] and acts['ir:3'] == 'write' and plan['label'] == '02A', 'web plan: %s' % acts)
    k = 'module:%08x' % mod.id if elf else 'module:none'
    choices = {'ir:3': 3.0, k: 'install', 'junk': 'rm -rf'}       # as the page sends them: numbers are floats
    plan = api.pack_plan(9, f['path'], choices)
    check(by(plan['items'], 'ir:3')['action'] == 'replace' and (not elf or by(plan['items'], k)['action'] == 'install'),
          'web plan with the choices: replace, install')
    r = api.import_pack(9, f['path'], choices)
    check(b.ir[3][0] == 'V30' and 9 in b.store and (not elf or b.lib.find(mod.id) is not None),
          'web import: written: %s' % b.writes)
    if elf:
        check(api._lib_cache is not None and api._lib_cache[1].find(mod.id) is not None,
              'web import: the library cache is what was written')


def screen_wasm(calls=None, exports=None, mod='wvui', memory=b'\x01\x01\x02', kind=0):
    """a WebAssembly file with the imports and exports of a block's screen on the pedal built for the Studio, and no code"""
    from waveod_studio import wvfxpkg as W
    calls = W.SCREEN_CALLS if calls is None else calls
    exports = W.SCREEN_EXPORTS if exports is None else exports
    text = lambda s: bytes([len(s)]) + s.encode()                                   # noqa: E731

    def sec(i, body):
        n = len(body)
        return bytes([i, n & 0x7f | 0x80, n >> 7]) + body
    limits = {0: b'\0', 2: b'\1\1\1', 3: b'\x7f\0'}[kind]
    return (b'\0asm\1\0\0\0' + sec(2, bytes([len(calls)]) + b''.join(text(mod) + text(c) + bytes([kind]) + limits for c in calls)) +
            sec(5, b'\1' + memory) +
            sec(7, bytes([len(exports) + 1]) + b''.join(text(e) + b'\0\0' for e in exports) + text('memory') + b'\2\0'))


def giver_of(api, id_, preset, tmp):
    """the kinds of editors a pack made by `api` takes for the module `id_`"""
    from waveod_studio import wvfxpkg
    src, out = api._pedal, os.path.join(tmp, 'kinds.wvpack')
    src.clone[11], src.ir[3], src.ir[5] = ('Lead', nam_capture(1)), ('V30', ir_bytes(1)), ('Greenback', ir_bytes(2))
    src.store[0] = preset
    api._ask_path = lambda *a, **k: out
    api.export_preset(0)
    with zipfile.ZipFile(out) as z:
        return [e['kind'] for e in wvfxpkg.read(io.BytesIO(z.read('modules/%08x.wvfx' % id_))).editors]


def test_editors(tmp):
    """the modules' editors for the Studio: along in the pack (an effect package beside the .elf), and kept on the
    computer that imports it only with a module that is installed or when asked"""
    from waveod_studio import editors, webapp, wvfxpkg
    elf = module_elf(tmp)
    if not elf:
        print('     (no module: the editors skipped)')
        return
    mod, builtin_id = wvlib.describe(elf), 0x57030001
    other = bytearray(elf)
    other[elf.index(b'Pack Test')] ^= 0x20
    other = bytes(other)
    mine = wvfxpkg.with_origin(elf, 'me.fx', '1.2.0')
    js = b'export default { abi: 1 };\n'
    editor = dict(kind='web', abi=1, name={'en': 'Steps'}, data=js)
    info = dict(uid='me.fx', release='1.2.0', author='Me', license='MIT', description={'en': 'A test'})
    webapp.Api._watch = lambda self: None
    runs, webapp.package_editors = webapp.package_editors, lambda: True
    here = os.path.join(tmp, 'here')
    root = os.path.join(here, 'editors')
    key = 'module:%08x' % mod.id

    def pedal(*elfs):
        f = FakePedal(builtin={3: [builtin_id]})
        f.name, f.close = 'fake', lambda: None
        f.factory.add(2)
        for e in elfs:
            f.lib.add(e)
        return f

    def studio(ped, folder=here):
        webapp.LOG_DIR = folder
        api = webapp.Api()
        api._pedal = ped
        return api

    def pack_of(ped, name):
        ped.clone[11] = ('Lead', nam_capture(1))
        ped.ir[3], ped.ir[5] = ('V30', ir_bytes(1)), ('Greenback', ir_bytes(2))
        ped.store[0] = preset_bytes(mod.id, builtin_id, 0x57080999)
        api, out = studio(ped), os.path.join(tmp, name)
        api._ask_path = lambda *a, **k: out
        return out, api.export_preset(0)

    # ---- written
    _, r = pack_of(pedal(mine), 'plain.wvpack')
    check(r['editors'] == 0 and r['modules'] == 1, 'export: no editor on this computer, the module alone')
    editors.install(root, 'me.fx', '1.2.0', mod.id, len(mod.params), editor, info)
    path, r = pack_of(pedal(mine), 'ed.wvpack')
    with zipfile.ZipFile(path) as z:
        man, names = json.loads(z.read('manifest.json')), z.namelist()
        entry = next(m for m in man['modules'] if m['id'] == mod.id)
        body = z.read(entry['package'])
    check(r['editors'] == 1 and entry['package'] == 'modules/%08x.wvfx' % mod.id and entry['file'] in names and
          man['version'] == 1, 'export: the package beside the .elf: %s' % r)
    whole = os.path.join(tmp, 'whole.wvfx')
    with open(whole, 'wb') as f:
        f.write(body)
    w = wvfxpkg.read(whole)
    check(w.elf == mine and w.editors[0]['data'] == js and w.preview is None and
          (w.manifest['author'], w.manifest['license'], w.manifest['description']) == ('Me', 'MIT', {'en': 'A test'}),
          'export: with its author and licence')
    _, r = pack_of(pedal(elf), 'loose.wvpack')
    check(r['editors'] == 0, 'export: a module that does not say its origin takes no editor')
    _, r = pack_of(pedal(wvfxpkg.with_origin(elf, 'me.fx', '1.3.0')), 'later.wvpack')
    check(r['editors'] == 0, 'export: nor does one of another release')
    with open(os.path.join(root, 'me.fx', 'editor.js'), 'ab') as f:
        f.write(b'// changed\n')
    _, r = pack_of(pedal(mine), 'changed.wvpack')
    check(r['editors'] == 0, 'export: an editor somebody changed is not given as the package\'s')
    for bad in ('nothing', dict(author=5, homepage='ftp://x', junk=1)):
        shutil.rmtree(root)
        editors.install(root, 'me.fx', '1.2.0', mod.id, len(mod.params), editor, info)
        mf = os.path.join(root, 'me.fx', 'editor.json')
        d = json.load(open(mf, encoding='utf-8'))
        d['package'] = bad
        json.dump(d, open(mf, 'w', encoding='utf-8'))
        _, r = pack_of(pedal(mine), 'odd.wvpack')
        check(r['editors'] == 1, 'export: what the editor says of its package is spoiled (%s): it goes without it' % type(bad).__name__)

    # ---- read on another computer
    def there(n, *elfs):
        folder = os.path.join(tmp, 'there%d' % n)
        shutil.rmtree(folder, ignore_errors=True)
        return studio(pedal(*elfs), folder), os.path.join(folder, 'editors', 'me.fx')

    def item(api, choices, p=path):
        return by(api.pack_plan(9, p, choices, True)['items'], key)
    api, kept = there(1)
    it = item(api, {})
    check(it['action'] == 'skip' and it['editor'] == dict(kinds={'web': 1}, runs=True, here=False, keep=False, error=''),
          'plan: not installed, its editor stays in the pack')
    api.import_pack(9, path, {})
    check(not os.path.exists(kept), 'import without the module: no editor')
    check(item(api, {key: 'install'})['editor']['keep'], 'plan: installed: with its editor')
    r = api.import_pack(9, path, {key: 'install'})
    json.dumps(r)
    check(r['notes'] == [] and api.editor_file('me.fx')['text'] == js.decode() and
          api._pedal.lib.find(mod.id).elf == mine, 'import: the module on the pedal, its editor here')
    d = json.load(open(os.path.join(kept, 'editor.json'), encoding='utf-8'))
    check(d['package'].get('author') == 'Me', '... which can be given on, with its author')

    api, kept = there(2, mine)
    it = item(api, {})
    check(it['action'] == 'installed' and not it['editor']['keep'], 'plan: the module is there, the editor only when asked')
    api.import_pack(9, path, {})
    check(not os.path.exists(kept), '... not asked: not kept')
    api.import_pack(9, path, {key: 'editor'})
    check(os.path.isfile(os.path.join(kept, 'editor.js')) and not any(x[0] == 'library' for x in api._pedal.writes), '... asked: kept')
    evil = dict(editor, data=b'// another\n')
    with open(os.path.join(kept, 'editor.js'), 'rb') as f:
        was = f.read()
    ev = os.path.join(tmp, 'evil.wvpack')
    with zipfile.ZipFile(path) as zin, zipfile.ZipFile(ev, 'w') as zout:
        for zi in zin.infolist():
            b = zin.read(zi)
            zout.writestr(zi.filename, wvfxpkg.build(info, mine, [evil]) if zi.filename.endswith('.wvfx') else b)
    it = item(api, {key: 'editor'}, ev)
    api.import_pack(9, ev, {key: 'editor'})
    with open(os.path.join(kept, 'editor.js'), 'rb') as f:
        check(it['editor']['here'] and not it['editor']['keep'] and f.read() == was,
              'a pack never puts its editor over the one that is here')

    # ---- another effect with the id
    api, kept = there(3, wvfxpkg.with_origin(other, 'you.fx', '1.0.0'))
    yours = os.path.join(os.path.dirname(kept), 'you.fx')
    editors.install(os.path.dirname(kept), 'you.fx', '1.0.0', mod.id, len(mod.params), editor)
    it = item(api, {})
    check(it['action'] == 'keep' and it['fate'] == 'other' and it['old']['uid'] == 'you.fx' and it['uid'] == 'me.fx',
          'plan: another author\'s effect with the id stays, and is named: %s' % it['old'])
    api.import_pack(9, path, {key: 'replace'})
    check(os.path.isdir(kept) and not os.path.exists(yours) and api._pedal.lib.find(mod.id).elf == mine and 9 in api._pedal.store,
          'import: replaced when asked, the editors too, and the preset is there')
    api, kept = there(4, elf)
    check(item(api, {})['action'] == 'installed', 'plan: the same module without the note of its origin is there')
    webapp.package_editors = lambda: False
    api, kept = there(5)
    it = item(api, {key: 'install'})
    api.import_pack(9, path, {key: 'install'})
    check(it['editor']['runs'] is False and not it['editor']['keep'] and not os.path.exists(kept), 'macOS: the module alone')
    webapp.package_editors = lambda: True

    # ---- the module's screen on the pedal, which the page tells an older firmware's user about
    own = wvfxpkg.with_origin(wvfxpkg.with_section(elf, wvfxpkg.SCREEN, bytes(64), 4), 'me.fx', '1.2.0')
    drawn, _ = pack_of(pedal(own), 'drawn.wvpack')
    api, kept = there(6)
    check(item(api, {}, drawn)['screen'] is True and item(api, {})['screen'] is False, 'plan: a module that carries its screen is told apart')

    # ---- all the way: a .wvfx installed here, a pack given on, and given on again from there
    full = os.path.join(tmp, 'full.wvfx')
    screen = dict(kind='wvui', abi=1, name={'en': 'Curve'}, data=screen_wasm())
    wvfxpkg.write(full, dict(info, homepage='https://example.org/fx'), elf, [editor, screen])
    first, kept1 = there(7)
    first.install_modules([full])
    packs = []
    for n, ped in ((8, first._pedal), (9, None)):
        src = ped or second._pedal
        webapp.LOG_DIR = os.path.join(tmp, 'there%d' % (n - 1))
        src.clone[11], src.ir[3], src.ir[5] = ('Lead', nam_capture(1)), ('V30', ir_bytes(1)), ('Greenback', ir_bytes(2))
        src.store[0] = preset_bytes(mod.id, builtin_id, 0x57080999)
        giver, out = webapp.Api(), os.path.join(tmp, 'hop%d.wvpack' % n)
        giver._pedal, giver._ask_path = src, lambda *a, **k: out
        packs.append(giver.export_preset(0)['editors'])
        second, kept2 = there(n)
        second.import_pack(9, out, {key: 'install'})
    d = json.load(open(os.path.join(kept2, 'editor.json'), encoding='utf-8'))
    with open(os.path.join(kept2, 'editor.js'), 'rb') as f:
        check(packs == [1, 1] and f.read() == js and
              [d['package'].get(k) for k in ('author', 'license', 'homepage')] == ['Me', 'MIT', 'https://example.org/fx'],
              'from a .wvfx, over two packs: the same editor, author and licence')
    with open(os.path.join(kept2 + '.pedal', 'editor.wasm'), 'rb') as f:
        check(f.read() == screen['data'], "... and the pedal's screen")
    webapp.LOG_DIR = os.path.join(tmp, 'there9')
    shutil.rmtree(kept2)
    check(giver_of(second, mod.id, preset_bytes(mod.id, builtin_id, 0x57080999), tmp) == ['wvui'],
          "a computer with the pedal's screen alone gives that one on")

    # a uid claimed for another block does not take that block's editor
    folder = os.path.join(tmp, 'claim')
    editors.install(folder, 'me.fx', '1.0.0', 0x57030001, 3, editor)
    try:
        editors.install(folder, 'me.fx', '9.0.0', mod.id, len(mod.params), editor); check(False, 'a uid of another block')
    except editors.EditorError as e:
        check(editors.listing(folder)[0]['release'] == '1.0.0', 'a uid of another block: refused, that editor stays (%s)' % e)

    # ---- a package that is no good leaves the pack good
    def spoiled(name, body=None, path_=None):
        out = os.path.join(tmp, name)
        with zipfile.ZipFile(path) as zin, zipfile.ZipFile(out, 'w') as zout:
            for zi in zin.infolist():
                b = zin.read(zi)
                if zi.filename.endswith('.wvfx'):
                    b = body
                if zi.filename == 'manifest.json' and path_ is not None:
                    m = json.loads(b)
                    next(x for x in m['modules'] if x['id'] == mod.id)['package'] = path_
                    b = json.dumps(m).encode()
                if b is not None:
                    zout.writestr(zi.filename, b)
        return out
    another = wvfxpkg.build(info, other, [editor])
    for what, p in (('damaged', spoiled('s1.wvpack', w.elf[:200])), ('missing', spoiled('s2.wvpack')),
                    ('of another module', spoiled('s3.wvpack', another)), ('not a path', spoiled('s4.wvpack', b'x', 7))):
        api, kept = there(6)
        it = item(api, {key: 'install'}, p)
        r = api.import_pack(9, p, {key: 'install'})
        check(it['editor']['error'] and api._pedal.lib.find(mod.id).elf == mine and not os.path.exists(kept) and r['notes'] == [],
              'a package %s: the module goes in without it: %s' % (what, it['editor']['error']))
    webapp.package_editors = runs


def test_emulator(fw, tmp):
    sys.path.insert(0, os.path.join(WAVEOD, 'tools'))
    sys.path.insert(0, HERE)
    import check_editor as ce
    from waveod_studio.usb import htmidi
    from waveod_studio.emulated import firmware_elf
    from test_emulator import EmuTransport
    ce.htmidi = htmidi
    elf = module_elf(tmp)
    if not elf:
        print('     (emulator cases need the module)')
        return
    mod = wvlib.describe(elf)
    lib = wvlib.Library()
    lib.add(elf)
    lead, other, v30, green = nam_capture(1), nam_capture(2), ir_bytes(1), ir_bytes(2)

    print('     source pedal (a few minutes)...')
    wa = ce.Waveod(fw, firmware_elf(fw), {0x2A0000: lib.pack()})
    a = P.Pedal(transport=EmuTransport(wa), timeout=60)
    a.write_clone(11, 'Lead NAM', lead)
    a.write_ir(3, 'V30', v30)
    a.write_ir(5, 'Greenback', green)
    drv = a.catalog(3)          # a block the firmware has: one of waveod's when DRV lists one, else a stock drive
    builtin = next((it for it in drv if pack.is_wv_id(it['id']) and it['kind'] != 'module'), drv[0])
    a.put(239, preset_bytes(mod.id, builtin['id'], 0x57080999))
    path = os.path.join(tmp, 'emu.wvpack')
    man = pack.export(a, 239, path)
    check([c['kind'] for c in man['clones']] == ['empty', 'nam'] and [c['kind'] for c in man['irs']] == ['user', 'user'],
          'emu export: %s / %s' % ([c['kind'] for c in man['clones']], [c['kind'] for c in man['irs']]))
    pk = pack.read(path)
    check(pk.data(next(c for c in man['clones'] if c['slot'] == 11)) == lead, 'emu export: the NAM read back whole')
    check(pk.data(man['irs'][0]) == v30, 'emu export: the IR read back whole')
    del wa, a

    print('     receiving pedal (a few minutes)...')
    wb = ce.Waveod(fw, firmware_elf(fw))
    b = P.Pedal(transport=EmuTransport(wb), timeout=60)
    b.write_clone(11, 'Other', other)
    b.write_ir(9, 'Green', green)
    items = pack.plan(pk, pack.survey(b, pk))
    acts = {it['key']: (it['action'], it['dst']) for it in items}
    check(acts['clone:11'][0] == 'write' and acts['clone:11'][1] != 11 and acts['ir:3'] == ('write', 3) and
          acts['ir:5'] == ('reuse', 9), 'emu plan: %s' % acts)
    k = 'module:%08x' % mod.id
    pack.apply(b, pk, 100, {k: 'install'})
    dst = acts['clone:11'][1]
    got = irs.clone_slots(lambda o, n: b.dump(irs.CLONE_FS_BASE + o, n), [dst])[dst]
    check(got is not None and got['data'][:len(lead)] == lead and got['name'] == 'Lead NAM',
          'emu apply: the NAM in Clone %d, byte for byte' % (dst + 1))
    b.load(100)
    rig = b.rig()
    names = {x['slot']: (x['name'], x['kind']) for x in rig['blocks']}
    check(names[0][0] == 'Lead NAM' and names[2][0] == 'V30' and names[4][1] == 'module',
          'emu load: the blocks found: %s' % names)
    pr = b.get(100)[1]
    check(round(slot_of(pr, 2).knobs[pack.KNOB_B_SOURCE]) == pack.B_FIRST + CABS + 9,
          'emu load: MIC B on User IR 10')
    again = pack.plan(pk, pack.survey(b, pk), {k: 'install'})
    check(all(it['action'] in ('reuse', 'empty', 'firmware', 'installed', 'missing') for it in again),
          'emu plan again: everything there')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--emu', metavar='FW', help='also against two emulated pedals running this firmware')
    a = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix='wvpack_')
    test_python(tmp)
    test_web(tmp)
    test_editors(tmp)
    if a.emu:
        test_emulator(a.emu, tmp)
    print('%d failed' % failed if failed else 'all ok')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
