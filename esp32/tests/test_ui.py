"""The box's screens: what a box answers about a virtual pedal is shown, tapped and checked. No hardware.

    python esp32/tests/test_ui.py BOX_HOST UI_SHOT FIRMWARE [PICTURES_DIR]
"""
import json
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_box                                                 # noqa: E402
from waveod_studio import protocol as P                         # noqa: E402
from waveod_studio.remote import client                         # noqa: E402


def answers(box_host, firmware):
    """the state (with an unsaved change, so that SAVE shows) and the preset list of a box"""
    test_box.BOX, test_box.FIRMWARE = box_host, firmware
    box = test_box.Box()
    try:
        creds, _, _ = test_box.pair(box)
        api = client.RemoteApi(creds)
        api.start()
        assert api.wait(10)
        api.call('run_action', [dict(type='block', position=1)])
        state, presets = api.call('live_state')['result'], api.call('presets')['result']
        api.close()
    finally:
        box.close()
    return state, presets


def main(box_host, ui_shot, firmware, pictures=None):
    if not os.path.exists(firmware):
        print('skipped: no firmware file')
        return 77
    state, presets = answers(box_host, firmware)
    assert state['preset']['modified']
    with tempfile.TemporaryDirectory() as tmp:
        files = []
        for name, data in (('state', state), ('presets', presets)):
            files.append(os.path.join(tmp, name + '.json'))
            with open(files[-1], 'w', encoding='utf-8') as f:
                json.dump(data, f, ensure_ascii=False)
        out = pictures or tmp
        os.makedirs(out, exist_ok=True)
        said = subprocess.run([ui_shot, out] + files, check=True, capture_output=True, text=True).stdout
    calls = [line.split(' ', 2)[1:] for line in said.splitlines() if line.startswith('call ')]
    calls = [(name, json.loads(args)) for name, args in calls]
    index, bpm = state['preset']['index'], state['bpm']
    lines = said.splitlines()
    assert [x for x in lines if x.startswith('backlight')] == ['backlight 0', 'backlight 1'], said
    assert lines[-1] == 'tap 104 138' or lines[-1] == 'backlight 1', said
    kept = [json.loads(x.split(' ', 1)[1]) for x in lines if x.startswith('saved')]
    assert kept[-1] == dict(theme=0, bright=100, warmth=0, after=1, off=1), kept
    want = [('run_action', [dict(type='block', position=1)]),
            ('run_action', [dict(type='scene', n=1)]),
            ('run_action', [dict(type='preset_step', by=1)]),
            ('run_action', [dict(type='bpm', value=bpm + 1)]),
            ('edit', [P.EDIT_SAVE, index]),                     # once: cancelled the first time
            ('presets', []),
            ('load', [(index // 20 + 1) * 20]),
            ('net.on', [1]),
            ('net.scan', []),
            ('net.join', None),                             # the password as typed
            ('net.scan', []),
            ('net.join', ['Caf"e', '']),
            ('net.pair_open', []),
            ('net.pair_answer', [1, 4207]),
            ('net.device_level', ['a' * 16, 'edit']),
            ('net.device_remove', ['a' * 16]),
            ('net.password', None),
            ('net.power_after', [15]),
            ('net.update_open', []),
            ('net.reset', [])]                                  # once: cancelled the first time
    typed = next(args for name, args in calls if name == 'net.join')
    assert typed[0] == 'Home' and len(typed[1]) == 8 and len(set(typed[1])) == 1, typed
    want[want.index(('net.join', None))] = ('net.join', typed)
    secret = next(args for name, args in calls if name == 'net.password')
    assert len(secret[0]) == 8, secret
    want[want.index(('net.password', None))] = ('net.password', secret)
    assert calls == want, '\n'.join([said, str(calls), str(want)])
    print('screens: %d calls as expected' % len(calls))
    return 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
