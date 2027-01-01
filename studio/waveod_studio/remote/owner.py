# Author: Matt Lalumiere
"""Which process has the pedal. Windows would refuse a second opening of its MIDI port; macOS would not, and two
readers would take each other's answers. Two advisory locks in the data folder, dropped by the system when a
process ends however it ends:

    studio.lock   held by the Studio (and its command line and classic window) while it runs
    pedal.lock    held by whoever has the pedal's port open

The headless service gives the pedal up while studio.lock is held."""
import os
import sys
import time

from waveod_studio import paths


class Lock:
    def __init__(self, name, folder=None):
        self.path = os.path.join(folder or paths.data_dir(), name)
        self._f = None

    @property
    def held(self):
        """by this object"""
        return self._f is not None

    def acquire(self, wait=0.0):
        """True when this object holds it now"""
        if self._f is not None:
            return True
        end = time.monotonic() + wait
        try:
            os.makedirs(os.path.dirname(self.path), exist_ok=True)
            f = open(self.path, 'ab')
        except OSError:
            return True                 # no data folder to agree in: behave as without the lock
        while True:
            try:
                _lock(f)
                self._f = f
                return True
            except OSError:
                if time.monotonic() >= end:
                    f.close()
                    return False
                time.sleep(0.05)

    def release(self):
        f, self._f = self._f, None
        if f is not None:
            try:
                _unlock(f)
            except OSError:
                pass
            f.close()

    def taken(self):
        """does anyone (this object apart) hold it?"""
        probe = Lock(os.path.basename(self.path), os.path.dirname(self.path))
        if probe.acquire():
            probe.release()
            return False
        return True


if sys.platform == 'win32':
    import msvcrt

    def _lock(f):
        f.seek(0)
        msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)

    def _unlock(f):
        f.seek(0)
        msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, 1)
else:
    import fcntl

    def _lock(f):
        fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)

    def _unlock(f):
        fcntl.flock(f.fileno(), fcntl.LOCK_UN)


_studio = None


def studio_lock():
    return Lock('studio.lock')


def pedal_lock():
    return Lock('pedal.lock')


def claim_studio(wait_for_pedal=0.0):
    """the Studio (or a command of it) is running: the service stands aside. Kept until the process ends. With
    wait_for_pedal, also waits for the service to let go; False when the pedal stayed taken."""
    global _studio
    if _studio is None:
        _studio = studio_lock()
    if not _studio.acquire(wait=0.2):
        return True                     # another Studio: the two settle it at the port, as before
    if not wait_for_pedal:
        return True
    probe = pedal_lock()
    if probe.acquire(wait=wait_for_pedal):
        probe.release()
        return True
    return False
