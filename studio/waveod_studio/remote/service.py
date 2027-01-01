# Author: Matt Lalumiere
"""The pedal served to the phones with no window:

    python -m waveod_studio service run             serve while remote control is on; stands aside for the Studio
    python -m waveod_studio service status          what is set, and who is paired
    python -m waveod_studio service login on|off    start `service run` at login

For developing the phone apps without a pedal:

    python -m waveod_studio service run --emu FW.bin --pair

serves the emulated firmware whether or not remote control is on; --pair lets one phone pair, confirmed here."""
import argparse
import logging
import os
import signal
import sys
import threading

from waveod_studio import paths
from waveod_studio.i18n import tr
from waveod_studio.remote import autostart, owner
from waveod_studio.remote.host import Host, addresses

TICK_S = 0.5
log = logging.getLogger('waveod.service')


class Service:
    """serves while remote control is on and no Studio runs; step() is one look at the two"""

    def __init__(self, api, host, standing_aside=True):
        self.api, self.host = api, host
        self.aside = standing_aside
        self.studio = owner.studio_lock()

    def step(self):
        wanted = self.host.force or self.host.store.load()['enabled']
        busy = self.studio.taken()
        if wanted and not busy:
            if self.aside:
                self.aside = False
                self.api._take()
                log.info('serving')
            if not self.host.start():
                log.warning('%s', self.host.error)
        else:
            self.host.stop('handover' if busy else 'off')
            if not self.aside:
                self.aside = True
                self.api._leave()               # after the server is down: nothing is calling any more
                log.info('standing aside: %s', 'the Studio is open' if busy else 'remote control is off')

    def run(self, stop):
        while not stop.wait(TICK_S):
            self.step()
        self.host.stop('quit')
        self.api._close()


def _pair(host, stop):
    """one phone, the code confirmed in this terminal"""
    while not host.running:
        if stop.wait(TICK_S):
            return
    host.window.open()
    print(tr('py.remote_cli_pairing', addresses=', '.join(addresses()) or '?', port=host.server.port), flush=True)
    while not stop.wait(0.3):
        s = host.pair_state()
        if s['code']:
            answer = input(tr('py.remote_cli_allow', device=s['device']['name'], code=s['code']) + ' ')
            print(tr('py.remote_cli_paired' if host.pair_answer(answer.strip().lower() in ('y', 'yes'), s['code'])
                     else 'py.remote_pair_refused'), flush=True)
            return
        if not s['open']:
            print(tr('py.remote_pair_closed'), flush=True)
            return


def run(a):
    from waveod_studio import webapp
    os.makedirs(paths.data_dir(), exist_ok=True)
    handlers = [logging.FileHandler(os.path.join(paths.data_dir(), 'service.log'), 'w', encoding='utf-8')]
    if sys.stderr is not None:                      # none under pythonw or a windowed executable
        handlers.append(logging.StreamHandler())
    logging.basicConfig(level=logging.INFO, format='%(asctime)s %(message)s', handlers=handlers)
    one = owner.Lock('service.lock')
    if not one.acquire():
        log.warning('another service is already running')
        return 1
    api = webapp.Api(a.emu, a.port, standby=True)
    host = Host(api, force=bool(a.emu))
    api._serving = host
    stop = threading.Event()
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, lambda *_: stop.set())
    service = Service(api, host, standing_aside=not a.emu)
    if a.pair:
        threading.Thread(target=_pair, args=(host, stop), daemon=True).start()
    service.step()
    service.run(stop)
    return 0


def main(argv):
    ap = argparse.ArgumentParser(prog='waveod_studio service')
    sub = ap.add_subparsers(dest='cmd', required=True)
    r = sub.add_parser('run')
    r.add_argument('--port', help=tr('py.cli_port'))
    r.add_argument('--emu', metavar='FW.bin', help=tr('py.arg_emu'))
    r.add_argument('--pair', action='store_true', help=tr('py.remote_cli_pair_help'))
    sub.add_parser('status')
    login = sub.add_parser('login')
    login.add_argument('on', choices=('on', 'off'))
    a = ap.parse_args(argv)
    if a.cmd == 'run':
        return run(a)
    host = Host(None)
    if a.cmd == 'login':
        host.change(dict(login=a.on == 'on'))
    s = host.store.load()
    print('enabled %s\nport %d\nsecure %s\nlogin %s' % ('yes' if s['enabled'] else 'no', s['port'],
                                                        'yes' if s['secure'] else 'no',
                                                        'yes' if autostart.enabled() else 'no'))
    for d in host.store.devices():
        print('device %s (%s, %s)' % (d['name'], d['platform'], d['level']))
    return 0
