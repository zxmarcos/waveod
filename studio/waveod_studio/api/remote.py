"""The Remote control panel (specs/010-remote-service). None of these can be called remotely (remote/policy.py)."""
from waveod_studio.api.base import Host
from waveod_studio.remote.host import Host as Serving


class RemoteOps(Host):
    _serving = None                                 # remote.host.Host, made when first needed

    def _remote_host(self):
        if self._serving is None:
            self._serving = Serving(self)
        return self._serving

    def remote_status(self):
        """remote control as it stands: dict(enabled, running, port, secure, login, error, name, addresses, devices=[{id,
        name, platform, level, paired, seen, secure, connected}])"""
        return self._remote_host().status()

    def remote_set(self, changes):
        """turn remote control on or off (`enabled`), change its `port`, turn TLS off or back on (`secure`), or
        whether the service starts at login (`login`); remote_status() afterwards"""
        h = self._remote_host()
        h.change(changes)
        return h.status()

    def remote_pair_start(self):
        """let one phone pair in the next two minutes"""
        self._remote_host().pair_start()

    def remote_pair_state(self):
        """dict(open, seconds, code, device): while `code` is set, the person compares it with the phone's and
        answers remote_pair_answer"""
        return self._remote_host().pair_state()

    def remote_pair_answer(self, allow, code):
        """Allow or refuse the phone showing `code`; False when that pairing is over"""
        return self._remote_host().pair_answer(bool(allow), str(code))

    def remote_pair_cancel(self):
        """close the pairing window"""
        self._remote_host().pair_cancel()

    def remote_device_set(self, device_id, level):
        """what a paired phone may do: 'play' (nothing stored on the pedal), 'edit' (saving too) or 'full'
        (deleting, files and firmware too; over the secure connection only)"""
        h = self._remote_host()
        h.set_level(str(device_id), str(level))
        return h.status()

    def remote_device_remove(self, device_id):
        """forget a paired phone and cut its connection"""
        h = self._remote_host()
        h.remove(str(device_id))
        return h.status()

    def remote_confirm_state(self):
        """what a mobile device waits for a yes to: dict(id, device, action 'firmware', file, version, size, sha256,
        seconds), or None. The window reads it all the time: with nobody reading, such calls are refused."""
        return self._remote_host().approvals.state()

    def remote_confirm_answer(self, id, allow):
        """Allow or refuse it; False when it is no longer waiting"""
        return self._remote_host().approvals.answer(str(id), allow is True)
