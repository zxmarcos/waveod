"""waveod Studio against the real firmware running in the emulator (tools/emu.py through check_editor's
USB host): info, list, get / put, move, copy, load, describe and the control table, flash reads, backup and
restore, the latency test, the chain screen's state and live edits (protocol 8), the GLOBAL screen's settings (9), the scene menu's edits (10), the FX Loop / SND / RTN blocks.

    python tests/test_emulator.py WAVEOD.bin [--elf waveod.elf]
"""
import argparse
import struct
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
WAVEOD = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(WAVEOD, 'tools'))
sys.path.insert(0, HERE)

import check_editor as ce                           # noqa: E402
from waveod_studio.usb import htmidi                # noqa: E402
from waveod_studio import backup, controls, drums, i18n, wvpreset  # noqa: E402
import test_drums                                   # noqa: E402  (its MIDI file writer)
from waveod_studio import protocol as PR            # noqa: E402
from waveod_studio import favorites as FV           # noqa: E402
from waveod_studio.protocol import DESCRIBE, LAT_ROUTES, Pedal, PedalError  # noqa: E402

i18n.set_language('pt-BR')                          # the messages checked below are the Portuguese ones

ce.htmidi = htmidi
failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class EmuTransport:
    """send() / receive() of htmidi.Port over the emulated pedal's USB MIDI endpoints"""
    def __init__(self, w):
        self.w, self.stream = w, bytearray()

    def send(self, sysex):
        self.w.send(sysex)

    def receive(self):
        self.w.b.run_ms(5)
        while True:
            d = self.w.u.transfer_in(0x83)
            if d is None:
                break
            for i in range(0, len(d) - 3, 4):
                self.stream += d[i + 1:i + 1 + ce.CIN_LEN[d[i] & 0x0f]]
        out = []
        while 0xF7 in self.stream:
            e = self.stream.index(0xF7)
            s = self.stream.rfind(0xF0, 0, e)
            if s >= 0:
                out.append(bytes(self.stream[s:e + 1]))
            del self.stream[:e + 1]
        return out

    def wait(self, seconds):
        self.w.play(seconds)

    def latency_cable(self, route):
        self.w.latency_cable(route)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('fw')
    ap.add_argument('--elf', help='the firmware''s ELF (default: FW.elf beside it, else build/fw''s)')
    a = ap.parse_args()
    from waveod_studio.emulated import firmware_elf
    w = ce.Waveod(a.fw, a.elf or firmware_elf(a.fw))
    p = Pedal(transport=EmuTransport(w), timeout=60)

    info = p.info()
    check(info['presets'] == 240 and info['store']['sectors'] == 103, 'info: %s' % info)
    lst = p.presets()
    check(len(lst) == 240 and lst[0]['active'] and lst[0]['place'] == 1, 'list: 01A "%s" original' % lst[0]['name'])

    origin, data = p.get(0)
    pr = wvpreset.Preset.decode(data)
    check(pr.name == lst[0]['name'] and len(pr.chain()) > 0,
          'get 0: "%s", %d blocks, %s' % (pr.name, len(pr.chain()), pr.route_mode()))
    check(pr.encode() == data, 'the codec gives back the same bytes')

    pr.name = 'STUDIO 5'
    p.put(5, pr.encode())
    _, back = p.get(5)
    lst = p.presets()
    check(wvpreset.Preset.decode(back).name == 'STUDIO 5' and lst[5]['place'] == 0, 'put 5: now waveod\'s record')

    p.move(5, 9)
    lst = p.presets()
    check(lst[9]['name'] == 'STUDIO 5', 'move 5 -> 9')
    p.copy(9, 30)
    check(p.presets()[30]['name'] == 'STUDIO 5', 'copy 9 -> 30')
    p.load(9)
    check(p.info()['active'] == 9, 'load 9')
    _, edited = p.get(0xFFFF)
    check(wvpreset.Preset.decode(edited).name == 'STUDIO 5', 'the edited preset')

    # protocol 22: deleting a stored preset (its place empty), the one playing too; on free places (after the 120
    # factory presets), so that the presets counted below are the same
    if p.info()['protocol'] >= 22:
        a, b = 150, 151
        check(p.presets()[a]['origin'] == 2 and p.presets()[b]['origin'] == 2, 'erase: %d and %d are free' % (a, b))
        p.copy(9, a)
        p.copy(9, b)
        p.erase(a)
        lst = p.presets()
        check(lst[a]['place'] == 2 and lst[a]['origin'] == 2 and lst[b]['name'] == 'STUDIO 5' and lst[9]['active'],
              'erase %d: empty, %d and the active 9 stay' % (a, b))
        p.erase(a)
        check(p.presets()[a]['place'] == 2, 'erase %d again: nothing to do' % a)
        p.load(b)
        p.erase(b)
        info = p.info()
        origin, edited = p.get(0xFFFF)
        check(info['active'] == b and not info['modified'] and origin == 2 and wvpreset.Preset.decode(edited).name == '',
              'erase the active %d: it plays an empty preset (%s, origin %d)' % (b, info, origin))
        try:
            p.erase(240)
            check(False, 'erase 240 refused')
        except PedalError as e:
            check(True, 'erase 240 refused: %s' % e)
        p.load(9)

        # the Studio's Delete and Undo (webapp.Api.erase / undo_erase, their pedal calls on this one)
        from types import SimpleNamespace
        from waveod_studio import webapp
        api = SimpleNamespace(_erased=None, _call=lambda fn: fn(p))
        p.copy(9, a)
        _, stored = p.get(a)
        webapp.Api.erase(api, a)
        check(p.presets()[a]['origin'] == 2 and api._erased == (a, stored), 'Studio Delete: %d empty, its bytes kept' % a)
        webapp.Api.undo_erase(api, a)
        _, back = p.get(a)
        lst = p.presets()
        check(back == stored and lst[a]['place'] == 0 and lst[a]['name'] == 'STUDIO 5' and api._erased is None,
              'Studio Undo: %d back as it was stored, one of waveod\'s records' % a)
        try:
            webapp.Api.undo_erase(api, a)
            check(False, 'a second Undo refused')
        except PedalError as e:
            check(True, 'a second Undo refused: %s' % e)
        webapp.Api.erase(api, a)
        p.copy(9, a)
        try:
            webapp.Api.undo_erase(api, a)
            check(False, 'Undo over a place taken again refused')
        except PedalError as e:
            check(True, 'Undo over a place taken again refused: %s' % e)
        p.erase(a)
        # Delete and Undo on the preset that plays: Undo gives back what was heard, not only the list's line
        p.copy(9, a)
        p.load(a)
        webapp.Api.erase(api, a)
        webapp.Api.undo_erase(api, a)
        info = p.info()
        origin, edited = p.get(0xFFFF)
        check(info['active'] == a and not info['modified'] and origin != 2
              and wvpreset.Preset.decode(edited).name == 'STUDIO 5',
              'Studio Undo on the active %d: it plays the preset again (%s, origin %d)' % (a, info, origin))
        p.load(9)
        p.erase(a)
    else:
        check(False, 'protocol 22: erase')

    # scenes: stored by the pedal as given, the active one plays
    pr = wvpreset.Preset.decode(data)
    pr.name = 'CENAS'
    chain = pr.chain()
    sc = pr.scenes()
    first = chain[0].slot
    sc['scenes'][2]['on'][first] = not sc['scenes'][2]['on'][first]
    sc['scenes'][2]['name'] = 'SOLO'
    sc['params'] = [dict(slot=first, knob=0, values=[chain[0].knobs[0], 1.0, 2.0, chain[0].knobs[0]])]
    pr.set_scenes(sc)
    p.put(12, pr.encode())
    p.load(12)
    _, edited = p.get(0xFFFF)
    got = wvpreset.Preset.decode(edited).scenes()
    check(got['scenes'][2]['name'] == 'SOLO' and got['scenes'][2]['on'][first] != got['scenes'][0]['on'][first]
          and got['params'] == sc['params'], 'scenes kept by the pedal: %s' % got['params'])
    sc['active'] = 2
    want_on = sc['scenes'][2]['on'][first]
    sc['scenes'][0]['name'] = ''
    pr.set_scenes(sc)
    for t, b in pr.chunks:                          # the slots play scene 3: its blocks and values
        if t == wvpreset.SLOT and b[0] == first:
            s = bytearray(b)
            s[1] = int(want_on)
            s[10:14] = wvpreset.struct.pack('<f', 2.0)
            pr.chunks[pr.chunks.index((t, b))] = (t, bytes(s))
    p.put(13, pr.encode())
    p.load(13)
    _, edited = p.get(0xFFFF)
    e = wvpreset.Preset.decode(edited)
    slot = next(s for s in e.slots() if s.slot == first)
    check(e.scenes()['active'] == 2 and bool(slot.on) == want_on and slot.knobs[0] == 2.0,
          'loaded in scene 3: block %s, knob %g' % ('on' if slot.on else 'off', slot.knobs[0]))

    # the control table: described (converted from the original's fields), edited here, stored, loaded
    raw = p.request(DESCRIBE, struct.pack('<I', 0))
    table, blocks = p.describe(0)
    body = raw[11:11 + struct.unpack_from('<H', raw, 9)[0]]
    check(len(table.links) > 0 and table.encode() == body, 'describe 0: %d links, the codec gives back the bytes'
          % len(table.links))
    check(len(blocks) == len([s for s in pr.chain()]) and all(b.name and b.params for b in blocks),
          'describe 0: %s' % ', '.join('%s (%d)' % (b.name, len(b.params)) for b in blocks))
    texts = [controls.link_text(l, blocks) for l in table.links]
    check(all('?' not in t for t in texts), 'every link named: %s' % '; '.join(texts[:4]))
    t = table.copy()
    blk = blocks[0]
    cc = controls.Link(controls.MIDI_KEY + 20, controls.ALL)
    controls.set_param(cc, blk, blk.params[0])
    t.add(cc)
    out = controls.new_link(controls.A, controls.STOMP)
    controls.set_midi(out, False)
    out.arg, out.slot = 85, 2
    t.add(out)
    t.label[0], t.colour[0] = 'SOLO', 3
    pr = wvpreset.Preset.decode(data)
    pr.name = 'CONTROLES'
    pr.set_controls(t)
    p.put(14, pr.encode())
    back, _ = p.describe(14)
    check(back.encode() == t.encode(), 'controls stored as edited: %d links, "%s"' % (len(back.links), back.label[0]))
    p.load(14)
    back, _ = p.describe(0xFFFF)
    check(back.encode() == t.encode() and controls.link_text(back.links[-1], blocks) == 'MIDI CC 85 0 » 127 · CANAL 3',
          'the edited preset plays them: %s' % controls.link_text(back.links[-1], blocks))

    # the global control table: the factory one, the factory functions no longer in the preset; edited, stored
    # (a block link left out) and played by a preset without links on the key
    check(info['protocol'] >= 3, 'protocol %d: global controls' % info['protocol'])
    glob = p.global_controls()
    check(len(glob.links) > 20 and all(controls.global_ok(l) for l in glob.links),
          'global: %d links, functions and scenes' % len(glob.links))
    t0, blocks0 = p.describe(0)
    a_runs = controls.runs(t0, glob, controls.A, controls.PRESET)
    check(not t0.group(controls.A, controls.PRESET, 0) and a_runs and a_runs[0][1] and
          controls.link_text(a_runs[0][0], blocks0) == 'PRESET A', 'preset 0: A in preset mode = PRESET A (global)')
    g = glob.copy()
    for i in reversed(g.group(controls.BANK_UP, controls.PRESET, 0)):
        g.remove(i, controls.PRESET)
    tap = controls.Link(controls.BANK_UP, controls.PRESET, controls.PRESS, controls.FN, -1, 8)
    g.add(tap)
    want = g.copy()
    g.add(controls.Link(controls.D, controls.STOMP, controls.PRESS, controls.BLOCK, 0, 0))
    g.label[2] = want.label[2] = 'LOOP'
    p.set_global_controls(g)
    back = p.global_controls()
    check(back.encode() == want.encode(), 'global stored: %d links, the block link left out' % len(back.links))
    up = [x for x in controls.runs(t0, back, controls.BANK_UP, controls.PRESET) if x[0].when != controls.HOLD]
    check(len(up) == 1 and up[0] == (tap, True), 'preset 0: BANK+ in preset mode = %s (global)'
          % (controls.link_text(up[0][0], blocks0) if up else '-'))
    p.set_global_controls(glob)
    check(p.global_controls().encode() == glob.encode(), 'factory global table back')

    # protocol 13: the flash chip's id and status registers, read at start-up and never written
    if info['protocol'] >= 13:
        fs = p.flash_status()
        check(fs['jedec'] == 0xEF4017 and fs['sr'] == [0x00, 0x02, 0x60] and 'SR 00 02 60' in fs['diag'],
              'flash status: %s %s' % (fs['jedec'] and '%06X' % fs['jedec'], fs['sr']))
    else:
        check(False, 'protocol 13: the flash status')

    # MEUS RITMOS (protocol 7): a MIDI file converted, stored, listed, read back, played, emptied
    check(info['protocol'] >= 7, 'protocol %d: MEUS RITMOS' % info['protocol'])
    pat = drums.convert(test_drums.midi([[(0, b'\xFF\x51\x03\x07\xA1\x20')], test_drums.rock_bar(bars=2)]))
    rec = drums.record(pat, 'ROCK MIDI')
    p.drum_put(4, rec)
    d = p.drums()
    s = d['slots'][4]
    check(d['places'] == 20 and d['sounds'] == 13 and s and s['name'] == 'ROCK MIDI' and s['events'] == len(pat['events'])
          and s['bpm'] == 120 and not s['once'] and d['slots'][3] is None,
          'drums: place 5 "%s", %d events, %d BPM, %d sounds' % (s and s['name'], s and s['events'], s and s['bpm'],
                                                                  d['sounds']))
    check(p.drum_get(4) == rec and p.drum_get(3) == b'', 'drum get: the record back, an empty place empty')
    p.drum_play(4, True)
    d = p.drums()
    check(d['playing_place'] == 4 and d['playing'], 'drum play: place 5 playing')
    p.drum_put(4, drums.renamed(rec, 'NOVO NOME'))
    d = p.drums()
    check(d['slots'][4]['name'] == 'NOVO NOME' and d['playing_place'] == 4, 'rewritten while playing: still chosen')
    try:
        p.drum_put(5, rec[:-2])
        check(False, 'a cut record refused')
    except PedalError as x:
        check('inválido' in str(x), 'a cut record refused: %s' % x)
    try:
        p.drum_play(6, True)
        check(False, 'an empty place does not play')
    except PedalError as x:
        check('vazio' in str(x), 'an empty place does not play: %s' % x)
    p.drum_put(4, b'')
    d = p.drums()
    check(d['slots'][4] is None and d['playing_place'] is None, 'emptied: the bank\'s pattern again')
    p.drum_play(None, False)
    check(not p.drums()['playing'], 'stopped')

    try:
        p.put(400, data)
        check(False, 'put 400 refused')
    except PedalError as e:
        check('inválida' in str(e), 'put 400 refused: %s' % e)

    flash = p.read_flash(0x480000, 0x2000)
    check(flash == bytes(w.b.uc.mem_read(ce.emu.FLASH + 0x480000, 0x2000)), 'flash read')

    path = os.path.join(tempfile.mkdtemp(), 'teste.wvbak')
    m = backup.save(p, path)
    check(len(m['presets']) >= 120, 'backup: %d presets' % len(m['presets']))
    pr.name = 'MUDOU'
    p.put(30, pr.encode())
    g = p.global_controls()
    check(m.get('global_controls', {}).get('links') == len(g.links) and backup.read_global(path).encode() == g.encode(),
          'backup: the global control table (%d links)' % len(g.links))
    changed = g.copy()
    changed.add(controls.Link(controls.B, controls.PRESET, controls.HOLD, controls.FN, -1, 8))
    p.set_global_controls(changed)
    n = backup.restore(p, path, only={30})
    check(n == 1 and p.presets()[30]['name'] == 'STUDIO 5', 'restore brings back 30')
    check(p.global_controls().encode() == changed.encode(), 'restoring some presets leaves the global table')
    backup.restore(p, path, only=set(), global_controls=True)
    check(p.global_controls().encode() == g.encode(), 'the global table restored')

    # the latency test: through the emulated cable (128 + 7 samples) and through the active preset's chain
    check(info['protocol'] >= 4 and p.latency_result()['status'] == 0, 'protocol %d: latency, none measured yet'
          % info['protocol'])
    for name in ('L', 'SEND', 'AUX'):
        r = p.measure_latency(LAT_ROUTES[name])
        check(r['status'] == 2 and r['runs'] == 8 and abs(r['mean'] - 135) < 0.1 and r['max'] - r['min'] < 0.1,
              'latency %s: %s, %.2f samples (%.2f..%.2f) = %.3f ms, %d dBFS, match %.2f' % (
                  name, r['status_text'], r['mean'], r['min'], r['max'], r['ms'], r['level_db'], r['match']))
    r = p.measure_latency(LAT_ROUTES['PRESET'])
    check(r['status'] in (2, 3) and r['runs'] == 8 and 0 <= r['mean'] < 1000,
          'latency through preset %d: %s, %.2f samples (%.2f..%.2f), match %.2f' % (
              p.info()['active'], r['status_text'], r['mean'], r['min'], r['max'], r['match']))

    chain_screen(p)
    global_screen(p)
    scene_menu(p)
    favorites(p)
    fx_loop(p)
    lanes(p)
    usb_loop(p, w)
    print('%d failed' % failed)
    return 1 if failed else 0


