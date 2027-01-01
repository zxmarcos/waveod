"""Which operations a phone may call (specs/010-remote-service/contracts/remote-api.md). Every operation of the API is
in one of the lists here, so a new one is not open to phones, or closed to them, by accident. No pedal.
python tests/test_remote_policy.py"""
import inspect
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio.api.registry import SUBJECTS                             # noqa: E402
from waveod_studio.remote import policy                                     # noqa: E402
from waveod_studio.webapp import Api                                        # noqa: E402

REFUSED = """
assistant_app assistant_cancel_sign_in assistant_connect assistant_disconnect assistant_local assistant_local_cancel
assistant_local_progress assistant_local_remove assistant_local_server assistant_local_setup assistant_open
assistant_set_key assistant_sign_in bench_module bench_stamp block_status editor_file editors open_url
pick_bench_module prefs remote_confirm_answer
remote_confirm_state remote_device_remove remote_device_set remote_pair_answer remote_pair_cancel remote_pair_start
remote_pair_state remote_set remote_status set_language set_prefs t3k_begin t3k_cancel t3k_fetch t3k_open t3k_show
t3k_state
""".split()

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def main():
    ops = {n for s in SUBJECTS.values() for n in s}
    open_, shut = set(policy.FULL), set(REFUSED)
    check(policy.PLAY <= policy.EDIT <= policy.FULL, 'each level includes the one before')
    check(not open_ & shut, 'nothing is both: %s' % sorted(open_ & shut))
    check(ops == open_ | shut, 'every operation is decided: %s' % sorted(ops ^ (open_ | shut)))
    for name in sorted(shut) + ['_call', '_close', '__class__', 'nothing']:
        if any(policy.allowed(level, name, []) for level in policy.LEVELS):
            check(False, '%s can be called' % name)
    check(not policy.allowed('other', 'status', []), 'an unknown level may do nothing')
    check(not policy.allowed('play', 'edit', [11, 0]) and policy.allowed('edit', 'edit', [11, 0])
          and policy.allowed('play', 'edit', [1, 0]), 'saving through edit() needs the edit level')
    check(not policy.allowed('play', 'set_settings', [{'standby': 1}])
          and not policy.allowed('edit', 'set_settings', [{'usb_mode': 0}]), 'settings, never the USB mode')
    for op in (1, 2):
        check(not policy.allowed('play', 'eq_profiles', [op, 0]), 'play: eq_profiles %d' % op)
    check(policy.allowed('full', 'erase', [1]) and not policy.allowed('edit', 'erase', [1])
          and policy.allowed('full', 'edit', [11, 0]) and policy.allowed('full', 'eq_profiles', [1, 0]),
          'deleting needs the full level, which saves too')
    check(not policy.allowed('full', 'set_settings', [{'usb_mode': 0}]), 'full: still never the USB mode')
    owns = {'/session/a.wvp'}.__contains__
    check(policy.paths_ok('import_preset', [1, '/session/a.wvp'], owns)
          and not policy.paths_ok('import_preset', [1, '/etc/passwd'], owns)
          and not policy.paths_ok('import_preset', [1], owns)
          and not policy.paths_ok('install_modules', [['/session/a.wvp', '/etc/passwd']], owns)
          and not policy.paths_ok('update_firmware', [['/session/a.wvp']], owns),
          'a file named is one of the session')
    check(policy.paths_ok('backup', [], owns) and not policy.paths_ok('backup', ['/tmp/x'], owns)
          and not policy.paths_ok('perf_bench', [dict(kind='file', path='/x.c'), {}], owns),
          'no path to write to, nothing of the computer to build')
    for name in sorted(policy.FULL):
        params = list(inspect.signature(getattr(Api, name)).parameters)[1:]
        for at, p in enumerate(params):
            if p in ('path', 'paths') and name != 'backup':
                check(policy.PATHS.get(name, policy.PATH_LISTS.get(name)) == at, '%s: its path is checked' % name)
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
