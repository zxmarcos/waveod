"""All of waveod Studio's tests that need no pedal, the same on Windows, macOS and in CI.

    python studio/run_tests.py               every studio/tests/test_*.py
    python studio/run_tests.py link pack     only these

Each test runs in its own process, with a temporary home folder (no user settings are read or written) and with
the computer's MIDI ports hidden (a connected pedal is never opened).
"""
import glob
import os
import subprocess
import sys
import tempfile

STUDIO = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.join(STUDIO, 'tests')
SKIP = {'test_emulator.py': 'needs a built firmware and its ELF (python tests/test_emulator.py WAVEOD.bin)',
        'test_remote_emu.py': 'needs a built firmware and its ELF (python tests/test_remote_emu.py WAVEOD.bin)'}
TIMEOUT = 600

# run before the test: hide the real ports; the tests that need a pedal put their own fake in place of these
BOOT = """
import runpy, sys
studio, test = sys.argv[1], sys.argv[2]
sys.path[:0] = [test.rsplit('/', 1)[0], studio]
from waveod_studio.usb import htmidi
def no_port(*a, **k):
    raise htmidi.PortError('no MIDI ports while testing')
htmidi.list_ports, htmidi.Port = lambda: ([], []), no_port
sys.argv = [test]
runpy.run_path(test, run_name='__main__')
"""


def main(names):
    tests = sorted(glob.glob(os.path.join(TESTS, 'test_*.py')))
    if names:
        wanted = {'test_%s.py' % n.removeprefix('test_').removesuffix('.py') for n in names}
        unknown = wanted - {os.path.basename(t) for t in tests}
        if unknown:
            sys.exit('no such test: %s' % ', '.join(sorted(unknown)))
        tests = [t for t in tests if os.path.basename(t) in wanted]
    failed = passed = skipped = 0
    for test in tests:
        name = os.path.basename(test)
        if name in SKIP:
            print('SKIP  %s: %s' % (name, SKIP[name]), flush=True)
            skipped += 1
            continue
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as home:
            env = dict(os.environ, HOME=home, USERPROFILE=home, APPDATA=home, LOCALAPPDATA=home,
                       PYTHONUTF8='1', PYTHONDONTWRITEBYTECODE='1')
            try:
                r = subprocess.run([sys.executable, '-c', BOOT, STUDIO, test.replace(os.sep, '/')], env=env,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=TIMEOUT)
                ok, out = r.returncode == 0, r.stdout.decode('utf-8', 'replace')
            except subprocess.TimeoutExpired as e:
                ok, out = False, '%s\ntimed out after %d s' % ((e.stdout or b'').decode('utf-8', 'replace'), TIMEOUT)
        print('%s  %s' % ('PASS' if ok else 'FAIL', name), flush=True)
        if ok:
            passed += 1
        else:
            failed += 1
            print(out.encode(sys.stdout.encoding or 'ascii', 'replace').decode(sys.stdout.encoding or 'ascii'))
    print('%d passed, %d failed, %d skipped' % (passed, failed, skipped))
    return 1 if failed or not tests else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