def chain_screen(p):
    """protocol 8 (src/editor/wv_rig_msgs.c): the GRID of the new interface"""
    if p.info()['protocol'] < 8:
        check(False, 'protocol 8: the chain screen')
        return
    p.load(0)
    r = p.rig()
    cells = [b['cell'] for b in r['blocks']]
    check(len(r['order']) == len(r['blocks']) and len(set(cells)) == len(cells) and r['name'],
          'rig: "%s", %d blocks, route %s' % (r['name'], len(r['blocks']), r['route']))
    cat = p.catalog(3)
    check(len(cat) > 10 and all(i['name'] for i in cat) and [i['index'] for i in cat] == list(range(len(cat))),
          'catalog DRV: %d items (%s .. %s)' % (len(cat), cat[0]['name'], cat[-1]['name']))
    check(len(p.catalog(5)) > 20 and p.catalog(13) is not None, 'catalog CAB: %d items' % len(p.catalog(5)))

    b = r['blocks'][0]
    ps = p.block(b['slot'])
    check(len(ps) == b['params'] and all(q['name'] and q['text'] for q in ps),
          'block %d %s: %s' % (b['slot'], b['name'], ', '.join('%s=%s' % (q['name'], q['text']) for q in ps)))
    e = p.edit(PR.EDIT_PARAM, b['slot'], ps[0]['k'], 0, ps[0]['max'] + 1000)
    check(e['result'] == 0 and e['param']['value'] == ps[0]['max'] and p.rig()['dirty'],
          'param to the top, clamped: %s, the preset modified' % e['param']['text'])
    p.edit(PR.EDIT_ON, b['slot'], 0)
    check(not next(x for x in p.rig()['blocks'] if x['slot'] == b['slot'])['on'], 'block off')
    p.edit(PR.EDIT_ON, b['slot'], 1)

    free = [c for c in range(12) if c not in cells]
    e = p.edit(PR.EDIT_PLACE, free[0], 3, 0)
    slot = e['result']
    placed = next((x for x in p.rig()['blocks'] if x['slot'] == slot), None)
    check(slot >= 0 and placed and placed['cell'] == free[0] and placed['name'] == cat[0]['name'],
          'place %s in cell %d: slot %d' % (cat[0]['name'], free[0], slot))
    p.edit(PR.EDIT_MOVE, slot, b['cell'])                  # onto a block: the two swap places
    at = {x['slot']: x['cell'] for x in p.rig()['blocks']}
    check(at[slot] == b['cell'] and at[b['slot']] == free[0], 'move onto %s: swapped' % b['name'])
    before = p.rig()['order']
    e = p.edit(PR.EDIT_INSERT, slot, 0, 12)                # protocol 16: to the end of the series lane
    after = p.rig()['order']
    check(e['result'] == 0 and after[-1] == slot and [s for s in after if s != slot] == [s for s in before if s != slot],
          'insert at the end of the chain: the others keep their order')
    e = p.edit(PR.EDIT_INSERT, slot, 0, 12)
    check(e['result'] == -1 and p.rig()['order'] == after, 'insert into the gap after itself: nothing changes')
    p.edit(PR.EDIT_REPLACE, slot, 3, 1)
    check(next(x for x in p.rig()['blocks'] if x['slot'] == slot)['name'] == cat[1]['name'],
          'replace with %s' % cat[1]['name'])
    p.edit(PR.EDIT_REMOVE, slot)
    check(all(x['slot'] != slot for x in p.rig()['blocks']), 'remove')

    e = p.edit(PR.EDIT_ROUTE, 1, 2, 4)
    rr = p.rig()['route']
    check(e['result'] == 1 and (rr['mode'], rr['split'], rr['merge']) == (1, 2, 4), 'route: parallel 2..4')
    p.edit(PR.EDIT_JOINT, 3, 70)
    check(p.rig()['route']['joints'][3] == 70, 'joint: merge mix 70')
    p.edit(PR.EDIT_SCENE, 1)
    check(p.rig()['scene']['active'] == 1, 'scene 2')
    p.edit(PR.EDIT_SCENE, 0)
    check(p.edit(99)['result'] == -21, 'unknown edit refused')

    # the preset bar's VOL and BPM (the Studio edits them as the pedal's preset screen does)
    e = p.edit(PR.EDIT_VOLUME, 63)
    r = p.rig()
    check(e['result'] == 0 and r['volume'] == 63 and r['dirty'], 'volume 63: modified')
    e = p.edit(PR.EDIT_BPM, 133)
    r = p.rig()
    check(e['result'] == 0 and r['tempo'] == 133 and r.get('bpm') == 133 and r.get('global_tempo') == 0,
          'BPM 133: the tempo and the preset BPM (%s)' % r.get('bpm'))
    check(p.edit(PR.EDIT_BPM, 20)['result'] < 0 and p.rig().get('bpm') == 133, 'BPM 20 refused')
    p.set_settings({'tempo': 90})
    r = p.rig()
    check(r['tempo'] == 90 and r.get('bpm') == 133 and r.get('global_tempo') == 90,
          'global tempo 90: tempo %d, preset BPM %s kept' % (r['tempo'], r.get('bpm')))
    p.edit(PR.EDIT_BPM, 140)
    r = p.rig()
    check(r['tempo'] == 90 and r.get('bpm') == 140, 'global tempo on: the preset BPM still edits (%s)' % r.get('bpm'))
    p.set_settings({'tempo': 0})
    check(p.rig()['tempo'] == 140, 'global tempo off: the preset BPM plays')

    name = p.rig()['name']
    e = p.edit(PR.EDIT_SAVE, 0)
    after = p.rig()
    _, data = p.get(0)
    saved = wvpreset.Preset.decode(data)
    check(e['result'] == 0 and not after['dirty'] and saved.route_mode() == 'paralelo'
          and after['name'] == name, 'save into 01A: stored, routing kept, no longer modified')
    check(saved.volume == 63 and saved.bpm == 140, 'volume and BPM saved (%s, %s)' % (saved.volume, saved.bpm))

    # protocol 12: the edited preset's name, written by EDIT_SAVE (the save screen's NOME)
    if p.info().get('protocol', 0) >= 12:
        e = p.edit(PR.EDIT_NAME, text='Novo Nome 123456789')
        mid = p.rig()
        check(e['result'] == 0 and mid['name'] == 'Novo Nome 1234567' and mid['dirty'], 'name: 17 characters, modified')
        e = p.edit(PR.EDIT_SAVE, 0)
        _, data = p.get(0)
        check(e['result'] == 0 and wvpreset.Preset.decode(data).name == 'Novo Nome 1234567'
              and p.presets()[0]['name'] == 'Novo Nome 1234567', 'name saved into 01A')
        p.edit(PR.EDIT_NAME, text=name)
        p.edit(PR.EDIT_SAVE, 0)
        check(p.rig()['name'] == name and wvpreset.Preset.decode(p.get(0)[1]).name == name, 'name back')
    else:
        check(False, 'protocol 12: the preset name')

    # the presets screen draws a stored preset where the pedal puts its blocks on loading (webapp.route_fit)
    from waveod_studio import webapp
    for i in (0, 1, 9, 54, 78, 101):                       # 54, 78: a slot out of the chain
        d = webapp.preset_view(i, *p.get(i))
        p.load(i)
        rg = p.rig()
        want = sorted((x['slot'], x['cell']) for x in rg['blocks']          # cell -1: a slot out of the chain
                      if x['cell'] >= 0)
        got = sorted((x['slot'], x['cell']) for x in d['blocks'])
        same_route = all(d['route'][k] == rg['route'][k] for k in ('mode', 'split', 'merge'))
        check(got == want and same_route and d['name'] == rg['name'],
              'presets screen %s "%s": %d blocks where the pedal lays them, %s' % (
                  wvpreset.preset_label(i), d['name'], len(got), ('série', 'paralelo', 'dual')[d['route']['mode']]))


