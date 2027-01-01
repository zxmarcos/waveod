"""The settings folder (waveod_studio/paths.py): each system's place, and macOS's copy of a file from the old one.
    python tests/test_paths.py
"""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import paths  # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write(text)


def read(path):
    with open(path) as f:
        return f.read()


def main():
    real = sys.platform
    with tempfile.TemporaryDirectory() as home:
        os.environ.update(HOME=home, USERPROFILE=home, APPDATA=os.path.join(home, 'AppData'))
        old = os.path.join(home, 'waveodStudio', 'session.json')
        put(old, 'old')

        sys.platform = 'win32'
        want = os.path.join(home, 'AppData', 'waveodStudio', 'session.json')
        check(paths.data_file('session.json') == want and not os.path.exists(want), 'Windows: %APPDATA%, nothing copied')

        sys.platform = 'darwin'
        want = os.path.join(os.path.expanduser('~/Library/Application Support'), 'waveodStudio', 'session.json')
        got = paths.data_file('session.json')
        check(got == want and read(got) == 'old' and read(old) == 'old', 'macOS: the old file copied, and kept')
        put(want, 'new')
        check(read(paths.data_file('session.json')) == 'new', 'macOS: a file in the new place is not overwritten')
        check(not os.path.exists(paths.data_file('other.json')), 'macOS: nothing made up for a file never saved')
    sys.platform = real
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
