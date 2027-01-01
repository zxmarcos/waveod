// Author: Matt Lalumiere
// The assistant screen's state (webapp.Api assistant_*, spec 006): the account in use, the four patches, and the one
// being tried. Calls to the service never wait in the pedal's queue.

import { errorText, inMobileApp } from './api';
import { t } from './i18n.svelte';
import { presetLabel, studio } from './store.svelte';
import type { AiAppId, AiHow, AiJob, AiLocal, AiLocalModel, AiLooks, AiMode, AiService, AiOption, AiProvider, AiSounds, AiStatus, AiWay } from './types';

const POLL_MS = 2000;
export const APP_NAMES: Record<AiAppId, string> = { code: 'Claude Code', desktop: 'Claude Desktop' };
export const PROVIDER_NAMES: Record<AiProvider, string> = {
  claude: 'Claude', openai: 'OpenAI', chatgpt: 'ChatGPT', openrouter: 'OpenRouter', gemini: 'Google Gemini', local: '',
};

class Assistant {
  status = $state<AiStatus | null>(null);
  provider = $state<AiProvider>('claude');
  models = $state<{ id: string; name: string }[]>([]);
  model = $state('');
  request = $state('');
  result = $state<AiSounds | null>(null);
  /** where the assistant runs: on this computer, an online service, or the person's own app */
  way = $state<AiWay>('online');
  job = $state<AiJob | null>(null);
  /** what went wrong last, kept on screen until dismissed */
  problem = $state('');
  adding = $state(false);
  /** what "add all" last saved, shown with the proposals it came from */
  added = $state('');
  madeBy = $state<{ where: AiWay; provider: AiProvider; model: string } | null>(null);
  private online: AiProvider = 'claude';
  signing = $state(false);
  trying = $state<{ index: number; name: string; skipped: string[] } | null>(null);
  service = $state<AiService | null>(null);
  connecting = $state(false);
  local = $state<AiLocal | null>(null);
  private watching = false;
  private serial = 0;
  private polling = false;

  get busy() { return this.job?.state === 'running'; }
  get account() { return this.status?.providers.find((p) => p.id === this.provider) ?? null; }
  /** the empty places, in order: each proposal has its own for a new preset */
  get empties() {
    const free = studio.presets.flatMap((p, i) => (p.origin === 2 ? [i] : []));
    // a bank with all four places free comes first, so the four patches sit side by side on the pedal
    const bank = free.find((i) => i % 4 === 0 && [1, 2, 3].every((k) => free.includes(i + k)));
    return bank === undefined ? free : [bank, bank + 1, bank + 2, bank + 3, ...free.filter((i) => i < bank || i > bank + 3)];
  }
  /** what each proposal's card says about where it goes, and the place picked for it */
  how = $state<AiHow[]>(['new', 'new', 'new', 'new']);
  picked = $state([0, 0, 0, 0]);
  /** the empty place offered to proposal `i`: each its own, none that another card picked; -1 when the pedal is full */
  placeFor(i: number) {
    const taken = new Set(this.picked.filter((_, j) => j !== i && this.how[j] === 'pick'));
    const free = this.empties.filter((p) => !taken.has(p));
    return free[this.how.slice(0, i).filter((h) => h !== 'pick').length] ?? -1;
  }
  /** where proposal `i` goes as a preset of its own */
  target(i: number) { return this.how[i] === 'pick' ? this.picked[i] : this.placeFor(i); }
  /** the preset stored in a place, null when it is empty */
  occupant(index: number) {
    const p = studio.presets[index];
    return p && p.origin !== 2 ? p.name : null;
  }
  choose_how(i: number, how: AiHow) {
    if (how === 'pick') this.picked[i] = this.placeFor(i) >= 0 ? this.placeFor(i) : studio.rig?.index ?? 0;
    this.how[i] = how;
    this.added = '';
  }
  pick(i: number, index: number) {
    this.picked[i] = index;
    this.added = '';
  }
  private fresh() {
    this.how = ['new', 'new', 'new', 'new'];
    this.added = '';
  }


