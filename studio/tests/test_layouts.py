"""The remote control surfaces (specs/010-remote-service): the layouts kept, and what each button sends to the pedal.
A stand-in pedal records the calls and the MIDI bytes. No pedal. python tests/test_layouts.py"""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
_home = tempfile.mkdtemp()
os.environ.update(HOME=_home, USERPROFILE=_home, APPDATA=_home)
from waveod_studio.usb import htmidi                                        # noqa: E402
htmidi.list_ports = lambda: ([], [])                                        # a connected pedal is never touched
from waveod_studio import protocol as P, webapp                             # noqa: E402
from waveod_studio.api.errors import error_code                             # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class FakePort:
    def __init__(self, log):
        self.log = log

    def send(self, data):
        self.log.append(('midi', bytes(data).hex(' ')))

    def wait(self, seconds):
        self.log.append(('wait', round(seconds, 2)))


class FakePedal:
    name = 'fake'

    def __init__(self):
        self.log = []
        self.port = FakePort(self.log)
        self.midi = dict(midi_source=dict(value=2), midi_usb=dict(value=0), fs_hold=dict(value=12))
        self.result = 0

    def rig(self):
        return dict(gen=7, loads=2, index=5, dirty=True, volume=60, tempo=90, bpm=120, name='CLEAN', order=[4, 2],
                    scene=dict(active=1, names=['A', 'B', 'C', 'D']),
                    blocks=[dict(slot=2, name='Room', type='RVB', menu=9, on=False),
                            dict(slot=4, name='Screamer', type='DRV', menu=2, on=True)])

    def edit(self, op, a=0, b=0, c=0, value=0.0, text=None):
        self.log.append(('edit', op, a, b, value))
        return dict(result=self.result, gen=8)

    def load(self, index):
        self.log.append(('load', index))

    def settings(self):
        return self.midi

    def controls(self, buttons=()):
        self.log.append(('press', tuple(buttons)))


def connected():
    api = webapp.Api()
    api._standby = True                      # the watcher leaves the stand-in alone
    pedal = FakePedal()
    api._pedal = pedal
    api._set('connected', '', version='0.6.9', protocol=31)
    return api, pedal


def does(api, pedal, action):
    pedal.log.clear()
    api.run_action(action)
    return list(pedal.log)


def raises(fn, *a):
    try:
        fn(*a)
    except Exception as e:                   # noqa: BLE001 - its code is what is checked
        return error_code(e)
    return ''


