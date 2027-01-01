"""The remote control surfaces (specs/010-remote-service): what plays right now, the layouts and what their buttons
do. Plain operations of the API, so a phone on the cable does the same as one on the network."""
import json
import math
import os
import re
import time

from waveod_studio import protocol as P
from waveod_studio import wvpreset as WP
from waveod_studio.api.base import Host
from waveod_studio.api.errors import ApiError
from waveod_studio.i18n import tr
from waveod_studio.paths import data_dir

FILE = 'layouts.json'
DEFAULTS = ('presets', 'stomp', 'scenes')
MAX_LAYOUTS, MAX_BUTTONS, MAX_TEXT = 32, 48, 24
FOOTSWITCHES = ('A', 'B', 'C', 'D', 'UP', 'DOWN', 'FS1', 'FS2')     # of protocol.BUTTONS: no other may be pressed
PRESS_S, LONG_EXTRA_S = 0.08, 0.25
MODES = ('preset', 'stomp', 'scenes')
LOOPER = dict(record=(60, 127), stop=(62, 0), play=(62, 127), undo=(63, 127), erase=(64, 127))
CC_MODE, CC_TAP, CC_TUNER, CC_DRUMS, CC_KNOB, CC_CTRL = 31, 70, 58, 93, (16, 18, 20), 71
ADJUSTING = ('bpm', 'volume', 'parameter', 'knob')                  # sliders: stored without a value
ID = re.compile(r'^[A-Za-z0-9_-]{1,32}$')


def _bad():
    return ApiError('py.action_bad', tr('py.action_bad'))


def _number(a, name, lo, hi, default=None):
    v = a.get(name, default)
    if isinstance(v, bool) or not isinstance(v, (int, float)) or not math.isfinite(v) or v != int(v) \
            or not lo <= v <= hi:
        raise _bad()
    return int(v)


def _word(a, name, words):
    v = a.get(name)
    if v not in words:
        raise _bad()
    return v


def _text(v):
    if not isinstance(v, str) or len(v) > MAX_TEXT:
        raise _bad()
    return v


def check_action(a, stored=False):
    """the action as it is kept and run; raises on anything else. `stored`: a button's, where a slider has no value"""
    if not isinstance(a, dict):
        raise _bad()
    t = a.get('type')
    out = dict(type=t)
    if t == 'preset':
        out['index'] = _number(a, 'index', 0, 239)
    elif t == 'preset_step':
        out['by'] = _number(a, 'by', -1, 1)
        if not out['by']:
            raise _bad()
    elif t == 'scene':
        out['n'] = _number(a, 'n', 0, 3)
    elif t == 'block':
        out['set'] = _word(a, 'set', ('toggle', 'on', 'off')) if 'set' in a else 'toggle'
        if 'position' in a:
            out['position'] = _number(a, 'position', 1, 12)
        else:
            out['block'] = _text(a.get('block'))
    elif t == 'footswitch':
        keys = a.get('keys')
        if not isinstance(keys, list) or not 1 <= len(keys) <= 2 or len(set(map(str, keys))) != len(keys) \
                or any(k not in FOOTSWITCHES for k in keys):
            raise _bad()
        out['keys'] = list(keys)
        out['long'] = a.get('long') is True
    elif t == 'mode':
        out['mode'] = _word(a, 'mode', MODES)
    elif t == 'tap':
        pass
    elif t in ('tuner', 'drums'):
        out['set'] = _word(a, 'set', ('on', 'off'))
    elif t == 'looper':
        out['cmd'] = _word(a, 'cmd', tuple(LOOPER))
    elif t == 'ctrl':
        out['n'] = _number(a, 'n', 1, 4)
    elif t in ADJUSTING:
        if t == 'parameter':
            out['block'] = _text(a.get('block'))
            out['k'] = _number(a, 'k', 0, 63)
        elif t == 'knob':
            out['n'] = _number(a, 'n', 1, 3)
        if not stored or 'value' in a:
            if t == 'parameter':
                v = a.get('value')
                if isinstance(v, bool) or not isinstance(v, (int, float)) or not math.isfinite(v) or abs(v) > 1e9:
                    raise _bad()
                out['value'] = float(v)
            else:
                lo, hi = (40, 300) if t == 'bpm' else (0, 100)
                out['value'] = _number(a, 'value', lo, hi)
    elif t in ('midi_cc', 'midi_pc'):
        if t == 'midi_cc':
            out['cc'] = _number(a, 'cc', 1, 119)             # not bank select (0), not the channel mode messages
            out['value'] = _number(a, 'value', 0, 127)
            if a.get('value2') is not None:
                out['value2'] = _number(a, 'value2', 0, 127)
        else:
            out['program'] = _number(a, 'program', 0, 127)
        if a.get('channel') is not None:
            out['channel'] = _number(a, 'channel', 1, 16)
    else:
        raise _bad()
    return out


def _check_style(v):
    if not isinstance(v, dict):
        raise _bad()
    out = {}
    if 'label' in v:
        out['label'] = _text(v['label'])
    if 'colour' in v:
        out['colour'] = _number(v, 'colour', 0, 7)
    if 'order' in v:
        out['order'] = _number(v, 'order', 0, 255)
    if 'hidden' in v:
        out['hidden'] = v['hidden'] is True
    return out