  /** the account in use and its models */
  async load() {
    const first = !this.status;
    await this.guard(async () => {
      this.status = await studio.direct((b) => b.aiStatus());
      if (first) {
        const prefs = await studio.direct((b) => b.prefs());
        const kept = prefs.assistant_provider as AiProvider | undefined;
        const signed = this.status.providers.find((p) => p.signed_in && p.id !== 'local')?.id;
        this.online = (prefs.assistant_online as AiProvider | undefined) ?? (kept && kept !== 'local' ? kept : signed) ?? 'claude';
        this.way = (prefs.assistant_way as AiWay | undefined) ?? (this.status.app ? 'app' : kept === 'local' ? 'local' : 'online');
        if (inMobileApp && this.way === 'local') this.way = 'online';     // no models run on a phone or tablet
        this.provider = this.way === 'local' ? 'local' : this.online;
      }
    });
    await this.readModels();
  }

  async enter() {
    await this.load();
    await this.readService();
    // one way at a time: the door for the person's own app is only open when that way is chosen
    if (this.way !== 'app' && this.status?.app) await this.setApp(false);
    if (this.polling) return;
    this.polling = true;
    const tick = async () => {
      if (studio.screen !== 'assistant') { this.polling = false; return; }
      if (this.way === 'app' && this.status?.app) {
        await this.readService();
        const o = await studio.direct((b) => b.aiOffered(this.serial)).catch(() => null);
        if (o) { this.serial = o.serial; this.result = o; this.fresh(); this.madeBy = { where: 'app', provider: this.provider, model: '' }; }
      }
      setTimeout(tick, POLL_MS);
    };
    setTimeout(tick, POLL_MS);
  }

  async setWay(way: AiWay) {
    if (this.busy) await this.cancel();
    this.way = way;
    this.problem = '';
    this.job = null;
    void studio.direct((b) => b.setPrefs({ assistant_way: way })).catch(() => {});
    if (way !== 'app') {
      if (this.status?.app) await this.setApp(false);
      await this.choose(way === 'local' ? 'local' : this.online);
    } else await this.readService();
  }

  private async guard(fn: () => Promise<void>) {
    try { await fn(); } catch (e) { this.problem = errorText(e); }
  }

  async choose(provider: AiProvider) {
    this.provider = provider;
    if (provider !== 'local') this.online = provider;
    void studio.direct((b) => b.setPrefs({ assistant_provider: provider, assistant_online: this.online })).catch(() => {});
    await this.readModels();
  }

  async readModels() {
    this.models = [];
    this.model = '';
    if (!this.account?.signed_in) return;
    const asked = this.provider;
    await this.guard(async () => {
      const r = await studio.direct((b) => b.aiModels(asked));
      if (asked !== this.provider) return;
      this.models = r.models;
      this.model = r.default;
    });
  }

  async setKey(key: string) {
    await this.guard(async () => {
      this.status = await studio.direct((b) => b.aiSetKey(this.provider, key));
      await this.readModels();
    });
  }

  async signIn() {
    this.signing = true;
    await this.guard(async () => {
      this.status = await studio.direct((b) => b.aiSignIn(this.provider));
      await this.readModels();
      if (this.provider === 'chatgpt' && !(await studio.direct((b) => b.prefs())).assistant_plan_seen) {
        await studio.ask({ title: t('ai.plan_title'), text: t('ai.use_plan_note'),
                           actions: [{ id: 'ok', label: t('ai.got_it'), kind: 'primary' }] });
        await studio.direct((b) => b.setPrefs({ assistant_plan_seen: true }));
      }
    });
    this.signing = false;
  }

  async disconnect() {
    await this.guard(async () => {
      this.status = await studio.direct((b) => b.aiDisconnect(this.provider));
      await this.readModels();
    });
  }

  async readLocal() {
    await this.guard(async () => { this.local = await studio.direct((b) => b.aiLocal()); });
    if (this.local?.setup?.state === 'running') void this.watchLocal();
  }

