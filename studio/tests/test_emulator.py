"""waveod Studio against the real firmware running in the emulator (tools/emu.py through check_editor's
USB host): info, list, get / put, move, copy, load, describe and the control table, flash reads, backup and
restore, the latency test, the chain screen's state and live edits (protocol 8), the GLOBAL screen's settings (9), the scene menu's edits (10), the FX Loop / SND / RTN blocks.

    python tests/test_emulator.py WAVEOD.bin [--elf waveod.elf]
"""
import argparse
import math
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
from waveod_studio import backup, controls, drums, i18n, themes, wvpreset  # noqa: E402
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
    from waveod_studio import vault                          # deletes here keep their copies out of the user's folder
    copies = tempfile.mkdtemp()
    vault.root = lambda: copies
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
    t.alt_label[3], t.alt_colour[3], t.alt_scene_colour[3] = 'LEAD', 5, 2    # a second function's name and colours
    pr = wvpreset.Preset.decode(data)
    pr.name = 'CONTROLES'
    pr.set_controls(t)
    p.put(14, pr.encode())
    back, _ = p.describe(14)
    check(back.encode() == t.encode() and back.alt_label[3] == 'LEAD' and back.alt_colour[3] == 5 and
          back.alt_scene_colour[3] == 2, 'controls stored as edited: %d links, "%s", "%s"'
          % (len(back.links), back.label[0], back.alt_label[3]))
    p.load(14)
    back, _ = p.describe(0xFFFF)
    check(back.encode() == t.encode() and controls.link_text(back.links[-1], blocks) == 'MIDI CC 85 0 » 127 · CANAL 3',
          'the edited preset plays them: %s' % controls.link_text(back.links[-1], blocks))

    # the global control table: the factory one, the factory functions no longer in the preset; edited, stored
    # (a block link left out) and played by a preset without links on the key
    check(info['protocol'] >= 3, 'protocol %d: global controls' % info['protocol'])
    glob = p.global_controls()
    check(len(glob.links) >= 20 and all(controls.global_ok(l) for l in glob.links),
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

    # the latency test: through the emulated cable (the buffers' 124 samples + 7) and through the active preset's chain
    check(info['protocol'] >= 4 and p.latency_result()['status'] == 0, 'protocol %d: latency, none measured yet'
          % info['protocol'])
    for name in ('L', 'SEND', 'AUX'):
        r = p.measure_latency(LAT_ROUTES[name])
        check(r['status'] == 2 and r['runs'] == 8 and abs(r['mean'] - 131) < 0.1 and r['max'] - r['min'] < 0.1,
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
    custom_themes(p, w)
    studio_themes(p, w)
    lanes(p)
    live_controls(p)
    sound_editing(p)
    preset_meter(p, w)
    levels(p, w)
    assistant_patch(p, vault)
    block_status(p, w)
    print('%d failed' % failed)
    return 1 if failed else 0


def assistant_patch(p, vault):
    """a sound of the AI Assistant put on the pedal: tried, saved, added to (api/assistant.py)"""
    from waveod_studio import catalog as C
    from waveod_studio.api.assistant import AssistantOps, PRESET_EMPTY
    from waveod_studio.assistant import sounds as S
    cat = C.load()
    blocks = []
    for tag in ('AMP', 'CAB', 'DLY'):
        item = next(m for m in cat['menus'] if m['tag'] == tag)['items'][0]
        q = item['params'][0]
        blocks.append(dict(menu=tag, model=item['name'], on=tag != 'DLY', params=[dict(name=q['name'], value=q['max'])]))
    option = S.validate(dict(note='', options=[dict(name='TRY %d' % i, why='', tempo=93, blocks=blocks)
                                                for i in range(4)]), cat)['options'][0]
    ops = AssistantOps.__new__(AssistantOps)
    ops._call = lambda fn: fn(p)
    place = next(i for i, x in enumerate(p.presets()) if p.get(i)[0] == PRESET_EMPTY)
    r = ops.assistant_apply(option, place, 'new', True)
    now = p.rig()
    names = [b['on'] for b in sorted(now['blocks'], key=lambda b: b['cell'])]
    check(r['skipped'] == [] and now['dirty'] and names == [True, True, False] and p.get(place)[0] == PRESET_EMPTY,
          'assistant: a sound is on the edited preset, its delay off, nothing stored')
    ops.assistant_save(place)
    check(wvpreset.Preset.decode(p.get(place)[1]).name == 'TRY 0', 'assistant: saved into the empty place')
    # a place the person picked that holds a preset: built over it, not onto it, and what was there is kept
    taken = next(i for i, x in enumerate(p.presets()) if i != place and p.get(i)[0] != PRESET_EMPTY)
    kept, held = len(vault.items()), p.get(taken)[1]
    ops.assistant_apply(option, taken, 'replace', True)
    check(p.rig()['index'] == taken and len(p.rig()['blocks']) == 3 and p.get(taken)[1] == held,
          'assistant: tried on a taken place, nothing stored yet')
    ops.assistant_save(taken)
    check(wvpreset.Preset.decode(p.get(taken)[1]).name == 'TRY 0' and len(vault.items()) == kept + 1,
          'assistant: overwritten once saved, the old preset in the vault')
    ops.assistant_apply(option, place, 'replace', True)
    before = len(vault.items())
    ops.assistant_apply(option, place, 'add', True)
    check(len(p.rig()['blocks']) == 6, 'assistant: added after the preset\'s own blocks')
    ops.assistant_save(place)
    check(len(vault.items()) == before + 1, 'assistant: the replaced preset went to the vault')
    try:
        ops.assistant_apply(option, place, 'new', True)
        check(False, 'assistant: a new preset in a used place')
    except RuntimeError:
        check(True, 'assistant: a new preset does not go over a used place')
    try:
        ops.assistant_apply(dict(option, blocks=option['blocks'] * 3), place, 'add', True)
        check(False, 'assistant: too many blocks')
    except RuntimeError:
        check(len(p.rig()['blocks']) == 6, 'assistant: no room, so nothing is changed')


def preset_meter(p, w):
    """the PRESET meter at the end of the meters (the preset's RMS before MASTER): MASTER from the top to the middle
    takes the output 12 dB down (the knob squared) and leaves PRESET where it was"""
    read = []
    for pos in (4095, 2048):
        w.b.pots['MASTER'] = pos
        w.play(2.0)                         # the 300 ms average settled, the knob's glide done
        p.meters()
        w.play(0.3)
        read.append(p.meters())
    a, b = read
    if a.get('preset_rms') is None:
        check(False, 'meters: no PRESET meter')
        return
    db = lambda x: 20 * math.log10(max(x, 1e-12))
    # (within 0.5 dB: the preset left playing by the tests before has a modulator moving its sound)
    check(a['preset_rms'] > 1e-3 and abs(db(b['preset_rms']) - db(a['preset_rms'])) < 0.5 and
          abs(db(b['out_peak']) - db(a['out_peak']) + 12) < 1,
          'meters: MASTER top -> middle, PRESET %.1f -> %.1f dBFS, OUT %.1f -> %.1f dBFS' % (
              db(a['preset_rms']), db(b['preset_rms']), db(a['out_peak']), db(b['out_peak'])))


def levels(p, w):
    """protocol 29 (src/editor/wv_levels_msgs.c): what each block does to the level, the reading the pedal's Levels
    screen shows. The pedal measures while it is asked (or while its own screen shows) and stops by itself."""
    if p.info()['protocol'] < 29:
        check(False, 'protocol 29: the levels')
        return
    # 01D: a preset the tests before leave as the factory made it, in series (the sums below are a series chain's)
    p.load(3)
    w.play(0.5)
    rig = p.rig()
    check(p.presets()[3]['place'] == 1 and rig['route']['mode'] == 0 and len(rig['order']) >= 3,
          'levels: "%s", in series, %d blocks' % (rig['name'], len(rig['order'])))
    lv = p.levels()
    cols = lv['cols']
    check(lv['state'] == 0 and lv['in_db'] is None and [c['slot'] for c in cols if c['kind'] == 0] == rig['order']
          and cols[-1]['kind'] == 2 and lv['loads'] == rig['loads'] and all(c['db'] is None for c in cols),
          'levels: the columns of the chain before any reading: %s' % [c['slot'] for c in cols])
    # (the emulator's main loop sees 1 ms for each audio block of 1.45 ms: the lease below is 1.5 s of those)
    for _ in range(5):                      # asked a few times a second, as the Studio's view does
        w.play(0.3)
        lv = p.levels()
    cols = lv['cols']
    read = [c for c in cols if c['db'] is not None]
    check(lv['state'] == 1 and len(read) >= 2 and all(c['db'] is not None for c in cols if c['on']),
          'levels: live, In %s, Preset %s dB: %s' % (lv['in_db'], lv['preset_db'],
                                                    ' '.join('%+.1f' % c['db'] for c in read)))
    # series: the changes add up to the preset's level against the input's, and each step starts where the one
    # before it ended
    total = sum(c['db'] for c in read)
    check(abs(total - (lv['preset_db'] - lv['in_db'])) < 0.1,
          'levels: the changes add up, %+.2f = %.2f - %.2f' % (total, lv['preset_db'], lv['in_db']))
    steps = [abs(b['in_db'] - (a['in_db'] + a['db'])) for a, b in zip(read, read[1:])]
    check(abs(read[0]['in_db'] - lv['in_db']) < 0.05 and max(steps) < 0.05,
          'levels: each step starts at the level the one before left (%.2f dB apart at most)' % max(steps))
    p.meters()                              # (the meters read since they were last asked)
    w.play(0.3)
    p.levels()
    m = p.meters()
    meter = 20 * math.log10(max(m['preset_rms'] or 0, 1e-12))
    check(abs(meter - lv['preset_db']) < 1.0, 'levels: the PRESET meter reads the same, %.1f / %.1f dB' % (
        meter, lv['preset_db']))

    # the preset's volume turned from the PC: the old reading stays, held, until something is played
    out, vol = cols[-1]['db'], 50 if rig['volume'] != 50 else 40
    was = 20 * math.log10(max(rig['volume'], 1) / 50)
    p.edit(PR.EDIT_VOLUME, vol)
    lv = p.levels()
    check(lv['state'] == 2 and abs(lv['cols'][-1]['db'] - out) < 0.01 and abs(out - was) < 0.1,
          'levels: a setting changed, the reading held: OUT %+.2f at volume %d' % (out, rig['volume']))
    w.play(0.3)
    lv = p.levels()
    now = 20 * math.log10(vol / 50)
    check(lv['state'] == 1 and abs(lv['cols'][-1]['db'] - now) < 0.2,
          'levels: and the next frame is the new one: OUT %+.2f at volume %d' % (lv['cols'][-1]['db'], vol))
    # a knob one step of a long range away is the same setting (an expression pedal at rest moves its knob so):
    # the reading goes on; further than that it is a new one, and starts again
    at = next(k for k, c in enumerate(cols) if c['kind'] == 0 and c['on'])
    slot = cols[at]['slot']
    q = next((q for q in p.block(slot) if not q['options'] and not q['synced'] and q['step'] > 0 and
              (q['max'] - q['min']) / q['step'] >= 100 and q['value'] + 3 * q['step'] <= q['max']), None)
    if q is None:
        check(False, 'levels: block %d has no knob of a hundred steps' % slot)
    else:
        w.play(0.3)
        p.levels()
        p.edit(PR.EDIT_PARAM, slot, q['k'], 0, q['value'] + q['step'])
        one = p.levels()['state']
        w.play(0.3)
        p.levels()
        p.edit(PR.EDIT_PARAM, slot, q['k'], 0, q['value'] + 3 * q['step'])
        three = p.levels()['state']
        check(one == 1 and three == 2, 'levels: %s of block %d one step on, the reading goes on (%d); three steps, '
              'it starts again (%d)' % (q['name'], slot, one, three))
        p.edit(PR.EDIT_PARAM, slot, q['k'], 0, q['value'])
        w.play(0.3)
        p.levels()
    # a block switched off is told so
    slot = cols[at]['slot']
    p.edit(PR.EDIT_ON, slot, 0)
    lv = p.levels()
    check(not lv['cols'][at]['on'] and lv['cols'][at]['drive'] == -1 and
          [c['on'] for c in lv['cols'][at + 1:]] == [c['on'] for c in cols[at + 1:]], 'levels: block %d off' % slot)
    p.edit(PR.EDIT_ON, slot, 1)

    # a block before the amp changes the drive more than the volume: its column names the amp (01D's drive is off,
    # and says nothing; switched on, it does)
    order, by = rig['order'], {b['slot']: b for b in rig['blocks']}
    first = order[0]
    amp = next((s for s in reversed(order[1:]) if by[s]['on'] and by[s]['menu'] in (3, 4)), None)
    if amp is None:
        check(False, 'levels: no amp after block %d' % first)
    else:
        p.edit(PR.EDIT_ON, first, 0)
        off = {c['slot']: c['drive'] for c in p.levels()['cols'] if c['kind'] == 0}
        p.edit(PR.EDIT_ON, first, 1)
        on = {c['slot']: c['drive'] for c in p.levels()['cols'] if c['kind'] == 0}
        check(off[first] == -1 and on[first] == amp and all(on[s] == -1 for s in order[order.index(amp):]),
              'levels: %s before %s, more drive than volume; off, or after it, not' % (
                  by[first]['name'], by[amp]['name']))
        p.edit(PR.EDIT_ON, first, 1 if by[first]['on'] else 0)
    # no one asks: the pedal stops measuring, and a new look starts from nothing
    w.play(3.0)
    lv = p.levels()
    check(lv['state'] == 0 and all(c['db'] is None for c in lv['cols']), 'levels: left alone for 2 s, a new look is empty')

    # the pedal's own Levels screen (MENU, the Levels pill): it keeps the engine measuring, and both read the same
    for _ in range(3):
        p.controls(buttons=['EXIT'])
        w.play(0.1)
        p.controls()
        w.play(0.3)
    p.controls(buttons=['MENU'])
    w.play(0.1)
    p.controls()
    w.play(0.8)
    p.controls(touch=(372, 162))
    w.play(0.1)
    p.controls(touch=False)
    w.play(3.0)                             # the screen alone: no request for longer than the lease
    lv = p.levels()
    check(lv['state'] == 1 and all(c['db'] is not None for c in lv['cols'] if c['on']),
          'levels: the pedal\'s screen measures by itself, the Studio joins its reading: %s' % ' '.join(
              '%+.1f' % c['db'] for c in lv['cols'] if c['db'] is not None))
    p.controls(buttons=['EXIT'])            # back to the chain: the screen let go, the request above still holds
    w.play(0.1)
    p.controls()
    w.play(0.5)
    check(p.levels()['state'] == 1, 'levels: the screen left, the Studio still reads')
    w.play(3.0)
    check(p.levels()['state'] == 0, 'levels: and with no one asking it stops')
    p.controls(buttons=['EXIT'])
    w.play(0.1)
    p.controls()
    p.load(0)
    w.play(2.5)                             # the last request's lease runs out: nothing left measuring

def block_status(p, w):
    """protocol 32 (src/editor/wv_status_msgs.c): what a block shows of itself as it runs, for the Studio's copy of
    the block's editor. Gate SC (the firmware's own, with a status: blocks/gate_sc_status.h) put in a slot of the
    edited preset, the emulator's tone on the input (220 Hz at -12 dBFS); the preset loaded again at the end."""
    if p.info()['protocol'] < 32:
        check(False, 'protocol 32: a block\'s status')
        return
    GATE = 0x57000001
    p.load(0)
    w.play(0.3)
    rig = p.rig()
    blk = next(b for b in rig['blocks'] if b['cell'] >= 0)
    slot, free = blk['slot'], next(s for s in range(12) if s not in [b['slot'] for b in rig['blocks']])
    s = p.block_status(slot, 72)
    check(s['id'] == blk['id'] and s['loads'] == rig['loads'] and s['data'] == b'',
          'status: %s has none (the answer says whose it is: %#010x, load %d)' % (blk['name'], s['id'], s['loads']))
    s = p.block_status(free, 72)
    check(s['id'] == 0 and s['data'] == b'', 'status: an empty slot (%d)' % free)
    s = p.block_status(99, 72)
    check(s['slot'] == 99 and s['id'] == 0 and s['data'] == b'', 'status: a slot there is not')
    gate = next(it for it in p.catalog(0) if it['id'] == GATE)
    p.edit(PR.EDIT_REPLACE, slot, 0, gate['index'])
    w.play(0.5)
    s = p.block_status(slot, 72)
    d = s['data']
    head = struct.unpack_from('<BBHI', d) if len(d) == 72 else None
    check(s['id'] == GATE and s['loads'] == rig['loads'] and head and head[:3] == (1, 32, 512),
          'status: Gate SC in slot %d gives its 72 bytes: %s' % (slot, head))
    if not head:
        p.load(0)
        return
    check(all(v == 0x80 | 12 for v in d[8 + 24:8 + 32]) and not any(d[40 + 24:40 + 32]),
          'status: the tone at -12 dB, the gate open, nothing turned down: %s' % list(d[8 + 28:8 + 32]))
    w.play(1.0)                                 # 689 blocks of 64 frames, a point every 512
    after = struct.unpack_from('<I', p.block_status(slot, 72)['data'], 4)[0]
    check(85 <= after - head[3] <= 87, 'status: a second of audio, %d points more' % (after - head[3]))
    whole = p.block_status(slot, 72)['data']
    check(p.block_status(slot, 10)['data'] == whole[:10] and p.block_status(slot, 5000)['data'] == whole,
          'status: no more than asked for, no more than there is')
    p.edit(PR.EDIT_PARAM, slot, 0, 0, 0.0)      # Threshold at 0 dB: the tone is under it
    w.play(1.0)
    d = p.block_status(slot, 72)['data']
    check(all(v == 12 for v in d[8 + 24:8 + 32]) and all(v >= 180 for v in d[40 + 24:40 + 32]),     # 90 dB and falling
          'status: Threshold over the tone, the gate closed, 90 dB down or more: %s %s' % (list(d[8 + 28:8 + 32]),
                                                                              list(d[40 + 28:40 + 32])))
    p.load(0)
    w.play(0.3)
    s = p.block_status(slot, 72)
    check(s['id'] == blk['id'] and s['loads'] == rig['loads'] + 1 and s['data'] == b'',
          'status: the preset loaded again, the answer is another load\'s and %s\'s' % blk['name'])

def sound_editing(p):
    """protocol 24: the scenes' blocks and values in the rig, EDIT_SCENE_FILL, the modulated parameters in the meters,
    and compare.compare (stored against edited). On the edited preset; loaded again at the end."""
    if p.info()['protocol'] < 24:
        check(False, 'protocol 24: sound editing')
        return
    from waveod_studio import compare as CMP
    a = p.info()['active']
    stored = p.get(a)[1]
    rig = p.rig()
    blk = next((b for b in rig['blocks'] if b['params'] >= 2), None)
    if blk is None or 'scenes' not in rig:
        check(False, 'scenes: a block with parameters and the scenes in the rig')
        return
    slot, params = blk['slot'], p.block(blk['slot'])
    q = params[0]
    was = 1 if blk['on'] else 0
    p.edit(PR.EDIT_SCENE_PICK, 1)
    p.edit(PR.EDIT_ON, slot, 1 - was)
    bits = [m >> slot & 1 for m in p.rig()['scenes']['on']]
    check(bits[1] == 1 - was and bits[0] == was, 'scenes: a block switched in scene 2 only (%s)' % bits)
    if q['scene']:
        p.edit(PR.EDIT_SCENE_PARAM, slot, 0)
    p.edit(PR.EDIT_SCENE_PARAM, slot, 0)
    v = q['max'] if abs(q['value'] - q['max']) > 1e-6 else q['min']
    p.edit(PR.EDIT_PARAM, slot, 0, 0, v)
    sp = [x for x in p.rig()['scenes']['params'] if x['slot'] == slot and x['knob'] == q['knob']]
    check(len(sp) == 1 and abs(sp[0]['values'][1] - v) < 1e-4 and abs(sp[0]['values'][0] - v) > 1e-4,
          'scenes: a scene parameter with its own value in scene 2')

    def side(i):
        index = PR.EDITED if i < 0 else i
        table, blocks = p.describe(index)
        return dict(index=i, label='', data=p.get(index)[1], table=table, blocks=blocks)
    c = CMP.compare(side(a), side(-1))
    check(not c['same'] and c['scenes'], 'compare: the stored preset and its edits differ, in the scenes too')
    check(CMP.compare(side(a), side(a))['same'], 'compare: a preset against itself is the same')

    r = p.edit(PR.EDIT_SCENE_FILL, slot, 0)
    sp = [x for x in p.rig()['scenes']['params'] if x['slot'] == slot and x['knob'] == q['knob']][0]
    check(r['result'] == 1 and all(abs(x - v) < 1e-4 for x in sp['values']), 'SCENE_FILL: scene 2\'s value everywhere')
    check(p.edit(PR.EDIT_SCENE_FILL, slot, 0)['result'] == 0, 'SCENE_FILL again: nothing to change')
    r = p.edit(PR.EDIT_SCENE_FILL, slot, -1)
    bits = [m >> slot & 1 for m in p.rig()['scenes']['on']]
    check(r['result'] == 1 and bits == [1 - was] * 4, 'SCENE_FILL: the block as in scene 2 everywhere (%s)' % bits)
    other = next((x for x in params if x['k'] != 0 and not x['scene']), None)
    if other:
        check(p.edit(PR.EDIT_SCENE_FILL, slot, other['k'])['result'] == -1, 'SCENE_FILL: a preset parameter refused')

    # a modulator on the parameter: the meters say where it has it
    table, _ = p.describe(PR.EDITED)
    t = table.copy()
    t.links.append(controls.Link(key=controls.MOD1, modes=controls.ALL, when=controls.PRESS, action=controls.PARAM,
                                 slot=slot, arg=q['knob'], off=q['min'], on=q['max']))
    mods = [wvpreset.mod_default('off') for _ in range(controls.MOD_COUNT)]
    mods[0] = wvpreset.mod_default('lfo')
    mods[0]['rate'] = 2.0
    pr = wvpreset.Preset()
    pr.set_controls(t)
    pr.set_mods(mods)
    p.live(a, pr.encode())
    seen = []
    for _ in range(6):
        if hasattr(p.port, 'wait'):
            p.port.wait(0.11)                          # the emulator plays audio only while time passes
        seen += [x for x in (p.meters().get('mods') or []) if x['slot'] == slot and x['knob'] == q['knob']]
    vals = sorted({round(x['value'], 3) for x in seen})
    check(bool(seen) and seen[0]['mod'] == 0 and abs(seen[0]['off'] - q['min']) < 1e-4 and
          abs(seen[0]['on'] - q['max']) < 1e-4, 'meters: MOD 1 sweeps the parameter %g..%g' % (q['min'], q['max']))
    check(len(vals) > 2 and all(q['min'] - 1e-4 <= x <= q['max'] + 1e-4 for x in vals),
          'meters: the modulated value moves within its range (%s)' % vals)
    p.load(a)
    check(not p.info()['modified'] and p.get(a)[1] == stored, 'sound editing: the stored preset, unmodified')


def live_controls(p):
    """protocol 23 (0x1F00002A): the controls editor on the preset that plays sends its table and modulators as they
    are edited; the pedal plays them unstored (the preset modified), and SAVE stores them"""
    if p.info()['protocol'] < 23:
        check(False, 'protocol 23: live controls')
        return
    a = p.info()['active']
    stored = p.get(a)[1]
    table, blocks = p.describe(PR.EDITED)
    blk = next((b for b in blocks if b.params), None)
    if blk is None:
        check(False, 'live: a block with parameters in preset %d' % a)
        return
    q = blk.params[0]
    t = table.copy()
    t.links.append(controls.Link(key=controls.MOD1, modes=controls.ALL, when=controls.PRESS, action=controls.PARAM,
                                 slot=blk.slot, arg=q.knob, off=q.min, on=q.max))
    mods = [wvpreset.mod_default('off') for _ in range(controls.MOD_COUNT)]
    mods[0] = wvpreset.mod_default('lfo')
    mods[0]['rate'] = 2.5
    pr = wvpreset.Preset()
    pr.set_controls(t)
    pr.set_mods(mods)
    p.live(a, pr.encode())
    ed = wvpreset.Preset.decode(p.get(PR.EDITED)[1]).mods()
    t2, _ = p.describe(PR.EDITED)
    check(len(t2.links) == len(t.links) and ed[0]['type'] == 'lfo' and abs(ed[0]['rate'] - 2.5) < 1e-6,
          'live: the edited preset plays the table sent (%d links) and MOD 1 as an LFO at %g Hz'
          % (len(t2.links), ed[0]['rate']))
    check(p.info()['modified'] and p.get(a)[1] == stored, 'live: the preset counts as modified, nothing stored')
    try:
        p.live((a + 1) % 240, pr.encode())
        check(False, 'live: another preset than the one that plays refused')
    except PedalError:
        check(True, 'live: another preset than the one that plays refused')
    try:
        p.live(a, b'WP\x01\x00' + bytes((12, 0, 0)))
        check(False, 'live: modulators without a control table refused')
    except PedalError:
        check(True, 'live: modulators without a control table refused')
    off = wvpreset.Preset()
    off.set_controls(t)
    off.set_mods([wvpreset.mod_default('off') for _ in range(controls.MOD_COUNT)])
    p.live(a, off.encode())
    check(all(m['type'] == 'off' for m in wvpreset.Preset.decode(p.get(PR.EDITED)[1]).mods()),
          'live: every modulator off when none is sent')
    p.live(a, pr.encode())
    r = p.edit(PR.EDIT_SAVE, a)
    kept = wvpreset.Preset.decode(p.get(a)[1]).mods()
    check(r['result'] >= 0 and not p.info()['modified'] and kept[0]['type'] == 'lfo',
          'live: SAVE stores the table and the modulators')
    p.put(a, stored)                                    # the preset as it was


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
    check(s['sleep']['value'] == 0 and p.set_settings(dict(sleep=10))['sleep']['value'] == 10
          and p.set_settings(dict(sleep=0))['sleep']['value'] == 0, 'sleep mode: off, 10 min, off again')
    power = dict(standby_after=5, standby_sound=1, standby_dark=1, playing_off=1, fs_hold=10)
    r = p.set_settings(power)
    check(all(r[k]['value'] == v for k, v in power.items()) and p.set_settings(dict(fs_hold=9))['fs_hold']['value'] == 0,
          'power: standby, its sound and light, playing, hold time; a time not offered is the usual')
    p.set_settings({k: 0 for k in power})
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
    stomp_view(p)


def stomp_view(p):
    """setting 51 (settings.stomp_view): the STOMP tab's view, 0 cards, 1 cards + badges, 2 chain"""
    s = p.settings()
    v = s.get('stomp_view')
    check(v is not None and (v['min'], v['max'], v['step'], v['ro']) == (0, 2, 1, False) and v['value'] == 0,
          'stomp_view: 0..2, writable, the cards as the pedal comes (%s)' % v)
    if v is None:
        return
    for n in (1, 2, 0):
        r = p.set_settings(dict(stomp_view=n))
        check(r['stomp_view']['value'] == n and p.settings()['stomp_view']['value'] == n
              and r['scene_view']['value'] == s['scene_view']['value'], 'stomp_view %d set and read back' % n)
    for bad in (3, -1, 9):                  # 3 was CHAIN + CARDS, taken out
        try:
            p.set_settings(dict(stomp_view=bad))
            check(False, 'stomp_view %d refused' % bad)
        except PedalError as e:
            check(p.settings()['stomp_view']['value'] == 0, 'stomp_view %d refused (%s)' % (bad, e))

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
    for menu, (name, knobs) in want.items():
        cat = p.catalog(menu)
        check(len(cat) == 1 and cat[0]['name'] == name and cat[0]['kind'] == 'builtin',
              'catalog %d: %s' % (menu, [(i['name'], i['kind']) for i in cat]))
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


def custom_themes(p, w):
    """protocol 32 (src/editor/wv_theme_msgs.c): custom themes stored, shown and removed; the Theme setting takes
    one; user IR and Clone slots emptied"""
    if p.info()['protocol'] < 32:
        check(False, 'protocol 32: custom themes')
        return
    colours = {g: [0x101010 * (1 + i % 12) for i in range(n)] for g, n in themes.GROUPS}
    colours['roles'][0] = 0x400080                              # the background
    rec = themes.pack('Violet', 0, colours)
    check(themes.unpack(rec)[0] == 'Violet' and len(rec) == themes.SIZE, 'the record')
    check(p.themes() == [] and p.theme(0) is None, 'no theme yet')

    def background():
        w.play(0.5)
        words = memoryview(p.screen()).cast('I')
        return sum(1 for v in words if v & 0xF8FCF8 == 0x400080) / len(words)

    was = background()
    p.show_theme(rec)
    shown = background()
    check(was < 0.01 and shown > 0.2 and p.themes() == [], 'preview: %.0f%% of the screen, nothing stored' % (100 * shown))
    p.show_theme()
    check(background() < 0.01, 'preview ended')
    p.put_theme(2, rec)
    check(p.themes() == [dict(place=2, base=0, name='Violet')] and p.theme(2) == rec, 'stored in place 3')
    p.set_settings(dict(theme=themes.FIRST + 2))
    check(p.settings()['theme']['value'] == themes.FIRST + 2 and background() > 0.2, 'chosen: the screen takes it')
    p.put_theme(2, b'')
    check(p.themes() == [] and background() < 0.01, 'removed while chosen: Dark')
    p.set_settings(dict(theme=0))
    for place, bad in ((8, rec), (0, rec[:-1]), (0, b'\x02' + rec[1:])):
        try:
            p.put_theme(place, bad)
            check(False, 'a bad theme refused')
        except PedalError:
            check(True, 'a bad theme refused (place %d, %d bytes)' % (place, len(bad)))

    data = bytes(range(256)) * 16
    p.write_ir(19, 'TO GO', data)
    check(p.user_irs()[19]['name'] == 'TO GO', 'user IR 20 written')
    p.delete_media(False, 19)
    p.delete_media(False, 19)
    check(p.user_irs()[19] is None, 'user IR 20 emptied, twice is fine')
    try:
        p.delete_media(False, 20)
        check(False, 'user IR 21 refused')
    except PedalError:
        check(True, 'user IR 21 refused')


def studio_themes(p, w):
    """the Studio's theme operations and its deletes with a copy first (webapp.Api), on the firmware"""
    if p.info()['protocol'] < 32:
        return
    from waveod_studio import vault, webapp
    folder = tempfile.mkdtemp()
    real, vault.root = vault.root, lambda: folder
    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    api._pedal, api._info = p, dict(protocol=p.info()['protocol'])
    try:
        mine = themes.derive('Sea', 0x08141c, 0x10242f, 0xdff6ff, 0x2ad1c8, hues=[0x2ad1c8] * 6, outline=True)
        st = api.theme_install(mine, 7)
        check(st['themes'] == [dict(place=7, base=mine['base'], name='Sea')] and api.theme_read(7)['roles'] == mine['roles'],
              'Studio: installed and read back')
        check(api.theme_use(themes.FIRST + 7)['chosen'] == themes.FIRST + 7, 'Studio: chosen')
        api.theme_preview(mine)
        w.play(0.5)
        check(len(api.theme_picture()['data']) > 600000, 'Studio: the picture of the screen')
        api.theme_preview_end()
        check(api.theme_remove(7)['themes'] == [], 'Studio: removed')
        copy = next(v for v in api.vault_list() if v['kind'] == 'theme')
        check(api.vault_restore(copy['id'])['place'] == 7 and api.theme_read(7)['name'] == 'Sea', 'Studio: put back')
        api.theme_remove(7)

        data = bytes(range(256)) * 16
        p.write_ir(18, 'KEEP', data)
        api.ir_delete(18)
        copy = next(v for v in api.vault_list() if v['kind'] == 'ir')
        check(p.user_irs()[18] is None, 'Studio: IR deleted')
        api.vault_restore(copy['id'])
        check(p.user_irs()[18]['data'] == data, 'Studio: IR back, byte for byte')
        api.ir_delete(18)

        slot = 30
        p.write_clone(slot, 'KEEPNAM', data)
        api.capture_delete(slot)
        copy = next(v for v in api.vault_list() if v['kind'] == 'capture')
        api.vault_restore(copy['id'])
        from waveod_studio import pack
        check(pack._clone_data(p, [slot])[slot]['data'][:len(data)] == data, 'Studio: capture deleted and back')
        api.capture_delete(slot)
    finally:
        vault.root = real


if __name__ == '__main__':
    sys.exit(main())