def lanes(p):
    """protocol 18 (src/model/route.h): rows with a source and a destination of their own, the third row; the
    presets screen's view of a preset stored with them (webapp.route_lanes)"""
    if p.info()['protocol'] < 18:
        check(False, 'protocol 18: the lanes')
        return
    from waveod_studio import webapp
    fields = ('src', 'srow', 'scol', 'dst', 'drow', 'dcol')

    def ends():
        L = p.rig()['lanes']
        return L, [tuple(e[k] for k in fields) for e in L['row']]

    def stored_as_played(place):
        """the edited preset saved into `place`: the miniature's rows and ends are the pedal's"""
        if p.edit(PR.EDIT_SAVE, place)['result'] != 0:
            return False
        d, rg = webapp.preset_view(place, *p.get(place)), p.rig()
        L = rg['lanes']
        want = [tuple(e[k] for k in fields) + (e['out']['pan'],) for e in L['row'][:L['rows']]]
        got = [tuple(x[k] for k in fields + ('pan',)) for x in d['route'].get('ends', [])]
        cells = sorted((x['slot'], x['cell']) for x in rg['blocks'] if x['cell'] >= 0)
        return d['route'].get('rows') == L['rows'] and got == want and \
            sorted((x['slot'], x['cell']) for x in d['blocks']) == cells

    p.load(1)
    p.edit(PR.EDIT_MODE, 0)
    L, e = ends()
    check(L['rows'] == 2 and L['holds'] and e == [(2, 0, 0, 0, 0, 0), (1, 0, 0, 1, 0, 0), (0, 0, 0, 0, 0, 0)]
          and L['cells'][12:] == [-1] * 6, 'series: IN, row 2 goes on to OUT, no third row')
    r = p.edit(PR.EDIT_ROW3, 1)
    L, e = ends()
    check(r['result'] == 1 and L['rows'] == 3 and e[2] == (5, 0, 0, 3, 1, 6) and L['joint3'] == [50, 100, 100, 50, 50, 50]
          and min(L['cells']) >= 0, 'third row on: a copy of the input, mixed in at the end of the chain')
    slot = p.edit(PR.EDIT_PLACE, 12, 3, 0)['result']
    rg = p.rig()
    check(slot >= 0 and next(x for x in rg['blocks'] if x['slot'] == slot)['cell'] == 12 and slot in rg['order'],
          'a block placed in the third row')
    check(p.edit(PR.EDIT_ROW3, 0)['result'] == 0 and p.rig()['lanes']['rows'] == 3, 'not off while it has blocks')
    a = p.edit(PR.EDIT_ROW_IN, 2, 4, 0 | 2 << 8)['result']         # taken from row 1 before column 3
    b = p.edit(PR.EDIT_ROW_OUT, 2, 3, 0 | 1 << 8)['result']        # mixed in before that: a loop
    c = p.edit(PR.EDIT_ROW_OUT, 2, 3, 1 | 3 << 8)['result']
    p.edit(PR.EDIT_JOINT, 9, 70)
    L, e = ends()
    check((a, b, c) == (1, 0, 1) and e[2] == (5, 0, 2, 3, 1, 3) and L['joint3'][3] == 70,
          'its split and merge moved, a loop refused, its mix 70')
    check(stored_as_played(40), 'saved: the presets screen shows the third row as the pedal plays it')
    p.edit(PR.EDIT_ROW_IN, 2, 3)
    p.edit(PR.EDIT_ROW_OUT, 2, 2)
    p.edit(PR.EDIT_JOINT, 15 + 2, 60)
    L, e = ends()
    r3 = L['row'][2]
    check((e[2][0], e[2][3]) == (4, 2) and r3['out']['level'] == 60 and r3['live'] == {'in': True, 'out': True, 'pan': False},
          'third row from AUX IN to the FX send at 60 %')
    check(stored_as_played(40), 'saved: AUX IN -> SND on the presets screen')
    p.edit(PR.EDIT_REMOVE, slot)
    check(p.edit(PR.EDIT_ROW3, 0)['result'] == 1 and p.rig()['lanes']['rows'] == 2, 'third row off once it is empty')

    p.edit(PR.EDIT_ROW_IN, 1, 2)                                   # four cables: IN -> SND, RTN -> OUT
    p.edit(PR.EDIT_ROW_OUT, 0, 2)
    L, e = ends()
    check(not L['holds'] and (e[0][0], e[0][3], e[1][0], e[1][3]) == (2, 2, 3, 1), 'four cables: IN -> SND, RTN -> OUT')
    check(stored_as_played(40), 'saved: four cables on the presets screen')
    r = p.edit(PR.EDIT_MODE, 1)
    L, e = ends()
    check(r['result'] == 1 and L['holds'] and (e[1][0], e[1][3]) == (5, 3) and e[0][3] == 1,
          'the mode again: rows 1 and 2 linked as parallel says')
    p.edit(PR.EDIT_SAVE, 40)
    check('ends' not in webapp.preset_view(40, *p.get(40))['route'], 'a plain mode is stored without lanes')
    p.load(1)


