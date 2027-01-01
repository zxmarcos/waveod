"""TONE3000's Select flow (waveod_studio/tone3000.py) against a fake TONE3000 on 127.0.0.1: PKCE, the loopback
receiver and every way a callback can come back, the code exchange, the tone and its models, a model's download
with the Bearer token, a refresh after a 401. No network, no pedal: python tests/test_tone3000.py"""
import base64
import hashlib
import http.server
import json
import os
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import tone3000 as T     # noqa: E402

failed = 0
NAM = json.dumps(dict(version='0.5.4', architecture='WaveNet', config={}, weights=[0.0])).encode()


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class Fake:
    """a fake TONE3000: /oauth/token, /tones/{id}, /models, a model file; what it was asked is kept"""

    def __init__(self):
        fake = self
        self.seen = []
        self.challenge = None
        self.tokens = 0
        self.expire_next = False                    # the next model download answers 401 once

        class H(http.server.BaseHTTPRequestHandler):
            def _json(self, code, d):
                b = json.dumps(d).encode()
                self.send_response(code)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(b)))
                self.end_headers()
                self.wfile.write(b)

            def do_POST(self):                      # noqa: N802
                n = int(self.headers.get('Content-Length') or 0)
                form = {k: v[0] for k, v in urllib.parse.parse_qs(self.rfile.read(n).decode()).items()}
                fake.seen.append(('POST', self.path, form))
                if self.path != '/api/v1/oauth/token':
                    return self._json(404, {})
                if form.get('grant_type') == 'authorization_code':
                    digest = base64.urlsafe_b64encode(hashlib.sha256(form['code_verifier'].encode()).digest())
                    if form.get('code') != 'C0DE' or digest.rstrip(b'=').decode() != fake.challenge:
                        return self._json(400, dict(error='invalid_grant'))
                elif form.get('grant_type') == 'refresh_token':
                    if form.get('refresh_token') != 'R%d' % fake.tokens:
                        return self._json(400, dict(error='invalid_grant'))
                else:
                    return self._json(400, dict(error='unsupported_grant_type'))
                fake.tokens += 1
                self._json(200, dict(access_token='A%d' % fake.tokens, refresh_token='R%d' % fake.tokens,
                                     token_type='bearer', expires_in=3600))

            def do_GET(self):                       # noqa: N802
                fake.seen.append(('GET', self.path, self.headers.get('Authorization')))
                if self.headers.get('Authorization') != 'Bearer A%d' % fake.tokens:
                    return self._json(401, dict(error='unauthorized'))
                path, _, q = self.path.partition('?')
                q = dict(urllib.parse.parse_qsl(q))
                if path == '/api/v1/tones/42':
                    return self._json(200, dict(id=42, title='Plexi', gear='amp', format='nam', license='cc-by',
                                                url='https://www.tone3000.com/tones/plexi-42', images=['http://x/no.jpg'],
                                                user=dict(username='alice', display_name=None,
                                                          avatar_url='https://img/alice.png', is_verified=True,
                                                          url='https://www.tone3000.com/alice')))
                if path == '/api/v1/models' and q.get('tone_id') == '42':
                    base = 'http://127.0.0.1:%d' % fake.port
                    return self._json(200, dict(data=[
                        dict(id=7, name='Gain 5', size='standard', architecture_version=2,
                             model_url=base + '/files/Gain%205.nam'),
                        dict(id=8, name='../../evil', size='lite', architecture_version=2,
                             model_url=base + '/files/..%2F..%2Fevil.nam'),
                        dict(id=9, name='Stored', size='standard', architecture_version=2,
                             model_url=base + '/files/redir')], page=1, total=3, total_pages=1))
                if path == '/files/redir':      # model_url answered from storage on another host
                    self.send_response(302)
                    self.send_header('Location', 'http://localhost:%d/blob/Redirected.nam' % fake.storage_port)
                    self.send_header('Content-Length', '0')
                    self.end_headers()
                    return
                if path.startswith('/files/'):
                    if fake.expire_next:
                        fake.expire_next = False
                        return self._json(401, dict(error='expired'))
                    self.send_response(200)
                    self.send_header('Content-Length', str(len(NAM)))
                    self.end_headers()
                    self.wfile.write(NAM)
                    return
                self._json(404, dict(error='not_found'))

            def log_message(self, *_):
                pass

        class Storage(http.server.BaseHTTPRequestHandler):
            def do_GET(self):                       # noqa: N802
                fake.storage_auth.append(self.headers.get('Authorization'))
                self.send_response(200)
                self.send_header('Content-Length', str(len(NAM)))
                self.end_headers()
                self.wfile.write(NAM)

            def log_message(self, *_):
                pass

        self.storage_auth = []
        self.storage = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Storage)
        self.storage_port = self.storage.server_address[1]
        threading.Thread(target=self.storage.serve_forever, daemon=True).start()
        self.server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
        self.port = self.server.server_address[1]
        self.api = 'http://127.0.0.1:%d/api/v1' % self.port
        threading.Thread(target=self.server.serve_forever, daemon=True).start()


