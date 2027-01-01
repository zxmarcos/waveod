# Author: Matt Lalumiere
"""What the signatures cannot say about each operation, for the reference and for callers that must know whether
something changes the pedal (tests/test_api.py keeps this complete).

SUBJECTS: {title: {name: (effect, confirm, protocol, note)}}
  effect    LOCAL    the computer only
            NET      the network, never the pedal
            READ     reads the pedal
            LIVE     changes what the pedal is doing, nothing stored
            WRITE    changes what the pedal stores
  confirm   what the page asks before calling: ASK (a question, sometimes only when something would be replaced),
            SHEET (a review whose button calls it), NONE. The API itself never asks: a caller of a WRITE does.
  protocol  the lowest the pedal needs; 0 = whatever Studio itself needs (webapp.NEEDS) or no pedal
  note      for a WRITE: what is replaced and whether a copy is kept
"""
LOCAL, NET, READ, LIVE, WRITE = 'computer', 'network', 'reads the pedal', 'live, not stored', 'writes the pedal'
ASK, SHEET, NONE = 'question', 'review sheet', 'none'


def _plain(effect, *names, protocol=0):
    return {n: (effect, NONE, protocol, '') for n in names}


SUBJECTS = {
    'Connection and preferences': {
        **_plain(LOCAL, 'status', 'retry', 'hello', 'progress', 'cancel_task', 'cancel_update', 'prefs', 'set_prefs',
                 'set_language'),
        **_plain(READ, 'meters', protocol=21),
        **_plain(READ, 'levels', protocol=29),
        **_plain(READ, 'block_status', protocol=32),
    },
    'Edited preset': {
        **_plain(READ, 'rig', 'block', 'catalog'),
        'edit': (WRITE, NONE, 0, 'Live, except EDIT_SAVE, which stores the edited preset over the place given. No copy.'),
        'load': (LIVE, NONE, 0, ''),
    },
    'Stored presets': {
        **_plain(READ, 'presets', 'preset', 'compare', 'export_preset', 'backup'),
        **_plain(LOCAL, 'pick_preset', 'pick_backup'),
        **_plain(READ, 'pack_plan'),
        'rename': (WRITE, NONE, 0, 'The name only. No copy.'),
        'move': (WRITE, NONE, 0, 'Reorders places; the page offers Undo (a move back).'),
        'copy': (WRITE, ASK, 0, 'Replaces `dst`. No copy.'),
        'erase': (WRITE, ASK, 22, 'Empties the place. A copy goes to the vault first; undo_erase puts the last one back.'),
        'undo_erase': (WRITE, NONE, 22, 'Writes only into the place while it is still empty.'),
        'import_preset': (WRITE, ASK, 0, 'Replaces the place. No copy.'),
        'import_pack': (WRITE, SHEET, 0, 'The preset replaces its place; modules, captures and IRs go where pack_plan '
                        'said. No copy.'),
        'restore': (WRITE, ASK, 0, 'Replaces every place in the backup and, when it has one, the global table. No copy.'),
    },
    'Controls': {
        **_plain(READ, 'controls', 'global_controls'),
        'write_controls': (WRITE, ASK, 0, "Replaces the preset's table and, if given, its modulators. No copy."),
        'write_global_controls': (WRITE, SHEET, 3, 'Replaces the global table. No copy.'),
        **_plain(LIVE, 'live_controls', protocol=23),
    },
    'Drum patterns': {
        **_plain(READ, 'drums', 'drum_pattern', protocol=7),
        **_plain(LOCAL, 'pick_midi', 'midi_preview'),
        **_plain(LIVE, 'drum_play', protocol=7),
        'drum_import': (WRITE, SHEET, 7, 'Replaces the place. No copy.'),
        'drum_rename': (WRITE, NONE, 7, 'The name only.'),
        'drum_empty': (WRITE, ASK, 7, 'Removes the pattern. A copy goes to the vault first.'),
    },
    'Favorites and block clipboard': {
        **_plain(READ, 'favorites', 'favorite_export', protocol=17),
        **_plain(LIVE, 'favorite_apply', protocol=17),
        **_plain(READ, 'block_copy', protocol=19),
        **_plain(LIVE, 'block_paste', protocol=19),
        'favorite_save': (WRITE, ASK, 17, 'With `key`, replaces that favorite. No copy.'),
        'favorite_rename': (WRITE, NONE, 17, 'The name only.'),
        'favorite_default': (WRITE, NONE, 17, 'A mark; the model\'s other default loses it.'),
        'favorite_delete': (WRITE, ASK, 17, 'Removes it. A copy goes to the vault first.'),
        'favorite_import': (WRITE, NONE, 17, 'Adds; replaces nothing.'),
    },
    'Effect library': {
        **_plain(READ, 'library', protocol=5),
        **_plain(LOCAL, 'pick_modules', 'editors', 'editor_file'),
        **_plain(NET, 'wvlib_list', 'wvlib_preview'),
        'install_modules': (WRITE, SHEET, 5, 'Rewrites the library; a module with the same id is replaced. No copy.'),
        'wvlib_install': (WRITE, SHEET, 5, 'As install_modules, downloading the effect.'),
        'remove_modules': (WRITE, ASK, 5, 'Rewrites the library without them. A copy goes to the vault first.'),
    },
    'Memory': {
        **_plain(READ, 'memory', 'memory_usage'),
        **_plain(LOCAL, 'vault_list'),
        'vault_restore': (WRITE, ASK, 0, 'Adds only: a taken place goes to a free one; an IR or capture waits for its '
                          'own slot to be free.'),
        'ir_delete': (WRITE, ASK, 34, 'Empties the slot. A copy goes to the vault first.'),
        'capture_delete': (WRITE, ASK, 34, 'Empties the slot. A copy goes to the vault first.'),
    },
    'Themes': {
        **_plain(LOCAL, 'theme_palettes', 'theme_problems', 'theme_derive', 'theme_open', 'theme_save'),
        **_plain(READ, 'theme_pedal', 'theme_picture'),
        **_plain(READ, 'theme_read', protocol=34),
        **_plain(LIVE, 'theme_preview', 'theme_preview_end', protocol=34),
        'theme_install': (WRITE, ASK, 34, 'Replaces the place. A copy of what it held goes to the vault first.'),
        'theme_remove': (WRITE, ASK, 34, 'Empties the place. A copy goes to the vault first.'),
        'theme_use': (WRITE, NONE, 34, 'The Theme setting only.'),
    },
    'Remote control': {
        **_plain(LOCAL, 'remote_status', 'remote_pair_state', 'remote_pair_answer', 'remote_pair_cancel',
                 'remote_device_set', 'remote_device_remove', 'layouts',
                 'remote_confirm_state', 'remote_confirm_answer', 'layout_save', 'layout_delete'),
        **_plain(NET, 'remote_set', 'remote_pair_start'),
        **_plain(READ, 'live_state'),
        'run_action': (LIVE, NONE, 0, ''),
    },
    'Assistant': {
        **_plain(LOCAL, 'assistant_status', 'assistant_cancel_sign_in', 'assistant_disconnect', 'assistant_offered',
                 'assistant_app', 'assistant_open', 'assistant_service', 'assistant_local_progress',
                 'assistant_local_cancel'),
        **_plain(LOCAL, 'assistant_local'),
        'assistant_local_setup': (NET, ASK, 0, 'Downloads and installs on this computer a runtime and a model.'),
        'assistant_local_remove': (LOCAL, ASK, 0, 'Deletes what the local setup downloaded.'),
        'assistant_connect': (LOCAL, ASK, 0, 'Writes the settings of Claude Code or the Claude desktop app.'),
        **_plain(NET, 'assistant_set_key', 'assistant_sign_in', 'assistant_models', 'assistant_patches',
                 'assistant_themes', 'assistant_start'),
        **_plain(LOCAL, 'assistant_progress', 'assistant_cancel', 'assistant_local_server'),
        'assistant_apply': (LIVE, ASK, 18, 'Loads the place and edits it; load(index) undoes. Nothing is stored.'),
        'assistant_save': (WRITE, ASK, 18, 'Replaces the place. A copy goes to the vault first.'),
    },
    'Sound catalogue': {
        **_plain(READ, 'sound_catalog'),
    },
    'Captures and IRs': {
        **_plain(READ, 'clones', protocol=6),
        **_plain(READ, 'irs'),
        **_plain(LOCAL, 'pick_nam', 'capture_preview', 'nam_preview', 'pick_ir', 'ir_preview'),
        'write_nam': (WRITE, SHEET, 6, 'Replaces the Clone slot. No copy.'),
        'write_capture': (WRITE, SHEET, 6, 'Replaces the Clone slot. No copy.'),
        'write_clone_fit': (WRITE, SHEET, 6, 'Replaces the Clone slot. No copy.'),
        'write_ir': (WRITE, SHEET, 0, 'Replaces the IR slot. No copy.'),
        'rename_ir': (WRITE, NONE, 0, 'The name only.'),
    },
    'TONE3000': {
        **_plain(NET, 't3k_begin', 't3k_state', 't3k_cancel', 't3k_show', 't3k_fetch', 't3k_open'),
    },
    'Global settings': {
        **_plain(READ, 'settings', protocol=9),
        'set_settings': (WRITE, NONE, 9, 'Replaces the settings given. No copy.'),
        'eq_profiles': (WRITE, NONE, 25, 'op 0 reads; 1 renames; 2 replaces the profile with the EQ playing. No copy.'),
    },
    'Pedal, firmware and updates': {
        **_plain(READ, 'pedal_info', 'dump_flash'),
        **_plain(READ, 'latency', protocol=4),
        **_plain(LIVE, 'measure_latency', protocol=4),
        **_plain(LOCAL, 'pick_dump', 'pick_firmware', 'firmware_info', 'open_url'),
        **_plain(NET, 'update_check', 'update_download_firmware'),
        'update_firmware': (WRITE, SHEET, 0, 'Replaces the firmware. Presets stay; the original firmware may lose the '
                            'effect library.'),
    },
    'Performance': {
        **_plain(READ, 'perf_profile', protocol=11),
        **_plain(LIVE, 'perf_bench', protocol=11),
        **_plain(LOCAL, 'pick_bench_module', 'bench_module', 'bench_stamp'),
    },
    'Re-amp and level volumes': {
        **_plain(LOCAL, 'reamp_state', 'reamp_info', 'reamp_begin', 'reamp_chunk', 'reamp_end', 'reamp_seek',
                 'reamp_region', 'reamp_gain', 'level_plan', 'level_undo_info'),
        **_plain(LIVE, 'reamp_play', 'level_measure'),
        'level_apply': (WRITE, SHEET, 0, 'Replaces the preset volumes given; the old ones are kept for level_undo.'),
        'level_undo': (WRITE, NONE, 0, 'Puts the volumes of the last level_apply back.'),
    },
}