def global_screen(p):
    """protocol 9 (src/editor/wv_settings_msgs.c): the GLOBAL screen's settings and the global EQ"""
    if p.info()['protocol'] < 9:
        check(False, 'protocol 9: the GLOBAL screen')
        return
    s = p.settings()
    names = [k for k in s if k != 'eq']
    check(len(names) == len(PR.SETTING_IDS) and len(s['eq']) == 31 and all(s['eq']),
          'settings: %d, global EQ: 31 parameters' % len(names))
    r = p.set_settings(dict(input_level=4, a4=441, aux=60, eq={14: 5.0}))
    check((r['input_level']['value'], r['a4']['value'], r['aux']['value'], r['eq'][14]['value']) == (4, 441, 60, 5.0)
          and p.settings() == r, 'changed and read back: input +4 dB, A4 441 Hz, AUX 60, EQ B2 +5 dB')
    for bad in ({'exp1_max': 100}, {'tempo': 20}, {'a4': 470}):
        try:
            p.set_settings(bad)
            check(False, 'refused: %s' % bad)
        except PedalError as e:
            check(True, 'refused: %s (%s)' % (bad, e))
    p.set_settings(dict(input_level=s['input_level']['value'], a4=s['a4']['value'], aux=s['aux']['value'],
                        eq={14: s['eq'][14]['value']}))

