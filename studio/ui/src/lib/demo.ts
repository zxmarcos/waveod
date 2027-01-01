// Demonstration backend: the interface without a pedal (npm run dev in a browser). Its data were captured from
// the emulated pedal with the demo presets (demo.json); edits change that copy the way the pedal would,
// roughly: values are clamped and stepped, texts keep the pedal's unit.

import type { Backend } from './api';
import { fxValue } from './fx.svelte';
import { stepped, valueText } from './format';
import { MENUS, menuInfo } from './menus';
import { t, type MsgKey } from './i18n.svelte';
import { EDIT } from './types';
import type { RemoteChanges, RemoteLevel, RemotePairing, RemoteStatus } from './types';
import { MOD1, PARAM as CA_PARAM, isMod } from './controls';
import { routeInsert } from './route';
import { knobOnly, profileName } from './globalset';
import type {
  CloneSlot, ControlsData, CtlBlock, CtlParam, CtlTable, DumpDone, EqProfiles, FirmwareFile, FlashArea, IrFile, IrSlot, SettingChanges, SettingsReply, ModSettings, NamFile, UpdateDone,
  BackupInfo, Block, CatalogItem, MemoryInfo, MemoryUsage, VaultItem, AiMode, AiOption, AiProvider, AiSounds, AiStatus, DrumPattern, DrumState, EditResult, FxLibrary, FxModule, Hello, Latency, LinkStatus, MidiPreview, ModulePick, Param, PedalInfo, PresetDetail,
  PresetEntry, PresetFile, Progress, Rig, Profile, ExportDone, PackItem, PackPlan, BenchModule, BenchTarget, BenchOpts, BenchResult, ReampInfo, ReampState, Meters,
  Favorite, Release, AiAppId, AiJob, AiLocal, AiLocalJob, AiService, AiLooks, PedalTheme, PedalThemes, ThemePalettes, ThemePicture, WvlibItem, WvlibList, T3kKind, T3kState, CompareResult, ModNow, Levels, LevelsCol, BlockStatus,
} from './types';
import data from './demo.json';
import palettes from '../../../waveod_studio/themes_builtin.json';

/** the pedal's waveod: ?pedal=v0.4.0 poses as a released one (the update check), else the captured build */
const demoVersion = () => new URLSearchParams(location.search).get('pedal') ?? FIX.info.version;

const labelOf = (i: number) => String(Math.floor(i / 4) + 1).padStart(2, '0') + 'ABCD'[i % 4];

interface Fixture {
  info: { version: string; protocol: number };
  presets: PresetEntry[];
  catalog: Record<string, CatalogItem[]>;
  rigs: Record<string, Rig & { params: Record<string, Param[]> }>;
  details?: Record<string, PresetDetail>;
  drums?: { state: DrumState; patterns: Record<string, DrumPattern>; previews: Record<string, MidiPreview> };
  fx?: { library: FxLibrary; picks: ModulePick[] };
  nam?: { slots: CloneSlot[]; picks: NamFile[] };
  firmware?: FirmwareFile;
  flash?: FlashArea[];
  settings?: SettingsReply;
  irs?: { names: string[]; slots: ({ name: string; samples: number[] } | null)[]; pick: IrFile };
  blockModels?: Record<string, Param[]>;   // "menu:id": the params of models no captured preset has
  ctl?: {
    models: Record<string, CtlParam[]>;
    presets: Record<string, Omit<ControlsData, 'blocks' | 'mods' | 'global'> & {
      blocks: (Omit<CtlBlock, 'params'> & { model: string })[]; mods: (ModSettings | null)[] | null }>;
    global: CtlTable;
  };
}

/** the other kit's kick and snare (drums.py KITS: acoustic 1 / 5, electronic 0 / 3) */
const KIT_SWAP: Record<string, Record<number, number>> = { eletronico: { 1: 0, 5: 3 }, acustico: { 0: 1, 3: 5 } };

/** a place of the demonstration's preset list: which captured preset it holds (-1 none) under what name */
interface Place { src: number; name: string; place: number; origin: number }

const NO_FILES = 'Arquivos só no app (waveod-studio-web.bat): a demonstração no navegador não grava nada';

const FIX = data as unknown as Fixture;
/** the protocol the demonstration speaks: the captured pedal's, at least the one it imitates (deleting a preset: 22) */
const DEMO_PROTOCOL = Math.max(FIX.info.protocol, 24);
const DEMO_KNOB = 70;                       // where the demonstration's MASTER knob is (Volumes)

/** the scenes of a demonstration preset (protocol 24): blocks on per scene (bit = slot) and the scene parameters'
 *  values per scene, by "slot:knob" */
interface DemoScenes { on: number[]; vals: Record<string, number[]> }
type DemoRig = Rig & { params: Record<string, Param[]>; sc?: DemoScenes };
const clone = <T>(x: T): T => JSON.parse(JSON.stringify(x)) as T;
const delay = (ms: number) => new Promise((r) => setTimeout(r, ms));

/** the parameters of a model, from any captured preset that has it */
function paramsOf(menu: number, id: number): Param[] {
  for (const r of Object.values(FIX.rigs))
    for (const b of r.blocks)
      if (b.menu === menu && b.id === id && r.params[b.slot]) return clone(r.params[b.slot]);
  const model = FIX.blockModels?.[`${menu}:${id}`];
  if (model) return clone(model);
  return [
    { k: 0, knob: 0, synced: false, scene: false, min: 0, max: 100, step: 1, default: 50, value: 50, name: 'Level',
      text: '50', options: [] },
  ];
}

/** the community library's fixture (wvlib.vercel.app), so the wvlib tab runs without network: the first two are the
 *  site's own effects, numbers included (captured on 2026-12-06) */
const WV_ITEMS: WvlibItem[] = [
  {
    slug: 'bd-2-blues-u',
    name: 'BD-2 Blues U',
    menu: 'DRV',
    description: 'BOSS BD-2 Blues Driver é um pedal de overdrive analógico para guitarra, lançado em 1995, conhecido pela sonoridade inspirada em amplificadores valvulados e pela alta sensibilidade à dinâmica da palhetada.',
    fileName: 'u_blues_driver.elf',
    fileSize: 6672,
    abi: 1,
    downloads: 22,
    rating: { avg: 5, count: 2 },
    author: { handle: 'pedrocamargo-dev', name: 'Pedro Camargo' },
    createdAt: '2026-12-02T12:00:00.000Z',
    download: '/api/fx/bd-2-blues-u/download',
  },
  {
    slug: 'julia-chorus',
    name: 'Julia Chorus',
    menu: 'MOD',
    description: 'Chorus analógico baseado em circuito BBD com vibrato',
    fileName: 'julia_chorus.elf',
    fileSize: 9184,
    abi: 1,
    downloads: 18,
    rating: { avg: 5, count: 1 },
    author: { handle: 'zxmarcos', name: 'Marcos Medeiros' },
    createdAt: '2026-12-04T12:00:00.000Z',
    download: '/api/fx/julia-chorus/download',
  },
  {
    // demonstração: descrição de vitrine, não a do site (o Arena real traz uma linha só); os demais dados são os reais
    slug: 'arena',
    name: 'Arena',
    menu: 'RVB',
    description: 'Reverb de arena ampla, com pré-delay curto e uma cauda longa que abre o som sem lavar o mix. Feito para acordes limpos, pads e solos com bastante espaço.',
    fileName: 'arena.elf',
    fileSize: 16904,
    abi: 1,
    downloads: 11,
    rating: { avg: null, count: 0 },
    author: { handle: 'jplehiers', name: 'Jean Pierre Plehiers' },
    createdAt: '2026-12-04T12:00:00.000Z',
    download: '/api/fx/arena/download',
  },
  {
    // demonstração: o menu Clone do site, para conferir o filtro CLN e o pedido CLONE → CLN
    slug: 'clone-demo',
    name: 'Clone Demo',
    menu: 'CLONE',
    description: 'Demonstração: uma captura de amplificador no bloco Clone, para conferir o filtro e a instalação da aba wvlib.',
    fileName: 'clone_demo.elf',
    fileSize: 14336,
    abi: 1,
    downloads: 0,
    rating: { avg: null, count: 0 },
    author: { handle: 'waveod-demo', name: 'Demonstração' },
    createdAt: '2026-12-06T12:00:00.000Z',
    download: '/api/fx/clone-demo/download',
  },
];

export class DemoBackend implements Backend {
  private index = 0;
  // remote control: a phone asks to pair a moment after "Pair a mobile device"
  private remote: RemoteStatus = {
    enabled: false, running: false, port: 47815, secure: true, login: false, error: '', name: 'studio-mac', addresses: [], devices: [],
  };
  private pairing = 0;
  async remoteStatus() { return clone(this.remote); }
  async remoteSet(changes: RemoteChanges) {
    Object.assign(this.remote, changes);
    this.remote.running = this.remote.enabled;
    this.remote.addresses = this.remote.running ? ['192.168.1.20'] : [];
    return this.remoteStatus();
  }
  async remotePairStart() { this.pairing = Date.now(); }
  async remotePairState(): Promise<RemotePairing> {
    const s = this.pairing ? (Date.now() - this.pairing) / 1000 : 999;
    const asking = s > 3 && s < 120;
    return { open: s < 120, seconds: Math.max(0, Math.round(120 - s)), code: asking ? '652415' : null,
             device: asking ? { name: 'Demo phone', platform: 'ios' } : null };
  }
  async remotePairAnswer(allow: boolean) {
    this.pairing = 0;
    const now = Math.round(Date.now() / 1000);
    if (allow) this.remote.devices.push({ id: `d${now}`, name: 'Demo phone', platform: 'ios', level: 'play',
                                          paired: now, seen: now, secure: this.remote.secure,
                                          connected: true });
    return true;
  }
  async remotePairCancel() { this.pairing = 0; }
  async remoteDeviceSet(id: string, level: RemoteLevel) {
    const d = this.remote.devices.find((x) => x.id === id);
    if (d) d.level = level;
    return this.remoteStatus();
  }
  async remoteConfirmState() { return null; }        // the demonstration's phone asks for no firmware
  async remoteConfirmAnswer() { return false; }
  async remoteDeviceRemove(id: string) {
    this.remote.devices = this.remote.devices.filter((x) => x.id !== id);
    return this.remoteStatus();
  }
  private rigs = new Map<number, DemoRig>();
  private gen = 1;
  private places: Place[] = FIX.presets.map((p) => ({
    src: p.place === 2 || p.origin === 2 ? -1 : p.index, name: p.name, place: p.place, origin: p.origin,
  }));

  private cur() {
    let r = this.rigs.get(this.index);
    if (!r) {
      const at = this.places[this.index];
      const src = at.src >= 0 ? FIX.rigs[String(at.src)] : undefined;
      r = src ? { ...clone(src), name: at.name } : this.empty(this.index);
      this.rigs.set(this.index, r);
    }
    return r;
  }

  private empty(index: number) {
    const e = this.places[index];
    return {
      gen: 0, loads: 1, index, dirty: false, volume: 50, tempo: 120, name: e?.name || '', order: [], blocks: [],
      route: { mode: 0, split: 1, merge: 4, joints: [50, 100, 100, 50, 50, 50] },
      scene: { active: 0, editing: false, names: ['CENA 1', 'CENA 2', 'CENA 3', 'CENA 4'] }, params: {},
    };
  }

  // ?link=searching|busy|silent|old|failed shows that phase for good; ?link=lost connects, loses the pedal after
  // 4 s and finds it again 6 s later (design reviews, screenshots)
  private link = new URLSearchParams(location.search).get('link');
  // ?wvlib=offline: the community library does not answer (the tab's card, screenshots)
  private wvlibOffline = new URLSearchParams(location.search).get('wvlib') === 'offline';
  private born = Date.now();
  private tries = 0;

