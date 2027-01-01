# Author: Matt Lalumiere
"""Browser sign-ins with PKCE and a listener on this computer: a ChatGPT plan (OpenAI's flow for open-source local
apps) and OpenRouter (which hands back a key). Tokens go to the keychain (keychain.py)."""
import base64
import hashlib
import http.server
import json
import secrets
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
import webbrowser

from waveod_studio import keychain
from waveod_studio.assistant import providers
from waveod_studio.i18n import tr

ISSUER_CONFIG = 'https://auth.openai.com/.well-known/openid-configuration'
AUTHORIZE = 'https://auth.openai.com/api/accounts/authorize'
TOKEN = 'https://auth.openai.com/api/accounts/oauth/token'
RESOURCE = 'https://api.openai.com/v1'
SCOPE = 'openid profile email offline_access resource.invoke chatgpt.tokens.use.direct'
NEEDED = 'chatgpt.tokens.use.direct'
WAIT = 300
PAGE = b'<!doctype html><meta charset="utf-8"><title>waveod Studio</title><p>waveod Studio: you can close this tab.'


class SignInError(RuntimeError):
    pass


def b64(data):
    return base64.urlsafe_b64encode(data).rstrip(b'=').decode('ascii')


def unb64(text):
    return base64.urlsafe_b64decode(text + '=' * (-len(text) % 4))


def _browse(path, url_of, state, cancelled=lambda: False):
    """open the browser at url_of(port) and wait on 127.0.0.1 for the redirect to `path`; its query as a dict"""
    got = {}

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            u = urllib.parse.urlsplit(self.path)
            q = dict(urllib.parse.parse_qsl(u.query))
            if u.path != path or q.get('state') != state:       # not our redirect: ignored
                self.send_error(404)
                return
            got.update(q)
            self.send_response(200)
            self.send_header('content-type', 'text/html; charset=utf-8')
            self.end_headers()
            self.wfile.write(PAGE)

        def log_message(self, *a):                              # the query holds the code: never logged
            pass

    with http.server.HTTPServer(('127.0.0.1', 0), Handler) as server:
        server.timeout = 1
        webbrowser.open(url_of(server.server_port))
        end = time.monotonic() + WAIT
        while not got:
            if cancelled() or time.monotonic() > end:
                raise SignInError(tr('py.ai_signin_cancelled'))
            server.handle_request()
    if got.get('error') or not got.get('code'):
        raise SignInError(tr('py.ai_signin_failed', error=str(got.get('error') or 'no code')[:100]))
    return got


def _form(url, fields):
    try:
        req = urllib.request.Request(url, urllib.parse.urlencode(fields).encode(),
                                     {'content-type': 'application/x-www-form-urlencoded',
                                      'user-agent': 'waveod-studio'})
        with urllib.request.urlopen(req, timeout=60) as r:
            body = r.read()
    except urllib.error.HTTPError as e:
        raise SignInError(tr('py.ai_signin_failed', error=str(e.code))) from None
    except (urllib.error.URLError, OSError) as e:
        raise SignInError(tr('py.ai_network', error=str(getattr(e, 'reason', e))[:200])) from None
    return json.loads(body) if body else {}


def _get(url):
    return json.loads(providers.request(url, {}, timeout=30))


def check_id_token(token, keys, issuer, audience, nonce):
    """the claims of an ID token whose RS256 signature, issuer, audience, expiry and nonce are right"""
    try:
        head64, body64, sig64 = token.split('.')
        head, claims, sig = json.loads(unb64(head64)), json.loads(unb64(body64)), unb64(sig64)
        key = next(k for k in keys if k.get('kid') == head.get('kid') and k.get('kty') == 'RSA')
        n, e = int.from_bytes(unb64(key['n']), 'big'), int.from_bytes(unb64(key['e']), 'big')
        size = (n.bit_length() + 7) // 8
        digest = bytes.fromhex('3031300d060960864801650304020105000420') + \
            hashlib.sha256((head64 + '.' + body64).encode()).digest()
        want = b'\x00\x01' + b'\xff' * (size - len(digest) - 3) + b'\x00' + digest
        aud = claims.get('aud')
        ok = (head.get('alg') == 'RS256' and len(sig) == size
              and pow(int.from_bytes(sig, 'big'), e, n).to_bytes(size, 'big') == want
              and claims.get('iss') == issuer and (audience == aud or audience in (aud or []))
              and claims.get('exp', 0) > time.time() and claims.get('nonce') == nonce)
    except (ValueError, KeyError, TypeError, StopIteration, OverflowError):
        ok = False
    if not ok:
        raise SignInError(tr('py.ai_signin_failed', error='ID token'))
    return claims