def favorites(p):
    """protocol 17 (src/editor/wv_fav_msgs.c): a block saved, read back with favorites.py, applied, the default"""
    if p.info()['protocol'] < 17:
        check(False, 'protocol 17: favorites')
        return
    p.load(2)
    r = p.rig()
    b = r['blocks'][0]
    rec = p.favorite_of(b['slot'], 'MEU BLOCO')
    f = FV.decode(rec)
    check(f['name'] == 'MEU BLOCO' and f['id'] == b['id'] and len(f['knobs']) == 15 and FV.encode(f) == rec,
          "the firmware's record of %s: read and written again byte for byte by favorites.py" % b['name'])
    key = p.favorite_put(PR.FAV_NEW, rec)
    favs = p.favorites()
    check(any(x['key'] == key and x['name'] == 'MEU BLOCO' and not x['missing'] for x in favs) and p.favorite_get(key) == rec,
          'stored as favorite %d, listed, read back' % key)
    ps = p.block(b['slot'])
    p.edit(PR.EDIT_PARAM, b['slot'], ps[0]['k'], 0, ps[0]['max'])
    free = next(c for c in range(12) if c not in {x['cell'] for x in p.rig()['blocks']})
    s = p.favorite_apply(key, -1, free)
    placed = next(x for x in p.rig()['blocks'] if x['slot'] == s)
    check(placed['cell'] == free and placed['id'] == b['id'] and p.block(s)[0]['value'] == ps[0]['value'],
          'applied into empty cell %d: the model and the saved values' % free)
    p.favorite_apply(key, b['slot'])
    check(p.block(b['slot'])[0]['value'] == ps[0]['value'], 'applied to its own block: the value back')
    g = dict(f, default=True)
    p.favorite_put(key, FV.encode(g))
    other = p.favorite_put(PR.FAV_NEW, FV.encode(dict(g, name='OUTRO')))
    favs = {x['key']: x for x in p.favorites()}
    check(favs[other]['default'] and not favs[key]['default'], 'one default per model')
    p.favorite_put(key, b'')
    p.favorite_put(other, b'')
    check(not p.favorites() and p.favorite_get(key) == b'', 'deleted')
    try:
        p.favorite_apply(key, b['slot'])
        check(False, 'a deleted favorite refused')
    except PR.PedalError:
        check(True, 'a deleted favorite refused')
    p.load(2)
    if p.info()['protocol'] < 19:
        check(False, 'protocol 19: the block clipboard')
        return
    # protocol 19: the record applied without storing it (the Studio's block clipboard)
    ps = p.block(b['slot'])
    clip = p.favorite_of(b['slot'], 'CLIPBOARD')
    p.edit(PR.EDIT_PARAM, b['slot'], ps[0]['k'], 0, ps[0]['max'] if ps[0]['value'] != ps[0]['max'] else ps[0]['min'])
    free = next(c for c in range(12) if c not in {x['cell'] for x in p.rig()['blocks']})
    s = p.apply_record(clip, -1, free)
    placed = next(x for x in p.rig()['blocks'] if x['slot'] == s)
    check(placed['cell'] == free and placed['id'] == b['id'] and
          [q['value'] for q in p.block(s)] == [q['value'] for q in ps],
          'clipboard pasted into empty cell %d: the model and every value' % free)
    other = next(x for x in p.rig()['blocks'] if x['slot'] not in (b['slot'], s))
    p.apply_record(clip, other['slot'])
    o = next(x for x in p.rig()['blocks'] if x['slot'] == other['slot'])
    check(o['id'] == b['id'] and [q['value'] for q in p.block(o['slot'])] == [q['value'] for q in ps],
          'clipboard pasted over %s: now %s with the copied values' % (other['name'], o['name']))
    try:
        p.apply_record(b'not a record', b['slot'])
        check(False, 'a bad record refused')
    except PR.PedalError as e:
        check(True, 'a bad record refused: %s' % e)
    check(not p.favorites(), 'nothing stored by the clipboard')
    p.load(2)


