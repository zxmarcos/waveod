"""The AI Assistant (assistant/, api/assistant.py): what an answer may say, each provider against recorded answers,
keys that never leave the keychain, the browser sign-in and the own-app door. No pedal, no network.
python tests/test_assistant.py"""
import hashlib
import io
import json
import os
import random
import sys
import tempfile
import threading
import urllib.error
import urllib.parse
import urllib.request

# never the person's own settings, keys or running Studio, however the test is run
_home = tempfile.mkdtemp()
os.environ.update(HOME=_home, USERPROFILE=_home, APPDATA=_home, LOCALAPPDATA=_home)
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import catalog as C, keychain, paths, webapp                              # noqa: E402
from waveod_studio.assistant import apps, bridge, mcp, oauth, providers as PR, sounds as S        # noqa: E402

from waveod_studio.assistant import local as LM                     # noqa: E402
LM.SERVERS = tuple((i, n, 1, on, u) for i, n, _, on, u in LM.SERVERS)    # never a model server running on this computer

failed = 0
KEY = 'sk-test-SECRET-0123456789'


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def raises(fn, *args):
    try:
        fn(*args)
    except Exception as e:                                  # noqa: BLE001
        return e
    return None


def answer(cat, **over):
    menu = next(m for m in cat['menus'] if m['tag'] == 'AMP')
    item = menu['items'][0]
    p = item['params'][0]
    block = dict(menu='AMP', model=item['name'], on=True, params=[dict(name=p['name'], value=p['min'])])
    block.update(over)
    return dict(note='', options=[dict(name='SOUND %d' % i, why='w', tempo=None, blocks=[block]) for i in range(4)])


def validation(cat):
    ok = S.validate(answer(cat), cat)
    b = ok['options'][0]['blocks'][0]
    check(len(ok['options']) == 4 and b['menu'] == 4 and b['id'] and b['params'][0]['text'], 'a good answer is resolved')
    for over, what in ((dict(model='No Such Amp'), 'an unknown model'), (dict(menu='SND'), 'a routing block'),
                       (dict(params=[dict(name='Nope', value=1)]), 'an unknown parameter'),
                       (dict(params=[dict(name=b['params'][0]['name'], value=10**9)]), 'a value out of range')):
        check(isinstance(raises(S.validate, answer(cat, **over), cat), S.Invalid), 'refused: %s' % what)
    two = answer(cat)
    del two['options'][0]
    check(isinstance(raises(S.validate, two, cat), S.Invalid), 'refused: two options instead of three')
    check(S.validate(dict(note='I do not know that song.', options=[]), cat)['options'] == [], 'only a note is fine')
    check(S.parse('Here:\n```json\n{"note": "x", "options": []}\n```')['note'] == 'x', 'JSON inside a fenced block')
    text = S.catalog_text(cat)
    check(len(text) < 60000 and b['model'] in text, 'the catalogue fits a prompt (%d characters)' % len(text))


class Fake:
    """providers._open answered from a list; what was sent is kept"""

    def __init__(self, *answers):
        self.answers, self.sent = list(answers), []

    def __call__(self, url, headers, body=None, timeout=0):
        self.sent.append((url, headers, body))
        a = self.answers.pop(0)
        if isinstance(a, int):
            raise urllib.error.HTTPError(url, a, 'no', {}, io.BytesIO(json.dumps(
                dict(error=dict(message='bad key %s' % KEY))).encode()))
        return io.BytesIO(a if isinstance(a, bytes) else json.dumps(a).encode())


def adapters():
    text = '{"note": "n", "options": []}'
    sse = b''.join(b'data: %s\n\n' % json.dumps(e).encode() for e in (
        dict(type='response.output_text.delta', delta=text[:5]), dict(type='response.output_text.delta', delta=text[5:]),
        dict(type='response.completed')))
    said = dict(type='message', content=[dict(type='output_text', text=text)])
    recorded = dict(
        claude=dict(stop_reason='end_turn', content=[dict(type='thinking', thinking=''), dict(type='text', text=text)]),
        openai=dict(status='completed', output=[said]), chatgpt=sse,
        openrouter=dict(choices=[dict(message=dict(content=text))]),
        gemini=dict(candidates=[dict(finishReason='STOP', content=dict(parts=[dict(text=text)]))]))
    for name, reply in recorded.items():
        PR._open = fake = Fake(reply)
        got = PR.PROVIDERS[name].complete(KEY, 'claude-opus-5-6', 'system', 'ask')
        url, headers, body = fake.sent[0]
        check(got == text and KEY not in url and KEY not in json.dumps(body), '%s: the text; the key only in a header' % name)
    PR._open = fake = Fake(recorded['claude'])
    PR.PROVIDERS['claude'].complete(KEY, 'claude-opus-5-6', 's', 'a')
    check(fake.sent[0][2]['fallbacks'] == 'default', 'claude: a declined request may go to another Claude model')
    for name, reply, what in (('claude', dict(stop_reason='refusal', content=[]), 'refusal'),
                              ('claude', dict(stop_reason='max_tokens', content=[]), 'cut'),
                              ('openai', dict(status='incomplete', output=[]), 'cut'),
                              ('chatgpt', b'data: {"type": "response.failed", "response": {"error": {"code": '
                                          b'"subscription_sharing_usage_limit_exceeded"}}}\n', 'usage limit'),
                              ('gemini', dict(candidates=[]), 'nothing')):
        PR._open = Fake(reply)
        check(isinstance(raises(PR.PROVIDERS[name].complete, KEY, 'm', 's', 'a'), PR.ProviderError),
              '%s: %s is an error' % (name, what))
    PR._open = Fake(401)
    e = raises(PR.PROVIDERS['openai'].models, KEY)
    check(e is not None and KEY not in str(e), 'a refused key is not repeated in the message')