def chatgpt_sign_in(host_id, cancelled=lambda: False):
    """the person signs in to ChatGPT in the browser and lets Studio use their plan; the tokens are kept"""
    verifier, state, nonce = b64(secrets.token_bytes(48)), b64(secrets.token_bytes(24)), b64(secrets.token_bytes(24))
    known = keychain.get('chatgpt_client')
    redirect = []

    def url(port):
        redirect.append('http://127.0.0.1:%d/auth/callback' % port)
        q = dict(client_id=known or 'dynamic_agent_client', response_type='code', redirect_uri=redirect[0],
                 scope=SCOPE, state=state, nonce=nonce, resource=RESOURCE, code_challenge_method='S256',
                 code_challenge=b64(hashlib.sha256(verifier.encode()).digest()))
        if not known:
            q.update(agent_name_hint='waveod Studio', ext_agent_host_id=host_id)
        return AUTHORIZE + '?' + urllib.parse.urlencode(q)

    got = _browse('/auth/callback', url, state, cancelled)
    client = got.get('client_id') or known
    if not client or (known and client != known):
        raise SignInError(tr('py.ai_signin_failed', error='client_id'))
    t = _form(TOKEN, dict(grant_type='authorization_code', client_id=client, code=got['code'], code_verifier=verifier,
                          redirect_uri=redirect[0], resource=RESOURCE))
    conf = _get(ISSUER_CONFIG)
    claims = check_id_token(t.get('id_token', ''), _get(conf['jwks_uri'])['keys'], conf['issuer'], client, nonce)
    if NEEDED not in str(t.get('scope', '')).split():
        raise SignInError(tr('py.ai_no_plan'))
    keychain.put('chatgpt_client', client)
    _keep(t, claims.get('email', ''))


def _keep(t, who):
    keychain.put('chatgpt', json.dumps(dict(access=t['access_token'], refresh=t.get('refresh_token', ''),
                                            expires=time.time() + float(t.get('expires_in', 3600)), who=who)))


def chatgpt_token():
    """a current access token, refreshed when it is about to run out; None when not signed in"""
    saved = keychain.get('chatgpt')
    if not saved:
        return None
    d = json.loads(saved)
    if d['expires'] - time.time() < 120:
        t = _form(TOKEN, dict(grant_type='refresh_token', client_id=keychain.get('chatgpt_client') or '',
                              refresh_token=d['refresh'], resource=RESOURCE))
        _keep(t, d.get('who', ''))
        return t['access_token']
    return d['access']


def chatgpt_sign_out():
    """the refresh token revoked at OpenAI (best effort) and the tokens forgotten; True when OpenAI confirmed"""
    saved, confirmed = keychain.get('chatgpt'), False
    if saved:
        try:
            _form(_get(ISSUER_CONFIG)['revocation_endpoint'], dict(
                token=json.loads(saved)['refresh'], token_type_hint='refresh_token',
                client_id=keychain.get('chatgpt_client') or ''))
            confirmed = True
        except (RuntimeError, KeyError, ValueError):
            pass
        keychain.delete('chatgpt')
    return confirmed


def new_host_id():
    return 'urn:uuid:%s' % uuid.uuid4()


def openrouter_sign_in(cancelled=lambda: False):
    """OpenRouter's sign-in: the key it makes for Studio goes to the keychain"""
    verifier, state = b64(secrets.token_bytes(48)), b64(secrets.token_bytes(24))

    def url(port):
        return 'https://openrouter.ai/auth?' + urllib.parse.urlencode(dict(
            callback_url='http://localhost:%d/callback' % port, state=state, code_challenge_method='S256',
            code_challenge=b64(hashlib.sha256(verifier.encode()).digest()), key_label='waveod Studio'))

    got = _browse('/callback', url, state, cancelled)
    d = json.loads(providers.request('https://openrouter.ai/api/v1/auth/keys', {}, dict(
        code=got['code'], code_verifier=verifier, code_challenge_method='S256'), timeout=60))
    if not d.get('key'):
        raise SignInError(tr('py.ai_signin_failed', error='no key'))
    keychain.put('openrouter', d['key'])