def scene_menu(p):
    """protocol 10 (src/editor/wv_rig_msgs.c): the scene menu's edits on the edited preset"""
    if p.info()['protocol'] < 10:
        check(False, 'protocol 10: the scene menu')
        return
    p.load(1)
    r = p.rig()
    b = r['blocks'][0]
    check(p.edit(PR.EDIT_SCENE_PICK, 2)['result'] == 0 and p.rig()['scene']['active'] == 2 and p.rig()['scene']['editing'],
          'pick scene 3: it plays and edits go to it')
    p.edit(PR.EDIT_ON, b['slot'], 0)                         # off in scene 3 only
    p.edit(PR.EDIT_SCENE_COPY, 2, 0)
    p.edit(PR.EDIT_SCENE_PICK, 0)
    check(not next(x for x in p.rig()['blocks'] if x['slot'] == b['slot'])['on'], 'scene 3 copied over scene 1: %s off there'
          % b['name'])
    p.edit(PR.EDIT_SCENE_NAME, 0, text='LIMPO')
    check(p.rig()['scene']['names'][0] == 'LIMPO', 'scene 1 named: %s' % p.rig()['scene']['names'])
    k = p.edit(PR.EDIT_SCENE_PARAM, b['slot'], 0)
    check(k['result'] == 1 and p.block(b['slot'])[0]['scene'], 'parameter 1 of %s: a scene parameter' % b['name'])
    check(p.edit(PR.EDIT_SCENE_PARAM, b['slot'], 0)['result'] == 0 and not p.block(b['slot'])[0]['scene'],
          'and the preset\'s again')
    e = p.edit(PR.EDIT_SCENE_REVERT, 0)
    rr = p.rig()
    check(e['result'] == 0 and rr['scene']['names'][0] == 'Scene 1' and
          next(x for x in rr['blocks'] if x['slot'] == b['slot'])['on'], 'scene 1 reverted: its name and blocks as stored')
    check(p.edit(PR.EDIT_SCENE_COPY, 1, 1)['result'] == -21, 'a scene over itself refused')
    p.load(1)