def get(url):
    try:
        with urllib.request.urlopen(url, timeout=5) as r:
            return r.status, r.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, ''
    except (urllib.error.URLError, ConnectionError):
        return 0, ''                                # the receiver is gone (closed after its callback)


def wait(flow, states, s=5.0):
    end = time.time() + s
    while time.time() < end:
        st = flow.state()
        if st['state'] in states:
            return st
        time.sleep(0.05)
    return flow.state()


def new_flow(fake, folder, kind='nam'):
    f = T.Flow(kind, folder, client_id='t3k_pub_test', api=fake.api)
    q = dict(urllib.parse.parse_qsl(urllib.parse.urlparse(f.url).query))
    fake.challenge = q['code_challenge']
    return f, q


def main():
    v, c = T.pkce()
    check(43 <= len(v) <= 128 and base64.urlsafe_b64encode(hashlib.sha256(v.encode()).digest()).rstrip(b'=').decode() == c,
          'PKCE: verifier of RFC 7636 length, challenge = S256(verifier)')
    check(T.safe_name('/files/../../evil.nam', 'x.nam') == 'evil.nam' and T.safe_name('', 'x.nam') == 'x.nam'
          and T.safe_name('a<b>:c|.nam', 'x') == 'a_b__c_.nam', 'file names from URLs keep no path')
    check(T.is_site_url('https://www.tone3000.com/tones/x') and not T.is_site_url('https://evil.com/www.tone3000.com')
          and not T.is_site_url('http://www.tone3000.com/') and not T.is_site_url('javascript:alert(1)'),
          'only TONE3000 https pages may be opened')

    fake = Fake()
    tmp = tempfile.mkdtemp(prefix='t3k_test_')

    # the authorize URL
    f, q = new_flow(fake, tmp)
    check(f.url.startswith(fake.api + '/oauth/authorize?') and q['prompt'] == 'select_tone' and q['format'] == 'nam'
          and q['architecture'] == '2' and q['code_challenge_method'] == 'S256' and q['response_type'] == 'code'
          and q['client_id'] == 't3k_pub_test', 'authorize: Select, NAM A2, PKCE S256')
    check(q['redirect_uri'].startswith('http://127.0.0.1:') and q['redirect_uri'].endswith('/callback'),
          'redirect: loopback receiver')
    redirect, state = q['redirect_uri'], q['state']
    check(get(redirect.replace('/callback', '/favicon.ico'))[0] == 404 and f.state()['state'] == 'waiting',
          'a stray request is a 404 and changes nothing')

    # the happy path
    code, page = get(redirect + '?' + urllib.parse.urlencode(dict(code='C0DE', state=state, tone_id='42')))
    check(code == 200 and 'waveod Studio' in page, 'callback answered with the close-me page')
    st = wait(f, ('tone', 'error'))
    check(st['state'] == 'tone', 'code exchanged, tone and models read (%s)' % st.get('error', ''))
    if st['state'] == 'tone':
        t = st['tone']
        check(t['id'] == 42 and t['title'] == 'Plexi' and t['creator'] == 'alice' and t['verified']
              and t['image'] == '' and t['avatar'] == 'https://img/alice.png', 'tone view (creator, no http image)')
        check([m['id'] for m in st['models']] == [7, 8, 9], 'models in the tone\'s order')
        tok = [s for s in fake.seen if s[0] == 'POST'][-1][2]
        check(tok['grant_type'] == 'authorization_code' and tok['redirect_uri'] == redirect
              and tok['client_id'] == 't3k_pub_test', 'token request: same redirect_uri, client_id, no secret')
        models_req = [s for s in fake.seen if s[0] == 'GET' and s[1].startswith('/api/v1/models')][-1]
        check('architecture=2' in models_req[1], '/models asked for A2')
        p = f.download(7)
        check(os.path.dirname(p) == os.path.join(tmp, '42') and os.path.basename(p) == 'Gain 5.nam'
              and open(p, 'rb').read() == NAM, 'download: Bearer, into the tone\'s folder, its own name')
        p = f.download(8)
        check(os.path.dirname(p) == os.path.join(tmp, '42') and os.path.basename(p) == 'evil.nam',
              'download: a hostile name stays inside the folder')
        p = f.download(9)
        check(os.path.basename(p) == 'Redirected.nam' and open(p, 'rb').read() == NAM and fake.storage_auth == [None],
              'a redirect to another host is followed without the token (as fetch() does)')
        fake.expire_next = True
        p = f.download(7)
        check(os.path.exists(p) and fake.tokens == 2, 'a 401 refreshes the token once and retries')
        try:
            f.download(99)
            check(False, 'an unknown model is refused')
        except T.Error:
            check(True, 'an unknown model is refused')
    code2, _ = get(redirect + '?' + urllib.parse.urlencode(dict(code='C0DE', state=state, tone_id='42')))
    check(code2 in (0, 404), 'a second callback is not taken (the receiver closed)')
    f.close()

    # a wrong state, a cancel, an error, a closed window
    for query, want in ((dict(code='C0DE', state='nope', tone_id='42'), ('error', 'state_mismatch')),
                        (dict(canceled='true'), ('canceled', '')),
                        (dict(canceled='true', code='C0DE'), ('canceled', '')),
                        (dict(error='access_denied'), ('error', 'access_denied')),
                        (dict(code='C0DE', state=None, tone_id='abc'), ('error', 'no_tone_id'))):
        f, q = new_flow(fake, tmp, 'ir')
        if query.get('state') is None and 'code' in query:
            query['state'] = q['state']
        get(q['redirect_uri'] + '?' + urllib.parse.urlencode(query))
        st = wait(f, ('canceled', 'error', 'tone'))
        check((st['state'], st.get('error', '')) == want, 'callback %s -> %s' % (query, want[0]))
        f.close()
    f, q = new_flow(fake, tmp, 'ir')
    check(q['format'] == 'ir' and 'architecture' not in q, 'IR catalog: format=ir, no architecture')
    ended = []
    f.on_end = lambda: ended.append(1)
    f.cancel()
    time.sleep(0.1)
    check(f.state()['state'] == 'canceled' and ended == [1], 'closing the window cancels, on_end once')
    get(q['redirect_uri'] + '?' + urllib.parse.urlencode(dict(code='C0DE', state=q['state'], tone_id='42')))
    time.sleep(0.2)
    check(f.state()['state'] == 'canceled' and ended == [1], 'a callback after the cancel changes nothing')
    f.close()

    print('\n%s' % ('all ok' if not failed else '%d FAILED' % failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
