# Author: Matt Lalumiere
"""A model that runs on this computer (spec 007): what the computer can take, the pinned models and runtimes
(local.json, tools/gen_local_models.py), their download with every file checked, the server Studio starts for them,
and talking to it or to one already running. Nothing here is fetched unless the person asked for it."""
import atexit
import ctypes
import hashlib
import json
import os
import platform
import re
import secrets
import shutil
import signal
import socket
import subprocess
import sys
import tarfile
import threading
import time
import urllib.error
import urllib.request
import zipfile

from waveod_studio import paths

# the model servers people run themselves, with the port each listens on unless told otherwise, the systems it runs
# on and where it is got
ALL = ('darwin', 'win32', 'linux')
SERVERS = (
    ('ollama', 'Ollama', 11434, ALL, 'https://ollama.com/download'),
    ('lmstudio', 'LM Studio', 1234, ALL, 'https://lmstudio.ai'),
    ('omlx', 'oMLX', 8000, ('darwin',), 'https://github.com/jundot/omlx'),
    ('mlxserve', 'mlx-serve', 11234, ('darwin',), 'https://github.com/ddalcu/mlx-serve'),
    ('llamacpp', 'llama.cpp / mlx_lm', 8080, ALL, 'https://github.com/ggml-org/llama.cpp'),
    ('jan', 'Jan', 1337, ALL, 'https://jan.ai'),
    ('koboldcpp', 'KoboldCpp', 5001, ALL, 'https://github.com/LostRuins/koboldcpp'),
    ('gpt4all', 'GPT4All', 4891, ALL, 'https://www.nomic.ai/gpt4all'),
    ('custom', '', 0, ALL, ''),                             # any other OpenAI-compatible server, by its port
)
START_TIMEOUT, ANSWER_TIMEOUT = 600, 900
PYTHON = '3.12'                     # the runtime's own Python: the one mlx's dependencies all have builds for


class LocalError(RuntimeError):
    """code (local_* in the person's language: i18n py.local_<code>) and a detail"""
    def __init__(self, code, detail=''):
        super().__init__(code, detail)
        self.code, self.detail = code, detail


class Cancelled(LocalError):
    def __init__(self):
        super().__init__('cancelled')


def manifest():
    with open(os.path.join(os.path.dirname(__file__), 'local.json'), encoding='utf-8') as f:
        return json.load(f)


def root():
    return os.path.join(paths.data_dir(), 'local')


# ---------------------------------------------------------------------- this computer
def _memory():
    """bytes of RAM"""
    if sys.platform == 'win32':
        class Status(ctypes.Structure):
            _fields_ = [('dwLength', ctypes.c_uint32), ('dwMemoryLoad', ctypes.c_uint32)] + [
                (n, ctypes.c_uint64) for n in ('total', 'avail', 'tp', 'ap', 'tv', 'av', 'ex')]
        s = Status(dwLength=ctypes.sizeof(Status))
        ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s))
        return s.total
    return os.sysconf('SC_PHYS_PAGES') * os.sysconf('SC_PAGE_SIZE')


def kind():
    """which runtime this computer takes: 'mlx' (Apple silicon), 'llama' (Windows x64), None"""
    machine = platform.machine().lower()
    if sys.platform == 'darwin' and machine == 'arm64':
        return 'mlx'
    if sys.platform == 'win32' and machine in ('amd64', 'x86_64'):
        return 'llama'
    return None


def computer():
    """dict(kind, chip, memory and free disk in GB)"""
    chip = platform.processor() or platform.machine()
    if sys.platform == 'darwin':
        try:
            chip = subprocess.run(['/usr/sbin/sysctl', '-n', 'machdep.cpu.brand_string'], capture_output=True,
                                  text=True, timeout=10).stdout.strip() or chip
        except (OSError, subprocess.TimeoutExpired):
            pass
    at = root()
    while not os.path.isdir(at):
        at = os.path.dirname(at)
    return dict(kind=kind(), chip=chip, memory=round(_memory() / 2**30), disk=round(shutil.disk_usage(at).free / 1e9))


# ---------------------------------------------------------------------- the models
def _weights(k):
    return 'mlx' if k == 'mlx' else 'gguf'


