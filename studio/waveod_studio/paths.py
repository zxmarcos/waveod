"""Where waveod Studio keeps its settings and logs, the same folder for both interfaces:
%APPDATA%\\waveodStudio on Windows, ~/Library/Application Support/waveodStudio on macOS, ~/waveodStudio elsewhere."""
import os
import shutil
import sys


def data_dir():
    """the folder (not created here)"""
    if sys.platform == 'darwin':
        base = os.path.expanduser('~/Library/Application Support')
    else:
        base = os.environ.get('APPDATA', os.path.expanduser('~'))
    return os.path.join(base, 'waveodStudio')


def data_file(name):
    """data_dir()/name. On macOS the window interface used to keep its files in ~/waveodStudio: such a file is
    copied over the first time it is asked for (the old one stays, for an older version of the app)."""
    new = os.path.join(data_dir(), name)
    old = os.path.join(os.path.expanduser('~'), 'waveodStudio', name)
    if sys.platform == 'darwin' and not os.path.exists(new) and os.path.isfile(old):
        try:
            os.makedirs(os.path.dirname(new), exist_ok=True)
            shutil.copy2(old, new)
        except OSError:
            return old                              # keep using what can be read
    return new
