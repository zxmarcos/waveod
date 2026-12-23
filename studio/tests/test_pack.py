"""Preset packs (waveod_studio/pack.py): export, reading, the import plan, the preset's references changed to the
slots chosen, and the import itself.

    python tests/test_pack.py                        against a pedal made of Python (fast)
    python tests/test_pack.py --emu WAVEOD.bin       also two emulated pedals: one exports, the other imports

The effect module comes from tools/wvfx.py (new + build: needs the Arm Toolchain for Embedded); without it the
module cases are left out.
"""
import argparse
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
WAVEOD = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio import irs, nam, pack, tcap, wvlib   # noqa: E402
from waveod_studio import protocol as P                 # noqa: E402
from waveod_studio import wvpreset as WP                # noqa: E402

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


def tcap_record(seed=1, name='MY AMP', mode=tcap.STOMP):
    """a tone capture's 1184-byte record (tcap.pack), as the bank keeps it"""
    x = [math.exp(-k / 40.0) * math.cos(k * 0.35 + seed * 0.01) for k in range(tcap.TAPS)]
    top = max(abs(v) for v in x)
    taps = [int(round(v / top * 0.99 * 32767)) for v in x]
    return tcap.pack(dict(name=name, mode=mode, source_id=0x12345 + seed, source_name='Plexi 1987', level_db=-2.5,
                          max_boost_db=6.0, max_cut_db=-4.0, sample_rate=44100, source_on=1,
                          source_knobs=[float(k) for k in range(tcap.KNOBS)], taps=taps))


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


def tcap_preset(tcap_slot=3, module_id=0x57030abc, builtin_id=0x57030001, blocks=(7,)):
    """the test preset with Clone blocks (`blocks`, preset slot numbers) that name tone capture bank slot
    `tcap_slot`: the id is the bank's 0x1E000000 + slot and the index its place in the Clone menu's catalog,
    20 + slot"""
    pr = WP.Preset.decode(preset_bytes(module_id, builtin_id, 0x57080999))
    b = pr.chunk(WP.MAIN)
    head = struct.unpack_from('<BbHBBB', b)
    order = [x if x < 128 else x - 256 for x in b[7:7 + WP.SLOTS]]
    order = [x for x in order if 0 <= x < WP.SLOTS] + list(blocks)
    pr.set_chunk(WP.MAIN, struct.pack('<BbHBBB', *head[:5], len(order)) +
                 bytes((o & 0xff) for o in order + [-1] * (WP.SLOTS - len(order))))
    for n in blocks:
        pr.chunks.append((WP.SLOT, struct.pack('<BBbhIB', n, 1, pack.MENU_CLONE, pack.TCAP_AT + tcap_slot,
                                               pack.TCAP_ID + tcap_slot, 15) + struct.pack('<15f', *([0.0] * 15))))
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
    def __init__(self, builtin=None, capacity=0x40000, protocol=27):
        self.store, self.clone, self.factory, self.ir = {}, {}, set(), {}
        self.lib, self.capacity, self.builtin = wvlib.Library(), capacity, dict(builtin or {})
        self.update = {}
        self.writes = []
        self.tcaps = {}                             # the tone capture bank: {slot: 1184-byte record}
        self.protocol = protocol

    def info(self):
        return dict(protocol=self.protocol, version='test')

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
            return [dict(index=k, id=CLONE_ID + k, kind='library', name='Clone %d' % (k + 1)) for k in range(20)]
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
        for n in range(20):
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
        if not irs.CLONE_FS_BASE <= off < irs.CLONE_FS_BASE + irs.CLONE_FS_SIZE:
            raise AssertionError('dump %#x' % off)
        img = clone_fs(self.clone)
        return img[off - irs.CLONE_FS_BASE:off - irs.CLONE_FS_BASE + n]

    def user_irs(self):
        return [dict(name=self.ir[n][0], data=self.ir[n][1]) if n in self.ir else None for n in range(irs.SLOTS)]

    def ir_names(self):
        return [self.ir[n][0] if n in self.ir else 'User IR %d' % (n + 1) for n in range(irs.SLOTS)]

    def library(self, progress=None):
        return wvlib.Library(list(self.lib.modules))

    def library_info(self):
        return dict(capacity=self.capacity, total=len(self.lib.pack()) if len(self.lib) else 0, crc=0, offset=0)

    def write_library(self, img):
        self.lib = wvlib.Library.parse(img)
        self.writes.append(('library', len(self.lib)))

    def write_clone(self, slot, name, data):
        self.clone[slot] = (name, bytes(data))
        self.writes.append(('clone', slot))

    def write_ir(self, slot, name, data):
        self.ir[slot] = (name, bytes(data))
        self.writes.append(('ir', slot))

    def tcap_list(self):
        """the 50 slots as protocol 27 lists them: used (magic, version and CRC pass), mode and name"""
        assert self.protocol >= pack.TCAP_PROTOCOL, 'the tone capture bank on a protocol %d pedal' % self.protocol
        out = []
        for n in range(tcap.SLOTS):
            rec = self.tcaps.get(n)
            ok = rec is not None and tcap.valid(rec)[0]
            name = rec[tcap.OFF_NAME:tcap.OFF_NAME + tcap.NAME_LEN].split(b'\0')[0].decode('latin-1') if ok else ''
            out.append(dict(slot=n, used=ok, mode=rec[tcap.OFF_MODE] if ok else 0, name=name))
        return out

    def tcap_read(self, slot):
        rec = self.tcaps.get(slot)
        return bytes(rec) if rec is not None and tcap.valid(rec)[0] else None

    def tcap_write(self, slot, record):
        assert tcap.valid(record)[0], 'the pedal refuses a record that does not pass its CRC'
        self.tcaps[slot] = bytes(record)
        self.writes.append(('tcap', slot))