  // the page's preferences in the browser's storage; ?lang=CODE chooses the language (screenshots)
  async prefs(): Promise<Record<string, unknown>> {
    const q = new URLSearchParams(location.search).get('lang');
    let kept: Record<string, unknown> = {};
    try { kept = JSON.parse(localStorage.getItem('waveod.prefs') ?? '{}'); } catch { /* none */ }
    return q ? { ...kept, language: q } : kept;
  }
  async setPrefs(changes: Record<string, unknown>) {
    const p = { ...(await this.prefs()), ...changes };
    localStorage.setItem('waveod.prefs', JSON.stringify(p));
  }
  // the memory screen: the demonstration's own content; what is deleted here can be put back
  private vault: (VaultItem & { back: () => void })[] = [];
  private keep(kind: VaultItem['kind'], place: number, name: string, back: () => void) {
    this.vault.unshift({ id: `${kind}-${place}-${this.vault.length}`, kind, place, name, size: 0,
                         created: Date.now() / 1000, back });
  }
  // the assistant: canned sounds, no network; a "key" is only remembered as connected
  private aiOn = new Set<AiProvider>();
  private aiConsent = false;
  private aiDoor = false;
  async aiStatus(): Promise<AiStatus> {
    const ids: AiProvider[] = ['claude', 'openai', 'chatgpt', 'openrouter', 'gemini', 'local'];
    return {
      providers: ids.map((id) => ({ id, key: id !== 'chatgpt' && this.aiOn.has(id) ? '...demo' : '',
                                    sign_in: id === 'chatgpt' || id === 'openrouter', signed_in: this.aiOn.has(id) })),
      app: this.aiDoor, command: '"python3" -m waveod_studio mcp', consent: this.aiConsent,
    };
  }
  private aiLocalJob: AiLocalJob | null = null;
  async aiLocal(): Promise<AiLocal> {
    const have = this.aiOn.has('local');
    const model = (id: string, name: string, size: number, memory: number, recommended = false) => ({
      id, name, size, memory, recommended, repo: `demo/${id}`, licence: 'apache-2.0', fits: memory <= 24,
      downloaded: have && recommended });
    return { kind: 'mlx', chip: 'Demo chip', memory: 24, disk: 60, runtime_size: have ? 0 : 2.5e8, server: this.aiServer, servers: ['ollama', 'lmstudio', 'omlx'].map((id, i) => ({
               id, name: ['Ollama', 'LM Studio', 'oMLX'][i], port: [11434, 1234, 8000][i], url: 'demo', running: i === 0,
               locked: false, has_key: false, models: i === 0 ? ['demo-model:8b'] : [] })),
             models: [model('small', 'Small model', 3.1e9, 8), model('middle', 'Middle model', 6e9, 16, true),
                      model('large', 'Large model', 1.6e10, 32)], setup: this.aiLocalJob };
  }
  private aiServer = 'studio';
  async aiLocalServer(server: string, _port: number, _key: string | null) {
    this.aiServer = server;
    if (server === 'ollama') this.aiOn.add('local');
    return this.aiLocal();
  }
  async aiLocalSetup(model: string): Promise<AiLocalJob> {
    this.aiLocalJob = { model, step: 'download', done: 0, total: 6e9, state: 'running', error: '', seconds: 0 };
    return { ...this.aiLocalJob };
  }
  async aiLocalProgress() {
    const job = this.aiLocalJob;
    if (job?.state === 'running') {
      job.done = Math.min(job.total, job.done + 1.5e9);
      if (job.done === job.total) {
        Object.assign(job, { step: 'test', state: 'done', seconds: 2.4 });
        this.aiOn.add('local');
      }
    }
    return job ? { ...job } : null;
  }
  async aiLocalCancel() { if (this.aiLocalJob) this.aiLocalJob.state = 'cancelled'; }
  async aiLocalRemove() { this.aiOn.delete('local'); this.aiLocalJob = null; return this.aiLocal(); }
  async aiSetKey(provider: AiProvider, _key: string) { this.aiOn.add(provider); return this.aiStatus(); }
  async aiSignIn(provider: AiProvider) { await delay(300); this.aiOn.add(provider); return this.aiStatus(); }
  async aiCancelSignIn() { /* nothing waits */ }
  async aiDisconnect(provider: AiProvider) { this.aiOn.delete(provider); return this.aiStatus(); }
  async aiModels(_provider: AiProvider) { return { models: [{ id: 'demo', name: 'Demo model' }], default: 'demo' }; }
  private aiJob: AiJob | null = null;
  private aiTicks = 0;
  async aiStart(kind: 'patches' | 'themes', provider: AiProvider, model: string, request: string): Promise<AiJob> {
    this.aiConsent = true;
    this.aiTicks = 0;
    this.aiJob = { id: (this.aiJob?.id ?? 0) + 1, kind, state: 'running', stage: 'connecting', attempt: 1, chars: 0,
                   seconds: 0, error: '', result: null, where: provider === 'local' ? 'local' : 'online', provider, model };
    if (request === 'fail') Object.assign(this.aiJob, { state: 'failed', stage: 'writing', error: 'Demonstration: this is where an error stays.' });
    return { ...this.aiJob };
  }
  async aiProgress(): Promise<AiJob | null> {
    const job = this.aiJob;
    if (job?.state === 'running') {
      const n = ++this.aiTicks;
      job.stage = n < 3 ? 'reading' : n < 9 ? 'writing' : 'checking';
      job.seconds = Math.floor(n / 2);
      job.chars = Math.max(0, n - 2) * 320;
      if (n >= 10) {
        job.state = 'done';
        job.result = job.kind === 'themes' ? await this.demoThemes() : this.demoPatches();
      }
    }
    return job ? { ...job } : null;
  }
  async aiCancel() {
    if (this.aiJob?.state === 'running') this.aiJob.state = 'cancelled';
    return this.aiJob ? { ...this.aiJob } : null;
  }
  private demoPatches(): AiSounds {
    const block = (tag: string, model: string, params: [string, number][]) => ({
      menu: 0, tag, id: 0, model, on: true, params: params.map(([name, value]) => ({ name, value, text: `${value}` })) });
    const gate = block('DYN', 'Gate 1', [['Threshold', 30]]);
    const amp = block('AMP', 'Dark Deluxe', [['Gain', 25], ['Volume', 55]]);
    const cab = block('CAB', 'TWD LUX 1x12', [['Volume', 50]]);
    return { note: 'Demonstration: four fixed patches.', options: [
      { name: 'WARM ROOM', why: 'Clean amp with a soft spring around it.', tempo: null,
        blocks: [gate, amp, cab, block('RVB', 'Spring', [['Mix', 30]])] },
      { name: 'SLOW ECHO', why: 'Long, dark repeats leave space between notes.', tempo: 72,
        blocks: [amp, cab, block('DLY', 'Warm Delay', [['Mix', 35], ['Time', 620]]), block('RVB', 'Hall', [['Mix', 20]])] },
      { name: 'EDGE OF NIGHT', why: 'A little break-up when you dig in.', tempo: null,
        blocks: [block('DRV', 'Skreamer OD', [['Gain', 30], ['Tone', 40]]), amp, cab, block('RVB', 'Room', [['Mix', 18]])] },
      { name: 'BARE BONES', why: 'Amp and cabinet, nothing in the way.', tempo: null, blocks: [amp, cab] },
    ] };
  }
  async aiApply(_option: AiOption, index: number, _mode: AiMode, _discard: boolean) {
    await delay(200);
    await this.load(index);
    return { index, skipped: [] };
  }
  async aiSave(index: number) { await delay(100); this.places[index] = { ...this.places[index], origin: 0, place: 0 }; }
  async aiApp(on: boolean) { this.aiDoor = on; return this.aiStatus(); }
  private aiAdded = new Set<AiAppId>();
  async aiService(): Promise<AiService> {
    const apps: AiAppId[] = ['code', 'desktop'];
    return { on: this.aiDoor, clients: this.aiDoor && this.aiAdded.has('code') ? ['claude-code'] : [], last: null,
             apps: apps.map((id) => ({ id, found: true, added: this.aiAdded.has(id), current: this.aiAdded.has(id) })),
             command: '"python3" -m waveod_studio mcp' };
  }
  async aiConnect(app: AiAppId, on: boolean) {
    if (on) this.aiAdded.add(app); else this.aiAdded.delete(app);
    return this.aiService();
  }
  async aiOffered(_since: number) { return null; }
  async aiOpen(_page: 'keys' | 'usage', _provider: AiProvider) { /* no browser in the demonstration */ }
  async memory(): Promise<MemoryInfo> {
    await delay(60);
    return {
      presets: { used: this.places.filter((p) => p.origin !== 2).length, total: this.places.length },
      modules: { used: this.lib.used, capacity: this.lib.capacity,
                 items: this.lib.modules.map((m) => ({ id: m.id, name: m.name, menu: m.menu, size: m.size })) },
      irs: { total: 20, items: this.irSlots.filter((s) => s.used).map((s) => ({ slot: s.slot, name: s.name, size: 4096 })) },
      captures: { total: this.slots.length,
                  items: this.slots.filter((s) => s.named).map((s) => ({ slot: s.slot, name: s.name, kind: s.kind })) },
      drums: { total: 20, items: this.drumState.slots.flatMap((s) => (s ? [{ place: s.place, name: s.name, bpm: s.bpm }] : [])) },
      favorites: { total: 128, items: this.favList().map((f) => ({ key: f.key, name: f.name, menu: f.menu })) },
      themes: { total: 8, items: this.themePlaces.flatMap((th, place) => (th ? [{ place, name: th.name }] : [])) },
      can_free: true,
    };
  }
  async memoryUsage(): Promise<MemoryUsage> {
    await delay(200);
    return { modules: {}, irs: {}, captures: {} };
  }
  async vaultList(): Promise<VaultItem[]> { return this.vault.map(({ back: _b, ...v }) => ({ ...v })); }
  async vaultRestore(id: string) {
    await delay(100);
    const v = this.vault.find((x) => x.id === id);
    if (!v) throw new Error(t('py.vault_gone'));
    v.back();
    return { kind: v.kind, place: v.place };
  }
  // custom themes: eight places kept in the page
  private themePlaces: (PedalTheme | null)[] = Array(8).fill(null);
  private themeChosen = 0;
  async themePalettes(): Promise<ThemePalettes> { return structuredClone(palettes) as ThemePalettes; }
  async themeProblems(_theme: PedalTheme) { return []; }
  async themeDerive(theme: PedalTheme) { return theme; }
  async themeOpen() { return null; }
  async themeSave(_theme: PedalTheme) { return null; }
  async themePedal(): Promise<PedalThemes> {
    return { supported: true, places: 8, chosen: this.themeChosen,
             themes: this.themePlaces.flatMap((th, place) => (th ? [{ place, base: th.base, name: th.name }] : [])) };
  }
  async themeRead(place: number) { return structuredClone(this.themePlaces[place]!); }
  async themeInstall(theme: PedalTheme, place: number) { this.themePlaces[place] = structuredClone(theme); return this.themePedal(); }
  async themeRemove(place: number) {
    const old = this.themePlaces[place];
    if (old) this.keep('theme', place, old.name, () => { this.themePlaces[place] = old; });
    this.themePlaces[place] = null;
    if (this.themeChosen === 128 + place) this.themeChosen = 0;
    return this.themePedal();
  }
  async themeUse(value: number) { this.themeChosen = value; return this.themePedal(); }
  async themePreview(_theme: PedalTheme) { /* no screen in the demonstration */ }
  async themePreviewEnd() { /* nothing to end */ }
  async themePicture(): Promise<ThemePicture> { throw new Error(t('store.not_connected')); }
  private async demoThemes(): Promise<AiLooks> {
    await delay(300);
    const make = (name: string, base: number, why: string) => {
      const b = palettes.themes[base];
      return { why, theme: { name, author: '', base, roles: [...b.roles], bright: [...b.bright], dim: [...b.dim],
                             ink: [...b.ink], edge: [...b.edge] } };
    };
    return { note: 'Demonstration: three built-in palettes.',
             options: [make('MIDNIGHT DRIVE', 1, 'Blue on black.'), make('PAPER', 3, 'Light and plain.'),
                       make('NEON', 5, 'A colour per footswitch.')] };
  }
  async irDelete(slot: number) {
    const i = this.irSlots.findIndex((s) => s.slot === slot);
    const old = { ...this.irSlots[i] };
    this.keep('ir', slot, old.name, () => { this.irSlots[i] = old; });
    this.irSlots[i] = { ...old, used: false };
  }
  async captureDelete(slot: number) {
    const i = this.slots.findIndex((s) => s.slot === slot);
    const old = { ...this.slots[i] };
    this.keep('capture', slot, old.name, () => { this.slots[i] = old; });
    this.slots[i] = { ...old, named: false, name: '' };
  }
  async setLanguage(_code: string) { /* the demonstration's messages stay as they are */ }

