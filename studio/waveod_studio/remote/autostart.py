# Author: Matt Lalumiere
"""`service run` at login, for this user only and with no administrator rights: a LaunchAgent on macOS, a value
under the Run key on Windows."""
import os
import plistlib
import subprocess
import sys

from waveod_studio.i18n import tr

NAME = 'com.waveod.service'
RUN_KEY = r'Software\Microsoft\Windows\CurrentVersion\Run'


def command():
    """what starts the service: the packaged app's own executable, or this Python"""
    if getattr(sys, 'frozen', False):
        return [sys.executable, 'service', 'run']
    python = sys.executable
    if sys.platform == 'win32':                     # no console window at login
        quiet = os.path.join(os.path.dirname(python), 'pythonw.exe')
        python = quiet if os.path.exists(quiet) else python
    return [python, '-m', 'waveod_studio', 'service', 'run']


def _root():
    """the folder holding waveod_studio, when run from the sources"""
    return os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def plist_path():
    return os.path.join(os.path.expanduser('~'), 'Library', 'LaunchAgents', NAME + '.plist')


def plist():
    d = dict(Label=NAME, ProgramArguments=command(), RunAtLoad=True, ProcessType='Interactive',
             KeepAlive=dict(SuccessfulExit=False), ThrottleInterval=30)
    if not getattr(sys, 'frozen', False):
        d['EnvironmentVariables'] = dict(PYTHONPATH=_root())
    return plistlib.dumps(d)


def windows_command():
    args = command()
    if not getattr(sys, 'frozen', False):           # -m finds the package from the folder it is started in
        args = [args[0], '-c', 'import runpy, sys; sys.path.insert(0, %r); sys.argv[1:] = ["service", "run"]; '
                'runpy.run_module("waveod_studio", run_name="__main__")' % _root()]
    return subprocess.list2cmdline(args)


def _winreg():
    import winreg
    return winreg


def enabled():
    if sys.platform == 'darwin':
        return os.path.isfile(plist_path())
    if sys.platform == 'win32':
        reg = _winreg()
        try:
            with reg.OpenKey(reg.HKEY_CURRENT_USER, RUN_KEY) as k:
                reg.QueryValueEx(k, NAME)
            return True
        except OSError:
            return False
    return False


def set_enabled(on):
    """write or remove the entry: it takes effect at the next login"""
    if sys.platform == 'darwin':
        path = plist_path()
        if on:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(plist())
        elif os.path.exists(path):
            os.remove(path)
    elif sys.platform == 'win32':
        reg = _winreg()
        with reg.CreateKey(reg.HKEY_CURRENT_USER, RUN_KEY) as k:
            if on:
                reg.SetValueEx(k, NAME, 0, reg.REG_SZ, windows_command())
            else:
                try:
                    reg.DeleteValue(k, NAME)
                except OSError:
                    pass
    else:
        raise RuntimeError(tr('py.remote_login_unsupported'))


def repair():
    """the app was moved or updated: point an existing entry at it again"""
    try:
        if enabled():
            set_enabled(True)
    except OSError:
        pass
