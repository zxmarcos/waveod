"""The remote service against the firmware in the emulator: what a phone does, read back from the pedal. Needs
`cryptography`, unicorn, capstone and a built firmware (its ELF beside it). No pedal.
python tests/test_remote_emu.py WAVEOD.bin"""
import os
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
_home = tempfile.mkdtemp()
os.environ.update(HOME=_home, USERPROFILE=_home, APPDATA=_home)
FW = next((a for a in sys.argv[1:] if a.endswith('.bin')), os.environ.get('WAVEOD_FW'))
if not FW:
    print('skipped: give the firmware to emulate (WAVEOD.bin)')
    sys.exit(0)
from waveod_studio.usb import htmidi                                        # noqa: E402
htmidi.list_ports = lambda: ([], [])
from waveod_studio import webapp                                            # noqa: E402
from waveod_studio.remote import client, host                               # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what), flush=True)
    failed += not cond


def main():
    api = webapp.Api(FW)
    serving = host.Host(api, folder=tempfile.mkdtemp(), announce=False)
    serving.store.update(lambda d: d.update(enabled=True, port=0))
    api._booted.wait()
    check(api.status()['phase'] == 'connected', 'the emulated pedal: %s' % api.status())
    check(serving.start(), 'served (%s)' % serving.error)

    serving.pair_start()
    out = {}
    t = threading.Thread(target=lambda: out.update(creds=client.pair(
        '127.0.0.1', serving.server.port, dict(name='emu test', platform='test'), lambda c: None)))
    t.start()
    while not serving.pair_state()['code']:
        time.sleep(0.05)
    serving.pair_answer(True, serving.pair_state()['code'])
    t.join(20)
    events = []
    phone = client.RemoteApi(out['creds'], on_event=lambda n, d: events.append(d))
    phone.subscribe(['state'])
    phone.start()
    check(phone.wait(20), 'paired and connected')

    def call(name, *args):
        r = phone.call(name, list(args), timeout=120)
        if not r['ok']:
            check(False, '%s%r: %s' % (name, args, r['message']))
        return r.get('result')

    def passes(seconds):
        api._call(lambda p: p.port.wait(seconds))     # the emulated pedal's time passes only when it is run

    def act(**action):
        call('run_action', action)
        passes(0.4)
        return call('live_state')

    s = act(type='preset', index=8)
    check(s['preset']['index'] == 8 and s['preset']['label'] == '03A', 'preset 03A: %s' % s['preset'])
    s = act(type='preset_step', by=1)
    check(s['preset']['index'] == 9, 'preset up')
    b = s['blocks'][0]
    s = act(type='block', position=1, set='toggle')
    check(s['blocks'][0]['on'] != b['on'] and s['preset']['modified'], 'first block toggled, preset modified')
    s = act(type='volume', value=42)
    check(s['volume'] == 42, 'volume')
    s = act(type='bpm', value=133)
    check(s['bpm'] == 133, 'tempo: %s' % s['bpm'])
    s = act(type='scene', n=2)
    check(s['scene']['active'] == 2, 'scene 3')

    call('load', 0)
    passes(0.5)
    act(type='mode', mode='preset')
    s = act(type='footswitch', keys=['C'])
    check(s['preset']['index'] == 2, 'footswitch C in preset mode plays the bank\'s third preset: %s' % s['preset'])
    s = act(type='footswitch', keys=['B'])
    check(s['preset']['index'] == 1, 'and B the second')
    s = act(type='footswitch', keys=['UP'])
    s = act(type='footswitch', keys=['A'])
    check(s['preset']['index'] == 4, 'bank up then A: %s' % s['preset'])
    s = act(type='midi_pc', program=20)
    check(s['preset']['index'] == 20, 'program change 20: %s' % s['preset'])
    s = act(type='midi_cc', cc=30, value=1)
    check(s['scene']['active'] == 1, 'CC 30 calls scene 2 (the MIDI the pedal echoes back is ignored)')
    check(events and events[-1]['preset']['index'] == 20, 'the state was pushed')
    r = phone.call('edit', [11, 0], timeout=30)
    check(not r['ok'] and r['code'] == 'remote.not_allowed', 'saving refused at the play level')

    full(serving, phone, call)

    phone.close()
    serving.close('quit')
    api._close()
    print('%d failed' % failed)
    return 1 if failed else 0


def full(serving, phone, call):
    """the full level: a preset saved to a file, deleted and put back from it; a backup; the other screens' reads"""
    serving.set_level(serving.store.devices()[0]['id'], 'full')
    end = time.monotonic() + 20
    while not (phone.welcome and phone.welcome['level'] == 'full') and time.monotonic() < end:
        time.sleep(0.05)
    check(phone.wait(20) and phone.welcome['level'] == 'full', 'full')

    r = phone.call('export_preset', [4], timeout=300)
    check(r['ok'] and r.get('files'), 'a preset exported: %s' % r.get('message', ''))
    name, data = r['files'][0]['name'], phone.download(r['files'][0]['file'])
    check(name.endswith('.wvpack') and len(data) > 100, 'downloaded: %s, %d bytes' % (name, len(data)))
    before = call('preset', 4)['name']
    call('erase', 4)
    check(call('preset', 4)['name'] != before or call('preset', 4)['origin'] == 2, 'deleted')
    handle = phone.upload(name, data)
    r = phone.call('pick_preset', files=[handle], timeout=120)
    check(r['ok'] and r['result']['pack'], 'picked: %s' % r.get('message', ''))
    r = phone.call('import_pack', [4, r['result']['path'], {}], timeout=300)
    check(r['ok'] and call('preset', 4)['name'] == before, 'imported back: %s' % r.get('message', ''))

    r = phone.call('backup', timeout=900)
    check(r['ok'] and r.get('files') and r['result']['presets'] > 0, 'backed up: %s' % r.get('message', ''))
    for op in ('memory', 'irs', 'clones', 'drums', 'global_controls', 'theme_palettes', 'pedal_info'):
        r = phone.call(op, timeout=300)
        check(r['ok'], '%s %s' % (op, r.get('message', '')))


if __name__ == '__main__':
    sys.exit(main())