  async status(): Promise<LinkStatus> {
    const base = { transport: 'demonstração', attempts: ++this.tries, name: 'Matribox II Pro', version: demoVersion(),
                   protocol: DEMO_PROTOCOL, message: '', connections: 1 };
    const t = (Date.now() - this.born) / 1000;
    const fixed: Record<string, Partial<LinkStatus>> = {
      searching: { phase: 'searching', message: 'Nenhum pedal conectado.', code: 'py.link_none', name: '' },
      busy: { phase: 'busy', message: 'A porta MIDI do pedal está aberta em outro programa.' },
      silent: { phase: 'silent', message: 'O pedal está conectado mas não respondeu.' },
      boot: { phase: 'boot', message: 'O pedal está no modo de atualização (bootloader), não com o waveod.' },
      old: { phase: 'old', message: 'O waveod do pedal (protocolo 6) é anterior a esta interface (protocolo 8).',
             version: 'a41c0de', protocol: 6 },
      failed: { phase: 'failed', message: 'O emulador não iniciou.' },
    };
    if (this.link && fixed[this.link]) return { ...base, ...fixed[this.link] } as LinkStatus;
    if (this.updating) return { ...base, phase: 'updating', message: 'Gravando o firmware.', name: '' };
    if (this.afterUpdate && Date.now() < this.afterUpdate)
      return { ...base, phase: 'searching', message: 'O pedal está reiniciando com o firmware novo.', name: '' };
    if (this.afterUpdate) return { ...base, phase: 'connected', connections: 2 + this.updates };
    if (this.link === 'lost' && t > 4 && t < 10)
      return { ...base, phase: 'searching', message: 'O pedal foi desconectado.', code: 'py.link_none', name: '' };
    return { ...base, phase: 'connected', connections: this.link === 'lost' && t >= 10 ? 2 : 1 };
  }

  async retry() { this.tries = 0; }
  async meters(): Promise<Meters | null> {     // a guitar-like level that comes and goes
    const s = Date.now() / 1000, swell = 0.5 + 0.5 * Math.sin(s * 1.3);
    const inp = 0.05 + 0.25 * swell * Math.random();
    const out = Math.min(1, inp * 2.2);  // PRESET: +12 dB before MASTER at 0.5, -9 dB for an average of the peaks
    return { in_peak: inp, out_peak: out, preset_rms: Math.min(1, out * 1.4), worst_ms: 0.82 + 0.05 * Math.random(), period_ms: 1000 * 64 / 44100,
             temp_c: 56.8, core_mhz: 816,
             pools: [{ used: 41_216, size: 131_072 }, { used: 9_984, size: 131_072 }, { used: 158_720, size: 278_528 },
                     { used: 1_258_496, size: 7_139_328 }],
             mods: this.modsNow() };
  }

  /** a block's status in a demonstration. Pattern Tremolo: the step the clock says. For the two blocks whose
   *  editors draw a trace (Studio Comp, Gate SC:
   *  src/blocks/studio_comp_status.h, gate_sc_status.h): a made-up guitar, a note every 1.4 s that dies away, cut
   *  into the block's points (86 a second) and put through the block's own curve at its settings. Not the block's
   *  sound: only something for the editor to draw. */
  /** no data folder in a browser: the editors are the ones the page carries */
  async editors() { return { folder: '', list: [] }; }
  async editorFile(dir: string): Promise<never> { throw new Error(`${dir}: no data folder here`); }

  async blockStatus(slot: number, size: number): Promise<BlockStatus | null> {
    const r = this.cur(), b = r.blocks.find((x) => x.slot === slot);
    const none = { slot, id: b ? b.id >>> 0 : 0, loads: r.loads, data: [] as number[] };
    const COMP = 0x57000004, GATE = 0x57000001, STEPS = 0x57080007, POINTS = 32;
    if (!b || !b.on || ![COMP, GATE, STEPS].includes(b.id >>> 0)) return none;
    const v = (k: number, or: number) => r.params[slot]?.find((p) => p.k === k)?.value ?? or;
    if ((b.id >>> 0) === STEPS) {                        // Pattern Tremolo (pattern_tremolo.h): the step and the
      const BEATS = [4, 2, 3, 4 / 3, 1, 1.5, 2 / 3, 0.5, 0.75, 1 / 3, 0.25];     // pulse by the clock, no Swing
      const PULSES = [0, 1, 2, 3, 4, 6, 8, 12, 16];
      const sec = v(1, 0) >= 0.5 ? (60 / (r.tempo || 120)) * BEATS[Math.min(10, Math.max(0, Math.round(v(0, 4))))] : 1 / Math.max(0.1, v(0, 2));
      const n = Math.min(8, Math.max(1, Math.round(v(6, 8)))), order = Math.round(v(10, 0));
      const slots = order === 1 && n > 2 ? 2 * n - 2 : n, t = Date.now() / 1000 / sec, slot = Math.floor(t) % slots;
      const step = order === 2 ? (Math.floor(t) * 7919) % n : slot < n ? slot : 2 * (n - 1) - slot;
      const pulses = PULSES[Math.min(8, Math.max(0, Math.round(v(19 + step, 0))))];
      return { ...none, data: [2, step, n, 1, 0, 0, 0, 0, Math.floor((t % 1) * pulses), pulses, 0, 0].slice(0, size) };
    }
    const count = Math.floor((Date.now() / 1000) * (44100 / 512)) >>> 0;
    const level = (n: number) => {                       // dB of point n: the same whenever it is asked
      const s = (n * 512) / 44100, note = s % 1.4, loud = -8 - 6 * (0.5 + 0.5 * Math.sin(Math.floor(s / 1.4) * 2.4));
      return Math.max(-90, loud - 22 * note - (note < 0.012 ? 10 : 0) + 1.5 * Math.sin(n * 12.9898));
    };
    const d = [1, POINTS, 512 & 255, 512 >> 8, count & 255, (count >> 8) & 255, (count >> 16) & 255, count >>> 24];
    const reduce: number[] = [];
    for (let i = 0; i < POINTS; i++) {
      const db = level(count - POINTS + i);
      if ((b.id >>> 0) === COMP) {                       // Threshold, Ratio, Knee: stc_reduction
        const thr = v(0, -20), ratio = Math.max(1, v(1, 4)), knee = v(2, 6), over = db - thr, slope = 1 - 1 / ratio;
        const t = over + knee / 2;
        const cut = knee > 0 && over > -knee / 2 && over < knee / 2 ? (slope * t * t) / (2 * knee) : Math.max(0, slope * over);
        d.push(Math.min(255, Math.round(-db / 0.5)));
        reduce.push(Math.min(255, Math.round(cut / 0.25)));
      } else {                                           // Threshold, Range
        const open = db > v(0, -55), range = v(1, 90);
        d.push(Math.min(127, Math.round(-db)) | (open ? 0x80 : 0));
        reduce.push(open ? 0 : range >= 89.5 ? 255 : Math.min(254, Math.round(range / 0.5)));
      }
    }
    return { ...none, data: [...d, ...reduce].slice(0, size) };
  }

  /** the levels of a demonstration: each kind of block changes the level by what such a block usually does, the
   *  guitar comes and goes (so the reading is held now and then); ?levels=none: nothing played yet, =live / =held:
   *  always so (the pictures) */
  async levels(): Promise<Levels | null> {
    const r = this.cur();
    const CHANGE: Record<string, number> = { DYN: -1.2, WAH: 0.8, DRV: 4.6, AMP: 10.6, CAB: -7.4, EQ: 1.4, FLT: -0.6,
                                             MOD: -0.3, DLY: 0.9, RVB: 1.7, VOL: -3.8, NAM: 9.2 };
    const mode = r.route.mode, { split, merge } = r.route;
    const placed = r.blocks.filter((b) => b.cell >= 0 && b.cell < 12).sort((a, b) => a.cell - b.cell);
    const row1 = placed.filter((b) => b.cell < 6), row2 = placed.filter((b) => b.cell >= 6);
    const how = new URLSearchParams(location.search).get('levels');
    const none = how === 'none';
    const held = !none && how !== 'live' && (how === 'held' || Math.sin(Date.now() / 1000 * 0.45) < -0.75);
    const wobble = () => (held || none ? 0 : (Math.random() - 0.5) * 0.16);
    const cols: LevelsCol[] = [];
    let at = -28 + wobble();
    const input = at;
    const block = (b: (typeof placed)[number], group: number, lvl: number): number => {
      const tag = menuInfo(b.menu).tag;
      const db = b.on ? (CHANGE[tag] ?? 0) + ((b.id % 7) - 3) * 0.2 + (Math.abs(CHANGE[tag] ?? 0) > 0.5 ? wobble() : 0) : 0;
      const later = placed.filter((x) => x.on && x.cell > b.cell && ['DRV', 'AMP', 'NAM'].includes(menuInfo(x.menu).tag) &&
                                         (mode === 0 || (x.cell < 6) === (b.cell < 6) || (b.cell < 6 && b.cell < split)));
      cols.push({ kind: 0, slot: b.slot, third: false, group, on: b.on, db: none ? null : Math.round(db * 100) / 100,
                  in_db: none ? null : Math.round(lvl * 100) / 100, drive: b.on && later.length ? later[later.length - 1].slot : -1 });
      return lvl + db;
    };
    const join = (a: number, b: number) => 10 * Math.log10(10 ** (a / 10) + 10 ** (b / 10));
    const step = (kind: number, db: number, lvl: number) => {
      cols.push({ kind, slot: -1, third: false, group: 0, on: true, db: none ? null : Math.round(db * 100) / 100,
                  in_db: none ? null : Math.round(lvl * 100) / 100, drive: -1 });
      return lvl + db;
    };
    if (mode === 0) {
      for (const b of [...row1, ...row2]) at = block(b, 0, at);
    } else {
      for (const b of row1.filter((x) => x.cell < split)) at = block(b, 0, at);
      let a = at - (mode === 1 ? 3 : 0), bb = a;
      const end = mode === 1 ? merge : 6;
      for (const b of row1.filter((x) => x.cell >= split && x.cell < end)) a = block(b, mode === 1 ? 1 : 3, a);
      for (const b of row2) bb = block(b, mode === 1 ? 2 : 4, bb);
      at = join(a, bb);
      if (mode === 1) {
        at = step(1, -3 - (r.route.joints[3] - 50) * 0.04, at);
        for (const b of row1.filter((x) => x.cell >= merge)) at = block(b, 0, at);
      }
    }
    at = step(2, 20 * Math.log10(Math.max(r.volume, 1) / 50), at);
    const peak = Math.max(0, ...cols.map((c) => (c.on && c.db != null ? Math.abs(c.db) : 0)));
    return { gen: r.gen, loads: r.loads, state: none ? 0 : held ? 2 : 1, scale: peak > 18 ? 24 : peak > 12 ? 18 : 12,
             plain: true, in_db: none ? null : Math.round(input * 100) / 100,
             preset_db: none ? null : Math.round(at * 100) / 100, cols };
  }

  async hello(): Promise<Hello> {
    return { connected: true, transport: 'demonstração', name: 'demonstração', version: demoVersion(),
             protocol: DEMO_PROTOCOL };
  }

  async rig(): Promise<Rig> {
    await delay(15);
    const r = this.cur();
    const sc = this.scenes(r);
    const { params: _params, sc: _sc, ...rest } = r;
    // as a newer pedal: the preset's own BPM, and the tempo the effects follow (the global one while that is on)
    const global = (this.sets?.tempo as SettingsReply['eq'][number] | undefined)?.value ?? 0;
    const scenes = {
      on: [...sc.on],
      params: Object.entries(sc.vals).map(([key, values]) => {
        const [slot, knob] = key.split(':').map(Number);
        return { slot, knob, values: [...values] };
      }).filter((p) => r.blocks.some((b) => b.slot === p.slot)),
    };
    return clone({ ...rest, gen: this.gen, index: this.index, bpm: r.tempo, tempo: global || r.tempo, global_tempo: global,
                   scenes });
  }

  // ---------------------------------------------------------------- the scenes (protocol 24), as rig.c keeps them
  /** the preset's scenes, made on first use: every scene with the blocks as they are, the flagged parameters' values */
  private scenes(r: DemoRig): DemoScenes {
    if (!r.sc) {
      const mask = r.blocks.reduce((m, b) => (b.on ? m | (1 << b.slot) : m), 0);
      const vals: Record<string, number[]> = {};
      for (const [slot, ps] of Object.entries(r.params))
        for (const p of ps) if (p.scene) vals[`${slot}:${p.knob}`] = [p.value, p.value, p.value, p.value];
      r.sc = { on: [mask, mask, mask, mask], vals };
    }
    return r.sc;
  }

