"""The local model (spec 007), with no network and no model: the pinned list, downloads that resume and are checked,
a stand-in server on this computer, the setup job and the provider."""
import hashlib
import io
import json
import os
import sys
import tarfile
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from waveod_studio.assistant import local as LM                 # noqa: E402
from waveod_studio.assistant import providers as PR             # noqa: E402

failed = 0
TMP = tempfile.mkdtemp()
LM.root = lambda: os.path.join(TMP, 'local')
os.environ['HF_HUB_CACHE'] = os.path.join(TMP, 'hub')


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def raises(fn, code):
    try:
        fn()
    except LM.LocalError as e:
        return e.code == code
    return False


# ---------------------------------------------------------------- the pinned list
data = LM.manifest()
files = [f for m in data['models'] for k in ('mlx', 'gguf') for f in m[k]['files']]
check(all(('sha256' in f or 'git' in f) and f['size'] > 0 for f in files), 'every model file has a size and a checksum')
check(all(len(m[k]['revision']) == 40 and m[k]['licence'] == 'apache-2.0' for m in data['models']
          for k in ('mlx', 'gguf')), 'revisions pinned, open licences')
check(all(a['sha256'] and a['url'].startswith('https://github.com/')
          for r in ('uv', 'llama') for a in data[r]['assets'].values()), 'runtimes pinned to their releases')
for memory, want in ((8, 'qwen3.5-4b'), (24, 'qwen3.5-9b'), (64, 'qwen3.8-27b'), (4, None)):
    got = [m['id'] for m in LM.models('mlx', memory) if m['recommended']]
    check(got == ([want] if want else []), '%d GB of memory: %s recommended' % (memory, want))

# ---------------------------------------------------------------- downloading
BLOB = bytes(range(256)) * 4000
F = dict(size=len(BLOB), sha256=hashlib.sha256(BLOB).hexdigest())
asked = []


class Reply(io.BytesIO):
    def __init__(self, data, status):
        super().__init__(data)
        self.status = status


def fake_open(url, headers=None, timeout=60):
    start = int(headers['range'][6:-1]) if headers else 0
    asked.append(start)
    return Reply(BLOB[start:], 206 if start else 200)


real_open, LM._open = LM._open, fake_open
path, seen = os.path.join(TMP, 'a.bin'), []
with open(path + '.part', 'wb') as out:
    out.write(BLOB[:1000])
LM.fetch('u', path, F, seen.append, lambda: False)
check(open(path, 'rb').read() == BLOB and asked == [1000] and sum(seen) == len(BLOB), 'a part is taken up')
check(raises(lambda: LM.fetch('u', os.path.join(TMP, 'b.bin'), dict(F, sha256='0' * 64), seen.append,
                              lambda: False), 'checksum') and not os.path.exists(os.path.join(TMP, 'b.bin'))
      and not os.path.exists(os.path.join(TMP, 'b.bin.part')), 'a wrong file is refused and deleted')
check(raises(lambda: LM.fetch('u', os.path.join(TMP, 'c.bin'), F, seen.append, lambda: True), 'cancelled'),
      'cancel stops it')
small = dict(size=3, git=hashlib.sha1(b'blob 3\0abc').hexdigest())
LM._open = lambda url, headers=None, timeout=60: Reply(b'abc', 200)
LM.fetch('u', os.path.join(TMP, 'd.txt'), small, seen.append, lambda: False)
check(os.path.getsize(os.path.join(TMP, 'd.txt')) == 3, 'a small file is checked by its git id')
LM._open = real_open

bad = os.path.join(TMP, 'bad.tar.gz')
with tarfile.open(bad, 'w:gz') as t:
    info = tarfile.TarInfo('../out.txt')
    info.size = 1
    t.addfile(info, io.BytesIO(b'x'))
try:
    LM._unpack(bad, os.path.join(TMP, 'unpack'))
    ok = False
except Exception:
    ok = not os.path.exists(os.path.join(TMP, 'out.txt'))
check(ok, 'an archive cannot write outside its folder')

# ---------------------------------------------------------------- a server on this computer
bodies = []


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def reply(self, code, d):
        b = json.dumps(d).encode()
        self.send_response(code)
        self.send_header('content-length', str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        self.reply(200, dict(data=[dict(id='org/tiny')]))

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['content-length'])))
        bodies.append(body)
        if 'response_format' in body:
            return self.reply(400, dict(error='unknown field'))
        self.reply(200, dict(choices=[dict(finish_reason='stop',
                                           message=dict(content='<think>hm</think>{"ready": true}'))]))


srv = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=srv.serve_forever, daemon=True).start()
port = srv.server_address[1]
choice = dict(server='custom', port=port, key='')
got = {s['id']: s for s in LM.servers({s[0]: port if s[0] == 'custom' else 1 for s in LM.SERVERS}, {})}
check(got['custom']['running'] and got['custom']['models'] == ['org/tiny'] and not got['ollama']['running'],
      'each server is looked for on its port')