def check_layout(d):
    """a layout as it is kept; raises on anything else"""
    if not isinstance(d, dict) or not isinstance(d.get('id'), str) or not ID.match(d['id']):
        raise _bad()
    lid = d['id']
    kind = lid if lid in DEFAULTS else 'custom'
    if d.get('kind', kind) != kind:
        raise _bad()
    options = d.get('options') or {}
    if not isinstance(options, dict):
        raise _bad()
    opts = {}
    if kind == 'presets' and options.get('setlist') is not None:
        s = options['setlist']
        if not isinstance(s, list) or len(s) > 240:
            raise _bad()
        opts['setlist'] = [_number(dict(i=i), 'i', 0, 239) for i in s]
    if kind == 'stomp':
        hidden = options.get('hidden') or []
        if not isinstance(hidden, list) or len(hidden) > MAX_BUTTONS:
            raise _bad()
        if hidden:
            opts['hidden'] = [_text(x) for x in hidden]
        if options.get('ctrl') is True:
            opts['ctrl'] = True
    style = options.get('style') or {}
    if kind != 'custom' and style:
        if not isinstance(style, dict) or len(style) > 64:
            raise _bad()
        opts['style'] = {_text(k): _check_style(v) for k, v in style.items()}
    buttons = d.get('buttons') or []
    if not isinstance(buttons, list) or len(buttons) > MAX_BUTTONS:
        raise _bad()
    out, seen = [], set()
    for b in buttons:
        if not isinstance(b, dict) or not isinstance(b.get('id'), str) or not ID.match(b['id']) or b['id'] in seen:
            raise _bad()
        seen.add(b['id'])
        out.append(dict(id=b['id'], label=_text(b.get('label', '')), colour=_number(b, 'colour', 0, 7, 0),
                        action=check_action(b.get('action'), stored=True)))
    return dict(id=lid, kind=kind, name=_text(d.get('name', '')), columns=_number(d, 'columns', 1, 8, 2),
                options=opts, buttons=out)


def default_layout(lid):
    return dict(id=lid, kind=lid, name='', columns=2, options={}, buttons=[])