  /** scene n plays: its blocks on / off, its values in the parameters */
  private playScene(r: DemoRig, n: number) {
    const sc = this.scenes(r);
    r.scene.active = n;
    for (const b of r.blocks) b.on = ((sc.on[n] >> b.slot) & 1) === 1;
    for (const [key, values] of Object.entries(sc.vals)) {
      const [slot, knob] = key.split(':').map(Number);
      const p = r.params[slot]?.find((x) => x.knob === knob);
      if (p) { p.value = values[n]; p.text = valueText(p, p.value); }
    }
  }

  // ---------------------------------------------------------------- the modulators (protocol 24: in the meters)
  /** where the edited preset's modulators have their parameters now: each MOD link to a parameter, its
   *  modulator played as a slow sine at the modulator's rate */
  private modsNow(): ModNow[] {
    const at = this.places[this.index];
    const src = at && at.src >= 0 ? FIX.ctl?.presets[String(at.src)] : undefined;
    const w = this.ctlLive.get(this.index) ?? this.ctlWritten.get(this.index);
    const table = w?.table ?? src?.table;
    const mods = w?.mods ?? src?.mods ?? null;
    if (!table || !mods) return [];
    const r = this.cur(), s = Date.now() / 1000, out: ModNow[] = [];
    for (const l of table.links) {
      if (!isMod(l.key) || l.action !== CA_PARAM) continue;
      const m = mods[l.key - MOD1];
      const p = r.params[l.slot]?.find((x) => x.knob === l.arg);
      if (!m || m.type === 'off' || !p) continue;
      const rate = m.type === 'lfo' ? Math.max(0.05, Math.min(4, m.rate || 1)) : 0.5;
      const x = 0.5 - 0.5 * Math.cos(2 * Math.PI * rate * s);
      const v = Math.max(p.min, Math.min(p.max, l.off + (l.on - l.off) * x));
      out.push({ mod: l.key - MOD1, slot: l.slot, knob: l.arg, value: v, off: l.off, on: l.on });
    }
    return out;
  }

  async block(slot: number): Promise<Param[]> {
    await delay(20);
    return clone(this.cur().params[slot] ?? []);
  }

  async catalog(menu: number): Promise<CatalogItem[]> {
    return this.menuItems(menu);
  }

  /** a menu's items as the pedal has them: the captured catalog, the Clone slots, and waveod's installed modules */
  private menuItems(menu: number): CatalogItem[] {
    const items = clone(FIX.catalog[String(menu)] ?? []);
    if (menu === 11)                                    // waveod's Clone slots 11..33, after the captured 10
      for (let i = items.length; items.length && i < 33; i++)
        items.push({ ...items[items.length - 1], index: i, id: 0x0f000000 + i, name: `Clone ${i + 1}` });
    // the user IR and Clone menus list the slots under the names they hold now, as the pedal does
    if (menu === 6) items.forEach((i) => { const s = this.irSlots[i.index]; if (s) i.name = s.name; });
    if (menu === 11) items.forEach((i) => { const s = this.slots[i.index]; if (s?.named) i.name = s.name; });
    // a module installed since the capture is part of the menu too, with the name the pedal now shows
    let next = items.reduce((n, i) => Math.max(n, i.index + 1), 0);
    for (const m of this.lib.modules) {
      if (m.menu !== menu || items.some((i) => i.id === m.id)) continue;
      items.push({ index: next++, id: m.id, kind: 'module', name: m.name, type: m.category });
    }
    return items;
  }

  async presets(): Promise<PresetEntry[]> {
    await delay(20);
    return this.places.map((p, index) => ({ index, origin: p.origin, place: p.place, name: p.name,
                                           active: index === this.index }));
  }

  // ---------------------------------------------------------------- the presets screen
  async preset(index: number): Promise<PresetDetail> {
    await delay(30);
    const at = this.places[index];
    const d = at && at.src >= 0 ? FIX.details?.[String(at.src)] : undefined;
    if (d) return { ...clone(d), index, name: at.name, origin: at.origin };
    return {
      index, origin: 2, name: '', style: '', volume: 50, bpm: 120, bytes: 0, route: { mode: 0, split: 1, merge: 4 },
      blocks: [], scenes: { own: false, active: 0, names: ['', '', '', ''], on: [[], [], [], []], params: 0 }, mods: 0,
      controls: false,
    };
  }

  /** two presets side by side (compare.py), from the captured rigs; -1 = the edited preset */
  async compare(a: number, b: number): Promise<CompareResult> {
    await delay(120);
    const side = (i: number): DemoRig | undefined => {
      if (i < 0) return this.cur();
      if (i === this.index && !this.cur().dirty) return this.cur();
      const at = this.places[i];
      const src = at && at.src >= 0 ? FIX.rigs[String(at.src)] : undefined;
      return src ? { ...clone(src), name: at.name } : undefined;
    };
    const ra = side(a), rb = side(b);
    if (!ra || !rb) throw new Error('Lugar vazio.');
    const chain = (r: DemoRig) => r.order.map((s) => r.blocks.find((x) => x.slot === s)).filter((x): x is Block => !!x);
    const ca = chain(ra), cb = chain(rb), taken = new Set<number>();
    const pairs: [Block | null, Block | null][] = ca.map((x, k) => {
      const nth = ca.slice(0, k).filter((y) => y.id === x.id).length;
      const m = cb.filter((y) => y.id === x.id)[nth] ?? null;
      if (m) taken.add(m.slot);
      return [x, m];
    });
    for (const y of cb) if (!taken.has(y.slot)) pairs.push([null, y]);
    const both = pairs.filter((p): p is [Block, Block] => !!p[0] && !!p[1]);
    const rankB = new Map([...both].sort((p, q) => cb.indexOf(p[1]) - cb.indexOf(q[1])).map((p, k) => [p[1].slot, k]));
    const blocks = pairs.map(([x, y]) => {
      const any = (x ?? y)!;
      if (!x || !y) return { menu: any.menu, name: any.name, status: (x ? 'only_a' : 'only_b') as 'only_a' | 'only_b',
                             on: [x ? x.on : null, y ? y.on : null], moved: false, params: [] };
      const pa = ra.params[x.slot] ?? [], pb = rb.params[y.slot] ?? [];
      const params = pa.flatMap((p) => {
        const q = pb.find((z) => z.knob === p.knob);
        return q && Math.abs(q.value - p.value) > (p.step || 0.001) / 2 ? [{ name: p.name, a: p.text, b: q.text }] : [];
      });
      const moved = rankB.get(y.slot) !== both.findIndex((p) => p[0] === x);
      const changed = params.length > 0 || x.on !== y.on || moved;
      return { menu: x.menu, name: x.name, status: (changed ? 'changed' : 'same') as 'changed' | 'same',
               on: [x.on, y.on], moved, params };
    });
    const ROUTE = ['série', 'paralelo', 'dual L/R'];
    const fields = ([['name', ra.name, rb.name], ['volume', ra.volume, rb.volume], ['bpm', ra.tempo, rb.tempo],
                     ['route', ROUTE[ra.route.mode], ROUTE[rb.route.mode]]] as const)
      .filter(([, x, y]) => x !== y).map(([key, x, y]) => ({ key, a: x ?? null, b: y ?? null }));
    const routing = blocks.some((x) => x.moved) || ra.route.mode !== rb.route.mode;
    const scenes = JSON.stringify(this.scenes(ra)) !== JSON.stringify(this.scenes(rb));
    const same = !fields.length && !routing && !scenes && blocks.every((x) => x.status === 'same');
    return {
      a: { index: a, label: a < 0 ? '' : labelOf(a), name: ra.name }, b: { index: b, label: b < 0 ? '' : labelOf(b), name: rb.name },
      fields, blocks, routing, scenes, controls: false, mods: false, same,
    };
  }

  async rename(index: number, name: string) {
    await delay(60);
    const n = name.trim().slice(0, 17).trimEnd();
    this.places[index].name = n;
    if (this.places[index].src < 0) Object.assign(this.places[index], { place: 0, origin: 0 });
    this.rigs.delete(index);
    return n;
  }

  /** out of src, into dst: the ones between slide one place, the active preset stays the same one (wv_msgs.c) */
  async move(src: number, dst: number) {
    await delay(80);
    const [p] = this.places.splice(src, 1);
    this.places.splice(dst, 0, p);
    const keep = new Map([...this.rigs].map(([i, r]) => [this.slid(i, src, dst), r]));
    this.rigs = keep;
    this.index = this.slid(this.index, src, dst);
    this.gen++;
  }

  private slid(i: number, src: number, dst: number) {
    if (i === src) return dst;
    if (src < i && i <= dst) return i - 1;
    if (dst <= i && i < src) return i + 1;
    return i;
  }

  async copy(src: number, dst: number) {
    await delay(80);
    this.places[dst] = { ...this.places[src], place: 0, origin: 0 };
    this.rigs.delete(dst);
    if (dst === this.index) this.gen++;
  }

  /** the place empty from then on (wv_msgs.c erase); the active one plays an empty preset */
  private erased: { index: number; place: Place } | null = null;
  async erase(index: number) {
    await delay(80);
    this.erased = { index, place: { ...this.places[index] } };
    this.places[index] = { src: -1, name: '', place: 2, origin: 2 };
    this.rigs.delete(index);
    if (index === this.index) this.gen++;
  }

  async undoErase(index: number) {
    await delay(80);
    const e = this.erased;
    if (!e || e.index !== index || this.places[index].place !== 2) throw new Error('Nada para desfazer');
    this.places[index] = { ...e.place, place: 0, origin: 0 };
    this.erased = null;
    this.rigs.delete(index);
    if (index === this.index) this.gen++;
  }

  // ---------------------------------------------------------------- the drums screen
  private drumState: DrumState = clone(FIX.drums?.state ?? {
    places: 20, sounds: 13, max_events: 2000, playing_place: null, playing: false, slots: Array(20).fill(null),
  });
  private patterns = new Map<number, DrumPattern>(
    Object.entries(FIX.drums?.patterns ?? {}).map(([k, p]) => [Number(k), clone(p)]));
  private picks = 0;

  async drums() { await delay(20); return clone(this.drumState); }

  async drumPattern(place: number) {
    await delay(40);
    const p = this.patterns.get(place);
    if (!p) throw new Error(`o lugar M${place + 1} está vazio`);
    return clone(p);
  }

  /** the demonstration's MIDI files, one after another */
  async pickMidi() {
    const all = Object.values(FIX.drums?.previews ?? {});
    if (!all.length) throw new Error(NO_FILES);
    return clone(all[this.picks++ % all.length]);
  }

  async midiPreview(path: string, kit: string, once: boolean): Promise<MidiPreview> {
    await delay(60);
    const src = Object.values(FIX.drums?.previews ?? {}).find((p) => p.path === path);
    if (!src) throw new Error('arquivo desconhecido');
    const swap = KIT_SWAP[kit] ?? {};
    return { ...clone(src), kit: kit as MidiPreview['kit'], once,
             hits: src.hits.map(([t, s, v]) => [t, swap[s] ?? s, v] as [number, number, number]) };
  }

  async drumImport(place: number, path: string, name: string, kit: string, once: boolean) {
    const p = await this.midiPreview(path, kit, once);
    const n = name.trim().toUpperCase().slice(0, 16) || 'MIDI';
    this.patterns.set(place, { hits: p.hits, length: p.length, once, name: n, bpm: p.bpm, events: p.events });
    this.drumState.slots[place] = { place, once, bpm: p.bpm, events: p.events, name: n };
    return this.drums();
  }

  async drumRename(place: number, name: string) {
    const s = this.drumState.slots[place], p = this.patterns.get(place);
    const n = name.trim().toUpperCase().slice(0, 16) || 'MIDI';
    if (s) s.name = n;
    if (p) p.name = n;
    return this.drums();
  }

  async drumEmpty(place: number) {
    const was = this.drumState.slots[place];
    if (was) this.keep('drum', place, was.name, () => { this.drumState.slots[place] = was; });
    this.drumState.slots[place] = null;
    this.patterns.delete(place);
    if (this.drumState.playing_place === place) Object.assign(this.drumState, { playing_place: null, playing: false });
    return this.drums();
  }

  async drumPlay(place: number | null, on: boolean) {
    if (place !== null && !this.drumState.slots[place]) throw new Error(`o ritmo ${place + 1} está vazio`);
    this.drumState.playing_place = place;
    this.drumState.playing = on;
    return this.drums();
  }

  // ---------------------------------------------------------------- favorites (protocol 17), roughly: the values
  // kept by parameter name
  private favs: (Favorite & { values: Record<string, number> })[] = [];
  private nextFav = 0;