def _cached(repo, files):
    """the Hugging Face cache's copy of exactly this revision, when it is whole"""
    hub = os.environ.get('HF_HUB_CACHE') or os.path.join(
        os.environ.get('HF_HOME') or os.path.join(os.path.expanduser('~'), '.cache', 'huggingface'), 'hub')
    d = os.path.join(hub, 'models--' + repo['repo'].replace('/', '--'), 'snapshots', repo['revision'])
    return d if _whole(d, files) else None


def _whole(d, files):
    return all(os.path.isfile(os.path.join(d, f['name'])) and os.path.getsize(os.path.join(d, f['name'])) == f['size']
               for f in files)


def own_dir(model_id, k):
    return os.path.join(root(), 'models', '%s-%s' % (model_id, _weights(k)))


def model_dir(model, k):
    """where the model's files are, None when they are not all here"""
    repo = model[_weights(k)]
    d = own_dir(model['id'], k)
    return d if _whole(d, repo['files']) else _cached(repo, repo['files'])


def models(k, memory):
    """the pinned models as the setup offers them: the recommended one is the largest the memory takes"""
    out = []
    for m in manifest()['models']:
        repo = m[_weights(k or 'gguf')]
        out.append(dict(id=m['id'], name=m['name'], size=sum(f['size'] for f in repo['files']), memory=m['ram'],
                        repo=repo['repo'], licence=repo['licence'], fits=memory >= m['ram'],
                        downloaded=bool(k and model_dir(m, k)), recommended=False))
    fitting = [m for m in out if m['fits']]
    if fitting:
        fitting[-1]['recommended'] = True
    return out


def model(model_id):
    for m in manifest()['models']:
        if m['id'] == model_id:
            return m
    raise LocalError('unknown', str(model_id))


# ---------------------------------------------------------------------- downloading
def _open(url, headers=None, timeout=60):
    """the only place a download touches the network"""
    return urllib.request.urlopen(urllib.request.Request(url, headers=dict({'user-agent': 'waveod-studio'},
                                                                           **(headers or {}))), timeout=timeout)


def _hasher(f):
    if 'sha256' in f:
        return hashlib.sha256()
    return hashlib.sha1(b'blob %d\0' % f['size'])              # a small file of a repository: git's own id


def fetch(url, path, f, progress, cancelled):
    """`url` into `path`, checked against f (size, and sha256 or git); a part left by an earlier try is taken up"""
    if os.path.isfile(path) and os.path.getsize(path) == f['size']:
        progress(f['size'])
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    part = path + '.part'
    have = os.path.getsize(part) if os.path.isfile(part) else 0
    if have > f['size']:
        have = 0
    h = _hasher(f)
    if have:
        with open(part, 'rb') as old:
            for block in iter(lambda: old.read(1 << 20), b''):
                h.update(block)
        progress(have)
    if have < f['size']:
        try:
            with _open(url, {'range': 'bytes=%d-' % have} if have else None) as r:
                if have and r.status != 206:                    # the server gave the whole file again
                    progress(-have)
                    have, h = 0, _hasher(f)
                with open(part, 'ab' if have else 'wb') as out:
                    while True:
                        if cancelled():
                            raise Cancelled()
                        block = r.read(1 << 18)
                        if not block:
                            break
                        out.write(block)
                        h.update(block)
                        progress(len(block))
        except (urllib.error.URLError, TimeoutError, OSError) as e:
            raise LocalError('download', str(getattr(e, 'reason', e))[:200]) from None
    if os.path.getsize(part) != f['size']:
        raise LocalError('download', os.path.basename(path))  # cut short: the part stays for the next try
    if h.hexdigest() != f.get('sha256', f.get('git')):
        os.remove(part)
        raise LocalError('checksum', os.path.basename(path))
    os.replace(part, path)


def download_model(m, k, progress, cancelled):
    """the model's folder, fetching what is missing; progress(done bytes, total bytes)"""
    got = model_dir(m, k)
    if got:
        return got
    repo, d = m[_weights(k)], own_dir(m['id'], k)
    total, done = sum(f['size'] for f in repo['files']), [0]
    left = total - sum(f['size'] for f in repo['files']
                       if os.path.isfile(os.path.join(d, f['name'])))
    os.makedirs(d, exist_ok=True)
    if shutil.disk_usage(d).free < left + 2e9:
        raise LocalError('disk', '%.1f GB' % ((left + 2e9) / 1e9))

    def step(n):
        done[0] += n
        progress(done[0], total)
    for f in repo['files']:
        name = os.path.basename(f['name'])
        if name != f['name']:
            raise LocalError('checksum', f['name'])
        fetch('https://huggingface.co/%s/resolve/%s/%s' % (repo['repo'], repo['revision'], name),
              os.path.join(d, name), f, step, cancelled)
    return d


