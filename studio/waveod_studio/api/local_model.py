# Author: Matt Lalumiere
"""The local model's operations (spec 007): what this computer can run, the guided setup (install the runtime,
download the model, start it, try it), its progress, and removing it. Only the setup the person confirmed fetches
anything; the Assistant then uses the model like any other provider."""
import json
import threading
import time

from waveod_studio import catalog as C
from waveod_studio import keychain
from waveod_studio.api.base import Host
from waveod_studio.assistant import local as LM
from waveod_studio.assistant import sounds as S
from waveod_studio.i18n import tr

TEST_SCHEMA = dict(type='object', properties=dict(ready=dict(type='boolean')), required=['ready'],
                   additionalProperties=False)
STEPS = ('runtime', 'download', 'start', 'test')


def _port(v):
    try:
        v = int(v)
    except (TypeError, ValueError):
        return 0
    return v if 0 < v < 65536 else 0


class LocalModelOps(Host):
    _lm_job = None              # dict(model, step, done, total, state, error, seconds)
    _lm_thread = None
    _lm_cancel = False
    _lm_lock = threading.Lock()

    def _local_ports(self):
        d = self.prefs().get('local_ports')
        return {k: _port(v) for k, v in d.items() if _port(v)} if isinstance(d, dict) else {}

    def _local_choice(self):
        """dict(server, port, key) of the server the person chose ('studio' = the one Studio sets up)"""
        server = self.prefs().get('local_server') or ('studio' if LM.kind() else 'ollama')
        if server == 'studio':
            return dict(server=server, port=0, key='')
        try:
            port = self._local_ports().get(server) or LM.spec(server)[2]
        except LM.LocalError:
            return dict(server='ollama', port=LM.spec('ollama')[2], key='')
        return dict(server=server, port=port, key=keychain.get('local_' + server) or '')

    def assistant_local(self):
        """this computer, what it can run and the model servers on it: dict(server (the one chosen; 'studio' = set up
        by Studio), kind ('mlx', 'llama' or None), chip, memory and disk (GB), runtime_size (bytes to install, 0 =
        there), models=[dict(id, name, size, memory, repo, licence, fits, recommended, downloaded)], servers=[dict(id,
        name, port, url (where to get it), running, locked (wants a key), has_key, models)], setup)"""
        c = LM.computer()
        ready = bool(c['kind'] and LM.server_program(c['kind']))
        ports = self._local_ports()
        keys = {s[0]: keychain.get('local_' + s[0]) or '' for s in LM.SERVERS}
        servers = [dict(s, has_key=bool(keys[s['id']])) for s in LM.servers(ports, keys)]
        return dict(c, server=self._local_choice()['server'],
                    runtime_size=0 if ready else LM.runtime_size(c['kind']),
                    models=LM.models(c['kind'], c['memory']) if c['kind'] else [], servers=servers,
                    setup=self.assistant_local_progress())

    def assistant_local_server(self, server, port=0, key=None):
        """use `server` ('studio' or one of assistant_local()'s) from now on, on `port` (0 = its usual one); `key`
        keeps its API key in the keychain ('' forgets it, None leaves it); assistant_local()"""
        server = str(server)
        if server != 'studio':
            LM.spec(server)
            ports = self._local_ports()
            ports.pop(server, None)
            if _port(port) and _port(port) != LM.spec(server)[2]:
                ports[server] = _port(port)
            self.set_prefs(dict(local_ports=ports))
            if key is not None:
                key = str(key).strip()
                if key and key.isascii() and not any(c.isspace() for c in key):
                    keychain.put('local_' + server, key)
                else:
                    keychain.delete('local_' + server)
        self.set_prefs(dict(local_server=server))
        return self.assistant_local()

    def assistant_local_setup(self, model_id):
        """install what is missing for `model_id`, download it, start it and try it, in the background;
        assistant_local_progress() follows it"""
        m, k = LM.model(str(model_id)), LM.kind()
        if not k:
            raise LM.LocalError('platform')
        with self._lm_lock:
            if self._lm_thread is None or not self._lm_thread.is_alive():
                self._lm_cancel = False
                self._lm_job = dict(model=m['id'], step=STEPS[0], done=0, total=0, state='running', error='',
                                    seconds=0)
                self._lm_thread = threading.Thread(target=self._lm_setup, args=(m, k), daemon=True)
                self._lm_thread.start()
        return self.assistant_local_progress()

    def _lm_setup(self, m, k):
        job = self._lm_job

        def step(name):
            job.update(step=name, done=0, total=0)

        def progress(done, total=None):
            job['done'] = done
            if total is not None:
                job['total'] = total

        def cancelled():
            return self._lm_cancel
        try:
            step('runtime')
            program = LM.install_runtime(k, progress, cancelled)
            step('download')
            folder = LM.download_model(m, k, progress, cancelled)
            step('start')
            LM.SERVER.start(k, program, m['id'], folder, cancelled)
            step('test')
            began = time.time()
            # as long as a real request's instructions, so a computer that cannot take one fails here
            text = LM.SERVER.chat(S.PROMPT % dict(language='English') + '\nCATALOG:\n' + S.catalog_text(C.load()),
                                  'This is only a test: are you ready?', TEST_SCHEMA)
            if '{' not in text:
                raise LM.LocalError('test', text[:120])
            job.update(state='done', seconds=round(time.time() - began, 1))
        except LM.Cancelled:
            job.update(state='cancelled')
        except LM.LocalError as e:
            job.update(state='failed', error=tr('py.local_' + e.code, error=e.detail))
        except Exception as e:                              # a surprise still has to end the job
            job.update(state='failed', error=str(e)[:300])

    def assistant_local_progress(self):
        """the setup under way or last ended: dict(model, step ('runtime', 'download', 'start', 'test'), done, total
        (bytes, 0 = unknown), state ('running', 'done', 'failed', 'cancelled'), error, seconds (the test's)), or None"""
        return dict(self._lm_job) if self._lm_job else None

    def assistant_local_cancel(self):
        """stop the setup; what was downloaded stays and is taken up next time"""
        self._lm_cancel = True

    def assistant_local_remove(self):
        """stop the local model and delete what Studio downloaded and installed for it; assistant_local()"""
        self._lm_cancel = True
        t = self._lm_thread
        if t is not None:
            t.join(15)
        LM.SERVER.stop()
        LM.remove()
        self._lm_job = None
        return self.assistant_local()