  private favList(): Favorite[] {
    return this.favs.map(({ values: _v, ...f }) => ({ ...f }))
      .sort((a, b) => a.menu - b.menu || a.name.localeCompare(b.name));
  }

  async favorites() { await delay(15); return this.favList(); }

  async favoriteSave(slot: number, name: string, key: number | null) {
    await delay(40);
    const r = this.cur(), b = r.blocks.find((x) => x.slot === slot);
    if (!b) throw new Error('esse bloco não pode virar favorito');
    const old = key === null ? undefined : this.favs.find((f) => f.key === key);
    if (!old && this.favs.length >= 128) throw new Error('o pedal já tem 128 favoritos');
    const values = Object.fromEntries((r.params[slot] ?? []).map((p) => [p.name, p.value]));
    const f = { key: old?.key ?? this.nextFav++, name: name.trim().slice(0, 16), menu: b.menu, index: b.index, id: b.id,
                default: !!(old?.default && old.menu === b.menu && old.id === b.id), missing: false, values };
    this.favs = [...this.favs.filter((x) => x.key !== f.key), f];
    return this.favList();
  }

  async favoriteRename(key: number, name: string) {
    const f = this.favs.find((x) => x.key === key);
    if (f) f.name = name.trim().slice(0, 16);
    return this.favList();
  }

  async favoriteDefault(key: number, on: boolean) {
    const f = this.favs.find((x) => x.key === key);
    if (f) {
      if (on) for (const o of this.favs) if (o.menu === f.menu && o.id === f.id) o.default = false;
      f.default = on;
    }
    return this.favList();
  }

  async favoriteDelete(key: number) {
    const was = this.favs.find((x) => x.key === key);
    if (was) this.keep('favorite', key, was.name, () => { this.favs.push(was); });
    this.favs = this.favs.filter((x) => x.key !== key);
    return this.favList();
  }

  async favoriteApply(key: number, slot: number, cell: number) {
    const f = this.favs.find((x) => x.key === key);
    if (!f) throw new Error('esse favorito não está mais no pedal');
    let s = slot;
    if (s >= 0) await this.edit(EDIT.REPLACE, s, f.menu, f.index);
    else s = (await this.edit(EDIT.PLACE, cell, f.menu, f.index)).result;
    if (s < 0) throw new Error('o favorito não coube ali');
    for (const p of this.cur().params[s] ?? []) {
      const v = f.values[p.name];
      if (v !== undefined) await this.edit(EDIT.PARAM, s, p.k, 0, v);
    }
    return s;
  }

  // the block clipboard (protocol 19), like a favorite that is not kept
  private clip: { menu: number; index: number; id: number; values: Record<string, number> } | null = null;

  async blockCopy(slot: number) {
    await delay(20);
    const r = this.cur(), b = r.blocks.find((x) => x.slot === slot);
    if (!b) throw new Error('esse bloco não pode ser copiado');
    this.clip = { menu: b.menu, index: b.index, id: b.id,
                  values: Object.fromEntries((r.params[slot] ?? []).map((p) => [p.name, p.value])) };
    return { menu: b.menu, index: b.index, id: b.id };
  }

  async blockPaste(slot: number, cell: number) {
    const c = this.clip;
    if (!c) throw new Error('nenhum bloco copiado');
    let s = slot;
    if (s >= 0) await this.edit(EDIT.REPLACE, s, c.menu, c.index);
    else s = (await this.edit(EDIT.PLACE, cell, c.menu, c.index)).result;
    if (s < 0) throw new Error('o bloco copiado não coube ali');
    for (const p of this.cur().params[s] ?? []) {
      const v = c.values[p.name];
      if (v !== undefined) await this.edit(EDIT.PARAM, s, p.k, 0, v);
    }
    return s;
  }

  async favoriteExport(_keys: number[]): Promise<{ file: string; count: number } | null> { throw new Error(NO_FILES); }
  async favoriteImport(): Promise<{ file: string; added: number; favorites: Favorite[] } | null> {
    throw new Error(NO_FILES);
  }

  // ---------------------------------------------------------------- the effects screen
  private lib: FxLibrary = clone(FIX.fx?.library ?? { capacity: 1060864, used: 0, modules: [] });

  private async slowly(label: string, kb: number) {
    for (let k = 0; k <= kb; k += Math.max(1, Math.ceil(kb / 12))) {
      this.busy = { label, done: k, total: kb, unit: 'KB' };
      await delay(70);
    }
    this.busy = null;
  }

  async library() {
    await this.slowly('Lendo os efeitos', Math.ceil(this.lib.used / 1024));
    return clone(this.lib);
  }

  /** the demonstration's files: a package, two modules and one that is neither, and a package whose block has the id of
   *  one on the pedal */
  async pickModules(): Promise<ModulePick[] | null> {
    const picks = clone(FIX.fx?.picks ?? []);
    const first = picks.find((p) => !p.error);
    if (first) {
      Object.assign(first, {
        file: 'tremolo.wvfx', uid: 'waveod.tremolo', release: '1.2.0', fate: this.lib.modules.some((m) => m.id === first.id) ? 'same' : 'new',
        package: {
          author: 'waveod', license: 'MIT', description: { en: 'The classic volume pulse, in five shapes.', 'pt-BR': 'O pulso de volume clássico, em cinco formas.' },
          editor: { kinds: { web: 1 }, runs: true },
        },
      } satisfies Partial<ModulePick>);
    }
    const there = this.lib.modules.find((m) => m.name === 'Stereo Util');
    if (there) {
      picks.push({
        ...clone(there), name: 'Wide Room', uid: 'someone.wide-room', release: '1.0.0', path: 'C:/waveod/fx/wide_room.wvfx', file: 'wide_room.wvfx', error: '',
        fate: there.uid ? (there.uid === 'someone.wide-room' ? 'same' : 'other') : 'unknown',
        package: { author: 'Someone', license: '', description: {}, editor: null },
      });
    }
    this.fxPicks = clone(picks);
    return picks;
  }
  private fxPicks: ModulePick[] = [];

  async installModules(paths: string[]) {
    const add = this.fxPicks.filter((p) => p.path !== undefined && paths.includes(p.path) && !p.error) as unknown as FxModule[];
    for (const m of add) this.lib.modules = [...this.lib.modules.filter((x) => x.id !== m.id), clone(m)];
    this.lib.used = this.lib.modules.reduce((n, m) => n + m.size + 256, 0);
    await this.slowly('Gravando os efeitos', Math.ceil(this.lib.used / 1024));
    return clone(this.lib);
  }

  async removeModules(ids: number[]) {
    for (const m of this.lib.modules.filter((x) => ids.includes(x.id)))
      this.keep('module', m.id, m.name, () => { this.lib.modules.push(m); this.lib.used += m.size + 256; });
    this.lib.modules = this.lib.modules.filter((m) => !ids.includes(m.id));
    this.lib.used = this.lib.modules.length ? this.lib.modules.reduce((n, m) => n + m.size + 256, 0) : 0;
    await this.slowly('Gravando os efeitos', Math.ceil(this.lib.used / 1024));
    return clone(this.lib);
  }

  // ---------------------------------------------------------------- the community's library (wvlib)
  async wvlibList(q: string, menu: string): Promise<WvlibList> {
    if (this.wvlibOffline) throw new Error('O wvlib não respondeu. Confira a conexão.');
    await delay(180);
    const text = q.trim().toLowerCase();
    const items = WV_ITEMS.filter((x) => (!menu || x.menu === menu) && (!text
      || x.name.toLowerCase().includes(text) || x.author.handle.toLowerCase().includes(text)
      || x.author.name.toLowerCase().includes(text)));
    const menus: Record<string, number> = {};
    for (const x of WV_ITEMS) menus[x.menu] = (menus[x.menu] ?? 0) + 1;
    return { v: 1, total: items.length, menus, items: clone(items) };
  }

  async wvlibPreview(slug: string, file: string): Promise<ModulePick> {
    await delay(220);
    const x = WV_ITEMS.find((i) => i.slug === slug);
    const look = x?.menu === 'CLONE' ? 'CLN' : x?.menu;
    const menu = look ? MENUS.findIndex((m) => m.tag === look) : -1;
    if (!x || menu < 0) return { slug, file, error: 'a demonstração não tem esse efeito' };
    return {
      // 0x7F01: the demo's own id, away from the captured module ids (…0001 is the first of each menu)
      id: 0x57000000 | (menu << 16) | 0x7f01,
      name: x.name,
      menu,
      size: x.fileSize,
      params: [
        { name: 'Level', min: 0, max: 100, step: 1, default: 50, unit: '%.0f%%', options: [], knob: 0, sync: false },
        { name: 'Tone', min: 0, max: 100, step: 1, default: 50, unit: '%.0f%%', options: [], knob: 1, sync: false },
        { name: 'Mix', min: 0, max: 100, step: 1, default: 50, unit: '%.0f%%', options: [], knob: 2, sync: false },
      ],
      slug: x.slug,
      source: 'wvlib',
      file: file || x.fileName,
      error: '',
    };
  }

  async wvlibInstall(slug: string): Promise<{ library: FxLibrary; module: FxModule }> {
    const p = await this.wvlibPreview(slug, '');
    if (p.error || p.id === undefined || p.menu === undefined || p.size === undefined) {
      throw new Error(p.error || 'o módulo não tem descritor');
    }
    const module: FxModule = {
      id: p.id, hex: p.id.toString(16).toUpperCase().padStart(8, '0'), menu: p.menu,
      // a demonstração não lê um descritor: o menu dá a categoria
      name: p.name ?? '', category: MENUS[p.menu]?.name ?? '', flags: 0, state: 0, buffer: 0,
      size: p.size, params: p.params ?? [],
    };
    this.lib.modules = [...this.lib.modules.filter((m) => m.id !== module.id), clone(module)];
    this.lib.used = this.lib.modules.reduce((n, m) => n + m.size + 256, 0);
    // the params of a model no captured preset has: its block shows what the sheet announced
    (FIX.blockModels ??= {})[`${module.menu}:${module.id}`] = module.params.map((q, k) => ({
      k, knob: q.knob, synced: q.sync, scene: false, min: q.min, max: q.max, step: q.step, default: q.default,
      value: q.default, name: q.name, text: fxValue(q.unit, q.default), options: q.options,
    }));
    await this.slowly('Gravando os efeitos', Math.ceil(this.lib.used / 1024));
    return { library: clone(this.lib), module: clone(module) };
  }

  // ---------------------------------------------------------------- the control tables
  private ctlWritten = new Map<number, { table: CtlTable; mods: ModSettings[] | null }>();
  private ctlLive = new Map<number, { table: CtlTable; mods: ModSettings[] | null }>();   // the edited preset's
  private glob: CtlTable | null = FIX.ctl ? clone(FIX.ctl.global) : null;

  async controls(index: number, edited = false): Promise<ControlsData> {
    await delay(160);
    const at = this.places[index];
    const src = at && at.src >= 0 ? FIX.ctl?.presets[String(at.src)] : undefined;
    if (!src) throw new Error(at && at.src >= 0 ? 'A demonstração não tem os controles deste preset.' : 'Lugar vazio.');
    const off: ModSettings = { type: 'off', shape: 'sine', sync: 0, rate: 1, steps: 8, phase: 0, glide: 0, sens: 0,
                               attack: 10, release: 200, step: [0, 14, 28, 42, 57, 71, 85, 100, 0, 14, 28, 42, 57, 71, 85, 100] };
    const live = edited && index === this.index;
    const w = (live ? this.ctlLive.get(index) : undefined) ?? this.ctlWritten.get(index);
    return {
      ...clone(src), index, live, modified: live && !!this.cur().dirty, name: at.name, own: src.own || !!w,
      blocks: src.blocks.map((b) => ({ slot: b.slot, menu: b.menu, name: b.name, params: clone(FIX.ctl!.models[b.model]) })),
      table: clone(w?.table ?? src.table),
      mods: clone(w?.mods ?? (src.mods ?? [null, null, null, null]).map((m) => m ?? off)),
      bpm: FIX.details?.[String(at.src)]?.bpm ?? 120,
      global: clone(this.glob),
    };
  }