  /** the setup: what is fetched, from where and how large, confirmed first */
  async setUpLocal(model: AiLocalModel) {
    const size = ((model.downloaded ? 0 : model.size) + (this.local?.runtime_size ?? 0)) / 1e9;
    if (size > 0) {
      const id = await studio.ask({
        title: t('ai.local_confirm_title', { name: model.name }),
        text: t('ai.local_confirm', { size: size.toFixed(1), repo: model.repo,
                                      runtime: this.local?.kind === 'mlx' ? 'MLX (mlx-lm, PyPI)' : 'llama.cpp (GitHub)' }),
        actions: [{ id: 'cancel', label: t('common.cancel') },
                  { id: 'go', label: t('ai.local_setup'), kind: 'primary' }],
      });
      if (id !== 'go') return;
    }
    await this.guard(async () => {
      const job = await studio.direct((b) => b.aiLocalSetup(model.id));
      if (this.local) this.local.setup = job;
    });
    await this.watchLocal();
  }

  private async watchLocal() {
    if (this.watching) return;
    this.watching = true;
    await this.guard(async () => {
      while (this.local?.setup?.state === 'running') {
        await new Promise((r) => setTimeout(r, 700));
        const job = await studio.direct((b) => b.aiLocalProgress());
        if (this.local) this.local.setup = job;
      }
    });
    this.watching = false;
    await this.readLocal();
    await this.load();
  }

  /** use another model server (or the one Studio sets up), on a port, with a key */
  async useServer(server: string, port = 0, key: string | null = null) {
    this.problem = '';
    await this.guard(async () => { this.local = await studio.direct((b) => b.aiLocalServer(server, port, key)); });
    await this.load();
  }

  async cancelLocal() {
    await this.guard(async () => { await studio.direct((b) => b.aiLocalCancel()); });
  }