# ---------------------------------------------------------------------- the runtime
def _exe(name):
    return name + '.exe' if sys.platform == 'win32' else name


def _version(s):
    return tuple(int(x) for x in re.findall(r'\d+', s)[:3])


def _system_mlx():
    """an mlx_lm the person installed themselves, new enough to use"""
    found = shutil.which('mlx_lm.server') or os.path.expanduser('~/.local/bin/mlx_lm.server')
    if not os.path.isfile(found):
        return None
    try:
        with open(found, encoding='utf-8') as f:
            python = f.readline()[2:].strip()
        r = subprocess.run([python, '-c', 'import mlx_lm; print(mlx_lm.__version__)'], capture_output=True,
                           text=True, timeout=60)
    except (OSError, UnicodeDecodeError, subprocess.TimeoutExpired):
        return None
    return found if r.returncode == 0 and _version(r.stdout) >= (0, 31) else None


def server_program(k):
    """the installed server program of runtime k, None when it has to be installed"""
    if k == 'mlx':
        own = os.path.join(root(), 'runtime', 'venv', 'bin', 'mlx_lm.server')
        return own if os.path.isfile(own) else _system_mlx()
    if k == 'llama':
        for base, _dirs, files in os.walk(os.path.join(root(), 'runtime', 'llama')):
            if _exe('llama-server') in files:
                return os.path.join(base, _exe('llama-server'))
    return None


def runtime_size(k):
    """roughly what installing the runtime downloads, 0 when it is there"""
    if not k or server_program(k):
        return 0
    data = manifest()
    if k == 'llama':
        return data['llama']['assets']['win32-x64']['size']
    return 250_000_000                                          # Python, mlx, mlx-lm and what they need


def _unpack(archive, into):
    """a release's archive, nothing written outside `into`"""
    into = os.path.abspath(into)
    os.makedirs(into, exist_ok=True)
    if archive.endswith('.zip'):
        with zipfile.ZipFile(archive) as z:
            for n in z.namelist():
                if not os.path.abspath(os.path.join(into, n)).startswith(into + os.sep):
                    raise LocalError('checksum', n)
            z.extractall(into)
    else:
        with tarfile.open(archive) as t:
            t.extractall(into, filter='data')


def _release(asset, name, progress, cancelled):
    path = os.path.join(root(), 'downloads', name)
    done = [0]

    def step(n):
        done[0] += n
        progress(done[0], asset['size'])
    fetch(asset['url'], path, asset, step, cancelled)
    return path