def operations(cat):
    store = keychain.Memory()
    keychain.use(store)
    api = webapp.Api.__new__(webapp.Api)                    # no pedal, no watcher thread
    api.sound_catalog = lambda: cat
    PR._open = Fake(401)
    check(raises(api.assistant_set_key, 'claude', KEY) is not None and not store.items, 'a refused key is not kept')
    PR._open = Fake(dict(data=[dict(id='claude-opus-5-6', display_name='Claude Opus 5.6')]))
    status = api.assistant_set_key('claude', KEY)
    check(store.items == dict(claude=KEY) and KEY not in json.dumps(status), 'kept in the keychain, shown masked')
    good = json.dumps(answer(cat))
    reply = lambda t: dict(stop_reason='end_turn', content=[dict(type='text', text=t)])     # noqa: E731
    PR._open = fake = Fake(reply('nonsense'), reply(good))
    r = api.assistant_patches('claude', 'claude-opus-5-6', 'warm blues')
    check(len(r['options']) == 4 and len(fake.sent) == 2 and 'rejected' in fake.sent[1][2]['messages'][0]['content'],
          'a bad answer is asked for once more')
    PR._open = Fake(reply('nonsense'), reply('nonsense'))
    check(raises(api.assistant_patches, 'claude', 'm', 'x') is not None, 'twice bad: an error, nothing shown')
    found = []
    for root, _dirs, files in os.walk(paths.data_dir()):
        found += [f for f in files if KEY.encode() in open(os.path.join(root, f), 'rb').read()]
    check(not found, 'the key is in no file of the Studio (%s)' % found)
    api.assistant_disconnect('claude')
    check(not store.items, 'disconnect forgets it')


def door(cat):
    api = webapp.Api.__new__(webapp.Api)
    api.sound_catalog = lambda: cat
    keychain.use(keychain.Memory())
    api.assistant_app(True)
    check(os.path.exists(bridge.state_file()), 'the door is open')
    st = api.assistant_service()
    check(st['on'] and st['clients'] == [] and st['last'] is None and api.prefs()['ai_app'], 'on, nobody yet; kept on')
    if os.name == 'posix':
        check(os.stat(bridge.state_file()).st_mode & 0o777 == 0o600, 'its token is for this user only')

    def rpc(method, **params):
        return mcp.answer(dict(jsonrpc='2.0', id=1, method=method, params=params))['result']

    check([t['name'] for t in rpc('tools/list')['tools']] == ['get_catalog', 'get_preset', 'propose_patches'],
          'three tools, none that writes')
    check('Models by menu' in rpc('tools/call', name='get_catalog')['content'][0]['text'], 'the catalogue')
    r = rpc('tools/call', name='propose_patches', arguments=answer(cat))
    check(not r['isError'] and len(api.assistant_offered(0)['options']) == 4 and api.assistant_offered(1) is None,
          'offered sounds reach the screen once')
    r = rpc('tools/call', name='propose_patches', arguments=answer(cat, model='No Such Amp'))
    check(r['isError'] and api.assistant_offered(1) is None, 'a bad offer is told to the app, not shown')
    with open(bridge.state_file(), encoding='utf-8') as f:
        st = json.load(f)
    with open(bridge.state_file(), 'w', encoding='utf-8') as f:
        json.dump(dict(st, token='wrong'), f)
    check(isinstance(raises(bridge.call, 'catalog'), ConnectionError), 'a wrong token gets nothing')
    with open(bridge.state_file(), 'w', encoding='utf-8') as f:
        json.dump(st, f)
    rpc('initialize', clientInfo=dict(name='claude-code'))
    mcp.ask('hello')
    now = api.assistant_service()
    check('claude-code' in now['clients'] and now['last']['action'] == 'propose',
          'the app is shown connected, with what it did last (a heartbeat is not an action)')
    api.assistant_app(False)
    check(not os.path.exists(bridge.state_file()) and rpc('tools/call', name='get_preset')['isError'],
          'closed: nothing answers')
    check(not api.assistant_service()['on'] and not api.prefs()['ai_app'], 'stopped, and stays stopped')
    api._ai_resume()
    check(api._ai_bridge is None, 'not started again')
    api.set_prefs(dict(ai_app=True))
    api._ai_resume()
    check(api.assistant_service()['on'], 'left on: on again when Studio opens')
    api.assistant_app(False)