def by(items, key):
    return next(it for it in items if it['key'] == key)


def slot_of(data, n):
    return next(s for s in WP.Preset.decode(data).slots() if s.slot == n)


def scene_mic(data):
    pr = WP.Preset.decode(data)
    return [round(v) for v in next(p['values'] for p in pr.scenes()['params'] if p['knob'] == pack.KNOB_B_SOURCE)]


# ---------------------------------------------------------------------- the cases
def pack_cases(tmp):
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

    # a module with the same id but other code stays unless asked
    if elf:
        e = FakePedal(builtin={3: [builtin_id]})
        other_elf = bytearray(elf)
        other_elf[-1] ^= 0xff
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


def rewrite(path, out, edit=None, files=None):
    """a copy of the pack at `path` with the manifest run through edit(m) and the members in files replaced or
    dropped (None)"""
    with zipfile.ZipFile(path) as z:
        parts = {zi.filename: z.read(zi) for zi in z.infolist()}
    if edit:
        m = json.loads(parts['manifest.json'])
        edit(m)
        parts['manifest.json'] = json.dumps(m).encode()
    for name, body in (files or {}).items():
        if body is None:
            parts.pop(name, None)
        else:
            parts[name] = body
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, body in parts.items():
            z.writestr(name, body)
    return out