  async removeLocal() {
    const id = await studio.ask({
      title: t('ai.local_remove'), text: t('ai.local_remove_body'),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'go', label: t('ai.local_remove'), kind: 'primary' }],
    });
    if (id !== 'go') return;
    await this.guard(async () => { this.local = await studio.direct((b) => b.aiLocalRemove()); });
    await this.load();
  }

  async setApp(on: boolean) {
    await this.guard(async () => { this.status = await studio.direct((b) => b.aiApp(on)); });
    await this.readService();
  }

  async readService() {
    await this.guard(async () => { this.service = await studio.direct((b) => b.aiService()); });
  }

  /** add Studio to an assistant app's settings, or take it out: the app's own file, so asked first */
  async connect(app: AiAppId, on: boolean) {
    const name = APP_NAMES[app];
    const id = await studio.ask({
      title: t(on ? 'ai.app_add_title' : 'ai.app_remove_title', { name }), text: t('ai.app_change', { name }),
      actions: [{ id: 'cancel', label: t('common.cancel') },
                { id: 'go', label: t(on ? 'ai.app_add' : 'ai.app_remove'), kind: 'primary' }],
    });
    if (id !== 'go') return;
    this.connecting = true;
    await this.guard(async () => { this.service = await studio.direct((b) => b.aiConnect(app, on)); });
    this.connecting = false;
  }

  /** before the first request ever: what is sent, and that it may cost money */
  async consent(): Promise<boolean> {
    if (this.provider !== 'local' && !this.status?.consent) {     // a local model: nothing is sent
      const id = await studio.ask({
        title: t('ai.consent_title'), text: t('ai.consent'),
        actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'send', label: t('ai.send'), kind: 'primary' }],
      });
      if (id !== 'send') return false;
      await studio.direct((b) => b.setPrefs({ assistant_consent: true }));
      if (this.status) this.status.consent = true;
    }
    return true;
  }

  /** ask for patches or themes, following it until it ends; the answer, or null */
  async run(kind: 'patches' | 'themes', request: string): Promise<AiSounds | AiLooks | null> {
    if (this.busy || !request.trim() || !this.model) return null;
    if (!(await this.consent())) return null;
    this.problem = '';
    let job: AiJob | null = null;
    await this.guard(async () => {
      job = await studio.direct((b) => b.aiStart(kind, this.provider, this.model, request));
      this.job = job;
      while (job?.state === 'running') {
        await new Promise((r) => setTimeout(r, 500));
        const next: AiJob | null = await studio.direct((b) => b.aiProgress());
        if (next?.id !== job.id) return;
        job = this.job = next;
      }
    });
    const end = job as AiJob | null;
    return end?.state === 'done' ? end.result : null;
  }

  async cancel() {
    await this.guard(async () => { this.job = await studio.direct((b) => b.aiCancel()); });
  }

  dismiss() {
    this.problem = '';
    if (!this.busy) this.job = null;
  }

  async make() {
    const got = await this.run('patches', this.request);
    if (got && this.job) {
      this.result = got as AiSounds;
      this.fresh();
      this.madeBy = { where: this.job.where, provider: this.job.provider, model: this.job.model };
    }
  }

  /** proposal `i` onto the pedal to be heard; nothing is stored until save() */
  async tryOption(option: AiOption, i: number) {
    const how = this.how[i];
    if (!(await studio.keepEdits(t('ai.try')))) return;
    this.problem = '';
    this.trying = null;                             // what was being tried is now saved or dropped
    await studio.reread([]);                        // a save just then may have taken an empty place
    const index = how === 'new' || how === 'pick' ? this.target(i) : studio.rig?.index ?? -1;
    if (index < 0) return;
    const mode: AiMode = how === 'add' ? 'add' : how === 'replace' || this.occupant(index) !== null ? 'replace' : 'new';
    await this.guard(async () => {
      const r = await studio.callLong(t('ai.try'), (b) => b.aiApply($state.snapshot(option), index, mode, true));
      this.trying = { index: r.index, name: option.name, skipped: r.skipped };
    });
    await studio.reread([index]);
  }

  /** all the proposals saved as presets of their own, each in its card's place; the preset playing comes back */
  async addAll() {
    const options = this.result?.options ?? [];
    if (!options.length || !(await studio.keepEdits(t('ai.add_all')))) return;
    this.trying = null;
    await studio.reread([]);
    const places = options.map((_, i) => this.target(i));
    if (places.some((p) => p < 0) || new Set(places).size < places.length) return;
    const list = (n: number) => options.slice(0, n).map((o, i) => `${presetLabel(places[i])} ${o.name}`).join(', ');
    const over = places.filter((p) => this.occupant(p) !== null).map((p) => `${presetLabel(p)} ${this.occupant(p)}`);
    const id = await studio.ask({
      title: t('ai.add_all_title'),
      text: t('ai.add_all_body', { list: list(options.length) }) + (over.length ? ` ${t('ai.add_all_over', { list: over.join(', ') })}` : ''),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'go', label: t('ai.add_all'), kind: 'primary' }],
    });
    if (id !== 'go') return;
    const before = studio.rig?.index ?? -1;
    const modes = places.map((p): AiMode => (this.occupant(p) === null ? 'new' : 'replace'));
    let saved = 0;
    const skipped: string[] = [];
    this.problem = '';
    this.adding = true;
    await this.guard(async () => {
      for (const [i, option] of options.entries()) {
        const r = await studio.callLong(t('ai.add_all'), (b) => b.aiApply($state.snapshot(option), places[i], modes[i], true));
        await studio.call((b) => b.aiSave(places[i]));
        skipped.push(...r.skipped);
        saved++;
      }
    });
    if (before >= 0) await this.guard(async () => { await studio.call((b) => b.load(before)); });
    if (saved === options.length) {
      studio.say(t('ai.add_all_done', { list: list(saved) }));
      if (skipped.length) this.problem = t('ai.skipped', { list: skipped.join(', ') });
      this.added = list(saved);
    } else if (saved) this.problem += ` ${t('ai.add_all_done', { list: list(saved) })}`;
    this.adding = false;
    await studio.reread(places);
  }

  async save() {
    const tried = this.trying;
    if (!tried) return;
    const label = presetLabel(tried.index);
    const held = this.occupant(tried.index);
    const yes = t(held === null ? 'ai.save' : 'ai.overwrite', { label });
    const id = await studio.ask({
      title: held === null ? yes : t('ai.overwrite_title', { label }),
      text: held === null ? t('ai.save_body') : t('ai.overwrite_body', { label, name: held }),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'save', label: yes, kind: 'primary' }],
    });
    if (id !== 'save') return;
    await this.guard(async () => {
      await studio.call((b) => b.aiSave(tried.index));
      this.trying = null;
      studio.say(t('ai.saved', { label }));
    });
    await studio.reread([tried.index]);
  }

  async undo() {
    const tried = this.trying;
    if (!tried) return;
    await this.guard(async () => {
      await studio.call((b) => b.load(tried.index));
      this.trying = null;
    });
    await studio.reread([tried.index]);
  }
}

export const assistant = new Assistant();