class LayoutOps(Host):
    """needs of its host: status(), _lock, edit(), load()"""
    _live = None                                    # the last state read, for while the pedal is busy
    _midi_next = None                               # {(channel, cc, value, value2): send value2 next}

    # ------------------------------------------------------------------ what plays
    def live_state(self):
        """what plays now: dict(pedal={phase, message, code, version, protocol}) and, while connected,
        preset {index, label, name, modified}, volume, bpm, scene {active, names}, blocks [{slot, position, name,
        type, menu, on}], gen and loads. Never waits behind another call: then the state read before."""
        s = self.status()
        pedal = {k: s[k] for k in ('phase', 'message', 'code', 'version', 'protocol')}
        if s['phase'] != 'connected':
            self._live = None
            return dict(pedal=pedal)
        if self._lock.locked():
            return self._live or dict(pedal=pedal)
        rig = self._call(lambda p: p.rig())
        blocks = {b['slot']: b for b in rig['blocks']}
        order = [s for s in rig['order'] if s in blocks]
        index = rig['index']
        self._live = dict(
            pedal=pedal,
            preset=dict(index=index, label=WP.preset_label(index) if index < 240 else '', name=rig['name'],
                        modified=rig['dirty']),
            volume=rig['volume'], bpm=rig.get('bpm', rig['tempo']),
            scene=dict(active=rig['scene']['active'], names=rig['scene']['names']),
            blocks=[dict(slot=s, position=n + 1, name=blocks[s]['name'], type=blocks[s]['type'], menu=blocks[s]['menu'],
                         on=blocks[s]['on'])
                    for n, s in enumerate(order)],
            gen=rig['gen'], loads=rig['loads'])
        return self._live

    # ------------------------------------------------------------------ the layouts
    def _layout_file(self):
        return os.path.join(data_dir(), FILE)

    def _kept_layouts(self):
        try:
            with open(self._layout_file(), encoding='utf-8') as f:
                rows = json.load(f)['layouts']
        except (OSError, ValueError, KeyError, TypeError):
            return {}
        out = {}
        for d in rows if isinstance(rows, list) else []:
            try:
                x = check_layout(d)
            except (ApiError, TypeError):
                continue                            # one damaged entry does not take the rest with it
            out[x['id']] = x
        return out

    def _keep_layouts(self, rows):
        path = self._layout_file()
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path + '.new', 'w', encoding='utf-8') as f:
            json.dump(dict(version=1, layouts=list(rows.values())), f, indent=1, ensure_ascii=False)
        os.replace(path + '.new', path)

    def layouts(self):
        """the remote control surfaces: dict(layouts=[...]), Presets, Stomp and Scenes first, then the person's own"""
        kept = self._kept_layouts()
        rows = [kept.pop(i, None) or default_layout(i) for i in DEFAULTS]
        return dict(layouts=rows + list(kept.values()))

    def layout_save(self, layout):
        """add the layout, or replace the one with its id; the layout as kept"""
        x = check_layout(layout)
        rows = self._kept_layouts()
        if x['id'] not in rows and x['id'] not in DEFAULTS \
                and sum(i not in DEFAULTS for i in rows) >= MAX_LAYOUTS - len(DEFAULTS):
            raise ApiError('py.layouts_full', tr('py.layouts_full', n=MAX_LAYOUTS))
        rows[x['id']] = x
        self._keep_layouts(rows)
        return x

    def layout_delete(self, id):
        """remove a layout of the person's own; Presets, Stomp and Scenes go back to how they came"""
        rows = self._kept_layouts()
        if rows.pop(str(id), None) is not None:
            self._keep_layouts(rows)

    # ------------------------------------------------------------------ what a button does
    def run_action(self, action):
        """do what one button of a layout does (specs/010-remote-service/data-model.md): presets, scenes, blocks,
        sliders, the pedal's footswitches, and MIDI control and program changes"""
        a = check_action(action)
        t = a['type']
        if t == 'preset':
            self.load(a['index'])
        elif t == 'preset_step':
            self._call(lambda p: p.load((p.rig()['index'] + a['by']) % 240))
        elif t == 'scene':
            self._done(self.edit(P.EDIT_SCENE_PICK, a['n']))
        elif t == 'volume':
            self._done(self.edit(P.EDIT_VOLUME, a['value']))
        elif t == 'bpm':
            self._done(self.edit(P.EDIT_BPM, a['value']))
        elif t in ('block', 'parameter'):
            self._call(lambda p: self._block_action(p, a))
        elif t == 'footswitch':
            self._call(lambda p: self._press(p, a))
        else:
            self._call(lambda p: self._midi_action(p, a))

    @staticmethod
    def _done(reply):
        if reply.get('result', 0) < 0:
            raise ApiError('py.action_refused', tr('py.action_refused'))

    def _block_action(self, p, a):
        rig = p.rig()
        blocks = {b['slot']: b for b in rig['blocks']}
        order = [s for s in rig['order'] if s in blocks]
        if 'position' in a:
            slot = order[a['position'] - 1] if a['position'] <= len(order) else None
        else:
            slot = next((s for s in order if blocks[s]['type'] == a['block']), None)
        if slot is None:
            raise ApiError('py.action_no_block', tr('py.action_no_block'))
        if a['type'] == 'parameter':
            self._done(p.edit(P.EDIT_PARAM, slot, a['k'], 0, a['value']))
        else:
            on = not blocks[slot]['on'] if a['set'] == 'toggle' else a['set'] == 'on'
            self._done(p.edit(P.EDIT_ON, slot, int(on)))

    def _press(self, p, a):
        """the footswitches as a foot would: held a moment, or long enough for the pedal's long press"""
        hold = PRESS_S
        if a['long']:
            tenths = p.settings().get('fs_hold', {}).get('value') or 7
            hold = tenths / 10 + LONG_EXTRA_S
        try:
            p.controls(a['keys'])
            while hold > 0:
                self._pass(p, min(hold, 1.0))
                hold -= 1.0
                if hold > 0:
                    p.controls(a['keys'])       # the pedal lets go by itself after 2 s
        finally:
            p.controls()
            self._pass(p, PRESS_S)              # seen as released before the next press

    @staticmethod
    def _pass(p, seconds):
        wait = getattr(p.port, 'wait', None)    # the emulator's time only passes when it is run
        wait(seconds) if wait else time.sleep(seconds)

    def _midi_action(self, p, a):
        s = p.settings()
        if s.get('midi_source', {}).get('value') == 0:          # TRS jack only
            raise ApiError('py.midi_not_usb', tr('py.midi_not_usb'))
        channel = a.get('channel') or s.get('midi_usb', {}).get('value') or 1
        t = a['type']
        if t == 'midi_pc':
            p.port.send(bytes([0xC0 | (channel - 1), a['program']]))
            return
        if t == 'midi_cc':
            cc, value = a['cc'], a['value']
            if 'value2' in a:
                if self._midi_next is None:
                    self._midi_next = {}
                key = (channel, cc, a['value'], a['value2'])
                second = self._midi_next.get(key, False)
                value = a['value2'] if second else value
                self._midi_next[key] = not second
        elif t == 'mode':
            cc, value = CC_MODE, MODES.index(a['mode'])
        elif t == 'tap':
            cc, value = CC_TAP, 127
        elif t == 'tuner':
            cc, value = CC_TUNER, 127 if a['set'] == 'on' else 0
        elif t == 'drums':
            cc, value = CC_DRUMS, 127 if a['set'] == 'on' else 0
        elif t == 'looper':
            cc, value = LOOPER[a['cmd']]
        elif t == 'ctrl':
            cc, value = CC_CTRL + a['n'] - 1, 127
        else:                                                   # knob
            cc, value = CC_KNOB[a['n'] - 1], a['value']
        p.port.send(bytes([0xB0 | (channel - 1), cc, value]))