def main():
    api, pedal = connected()

    s = api.live_state()
    check(s['preset'] == dict(index=5, label='02B', name='CLEAN', modified=True) and s['bpm'] == 120
          and [(b['position'], b['slot'], b['type'], b['menu'], b['on']) for b in s['blocks']]
          == [(1, 4, 'DRV', 2, True), (2, 2, 'RVB', 9, False)],
          'the state: the preset, its blocks in signal order')
    with api._lock:
        check(api.live_state() == s, 'while another call has the pedal: the state read before')
    api._set('searching', 'gone')
    check(set(api.live_state()) == {'pedal'}, 'no pedal: only that')
    api._set('connected', '')

    # ------------------------------------------------------------ the layouts
    rows = api.layouts()['layouts']
    check([x['id'] for x in rows] == ['presets', 'stomp', 'scenes'] and [x['kind'] for x in rows] ==
          ['presets', 'stomp', 'scenes'], 'Presets, Stomp and Scenes without setting anything up')
    tap = dict(id='t', label='Tap', colour=3, action=dict(type='tap'))
    saved = api.layout_save(dict(id='presets', columns=4, options=dict(setlist=[3, 1], style={'A': dict(colour=2)}),
                                 buttons=[tap]))
    check(saved['columns'] == 4 and saved['options']['setlist'] == [3, 1] and api.layouts()['layouts'][0] == saved,
          'a default changed is kept')
    mine = api.layout_save(dict(id='live', name='Live', buttons=[dict(id='v', label='Vol',
                                                                     action=dict(type='volume'))]))
    check(mine['kind'] == 'custom' and mine['buttons'][0]['action'] == dict(type='volume')
          and api.layouts()['layouts'][-1] == mine, 'one of your own, a slider kept without a value')
    api.layout_delete('presets')
    check(api.layouts()['layouts'][0] == dict(id='presets', kind='presets', name='', columns=2, options={},
                                              buttons=[]), 'a default deleted is as it came')
    api.layout_delete('live')
    check(len(api.layouts()['layouts']) == 3, 'your own deleted is gone')
    bad = [dict(), dict(id='../x'), dict(id='a', kind='stomp'), dict(id='a', columns=99), dict(id='a', name='x' * 25),
           dict(id='a', buttons=[tap] * 2), dict(id='a', buttons=[dict(tap, id=str(n)) for n in range(49)]),
           dict(id='a', buttons=[dict(tap, action=dict(type='erase'))])]
    check(all(raises(api.layout_save, d) == 'py.action_bad' for d in bad), 'anything else is refused')
    for n in range(29):
        api.layout_save(dict(id='c%d' % n))
    check(raises(api.layout_save, dict(id='one-more')) == 'py.layouts_full', 'no more than 32')
    with open(api._layout_file(), 'w') as f:
        f.write('{"layouts": [{"id": "ok"}, 7, {"id": "bad", "columns": "x"}]}')
    check([x['id'] for x in api.layouts()['layouts']] == ['presets', 'stomp', 'scenes', 'ok'],
          'a damaged entry does not take the others')

    # ------------------------------------------------------------ actions
    check(does(api, pedal, dict(type='preset', index=12)) == [('load', 12)], 'preset')
    check(does(api, pedal, dict(type='preset_step', by=-1)) == [('load', 4)], 'preset down')
    check(does(api, pedal, dict(type='scene', n=2)) == [('edit', P.EDIT_SCENE_PICK, 2, 0, 0.0)], 'scene')
    check(does(api, pedal, dict(type='block', block='RVB')) == [('edit', P.EDIT_ON, 2, 1, 0.0)], 'block: toggled on')
    check(does(api, pedal, dict(type='block', position=1, set='off')) == [('edit', P.EDIT_ON, 4, 0, 0.0)],
          'block by position')
    check(raises(api.run_action, dict(type='block', block='WAH')) == 'py.action_no_block'
          and raises(api.run_action, dict(type='block', position=9)) == 'py.action_no_block', 'no such block')
    check(does(api, pedal, dict(type='volume', value=70)) == [('edit', P.EDIT_VOLUME, 70, 0, 0.0)]
          and does(api, pedal, dict(type='bpm', value=99)) == [('edit', P.EDIT_BPM, 99, 0, 0.0)], 'volume and tempo')
    check(does(api, pedal, dict(type='parameter', block='DRV', k=2, value=0.5)) == [('edit', P.EDIT_PARAM, 4, 2, 0.5)],
          'a parameter')
    pedal.result = -21
    check(raises(api.run_action, dict(type='scene', n=0)) == 'py.action_refused', 'the pedal refusing is told')
    pedal.result = 0

    log = does(api, pedal, dict(type='footswitch', keys=['A', 'B']))
    check(log == [('press', ('A', 'B')), ('wait', 0.08), ('press', ()), ('wait', 0.08)], 'footswitches: pressed, let go')
    log = does(api, pedal, dict(type='footswitch', keys=['FS1'], long=True))
    held = sum(w for k, w in log[:-2] if k == 'wait')
    check(1.4 < held < 1.6 and log[-2] == ('press', ()) and log.count(('press', ('FS1',))) == 2,
          "a long press: the pedal's own length, kept alive: %.2f s" % held)
    for keys in (['SAVE'], ['MENU'], [], ['A', 'B', 'C'], ['A', 'A'], 'A'):
        check(raises(api.run_action, dict(type='footswitch', keys=keys)) == 'py.action_bad', 'no press of %r' % (keys,))

    check(does(api, pedal, dict(type='tap')) == [('midi', 'b0 46 7f')], 'tap: CC 70')
    check(does(api, pedal, dict(type='tuner', set='off')) == [('midi', 'b0 3a 00')], 'tuner: CC 58')
    check([does(api, pedal, dict(type='looper', cmd=c))[0][1] for c in ('record', 'stop', 'play', 'undo', 'erase')]
          == ['b0 3c 7f', 'b0 3e 00', 'b0 3e 7f', 'b0 3f 7f', 'b0 40 7f'], 'the looper')
    check(does(api, pedal, dict(type='mode', mode='scenes')) == [('midi', 'b0 1f 02')]
          and does(api, pedal, dict(type='ctrl', n=4)) == [('midi', 'b0 4a 7f')]
          and does(api, pedal, dict(type='knob', n=2, value=33)) == [('midi', 'b0 12 21')], 'mode, CTRL, quick knob')
    pedal.midi['midi_usb']['value'] = 5
    check(does(api, pedal, dict(type='midi_cc', cc=30, value=2)) == [('midi', 'b4 1e 02')]
          and does(api, pedal, dict(type='midi_pc', program=9, channel=16)) == [('midi', 'cf 09')],
          "MIDI on the pedal's USB channel, or the one given")
    two = dict(type='midi_cc', cc=20, value=127, value2=0)
    check([does(api, pedal, two)[0][1] for _ in range(3)] == ['b4 14 7f', 'b4 14 00', 'b4 14 7f'],
          'two values take turns')
    for bad in (dict(type='midi_cc', cc=0, value=1), dict(type='midi_cc', cc=123, value=0),
                dict(type='midi_cc', cc=1, value=128), dict(type='midi_cc', cc=1.5, value=1),
                dict(type='midi_cc', cc=1, value=True), dict(type='midi_pc', program=-1),
                dict(type='midi_pc', program=1, channel=17), dict(type='sysex', data='f0'),
                dict(type='volume'), dict(type='volume', value=101), dict(type='preset', index=240),
                dict(type='preset_step', by=0), 'tap', None):
        check(raises(api.run_action, bad) == 'py.action_bad', 'refused: %r' % (bad,))
    pedal.midi['midi_source']['value'] = 0
    pedal.log.clear()
    check(raises(api.run_action, dict(type='tap')) == 'py.midi_not_usb' and not pedal.log,
          'a pedal that takes MIDI from the jack only says so')
    api._close()
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
