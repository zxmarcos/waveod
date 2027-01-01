# Author: Matt Lalumiere
"""The AI services, one adapter each, over urllib: models(secret) and complete(secret, model, system, user) -> the
answer's text (JSON asked for with sounds.SCHEMA). No key or token ever appears in an error (FR-001).

Sources, read on 2026-12-27: platform.claude.com (Messages API, structured outputs); developers.openai.com (Responses
API; siwc/token-sharing-open-source for a ChatGPT plan); openrouter.ai/docs; ai.google.dev (generateContent)."""
import json
import urllib.error
import urllib.request

from waveod_studio.assistant import local as LM
from waveod_studio.assistant import sounds
from waveod_studio.i18n import tr

TIMEOUT = 300
CLAUDE_FALLBACKS = ('claude-opus-5-6', 'claude-sonnet-5-6', 'claude-opus-5-5', 'claude-sonnet-5-5', 'claude-fable-5-2')


class ProviderError(RuntimeError):
    pass


class _Stay(urllib.request.HTTPRedirectHandler):
    """no redirects: urllib would carry the key along to whatever address one named"""
    def redirect_request(self, *a):
        return None


_OPENER = urllib.request.build_opener(_Stay)


def _open(url, headers, body=None, timeout=TIMEOUT):
    """the response of a request (the only place that touches the network)"""
    data = None if body is None else json.dumps(body).encode('utf-8')
    head = dict({'content-type': 'application/json', 'user-agent': 'waveod-studio'}, **headers)
    return _OPENER.open(urllib.request.Request(url, data=data, headers=head), timeout=timeout)


def request(url, headers, body=None, timeout=TIMEOUT, secret=''):
    """the response's bytes; ProviderError with a message for the person"""
    try:
        with _open(url, headers, body, timeout) as r:
            return r.read()
    except urllib.error.HTTPError as e:
        raise failure(e.code, e.read(4000), secret) from None
    except (urllib.error.URLError, TimeoutError, OSError) as e:
        raise ProviderError(tr('py.ai_network', error=str(getattr(e, 'reason', e))[:200])) from None


def failure(status, body, secret=''):
    try:
        d = json.loads(body.decode('utf-8', 'replace'))
        err = d.get('error', d)
        detail = str(err.get('message') or err) if isinstance(err, dict) else str(err)
    except (ValueError, AttributeError):
        detail = ''
    if secret:
        detail = detail.replace(secret, '...')
    key = {401: 'py.ai_auth', 403: 'py.ai_auth', 402: 'py.ai_billing', 429: 'py.ai_limit'}.get(status, 'py.ai_server')
    return ProviderError(tr(key, error='%d %s' % (status, detail[:200])))


def _json(b):
    try:
        return json.loads(b)
    except ValueError:
        raise ProviderError(tr('py.ai_bad_answer')) from None


# ---------------------------------------------------------------- Claude (API key)
class Claude:
    BASE = 'https://api.anthropic.com/v1'
    DEFAULT = 'claude-opus-5-6'

    def _head(self, secret):
        return {'x-api-key': secret, 'anthropic-version': '2026-10-21'}

    def models(self, secret):
        d = _json(request(self.BASE + '/models?limit=100', self._head(secret), secret=secret))
        return [dict(id=m['id'], name=m.get('display_name') or m['id']) for m in d['data']]

    def complete(self, secret, model, system, user, schema=sounds.SCHEMA):
        head = self._head(secret)
        body = dict(model=model, max_tokens=16000,
                    system=[dict(type='text', text=system, cache_control=dict(type='ephemeral'))],
                    messages=[dict(role='user', content=user)],
                    output_config=dict(format=dict(type='json_schema', schema=schema)))
        if model in CLAUDE_FALLBACKS:               # a declined request is re-run by another Claude model
            head['anthropic-beta'] = 'server-side-fallback-2026-07-01'
            body['fallbacks'] = 'default'
        d = _json(request(self.BASE + '/messages', head, body, secret=secret))
        if d.get('stop_reason') == 'refusal':
            raise ProviderError(tr('py.ai_refused'))
        if d.get('stop_reason') != 'end_turn':
            raise ProviderError(tr('py.ai_cut', reason=str(d.get('stop_reason'))))
        return ''.join(c.get('text', '') for c in d.get('content', []) if c.get('type') == 'text')


# ---------------------------------------------------------------- OpenAI (API key, or a ChatGPT plan's token)
def _text_format(schema):
    return dict(format=dict(type='json_schema', name='answer', strict=True, schema=schema))


class OpenAI:
    BASE = 'https://api.openai.com/v1'
    DEFAULT = ''

    def _head(self, secret):
        return {'authorization': 'Bearer ' + secret}

    def models(self, secret):
        d = _json(request(self.BASE + '/models', self._head(secret), secret=secret))
        ids = sorted((m['id'] for m in d['data'] if m['id'].startswith(('gpt-', 'o'))), reverse=True)
        return [dict(id=i, name=i) for i in ids]

    def complete(self, secret, model, system, user, schema=sounds.SCHEMA):
        body = dict(model=model, instructions=system, input=[dict(role='user', content=user)], store=False,
                    text=_text_format(schema))
        d = _json(request(self.BASE + '/responses', self._head(secret), body, secret=secret))
        if d.get('status') == 'incomplete':
            raise ProviderError(tr('py.ai_cut', reason=str((d.get('incomplete_details') or {}).get('reason'))))
        parts = [c for o in d.get('output', []) if o.get('type') == 'message' for c in o.get('content', [])]
        if any(c.get('type') == 'refusal' for c in parts):
            raise ProviderError(tr('py.ai_refused'))
        return ''.join(c.get('text', '') for c in parts if c.get('type') == 'output_text')