def fx_loop(p):
    """FX Loop, SND and RTN (blocks/fx_loop.c, in place of the original's modules): the GRID's browser offers
    them; their knobs are the entry's, then Return Phase"""
    want = {12: ('FX Loop', ['Send Level', 'Return Level', 'Mix', 'Return Phase']),
            13: ('SND', ['Send Level']),
            14: ('RTN', ['Return Level', 'Mix', 'Return Phase'])}
    p.load(0)
    usb = {12: 'USB Loop', 13: 'USB SND', 14: 'USB RTN'}
    for menu, (name, knobs) in want.items():
        cat = p.catalog(menu)
        check(len(cat) == 2 and cat[0]['name'] == name and cat[0]['kind'] == 'builtin' and cat[1]['name'] == usb[menu]
              and cat[1]['kind'] == 'builtin', 'catalog %d: %s' % (menu, [(i['name'], i['kind']) for i in cat]))
        free = [c for c in range(12) if c not in [b['cell'] for b in p.rig()['blocks']]]
        slot = p.edit(PR.EDIT_PLACE, free[0], menu, 0)['result']
        ps = p.block(slot)
        check(slot >= 0 and [q['name'] for q in ps] == knobs, '%s placed: %s' % (
            name, ', '.join('%s=%s' % (q['name'], q['text']) for q in ps)))
        if 'Return Phase' in knobs:
            e = p.edit(PR.EDIT_PARAM, slot, ps[knobs.index('Return Phase')]['k'], 0, 1)
            check(e['param']['text'] == 'Invert', '%s Return Phase: %s' % (name, e['param']['text']))
        p.edit(PR.EDIT_REMOVE, slot)
    p.load(0)


def _setup(rtype, req, value=0, index=0, length=0):
    return struct.pack('<BBHHH', rtype, req, value, index, length)


def _tone(xs, freq, rate=44100.0):
    """the amplitude of `freq` in xs (Goertzel over a Hann window, so another strong tone does not leak in), on the
    scale of xs"""
    import math
    k, n = 2 * math.cos(2 * math.pi * freq / rate), len(xs)
    s1 = s2 = 0.0
    for i, x in enumerate(xs):
        s1, s2 = x * (0.5 - 0.5 * math.cos(2 * math.pi * i / max(n - 1, 1))) + k * s1 - s2, s1
    p = s1 * s1 + s2 * s2 - k * s1 * s2
    return 4 * math.sqrt(max(p, 0.0)) / max(n, 1)


def _usb_mode(p, w, mode):
    """GLOBAL's USB mode through the settings protocol, then the computer's side of the reattachment: the pedal
    leaves the bus at once (the request's answer may be lost with it), comes back, is enumerated and configured.
    The configuration descriptor it gives."""
    payload = struct.pack('<IIf', 1, PR.SETTING_IDS['usb_mode'], float(mode))
    for pk in htmidi.packets(htmidi.message(PR.SETTINGS_PUT, payload), htmidi.FLAG_REQ):
        w.send(pk)
    w.b.run_ms(500)
    u = w.u
    u.bus_reset()
    u.control(_setup(0x00, 5, 7, 0, 0))
    cfg = u.control(_setup(0x80, 6, 0x0200, 0, 0xffff))
    u.control(_setup(0x00, 9, 1, 0, 0))
    w.b.run_ms(300)
    while u.transfer_in(0x83) is not None:          # whatever was queued before
        pass
    w.stream.clear()
    return cfg


