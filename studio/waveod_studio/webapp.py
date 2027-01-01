"""waveod Studio's new interface: the page in ui/ (Svelte, built into waveod_studio/web by `npm run build`) in a
pywebview window, talking to the pedal through this module.

    python -m waveod_studio --web                     the pedal on USB
    python -m waveod_studio --web --emu FW.bin        the firmware in the emulator (tools/emu.py)
    python -m waveod_studio --web --dev               the page from Vite's dev server (cd ui && npm run dev)

The page calls the methods of Api (window.pywebview.api); they reach the pedal one at a time. The port stays
open while the window is: close the original editor first, the MIDI port is exclusive.
"""
import argparse
import io
import json
import os
import re
import struct
import subprocess
import sys
import threading
import time
import webbrowser

from waveod_studio import vault
from waveod_studio import paths
from waveod_studio import backup as B
from waveod_studio import bench as BN
from waveod_studio import compare as CMP
from waveod_studio import controls as CT
from waveod_studio import editors as ED
from waveod_studio import flashmap as FM
from waveod_studio import i18n as I18N
from waveod_studio import level as LV
from waveod_studio import nam as NAM
from waveod_studio import native as NV
from waveod_studio import pack as PK
from waveod_studio import protocol as P
from waveod_studio import reamp as RP
from waveod_studio import tone3000 as T3K
from waveod_studio import updates as UP
from waveod_studio import wvfxpkg as FXP
from waveod_studio import wvlib as WL
from waveod_studio import wvpreset as WP
from waveod_studio.api.assistant import AssistantOps
from waveod_studio.api.local_model import LocalModelOps
from waveod_studio.assistant.local import SERVER as LOCAL_SERVER
from waveod_studio.api.drums import DrumOps
from waveod_studio.api.favorites import FavoriteOps
from waveod_studio.api.files import file_types
from waveod_studio.api.layouts import LayoutOps
from waveod_studio.api.library import LibraryOps
from waveod_studio.api.media import MediaOps
from waveod_studio.api.remote import RemoteOps
from waveod_studio.api.sounds import SoundOps
from waveod_studio.api.storage import StorageOps
from waveod_studio.api.themes import ThemeOps
from waveod_studio.api.views import module_view
from waveod_studio.door import door, key_script
from waveod_studio.i18n import tr
from waveod_studio.remote import autostart, owner
from waveod_studio.usb import fastupdate
from waveod_studio.remote import files as remote_files
from waveod_studio.usb import htmidi
from waveod_studio.usb import qmeupdate as U

HERE = os.path.dirname(os.path.abspath(__file__))
WEB = os.path.join(HERE, 'web')
DEV_URL = 'http://localhost:5173'
NEEDS = 8                                           # the protocol of the chain screen (src/editor/wv_rig_msgs.c)
SEARCH_S, RETRY_S, WATCH_S = 1.5, 3.0, 2.0         # looking for the pedal; a port that failed; a connected one
LOST = 'py.link_lost'                               # the catalog's key: the message in the language of the moment
LOG_DIR = paths.data_dir()


def msg(key, **params):
    """a message for the connection's status, made into text when the page reads it (its language then)"""
    return (key, params)


def text(m):
    """msg()'s text, or m when it is text already"""
    return tr(m[0], **m[1]) if isinstance(m, tuple) else m


# ---------------------------------------------------------------- the grid as the pedal lays it out on loading
# (src/model/route.c route_fit: a port, so a stored preset shows here where the pedal will put its blocks)
COLS, CELLS = 6, 12
PRE, LANE_A, LANE_B, POST, HIDDEN = 0, 1, 2, 3, -1


def route_lane(mode, split, merge, cell):
    if cell < 0 or cell >= CELLS:
        return HIDDEN
    if mode == 0:
        return PRE
    if cell >= COLS:
        return LANE_B
    end = COLS if mode == 2 else merge
    col = cell % COLS
    return PRE if col < split else LANE_A if col < end else POST


def route_path(mode, merge):
    if mode == 0:
        return list(range(CELLS))
    end = COLS if mode == 2 else merge
    return list(range(end)) + list(range(COLS, CELLS)) + list(range(end, COLS))


def route_fit(mode, split, merge, cells, order):
    """(mode, split, merge, cells) as the pedal plays them: cells[slot] for the slots of `order` (the chain)"""
    def default():
        c = [-1] * len(cells)
        for pos, s in enumerate(order):
            c[s] = pos
        return c
    if mode > 2 or split >= COLS or merge <= split or merge > COLS:
        return 0, 1, 4, default()
    cells = list(cells)
    valid = [False] * len(cells)
    seen, ok = set(), True
    chain = set(order)
    for s in range(len(cells)):
        if s not in chain:
            cells[s] = -1
            continue
        c = cells[s]
        if route_lane(mode, split, merge, c) == HIDDEN or c in seen:
            ok = False
            continue
        seen.add(c)
        valid[s] = True
    path = route_path(mode, merge)
    if ok:
        by_cell = {cells[s]: s for s in order}
        if [by_cell[c] for c in path if c in by_cell] == list(order):
            return mode, split, merge, cells
    # repack: the blocks keep their lanes (one without a usable cell joins the lane of the one before it), packed
    # from the start of each lane in chain order; a lane that overflows sends the chain back to series
    lane_cells = {PRE: [], LANE_A: [], LANE_B: [], POST: []}
    for c in path:
        lane_cells[route_lane(mode, split, merge, c)].append(c)
    prev = PRE if mode == 0 or split > 0 else LANE_A
    lanes = []
    for s in order:
        lane = route_lane(mode, split, merge, cells[s]) if valid[s] else prev
        lane = max(lane, prev)
        lanes.append(lane)
        prev = lane
    used = {k: 0 for k in lane_cells}
    out = list(cells)
    for s, lane in zip(order, lanes):
        if used[lane] >= len(lane_cells[lane]):
            return 0, split, merge, default()
        out[s] = lane_cells[lane][used[lane]]
        used[lane] += 1
    return mode, split, merge, out


# The lanes (src/model/route.h): rows with a source and a destination of their own and a third row, kept after the
# plain route in the stored chunk (src/fw/wv_preset.c T_ROUTE: a version byte, the three rows' sources {kind, row,
# column, attenuation}, their destinations {kind, row, column, attenuation, pan}, the third row's joints).
E_OFF, E_PREV, E_IN, E_RTN, E_AUX, E_SPLIT = range(6)       # enum route_end_src
E_NEXT, E_OUT, E_SND, E_MERGE = range(4)                    # enum route_end_dst
LANES_AT, LANES_BYTES = 4 + 12 + 6, 1 + 3 * 4 + 3 * 5 + 6


def route_ends(mode, split, merge, ins, outs):
    """what each row starts from and ends in (route_ends and route_out_pan, a port): three dicts(src, srow, scol,
    dst, drow, dcol, pan), None when the pedal would not play it"""
    physical = {1: E_IN, 2: E_RTN, 3: E_AUX}
    e = [dict(src=E_OFF, srow=0, scol=0, dst=E_NEXT, drow=0, dcol=0, pan=50) for _ in range(3)]
    k = ins[1][0]
    if k in physical:
        e[1]['src'] = physical[k]
    elif k != 0:
        return None
    elif mode == 0:
        e[1]['src'] = E_PREV
    else:
        e[1].update(src=E_SPLIT, scol=split)
    k = outs[1][0]
    if k == 2:
        e[1]['dst'] = E_SND
    elif k == 1 or (k == 0 and mode != 1):
        e[1]['dst'] = E_OUT
    elif k == 0:
        e[1].update(dst=E_MERGE, dcol=merge)
    else:
        return None
    k = ins[0][0]
    if k not in physical and k != 0:
        return None
    e[0]['src'] = physical.get(k, E_IN)
    k = outs[0][0]
    if e[1]['src'] == E_PREV:
        e[0]['dst'] = E_NEXT
    elif k in (0, 1, 2):
        e[0]['dst'] = E_SND if k == 2 else E_OUT
    else:
        return None
    k, row, col = ins[2][:3]
    if k != 0:
        if k in physical:
            e[2]['src'] = physical[k]
        elif k == 4 and row < 2 and col <= COLS:
            e[2].update(src=E_SPLIT, srow=row, scol=col)
        else:
            return None
        k, row, col = outs[2][:3]
        if k in (0, 1, 2):
            e[2]['dst'] = E_SND if k == 2 else E_OUT
        elif k == 3 and row < 2 and col <= COLS:
            e[2].update(dst=E_MERGE, drow=row, dcol=col)
        else:
            return None
    dual = mode == 2 and outs[0][0] != 2 and outs[1][0] != 2
    for row in range(3):
        own = outs[row][4]
        e[row]['pan'] = min(own - 1, 100) if own else (100 if row else 0) if dual and row < 2 else 50
    return e


def route_lanes(rb, cells, order):
    """the lanes of a stored route chunk, for the miniature: dict(rows, ends) or None (none stored, or something
    the pedal would lay out again on loading: then the plain mode is shown)"""
    if len(rb) < LANES_AT + LANES_BYTES or rb[LANES_AT] != 1 or rb[1] > 2:
        return None
    at = LANES_AT + 1
    ins = [tuple(rb[at + 4 * i:at + 4 * i + 4]) for i in range(3)]
    outs = [tuple(rb[at + 12 + 5 * i:at + 12 + 5 * i + 5]) for i in range(3)]
    e = route_ends(rb[1], rb[2], rb[3], ins, outs)
    if not e or rb[2] >= COLS or rb[3] <= rb[2] or rb[3] > COLS:
        return None
    rows = 3 if ins[2][0] else 2
    used = [cells[s] for s in order]
    if len(set(used)) != len(used) or any(c < 0 or c >= rows * COLS for c in used):
        return None
    return dict(rows=rows, ends=e[:rows])