  async writeControls(index: number, table: CtlTable, mods: ModSettings[] | null) {
    await delay(500);
    if (table.links.length > 48) throw new Error('a tabela tem mais de 48 ligações');
    const before = this.ctlWritten.get(index);
    this.ctlWritten.set(index, { table: clone(table), mods: clone(mods ?? before?.mods ?? null) });
    const at = this.places[index];
    const d = at && at.src >= 0 ? FIX.details?.[String(at.src)] : undefined;
    if (d) {
      d.controls = true;
      if (mods) d.mods = mods.filter((m) => m.type !== 'off').length;
    }
    return table.links.length;
  }

  /** the edited preset's table, apart from the stored one until SAVE (a load drops it); the preset is modified */
  async liveControls(index: number, table: CtlTable, mods: ModSettings[] | null) {
    await delay(40);
    if (index !== this.index) throw new Error('not the preset that plays');
    const before = this.ctlLive.get(index) ?? this.ctlWritten.get(index);
    this.ctlLive.set(index, { table: clone(table), mods: clone(mods ?? before?.mods ?? null) });
    this.cur().dirty = true;
    this.gen++;
    return table.links.length;
  }

  async globalControls() {
    await delay(120);
    if (!this.glob) throw new Error('A demonstração não tem os controles globais.');
    return clone(this.glob);
  }

  async writeGlobalControls(table: CtlTable) {
    await delay(400);
    this.glob = clone({ ...table, links: table.links.filter((l) => l.action === 1 || l.action === 4 || l.action === 5) });
    return this.glob.links.length;
  }

  // ---------------------------------------------------------------- the NAM screen
  // the captured pedal had the original's 10 Clone slots: waveod's 23 more (src/fw/ir_store.h), empty
  private slots: CloneSlot[] = (() => {
    const s = clone(FIX.nam?.slots ?? []);
    for (let i = s.length; s.length && i < 33; i++)
      s.push({ slot: i, kind: 0, kind_text: '', named: false, name: `Clone ${i + 1}` });
    return s;
  })();
  private namPicks = 0;
  // the kind in the Studio's language, as webapp.py words it (protocol.CLONE_KINDS); the capture's own text is pt-BR
  private slotsOut() {
    const KINDS: MsgKey[] = ['py.empty', 'py.clone_original', 'py.clone_nam', 'py.clone_nam48', 'py.clone_broken',
                             'py.clone_long'];
    return clone(this.slots).map((s) => ({ ...s, kind_text: KINDS[s.kind] ? t(KINDS[s.kind]) : '?' }));
  }

  async clones() { await delay(40); return this.slotsOut(); }

  async pickNam(): Promise<NamFile | null> {
    const all = FIX.nam?.picks ?? [];
    if (!all.length) throw new Error(NO_FILES);
    return clone(all[this.namPicks++ % all.length]);
  }

  async writeNam(slot: number, path: string, name: string, native: boolean) {
    await delay(400);
    const f = (FIX.nam?.picks ?? []).find((x) => x.path === path);
    const r48 = !!f?.rate48 && !native;
    this.slots[slot] = { slot, kind: r48 ? 3 : 2, kind_text: '',
                         named: true, name: name.trim().slice(0, 16), sample_rate: f?.sample_rate ?? 48000,
                         loudness: f?.loudness ?? -18, crc: 0x5eed0000 + slot };
    return this.slotsOut();
  }

  async writeCloneFit(slot: number, _path: string, name: string) {
    await delay(1200);
    this.slots[slot] = { slot, kind: 1, kind_text: '', named: true, name: name.trim().slice(0, 16) };
    return this.slotsOut();
  }

  async writeCapture(slot: number, _path: string, name: string) {
    await delay(300);
    this.slots[slot] = { slot, kind: 5, kind_text: '', named: true, name: name.trim().slice(0, 16) };
    return this.slotsOut();
  }

  // ---------------------------------------------------------------- the firmware
  private updating = false;
  private afterUpdate = 0;
  private updates = 0;
  private cancelled = false;

  async pickFirmware() {
    if (!FIX.firmware) throw new Error(NO_FILES);
    return clone(FIX.firmware);
  }

  /** a firmware update played out: the reboot, the four sections in packets, the pedal back (or cancelled) */
  async updateFirmware(path: string): Promise<UpdateDone> {
    this.updating = true;
    this.cancelled = false;
    const t0 = Date.now();
    try {
      this.busy = { label: 'Reiniciando o pedal no modo de atualização', done: 0, total: 0, unit: 'pacotes', cancel: true };
      await delay(1200);
      const secs = FIX.firmware?.sections ?? [];
      const total = secs.reduce((n, s) => n + Math.ceil(s.size / 180), 0);
      let done = 0;
      for (const s of secs) {
        const n = Math.ceil(s.size / 180);
        for (let k = 0; k < n; k += 1200) {
          if (this.cancelled) throw new Error('cancelado');
          done = Math.min(total, done + Math.min(1200, n - k));
          this.busy = { label: `Gravando: ${s.name}`, done, total, unit: 'pacotes', cancel: true };
          await delay(90);
        }
      }
      this.updates++;
      return { seconds: (Date.now() - t0) / 1000, version: FIX.firmware?.version ?? '', log: 'C:/.../update.log' };
    } finally {
      this.busy = null;
      this.updating = false;
      this.afterUpdate = Date.now() + 3000;
      void path;
    }
  }

  async cancelUpdate() { this.cancelled = true; }

  // ---------------------------------------------------------------- newer versions: ?release=X.Y.Z plays one out
  async updateCheck(): Promise<Release> {
    const v = new URLSearchParams(location.search).get('release');
    if (!v) throw new Error('demonstração: sem acesso ao GitHub (?release=X.Y.Z simula uma versão nova)');
    const tag = `v${v}`;
    return {
      version: v, tag, name: `waveod ${tag}`, url: `https://github.com/zxmarcos/waveod/releases/tag/${tag}`,
      notes: 'Two fixes: noise on heavy presets and the screen going off while an expression pedal moves.\n\n'
        + '- A loud noise on heavy presets: from about 74 % on the DSP meter, the output read each block while it was\n'
        + '  still being written. The noise is gone.\n- Screen timeout: moving an expression pedal no longer turns the\n'
        + '  screen off and on.',
      published: '', assets: {}, platform: 'win32', firmware: true, studio: true,
    };
  }

  async updateDownloadFirmware(): Promise<FirmwareFile> {
    await delay(600);
    return this.pickFirmware();
  }

  async openUrl(url: string) { window.open(url, '_blank'); }

  // ---------------------------------------------------------------- user IRs
  private irSlots: IrSlot[] = (FIX.irs?.slots ?? []).map((x, i) => ({
    slot: i, name: x?.name ?? FIX.irs!.names[i], used: !!x, samples: x ? [...x.samples] : null }));

  async irs() { await delay(300); return clone(this.irSlots); }

  async pickIr(): Promise<IrFile | null> {
    if (!FIX.irs) throw new Error(NO_FILES);
    return this.irPreview(FIX.irs.pick.path, false);          // as webapp.pick_ir: at the file's own level
  }

  /** the demo's .wav at the factory cabs' level: its samples scaled (the conversion itself is irs.py's) */
  async irPreview(_path: string, normalize: boolean): Promise<IrFile> {
    const f = clone(FIX.irs!.pick);
    if (normalize === f.normalized) return f;
    const peak = Math.max(...f.samples.map(Math.abs));
    const g = normalize ? 0.988 / peak : 1 / Math.pow(10, f.gain_db / 20);
    return { ...f, normalized: normalize, gain_db: normalize ? 20 * Math.log10(g) : 0, samples: f.samples.map((v) => v * g) };
  }

  async writeIr(slot: number, path: string, name: string, normalize: boolean) {
    await delay(500);
    const f = await this.irPreview(path, normalize);
    this.irSlots[slot] = { slot, name: name.trim().slice(0, 16), used: true, samples: f.samples };
    return clone(this.irSlots);
  }

  async renameIr(slot: number, name: string) {
    await delay(100);
    this.irSlots[slot].name = name.trim().slice(0, 16);
    return this.irSlots.map((x) => x.name);
  }

  // ---------------------------------------------------------------- TONE3000 (simulated: a tone "picked" after a moment)
  private t3k: { kind: T3kKind; at: number; state: T3kState['state'] } | null = null;

  async t3kBegin(kind: T3kKind) {
    this.t3k = { kind, at: Date.now(), state: 'waiting' };
    return { window: true };
  }

  async t3kState(): Promise<T3kState> {
    const f = this.t3k;
    if (!f) return { state: 'idle' };
    const ms = Date.now() - f.at;
    if (f.state !== 'waiting' || ms < 1800) return { state: f.state };
    if (ms < 2600) return { state: 'loading' };
    const nam = f.kind === 'nam';
    return {
      state: 'tone',
      tone: {
        id: 1, title: nam ? 'Demo Plexi 1987 — Bright Channel' : 'Demo 4x12 Greenback Cab', description: '',
        gear: nam ? 'amp' : 'cab', format: f.kind, license: 'cc-by', url: 'https://www.tone3000.com/',
        image: '', sizes: nam ? ['standard'] : [], makes: [], creator: 'demo creator', username: 'demo',
        avatar: '', creator_url: 'https://www.tone3000.com/', verified: false,
      },
      models: nam
        ? ['Gain 3', 'Gain 5', 'Gain 7', 'Gain 10 + boost'].map((n, i) => ({ id: i + 1, name: n, size: 'standard', arch: 2 }))
        : ['SM57 cap edge', 'SM57 + R121 blend'].map((n, i) => ({ id: i + 1, name: n, size: '', arch: null })),
    };
  }

  async t3kCancel() { this.t3k = null; }
  async t3kShow() { /* no window here */ }

  async t3kFetch(modelId: number): Promise<NamFile | IrFile> {
    const f = this.t3k;
    const s = f && (await this.t3kState());
    if (!f || !s?.tone) throw new Error('no tone');
    await delay(700);
    const m = s.models!.find((x) => x.id === modelId)!;
    const file = f.kind === 'nam' ? await this.pickNam() : await this.pickIr();
    const source = { title: s.tone.title, creator: s.tone.creator, license: s.tone.license, url: s.tone.url, model: m.name };
    return { ...file!, name: m.name, source };
  }

  async t3kOpen(url: string) { window.open(url, '_blank'); }

  // ---------------------------------------------------------------- the GLOBAL screen (protocol 9)
  // the captured settings predate the pedal's language (protocol 9 setting 40): English, as a new pedal starts
  private sets: SettingsReply | null = FIX.settings
    ? { language: { value: 0, min: 0, max: 1, step: 1, ro: false }, ...clone(FIX.settings) } : null;
  private tmax: number | null = null;
  private tmin: number | null = null;

  // the global EQ's profiles (protocol 25): the EQ of the one playing is the settings' EQ
  private eqp = Array.from({ length: 10 }, (_, i) => ({ on: true, name: `EQ ${i + 1}`, eq: null as number[] | null }));

  async eqProfiles(op = 0, profile = 0, name?: string): Promise<EqProfiles | null> {
    await delay(40);
    const s = this.sets;
    if (!s) return null;
    const playing = (s.eq_profile as SettingsReply['eq'][number] | undefined)?.value ?? 0;
    if ((op === 1 || op === 2) && (profile < 0 || profile > 9)) throw new Error('o pedal recusou: perfil inexistente');
    if (op === 1) this.eqp[profile].name = profileName(name ?? '') || `EQ ${profile + 1}`;
    if (op === 2) this.eqp[profile].eq = s.eq.map((e) => e.value);
    return { playing, profiles: this.eqp.map((p, i) => ({ on: i === playing ? (s.eq_on as SettingsReply['eq'][number]).value === 1 : p.on, name: p.name })) };
  }

  async settings() {
    await delay(120);
    if (!this.sets) throw new Error('A demonstração não tem os ajustes globais.');
    this.sets.eq_profile ??= { value: 0, min: 0, max: 9, step: 1, ro: false };
    this.sets.eq_outs ??= { value: 3, min: 1, max: 7, step: 1, ro: false };
    // Volumes (protocol 25): as the pedal comes, L = R
    for (const n of ['vol_return', 'vol_out_l', 'vol_out_r', 'vol_send'])
      this.sets[n] ??= { value: 100, min: 0, max: 100, step: 1, ro: false };
    this.sets.master_out ??= { value: 4, min: 0, max: 4, step: 1, ro: false };
    // SISTEMA: a CPU warming slowly around 47 °C (model/sysmon.h; read only)
    const t = Math.round((46.5 + 1.2 * Math.sin(Date.now() / 40000) + 0.3 * Math.sin(Date.now() / 7000)) * 10) / 10;
    this.tmax = Math.max(this.tmax ?? t, t);
    this.tmin = Math.min(this.tmin ?? 41.8, t);
    const ro = (value: number) => ({ value, min: -40, max: 125, step: 0, ro: true });
    return { ...this.knobbed(clone(this.sets)), cpu_temp: ro(t), cpu_temp_max: ro(this.tmax), cpu_temp_min: ro(this.tmin) };
  }