model_id = 'custom:org/tiny'
check([m['id'] for m in PR.PROVIDERS['local'].models(choice)] == [model_id], 'its models are offered')
text = PR.PROVIDERS['local'].complete(choice, model_id, 'sys', 'ask', schema=dict(type='object'))
check(text == '{"ready": true}' and len(bodies) == 2 and 'JSON schema' in bodies[1]['messages'][0]['content'],
      'asked again without what it does not know; the thinking is dropped')
check(not LM.is_local('http://example.com:80') and not LM.is_local('http://127.0.0.1.evil.com:80')
      and raises(lambda: LM._local('http://10.0.0.1:8080/v1/models'), 'address'), 'only this computer is talked to')
# a redirect could lead off this computer, or carry a key elsewhere
check(LM._Stay().redirect_request() is None and PR._Stay().redirect_request() is None, 'redirects are not followed')
try:
    PR.PROVIDERS['local'].complete(choice, 'nobody:x', 's', 'u')
    ok = False
except PR.ProviderError:
    ok = True
check(ok, 'an unknown model is the person\'s error message')
streamed = []


class Streaming(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['content-length'])))
        streamed.append((self.path, body))
        native = self.path == '/api/chat'
        self.send_response(200)
        self.send_header('content-type', 'application/x-ndjson' if native else 'text/event-stream')
        self.end_headers()
        for piece in ('{"ready"', ': true}'):
            d = dict(message=dict(content=piece)) if native else dict(choices=[dict(delta=dict(content=piece))])
            self.wfile.write((('' if native else 'data: ') + json.dumps(d) + '\n\n').encode())
        self.wfile.write(b'' if native else b': keepalive\n\ndata: [DONE]\n\n')


s2 = ThreadingHTTPServer(('127.0.0.1', 0), Streaming)
threading.Thread(target=s2.serve_forever, daemon=True).start()
url = 'http://127.0.0.1:%d' % s2.server_address[1]
for native in (False, True):
    w = LM.Watch()
    check(LM.chat(url, 'm', 's', 'u', {}, watch=w, native=native) == '{"ready": true}' and w.chars == 15,
          'a streamed answer is counted as it is written (%s)' % ('Ollama' if native else 'OpenAI'))
check(streamed[1][0] == '/api/chat' and streamed[1][1]['options']['num_ctx'] >= 32768, 'Ollama is given room to read')
w = LM.Watch()
w.stopped = True
try:
    LM.chat(url, 'm', 's', 'u', {}, watch=w)
    ok = False
except LM.Cancelled:
    ok = True
check(ok, 'a cancelled request is not sent')
s2.shutdown()
srv.shutdown()
os.makedirs(LM.root(), exist_ok=True)
hang = threading.Event()
real_chat, LM.chat = LM.chat, lambda *a, **k: hang.wait(30)
with open(os.path.join(LM.root(), 'server.log'), 'w') as out:
    out.write('RuntimeError: [METAL] Command buffer execution failed: Insufficient Memory\n')
check(raises(lambda: LM.SERVER.chat('s', 'u', {}), 'memory'), 'running out of memory is told, not waited for')
hang.set()
LM.chat = real_chat
LM.PORTS = ()

# ---------------------------------------------------------------- the setup job and the API
from waveod_studio.webapp import Api                            # noqa: E402

api = Api.__new__(Api)
LM.kind = lambda: 'mlx'
LM.install_runtime = lambda k, progress, cancelled: '/nowhere/server'
LM.download_model = lambda m, k, progress, cancelled: (progress(5, 10), '/nowhere')[1]
LM.SERVER.start = lambda *a: dict(url='x', key='')
LM.SERVER.chat = lambda *a: '{"ready": true}'
api.assistant_local_setup('qwen3.5-4b')
api._lm_thread.join(10)
job = api.assistant_local_progress()
check(job['state'] == 'done' and job['step'] == 'test', 'the setup runs its four steps: %s' % job)


def broken(*a):
    raise LM.LocalError('disk', '9 GB')


LM.download_model = broken
api.assistant_local_setup('qwen3.5-4b')
api._lm_thread.join(10)
job = api.assistant_local_progress()
check(job['state'] == 'failed' and '9 GB' in job['error'], 'a failure is told: %s' % job['error'])

os.makedirs(os.path.join(LM.root(), 'models'))
keep = os.path.join(TMP, 'keep')
os.makedirs(keep)
LM.remove()
check(not os.path.exists(LM.root()) and os.path.isdir(keep), 'remove deletes only Studio\'s own folder')

print('%d failed' % failed)
sys.exit(1 if failed else 0)