def other_apps():
    calls = []

    def run(args):
        calls.append(args[1:])
        d = apps._read(apps._code_file())
        servers = d.setdefault('mcpServers', {})
        if args[2] == 'add-json':
            servers[args[-2]] = json.loads(args[-1])
        else:
            servers.pop(args[-1])
        with open(apps._code_file(), 'w', encoding='utf-8') as f:
            json.dump(d, f)
        return 0, ''

    apps._run, apps._code_cli = run, lambda: 'claude'
    path = apps._desktop_file()
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(dict(theme='dark', mcpServers=dict(other=dict(command='x'))), f)

    def state():
        return {a['id']: (a['found'], a['added'], a['current']) for a in apps.status()}

    check(state() == dict(code=(True, False, False), desktop=(True, False, False)), 'neither set up')
    apps.set_added('desktop', True)
    with open(path, encoding='utf-8') as f:
        d = json.load(f)
    check(d['theme'] == 'dark' and d['mcpServers']['other'] == dict(command='x')
          and d['mcpServers'][apps.NAME] == apps.server() and os.path.exists(path + '.waveod-bak'),
          'the desktop app: only the Studio entry added, the file before kept')
    apps.set_added('code', True)
    apps.set_added('code', True)
    check(state() == dict(code=(True, True, True), desktop=(True, True, True))
          and [c[1] for c in calls] == ['add-json', 'remove', 'add-json'], 'both set up, twice is fine')
    apps.set_added('code', False)
    apps.set_added('desktop', False)
    with open(path, encoding='utf-8') as f:
        d = json.load(f)
    check(list(d['mcpServers']) == ['other'] and not state()['code'][1], 'removed, the others left')
    with open(path, 'w', encoding='utf-8') as f:
        f.write('{ not json')
    check(isinstance(raises(apps.set_added, 'desktop', True), apps.AppError), 'a file it cannot read is refused')
    with open(path, encoding='utf-8') as f:
        check(f.read() == '{ not json', 'and left as it was')


def prime(bits, rnd):
    while True:
        n = rnd.getrandbits(bits) | 1 << (bits - 1) | 1
        if all(pow(a, n - 1, n) == 1 for a in (2, 3, 5, 7, 11, 13, 17, 19, 23)) and (n - 1) % 65537:
            return n


def signing_in():
    rnd = random.Random(1)                                  # a throwaway RSA key to sign a test ID token
    p, q = prime(512, rnd), prime(512, rnd)
    n, e, d = p * q, 65537, pow(65537, -1, (p - 1) * (q - 1))
    size = (n.bit_length() + 7) // 8
    jwk = dict(kty='RSA', kid='k1', n=oauth.b64(n.to_bytes(size, 'big')), e=oauth.b64(e.to_bytes(3, 'big')))

    def token(**claims):
        c = dict(iss='iss', aud='app', exp=4e9, nonce='nn')
        c.update(claims)
        head = '.'.join(oauth.b64(json.dumps(x).encode()) for x in (dict(alg='RS256', kid='k1'), c))
        digest = bytes.fromhex('3031300d060960864801650304020105000420') + hashlib.sha256(head.encode()).digest()
        em = b'\x00\x01' + b'\xff' * (size - len(digest) - 3) + b'\x00' + digest
        return head + '.' + oauth.b64(pow(int.from_bytes(em, 'big'), d, n).to_bytes(size, 'big'))

    check(oauth.check_id_token(token(), [jwk], 'iss', 'app', 'nn')['aud'] == 'app', 'a signed ID token passes')
    for t, what in ((token(nonce='x'), 'nonce'), (token(aud='other'), 'audience'), (token(exp=1), 'expiry'),
                    (token()[:-8] + 'AAAAAAAA', 'signature')):
        check(raises(oauth.check_id_token, t, [jwk], 'iss', 'app', 'nn') is not None, 'ID token: wrong %s' % what)

    def browser(url):
        q = dict(urllib.parse.parse_qsl(urllib.parse.urlsplit(url).query))

        def go():
            bad = raises(urllib.request.urlopen, q['back'] + '?code=evil&state=other')
            check(getattr(bad, 'code', 0) == 404, 'a redirect with another state is ignored')
            urllib.request.urlopen(q['back'] + '?code=good&state=' + q['state']).read()
        threading.Thread(target=go).start()

    oauth.webbrowser.open = browser
    got = oauth._browse('/cb', lambda port: 'x://a?' + urllib.parse.urlencode(
        dict(back='http://127.0.0.1:%d/cb' % port, state='s1')), 's1')
    check(got['code'] == 'good', 'the sign-in redirect is received on this computer')


if __name__ == '__main__':
    cat = C.load()
    validation(cat)
    adapters()
    operations(cat)
    door(cat)
    other_apps()
    signing_in()
    sys.exit(1 if failed else 0)