class ChatGPT(OpenAI):
    """OpenAI's plan usage for open-source apps (a preview): store false, stream true, no temperature, instructions
    not system messages. `secret` is an access token (assistant/oauth.py)."""

    def models(self, secret):
        d = _json(request(self.BASE + '/models', self._head(secret), secret=secret))
        return [dict(id=m['slug'], name=m.get('display_name') or m['slug']) for m in d.get('models', [])
                if m.get('visibility') == 'list']

    def complete(self, secret, model, system, user, schema=sounds.SCHEMA):
        body = dict(model=model, instructions=system, input=[dict(role='user', content=user)], store=False,
                    stream=True, text=_text_format(schema))
        raw = request(self.BASE + '/responses', self._head(secret), body, secret=secret)
        out, done = [], False
        for line in raw.decode('utf-8', 'replace').splitlines():
            if not line.startswith('data:'):
                continue
            try:
                e = json.loads(line[5:])
            except ValueError:
                continue
            kind = e.get('type')
            if kind == 'response.output_text.delta':
                out.append(e.get('delta', ''))
            elif kind == 'response.completed':
                done = True
            elif kind in ('response.failed', 'response.incomplete', 'error'):
                err = (e.get('response') or {}).get('error') or e
                code = str(err.get('code') or kind)
                raise ProviderError(tr('py.ai_limit' if 'usage' in code else 'py.ai_server', error=code))
        if not done:
            raise ProviderError(tr('py.ai_cut', reason='stream'))
        return ''.join(out)


# ---------------------------------------------------------------- OpenRouter (a key, typed or from its sign-in)
class OpenRouter:
    BASE = 'https://openrouter.ai/api/v1'
    DEFAULT = ''

    def _head(self, secret):
        return {'authorization': 'Bearer ' + secret}

    def models(self, secret):
        d = _json(request(self.BASE + '/models', self._head(secret), secret=secret))
        return [dict(id=m['id'], name=m.get('name') or m['id']) for m in d['data']
                if 'structured_outputs' in (m.get('supported_parameters') or [])]

    def complete(self, secret, model, system, user, schema=sounds.SCHEMA):
        body = dict(model=model, messages=[dict(role='system', content=system), dict(role='user', content=user)],
                    response_format=dict(type='json_schema',
                                         json_schema=dict(name='answer', strict=True, schema=schema)))
        d = _json(request(self.BASE + '/chat/completions', self._head(secret), body, secret=secret))
        try:
            return d['choices'][0]['message']['content'] or ''
        except (KeyError, IndexError, TypeError):
            raise ProviderError(tr('py.ai_server', error=str((d.get('error') or {}).get('message'))[:200])) from None


# ---------------------------------------------------------------- Google Gemini (API key)
class Gemini:
    BASE = 'https://generativelanguage.googleapis.com/v1beta'
    DEFAULT = ''

    def _head(self, secret):
        return {'x-goog-api-key': secret}

    def models(self, secret):
        d = _json(request(self.BASE + '/models?pageSize=1000', self._head(secret), secret=secret))
        return [dict(id=m['name'].split('/', 1)[-1], name=m.get('displayName') or m['name'])
                for m in d.get('models', []) if 'generateContent' in (m.get('supportedGenerationMethods') or [])
                and m['name'].startswith('models/gemini')]

    def complete(self, secret, model, system, user, schema=sounds.SCHEMA):
        body = dict(systemInstruction=dict(parts=[dict(text=system)]),
                    contents=[dict(role='user', parts=[dict(text=user)])],
                    generationConfig=dict(responseMimeType='application/json', responseJsonSchema=schema))
        url = '%s/models/%s:generateContent' % (self.BASE, urllib.request.quote(model, safe='-._'))
        d = _json(request(url, self._head(secret), body, secret=secret))
        try:
            c = d['candidates'][0]
            if c.get('finishReason', 'STOP') != 'STOP':
                raise ProviderError(tr('py.ai_cut', reason=c['finishReason']))
            return ''.join(p.get('text', '') for p in c['content']['parts'] if not p.get('thought'))
        except (KeyError, IndexError, TypeError):
            raise ProviderError(tr('py.ai_refused')) from None


# ---------------------------------------------------------------- a model on this computer (spec 007)
class Local:
    """`secret` is where the person's choice listens: dict(server, port, key)"""
    DEFAULT = ''

    def models(self, secret):
        return LM.usable(secret['server'], secret['port'], secret['key'])

    def complete(self, secret, model, system, user, schema=sounds.SCHEMA, watch=None):
        try:
            return LM.answer(model, system, user, schema, secret['port'], secret['key'], watch)
        except LM.Cancelled:
            raise
        except LM.LocalError as e:
            raise ProviderError(tr('py.local_' + e.code, error=e.detail)) from None


PROVIDERS = dict(claude=Claude(), openai=OpenAI(), chatgpt=ChatGPT(), openrouter=OpenRouter(), gemini=Gemini(),
                 local=Local())
