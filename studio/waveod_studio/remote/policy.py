# Author: Matt Lalumiere
"""What a paired device may call. An operation not listed here is refused, so a new Studio operation stays local
until someone adds it (studio/tests/test_remote_policy.py lists every one as allowed or left out).

play: nothing stored on the pedal changes (the pedal itself remembers a few settings its MIDI controls change).
edit: adds operations that store something the person names.
full: adds what Studio does with the pedal: deleting, restoring, files, IRs, captures, modules, themes, firmware,
the assistant. Granted per device at the computer, over TLS only. A file is one the device uploaded or a dialog's
stand-in (remote/files.py), and firmware is written only after a yes at the computer (remote/approval.py).
Never at any level: the computer's settings, keys and sign-ins, what opens a window or a browser there, the module
build tools, and the remote control's own."""
import math

from waveod_studio import protocol as P

PLAY = frozenset((
    'status', 'retry', 'hello', 'progress', 'meters', 'levels',
    'rig', 'block', 'catalog', 'presets', 'preset', 'compare', 'controls', 'global_controls', 'drums',
    'drum_pattern', 'favorites', 'settings', 'pedal_info', 'irs', 'clones', 'library', 'sound_catalog',
    'load', 'edit', 'drum_play', 'favorite_apply', 'block_copy', 'block_paste', 'eq_profiles',
    'live_state', 'layouts', 'layout_save', 'layout_delete', 'run_action'))

EDIT = PLAY | frozenset((
    'copy', 'move', 'rename', 'write_controls', 'write_global_controls', 'live_controls', 'set_settings',
    'favorite_save', 'favorite_rename', 'favorite_default', 'drum_rename', 'theme_use'))

FULL = EDIT | frozenset((
    'erase', 'undo_erase', 'export_preset', 'pick_preset', 'import_preset', 'pack_plan', 'import_pack', 'backup',
    'pick_backup', 'restore',
    'drum_empty', 'drum_import', 'pick_midi', 'midi_preview',
    'favorite_delete', 'favorite_export', 'favorite_import',
    'pick_modules', 'install_modules', 'remove_modules', 'wvlib_list', 'wvlib_preview', 'wvlib_install',
    'clones', 'pick_nam', 'capture_preview', 'nam_preview', 'write_nam', 'write_capture', 'write_clone_fit',
    'pick_ir', 'ir_preview', 'write_ir', 'rename_ir', 'ir_delete', 'capture_delete',
    'memory', 'memory_usage', 'vault_list', 'vault_restore',
    'theme_palettes', 'theme_problems', 'theme_derive', 'theme_open', 'theme_save', 'theme_pedal', 'theme_picture',
    'theme_read', 'theme_preview', 'theme_preview_end', 'theme_install', 'theme_remove',
    'latency', 'measure_latency', 'perf_profile', 'perf_bench',
    'reamp_state', 'reamp_info', 'reamp_begin', 'reamp_chunk', 'reamp_end', 'reamp_play', 'reamp_seek',
    'reamp_region', 'reamp_gain', 'level_plan', 'level_measure', 'level_apply', 'level_undo', 'level_undo_info',
    'dump_flash', 'pick_dump', 'cancel_task',
    'pick_firmware', 'firmware_info', 'update_check', 'update_download_firmware', 'update_firmware', 'cancel_update',
    'assistant_status', 'assistant_offered', 'assistant_models', 'assistant_patches', 'assistant_themes',
    'assistant_start', 'assistant_progress', 'assistant_cancel', 'assistant_apply', 'assistant_save',
    'assistant_service'))

LEVELS = dict(play=PLAY, edit=EDIT, full=FULL)

# the arguments that are files of the computer: a device may only name one its own session has (remote/files.py)
PATHS = dict(import_preset=1, pack_plan=1, import_pack=1, restore=0, firmware_info=0, update_firmware=0,
             write_nam=1, write_capture=1, write_clone_fit=1, write_ir=1, capture_preview=0, nam_preview=0,
             ir_preview=0, midi_preview=0, drum_import=1)
PATH_LISTS = dict(install_modules=0)
CONFIRMED = frozenset(('update_firmware',))             # only after a yes at the computer


def paths_ok(name, args, owns):
    """does the call name no file but the session's own?"""
    if name in PATHS:
        at = PATHS[name]
        return len(args) > at and isinstance(args[at], str) and owns(args[at])
    if name in PATH_LISTS:
        at = PATH_LISTS[name]
        return (len(args) > at and isinstance(args[at], list)
                and all(isinstance(x, str) and owns(x) for x in args[at]))
    if name == 'backup':                        # a path of its own only from the file dialog's stand-in
        return not args or list(args) == [None]
    if name == 'perf_bench':                    # a file to measure is built by the computer's compiler
        return bool(args) and isinstance(args[0], dict) and args[0].get('kind') == 'catalog'
    return True


# answered at once, never queued behind a call to the pedal
AT_ONCE = frozenset(('status', 'progress', 'meters', 'levels', 'cancel_task', 'cancel_update', 'assistant_cancel',
                     'assistant_progress'))

SETTINGS_NEVER = frozenset(('usb_mode',))       # "2-In 2-Out" removes the MIDI port: nothing could undo it remotely


def _int(x):
    """x when it is a whole number as JSON writes one, else None (int() would turn 11.5 into EDIT_SAVE)"""
    if isinstance(x, bool):
        return None
    if isinstance(x, int):
        return x
    if isinstance(x, float) and math.isfinite(x) and x == int(x):
        return int(x)
    return None


def _settings_ok(changes):
    if not isinstance(changes, dict):
        return False
    for name, v in changes.items():
        if name == 'eq':
            if not isinstance(v, dict):
                return False
            for k in v:                         # the id sent is SETTING_EQ + k: k must stay inside the EQ
                if not (isinstance(k, str) and k.isascii() and k.isdigit() and int(k) <= 30):
                    return False
        elif name in SETTINGS_NEVER or name not in P.SETTING_IDS:
            return False
    return True


def allowed(level, name, args):
    ops = LEVELS.get(level, ())
    if name not in ops:
        return False
    if name == 'edit':
        op = _int(args[0]) if args else None
        return op is not None and (op != P.EDIT_SAVE or level != 'play')
    if name == 'eq_profiles':
        op = _int(args[0]) if args else 0
        return op == 0 or (op in (1, 2) and level != 'play')
    if name == 'set_settings':
        return len(args) == 1 and _settings_ok(args[0])
    return True