def _run(args, cancelled, log):
    with open(log, 'ab') as out:
        p = subprocess.Popen(args, stdout=out, stderr=subprocess.STDOUT,
                             creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        while p.poll() is None:
            if cancelled():
                p.kill()
                raise Cancelled()
            time.sleep(0.3)
    if p.returncode:
        raise LocalError('install', _tail(log))


def _tail(path, size=400):
    try:
        with open(path, 'rb') as f:
            f.seek(max(0, os.path.getsize(path) - size - 200))
            return f.read().decode('utf-8', 'replace').strip()[-size:]
    except OSError:
        return ''


def install_runtime(k, progress, cancelled):
    """the server program, installed first when it is not there"""
    got = server_program(k)
    if got:
        return got
    data, at = manifest(), os.path.join(root(), 'runtime')
    os.makedirs(at, exist_ok=True)
    log = os.path.join(root(), 'install.log')
    if k == 'llama':
        a = data['llama']['assets']['win32-x64']
        _unpack(_release(a, 'llama.zip', progress, cancelled), os.path.join(at, 'llama'))
    elif k == 'mlx':
        uv = shutil.which('uv') or os.path.join(at, 'uv', 'uv-aarch64-apple-darwin', 'uv')
        if not os.path.isfile(uv):
            a = data['uv']['assets']['darwin-arm64']
            _unpack(_release(a, 'uv.tar.gz', progress, cancelled), os.path.join(at, 'uv'))
        progress(0, 0)                                          # pip says nothing we could count
        venv = os.path.join(at, 'venv')
        shutil.rmtree(venv, ignore_errors=True)
        _run([uv, 'venv', '--python', PYTHON, venv], cancelled, log)
        _run([uv, 'pip', 'install', '--python', os.path.join(venv, 'bin', 'python'), 'mlx-lm==' + data['mlx_lm']],
             cancelled, log)
    else:
        raise LocalError('platform')
    got = server_program(k)
    if not got:
        raise LocalError('install', _tail(log))
    return got


# ---------------------------------------------------------------------- the server Studio starts
def _failure(log):
    """(code, detail) when the server's log says it can no longer answer"""
    text = _tail(log, 4000)
    if 'Insufficient Memory' in text or 'out of memory' in text.lower():
        return 'memory', ''
    if 'Exception in thread' in text:
        return 'server', text[-200:]
    return None


def _free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def _stop_stale():
    """a server left by a Studio that was killed: stopped, when the process is still surely ours"""
    path = os.path.join(root(), 'server.pid')
    try:
        with open(path, encoding='utf-8') as f:
            pid, port = f.read().split()
        os.remove(path)
        if sys.platform != 'win32':
            r = subprocess.run(['ps', '-p', str(int(pid)), '-o', 'command='], capture_output=True, text=True, timeout=10)
            if '--port ' + port in r.stdout and ('mlx_lm' in r.stdout or 'llama-server' in r.stdout):
                os.kill(int(pid), 15)
    except (OSError, ValueError, subprocess.TimeoutExpired):
        pass


class Server:
    def __init__(self):
        self.proc, self.url, self.model_id, self.key = None, '', '', ''
        self.lock = threading.Lock()
        atexit.register(self.stop)

    def stop_on_signals(self):
        """also when Studio is told to end (a logout, a kill), which skips atexit; main thread only"""
        for name in ('SIGTERM', 'SIGHUP'):
            number = getattr(signal, name, None)
            if number is not None and signal.getsignal(number) == signal.SIG_DFL:
                signal.signal(number, self._ended)

    def _ended(self, number, _frame):
        self.stop()
        signal.signal(number, signal.SIG_DFL)
        os.kill(os.getpid(), number)

    def running(self, model_id=None):
        return self.proc is not None and self.proc.poll() is None and model_id in (None, self.model_id)

    def start(self, k, program, model_id, folder, cancelled=lambda: False):
        """the server for that model, up and answering; dict(url, key)"""
        with self.lock:
            if not self.running(model_id):
                self.stop()
                _stop_stale()
                port, key = _free_port(), ''
                env = dict(os.environ, HF_HUB_OFFLINE='1')     # it serves what is here and fetches nothing
                if k == 'mlx':
                    args = [program, '--model', folder, '--host', '127.0.0.1', '--port', str(port),
                            '--allowed-origins', 'http://127.0.0.1']
                else:
                    gguf = next(f for f in os.listdir(folder) if f.endswith('.gguf'))
                    key = secrets.token_hex(16)
                    env['LLAMA_API_KEY'] = key
                    args = [program, '-m', os.path.join(folder, gguf), '--host', '127.0.0.1', '--port', str(port),
                            '-c', '32768', '--jinja']
                os.makedirs(root(), exist_ok=True)
                log = os.path.join(root(), 'server.log')
                with open(log, 'wb') as out:
                    self.proc = subprocess.Popen(args, stdout=out, stderr=subprocess.STDOUT, env=env,
                                                 creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
                self.url, self.model_id, self.key = 'http://127.0.0.1:%d' % port, model_id, key
                with open(os.path.join(root(), 'server.pid'), 'w', encoding='utf-8') as out:
                    out.write('%d %d' % (self.proc.pid, port))
                end = time.time() + START_TIMEOUT
                while True:
                    if cancelled():
                        self.stop()
                        raise Cancelled()
                    if self.proc.poll() is not None or time.time() > end:
                        self.stop()
                        raise LocalError('start', _tail(log))
                    try:
                        _local(self.url + '/health', timeout=2, key=key)
                        break
                    except LocalError:
                        time.sleep(0.5)
            return dict(url=self.url, key=self.key)

    def chat(self, system, user, schema, watch=None):
        """chat() with Studio's server, watched: mlx_lm can run out of memory, say so only in its log and never
        answer"""
        watch = watch or Watch()
        url, key, log = self.url, self.key, os.path.join(root(), 'server.log')
        try:
            return _waiting(lambda: chat(url, 'default_model', system, user, schema, key, watch), watch, log, self.stop)
        except Cancelled:
            raise
        except LocalError:
            failed = _failure(log)
            if failed:
                self.stop()
                raise LocalError(*failed) from None
            raise

    def stop(self):
        p, self.proc = self.proc, None
        if p is not None and p.poll() is None:
            p.terminate()
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()


SERVER = Server()


def remove():
    """everything Studio downloaded and installed for local models, and only that"""
    shutil.rmtree(root(), ignore_errors=True)


# ---------------------------------------------------------------------- talking to a server on this computer
class _Stay(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a):                            # a redirect could lead off this computer
        return None


_DIRECT = urllib.request.build_opener(urllib.request.ProxyHandler({}), _Stay)      # never through a proxy


def is_local(url):
    return bool(re.fullmatch(r'http://(127\.0\.0\.1|localhost):\d{1,5}', str(url)))


def _connect(url, body=None, timeout=ANSWER_TIMEOUT, key=''):
    """an open response from a server on this computer; LocalError"""
    if not is_local('/'.join(url.split('/')[:3])):
        raise LocalError('address', url[:80])
    head = {'content-type': 'application/json'}
    if key:
        head['authorization'] = 'Bearer ' + key
    data = None if body is None else json.dumps(body).encode('utf-8')
    try:
        return _DIRECT.open(urllib.request.Request(url, data=data, headers=head), timeout=timeout)
    except urllib.error.HTTPError as e:
        text = e.read(300).decode('utf-8', 'replace')
        if key:
            text = text.replace(key, '...')
        raise LocalError('auth' if e.code in (401, 403) else 'server', '%d %s' % (e.code, text)) from None
    except (urllib.error.URLError, TimeoutError, OSError) as e:
        raise LocalError('server', str(getattr(e, 'reason', e))[:200]) from None


def _local(url, body=None, timeout=ANSWER_TIMEOUT, key=''):
    try:
        with _connect(url, body, timeout, key) as r:
            return r.read()
    except OSError as e:
        raise LocalError('server', str(e)[:200]) from None


def spec(server_id):
    for s in SERVERS:
        if s[0] == server_id:
            return s
    raise LocalError('unknown', str(server_id)[:40])


def probe(port, key=''):
    """the models of the server on that port: [ids]; LocalError ('auth' when it wants a key)"""
    try:
        d = json.loads(_local('http://127.0.0.1:%d/v1/models' % port, timeout=1.5, key=key))
        return [str(m['id']) for m in d['data']][:60]
    except (ValueError, KeyError, TypeError):
        raise LocalError('server', 'port %d' % port) from None


def servers(ports, keys):
    """every server known for this system, each looked for on its port (ports / keys: {id: ...}, the person's own):
    [dict(id, name, port, url, running, locked, models)]"""
    here = sys.platform if sys.platform in ALL else 'linux'
    out = [dict(id=i, name=n, port=int(ports.get(i) or port), url=url, running=False, locked=False, models=[])
           for i, n, port, on, url in SERVERS if here in on]

    def look(s):
        try:
            s['models'] = probe(s['port'], keys.get(s['id'], ''))
            s['running'] = True
        except LocalError as e:
            s['running'] = s['locked'] = e.code == 'auth'
    threads = [threading.Thread(target=look, args=(s,), daemon=True) for s in out if s['port']]
    for t in threads:
        t.start()
    for t in threads:
        t.join(5)
    return out


class Watch:
    """what a long answer tells whoever is waiting for it, and how they stop it"""
    def __init__(self):
        self.stage, self.chars, self.stopped, self.attempt = 'connecting', 0, False, 1

    def cancelled(self):
        return self.stopped

    def at(self, stage):
        if self.stopped:
            raise Cancelled()
        self.stage = stage


def _piece(d, native):
    """(answer text, thinking text, why it stopped) of one reply or one piece of a stream"""
    if d.get('error'):
        raise LocalError('server', str(d['error'])[:300])
    if native:                                              # Ollama's own API
        m = d.get('message') or {}
        return m.get('content') or '', m.get('thinking') or '', d.get('done_reason')
    c = (d.get('choices') or [{}])[0]
    m = c.get('delta') or c.get('message') or {}
    return m.get('content') or '', m.get('reasoning') or m.get('reasoning_content') or '', c.get('finish_reason')


def _read(r, native, watch):
    """(the answer, why it stopped) from a response, streamed or whole"""
    kind_ = (r.headers.get('content-type') or '').lower()
    out, why = [], None
    if 'event-stream' not in kind_ and 'ndjson' not in kind_:
        text, _, why = _piece(json.loads(r.read()), native)
        return text, why
    for line in r:
        if watch.cancelled():
            raise Cancelled()
        line = line.strip()
        if line.startswith(b'data:'):
            line = line[5:].strip()
        if line == b'[DONE]':
            break
        if not line.startswith(b'{'):                       # blank, or a server's sign of life while it reads
            if line.startswith(b':'):
                watch.stage = 'reading'
            continue
        text, thought, stop = _piece(json.loads(line), native)
        out.append(text)
        why = stop or why
        watch.chars += len(text) + len(thought)
        if text or thought:
            watch.stage = 'writing'
    return ''.join(out), why


def chat(url, model_name, system, user, schema, key='', watch=None, native=False):
    """the model's answer to one request, the JSON it was asked for as text. `native`: Ollama's own API, the only
    one that lets the reading room be set (its default cuts our instructions off)"""
    watch = watch or Watch()
    system += '\n\nAnswer with only a JSON object that follows this JSON schema, with no other text:\n' + json.dumps(schema)
    messages = [dict(role='system', content=system), dict(role='user', content=user)]
    if native:
        path, extra = '/api/chat', ('format', 'think')
        body = dict(model=model_name, messages=messages, stream=True, format=schema, think=False,
                    options=dict(num_ctx=32768, temperature=0.4))
    else:
        path, extra = '/v1/chat/completions', ('response_format', 'chat_template_kwargs')
        body = dict(model=model_name, messages=messages, stream=True, max_tokens=8000, temperature=0.4,
                    chat_template_kwargs=dict(enable_thinking=False),
                    response_format=dict(type='json_schema', json_schema=dict(name='answer', strict=True, schema=schema)))
    watch.at('reading')
    try:
        try:
            r = _connect(url + path, body, key=key)
        except LocalError as e:
            if not e.detail.startswith('400'):
                raise
            for name in extra:                              # a server that does not know them
                del body[name]
            r = _connect(url + path, body, key=key)
        with r:
            text, why = _read(r, native, watch)
    except (ValueError, KeyError, IndexError, TypeError, AttributeError):
        raise LocalError('server', 'unreadable answer') from None
    except OSError as e:
        raise LocalError('server', str(e)[:200]) from None
    if why == 'length' and not text.rstrip().endswith('}'):
        raise LocalError('cut')
    return re.sub(r'<think>.*?</think>', '', text, flags=re.S)


def _waiting(fn, watch, log=None, on_fail=None):
    """fn() on its own thread, so that a cancel answers at once and a server that died silently is noticed"""
    got = {}

    def run():
        try:
            got['text'] = fn()
        except Exception as e:                              # handed to the waiting thread
            got['error'] = e
    t = threading.Thread(target=run, daemon=True)
    t.start()
    while True:
        t.join(0.3)
        failed = _failure(log) if log else None
        if failed:
            on_fail()
            raise LocalError(*failed)
        if watch.cancelled():
            raise Cancelled()
        if not t.is_alive():
            break
    if 'error' in got:
        raise got['error']
    return got['text']


def usable(server_id, port, key=''):
    """the models that server can answer with now: [dict(id, name)]; 'studio' is the one Studio sets up"""
    if server_id == 'studio':
        k = kind()
        if not k or not server_program(k):
            return []
        return [dict(id='studio:' + m['id'], name=m['name']) for m in manifest()['models'] if model_dir(m, k)]
    try:
        return [dict(id='%s:%s' % (server_id, n), name=n) for n in probe(port, key)] if port else []
    except LocalError:
        return []


def answer(model_id, system, user, schema, port=0, key='', watch=None):
    """`model_id` (from usable()) answers one request; Studio's own server is started when needed"""
    watch = watch or Watch()
    source, _, name = str(model_id).partition(':')
    if source == 'studio':
        m, k = model(name), kind()
        program, folder = k and server_program(k), k and model_dir(m, k)
        if not program or not folder:
            raise LocalError('missing', m['name'])
        watch.at('loading')
        SERVER.start(k, program, m['id'], folder, watch.cancelled)
        return SERVER.chat(system, user, schema, watch)
    spec(source)
    if not name or not port:
        raise LocalError('unknown', str(model_id)[:80])
    url = 'http://127.0.0.1:%d' % port
    return _waiting(lambda: chat(url, name, system, user, schema, key, watch, source == 'ollama'), watch)