  /** the outputs MASTER alone sets read as the knob's level (io_volume_level), here a knob at 70 */
  private knobbed(s: SettingsReply): SettingsReply {
    const out = (s.master_out as SettingsReply['eq'][number] | undefined)?.value;
    for (const n of ['vol_out_l', 'vol_out_r', 'vol_send']) {
      const e = s[n] as SettingsReply['eq'][number] | undefined;
      if (e && knobOnly(n, out)) e.value = DEMO_KNOB;
    }
    return s;
  }

  /** wv_settings_msgs.c's rules: in order, the first refused one stops (the ones before it stay) */
  async setSettings(changes: SettingChanges) {
    await delay(40);
    const s = this.sets!;
    for (const [name, v] of Object.entries(changes)) {
      if (name === 'eq') {
        for (const [k, x] of Object.entries(v as Record<number, number>)) {
          const e = s.eq[Number(k)];
          if (e) e.value = Math.min(e.max, Math.max(e.min, x));
        }
        continue;
      }
      const e = s[name] as SettingsReply['eq'][number] | undefined;
      const x = v as number;
      if (name === 'eq_profile' && e && x !== e.value && x >= 0 && x <= 9) {   // the playing one kept, the other plays
        this.eqp[e.value].eq = s.eq.map((q) => q.value);
        this.eqp[e.value].on = (s.eq_on as SettingsReply['eq'][number]).value === 1;
        const next = this.eqp[x];
        if (next.eq) next.eq.forEach((q, k) => { s.eq[k].value = q; });
        else s.eq.forEach((q, k) => { q.value = [0, 19, 0.71, 0, 20, 0.71, 0, 0, 100, 0.71, 0, 0, 500, 0.71, 0, 0, 1000, 0.71, 0, 0, 5000, 0.71, 0, 0, 20000, 0.71, 0, 0, 20001, 0.71, 50][k] ?? q.value; });
        (s.eq_on as SettingsReply['eq'][number]).value = next.on ? 1 : 0;
      }
      if (!e) throw new Error(`o pedal recusou ${name}: ajuste desconhecido`);
      if (e.ro || knobOnly(name, (s.master_out as SettingsReply['eq'][number] | undefined)?.value))
        throw new Error(`o pedal recusou ${name}: só se ajusta no pedal`);
      if (x < e.min - 0.5 || x > e.max + 0.5 || (name === 'tempo' && x > 0 && x < 40))
        throw new Error(`o pedal recusou ${name}: valor fora do que o pedal aceita`);
      e.value = Math.round(x);
    }
    return this.knobbed(clone(s));
  }

  // ---------------------------------------------------------------- flash dumps
  private dumpCancelled = false;

  /** a dump played out: KB by KB (fast), cancellable; the 8 MB summary from a real dump */
  async dumpFlash(kind: 'all' | 'boot'): Promise<DumpDone | null> {
    const total = kind === 'all' ? 8192 : 128;
    const label = kind === 'all' ? 'Copiando a flash inteira' : 'Copiando o bootloader';
    this.dumpCancelled = false;
    const t0 = Date.now();
    try {
      for (let done = 0; done <= total; done += kind === 'all' ? 128 : 8) {
        if (this.dumpCancelled) throw new Error('Cópia cancelada: nenhum arquivo foi gravado.');
        this.busy = { label, done, total, unit: 'KB', cancel: true, task: 'dump' };
        await delay(30);
      }
    } finally {
      this.busy = null;
    }
    return { file: kind === 'all' ? 'flash_full.bin' : 'bootloader.bin', size: total * 1024, seconds: (Date.now() - t0) / 1000,
             summary: kind === 'all' ? clone(FIX.flash ?? []) : null };
  }

  async pickDump(): Promise<DumpDone | null> {
    if (!FIX.flash) throw new Error(NO_FILES);
    return { file: 'flash_full.bin', size: 8 << 20, seconds: 0, summary: clone(FIX.flash) };
  }

  async cancelTask() { this.dumpCancelled = true; }

  // ---------------------------------------------------------------- the pedal screen
  async pedalInfo(): Promise<PedalInfo> {
    await delay(30);
    const own = this.places.filter((p) => p.place === 0 && p.origin !== 2).length;
    const original = this.places.filter((p) => p.place === 1 && p.origin !== 2).length;
    const i = FIX.info as unknown as PedalInfo;
    return { ...clone(i), name: 'Matribox II Pro', active: this.index, modified: !!this.rigs.get(this.index)?.dirty,
             own, original, vacant: 240 - own - original };
  }

  private lastLatency: Latency = { status: 0, status_text: 'sem medição', route: 0, runs: 0, total: 8, level_db: 0,
                                   min: 0, max: 0, mean: 0, match: 0, buffers: 128, rate: 44100, ms: 0 };
  private busy: Progress | null = null;

  async latency() { return clone(this.lastLatency); }

  /** what the real pedal measured (2026-11-21): 3.36 ms on a cable, +0.64 ms through the 01A preset */
  async measureLatency(route: number): Promise<Latency> {
    for (let k = 0; k <= 8; k++) {
      this.busy = { label: 'Medindo a latência', done: k, total: 8, unit: 'medidas' };
      await delay(220);
    }
    this.busy = null;
    const mean = route === 3 ? 28.2 : 148.2;
    this.lastLatency = { status: 2, status_text: 'ok', route, runs: 8, total: 8, level_db: route === 3 ? 0 : -18,
                         min: mean - 0.1, max: mean + 0.1, mean, match: 0.99, buffers: 128, rate: 44100,
                         ms: (mean * 1000) / 44100 };
    return clone(this.lastLatency);
  }

  // the Desempenho screen: made-up cycles of the size the pedal measures (amps ~100-200k, drives ~30k ...)
  private static COST = [9000, 26000, 14000, 34000, 150000, 52000, 61000, 12000, 30000, 24000, 70000, 125000, 6000, 3000, 3000, 2500];
  private jitter(seed: number) { const x = Math.sin(seed * 12.9898 + this.gen * 0.37) * 43758.5453; return x - Math.floor(x); }

  async perfProfile(): Promise<Profile> {
    await delay(40);
    const r = this.cur();
    const budget = (600e6 * 64) / 44100;
    const slots = r.order.map((s, k) => {
      const b = r.blocks.find((x) => x.slot === s)!;
      const base = (DemoBackend.COST[b.menu] ?? 20000) * (0.8 + 0.4 * ((b.id >>> 3) % 7) / 7) * (b.on ? 1 : 0.04);
      const mean = Math.round(base * (0.97 + 0.06 * this.jitter(k)));
      return { slot: s, menu: b.menu, id: b.id, blocks: 689, mean, max: Math.round(mean * (1.08 + 0.2 * this.jitter(k + 9))),
               last: Math.round(mean * (0.95 + 0.1 * this.jitter(k + 3))) };
    });
    const chain = slots.reduce((a, s) => a + s.mean, 0) + 1400 + 260 * slots.length;
    const sections = [3200, 900, 200, 1100, 600, chain, 400, 700, 0, 700, 300, 1800, 800, 2900, 9000];
    const total = sections.reduce((a, c) => a + c, 0);
    this.gen++;
    return { core_hz: 600e6, budget, block_ms: (total / 600e6) * 1000, worst_ms: (total * 1.12 / 600e6) * 1000, blocks: 689,
             slots, sections };
  }

  async pickBenchModule(): Promise<BenchModule | null> { throw new Error(NO_FILES); }
  async benchModule(): Promise<BenchModule> { throw new Error(NO_FILES); }
  async benchStamp(): Promise<number> { return 0; }

  async perfBench(target: BenchTarget, opts: BenchOpts): Promise<BenchResult> {
    if (target.kind !== 'catalog') throw new Error(NO_FILES);
    await delay(Math.min(2500, 300 + opts.blocks));
    const it = FIX.catalog[String(target.menu)]?.find((i) => i.index === target.index);
    const seed = (it?.id ?? target.menu * 977 + target.index) >>> 0;
    const base = (DemoBackend.COST[target.menu] ?? 20000) * (0.7 + 0.6 * ((seed >>> 2) % 11) / 11);
    const scale = opts.bypass ? 0.03 : opts.cold ? 1.35 : 1;
    const cycles = Array.from({ length: opts.blocks }, (_, k) =>
      Math.round(base * scale * (0.98 + 0.04 * this.jitter(k)) + (k % 97 === 0 ? base * 0.25 : 0)));
    const sorted = [...cycles].sort((a, b) => a - b);
    const at = (q: number) => sorted[Math.min(sorted.length - 1, Math.floor(q * sorted.length))];
    const crc = ((seed * 2654435761) >>> 0) ^ (opts.bypass ? 0x5bd1e995 : 0);
    return {
      status: 0, status_text: 'ok', load: Math.round(base * 0.6 + 40000), overhead: 12, blocks: opts.blocks,
      min: sorted[0], median: at(0.5), p99: at(0.99), max: sorted[sorted.length - 1],
      mean: cycles.reduce((a, c) => a + c, 0) / cycles.length, crc: (crc >>> 0).toString(16).padStart(8, '0'), peak: 0.41,
      pools: { code: 9000 + (seed % 9000), const: 2000 + (seed % 3000), state: 1500 + (seed % 4000), buffer: (seed % 3) * 32768 },
      core_hz: 600e6, budget: (600e6 * 64) / 44100, cold: opts.cold, bypass: opts.bypass, cycles, menu: target.menu, emu: false,
    };
  }

  async progress(): Promise<Progress | null> { return this.busy; }
  async exportPreset(): Promise<ExportDone | null> { throw new Error(NO_FILES); }
  async pickPreset(): Promise<PresetFile | null> { throw new Error(NO_FILES); }
  async importPreset() { throw new Error(NO_FILES); }
  async packPlan(): Promise<PackPlan> { throw new Error(NO_FILES); }
  async importPack(): Promise<{ items: PackItem[] }> { throw new Error(NO_FILES); }
  async backup(): Promise<BackupInfo | null> { throw new Error(NO_FILES); }
  async pickBackup(): Promise<BackupInfo | null> { throw new Error(NO_FILES); }
  async restore(): Promise<number> { throw new Error(NO_FILES); }

  async load(index: number) {
    await delay(60);
    this.rigs.delete(index);
    this.ctlLive.clear();                     // the edited preset's live controls go with its other edits
    this.index = index;
    this.gen++;
  }

  private order(r: Rig) {
    const path: number[] = [];
    const { mode, split, merge } = r.route;
    const end = mode === 2 ? 6 : merge;
    if (mode === 0) for (let c = 0; c < 12; c++) path.push(c);
    else {
      for (let c = 0; c < end; c++) path.push(c);
      for (let c = 6; c < 12; c++) path.push(c);
      for (let c = end; c < 6; c++) path.push(c);
    }
    r.order = path.map((c) => r.blocks.find((b) => b.cell === c)?.slot ?? -1).filter((s) => s >= 0);
  }

