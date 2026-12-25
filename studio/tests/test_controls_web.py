"""The controls editor's tables as the new interface sends them (webapp.table_from / mods_from): what is left out,
what is refused, what is clamped. No pedal needed: python tests/test_controls_web.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import controls as C, i18n, webapp, wvpreset as WP     # noqa: E402

i18n.set_language('pt-BR')                          # the messages checked below are the Portuguese ones

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def link(key, modes, when, action, slot=-1, arg=0, curve=0, flags=0, off=0.0, on=0.0):
    return dict(key=key, modes=modes, when=when, action=action, slot=slot, arg=arg, curve=curve, flags=flags, off=off, on=on)


def main():
    page = dict(links=[
        link(C.A, C.STOMP, C.PRESS, C.BLOCK, 2, 0),
        link(C.B, C.STOMP, C.PRESS, C.FN, -1, 0),                      # no destination yet: left out
        link(C.C, 0, C.PRESS, C.FN, -1, 8),                            # in no mode: left out
        link(C.EXP1A, C.ALL, C.PRESS, C.PARAM, 1, 3, C.FAST, 0, 0.0, 10.0),
        link(C.MIDI_KEY + 20, C.ALL, C.PRESS, C.MIDI, 3, 74, 0, 0, 0.0, 127.0),
        link(C.D, C.SCENE, C.HOLD, C.SCENE_ACT, -1, C.SCENE_NEXT),
        link(C.MIDI_KEY + 71, C.ALL, C.PRESS, C.BLOCK, 4, C.CB_TOGGLE),
    ], colour=[1, 9, 0], label=['lead', 'muito comprido', ''])
    t = webapp.table_from(page)
    check([l.key for l in t.links] == [C.A, C.EXP1A, C.MIDI_KEY + 20, C.D, C.MIDI_KEY + 71], 'unset links and links in no mode left out')
    check(t.label[:2] == ['LEAD', 'MUITO CO'] and t.colour[:2] == [1, 1] and len(t.colour) == C.FOOTSWITCH_KEYS,
          'card names upper case, 8 characters; colours 0-7; six of each: %s %s' % (t.label[:2], t.colour[:2]))
    back = C.Table.decode(t.encode())
    check(back.links == t.links, 'the table the pedal reads is the one sent')
    check(back.links[-1].arg == C.CB_TOGGLE, 'a toggle stays one')
    view = webapp.table_view(t)
    check(webapp.table_from(view).links == t.links, 'table_view / table_from round trip')

    alt = dict(page, keymode=[0, 0, 0, C.km_set(C.STOMP) | C.STOMP | 0x88, 0, 0], links=page['links'] + [
        link(C.D, C.STOMP, C.PRESS, C.FN, -1, 8, flags=C.CF_ALT)])
    t2 = webapp.table_from(alt)
    back2 = C.Table.decode(t2.encode())
    check(t2.keymode[C.D] == C.km_set(C.STOMP) | C.STOMP and back2.keymode == t2.keymode and
          back2.links[-1].flags == C.CF_ALT and t2.mode_of(C.D, C.STOMP) == 1 and t2.mode_of(C.D, C.PRESET) == -1 and
          webapp.table_view(t2)['keymode'] == t2.keymode, 'D ALTERNATE in stomp mode, its second function: kept')
    # the second function's colour (0 = the first one's), scene mode's apart, and its card name
    alt2 = dict(alt, altColour=[0, 0, 0, 2, 0, 0], altSceneColour=[0, 0, 0, 22], altLabel=['', '', '', 'tap tempo 2'])
    t3 = webapp.table_from(alt2)
    back3 = C.Table.decode(t3.encode())
    view3 = webapp.table_view(t3)
    check(t3.alt_colour[C.D] == 2 and t3.alt_scene_colour[C.D] == 6 and t3.alt_label[C.D] == 'TAP TEMP' and
          len(t3.alt_label) == C.FOOTSWITCH_KEYS and back3.alt_colour == t3.alt_colour and
          back3.alt_scene_colour == t3.alt_scene_colour and back3.alt_label == t3.alt_label and
          back3.label == t3.label and back3.keymode == t3.keymode and view3['altColour'] == t3.alt_colour and
          view3['altLabel'] == t3.alt_label and webapp.table_from(view3).encode() == t3.encode(),
          'D\'s second function: its colour, scene mode colour and card name kept')
    check(t3.copy().encode() == t3.encode(), 'a copy keeps them')
    # two colours, a name's length and an auto off per key, the name
    second = 4 * C.FOOTSWITCH_KEYS + len(t3.alt_label[C.D])
    old = C.Table.decode(t3.encode()[:-second])
    check(old.alt_colour == [0] * C.FOOTSWITCH_KEYS and old.alt_label == [''] * C.FOOTSWITCH_KEYS and
          old.keymode == t3.keymode and old.label == t3.label,
          'a table without the second function\'s colours and names: none, the rest kept')
    old = C.Table.decode(t3.encode()[:-(second + 2 * C.FOOTSWITCH_KEYS)])     # ... nor scene colours, nor modes
    check(old.keymode == [0] * C.FOOTSWITCH_KEYS and len(old.links) == len(t2.links), 'a table without the modes: every key FREE')
    t2.set_mode(C.D, C.STOMP, -1)
    check(t2.keymode[C.D] == 0 and t2.mode_of(C.D, C.STOMP, glob=True) == 0, 'set back to the global table\'s')

    g = webapp.table_from(page, is_global=True)
    check([l.action for l in g.links] == [C.MIDI, C.SCENE_ACT], 'the global table keeps functions, scenes and MIDI')

    for bad, why in ((link(C.A, C.STOMP, C.PRESS, C.PARAM, 11, 40), 'parameter 40 of slot 12'),
                     (link(C.A, C.STOMP, C.PRESS, C.MIDI, 20, 1, 0, 0, 0, 127), 'MIDI channel 21')):
        try:
            webapp.table_from(dict(links=[bad]))
            check(False, 'refused: %s' % why)
        except RuntimeError as e:
            check('não aceitaria' in str(e), 'refused: %s (%s)' % (why, e))
    try:
        webapp.table_from(dict(links=[link(C.A, C.STOMP, C.PRESS, C.FN, -1, 8)] * (C.CONTROL_MAX + 1)))
        check(False, 'more than 48 links refused')
    except RuntimeError as e:
        check(str(C.CONTROL_MAX) in str(e), 'more than 48 links refused: %s' % e)
    try:
        webapp.table_from(dict(links=[dict(key='x')]))
        check(False, 'a malformed link refused')
    except RuntimeError as e:
        check('malformada' in str(e), 'a malformed link refused: %s' % e)

    mods = webapp.mods_from([dict(WP.mod_default('lfo'), rate=99, phase=200, shape='?'),
                             dict(WP.mod_default('env'), attack=0, release=99999, sens=-80),
                             dict(WP.mod_default('seq'), steps=40, step=[150, -3] + [50] * 30)])
    check(len(mods) == WP.MOD_COUNT and mods[3]['type'] == 'off', 'four modulators, the missing one off')
    check(mods[0]['rate'] == 20.0 and mods[0]['phase'] == 95 and mods[0]['shape'] == 'sine', 'LFO clamped: %s' % (
        {k: mods[0][k] for k in ('rate', 'phase', 'shape')}))
    check((mods[1]['attack'], mods[1]['release'], mods[1]['sens']) == (1, 5000, -20), 'envelope clamped')
    check(mods[2]['steps'] == WP.MOD_STEPS and mods[2]['step'][:3] == [100, 0, 50] and len(mods[2]['step']) == WP.MOD_STEPS,
          'sequence clamped')
    pr = WP.Preset()
    pr.set_mods(mods)
    check(pr.mods()[:3] == mods[:3], 'the modulators pack and read back')

    adsr = webapp.mods_from([dict(WP.mod_default('adsr'), attack=0, decay=99999, hold=77, sustain=150, trig='latch',
                                  curve=[-300, 42], retrig=5)])[0]
    check((adsr['attack'], adsr['decay'], adsr['hold'], adsr['sustain'], adsr['trig'], adsr['curve'], adsr['retrig'])
          == (0, webapp.ADSR_MS, 77, 100, 'latch', [-100, 42, 0], 1), 'ADSR clamped: %s' % adsr)
    pr.set_mods([adsr] + mods[1:])
    body = pr.chunk(WP.MODS)
    check(pr.mods()[0] == adsr and body[16:26] == bytes([0x10, 0x27, 77, 0, 100, 1, 0x9c, 42, 0, 1]),
          'an ADSR packs as the firmware writes it (wv_preset.c) and reads back')
    picked = webapp.mods_from([dict(WP.mod_default('adsr'), trig='pick', thresh=-99)])
    check((picked[0]['trig'], picked[0]['thresh']) == ('pick', WP.MOD_DB_MIN), 'an ADSR in PICK mode clamped: %s' % picked[0])
    pr.set_mods(picked)
    body = pr.chunk(WP.MODS)
    check(pr.mods()[:1] == picked[:1] and body[21] == 3 and body[26:28] == bytes([0, 0xc4]),
          'the PICK mode packs as the firmware writes it (wv_preset.c) and reads back')
    # byte 27: 0 = written before the PICK mode (-40 dB), so 0 dB is written +1; the vectors of tests/test_mods.c
    for thresh, byte in ((0, 0x01), (-1, 0xff), (-40, 0xd8), (WP.MOD_DB_MIN, 0xc4)):
        pr.set_mods([dict(picked[0], thresh=thresh)])
        body = pr.chunk(WP.MODS)
        check(body[27] == byte and pr.mods()[0]['thresh'] == thresh,
              'pick level %d dB packed as %#x (want %#x), read back as %d' % (thresh, body[27], byte, pr.mods()[0]['thresh']))
    for byte, thresh in ((0x00, -40), (0x01, 0), (0x7f, 0), (0xd8, -40), (0x80, WP.MOD_DB_MIN)):
        pr.set_mods([picked[0]])
        b = bytearray(pr.chunk(WP.MODS))
        b[27] = byte
        pr.chunks = [(t, bytes(b) if t == WP.MODS else c) for t, c in pr.chunks]
        check(pr.mods()[0]['thresh'] == thresh, 'byte 27 = %#x read as %d dB (want %d)' % (byte, pr.mods()[0]['thresh'], thresh))
    t = webapp.table_from(dict(links=[link(C.A, C.ALL, C.MOMENT, C.MOD_TRIG, -1, 0),
                                      link(C.MIDI_KEY + 20, C.ALL, C.PRESS, C.MOD_TRIG, -1, 3)]))
    check([(l.key, l.action, l.arg) for l in C.Table.decode(t.encode()).links] ==
          [(C.A, C.MOD_TRIG, 0), (C.MIDI_KEY + 20, C.MOD_TRIG, 3)], 'ADSR trigger links kept')
    try:
        webapp.table_from(dict(links=[link(C.MOD1, C.ALL, C.PRESS, C.MOD_TRIG, -1, 1)]))
        check(False, 'a modulator triggering one refused')
    except RuntimeError:
        check(True, 'a modulator triggering one refused')
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