def tcap_cases(tmp):
    """the tone captures a preset's Clone blocks name: packed as their own records, carried to the receiving
    pedal's bank, and the block's id and catalog index rewritten to the slot chosen"""
    rec, other = tcap_record(1), tcap_record(2)
    src = FakePedal()
    src.tcaps[3] = rec
    src.store[0] = tcap_preset(3)
    path = os.path.join(tmp, 'tcap.wvpack')
    man = pack.export(src, 0, path)
    item = man['tcaps'][0]
    check([(c['slot'], c['id'], c['kind']) for c in man['tcaps']] == [(3, pack.TCAP_ID + 3, 'tcap')],
          'export: the tone capture the Clone block names: %s' %
          [(c['slot'], '%#x' % c['id'], c['kind']) for c in man['tcaps']])
    check((item['name'], item['mode'], item['file'], item['size'], item['crc32'], item['used_by']) ==
          ('MY AMP', tcap.STOMP, 'tcap/04.bin', tcap.RECORD, zlib.crc32(rec), [7]),
          'export: its name, mode, file, size, CRC and the preset slot that uses it: %s' %
          {k: item[k] for k in ('name', 'mode', 'file', 'size', 'used_by')})
    with zipfile.ZipFile(path) as z:
        check('tcap/04.bin' in z.namelist() and z.read('tcap/04.bin') == rec,
              'export: tcap/04.bin holds the record as the bank keeps it')
    pk = pack.read(path)
    check(pk.data(pk.manifest['tcaps'][0]) == rec, 'read: the record byte for byte')

    # an empty receiving pedal: the record goes where it was, and the block follows it to the same bank slot
    b = FakePedal()
    items = pack.plan(pk, pack.survey(b, pk))
    it = by(items, 'tcap:3')
    check((it['action'], it['dst'], len(it['options'])) == ('write', 3, tcap.SLOTS),
          'plan: the record into tone capture slot 4: %s' % ((it['action'], it['dst'], len(it['options'])),))
    pack.apply(b, pk, 8)
    check(b.tcaps.get(3) == rec and ('tcap', 3) in b.writes, 'apply: the record written, byte for byte')
    s7 = slot_of(b.store[8], 7)
    check((s7.menu, s7.index, s7.id) == (pack.MENU_CLONE, pack.TCAP_AT + 3, pack.TCAP_ID + 3),
          'remap: the block names bank slot 4 (index %d, id %#x)' % (s7.index, s7.id))
    check(len(WP.Preset.decode(b.store[8]).chain()) == 8, 'remap: the chain keeps its 8 blocks')

    # the same record already in another slot: reused there, and the block rewritten to it
    c = FakePedal()
    c.tcaps[11], c.tcaps[3] = rec, other
    items = pack.plan(pk, pack.survey(c, pk))
    check((by(items, 'tcap:3')['action'], by(items, 'tcap:3')['dst']) == ('reuse', 11),
          'plan: the same bytes found in tone capture slot 12: reuse')
    pack.apply(c, pk, 1)
    s7 = slot_of(c.store[1], 7)
    check((s7.index, s7.id) == (pack.TCAP_AT + 11, pack.TCAP_ID + 11),
          'remap: the block follows the record to slot 12 (index %d, id %#x)' % (s7.index, s7.id))

    # another capture in that slot: the record goes to the first free one, the other stays
    d = FakePedal()
    d.tcaps[3] = other
    pack.apply(d, pk, 2)
    s7 = slot_of(d.store[2], 7)
    check(d.tcaps[0] == rec and d.tcaps[3] == other and (s7.index, s7.id) == (pack.TCAP_AT, pack.TCAP_ID),
          'apply: another capture stays in slot 4, the record goes to slot 1 and the block with it')

    # no free slot: the user chooses; apply refuses until then
    full = FakePedal()
    full.tcaps = {n: other for n in range(tcap.SLOTS)}
    p_full = pack.plan(pk, pack.survey(full, pk))
    check(by(p_full, 'tcap:3')['action'] == 'pick' and not pack.ready(p_full),
          'plan: no free tone capture slot: pick')
    try:
        pack.apply(full, pk, 0)
        check(False, 'apply refuses a bank with no free slot')
    except pack.PackError:
        check(full.writes == [] and full.tcaps[3] == other, 'apply refuses it, nothing written')
    check(by(pack.plan(pk, pack.survey(full, pk), {'tcap:3': 4}), 'tcap:3')['action'] == 'replace',
          'plan: the slot the user picks is replaced')
    check(by(pack.plan(pk, pack.survey(full, pk), {'tcap:3': 'skip'}), 'tcap:3')['action'] == 'skip' and
          pack.ready(pack.plan(pk, pack.survey(full, pk), {'tcap:3': 'skip'})), 'plan: leaving it out is ready')

    # a pedal whose firmware is older than protocol 27: no bank, and the import is refused — an older firmware
    # resolves the block's id to its first Clone capture, not to "missing"
    old = FakePedal(protocol=24)                    # its tcap_list would raise: the pack must not ask
    t_old = pack.survey(old, pk)
    check(t_old['tcaps'] is None, 'survey: no tone capture bank on a protocol 24 pedal')
    items = pack.plan(pk, t_old)
    check(by(items, 'tcap:3')['action'] == 'old_firmware' and not pack.ready(items),
          'plan: an older firmware has no bank: the import waits for the update (the block would play Clone 1)')
    try:
        pack.apply(old, pk, 4)
        check(False, 'apply refuses a tone capture on an older firmware')
    except pack.PackError:
        check(old.writes == [] and not old.store, 'apply refuses it, nothing written')

    # the same when the pack's entry is empty (the source pedal pointed at a bank slot with no record): the id alone
    # is a reference an older firmware resolves to Clone 1, so an empty entry blocks too
    empty_src = FakePedal()
    empty_src.store[0] = tcap_preset(3)
    p_empty = os.path.join(tmp, 'empty_tcap.wvpack')
    m_empty = pack.export(empty_src, 0, p_empty)
    check(m_empty['tcaps'][0]['kind'] == 'empty' and not m_empty['tcaps'][0].get('file'),
          'export: an empty bank slot the preset names is an empty entry, no file')
    pk_empty = pack.read(p_empty)
    items = pack.plan(pk_empty, pack.survey(old, pk_empty))
    check(by(items, 'tcap:3')['action'] == 'old_firmware' and not pack.ready(items),
          'plan: an empty entry on an older firmware blocks too (no record needed: the id would play Clone 1)')
    try:
        pack.apply(old, pk_empty, 4)
        check(False, 'apply refuses an empty tone capture entry on an older firmware')
    except pack.PackError:
        check(old.writes == [] and not old.store, 'apply refuses it, nothing written')

    # a record that does not read whole (the transfer refused it) is never packed
    broken = FakePedal()
    broken.tcaps[3] = rec
    broken.store[0] = tcap_preset(3)
    broken.tcap_read = lambda slot: None
    p_broken = os.path.join(tmp, 'broken_tcap.wvpack')
    m_broken = pack.export(broken, 0, p_broken)
    check(m_broken['tcaps'][0]['kind'] == 'missing' and not m_broken['tcaps'][0].get('file'),
          'export: a record that does not read whole is not packed')
    with zipfile.ZipFile(p_broken) as z:
        check(not any(n.startswith('tcap/') for n in z.namelist()), 'export: and no tcap file is in the zip')
    pk_broken = pack.read(p_broken)
    check(by(pack.plan(pk_broken, pack.survey(FakePedal(), pk_broken)), 'tcap:3')['action'] == 'missing',
          'plan: the block of the record that was not packed shows as missing')

    # a slot empty where the pack was made: named, not packed
    empty = FakePedal()
    empty.store[0] = tcap_preset(9)
    p_empty = os.path.join(tmp, 'empty_tcap.wvpack')
    m_empty = pack.export(empty, 0, p_empty)
    check(m_empty['tcaps'][0]['kind'] == 'empty' and not m_empty['tcaps'][0].get('file'),
          'export: a slot empty where the pack was made is named, not packed')

    # an older pedal as the pack's source: the bank cannot be read, so nothing is packed
    old_src = FakePedal(protocol=24)
    old_src.store[0] = tcap_preset(3)
    p_oldsrc = os.path.join(tmp, 'old_source.wvpack')
    m_oldsrc = pack.export(old_src, 0, p_oldsrc)
    check(m_oldsrc['tcaps'][0]['kind'] == 'missing' and not m_oldsrc['tcaps'][0].get('file'),
          'export: from a protocol 24 pedal the bank is not read')

    # damaged packs: a record that fails its magic/CRC, a manifest id that names no bank slot
    corrupt = rec[:-8] + b'\xde\xad\xbe\xef\x00\x00\x00\x08'
    p1 = rewrite(path, os.path.join(tmp, 'bad_record.wvpack'),
                 lambda m: m['tcaps'][0].update(crc32=zlib.crc32(corrupt)), {'tcap/04.bin': corrupt})
    p2 = rewrite(path, os.path.join(tmp, 'bad_tcap_id.wvpack'), lambda m: m['tcaps'][0].update(id=pack.TCAP_ID + 4))
    for p, what in ((p1, 'a tone capture whose CRC does not match'), (p2, 'a tone capture id of another slot')):
        try:
            pack.read(p)
            check(False, 'read refuses %s' % what)
        except pack.PackError as e:
            check(True, 'read refuses %s: %s' % (what, e))

    # a pack from before tone captures: no tcaps list, nothing to carry
    p_old = rewrite(path, os.path.join(tmp, 'no_tcaps.wvpack'), lambda m: m.pop('tcaps'),
                    {'tcap/04.bin': None})
    pk_old = pack.read(p_old)
    check(pk_old.manifest['tcaps'] == [] and
          not any(it['type'] == 'tcap' for it in pack.plan(pk_old, pack.survey(FakePedal(), pk_old))),
          'read: a pack without tcaps still reads, and brings no tone capture')

    # two Clone blocks naming the same capture: both are the manifest's used_by, both follow it
    two = FakePedal()
    two.tcaps[3] = rec
    two.store[0] = tcap_preset(3, blocks=(7, 10))
    p_two = os.path.join(tmp, 'two_blocks.wvpack')
    m_two = pack.export(two, 0, p_two)
    check(m_two['tcaps'][0]['used_by'] == [7, 10], 'export: two blocks naming one capture: used_by %s' %
          m_two['tcaps'][0]['used_by'])
    into = FakePedal()
    into.tcaps[9] = rec                             # the same bytes are already there: both blocks move to it
    pack.apply(into, pack.read(p_two), 3)
    s7, s10 = slot_of(into.store[3], 7), slot_of(into.store[3], 10)
    check((s7.id, s7.index) == (pack.TCAP_ID + 9, pack.TCAP_AT + 9) == (s10.id, s10.index),
          'remap: both blocks follow the capture to bank slot 10 (%#x / %d)' % (s7.id, s7.index))

    # a preset with a tone capture and its Clone file system blocks: each stays its own type
    mix = FakePedal()
    mix.clone[11] = ('Lead NAM', nam_capture(3))
    mix.factory.add(2)
    mix.tcaps[3] = rec
    mix.store[0] = tcap_preset(3)
    p_mix = os.path.join(tmp, 'mixed.wvpack')
    m_mix = pack.export(mix, 0, p_mix)
    check({(c['slot'], c['kind']) for c in m_mix['clones']} == {(11, 'nam'), (2, 'factory')} and
          [c['slot'] for c in m_mix['tcaps']] == [3],
          'export: a NAM and a factory Clone beside the capture: %s / %s' %
          ([(c['slot'], c['kind']) for c in m_mix['clones']], [(c['slot'], c['kind']) for c in m_mix['tcaps']]))
    with zipfile.ZipFile(p_mix) as z:
        check({'clone/12.bin', 'tcap/04.bin'} <= set(z.namelist()) and
              z.read('clone/12.bin') == nam_capture(3) and z.read('tcap/04.bin') == rec,
              'export: clone/12.bin and tcap/04.bin are apart, each byte for byte')

    # a short bank answer: a slot it does not mention is unknown, never empty and never offered as free
    short = FakePedal()
    short.tcaps = {n: other for n in range(6)}
    short.tcap_list = lambda: [dict(slot=n, used=True, mode=tcap.STOMP, name='S%d' % n) for n in range(6)]
    short.store[0] = tcap_preset(40)
    p_short = os.path.join(tmp, 'short_list.wvpack')
    m_short = pack.export(short, 0, p_short)
    check(m_short['tcaps'][0]['kind'] == 'missing' and not m_short['tcaps'][0].get('file'),
          'export: a slot the bank answer does not mention is missing, not empty')
    it = by(pack.plan(pk, pack.survey(short, pk)), 'tcap:3')
    check(it['action'] == 'pick' and all(o['used'] for o in it['options'] if o['slot'] >= 6),
          'plan: slots the bank answer omits are used, never free: %s' %
          [(o['slot'], o['used']) for o in it['options'] if o['slot'] >= 6][:3])