def preset_view(index, origin, data):
    """what the presets screen shows of a stored preset: its fields, its blocks in signal order with the grid
    cells the pedal gives them when it loads the preset (route_fit over the route chunk; without the chunk the
    pedal's default: series, the chain order row by row) and its scenes"""
    pr = WP.Preset.decode(data)
    m = pr.main() or {}
    chain = pr.chain()
    rb = pr.chunk(WP.ROUTE)
    order = [s.slot for s in chain]
    lanes = None
    if rb and len(rb) >= 4 + WP.SLOTS and rb[1] < len(WP.ROUTE_MODES):
        cells = [c - 256 if c > 127 else c for c in rb[4:4 + WP.SLOTS]]
        lanes = route_lanes(rb, cells, order)
        if lanes:
            mode, split, merge = rb[1], rb[2], rb[3]
        else:
            mode, split, merge, cells = route_fit(rb[1], rb[2], rb[3], cells, order)
    else:
        mode, split, merge, cells = route_fit(0, 1, 4, [-1] * WP.SLOTS, order)
    sc = pr.scenes()
    return dict(
        index=index, origin=origin, name=pr.name, style=pr.style.strip(), volume=m.get('volume'),
        bpm=m.get('bpm'), bytes=len(data), route=dict(mode=mode, split=split, merge=merge, **(lanes or {})),
        blocks=[dict(slot=s.slot, on=bool(s.on), menu=s.menu, index=s.index, id=s.id, cell=cells[s.slot])
                for s in chain],
        scenes=dict(own=pr.chunk(WP.SCENES) is not None, active=sc['active'],
                    names=[x['name'] for x in sc['scenes']],
                    on=[[s for s, on in x['on'].items() if on] for x in sc['scenes']],
                    params=len(sc['params'])),
        mods=sum(1 for x in pr.mods() if x['type'] != 'off'),
        controls=pr.chunk(WP.CONTROLS) is not None)


def package_editors():
    """whether an editor that came in an effect package runs here: its frame was not measured on macOS
    (docs/wvfx_package.md)"""
    return sys.platform != 'darwin'


def table_view(t):
    """a control table (controls.Table) as the page edits it"""
    return dict(links=[{k: getattr(l, k) for k in CT.Link.__slots__} for l in t.links], colour=list(t.colour),
                label=list(t.label), keymode=list(t.keymode), sceneColour=list(t.scene_colour),
                altColour=list(t.alt_colour), altSceneColour=list(t.alt_scene_colour), altLabel=list(t.alt_label), altAuto=list(t.alt_auto))


def table_from(d, is_global=False):
    """the page's table back into a controls.Table, checked the way the pedal reads it: links still without a
    destination are left out (as the classic editor does), the global table keeps what may be global; a link the
    pedal would drop is an error instead of being lost silently"""
    links = []
    for n, x in enumerate(d.get('links') or []):
        try:
            l = CT.Link(int(x['key']), int(x['modes']) & CT.ALL, int(x['when']), int(x['action']), int(x['slot']),
                        int(x['arg']), int(x.get('curve', 0)), int(x.get('flags', 0)), float(x.get('off', 0)),
                        float(x.get('on', 0)))
        except (KeyError, TypeError, ValueError):
            raise RuntimeError(tr('py.link_malformed', n=n + 1)) from None
        if l.action == CT.FN and l.arg == 0:
            continue
        if is_global and not CT.global_ok(l):
            continue
        if not CT.every_mode(l.key) and not l.modes:
            continue
        links.append(l)
    if len(links) > CT.CONTROL_MAX:
        raise RuntimeError(tr('py.table_too_many', n=len(links), max=CT.CONTROL_MAX))
    colour = [int(c) & 7 for c in (list(d.get('colour') or []) + [0] * CT.FOOTSWITCH_KEYS)[:CT.FOOTSWITCH_KEYS]]
    label = [str(s).upper()[:CT.LABEL_LEN] for s in (list(d.get('label') or []) + [''] * CT.FOOTSWITCH_KEYS)
             [:CT.FOOTSWITCH_KEYS]]
    keymode = [int(m) & 0x77 for m in (list(d.get('keymode') or []) + [0] * CT.FOOTSWITCH_KEYS)
               [:CT.FOOTSWITCH_KEYS]]
    scene_colour = [int(c) & 7 for c in (list(d.get('sceneColour') or []) + [0] * CT.FOOTSWITCH_KEYS)
                    [:CT.FOOTSWITCH_KEYS]]
    alt_colour, alt_scene_colour = ([int(c) & 15 for c in (list(d.get(name) or []) + [0] * CT.FOOTSWITCH_KEYS)
                                     [:CT.FOOTSWITCH_KEYS]] for name in ('altColour', 'altSceneColour'))
    alt_label = [str(s).upper()[:CT.LABEL_LEN] for s in (list(d.get('altLabel') or []) + [''] * CT.FOOTSWITCH_KEYS)
                 [:CT.FOOTSWITCH_KEYS]]
    alt_auto = [int(a) if 0 <= int(a) < len(CT.ALT_AUTO_SECONDS) else 0 for a in
                (list(d.get('altAuto') or []) + [0] * CT.FOOTSWITCH_KEYS)[:CT.FOOTSWITCH_KEYS]]
    t = CT.Table(links, colour, label, keymode, scene_colour, alt_colour, alt_scene_colour, alt_label, alt_auto)
    back = CT.Table.decode(t.encode())
    if back is None or len(back.links) != len(links):
        bad = next((k for k, l in enumerate(links) if not back or k >= len(back.links) or back.links[k] != l), 0)
        raise RuntimeError(tr('py.link_refused', source=CT.key_name(links[bad].key), link=CT.link_text(links[bad], [])))
    return t


MOD_LIMITS = dict(sync=(0, 11), steps=(1, WP.MOD_STEPS), phase=(0, 95), glide=(0, 100), sens=(-20, 40),
                  attack=(1, 2000), release=(10, 5000))
ADSR_MS = 10000                                     # MOD_ADSR_MS: the longest ADSR stage
ADSR_LIMITS = dict(attack=(0, ADSR_MS), decay=(0, ADSR_MS), hold=(0, ADSR_MS), release=(0, ADSR_MS), sustain=(0, 100))


def mods_from(mods):
    """the page's modulators, clamped to what the pedal's screens allow (docs/modulators.md)"""
    out = []
    for m in list(mods or [])[:WP.MOD_COUNT]:
        t = m.get('type', 'off')
        x = WP.mod_default(t if t in WP.MOD_TYPES else 'off')
        if x['type'] != 'off':
            x['shape'] = m.get('shape') if m.get('shape') in WP.MOD_SHAPES else 'sine'
            for k, (lo, hi) in MOD_LIMITS.items():
                x[k] = max(lo, min(hi, int(m.get(k, x[k]))))
            x['rate'] = max(0.05, min(20.0, float(m.get('rate', 1.0))))
            x['step'] = [max(0, min(100, int(v))) for v in (list(m.get('step') or []) + [0] * WP.MOD_STEPS)
                         [:WP.MOD_STEPS]]
        if x['type'] == 'adsr':
            for k, (lo, hi) in ADSR_LIMITS.items():
                x[k] = max(lo, min(hi, int(m.get(k, x[k]))))
            x['trig'] = m.get('trig') if m.get('trig') in WP.MOD_TRIGS else 'hold'
            x['curve'] = [max(-100, min(100, int(v))) for v in (list(m.get('curve') or []) + [0, 0, 0])[:3]]
            x['retrig'] = 1 if m.get('retrig') else 0
            x['thresh'] = max(WP.MOD_DB_MIN, min(0, int(m.get('thresh', x['thresh']))))
        out.append(x)
    while len(out) < WP.MOD_COUNT:
        out.append(WP.mod_default('off'))
    return out


DUMPS = {'all': (0, FM.FLASH, 'flash_full.bin'), 'boot': (0, FM.BOOTLOADER, 'bootloader.bin')}


def flash_view(data):
    """an 8 MB dump as the pedal screen draws it: the areas (flashmap.AREAS) with what they use"""
    more = FM.details(data)
    return [dict(name=name, start=lo, end=hi, used=n, last=last, note=FM.note(area), detail=more.get(area, ''))
            for area, name, lo, hi, n, last in FM.areas(data)]


def outside_env(env, packed):
    """the environment `env` for a program that is not ours, from the packed Linux app: without what points into its
    folder `packed` (LD_LIBRARY_PATH, Qt's paths), with the user's own LD_LIBRARY_PATH back (PyInstaller keeps it)"""
    out = {k: v for k, v in env.items() if packed not in v}
    own = out.pop('LD_LIBRARY_PATH_ORIG', None)
    return dict(out, LD_LIBRARY_PATH=own) if own else out