def _stream(w, blocks, ret=None, play=True, guitar=(220.0, 0.25)):
    """`blocks` audio blocks with 8-In 6-Out streams at 24 bits: playback 5 / 6 = ret(t) -> (l, r) (floats of full
    scale), recording read back. The DAC's L / R and the recording's 8 channels of the last 40 blocks, as floats."""
    u, b = w.u, w.b
    u.control(_setup(0x01, 11, 2, 1))
    u.control(_setup(0x01, 11, 2 if play else 0, 2))
    sent, rec, dac, uf = [], [], [], 0.0
    for blk in range(blocks):
        while play and sum(sent) < 64 * (blk + 1) + 80:
            n = 6 if len(sent) % 2 else 5
            pk = b''
            for i in range(n):
                l, r = ret(sum(sent) + i) if ret else (0.0, 0.0)
                pk += struct.pack('<6i', 0, 0, 0, 0, int(l * 2 ** 31), int(r * 2 ** 31))
            if not u.transfer_out(0x01, pk):
                break
            sent.append(n)
        _, out = b.audio_block(w.phase, freq=guitar[0], level=guitar[1])
        w.phase += 1
        if blk >= blocks - 40:
            dac += [(out[4 * i] / 2 ** 31, out[4 * i + 2] / 2 ** 31) for i in range(64)]
        uf += 64 / 44100 * 8000
        while uf >= 1:
            uf -= 1
            pkt = u.transfer_in(0x81)
            if pkt is None:
                break
            rec.append(pkt)
    u.control(_setup(0x01, 11, 0, 1))
    u.control(_setup(0x01, 11, 0, 2))
    frames = [struct.unpack_from('<8i', pkt, 32 * i) for pkt in rec[-200:] for i in range(len(pkt) // 32)]
    return dac, [[f[c] / 2 ** 31 for f in frames] for c in range(8)], rec


def usb_loop(p, w):
    """waveod's 8-In 6-Out USB configuration (usb/usb_desc.c) and the USB Loop block (blocks/fx_loop.c): the
    configuration enumerated, the chain's signal on recording 7 / 8, playback 5 / 6 back into the chain, the
    signal dry when the computer does not stream the return or the configuration has no such channels"""
    import math
    cfg = _usb_mode(p, w, 2)
    ds = ce_descriptors(cfg or b'')
    check(cfg is not None and len(cfg) == 0x1c5 and ds is not None and struct.unpack_from('<H', cfg, 2)[0] == 0x1c5,
          '8-In 6-Out: configuration of 453 bytes, parses')
    if not ds:
        return
    at = next(i for i, d in enumerate(ds) if d[1] == 0x24 and d[2] == 1 and len(d) == 9)
    head, ac = ds[at], 0
    for d in ds[at:]:                               # the header and the class descriptors up to the next interface
        if d[1] == 4:
            break
        ac += len(d)
    its = [d[8] for d in ds if d[1] == 0x24 and d[2] == 2 and len(d) == 17]
    fus = [len(d) for d in ds if d[1] == 0x24 and d[2] == 6 and len(d) > 16]
    asg = [d[10] for d in ds if d[1] == 0x24 and d[2] == 1 and len(d) == 16]
    check(struct.unpack_from('<H', head, 6)[0] == ac == 151, 'audio control header: %d bytes, the sum %d' % (
        struct.unpack_from('<H', head, 6)[0], ac))
    check(its == [8, 6] and fus == [0x2a, 0x22] and asg == [8, 8, 6, 6],
          'channels: terminals %s, feature units %s bytes, streaming %s' % (its, fus, asg))
    ifs = sorted({(d[2], d[3]) for d in ds if d[1] == 4})
    check(ifs == [(0, 0), (1, 0), (1, 1), (1, 2), (2, 0), (2, 1), (2, 2), (3, 0)], 'interfaces as 6-In 4-Out, MIDI too')
    u = w.u
    check(u.control(_setup(0xa1, 1, 0x0208, 0x0900, 2)) == b'\x64\x00' and
          u.control(_setup(0xa1, 1, 0x0209, 0x0900, 2)) is None and
          u.control(_setup(0xa1, 1, 0x0206, 0x0c00, 2)) == b'\x64\x00' and
          u.control(_setup(0xa1, 1, 0x0207, 0x0c00, 2)) is None,
          'feature units: recording 1-8, playback 1-6 (9 / 7 stall)')
    info = p.info()
    check(info['protocol'] >= 1, 'the Studio talks to the pedal over 8-In 6-Out MIDI (protocol %d)' % info['protocol'])

    # an empty preset with the USB Loop alone: guitar 220 Hz in; the computer returns 1 kHz on L, 1.5 kHz on R
    lst = p.presets()
    empty = next(i for i, x in enumerate(lst) if x['origin'] == 2 and not x['active'])
    p.load(empty)
    cat = p.catalog(12)
    idx = next(i for i, c in enumerate(cat) if c['name'] == 'USB Loop')
    slot = p.edit(PR.EDIT_PLACE, 0, 12, idx)['result']
    check(slot >= 0 and [q['name'] for q in p.block(slot)] == ['Send Level', 'Return Level', 'Mix', 'Return Phase']
          and p.block(slot)[2]['value'] == 100, 'USB Loop placed in empty preset %d: Mix %s' % (
              empty, p.block(slot)[2]['text'] if slot >= 0 else '?'))
    ret = lambda t: (0.2 * math.sin(2 * math.pi * 1000 * t / 44100), 0.2 * math.sin(2 * math.pi * 1500 * t / 44100))
    dac, ch, rec = _stream(w, 150, ret)
    check(rec and all(len(x) % 32 == 0 for x in rec) and set(len(x) // 32 for x in rec[100:]) <= {5, 6},
          'recording packets: 8 channels x 4 bytes, 5 or 6 frames')
    l, r = [x[0] for x in dac], [x[1] for x in dac]
    send_l, send_r = _tone(ch[6], 220), _tone(ch[7], 220)
    check(send_l > 0.05 and send_r > 0.05 and _tone(ch[6], 1000) < send_l / 100,
          'recording 7 / 8: the guitar sent (220 Hz %.3f / %.3f, the return\'s 1 kHz %.5f)' % (send_l, send_r,
                                                                                            _tone(ch[6], 1000)))
    check(_tone(ch[2], 1000) > 0.05 and _tone(ch[2], 220) < _tone(ch[2], 1000) / 100,
          'recording 3, the processed signal: the return (%.3f)' % _tone(ch[2], 1000))
    rl, rr, gl = _tone(l, 1000), _tone(r, 1500), _tone(l, 220)
    check(rl > 1e-3 and rr > 1e-3 and gl < rl / 100,
          'Mix 100: the outputs play the return, L 1 kHz %.4f, R 1.5 kHz %.4f, the guitar %.6f' % (rl, rr, gl))
    p.edit(PR.EDIT_PARAM, slot, p.block(slot)[2]['k'], 0, 50)
    dac, ch, _ = _stream(w, 120, ret)
    l = [x[0] for x in dac]
    check(_tone(l, 1000) > 1e-3 and _tone(l, 220) > 1e-3, 'Mix 50: guitar and return (%.4f, %.4f)' % (
        _tone(l, 220), _tone(l, 1000)))
    p.edit(PR.EDIT_PARAM, slot, p.block(slot)[2]['k'], 0, 100)
    dac, ch, _ = _stream(w, 60, ret, play=False)
    l = [x[0] for x in dac]
    check(_tone(l, 220) > 1e-3 and _tone(ch[6], 220) > 0.05,
          'the computer not streaming the return: the guitar passes dry (%.4f), still sent (%.3f)' % (
              _tone(l, 220), _tone(ch[6], 220)))

    # back to 6-In 4-Out: the block passes the signal; the factory configuration as it was
    cfg = _usb_mode(p, w, 0)
    check(cfg is not None and len(cfg) == 0x1b5, '6-In 4-Out again: 437 bytes')
    u.control(_setup(0x01, 11, 2, 2))
    for _ in range(40):
        u.transfer_out(0x01, struct.pack('<4i', 0, 0, 0, 0) * 5)
        w.b.audio_block(w.phase, freq=220.0, level=0.25)
        w.phase += 1
    out = []
    for _ in range(20):
        u.transfer_out(0x01, struct.pack('<4i', 0, 0, 0, 0) * 6)
        _, o = w.b.audio_block(w.phase, freq=220.0, level=0.25)
        w.phase += 1
        out += [o[4 * i] / 2 ** 31 for i in range(64)]
    u.control(_setup(0x01, 11, 0, 2))
    check(_tone(out, 220) > 1e-3, '6-In 4-Out, playback on, USB Loop in the chain: the guitar dry (%.4f)' %
          _tone(out, 220))
    check(p.settings()['usb_mode']['value'] == 0, 'USB mode setting back to 0')
    p.load(0)


def ce_descriptors(cfg):
    out, i = [], 0
    while i < len(cfg):
        n = cfg[i]
        if n < 2:
            return None
        out.append(cfg[i:i + n])
        i += n
    return out if i == len(cfg) else None


if __name__ == '__main__':
    sys.exit(main())
