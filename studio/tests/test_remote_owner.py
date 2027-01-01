"""Who has the pedal (specs/010-remote-service): the locks between processes, the headless service standing aside for
the Studio, and the login entry. No pedal, nothing outside a temporary home. python tests/test_remote_owner.py"""
import os
import plistlib
import subprocess
import sys
import tempfile

STUDIO = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, STUDIO)
_home = tempfile.mkdtemp()
os.environ.update(HOME=_home, USERPROFILE=_home, APPDATA=_home)
from waveod_studio.remote import autostart, owner, pairing, service          # noqa: E402

failed = 0

HOLD = """import sys
sys.path.insert(0, sys.argv[1])
from waveod_studio.remote import owner
assert owner.claim_studio()
print('held', flush=True)
sys.stdin.read()
"""


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class FakeApi:
    def __init__(self):
        self.log = []

    def _take(self):
        self.log.append('take')

    def _leave(self):
        self.log.append('leave')


class FakeHost:
    force, error = False, ''

    def __init__(self):
        self.store, self.log, self.running = pairing.Store(), [], False

    def start(self):
        if not self.running:
            self.log.append('start')
        self.running = True
        return True

    def stop(self, reason):
        if self.running:
            self.log.append('stop ' + reason)
        self.running = False


def studio():
    p = subprocess.Popen([sys.executable, '-c', HOLD, STUDIO], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         env=os.environ)
    assert p.stdout.readline().strip() == b'held'
    return p


def main():
    a, b = owner.pedal_lock(), owner.pedal_lock()
    check(a.acquire() and a.acquire() and not b.acquire() and b.taken(), 'one holder at a time')
    a.release()
    check(b.acquire(), 'free again after release')
    b.release()

    api, host = FakeApi(), FakeHost()
    s = service.Service(api, host)
    s.step()
    check(not api.log and not host.log, 'remote control off: the service leaves the pedal alone')
    host.store.update(lambda d: d.update(enabled=True))
    s.step()
    check(api.log == ['take'] and host.log == ['start'], 'on: it takes the pedal and serves')
    p = studio()
    s.step()
    check(api.log == ['take', 'leave'] and host.log == ['start', 'stop handover'],
          'the Studio opened: server down, then the pedal given up')
    s.step()
    check(api.log == ['take', 'leave'], 'and it stays aside')
    p.kill()
    p.wait()
    s.step()
    check(api.log[-1] == 'take' and host.log[-1] == 'start', 'the Studio killed: taken back')
    host.store.update(lambda d: d.update(enabled=False))
    s.step()
    check(host.log[-1] == 'stop off' and api.log[-1] == 'leave', 'turned off: stopped')

    if sys.platform in ('darwin', 'win32'):
        real = autostart._winreg
        if sys.platform == 'win32':                  # the test must not touch the machine's registry
            class Reg:
                HKEY_CURRENT_USER, REG_SZ, rows = 0, 1, {}

                class Key:
                    def __enter__(self): return self
                    def __exit__(self, *a): pass

                def OpenKey(self, *a): return self.Key()
                CreateKey = OpenKey

                def QueryValueEx(self, k, n):
                    if n not in self.rows:
                        raise OSError
                    return self.rows[n], 1

                def SetValueEx(self, k, n, z, t, v): self.rows[n] = v
                def DeleteValue(self, k, n): del self.rows[n]
            autostart._winreg = lambda reg=Reg(): reg
        check(not autostart.enabled(), 'no login entry at first')
        autostart.set_enabled(True)
        check(autostart.enabled(), 'login on')
        if sys.platform == 'darwin':
            with open(autostart.plist_path(), 'rb') as f:
                d = plistlib.load(f)
            check(autostart.plist_path().startswith(_home) and d['ProgramArguments'][-2:] == ['service', 'run']
                  and d['RunAtLoad'], 'the LaunchAgent runs `service run`')
        else:
            check('service' in autostart.windows_command(), 'the Run value starts the service')
        autostart.set_enabled(False)
        check(not autostart.enabled(), 'login off')
        autostart._winreg = real
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
