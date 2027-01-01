# Author: Matt Lalumiere
"""The AI Assistant's operations (spec 006): accounts, four patches from a request, trying one on the pedal and saving
it. Listening changes only the edited preset; saving keeps a copy of what it replaces (vault)."""
import threading
import time

from waveod_studio import i18n
from waveod_studio import keychain
from waveod_studio import protocol as P
from waveod_studio import vault
from waveod_studio import wvpreset as WP
from waveod_studio.api.base import Host
from waveod_studio.assistant import apps as APPS
from waveod_studio.assistant import bridge as BR
from waveod_studio.assistant import local as LM
from waveod_studio.assistant import looks as L
from waveod_studio.assistant import oauth
from waveod_studio.assistant import providers as PR
from waveod_studio.assistant import sounds as S
from waveod_studio.i18n import tr

PRESET_EMPTY = 2
LANGUAGES = dict(en='English', es='Spanish', de='German', it='Italian', **{'pt-BR': 'Brazilian Portuguese'})
KEYED = ('claude', 'openai', 'openrouter', 'gemini')        # an API key can be typed
SIGN_IN = ('chatgpt', 'openrouter')


def _mask(key):
    return '...' + key[-4:] if key else ''


class AssistantOps(Host):
    _ai_cancel = False
    _ai_job = None
    _ai_bridge = None
    _ai_offer = None            # the last sounds the person's assistant app offered: dict(serial, note, options)
    _ai_serial = 0
    _ai_lock = threading.Lock()

    # ------------------------------------------------------------------ accounts
    def assistant_status(self):
        """[dict(id, key (masked, '' = none), sign_in: bool, signed_in)] per provider, whether the assistant app door
        is open (`app`) with the command that reaches it (`command`), and `consent` (the person has seen what is sent). Never a key."""
        out = []
        for id_ in PR.PROVIDERS:
            if id_ == 'local':                              # no account: ready when the chosen server has a model
                saved = bool(PR.PROVIDERS[id_].models(self._local_choice()))
            else:
                saved = keychain.get(id_)
            out.append(dict(id=id_, key=_mask(saved) if id_ in KEYED else '', sign_in=id_ in SIGN_IN,
                            signed_in=bool(saved)))
        return dict(providers=out, app=self._ai_bridge is not None, command=APPS.command_line(),
                    consent=bool(self.prefs().get('assistant_consent')))

    def assistant_set_key(self, provider, key):
        """keep a provider's API key in the keychain, once the provider accepts it; assistant_status()"""
        key = str(key).strip()
        if provider not in KEYED or not key or not key.isascii() or any(c.isspace() for c in key):
            raise PR.ProviderError(tr('py.ai_key_bad'))
        PR.PROVIDERS[provider].models(key)                  # refused: nothing is kept
        keychain.put(provider, key)
        return self.assistant_status()

    def assistant_sign_in(self, provider):
        """the browser sign-in of 'chatgpt' or 'openrouter' (waits for it); assistant_status()"""
        self._ai_cancel = False
        if provider == 'chatgpt':
            host = self.prefs().get('assistant_host_id')
            if not host:
                host = oauth.new_host_id()
                self.set_prefs(dict(assistant_host_id=host))
            oauth.chatgpt_sign_in(host, lambda: self._ai_cancel)
        elif provider == 'openrouter':
            oauth.openrouter_sign_in(lambda: self._ai_cancel)
        else:
            raise PR.ProviderError(tr('py.ai_no_signin'))
        return self.assistant_status()

    def assistant_cancel_sign_in(self):
        """stop waiting for the browser"""
        self._ai_cancel = True

    def assistant_disconnect(self, provider):
        """forget a provider's key or tokens; assistant_status()"""
        if provider == 'chatgpt':
            oauth.chatgpt_sign_out()
        elif provider in PR.PROVIDERS and provider != 'local':
            keychain.delete(provider)
        return self.assistant_status()

    def _ai_secret(self, provider):
        if provider not in PR.PROVIDERS:
            raise PR.ProviderError(tr('py.ai_no_account'))
        if provider == 'local':
            return self._local_choice()                     # no account: where the chosen server listens
        secret = oauth.chatgpt_token() if provider == 'chatgpt' else keychain.get(provider)
        if not secret:
            raise PR.ProviderError(tr('py.ai_no_account'))
        return secret

    def assistant_models(self, provider):
        """dict(models=[dict(id, name)], default) as the provider lists them for this account"""
        p = PR.PROVIDERS[provider] if provider in PR.PROVIDERS else None
        models = p.models(self._ai_secret(provider)) if p else []
        default = p.DEFAULT if p and any(m['id'] == p.DEFAULT for m in models) else (models[0]['id'] if models else '')
        return dict(models=models, default=default)

    # ------------------------------------------------------------------ sounds
    def assistant_patches(self, provider, model, request):
        """four patches for `request`: dict(note, options=[dict(name, why, tempo, blocks=[dict(menu, tag, id, model,
        on, params=[dict(name, value, text)])])]), all checked against this pedal's catalogue (none when the model only
        has a note). An answer that breaks the rules is asked for once more. Writes nothing. Sends the request and the
        catalogue to the provider. assistant_start() does the same in the background, with progress and cancel."""
        return self._generate('patches', provider, model, request, LM.Watch())

    def assistant_themes(self, provider, model, request):
        """three colour themes for `request`: dict(note, options=[dict(why, theme)]), each theme complete and checked
        for contrast (none when the model only has a note). An answer that breaks the rules is asked for once more.
        Writes nothing. Sends the request to the provider."""
        return self._generate('themes', provider, model, request, LM.Watch())

    def _generate(self, kind, provider, model, request, watch):
        request = str(request).strip()[:2000]
        if not request:
            raise PR.ProviderError(tr('py.ai_empty'))
        secret = self._ai_secret(provider)
        language = LANGUAGES.get(i18n.language(), 'English')
        if kind == 'themes':
            system, schema, cat = L.PROMPT % dict(language=language), L.SCHEMA, None
        else:
            cat, schema = self.sound_catalog(), S.SCHEMA
            system = S.PROMPT % dict(language=language) + '\nPEDAL: waveod %s\nCATALOG:\n%s' % (
                cat.get('version') or cat['firmware'], S.catalog_text(cat))
        ask = request
        for attempt in (1, 2):
            watch.attempt = attempt
            watch.at('connecting')
            extra = dict(watch=watch) if provider == 'local' else {}
            if provider != 'local':
                watch.stage = 'waiting'
            text = PR.PROVIDERS[provider].complete(secret, str(model), system, ask, schema=schema, **extra)
            watch.at('checking')
            try:
                if kind == 'themes':
                    return L.validate(S.parse(text))
                got = S.validate(S.parse(text), cat)
                if attempt == 1 and S.incomplete(got):      # asked once for whole rigs; then the model's word stands
                    raise S.Invalid(S.incomplete(got) + ' (keep it so only if the player asked for that)')
                return got
            except (L.Invalid, S.Invalid) as e:
                if attempt == 2:
                    raise PR.ProviderError(tr('py.ai_invalid', error=str(e)[:300])) from None
                ask = '%s\n\nYour previous answer was rejected: %s. Answer again, following the rules exactly.' % (
                    request, e)

    # ------------------------------------------------------------------ the same, watched
    def assistant_start(self, kind, provider, model, request):
        """begin assistant_patches ('patches') or assistant_themes ('themes') in the background; assistant_progress()"""
        kind = 'themes' if kind == 'themes' else 'patches'
        watch = LM.Watch()
        job = dict(id=(self._ai_job or {}).get('id', 0) + 1, kind=kind, state='running', error='', result=None,
                   where='local' if provider == 'local' else 'online', provider=str(provider), model=str(model),
                   watch=watch, began=time.time(), ended=0)
        if self._ai_job and self._ai_job['state'] == 'running':
            self._ai_job['watch'].stopped = True            # one at a time: the newer request wins
        self._ai_job = job

        def run():
            try:
                result = self._generate(kind, provider, model, request, watch)
                end = dict(state='done', result=result)
            except LM.Cancelled:
                end = dict(state='cancelled')
            except Exception as e:                          # whatever it is, the person sees it where they wait
                end = dict(state='failed', error=str(e)[:600])
            if job['state'] == 'running':                   # a cancel has already ended it
                job.update(end, ended=time.time())
        threading.Thread(target=run, daemon=True).start()
        return self.assistant_progress()

    def assistant_progress(self):
        """the request under way or last ended: dict(id, kind, state ('running', 'done', 'failed', 'cancelled'), stage
        ('connecting', 'loading', 'reading', 'writing', 'waiting', 'checking'), attempt (2 = asked again), chars (written so far, local
        models only), seconds, error, result, where ('local', 'online'), provider, model), or None"""
        job = self._ai_job
        if not job:
            return None
        watch = job['watch']
        return dict({k: v for k, v in job.items() if k not in ('watch', 'began', 'ended')}, stage=watch.stage,
                    attempt=watch.attempt, chars=watch.chars, seconds=int((job['ended'] or time.time()) - job['began']))

    def assistant_cancel(self):
        """stop waiting for the request under way (a local model stops; an online service may still finish it and
        count it); assistant_progress()"""
        job = self._ai_job
        if job and job['state'] == 'running':
            job['watch'].stopped = True
            job.update(state='cancelled', ended=time.time())
        return self.assistant_progress()

    def assistant_apply(self, option, index, mode, discard=False):
        """put a sound (one of assistant_patches' options) on the edited preset to be heard: preset `index` is loaded,
        then 'new' (the place must be empty) and 'replace' build it from nothing, 'add' appends its blocks after the
        preset's own. A replaced preset keeps its volume and switch assignments. Nothing is stored (assistant_save; load(index) undoes). Unsaved edits of the preset playing
        refuse it unless `discard`. dict(index, skipped=[parameters this pedal's block does not have])"""
        index = int(index)
        if not 0 <= index < 240 or mode not in ('new', 'replace', 'add'):
            raise P.PedalError(tr('py.ai_apply_failed', what=mode))

        def go(p):
            if p.info()['protocol'] < 18:
                raise P.PedalError(tr('py.ai_old_firmware'))
            now = p.rig()
            if now['dirty'] and not discard:
                raise P.PedalError(tr('py.ai_unsaved'))
            if mode == 'new' and p.get(index)[0] != PRESET_EMPTY:
                raise P.PedalError(tr('py.ai_place_taken', label=WP.preset_label(index)))
            menus = {b['menu'] for b in option['blocks']}
            ids = {(m, x['id']): x['index'] for m in menus for x in p.catalog(int(m))}
            if any((b['menu'], b['id']) not in ids for b in option['blocks']):
                raise P.PedalError(tr('py.ai_missing_model'))
            p.load(index)
            try:
                return dict(index=index, skipped=self._build(p, option, ids, mode))
            except Exception:
                p.load(index)                               # as it was stored: nothing is half built
                raise
        return self._call(go)

    def _build(self, p, option, ids, mode):
        def do(op, a=0, b=0, c=0, value=0.0, text=None, what=''):
            r = p.edit(op, a, b, c, value, text)
            if r['result'] < 0:
                raise P.PedalError(tr('py.ai_apply_failed', what=what or option['name']))
            return r
        rig = p.rig()
        if mode == 'add':
            if rig['route']['mode'] != 0:
                raise P.PedalError(tr('py.ai_add_series'))
            last = max((b['cell'] for b in rig['blocks']), default=-1)
            cells = list(range(last + 1, S.BLOCKS))
            if len(cells) < len(option['blocks']):
                raise P.PedalError(tr('py.ai_no_room', need=len(option['blocks']), free=len(cells)))
        else:
            for b in rig['blocks']:
                do(P.EDIT_REMOVE, b['slot'])
            if p.rig()['route']['mode'] != 0:
                p.edit(P.EDIT_ROUTE, 0, 0, 0)
            cells = list(range(S.BLOCKS))
        placed = []
        for cell, b in zip(cells, option['blocks']):
            placed.append(do(P.EDIT_PLACE, cell, b['menu'], ids[(b['menu'], b['id'])], what=b['model'])['result'])
        skipped = []
        for slot, b in zip(placed, option['blocks']):
            have = {q['name']: q['k'] for q in p.block(slot)}
            for q in b['params']:
                if q['name'] in have:
                    do(P.EDIT_PARAM, slot, have[q['name']], 0, float(q['value']), what=b['model'])
                else:
                    skipped.append('%s: %s' % (b['model'], q['name']))
            if not b['on']:
                do(P.EDIT_ON, slot, 0, what=b['model'])
        if mode != 'add':
            do(P.EDIT_NAME, text=option['name'])
            if option.get('tempo'):
                do(P.EDIT_BPM, int(option['tempo']))
        return skipped

    def assistant_save(self, index):
        """store the sound being tried (assistant_apply) in preset `index`; what was stored there goes to the vault
        first"""
        index = int(index)

        def go(p):
            if p.rig()['index'] != index:
                raise P.PedalError(tr('py.ai_moved'))
            origin, data = p.get(index)
            if origin != PRESET_EMPTY:
                vault.save('preset', index, WP.Preset.decode(data).name.strip(), data)
            if p.edit(P.EDIT_SAVE, index)['result'] < 0:
                raise P.PedalError(tr('py.ai_apply_failed', what=WP.preset_label(index)))
        self._call(go)

    def assistant_open(self, page, provider=''):
        """a page in the computer's browser: 'keys' (where a provider's API keys are made), 'usage' (ChatGPT) or
        'server' (where a local model server is got; `provider` is its id)"""
        pages = dict(claude='https://platform.claude.com/settings/keys', openai='https://platform.openai.com/api-keys',
                     openrouter='https://openrouter.ai/keys', gemini='https://aistudio.google.com/apikey')
        url = 'https://chatgpt.com/' if page == 'usage' else pages.get(provider)
        if page == 'server':
            url = next((s[4] for s in LM.SERVERS if s[0] == provider), None)
        if url:
            import webbrowser
            webbrowser.open(url)

    # ------------------------------------------------------------------ the person's own assistant app
    def assistant_app(self, on):
        """start or stop the service for the person's assistant app (assistant/bridge.py); it starts with Studio until
        stopped. assistant_status()"""
        self._ai_door(on)
        self.set_prefs(dict(ai_app=bool(on)))
        return self.assistant_status()

    def assistant_service(self):
        """the service's state: dict(on, clients=[names of the apps connected now], last=None or dict(client, action,
        at), apps=[dict(id: 'code'|'desktop', found, added, current)], command)"""
        b = self._ai_bridge
        state = b.state() if b else dict(clients=[], last=None)
        return dict(state, on=b is not None, apps=APPS.status(), command=APPS.command_line())

    def assistant_connect(self, app, on):
        """add waveod Studio to an assistant app's own settings ('code': Claude Code, 'desktop': the Claude desktop
        app), or take it out; assistant_service(). The app sees it the next time it starts."""
        try:
            APPS.set_added(str(app), bool(on))
        except APPS.AppError as e:
            raise PR.ProviderError(tr('py.ai_app_failed', error=str(e))) from None
        return self.assistant_service()

    def _ai_resume(self):
        """the service on again when Studio opens, if it was left on"""
        if self.prefs().get('ai_app'):
            try:
                self._ai_door(True)
            except OSError:
                pass

    def _ai_door(self, on):
        with self._ai_lock:
            if on and self._ai_bridge is None:
                self._ai_bridge = BR.Bridge(self._ai_request)
            elif not on and self._ai_bridge is not None:
                self._ai_bridge.close()
                self._ai_bridge = None

    def assistant_offered(self, since=0):
        """the sounds the assistant app offered after offer number `since`: dict(serial, note, options), or None"""
        o = self._ai_offer
        return o if o and o['serial'] > int(since) else None

    def _ai_request(self, method, params):
        if method == 'catalog':
            return S.catalog_text(self.sound_catalog())
        if method == 'preset':
            rig = self.rig()
            by = {b['slot']: b for b in rig['blocks']}
            return dict(name=rig['name'], blocks=[dict(model=by[s]['name'], on=by[s]['on'])
                                                  for s in rig['order'] if s in by])
        if method == 'propose':
            checked = S.validate(params, self.sound_catalog())
            self._ai_serial += 1
            self._ai_offer = dict(checked, serial=self._ai_serial)
            return 'Shown in waveod Studio, on the Assistant screen. The person chooses there.'
        raise ValueError('no such method')
