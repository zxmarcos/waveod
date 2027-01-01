# Author: Matt Lalumiere
"""The assistant connector (studio/waveod_studio/assistant/box.py) against the box's firmware on a computer and an
emulated pedal: pairing as the person would allow it, then each tool. No pedal and no board.
python test_mcp.py BOX_HOST FIRMWARE"""
import json
import os
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'studio'))
_home = tempfile.mkdtemp()
os.environ.update(HOME=_home, USERPROFILE=_home, APPDATA=_home, XDG_DATA_HOME=_home)

import test_box                                                             # noqa: E402
from waveod_studio.assistant import box as connector, mcp                   # noqa: E402


def main(box_host, firmware):
    if not os.path.exists(firmware):
        print('skipped: no firmware file')
        return 77
    test_box.BOX, test_box.FIRMWARE = box_host, firmware
    box = test_box.Box()

    def use(name, **args):
        r = mcp.answer(dict(jsonrpc='2.0', id=1, method='tools/call', params=dict(name=name, arguments=args)),
                       connector.TOOLS, connector.tool)['result']
        return r['isError'], r['content'][0]['text']

    def state(**args):
        bad, text = use('get_state', **args)
        assert not bad, text
        return json.loads(text)

    try:
        bad, text = use('get_state')
        assert bad and 'box-pair' in text, text                              # nothing before pairing
        box.say('open')
        said = []
        t = threading.Thread(target=connector.pair, args=('127.0.0.1', box.port, False, said.append))
        t.start()
        deadline = time.time() + 20
        while not said and time.time() < deadline:
            time.sleep(0.05)
        time.sleep(0.5)
        box.say('allow')
        t.join(20)
        assert len(said) == 2, said
        assert os.stat(connector.state_file()).st_mode & 0o77 == 0 or os.name == 'nt'

        listed = mcp.answer(dict(jsonrpc='2.0', id=1, method='tools/list'), connector.TOOLS, connector.tool)
        assert not [t for t in listed['result']['tools'] if 'save' in t['name']]

        first = state()
        assert first['pedal']['phase'] == 'connected' and first['blocks'], first
        bad, text = use('list_presets')
        assert not bad and json.loads(text), text
        assert use('load_preset', index=20) == (False, '{"done": true}')
        assert state()['preset']['index'] == 20
        block = state()['blocks'][0]
        bad, text = use('get_block', slot=block['slot'])
        assert not bad, text
        assert not use('set_block', position=block['position'], on=not block['on'])[0]
        assert state()['blocks'][0]['on'] != block['on']
        assert not use('set_tempo', bpm=121)[0] and state()['bpm'] == 121
        assert not use('set_volume', value=40)[0] and state()['volume'] == 40
        assert not use('set_scene', scene=1)[0] and state()['scene']['active'] == 1
        now = state()['blocks'][0]
        bad, text = use('set_parameter', block=now['type'], k=0, value=10)
        assert not bad, text
        assert use('set_tempo')[0] and use('nothing')[0]
    finally:
        connector.close()
        box.say('quit')
    print('ok')
    return 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:3]))