  async edit(op: number, a = 0, b = 0, c = 0, value = 0, text?: string): Promise<EditResult> {
    await delay(25);
    const r = this.cur();
    const sc = this.scenes(r);
    const blk = (s: number) => r.blocks.find((x) => x.slot === s);
    const dropSlot = (s: number) => { for (const key of Object.keys(sc.vals)) if (key.startsWith(`${s}:`)) delete sc.vals[key]; };
    let result = 0;
    let param: Param | undefined;
    const item = (menu: number, index: number) => this.menuItems(menu).find((i) => i.index === index);
    switch (op) {
      case EDIT.PARAM: {
        const p = r.params[a]?.find((x) => x.k === b);
        if (!p) { result = -21; break; }
        p.value = stepped(p, value);
        p.text = valueText(p, p.value);
        sc.vals[`${a}:${p.knob}`]?.splice(r.scene.active, 1, p.value);   // a scene parameter: the active scene's value
        param = clone(p);
        break;
      }
      case EDIT.ON: {
        const x = blk(a);
        if (!x) { result = -21; break; }
        x.on = b !== 0;
        const bit = 1 << a;      // while the scenes are in use, the active one's; else all four alike
        for (let n = 0; n < 4; n++)
          if (!r.scene.editing || n === r.scene.active) sc.on[n] = x.on ? sc.on[n] | bit : sc.on[n] & ~bit;
        break;
      }
      case EDIT.PLACE: {
        const it = item(b, c);
        const used = new Set(r.blocks.map((x) => x.slot));
        const slot = [...Array(12).keys()].find((s) => !used.has(s));
        if (!it || slot === undefined || r.blocks.some((x) => x.cell === a)) { result = -1; break; }
        const nb: Block = { slot, on: true, menu: b, index: c, id: it.id, cell: a, kind: it.kind, params: 0,
                            name: it.name, type: it.type };
        r.params[slot] = paramsOf(b, it.id);
        nb.params = r.params[slot].length;
        r.blocks.push(nb);
        sc.on = sc.on.map((m) => m | (1 << slot));      // a new block: on in every scene
        dropSlot(slot);
        result = slot;
        break;
      }
      case EDIT.MOVE: {
        const x = blk(a);
        if (!x || x.cell === b) { result = -1; break; }
        const other = r.blocks.find((y) => y.cell === b);
        if (other) other.cell = x.cell;
        x.cell = b;
        break;
      }
      case EDIT.INSERT: {
        const plan = routeInsert(r.route, r.blocks, a, b, c);
        if (plan.kind !== 'ok') { result = -1; break; }
        for (const x of r.blocks) x.cell = plan.cells.get(x.slot) ?? x.cell;
        break;
      }
      case EDIT.REMOVE: {
        r.blocks = r.blocks.filter((x) => x.slot !== a);
        delete r.params[a];
        sc.on = sc.on.map((m) => m & ~(1 << a));
        dropSlot(a);
        break;
      }
      case EDIT.REPLACE: {
        const x = blk(a), it = item(b, c);
        if (!x || !it) { result = -1; break; }
        Object.assign(x, { menu: b, index: c, id: it.id, kind: it.kind, name: it.name, type: it.type });
        r.params[a] = paramsOf(b, it.id);
        x.params = r.params[a].length;
        dropSlot(a);
        break;
      }
      case EDIT.ROUTE:
        r.route = { ...r.route, mode: a, split: Math.max(0, Math.min(5, b)), merge: Math.max(b + 1, Math.min(6, c)) };
        result = 1;
        break;
      case EDIT.JOINT: r.route.joints[a] = Math.max(0, Math.min(100, b)); break;
      case EDIT.SCENE: this.playScene(r, a); break;
      // the scene menu (protocol 10) and the scenes' blocks and values (protocol 24), as rig.c keeps them
      case EDIT.SCENE_PICK: this.playScene(r, a); r.scene.editing = true; break;
      case EDIT.SCENE_COPY: {
        if (a === b) { result = -21; break; }
        sc.on[b] = sc.on[a];
        for (const values of Object.values(sc.vals)) values[b] = values[a];
        if (b === r.scene.active) this.playScene(r, b);
        break;
      }
      case EDIT.SCENE_REVERT: r.scene.names[a] = `CENA ${a + 1}`; break;
      case EDIT.SCENE_NAME: r.scene.names[a] = (text ?? '').trim().toUpperCase().slice(0, 10) || `CENA ${a + 1}`; break;
      case EDIT.SCENE_PARAM: {
        const p = r.params[a]?.find((x) => x.k === b);
        if (!p) { result = -21; break; }
        p.scene = !p.scene;
        if (p.scene) sc.vals[`${a}:${p.knob}`] = [p.value, p.value, p.value, p.value];
        else delete sc.vals[`${a}:${p.knob}`];
        result = p.scene ? 1 : 0;
        break;
      }
      case EDIT.SCENE_FILL: {
        const act = r.scene.active;
        if (!blk(a)) { result = -21; break; }
        if (b < 0) {
          const on = (sc.on[act] >> a) & 1, before = [...sc.on];
          sc.on = sc.on.map((m) => (on ? m | (1 << a) : m & ~(1 << a)));
          result = sc.on.some((m, n) => m !== before[n]) ? 1 : 0;
        } else {
          const p = r.params[a]?.find((x) => x.k === b);
          const values = p && sc.vals[`${a}:${p.knob}`];
          if (!values) { result = -1; break; }
          result = values.some((v) => v !== values[act]) ? 1 : 0;
          values.fill(values[act]);
        }
        break;
      }
      case EDIT.VOLUME: r.volume = a; break;
      case EDIT.BPM: r.tempo = a; break;
      case EDIT.NAME: r.name = (text ?? '').slice(0, 17).trimEnd(); break;
      case EDIT.SAVE: {
        if (a < 0 || a >= 240) { result = -21; break; }
        const was = this.places[this.index];
        this.places[a] = { ...was, name: r.name, place: 0, origin: 0 };
        r.dirty = false;
        const live = this.ctlLive.get(this.index);
        if (live) this.ctlWritten.set(a, live);     // the live controls stored with the rest
        this.ctlLive.clear();
        if (a !== this.index) {
          this.rigs.delete(this.index);         // the old place keeps what it had stored
          this.places[this.index] = was;
          r.index = a;
          this.rigs.set(a, r);
          this.index = a;
        }
        this.gen++;
        return { result: 0, gen: this.gen };
      }
      default: result = -21;
    }
    if (op >= EDIT.SCENE_COPY && op <= EDIT.SCENE_PARAM && result >= 0) r.dirty = true;
    this.order(r);
    if (result >= 0 && op !== EDIT.SCENE) r.dirty = true;
    this.gen++;
    return { result, gen: this.gen, param };
  }

  // ------------------------------------------------------------------ re-amping: the loop kept here, its position
  // following the clock (nothing plays in the demonstration)
  private ra = { name: '', samples: new Float32Array(0), start: 0, end: 0, gain: 0, playing: false, at: 0, pos0: 0,
                 upload: null as null | { name: string; frames: number; parts: Float32Array[] } };

  private raPos() {
    const r = this.ra;
    if (!r.playing || r.end <= r.start) return r.pos0;
    const run = Math.floor(((performance.now() - r.at) / 1000) * 44100);
    return r.start + ((r.pos0 - r.start + run) % (r.end - r.start));
  }

  async reampState(): Promise<ReampState> {
    const r = this.ra, pos = this.raPos();
    const v = r.playing ? Math.abs(r.samples[pos] ?? 0) * 10 ** (r.gain / 20) : 0;
    const lufs = r.playing ? Math.round((this.loudAt(this.index) + 20 * Math.log10(Math.max(1, this.cur().volume) / 50) + Math.sin(performance.now() / 700)) * 10) / 10 : null;
    return { available: true, playing: r.playing, pos, level: Math.min(1, v * 1.6), error: '',
             out: { on: r.playing, short: lufs, momentary: lufs === null ? null : lufs + 1.2, peak: lufs === null ? null : lufs + 11, error: '' } };
  }

  async reampInfo(): Promise<ReampInfo> {
    const r = this.ra, n = r.samples.length, step = Math.max(1, Math.ceil(n / 800));
    const overview: [number, number][] = [];
    let peak = 0;
    for (let a = 0; a < n; a += step) {
      let lo = 0, hi = 0;
      for (let i = a; i < Math.min(n, a + step); i++) { lo = Math.min(lo, r.samples[i]); hi = Math.max(hi, r.samples[i]); }
      overview.push([lo, hi]);
      peak = Math.max(peak, hi, -lo);
    }
    return { ...(await this.reampState()), name: r.name, frames: n, rate: 44100, start: r.start, end: r.end,
             gain_db: r.gain, peak, overview };
  }

  async reampBegin(name: string, frames: number) { this.ra.upload = { name, frames, parts: [] }; }

  async reampChunk(data: string) {
    const bin = atob(data), u8 = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) u8[i] = bin.charCodeAt(i);
    this.ra.upload?.parts.push(new Float32Array(u8.buffer));
  }

  async reampEnd(): Promise<ReampInfo> {
    const u = this.ra.upload;
    if (!u) throw new Error('nothing sent');
    const x = new Float32Array(u.frames);
    let at = 0;
    for (const p of u.parts) { x.set(p.subarray(0, u.frames - at), at); at += p.length; }
    Object.assign(this.ra, { name: u.name, samples: x, start: 0, end: x.length, pos0: 0, upload: null });
    return this.reampInfo();
  }

  async reampPlay(on: boolean) {
    const r = this.ra;
    if (!r.samples.length) throw new Error('No sound loaded.');
    r.pos0 = this.raPos();
    r.playing = on;
    r.at = performance.now();
    return this.reampState();
  }

  async reampSeek(pos: number) {
    const r = this.ra;
    r.pos0 = Math.min(Math.max(pos, r.start), r.end - 1);
    r.at = performance.now();
    return this.reampState();
  }

  async reampRegion(start: number, end: number) {
    const r = this.ra, n = r.samples.length;
    r.start = Math.min(Math.max(0, start), Math.max(0, n - 4410));
    r.end = Math.min(Math.max(end, r.start + 4410), n);
    const pos = this.raPos();
    r.pos0 = pos >= r.start && pos < r.end ? pos : r.start;
    r.at = performance.now();
    return this.reampInfo();
  }

  async reampGain(db: number) {
    this.ra.gain = Math.min(12, Math.max(-30, db));
    return this.reampState();
  }

  // ---------------------------------------------------------------- preset volume levelling (made-up loudness)
  private levelUndoRec: { created: string; entries: { index: number; old: number; new: number }[] } | null = null;

  private rigAt(i: number) {
    const keep = this.index;
    this.index = i;
    const r = this.cur();
    this.index = keep;
    return r;
  }
  /** a preset's loudness at unity, the same every run: -24..-12 LUFS from its index, scaled by the loop's gain */
  private loudAt(i: number) {
    const x = Math.sin(i * 78.233 + 1.7) * 43758.5453;
    return -24 + 12 * (x - Math.floor(x)) + this.ra.gain;
  }

  async levelPlan(count: number) {
    const loop = Math.max(1, this.ra.end - this.ra.start) / 44100, window = Math.ceil(3 / loop - 1e-9) * loop;
    return { loop: Math.round(loop * 100) / 100, window: Math.round(window * 100) / 100,
             total: Math.round(count * (window + 2.8) * 10) / 10 };
  }

  async levelMeasure(indices: number[], discard: boolean) {
    if (!this.ra.samples.length) throw new Error('Open a sound in Reamp first.');
    if (this.rigs.get(this.index)?.dirty && !discard) throw new Error('The active preset has unsaved edits.');
    this.dumpCancelled = false;
    const rows = [];
    for (let k = 0; k < indices.length && !this.dumpCancelled; k++) {
      const i = indices[k], r = this.rigAt(i);
      this.busy = { label: `Measuring the volumes · ${labelOf(i)} ${r.name}`, done: k, total: indices.length, unit: 'presets',
                    cancel: true, task: 'level' };
      await delay(260);
      const silent = /swell/i.test(r.name);
      const lufs = silent || !r.volume ? null : this.loudAt(i) + 20 * Math.log10(r.volume / 50);
      rows.push({ index: i, label: labelOf(i), name: r.name, volume: r.volume,
                  lufs: lufs === null ? null : Math.round(lufs * 100) / 100, peak: lufs === null ? null : Math.round((lufs + 11) * 10) / 10 });
    }
    this.busy = null;
    const cancelled = rows.length < indices.length;
    this.dumpCancelled = false;
    return { rows, loop: 5, window: 5, cancelled };
  }

  async levelApply(changes: { index: number; volume: number }[], discard: boolean) {
    if (this.rigs.get(this.index)?.dirty && !discard) throw new Error('The active preset has unsaved edits.');
    const entries = changes.map((c) => ({ index: c.index, old: this.rigAt(c.index).volume, new: c.volume }))
                           .filter((e) => e.old !== e.new);
    this.levelUndoRec = { created: new Date().toISOString().slice(0, 19), entries };
    for (const e of entries) {
      const r = this.rigAt(e.index);
      r.volume = e.new;
      r.dirty = false;
    }
    return entries.length;
  }

  async levelUndoInfo() {
    const u = this.levelUndoRec;
    return u ? { created: u.created, count: u.entries.length } : null;
  }

  async levelUndo() {
    const u = this.levelUndoRec;
    if (!u) throw new Error('Nothing to undo.');
    let restored = 0, skipped = 0;
    for (const e of u.entries) {
      const r = this.rigAt(e.index);
      if (r.volume === e.new) { r.volume = e.old; restored++; } else skipped++;
    }
    this.levelUndoRec = null;
    return { restored, skipped };
  }
}