def web_cases(tmp):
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
          r['missing'] == ['0x57080999'] and asked['name'] == '02A PACK TEST' and '.wvpack' in asked['types'][0],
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

    # a preset with a tone capture: counted in the export, and its name is in the manifest's tcaps
    a.tcaps[3] = tcap_record(1)
    a.store[12] = tcap_preset(3, mod.id if mod else 0x57030abc)
    api._pedal = a
    asked['answer'] = os.path.join(tmp, 'web_tcap')
    r = api.export_preset(12)
    with zipfile.ZipFile(os.path.join(tmp, 'web_tcap.wvpack')) as z:
        m = json.loads(z.read('manifest.json'))
    check(r['tcaps'] == 1 and r['tcap_missing'] == [] and [c['slot'] for c in m['tcaps']] == [3],
          'web export: the tone capture counted and in the manifest: %s' % r)


def emulator_cases(fw, tmp):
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


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--emu', metavar='FW', help='also against two emulated pedals running this firmware')
    a = ap.parse_args(argv)
    tmp = tempfile.mkdtemp(prefix='wvpack_')
    pack_cases(tmp)
    tcap_cases(tmp)
    web_cases(tmp)
    if a.emu:
        emulator_cases(a.emu, tmp)
    print('%d failed' % failed if failed else 'all ok')
    return 1 if failed else 0


def test_pack():
    """pytest's way in (the repo's tests are scripts: python tests/test_pack.py)"""
    assert main([]) == 0


if __name__ == '__main__':
    sys.exit(main())