def browse(url):
    """`url` in the computer's browser. The packed Linux app must not hand it its own libraries: with them Fedora's
    Firefox does not start"""
    if sys.platform == 'linux' and getattr(sys, 'frozen', False):
        try:
            subprocess.Popen(['xdg-open', url], env=outside_env(os.environ, sys._MEIPASS), start_new_session=True,
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            return
        except OSError:                             # no xdg-open here
            pass
    webbrowser.open(url)


def file_name(text):
    """a name Windows takes for a file"""
    return re.sub(r'[\\/:*?"<>|]+', ' ', text).strip() or 'preset'


def pack_choices(choices):
    """the pack import dialog's choices from the page: {key: slot (int) | 'skip' | 'install' | 'replace' | 'keep' |
    'editor'}; 'editor': only the editor of a module the pedal has is kept, on this computer"""
    out = {}
    for k, v in dict(choices or {}).items():
        if isinstance(v, (int, float)) and not isinstance(v, bool):
            out[str(k)] = int(v)
        elif v in ('skip', 'install', 'replace', 'keep', 'editor'):
            out[str(k)] = v
    return out


class Api(DrumOps, FavoriteOps, LibraryOps, MediaOps, SoundOps, StorageOps, ThemeOps, AssistantOps,
          LocalModelOps, LayoutOps, RemoteOps):
    """What the page may call (docs/studio_api.md). Public methods, the inherited ones included, are exposed to
    JavaScript; they return plain data or raise with a message for the user. The subjects are in api/; here are the
    connection and the operations not moved there yet."""

    def __init__(self, emu=None, port=None, standby=False):
        """standby: leave the pedal alone until _take() (the headless service, while the Studio runs)"""
        self._emu, self._port = emu, port
        self._standby = standby
        self._pedal_lock = owner.pedal_lock()       # one process at a time has the pedal's port
        self._lock = threading.Lock()               # one call to the pedal at a time
        self._pedal = None
        self._info = None
        self._window = None                         # set by main(): the file dialogs belong to it
        self._progress = None
        self._dirs = {}                             # the folder of the last file of each kind
        self._lib_cache = None                      # ((total, crc), wvlib.Library): the library last read
        self._pack_cache = None                     # ((path, mtime), pack, survey): the pack import dialog's
        self._picked = {}                           # path -> (ELF, package or None): the files pick_modules() read
        self._wvlib = {}                            # slug -> the .elf last previewed (the 4 most recent)
        self._updating = False                      # a firmware update has the port: the watcher keeps off
        self._sticky = ''                           # why the pedal is away (lost, rebooting: a key), until it is back
        self._cancel_update = False
        self._cancel_task = False                   # cancel_task(): the flash dump stops at its next request
        self._wake = threading.Event()             # retry(): look again now
        self._closing = False
        self._attempts = 0
        self._connections = 0                       # bumped on every connection: the page reads everything again
        self._status_off = (0, 0)                   # (connection, block_status calls that failed in a row there)
        self._link = None
        self._booted = threading.Event()            # the emulator's first (and only) attempt is over
        self._reamp = RP.Player(LOG_DIR)            # a sound file looped into the chain (USB playback 3)
        self._capture = LV.Capture()                # the chain's output back over USB: the meter, the levelling
        self._levelling = False
        self._clip = None                           # the block clipboard: a favorite record (block_copy)
        self._erased = None                         # (index, the preset's bytes): the last preset deleted (undo_erase)
        self._release = None                        # the latest release update_check found (updates.latest)
        self._t3k = None                            # TONE3000's Select flow under way (tone3000.Flow)
        self._t3k_win = None                        # its window
        self._set('starting', msg('py.link_emu_starting') if emu else msg('py.link_looking'))
        self._searching = threading.Lock()
        threading.Thread(target=self._watch, daemon=True).start()

    # ------------------------------------------------------------------ the page's preferences, the language
    def prefs(self):
        """what the page keeps between runs (the window's storage is private): a dict, {} when nothing yet"""
        try:
            with open(os.path.join(LOG_DIR, 'prefs.json'), encoding='utf-8') as f:
                d = json.load(f)
            return d if isinstance(d, dict) else {}
        except (OSError, ValueError):
            return {}

    def set_prefs(self, changes):
        """merge changes into the kept preferences"""
        d = self.prefs()
        d.update(dict(changes or {}))
        os.makedirs(LOG_DIR, exist_ok=True)
        tmp = os.path.join(LOG_DIR, 'prefs.json.tmp')
        with open(tmp, 'w', encoding='utf-8') as f:
            json.dump(d, f, ensure_ascii=False, indent=1)
        os.replace(tmp, os.path.join(LOG_DIR, 'prefs.json'))

    def set_language(self, code):
        """the language of the messages from here on (the page's: docs/i18n.md)"""
        I18N.set_language(str(code))

    def _log_dir(self):
        return LOG_DIR

    def _package_editors(self):
        return package_editors()

    # ------------------------------------------------------------------ blocks' own editors kept on this computer
    def editors(self):
        """the editors in the Studio's data folder (editors.py): {folder: where they are, list: [{dir, problem, and
        the manifest's fields}]}. Nothing of them runs here."""
        root = os.path.join(LOG_DIR, 'editors')
        return dict(folder=root, list=[e for e in ED.listing(root) if package_editors() or not e.get('uid')])

    def editor_file(self, name):
        """an editor's file, for the page to run: {kind: 'web', text} or {kind: 'wvui', data (base64)}"""
        try:
            return ED.read(os.path.join(LOG_DIR, 'editors'), name)
        except ED.EditorError as e:
            raise RuntimeError(tr('py.editor_file', error=str(e))) from None

    # ------------------------------------------------------------------ the connection
    # The page asks status() (never blocked by a call to the pedal) and shows the phase:
    #   starting    the first look (or the emulator booting)
    #   searching   no MIDI port of the pedal: switched off, not plugged in
    #   busy        its port is there but another program has it open (the original editor, the classic app)
    #   silent      its port opened but nothing answered: another firmware, or still booting
    #   boot        nothing answered but the bootloader: the pedal is in update mode, offer the firmware write
    #   old         waveod with a protocol older than this interface needs
    #   connected   ready; `connections` tells the page when it is a new connection
    #   failed      the emulator did not start (no retry)
    # A connected pedal's port is checked every WATCH_S; when it is gone (unplugged, switched off) the search
    # starts again by itself.

    def _set(self, phase, message='', **kw):
        """message: text, or msg() (its text in the language the page has when it reads the status)"""
        self._link = dict(phase=phase, message=message, transport='emulador' if self._emu else 'usb',
                          attempts=self._attempts, connections=self._connections, name='', version='', protocol=0)
        self._link.update(kw)

    def _watch(self):
        if self._emu:
            try:
                from waveod_studio.emulated import EmuTransport
                pedal = P.Pedal(transport=EmuTransport(self._emu), timeout=20)
                self._attach(pedal, pedal.info())
            except Exception as e:                  # noqa: BLE001 - shown on the page
                self._set('failed', msg('py.link_emu_failed', error=str(e) or e.__class__.__name__))
            self._booted.set()
            return
        while not self._closing:
            if self._updating or self._standby:
                wait = WATCH_S
            elif self._pedal is None:
                with self._searching:               # update_firmware waits for a search under way to free the port
                    if not self._updating:
                        self._try()
                wait = SEARCH_S if self._link['phase'] in ('searching', 'starting') else RETRY_S
            else:
                if not self._present():
                    self._lost(LOST)
                    continue
                wait = WATCH_S
            self._wake.wait(wait)
            self._wake.clear()

    def _matches(self, name):
        n = name.lower()
        return str(self._port).lower() in n if self._port else any(h in n for h in htmidi.PORT_HINTS)

    def _present(self):
        try:
            return self._pedal is not None and self._pedal.name in htmidi.list_ports()[1]
        except Exception:                           # noqa: BLE001 - winmm itself failing: keep what we have
            return True

    def _try(self):
        self._attempts += 1
        try:
            outs = [n for n in htmidi.list_ports()[1] if self._matches(n)]
        except Exception as e:                      # noqa: BLE001
            self._set('searching', msg('py.link_no_ports', error=e))
            return
        if not outs:                                # still away: why, until it comes back
            self._set('searching', msg(self._sticky or 'py.link_none'))
            return
        if len(outs) > 1:
            self._set('searching', msg('py.link_many', ports=', '.join(outs)))
            return
        if not self._pedal_lock.acquire():          # another waveod process has it (on macOS the port would open)
            self._set('busy', msg('py.link_busy'), name=outs[0])
            return
        try:
            self._open(outs)
        finally:
            if self._pedal is None:
                self._pedal_lock.release()

    def _open(self, outs):
        try:
            pedal = P.Pedal(self._port).__enter__()
        except RuntimeError as e:
            if isinstance(e, htmidi.PortError):
                self._set('busy', msg('py.link_busy'), name=outs[0])
            else:
                self._set('searching', str(e))
            return
        try:
            info = pedal.info()
        except Exception:                           # noqa: BLE001 - no answer, or not waveod's
            pedal.close()
            if self._in_bootloader():               # update mode: time to write the firmware
                self._set('boot', msg('py.link_boot'), name=outs[0])
            else:
                self._set('silent', msg('py.link_silent'), name=outs[0])
            return
        if info['protocol'] < NEEDS:
            pedal.close()
            self._set('old', msg('py.link_old', have=info['protocol'], need=NEEDS), name=outs[0],
                      version=info['version'], protocol=info['protocol'])
            return
        self._attach(pedal, info)

    def _in_bootloader(self):
        """is the pedal in its update mode? Only the bootloader answers qmeupdate.probe's device query (the
        original app and waveod drop it). A short probe: the search asks again on every retry."""
        try:
            with htmidi.Port(self._port) as port:
                return U.probe(port, tries=2, gap=0.2)
        except Exception:                           # noqa: BLE001 - the port busy or gone: not in update mode
            return False

    def _attach(self, pedal, info):
        self._sticky = ''
        with self._lock:
            if self._standby:                       # asked to stand aside while the port was opening
                pedal.close()
                return
            self._pedal, self._info = pedal, info
            self._connections += 1
        self._set('connected', '', name=pedal.name, version=info['version'], protocol=info['protocol'])

    def _lost(self, why):
        """the pedal went away (why: a message's key): drop it (after the call under way, if any) and look for it
        again"""
        with self._lock:
            pedal, self._pedal = self._pedal, None
        if pedal is not None:
            try:
                pedal.close()
            except Exception:                       # noqa: BLE001 - its handles may be gone with the device
                pass
        self._pedal_lock.release()
        self._sticky = why
        self._set('searching', msg(why))
        self._wake.set()

    def _leave(self):
        """give the pedal up (the Studio opened): after the call under way"""
        self._standby = True
        with self._lock:
            pedal, self._pedal = self._pedal, None
        if pedal is not None:
            try:
                pedal.close()
            except Exception:                       # noqa: BLE001
                pass
        self._pedal_lock.release()
        self._set('searching', msg('py.link_none'))

    def _take(self):
        self._standby = False
        self._wake.set()

    def _call(self, fn):
        if self._emu:
            self._booted.wait()                     # scripts call right away; the page waits for status()
        if self._pedal is None:
            raise RuntimeError(tr('py.pedal_disconnected'))
        with self._lock:
            pedal = self._pedal
            if pedal is None:
                raise RuntimeError(tr('py.pedal_disconnected'))
            try:
                return fn(pedal)
            except (TimeoutError, P.NotWaveod, OSError, RuntimeError) as e:
                # no answer (NotWaveod is what a timeout becomes) or winmm failing: the pedal may be gone
                silent = isinstance(e, (TimeoutError, P.NotWaveod, OSError, htmidi.PortError))
                if not silent:
                    raise
                gone = not self._emu and not self._present()
                err = RuntimeError(tr('py.pedal_gone') if gone else tr('py.pedal_silent'))
        if gone:
            self._lost(LOST)
        raise err

    # ------------------------------------------------------------------ the page's calls
    def status(self):
        """where the connection stands (see above); free of the pedal's lock"""
        s = dict(self._link)
        m = s['message']
        s['code'] = m[0] if isinstance(m, tuple) else ''     # the message's key: the page tells messages by it
        s['message'] = text(m)
        return s

    def retry(self):
        """look for the pedal now instead of at the next try"""
        self._wake.set()

    def meters(self):
        """the status bar's meters (protocol.meters), or None: no pedal, one older than protocol 21, or another call
        has it (the bar asks every 100 ms: never queued behind a call, and a short timeout)"""
        if self._pedal is None or self._updating or (self._info or {}).get('protocol', 0) < 21:
            return None
        if not self._lock.acquire(blocking=False):
            return None
        try:
            pedal = self._pedal
            return pedal.meters() if pedal is not None else None
        except Exception:                           # noqa: BLE001 - the link's own watch tells when it is gone
            return None
        finally:
            self._lock.release()

    def block_status(self, slot, size):
        """what the block in `slot` shows of itself as it runs (protocol.block_status; `data` as a list of the
        bytes), or None: no pedal, one older than protocol 32, or the pedal is busy. The block's editor asks many
        times a second while it shows: the call waits a turn of the pedal's for its own (the page's other calls
        each take about one: without the wait a busy page would leave the editor's trace a quarter of a second
        between answers), no longer. A pedal that says protocol 32 and does not answer (three times in a row) is
        not asked again until it connects anew: each try holds the pedal for its timeout."""
        if self._pedal is None or self._updating or (self._info or {}).get('protocol', 0) < P.STATUS_PROTOCOL:
            return None
        if self._status_off == (self._connections, 3) or not self._lock.acquire(timeout=0.04):
            return None
        try:
            pedal = self._pedal
            if pedal is None:
                return None
            s = pedal.block_status(int(slot), int(size), timeout=0.2)
            s['data'] = list(s['data'])
            self._status_off = (self._connections, 0)
            return s
        except Exception:                           # noqa: BLE001 - the link's own watch tells when it is gone
            n = self._status_off[1] if self._status_off[0] == self._connections else 0
            self._status_off = (self._connections, min(3, n + 1))
            return None
        finally:
            self._lock.release()

    def levels(self):
        """what each block does to the level (protocol.levels), or None: no pedal, one older than protocol 29, or
        another call has it (the levels view asks a few times a second, like the meters: never queued)"""
        if self._pedal is None or self._updating or (self._info or {}).get('protocol', 0) < 29:
            return None
        if not self._lock.acquire(blocking=False):
            return None
        try:
            pedal = self._pedal
            return pedal.levels() if pedal is not None else None
        except Exception:                           # noqa: BLE001 - the link's own watch tells when it is gone
            return None
        finally:
            self._lock.release()

    def hello(self):
        """status() in the short form the page starts with: dict(connected, transport, name, version, protocol, error)"""
        if self._emu:
            self._booted.wait()
        s = self.status()
        return dict(connected=s['phase'] == 'connected', transport=s['transport'], name=s['name'],
                    version=s['version'], protocol=s['protocol'], error=s['message'] or None)

    def rig(self):
        """the edited preset as the chain screen shows it (protocol.Pedal.rig)"""
        return self._call(lambda p: p.rig())

    def block(self, slot):
        """the parameters of the edited preset's block in `slot` (protocol.Pedal.block)"""
        return self._call(lambda p: p.block(int(slot)))

    def catalog(self, menu):
        """everything a slot of `menu` can hold, installed modules included (protocol.Pedal.catalog)"""
        return self._call(lambda p: p.catalog(int(menu)))

    def edit(self, op, a=0, b=0, c=0, value=0.0, text=None):
        """one live edit of the edited preset, as the chain screen makes it (protocol.Pedal.edit, the EDIT_* ops);
        some ops store it"""
        return self._call(lambda p: p.edit(int(op), int(a), int(b), int(c), float(value), text))

    def presets(self):
        """the 240 places as the pedal lists them"""
        return self._call(lambda p: p.presets())

    def load(self, index):
        """stored preset `index` becomes the active one"""
        self._call(lambda p: p.load(int(index)))

    # ------------------------------------------------------------------ the presets screen
    def preset(self, index):
        """a stored preset as preset_view() shows it"""
        i = int(index)
        origin, data = self._call(lambda p: p.get(i))
        return preset_view(i, origin, data)

    def compare(self, a, b):
        """two presets side by side (compare.compare); -1 = the edited one, unsaved edits included. Read only."""
        def side(p, i):
            index = P.EDITED if i < 0 else i
            data = p.get(index)[1]
            table, blocks = p.describe(index)
            return dict(index=i, label='' if i < 0 else WP.preset_label(i), data=data, table=table, blocks=blocks)
        ia, ib = int(a), int(b)
        return self._call(lambda p: CMP.compare(side(p, ia), side(p, ib)))

    def rename(self, index, name):
        """a stored preset under a new name (up to 17 characters); the pedal reloads it when it is the active one"""
        i = int(index)

        def go(p):
            pr = WP.Preset.decode(p.get(i)[1])
            pr.name = str(name).strip()[:WP.NAME_LEN].rstrip()
            p.put(i, pr.encode())
            return pr.name
        return self._call(go)

    def move(self, src, dst):
        """the preset taken out of src and put at dst; the ones between slide one place (the pedal's MOVE)"""
        self._call(lambda p: p.move(int(src), int(dst)))

    def copy(self, src, dst):
        """the stored preset at `src` written over the place `dst`"""
        self._call(lambda p: p.copy(int(src), int(dst)))

    def erase(self, index):
        """delete a stored preset (protocol 22): its place is empty from then on. The preset as it was stored is
        kept here, for undo_erase (the active one's unsaved edits are not in it)"""
        i = int(index)

        def go(p):
            origin, data = p.get(i)
            if origin != 2:                                 # PRESET_EMPTY: nothing to keep
                vault.save('preset', i, WP.Preset.decode(data).name.strip(), data)
            p.erase(i)
            return data
        self._erased = (i, self._call(go))

    def undo_erase(self, index):
        """the preset erase() deleted back at its place while that place is still empty (as one of waveod's own
        records); the pedal loads it again when it is the active one"""
        i = int(index)
        kept = self._erased
        if not kept or kept[0] != i:
            raise P.PedalError(tr('py.erase_undo_gone', label=WP.preset_label(i)))

        def go(p):
            if p.get(i)[0] != 2:                    # PRESET_EMPTY: something else is there now
                raise P.PedalError(tr('py.erase_undo_taken', label=WP.preset_label(i)))
            p.put(i, kept[1])
        self._call(go)
        self._erased = None

    def progress(self):
        """the long task under way (backup, restore): dict(label, done, total) or None; free of the pedal's lock"""
        return self._progress

    def export_preset(self, index):
        """a stored preset into a file the user names: a pack (.wvpack, the preset and the captures, IRs and modules
        it uses: pack.py) or the preset alone (.wvp), by the name's extension. dict(file, pack, clones, irs, modules,
        editors (modules that take their editor along), missing (the effects it uses that neither the firmware nor the pack has)), or None when cancelled"""
        i = int(index)
        origin, data = self._call(lambda p: p.get(i))
        name = WP.Preset.decode(data).name.strip()
        # no extension in the name: the dialog adds the one of the type chosen (a pack unless .wvp is picked)
        path = self._ask_path(True, file_types('export'), 'presets', '%s %s' % (WP.preset_label(i), file_name(name)))
        if not path:
            return None
        if path.lower().endswith('.wvp'):
            with open(path, 'wb') as f:
                f.write(data)
            return dict(file=os.path.basename(path), pack=False, clones=0, irs=0, modules=0, editors=0, missing=[])
        if not path.lower().endswith(PK.EXT):
            path += PK.EXT
        label = tr('py.task_pack_export')
        m = self._long(label, lambda p, prog: PK.export(p, i, path, prog, self._lib_reader(p, label), self._editor_of),
                       unit=tr('py.unit_items'))
        return dict(file=os.path.basename(path), pack=True, clones=sum(1 for c in m['clones'] if c.get('file')),
                    irs=sum(1 for c in m['irs'] if c.get('file')), modules=sum(1 for c in m['modules'] if c.get('file')),
                    editors=sum(1 for c in m['modules'] if c.get('package')),
                    missing=[c['name'] or '%#010x' % c['id'] for c in m['modules'] if c['kind'] == 'missing'])

    def pick_preset(self):
        """a .wvp, .wvpack or the original editor's .prst the user picks, checked: dict(path, file, name, blocks,
        pack, native), or None when cancelled; a .prst also has `blocks_report` (native.survey: what each of its
        blocks becomes on this pedal)"""
        path = self._ask_path(False, file_types('import_'), 'presets')
        if not path:
            return None
        if NV.is_native(path):
            fields, report = self._native(path)
            return dict(path=path, file=os.path.basename(path), name=fields['name'], blocks=len(fields['order']),
                        pack=False, native=True, blocks_report=report)
        if path.lower().endswith(PK.EXT):
            try:
                pk = PK.read(path)
            except PK.PackError as e:
                raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
            return dict(path=path, file=os.path.basename(path), name=pk.name,
                        blocks=len(WP.Preset.decode(pk.preset).chain()), pack=True)
        with open(path, 'rb') as f:
            data = f.read()
        try:
            pr = WP.Preset.decode(data)
        except WP.FormatError as e:
            raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
        return dict(path=path, file=os.path.basename(path), name=pr.name, blocks=len(pr.chain()), pack=False)

    def _pack_state(self, path, fresh=False):
        """(pack, the pedal's survey) for the import dialog: read once while the dialog is open (fresh: again)"""
        key = (path, os.path.getmtime(path))
        c = self._pack_cache
        if fresh or not c or c[0] != key:
            pk = PK.read(path)
            label = tr('py.task_pack_read')
            t = self._long(label, lambda p, prog: PK.survey(p, pk, self._lib_reader(p, label)))   # the box waits
            self._pack_cache = c = (key, pk, t)
        return c[1], c[2]

    def _lib_reader(self, p, label):
        """library() for pack.py: the cached library, read with its KB counted in the progress box when needed"""
        def prog(done_kb, total_kb):                # _lib_now counts in KB
            self._progress = dict(label=label, done=done_kb, total=total_kb, unit='KB')
        return lambda: self._lib_now(p, prog)

    @staticmethod
    def _editor_of(uid, release, block, params):
        """a module's editors that came in its package, for a pack to take along (pack.export)"""
        return ED.packaged(os.path.join(LOG_DIR, 'editors'), uid, release, block, params)

    def _pack_editors(self, pk, items, choices):
        """the items of a plan with what becomes of each module's editor, `editor`: None (the pack has none for this
        Studio), else dict(kinds {kind: abi}, runs (not on macOS), here (this computer has one of that uid), keep, error). It goes
        with a module that is installed. For one the pedal has already, only when asked, and never over the one that
        is here: whoever made the pack need not be who made the effect."""
        errors = {m['id']: m.get('package_error') for m in pk.manifest['modules']}
        for it in items:
            if it['type'] != 'module':
                continue
            p = pk.packages.get(it['src'])
            kinds = self._kinds(p) if p else {}
            it['editor'] = None
            if kinds:
                here = any(ED.state(os.path.join(LOG_DIR, 'editors'), p.uid, k) != 'free' for k in ED.KINDS)
                keep = it['action'] in ('install', 'replace') or \
                    it['action'] == 'installed' and not here and choices.get(it['key']) == 'editor'
                it['editor'] = dict(kinds=kinds, runs=package_editors(), here=here, keep=keep and package_editors(), error='')
            elif errors.get(it['src']):
                it['editor'] = dict(kinds={}, runs=False, here=False, keep=False, error=errors[it['src']])
        return items

    def pack_plan(self, index, path, choices=None, fresh=False):
        """what importing a pack at `index` would do, nothing written: dict(file, name, label (where it was made),
        created, firmware, items (pack.plan), ready)"""
        try:
            pk, t = self._pack_state(path, bool(fresh))
        except (OSError, PK.PackError) as e:
            raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
        ch = pack_choices(choices)
        items = self._pack_editors(pk, PK.plan(pk, t, ch), ch)
        m = pk.manifest
        return dict(file=os.path.basename(path), name=pk.name, label=m['preset'].get('label', ''),
                    created=m.get('created', ''), firmware=m.get('firmware', ''), items=items, ready=PK.ready(items))

    def import_pack(self, index, path, choices=None):
        """a pack into the pedal (pack.apply): its modules, captures and IRs where pack_plan put them, then the
        preset at `index`; last, the editors of its modules, on this computer. dict(items (as written), notes: [text]
        about an editor that was not kept)"""
        i, ch = int(index), pack_choices(choices)
        try:
            pk = PK.read(path)
        except (OSError, PK.PackError) as e:
            raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
        self._pack_cache = None
        label = tr('py.task_pack_import')

        def go(p, prog):
            items, lib = PK.apply(p, pk, i, ch, prog, self._lib_reader(p, label))
            if lib is not None:                     # what was written is the library now
                info = p.library_info()
                self._lib_cache = ((info['total'], info['crc']), lib)
            return items
        try:
            items = self._long(label, go, unit=tr('py.unit_items'))
        except PK.PackError as e:
            raise RuntimeError(str(e)) from None
        self._drop_editors([it['old']['uid'] for it in items if it['type'] == 'module' and it['action'] == 'replace' and
                            it['old'] and it['old']['uid'] and it['old']['uid'] != it['uid']])
        self._pack_editors(pk, items, ch)
        notes = [self._keep_editor(pk.packages[it['src']]) for it in items if it.get('editor') and it['editor']['keep']]
        return dict(items=items, notes=[n for n in notes if n])

    def _native(self, path):
        """(the record's fields, native.survey) of an original editor's .prst, against the pedal's catalogs"""
        try:
            fields = NV.record_fields(NV.read_record(NV.load(path)))
        except (OSError, NV.NativeError) as e:
            raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
        cats = self._call(lambda p: {m: p.catalog(m) for m in NV.menus_of(fields)})
        return fields, NV.survey(fields, cats)

    def import_preset(self, index, path):
        """a .wvp or the original editor's .prst (from pick_preset) stored at index"""
        if NV.is_native(path):
            try:                                    # the file read (no more than native.MAX_FILE) and checked whole
                rec = NV.read_record(NV.load(path))
                menus = NV.menus_of(NV.record_fields(rec))
            except (OSError, NV.NativeError) as e:
                raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None

            def go(p):
                cats = {m: p.catalog(m) for m in menus}
                p.put(int(index), NV.to_preset(rec, NV.index_lookup(cats)).encode())
            self._call(go)
            return
        with open(path, 'rb') as f:
            data = f.read()
        WP.Preset.decode(data)
        self._call(lambda p: p.put(int(index), data))

    def backup(self, path=None):
        """every preset (and the global controls) into a .wvbak; dict(file, presets, global) or None"""
        path = path or self._ask_path(True, file_types('backup'), 'backup', 'waveod presets.wvbak')
        if not path:
            return None
        m = self._long(tr('py.task_backup'), lambda p, prog: B.save(p, path, prog))
        return dict(file=os.path.basename(path), presets=len(m['presets']), **{'global': bool(m.get('global_controls'))})

    def pick_backup(self):
        """a .wvbak the user picks, read: dict(path, file, presets, created, firmware, global), or None"""
        path = self._ask_path(False, file_types('backup'), 'backup')
        if not path:
            return None
        try:
            manifest, data = B.read(path)
        except (OSError, ValueError, KeyError) as e:
            raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
        return dict(path=path, file=os.path.basename(path), presets=len(data), created=manifest.get('created', ''),
                    firmware=manifest.get('firmware', ''), **{'global': bool(manifest.get('global_controls'))})

    def restore(self, path):
        """a backup (from pick_backup) written over the same places; how many presets"""
        return self._long(tr('py.task_restore'), lambda p, prog: B.restore(p, path, prog))

    # ------------------------------------------------------------------ the control tables (protocols 2 and 3)
    def controls(self, index, edited=False):
        """what the controls editor needs of preset `index`: its table as the pedal plays it (converted from the
        original's fields when it has none), the blocks and parameters a link can point at, the knobs' stored
        values (a footswitch link starts from them), the scenes' names, the modulators and the global table.
        `edited`: the preset that plays as it is now, its unsaved edits included (the live editor), when `index` is
        the one that plays (else the stored one); `live` says which was read, `modified` whether it had unsaved
        edits"""
        i = int(index)

        def go(p):
            info = p.info()
            live = bool(edited) and info['active'] == i
            src = P.EDITED if live else i
            table, blocks = p.describe(src)
            origin, data = p.get(src)
            glob = p.global_controls() if (self._info or {}).get('protocol', 0) >= 3 else None
            return table, blocks, origin, data, glob, live, live and info['modified']
        table, blocks, origin, data, glob, live, modified = self._call(go)
        pr = WP.Preset.decode(data)
        return dict(index=i, live=live, modified=modified, name=pr.name, own=pr.chunk(WP.CONTROLS) is not None,
                    table=table_view(table),
                    blocks=[dict(slot=b.slot, menu=b.menu, name=b.name,
                                 params=[dict(index=q.index, knob=q.knob, name=q.name, min=q.min, max=q.max,
                                              step=q.step) for q in b.params]) for b in blocks],
                    knobs={str(s.slot): s.knobs for s in pr.slots()},
                    scenes=[s['name'] for s in pr.scenes()['scenes']], mods=pr.mods(), bpm=pr.bpm,
                    **{'global': table_view(glob) if glob is not None else None})

    def write_controls(self, index, table, mods=None):
        """the edited table (and modulators) into stored preset `index`; the pedal reloads it when it is the
        active one. The number of links written."""
        i = int(index)
        t = table_from(table)
        ms = mods_from(mods) if mods is not None else None

        def go(p):
            pr = WP.Preset.decode(p.get(i)[1])
            pr.set_controls(t)
            if ms is not None:
                pr.set_mods(ms)
            p.put(i, pr.encode())
        self._call(go)
        return len(t.links)

    def live_controls(self, index, table, mods=None):
        """the edited table (and modulators) played by preset `index`, the one that plays, without storing them:
        the pedal counts the preset as modified (protocol 23). The number of links sent."""
        t = table_from(table)
        ms = mods_from(mods) if mods is not None else None
        i = int(index)

        def go(p):
            if ms is None:          # the modulators the pedal plays stay as they are
                cur = WP.Preset.decode(p.get(P.EDITED)[1]).mods()
            pr = WP.Preset()
            pr.set_controls(t)
            pr.set_mods(ms if ms is not None else cur)
            p.live(i, pr.encode())
        self._call(go)
        return len(t.links)

    def global_controls(self):
        """the pedal's global table (the links every preset plays where it has none of its own)"""
        return table_view(self._call(lambda p: p.global_controls()))

    def write_global_controls(self, table):
        """the global control table written to the pedal; the number of links written"""
        t = table_from(table, is_global=True)
        self._call(lambda p: p.set_global_controls(t))
        return len(t.links)

    # ------------------------------------------------------------------ the firmware (usb/qmeupdate.py)
    def pick_firmware(self):
        """a firmware .bin the user picks, checked as the original editor checks it; None when cancelled"""
        path = self._ask_path(False, file_types('firmware'), 'firmware')
        return self.firmware_info(path) if path else None

    def firmware_info(self, path):
        """a firmware .bin read and checked, nothing written: dict(path, file, version, size, sections)"""
        try:
            img = U.Image.load(path)
        except (OSError, U.FirmwareError) as e:
            raise RuntimeError(tr('py.file_unusable', file=os.path.basename(path), error=e)) from None
        return dict(path=path, file=os.path.basename(path), version=img.name, size=len(img.raw),
                    sections=[dict(name=U.LOC_NAMES[loc], size=len(img.sections[loc])) for loc in U.ORDER])

    def update_firmware(self, path):
        """write a firmware .bin into the pedal: the port taken from the connection, then
        - a pedal running a waveod that writes updates itself (protocol 26, usb/fastupdate.py) gets the sections
          its flash does not hold and writes them on its own, in seconds;
        - any other, and one where that did not work, is rebooted into its bootloader and sent the four sections
          like the original editor does (usb/qmeupdate.py; progress() counts the packets).
        Afterwards the connection looks for the pedal again; it reboots into the new firmware. A log of every
        message goes to %APPDATA%\\waveodStudio\\update-*.log. dict(seconds, version, log), and from a pedal that
        wrote it itself fast=True, written (False: its flash held the file already) and cancelled (True: given up
        while sending, nothing written, the pedal plays on)"""
        if self._emu:
            raise RuntimeError(tr('py.update_emu'))
        img = U.Image.load(path)
        if not self._pedal_lock.acquire(wait=3.0):
            raise RuntimeError(tr('py.link_busy'))
        self._updating, self._cancel_update = True, False
        with self._searching:                       # a search under way holds the port; no other starts from here on
            pass
        with self._lock:                            # after the call under way
            pedal, self._pedal = self._pedal, None
        if pedal is not None:
            try:
                pedal.close()
            except Exception:                       # noqa: BLE001
                pass
        self._set('updating', msg('py.update_writing', version=img.name))
        os.makedirs(LOG_DIR, exist_ok=True)
        log_path = os.path.join(LOG_DIR, 'update-%s.log' % time.strftime('%Y%m%d-%H%M%S'))
        trace = open(log_path, 'w', encoding='utf-8')
        t0 = time.time()

        def log(text):
            trace.write('%9.3f %s\n' % (time.time() - t0, text))

        def step(label, done=0, total=0, unit='py.unit_packets', cancel=True, task=''):
            self._progress = dict(label=label, done=done, total=total, unit=tr(unit), cancel=cancel, task=task)

        def fast_progress(phase, done, total, section):
            if phase == 'send':
                step(tr('py.update_sending', section=U.LOC_NAMES.get(section, '')), done >> 10, total >> 10, 'py.unit_kb',
                     task='send')                   # a cancel here costs nothing: the page does not ask twice
            else:                                   # the pedal writes on its own: nothing to cancel any more
                step(tr('py.update_pedal_writing'), 100 * done // max(total, 1), 100, 'py.unit_percent', cancel=False)

        port, ok, same, away = None, False, False, True
        try:
            log('firmware %s (%s)' % (path, img.version))
            step(tr('py.update_looking'))
            port = htmidi.Port(self._port)
            if not U.probe(port, log=log):           # the app: it writes the update itself when it can
                step(tr('py.update_query'))
                try:
                    r = fastupdate.update(port, img, fast_progress, log, cancel=lambda: self._cancel_update)
                    log('concluído (%s)' % ('o pedal gravou e reinicia' if r['written'] else 'nada a gravar'))
                    ok, same = True, not r['written']
                    return dict(seconds=time.time() - t0, version=img.name, log=log_path, fast=True,
                                written=r['written'])
                except fastupdate.Cancelled:        # nothing written: the pedal went back to playing
                    away = False
                    log('cancelado antes de gravar')
                    return dict(seconds=time.time() - t0, version=img.name, log=log_path, fast=True,
                                written=False, cancelled=True)
                except fastupdate.Unsupported as e:  # nothing was written: the bootloader's way
                    log('atualização rápida não usada: %s' % e)
                except fastupdate.Failed as e:      # the pedal has no application now: the bootloader's way
                    log('atualização rápida falhou: %s; segue pelo bootloader' % e)
                step(tr('py.update_rebooting'))
                log('pedido de reinício no modo de atualização (0x0500000E)')
                U.request_jump(port)
                port.close()
                port = U.wait_bootloader(self._port, log=log, cancel=lambda: self._cancel_update)
                if port is None:
                    raise U.UpdateError(tr('py.cancelled'))
            log('pedal em modo de atualização: %s' % port.name)
            step(tr('py.update_query'))
            up = None

            def progress(done, total):
                step(tr('py.update_section', section=U.LOC_NAMES.get(up.loc, '')) if done < total else tr('py.update_finishing'),
                     done, total)
            up = U.Updater(img, port.send, progress, log)
            U.run(port, up, cancel=lambda: self._cancel_update)
            log('concluído')
            ok = True
            return dict(seconds=time.time() - t0, version=img.name, log=log_path)
        except Exception as e:                      # noqa: BLE001 - shown on the page
            log('erro: %s' % e)
            raise RuntimeError(str(e) or e.__class__.__name__) from None
        finally:
            if port is not None:
                try:
                    port.close()
                except Exception:                   # noqa: BLE001
                    pass
            trace.close()
            self._progress = None
            self._updating = False
            self._sticky = 'py.update_same' if same else 'py.update_done' if ok else 'py.update_unfinished' if away else ''
            self._set('searching', msg(self._sticky or 'py.link_looking'))
            self._wake.set()

    def cancel_update(self):
        """stop a firmware update at the next packet (the pedal stays in its bootloader, ready to try again)"""
        self._cancel_update = True

    # ------------------------------------------------------------------ newer versions (updates.py)
    def update_check(self):
        """the latest release on GitHub (updates.latest, its notes in the page's language when the repository has
        them) and this computer's platform; raises with a message for the user when GitHub cannot be reached.
        Not a call to the pedal: it never waits behind one."""
        try:
            r = UP.latest(I18N.language())
        except Exception as e:                      # noqa: BLE001 - no network, GitHub refusing, a bad answer
            raise RuntimeError(tr('py.upd_unreachable', error=str(e) or e.__class__.__name__)) from None
        self._release = r
        return dict(r, platform=sys.platform, firmware=UP.firmware_name(r['version']) in r['assets'],
                    studio=UP.studio_name(r['version'], sys.platform) in r['assets'])

    def update_download_firmware(self):
        """the latest release's firmware (update_check first) downloaded and checked against its SHA256SUMS.txt,
        then as pick_firmware gives a file: the page shows the write sheet"""
        r = self._release
        if not r:
            raise RuntimeError(tr('py.upd_none'))
        name = UP.firmware_name(r['version'])

        def progress(done, total):
            self._progress = dict(label=tr('py.upd_downloading', file=name), done=done // 1024,
                                  total=total // 1024, unit='KB', cancel=False)
        try:
            path = UP.download_firmware(r, os.path.join(LOG_DIR, 'updates'), progress)
        except UP.Mismatch:
            raise RuntimeError(tr('py.upd_mismatch', file=name)) from None
        except KeyError as e:
            raise RuntimeError(tr('py.upd_missing', file=e.args[0] if e.args else name)) from None
        except Exception as e:                      # noqa: BLE001
            raise RuntimeError(tr('py.upd_unreachable', error=str(e) or e.__class__.__name__)) from None
        finally:
            self._progress = None
        # the sheet names the release ('Write v0.4.1'), not the update file's own field (V122, the bootloader's)
        return dict(self.firmware_info(path), version=r['tag'])

    def open_url(self, url):
        """a page of the project (its GitHub, its website) in the computer's browser; a release file's link there
        downloads it"""
        if not UP.openable(url):
            raise RuntimeError(tr('py.upd_bad_link'))
        browse(url)

    # ------------------------------------------------------------------ TONE3000's catalog (tone3000.py): a capture or
    # an IR picked there for the NAM / IRs screens. Not calls to the pedal: never queued behind one, and the page polls
    # t3k_state() while the catalog's window is open
    def t3k_begin(self, kind):
        """TONE3000's catalog for `kind` ('nam' or 'ir') in a window of the Studio (the system's browser when no
        window can be made); dict(window: it is in a window of the Studio)"""
        self.t3k_cancel()
        flow = T3K.Flow(str(kind), os.path.join(LOG_DIR, 'tone3000'),
                        page_texts=('waveod Studio', tr('py.t3k_back')))
        self._t3k = flow
        win = None
        try:
            import webview
            win = webview.create_window(tr('py.t3k_window'), flow.url, width=1180, height=860, min_size=(760, 560),
                                        background_color='#0A0A09')     # no js_api: a remote page reaches nothing
        except Exception:                           # noqa: BLE001 - the browser then
            win = None
        if win is None:
            browse(flow.url)
            return dict(window=False)
        self._t3k_win = win
        win.events.closed += flow.cancel           # the user closed it: canceled (nothing if it already ended)
        flow.on_end = lambda: self._t3k_drop(win)   # picked / canceled / failed: the window goes
        return dict(window=True)

    def _t3k_drop(self, win):
        if self._t3k_win is win:
            self._t3k_win = None
        try:
            win.destroy()
        except Exception:                           # noqa: BLE001 - closed already
            pass

    def t3k_state(self):
        """the flow: dict(state: idle | waiting | loading | tone | canceled | error, error: its text,
        tone (tone3000.tone_view), models [dict(id, name, size, arch)])"""
        flow = self._t3k
        if flow is None:
            return dict(state='idle')
        s = flow.state()
        if s['state'] == 'error':
            s['error'] = self._t3k_text(s.get('error', ''))
        if 'models' in s:
            s['models'] = [{k: v for k, v in m.items() if k != 'url'} for m in s['models']]
        return s

    def t3k_cancel(self):
        """the TONE3000 flow under way given up and its window closed"""
        flow, self._t3k = self._t3k, None
        if flow is not None:
            flow.close()
        win, self._t3k_win = self._t3k_win, None
        if win is not None:
            self._t3k_drop(win)

    def t3k_show(self):
        """the catalog's window in front again (it went behind the Studio's)"""
        win = self._t3k_win
        if win is not None:
            try:
                win.restore()
                win.show()
            except Exception:                       # noqa: BLE001
                pass

    def t3k_fetch(self, model_id):
        """a model of the picked tone downloaded and checked as a file picked on disk would be (nam_preview /
        ir_preview), named after it, with where it came from: source = dict(title, creator, license, url)"""
        flow = self._t3k
        st = flow.state() if flow else {}
        if st.get('state') != 'tone':
            raise RuntimeError(tr('py.t3k_no_tone'))
        m = next((m for m in st['models'] if m['id'] == int(model_id)), None)
        try:
            path = flow.download(model_id)
        except T3K.Error as e:
            raise RuntimeError(self._t3k_text(str(e))) from None
        except OSError as e:
            raise RuntimeError(tr('py.t3k_failed', error=e)) from None
        tone = st['tone']
        f = self.nam_preview(path) if flow.kind == 'nam' else self.ir_preview(path, False)
        many = len(st['models']) > 1
        name = (m['name'] if many and m else tone['title']) or f['name']
        return dict(f, name=name, source=dict(title=tone['title'], creator=tone['creator'], license=tone['license'],
                                              url=tone['url'], model=m['name'] if m else ''))

    def t3k_open(self, url):
        """a page of TONE3000's site (the tone, its creator, the home page) in the computer's browser"""
        if not T3K.is_site_url(url):
            raise RuntimeError(tr('py.upd_bad_link'))
        browse(url)

    @staticmethod
    def _t3k_text(code):
        """a flow's error code in words"""
        known = {'access_denied': 'py.t3k_denied', 'state_mismatch': 'py.t3k_state', 'http_429': 'py.t3k_busy',
                 'file_too_large': 'py.t3k_too_large', 'invalid_grant': 'py.t3k_expired',
                 'session_expired': 'py.t3k_expired', 'http_403': 'py.t3k_private', 'http_404': 'py.t3k_gone'}
        return tr(known[code]) if code in known else tr('py.t3k_failed', error=code)

    # ------------------------------------------------------------------ the GLOBAL screen's settings (protocol 9)
    def _settings_ok(self):
        proto = (self._info or {}).get('protocol', 0)
        if proto < 9:
            raise RuntimeError(tr('py.settings_old', protocol=proto))

    def settings(self):
        """every GLOBAL setting with its range, and the global EQ (protocol.Pedal.settings)"""
        self._settings_ok()
        return self._call(lambda p: p.settings())

    def eq_profiles(self, op=0, profile=0, name=None):
        """the global EQ's profiles (protocol 25): dict(playing, profiles=[dict(on, name)]), None on an older
        waveod; op 1 renames `profile`, op 2 copies the EQ playing into it"""
        if (self._info or {}).get('protocol', 0) < 25:
            return None
        return self._call(lambda p: p.eq_profiles(int(op), int(profile), name))

    def set_settings(self, changes):
        """settings changed as the GLOBAL screen changes them ({name: value}, 'eq': {parameter: value}); all of
        them afterwards. The pedal writes them to its flash after 2 s without changes."""
        self._settings_ok()
        ch = dict(changes or {})
        if 'eq' in ch:
            ch['eq'] = {int(k): float(v) for k, v in dict(ch['eq']).items()}
        return self._call(lambda p: p.set_settings(ch))

    # ------------------------------------------------------------------ flash dumps (read only)
    def dump_flash(self, kind):
        """the pedal's flash ('all': the 8 MB, 'boot': the bootloader) read into a file the user names, with the
        progress in KB (cancellable); dict(file, size, seconds, summary or None), or None when no file was named"""
        start, length, name = DUMPS[kind]
        path = self._ask_path(True, file_types('dump'), 'dumps', name)
        if not path:
            return None
        self._cancel_task = False
        label = tr('py.dump_all') if kind == 'all' else tr('py.dump_boot')

        def prog(done, total):
            self._progress = dict(label=label, done=done // 1024, total=total // 1024, unit='KB', cancel=True,
                                  task='dump')
        prog(0, length)
        t0 = time.time()
        try:
            data = self._call(lambda p: p.dump(start, length, prog, cancel=lambda: self._cancel_task))
        except P.Cancelled:
            raise RuntimeError(tr('py.dump_cancelled')) from None
        finally:
            self._progress = None
        with open(path, 'wb') as f:
            f.write(data)
        return dict(file=os.path.basename(path), size=len(data), seconds=round(time.time() - t0, 1),
                    summary=flash_view(data) if len(data) == FM.FLASH else None)

    def pick_dump(self):
        """an 8 MB dump the user picks, summarised: dict(file, size, summary), or None when cancelled"""
        path = self._ask_path(False, file_types('dump'), 'dumps')
        if not path:
            return None
        with open(path, 'rb') as f:
            data = f.read(FM.FLASH + 1)
        if len(data) != FM.FLASH:
            raise RuntimeError(tr('py.dump_size', file=os.path.basename(path), kb=len(data) // 1024))
        return dict(file=os.path.basename(path), size=len(data), seconds=0, summary=flash_view(data))

    def cancel_task(self):
        """stop the long task under way (a flash dump) at its next request"""
        self._cancel_task = True

    # ------------------------------------------------------------------ the pedal screen
    def pedal_info(self):
        """info() and what the places hold: own (waveod's), original (the original's), vacant"""
        def go(p):
            i, lst = p.info(), p.presets()
            own = sum(1 for e in lst if e['place'] == 0)
            orig = sum(1 for e in lst if e['place'] == 1 and e['origin'] != 2)
            return dict(i, name=p.name, own=own, original=orig, vacant=len(lst) - own - orig)
        return self._call(go)

    def latency(self):
        """the pedal's last latency test (protocol.Pedal.latency_result)"""
        return self._call(lambda p: p.latency_result())

    def measure_latency(self, route):
        """run the latency test on route (0 L, 1 R, 2 send, 3 the active preset, 4 L into AUX IN) and wait for it
        (progress() shows the runs); a cable route plays a click on that output"""
        r = int(route)
        return self._long(tr('py.task_latency'), lambda p, prog: p.measure_latency(r, prog), unit=tr('py.unit_runs'))

    # ------------------------------------------------------------------ the Desempenho screen (protocol 11)
    def perf_profile(self, reset=True, play=0.0):
        """the preset playing, slot by slot (bench.read_profile): the counts since the last reset; reset: counted
        afresh after this answer. play: seconds of audio the emulator runs first (its time passes only when asked;
        the pedal's own clock runs anyway)"""
        def go(p):
            wait = getattr(p.port, 'wait', None)
            if play and wait:
                wait(float(play))
            return BN.read_profile(p, bool(reset))
        return self._call(go)

    def pick_bench_module(self):
        """a module to measure, a .elf or a block's .c (built by the SDK, tools/wvfx.py), read again from the disk
        at every measurement: bench_module()'s answer, or None"""
        path = self._ask_path(False, file_types('bench'), 'bench')
        return self.bench_module(path) if path else None

    def bench_module(self, path):
        """the module of a file as it is now (a .c built first): its description, the file's time (bench.stamp),
        and for a source the build's words; a source that does not build answers with error and log instead"""
        base = dict(path=path, file=os.path.basename(path), source=path.lower().endswith('.c'),
                    modified=BN.stamp(path), error='', log='', seconds=0.0)
        try:
            data, b = BN.module_source(path)
        except BN.BuildError as e:
            return dict(base, error=str(e), log=e.log)
        try:
            m = WL.describe(data)
        except WL.LibraryError as e:
            return dict(base, error='%s: %s' % (os.path.basename(path), e))
        return dict(base, **module_view(m), log=b['log'] if b else '', seconds=b['seconds'] if b else 0.0)

    def bench_stamp(self, path):
        """bench.stamp: the page watches a module's file with it (no pedal involved)"""
        try:
            return BN.stamp(path)
        except OSError:
            return 0.0

    def perf_bench(self, target, opts):
        """one effect on its own (bench.measure), the audio silent meanwhile: target {kind: 'catalog', menu,
        index} or {kind: 'file', path} (the ELF as it is on the disk now, into the pedal's RAM only); opts: blocks,
        skip, cold, bypass. The result has the file's state (modified) when it was one."""
        o = dict(opts or {})
        knobs, elf, extra = [BN.NAN] * BN.KNOBS, None, {}
        if target.get('kind') == 'file':
            path = target['path']
            modified = BN.stamp(path)
            try:
                elf, b = BN.module_source(path)                 # a .c is built again, a .elf read again
            except BN.BuildError as e:
                return dict(status=-100, status_text=tr('py.bench_not_built'), error=str(e), log=e.log, modified=modified)
            m = WL.describe(elf)
            try:
                WL.check_protocol(m, (self._info or {}).get('protocol'))
            except WL.LibraryError as e:
                raise RuntimeError(str(e)) from None
            for q in m.params:
                if q['knob'] < BN.KNOBS:
                    knobs[q['knob']] = q['default']
            menu, index, source = m.menu, 0, BN.SOURCE_ELF
            extra = dict(modified=modified, size=len(elf), name=m.name, log=b['log'] if b else '',
                         build_s=b['seconds'] if b else 0.0)
        else:
            menu, index, source = int(target['menu']), int(target['index']), BN.SOURCE_CATALOG
        blocks, skip = int(o.get('blocks', 1000)), int(o.get('skip', 50))

        def go(p):
            try:
                r = BN.measure(p, source, menu, index, elf, knobs, blocks, skip, bool(o.get('cold')),
                               bool(o.get('bypass')), timeout=600.0 if self._emu else None)
            except BN.BenchError as e:
                raise RuntimeError(str(e)) from None
            r.pop('knobs')
            return dict(r, menu=menu, emu=bool(self._emu), **extra)
        return self._long(tr('py.task_bench'), lambda p, prog: go(p), unit='')

    def _long(self, label, fn, unit='presets'):
        self._progress = dict(label=label, done=0, total=0, unit=unit)

        def prog(done, total):
            self._progress = dict(label=label, done=done, total=total, unit=unit)
        try:
            return self._call(lambda p: fn(p, prog))
        finally:
            self._progress = None

    def _ask_path(self, save, types, kind, name='', many=False):
        """a file dialog of the window (the folder of the last one of that kind); the path or None. A mobile
        device's call gets its uploaded files, or a place in its session's folder (remote/files.py)."""
        device = remote_files.current()
        if device is not None:
            return device.ask(save, name, many)
        import webview
        if self._window is None:
            raise RuntimeError(tr('py.no_window'))
        r = self._window.create_file_dialog(webview.FileDialog.SAVE if save else webview.FileDialog.OPEN,
                                            directory=self._dirs.get(kind, ''), save_filename=name,
                                            file_types=types, allow_multiple=many)
        if many:
            r = list(r or [])
            if r:
                self._dirs[kind] = os.path.dirname(r[0])
            return r or None
        if isinstance(r, (list, tuple)):
            r = r[0] if r else None
        if r:
            self._dirs[kind] = os.path.dirname(r)
        return r or None

    # ------------------------------------------------------------------ re-amping (reamp.py): not calls to the pedal's
    # port, so they never wait for one under way
    def reamp_state(self):
        """dict(available, playing, pos, level, error, out): read while the loop plays; out = what comes back from
        the chain (level.Capture.state: LUFS short-term / momentary, peak)"""
        return dict(self._reamp.state(), out=self._capture.state())

    def reamp_info(self):
        """the loaded file (name, frames, region, gain, overview) and the state"""
        return self._reamp.info()

    def reamp_begin(self, name, frames):
        """a decoded file on its way: `frames` samples at 44.1 kHz follow in reamp_chunk()"""
        self._reamp.begin(name, frames)

    def reamp_chunk(self, data):
        """the next part of the decoded file reamp_begin() announced"""
        self._reamp.chunk(data)

    def reamp_end(self):
        """the decoded file is complete; what reamp_info() then gives"""
        return self._reamp.end()

    def reamp_play(self, on):
        """the loop on or off; the chain's output is metered while it plays (an error there only shows in out)"""
        st = self._reamp.play(bool(on))
        if not self._levelling:
            if st['playing'] and not self._capture.running:
                try:
                    self._capture.start()
                except LV.LevelError:
                    pass
            elif not st['playing']:
                self._capture.close()
        return self.reamp_state()

    # ------------------------------------------------------------------ preset volume levelling (level.py)
    def level_plan(self, count):
        """how long measuring count presets takes with the loop loaded now: dict(loop, window, total) in s"""
        return LV.plan_seconds(self._reamp.info(), int(count))

    def level_measure(self, indices, discard=False):
        """each preset of indices played with the re-amp loop and its loudness measured (level.measure), the
        progress box naming the preset (cancellable); the preset that was active is loaded again after. discard:
        the user let the active preset's unsaved edits go (the page asked)"""
        if self._emu:
            raise RuntimeError(tr('py.level_emu'))
        idx = [int(i) for i in indices]
        self._cancel_task = False
        label = tr('py.task_level')

        def prog(done, total, what=''):
            self._progress = dict(label=label + (' · ' + what if what else ''), done=done, total=total,
                                  unit='presets', cancel=True, task='level')
        prog(0, len(idx))
        was = self._reamp.state()['playing']
        self._levelling = True
        try:
            return self._call(lambda p: LV.measure(p, self._reamp, self._capture, idx, prog,
                                                   lambda: self._cancel_task, discard=bool(discard)))
        except LV.LevelError as e:
            raise RuntimeError(str(e)) from None
        finally:
            self._levelling = False
            self._progress = None
            if was:
                self.reamp_play(True)
            else:
                self._capture.close()

    def level_apply(self, changes, discard=False):
        """changes [{index, volume}] written into the stored presets; the old volumes kept for level_undo(): the
        number written"""
        try:
            return self._call(lambda p: LV.apply(p, list(changes or []), os.path.join(LOG_DIR, LV.UNDO_FILE),
                                                 bool(discard)))
        except LV.LevelError as e:
            raise RuntimeError(str(e)) from None

    def level_undo_info(self):
        """the last levelling written (dict(created, count)) or None"""
        return LV.undo_info(os.path.join(LOG_DIR, LV.UNDO_FILE))

    def level_undo(self, discard=False):
        """the volumes before the last levelling back: dict(restored, skipped)"""
        try:
            return self._call(lambda p: LV.undo(p, os.path.join(LOG_DIR, LV.UNDO_FILE), bool(discard)))
        except LV.LevelError as e:
            raise RuntimeError(str(e)) from None

    def reamp_seek(self, pos):
        """the playhead moved to `pos`, in frames"""
        return self._reamp.seek(pos)

    def reamp_region(self, start, end):
        """the part of the file that loops, in frames"""
        return self._reamp.region(start, end)

    def reamp_gain(self, db):
        """the loop's level in dB"""
        return self._reamp.gain(db)

    def _close(self):
        self.t3k_cancel()                           # its window would keep the process alive
        self._ai_door(False)                        # the assistant app's door closes with the Studio
        if self._serving is not None:
            self._serving.close('quit' if self._standby else 'handover')
        self._lm_cancel = True
        LOCAL_SERVER.stop()                         # and so does the local model's server
        self._reamp.close()
        self._capture.close()
        self._closing = True
        self._wake.set()
        with self._lock:
            pedal, self._pedal = self._pedal, None
        if pedal is not None:
            try:
                pedal.close()
            except Exception:                       # noqa: BLE001 - closing anyway
                pass
        self._pedal_lock.release()


def fresh_page(index, storage):
    """the window keeps an HTTP cache, and the page is served from the same address on every run (127.0.0.1,
    pywebview's first port) without a no-store header (bottle's static_file drops the one pywebview sets): a new
    build's index.html could be answered from the cache, with an older build's script. So the cache is emptied
    before the window opens (TONE3000's sign-in is kept: cookies are not in the cache). Windows: the cache is in
    the profile (storage), emptied whenever index.html is not the one it was last run with. macOS: see
    clear_webkit_cache."""
    if sys.platform == 'darwin':
        clear_webkit_cache()
        return
    import hashlib
    import shutil
    try:
        with open(index, 'rb') as f:
            stamp = hashlib.sha1(f.read()).hexdigest()
    except OSError:
        return
    mark = os.path.join(storage, 'page.sha1')
    try:
        with open(mark) as f:
            if f.read().strip() == stamp:
                return
    except OSError:
        pass
    for sub in ('Cache', 'Code Cache'):
        shutil.rmtree(os.path.join(storage, 'EBWebView', 'Default', sub), ignore_errors=True)
    try:
        os.makedirs(storage, exist_ok=True)
        with open(mark, 'w') as f:
            f.write(stamp)
    except OSError:
        pass


def clear_webkit_cache(timeout=5.0):
    """macOS: WKWebView's HTTP cache is not under pywebview's storage_path but in ~/Library/Caches, per app (run
    from source, Python's, which other checkouts share; packaged, the app's own), so it is emptied through WebKit,
    on every run: no one mark could say what each of those caches holds. Call on the main thread, before
    webview.start(). False when it could not be done."""
    try:
        import Foundation
        import WebKit
    except ImportError:
        return False
    done = []
    WebKit.WKWebsiteDataStore.defaultDataStore().removeDataOfTypes_modifiedSince_completionHandler_(
        {WebKit.WKWebsiteDataTypeDiskCache, WebKit.WKWebsiteDataTypeMemoryCache},    # not cookies or local storage
        Foundation.NSDate.distantPast(), lambda: done.append(True))
    # the removal ends on the main run loop, which is not running yet
    end = time.monotonic() + timeout
    while not done and time.monotonic() < end:
        Foundation.NSRunLoop.currentRunLoop().runUntilDate_(Foundation.NSDate.dateWithTimeIntervalSinceNow_(0.05))
    return bool(done)


def main(argv=None):
    ap = argparse.ArgumentParser(prog='waveod_studio --web')
    ap.add_argument('--emu', metavar='FW.bin', help=tr('py.arg_emu'))
    ap.add_argument('--port', help=tr('py.arg_port'))
    ap.add_argument('--dev', action='store_true', help=tr('py.arg_dev'))
    ap.add_argument('--debug', action='store_true', help=tr('py.arg_debug'))
    a = ap.parse_args(argv)
    try:
        import webview
    except ImportError:
        print(tr('py.need_pywebview'), file=sys.stderr)
        return 1
    index = os.path.join(WEB, 'index.html')
    if not a.dev and not os.path.exists(index):
        print(tr('py.page_missing'), file=sys.stderr)
        return 1
    if not a.emu:
        owner.claim_studio()                        # the headless service stands aside while this process lives
    api = Api(a.emu, a.port)
    autostart.repair()                              # the app may have moved since the login entry was made
    api._remote_host().watch()                      # serves only while remote control is on
    LOCAL_SERVER.stop_on_signals()
    api._ai_resume()
    # the page reaches Api through a door that asks for this run's key (door.py), and the key goes to the page itself:
    # a block's editor that is a page's code runs in a frame of its own, which gets neither
    way, key = door(api)
    window = webview.create_window('waveod Studio', DEV_URL if a.dev else index, js_api=way, width=1440,
                                   height=900, min_size=(1100, 720), background_color='#0A0A09')
    api._window = window
    window.events.closed += api._close
    window.events.loaded += lambda *_: window.evaluate_js(key_script(key))
    # a kept profile (not private): TONE3000's sign-in in its window lasts between runs. Its HTTP cache is emptied
    # so that a new build's page shows (fresh_page); the page's preferences are the backend's (prefs.json)
    storage = os.path.join(LOG_DIR, 'webview')
    if not a.dev:
        fresh_page(index, storage)
    webview.start(http_server=not a.dev, debug=a.debug, private_mode=False, storage_path=storage)
    return 0


if __name__ == '__main__':
    sys.exit(main())
