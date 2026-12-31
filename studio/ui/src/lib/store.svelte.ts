// The interface's state: the edited preset as the pedal reports it, what is selected, and the edits on their way.
//
// The pedal is the truth: every edit goes to it and the next poll brings its preset back (its own changes too:
// a knob turned on the pedal shows here). Edits go one at a time, in order; a knob being dragged sends only its
// latest value once the previous one is answered.

import { connectBackend, errorText, type Backend } from './api';
import { loadEditors, type OwnEditor } from './editors';
import { i18n, t, tn, type Choice, type MsgKey, isText } from './i18n.svelte';
import { EDIT } from './types';
import type {
  BlockClip, CatalogItem, CtlTable, EditResult, Favorite, Hello, LinkStatus, ModSettings, PackChoice, PackPlan, Param, PresetDetail, PresetEntry,
  NativeBlock, Progress, Rig,
} from './types';
import { stepped, valueText } from './format';
import { DST, RP, SRC, movesTo, plainEnds, routeInsert, viewOf, type RouteShape } from './route';
import type { JointName } from './wires';

export type Selection =
  | { kind: 'block'; slot: number }
  | { kind: 'cell'; cell: number }
  | { kind: 'joint'; which: JointName }
  | { kind: 'end'; row: number; out: boolean }      // a row's source or destination (lanes)
  | null;

export type Screen = 'grid' | 'presets' | 'drums' | 'pedal' | 'effects' | 'nam' | 'global' | 'irs' | 'perf';

/** a question in the middle of the window; the answer is the id of the action chosen, null for none */
export interface DialogSpec {
  title: string;
  text: string;
  actions: { id: string; label: string; kind?: 'primary' | 'danger' }[];
  input?: { value: string; max: number };     // a line to type (askText); Enter = the primary action
  list?: { text: string; warn?: boolean }[];   // lines under the text (an original preset's blocks)
}

const POLL_MS = 450;
const LINK_MS = 1500, SEARCH_MS = 700;      // the connection asked: while connected; while waiting for the pedal
/** the menus of the chain's own links (src/fw/library.h: MENU_LOOP, MENU_SND, MENU_RTN) */
const LINK_MENUS = new Set([12, 13, 14]);
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
/** the sizes a block's own editor is shown at: times the pedal's screen (480 pixels wide) */
export const EDITOR_SIZES = [1, 1.25, 1.5, 2];

/** nothing stored there: an empty place, or one of the original's that the factory left empty */
export const isVacant = (p: PresetEntry | undefined) => !p || p.place === 2 || p.origin === 2;

/** one block of an original preset (.prst) as the import dialog lists it (waveod_studio/native.py survey) */
export function nativeLine(b: NativeBlock): { text: string; warn: boolean } {
  const id = '0x' + b.id.toString(16).toUpperCase().padStart(8, '0');
  const where = b.position < 0 ? t('store.native_off_chain') : '';
  const what = b.status === 'exact'
    ? (b.note === 'clone' ? t('store.native_clone', { name: b.name })
      : b.note === 'ir' ? t('store.native_ir', { name: b.name }) : b.name)
    : t(('store.native_' + b.status) as MsgKey, { id, name: b.name });
  return { text: `${b.menu} · ${what}${where}`, warn: b.status !== 'exact' };
}

/** whether the routing has this diamond now */
function jointShown(r: Rig, which: JointName) {
  if (!r.lanes) return which === 'split' ? r.route.mode !== 0 : which === 'merge' && r.route.mode === 1;
  const e = r.lanes.row[which.endsWith('3') ? 2 : 1];
  return which.startsWith('split') ? e.src === SRC.SPLIT : e.dst === DST.MERGE;
}

/** a preset volume (EDIT.VOLUME) or BPM (EDIT.BPM) shown in r before the pedal says so */
function showLevel(r: Rig, op: number, v: number) {
  if (op === EDIT.VOLUME) {
    r.volume = v;
  } else {
    r.bpm = v;
    if (!r.global_tempo) r.tempo = v;       // the effects follow it unless the global tempo is on
  }
}

class Studio {
  screen = $state<Screen>('grid');
  fxSource = $state<'pedal' | 'wvlib'>('pedal');   // Efeitos: the pedal's own library or the community's
  hello = $state<Hello | null>(null);
  rig = $state<Rig | null>(null);
  params = $state<Param[]>([]);
  selection = $state<Selection>(null);
  presets = $state<PresetEntry[]>([]);
  catalogs = $state<Record<number, CatalogItem[]>>({});
  browseMenu = $state(3);
  rail = $state(false);               // the chain screen's list of presets at the left: hidden until shown (kept in the preferences)
  toast = $state<{ text: string; kind: 'info' | 'error'; at: number; action?: { label: string; run: () => void } } | null>(null);
  dragging = $state(false);           // a knob is held: the poll leaves the parameters alone
  editorSize = $state(1.25);          // a block's own editor: times the pedal's screen (EDITOR_SIZES), kept
  editorView = $state<'studio' | 'pedal'>('studio');      // ... of a block that has both: the Studio's or the pedal's, kept
  ownEditors = $state.raw<OwnEditor[]>([]);               // the editors beside the ones the Studio carries (lib/editors.ts)
  // the presets screen
  picked = $state<number | null>(null);                   // the preset shown in the details
  details = $state<Record<number, PresetDetail>>({});     // stored presets read so far
  placing = $state<{ op: 'move' | 'copy'; src: number } | null>(null);   // "Mover para…": waiting for a place
  renaming = $state(false);                               // the details' name is being edited
  comparing = $state<number | null>(null);                // the preset being compared with another (CompareSheet)
  progress = $state<Progress | null>(null);               // a long task (backup, restore)
  dialog = $state<(DialogSpec & { answer: (id: string | null) => void }) | null>(null);
  private prefetching = false;
  private epoch = 0;                  // bumped by every change of stored presets: older reads are dropped

  link = $state<LinkStatus | null>(null);                 // the connection (webapp.Api.status)
  private loadedFor = $state(0);      // the connection whose data are on screen (LinkStatus.connections)
  private connecting = false;
  private polling = false;

  private backend: Backend | null = null;
  private queue: Promise<unknown> = Promise.resolve();
  private pending = 0;
  private ownGen = -1;
  private paramsFor = -1;
  private sending = new Map<string, number>();   // "slot/k" -> the latest value not yet sent
  private levels = new Map<number, number>();    // EDIT.VOLUME / EDIT.BPM -> the latest value not yet sent

  get selectedBlock() {
    const s = this.selection;
    return s?.kind === 'block' ? this.rig?.blocks.find((b) => b.slot === s.slot) ?? null : null;
  }

  /** the window opened: follow the connection for good (the pedal may come, go and come back) */
  async start() {
    try {
      this.backend = await connectBackend();
    } catch (e) {
      this.say(errorText(e), 'error');
      throw e;
    }
    const b = this.backend;
    const prefs = await b.prefs().catch(() => ({} as Record<string, unknown>));
    i18n.persist = (choice, lang) => {
      void b.setPrefs({ language: choice }).catch(() => {});
      void b.setLanguage(lang).catch(() => {});
    };
    i18n.set(typeof prefs.language === 'string' ? (prefs.language as Choice) : 'system');
    this.rail = prefs.presetRail === true;
    if (EDITOR_SIZES.includes(prefs.editorSize as number)) this.editorSize = prefs.editorSize as number;
    if (prefs.editorView === 'pedal') this.editorView = 'pedal';
    this.reloadEditors();
    void this.watchLink();
  }

  /** the editors beside the Studio's own, read again (a package installed or removed one) */
  reloadEditors() {
    if (this.backend) void loadEditors(this.backend).then((list) => (this.ownEditors = list));
  }

  /** a block with both editors shows this one from now on */
  setEditorView(view: 'studio' | 'pedal') {
    this.editorView = view;
    void this.backend?.setPrefs({ editorView: view }).catch(() => {});
  }

  /** a block's own editor (BlockEditor.svelte) at this many times the pedal's screen, from now on */
  setEditorSize(size: number) {
    this.editorSize = size;
    void this.backend?.setPrefs({ editorSize: size }).catch(() => {});
  }

  /** the chain screen's list of presets shown or not, from now on */
  showRail(on: boolean) {
    this.rail = on;
    void this.backend?.setPrefs({ presetRail: on }).catch(() => {});
  }

  get online() { return this.link?.phase === 'connected'; }
  /** connected at least once in this window: the screens stay, dimmed, while the pedal is away */
  get everConnected() { return this.loadedFor > 0; }

  /** where the connection stands, asked again and again (it never waits for the pedal) */
  private async watchLink() {
    for (;;) {
      await this.checkLink();
      await sleep(this.online ? LINK_MS : SEARCH_MS);
    }
  }

  private async checkLink() {
    let s: LinkStatus;
    try {
      s = await this.backend!.status();
    } catch {
      return;
    }
    const wasOnline = this.online;
    this.link = s;
    if (s.phase === 'connected' && s.connections !== this.loadedFor && !this.connecting) {
      this.connecting = true;
      try {
        await this.connected(this.loadedFor > 0);
        this.loadedFor = s.connections;
      } catch (e) {
        this.say(errorText(e), 'error');
      } finally {
        this.connecting = false;
      }
    } else if (wasOnline && s.phase !== 'connected') {
      this.dialog?.answer(null);
      this.dragging = false;
    }
  }

  /** a pedal (again): everything read from it anew */
  private async connected(again: boolean) {
    const s = this.link!;
    this.hello = { connected: true, transport: s.transport, name: s.name, version: s.version, protocol: s.protocol };
    if (again) {                        // it may have changed while away (another firmware, the pedal's own edits)
      this.details = {};
      this.catalogs = {};
      this.selection = null;
      this.params = [];
      this.paramsFor = -1;
      this.rig = null;
    }
    await this.refresh(true);
    this.presets = await this.backend!.presets();
    if (this.screen === 'presets') this.show('presets');    // opened before the list came: read it now
    void this.loadCatalogs();
    void this.loadFavorites();
    if (!this.polling) {
      this.polling = true;
      this.poll();
    }
    if (again) this.say(t('store.reconnected'));
    else this.demoSetup();
  }

  /** the demonstration takes ?preset=N&select=SLOT&route=MODE&screen=…&pick=N&joint=NAME&lanes=JSON&end=ROW(i|o)
   *  (design reviews, screenshots) */
  private async demoSetup() {
    try {
      const q = new URLSearchParams(location.search);
      if (this.hello?.transport === 'demonstração') {
        const sc = q.get('screen');
        if (sc === 'wvlib') { this.fxSource = 'wvlib'; this.show('effects'); }
        else if (sc === 'presets' || sc === 'drums' || sc === 'pedal' || sc === 'effects' || sc === 'nam' || sc === 'global' || sc === 'irs' || sc === 'perf') this.show(sc);
        if (q.has('pick')) this.pick(Number(q.get('pick')));
        if (q.has('preset')) await this.load(Number(q.get('preset')));
        if (q.has('route')) await this.route(Number(q.get('route')));
        if (q.has('select')) await this.select({ kind: 'block', slot: Number(q.get('select')) });
        // lanes: a rig's { route, lanes } as the pedal answers it (JSON), drawn over the demonstration's preset
        if (q.has('lanes') && this.rig) Object.assign(this.rig, JSON.parse(q.get('lanes')!));
        const j = q.get('joint');
        if (j === 'split' || j === 'merge' || j === 'split3' || j === 'merge3') this.selection = { kind: 'joint', which: j };
        if (q.has('end')) this.selection = { kind: 'end', row: Number(q.get('end')![0]), out: q.get('end')![1] === 'o' };
      }
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  private async loadCatalogs() {
    for (const m of [this.browseMenu, 4, 5, 8, 9, 10, 0, 1, 2, 6, 7, 11, 12, 13, 14, 15]) await this.ensureCatalog(m);
  }

  /** a menu's models, read once */
  async ensureCatalog(menu: number) {
    if (this.catalogs[menu] || !this.backend) return;
    try {
      const items = await this.run(() => this.backend!.catalog(menu));
      this.catalogs = { ...this.catalogs, [menu]: items };
    } catch { /* shown as still reading; the next selection tries again */ }
  }

  /** menus whose items changed on the pedal (an IR or a capture written or renamed, the module library replaced;
   *  all of them when not given) read again, the old list shown until the new one comes; then the chain, whose
   *  blocks may carry the names that changed */
  async reloadCatalogs(menus: number[] = [...Array(16).keys()]) {
    if (!this.backend) return;
    for (const m of menus) {
      try {
        const items = await this.run(() => this.backend!.catalog(m));
        this.catalogs = { ...this.catalogs, [m]: items };
      } catch { /* the old list stays */ }
    }
    try { await this.refresh(true); } catch { /* shown when an edit fails */ }
  }

  /** the progress box's Cancelar: a flash dump stops at once (nothing is lost); a firmware update is asked
   *  about first, then the backend stops at the next packet */
  async cancelLong() {
    if (this.progress?.task === 'dump' || this.progress?.task === 'level') {
      await this.backend?.cancelTask();
      return;
    }
    if (this.progress?.task === 'send') {     // nothing is written yet and the pedal plays on: no question
      await this.backend?.cancelUpdate();
      return;
    }
    const id = await this.ask({
      title: t('store.cancel_update_title'),
      text: t('store.cancel_update_text'),
      actions: [{ id: 'go', label: t('store.cancel_update_go'), kind: 'danger' }, { id: 'no', label: t('store.cancel_update_keep') }],
    });
    if (id === 'go') await this.backend?.cancelUpdate();
  }

  /** look for the pedal now (the waiting screen's button) */
  async retryLink() {
    await this.backend?.retry();
    await sleep(250);
    await this.checkLink();
  }

  private poll() {
    setTimeout(async () => {
      if (this.pending === 0 && !document.hidden && this.online && !this.connecting) {
        try { await this.refresh(false); } catch { /* shown when an edit fails */ }
      }
      this.poll();
    }, POLL_MS);
  }

  /** the preset again; the selected block's parameters when something else changed them */
  private async refresh(force: boolean) {
    if (!this.backend) return;
    const before = this.rig;
    const r = await this.run(() => this.backend!.rig());
    if (!force && before && r.gen === before.gen && r.loads === before.loads) return;
    const loaded = !before || r.loads !== before.loads || r.index !== before.index;
    if (loaded) this.levels.clear();
    for (const [op, v] of this.levels) showLevel(r, op, v);   // still on its way: what the user set stays
    this.rig = r;
    const sel = this.selection;
    if (sel?.kind === 'block' && !r.blocks.some((b) => b.slot === sel.slot)) this.selection = null;
    if (sel?.kind === 'end' && (!r.lanes || sel.row >= r.lanes.rows)) this.selection = null;
    if (sel?.kind === 'joint' && !jointShown(r, sel.which)) this.selection = null;
    if (loaded) {
      this.selection = null;
      this.params = [];
      this.paramsFor = -1;
      if (before) this.presets = await this.run(() => this.backend!.presets());
    }
    if (before && before.dirty && !r.dirty && r.index === before.index) this.forget([r.index]);   // saved on the pedal
    const blk = this.selectedBlock;
    if (blk && !this.dragging && (force || loaded || r.gen !== this.ownGen || this.paramsFor !== blk.slot))
      await this.fetchParams(blk.slot);
  }

  private async fetchParams(slot: number) {
    const ps = await this.run(() => this.backend!.block(slot));
    if (this.selectedBlock?.slot === slot) {
      this.params = ps;
      this.paramsFor = slot;
    }
  }

  /** a call to the pedal from another screen's store, in the same queue as every other */
  call<T>(fn: (b: Backend) => Promise<T>): Promise<T> {
    if (!this.backend) return Promise.reject(new Error(t('store.not_connected')));
    const b = this.backend;
    return this.run(() => fn(b));
  }

  /** a call that does not go to the pedal's port (re-amping: the computer's audio), never queued behind one */
  direct<T>(fn: (b: Backend) => Promise<T>): Promise<T> {
    if (!this.backend) return Promise.reject(new Error(t('store.not_connected')));
    return fn(this.backend);
  }

  /** a long call from another screen's store, with the pedal's progress shown over the window */
  callLong<T>(label: string, fn: (b: Backend) => Promise<T>): Promise<T> {
    if (!this.backend) return Promise.reject(new Error(t('store.not_connected')));
    const b = this.backend;
    return this.withProgress(label, () => fn(b));
  }

  /** calls to the pedal one at a time */
  private run<T>(fn: () => Promise<T>): Promise<T> {
    this.pending++;
    const p = this.queue.then(fn, fn);
    this.queue = p.catch(() => undefined);
    return p.finally(() => this.pending--);
  }

  private async edit(op: number, a = 0, b = 0, c = 0, v = 0, quiet = false, text?: string) {
    if (!this.backend) return null;
    try {
      const r = await this.run(() => this.backend!.edit(op, a, b, c, v, text));
      this.ownGen = r.gen;
      if (r.result < 0 && !quiet) this.say(t(EDIT_ERRORS[op] ?? 'store.edit_refused'), 'error');
      return r;
    } catch (e) {
      this.say(errorText(e), 'error');
      return null;
    }
  }

  say(text: string, kind: 'info' | 'error' = 'info', action?: { label: string; run: () => void }) {
    if (kind === 'error' && (!this.online || ['py.pedal_disconnected', 'py.pedal_gone', 'py.link_lost'].some((k) => isText(k as MsgKey, text)))) {
      void this.checkLink();            // the waiting screen says what happened; no toast for each failed call
      return;
    }
    this.toast = { text, kind, at: Date.now(), action };
  }

  // ---------------------------------------------------------------- selection
  async select(sel: Selection) {
    this.selection = sel;
    if (sel?.kind === 'block') {
      const blk = this.selectedBlock;
      if (blk) {
        this.browseMenu = blk.menu;
        void this.ensureCatalog(blk.menu);
        if (this.paramsFor !== blk.slot) this.params = [];
        await this.fetchParams(blk.slot);
      }
    }
  }

  // ---------------------------------------------------------------- edits
  /** a knob moved: shown at once, sent coalesced */
  setParam(k: number, value: number) {
    const blk = this.selectedBlock;
    const p = this.params.find((x) => x.k === k);
    if (!blk || !p) return;
    const v = stepped(p, value);
    if (v === p.value) return;
    p.value = v;
    p.text = valueText(p, v);
    const key = `${blk.slot}/${k}`;
    const inFlight = this.sending.has(key);
    this.sending.set(key, v);
    if (!inFlight) void this.flushParam(blk.slot, k, key);
  }

  private async flushParam(slot: number, k: number, key: string) {
    while (this.sending.has(key)) {
      const v = this.sending.get(key)!;
      const r = await this.edit(EDIT.PARAM, slot, k, 0, v);
      if (r?.result === 1) this.say(t('store.scene_full'));      // no room for a value per scene: it is every scene's
      if (this.sending.get(key) === v) this.sending.delete(key);
      const p = this.params.find((x) => x.k === k);
      if (r?.param && p && this.paramsFor === slot && !this.sending.has(key)) Object.assign(p, r.param);
    }
  }

  /** the preset volume (0..100, 50 = unity) and its own BPM (40..300), as the pedal's VOL / BPM: shown at once,
   *  sent coalesced */
  setVolume(v: number) { this.setLevel(EDIT.VOLUME, Math.min(100, Math.max(0, Math.round(v)))); }
  setBpm(v: number) { this.setLevel(EDIT.BPM, Math.min(300, Math.max(40, Math.round(v)))); }
  /** protocol 34: the preset's clock boost */
  async setBoost(on: boolean) {
    await this.edit(EDIT.BOOST, on ? 1 : 0);
    await this.refresh(true);
  }
  /** the preset's own BPM (older pedals send only the tempo the effects follow) */
  get presetBpm() { return this.rig ? this.rig.bpm ?? this.rig.tempo : 0; }

  private setLevel(op: number, v: number) {
    const r = this.rig;
    if (!r || (op === EDIT.VOLUME ? r.volume : this.presetBpm) === v) return;
    showLevel(r, op, v);
    r.dirty = true;
    const inFlight = this.levels.has(op);
    this.levels.set(op, v);
    if (!inFlight) void this.flushLevel(op);
  }

  private async flushLevel(op: number) {
    while (this.levels.has(op)) {
      const v = this.levels.get(op)!;
      const r = await this.edit(op, v);
      if (this.levels.get(op) === v || !r) this.levels.delete(op);
    }
  }

  resetParam(k: number) {
    const p = this.params.find((x) => x.k === k);
    if (p) this.setParam(k, p.default);
  }

  async toggle(slot: number) {
    const blk = this.rig?.blocks.find((b) => b.slot === slot);
    if (!blk) return;
    blk.on = !blk.on;                       // shown at once; the poll confirms it
    await this.edit(EDIT.ON, slot, blk.on ? 1 : 0);
    await this.refresh(true);
  }

  async remove(slot: number) {
    await this.edit(EDIT.REMOVE, slot);
    this.selection = null;
    await this.refresh(true);
  }

  async move(slot: number, cell: number) {
    const blk = this.rig?.blocks.find((b) => b.slot === slot);
    if (!blk || blk.cell === cell) return;
    const other = this.rig!.blocks.find((b) => b.cell === cell);
    if (other) other.cell = blk.cell;
    blk.cell = cell;
    await this.edit(EDIT.MOVE, slot, cell);
    await this.refresh(true);
  }

  /** EDIT_INSERT in one go (protocol 16; the demonstration has it too) */
  get canInsert() { return (this.hello?.protocol ?? 0) >= 16 || this.link?.transport === 'demonstração'; }

  /** a block dropped into the gap at position `at` of a lane: it goes there, the lane's blocks moving along it
   *  (lib/route.ts routeInsert, the pedal's route_insert); shown at once, then the pedal's answer */
  async insert(slot: number, lane: number, at: number) {
    const r = this.rig;
    if (!r) return;
    const plan = routeInsert(this.shape!, r.blocks, slot, lane, at);
    if (plan.kind !== 'ok') return;
    const moves = this.canInsert ? null : movesTo(r.blocks, plan.cells);
    if (!this.canInsert && !moves) return;
    for (const b of r.blocks) b.cell = plan.cells.get(b.slot) ?? b.cell;
    if (moves) {                            // an older pedal: moves into empty cells, one at a time
      for (const [s, c] of moves) await this.edit(EDIT.MOVE, s, c);
    } else {
      await this.edit(EDIT.INSERT, slot, lane, at);
    }
    await this.refresh(true);
  }

  // ---------------------------------------------------------------- favorites (protocol 17)
  favorites = $state<Favorite[]>([]);

  /** the pedal keeps favorites (protocol 17; the demonstration too) */
  get canFavorites() { return (this.hello?.protocol ?? 0) >= 17 || this.link?.transport === 'demonstração'; }

  async loadFavorites() {
    if (!this.backend || !this.canFavorites) {
      this.favorites = [];
      return;
    }
    try { this.favorites = await this.run(() => this.backend!.favorites()); } catch { /* the list stays */ }
  }

  /** a favorite's model as the catalog names it ('' while unread) */
  favoriteModel(f: Favorite) {
    return this.catalogs[f.menu]?.find((i) => i.id === f.id)?.name ?? '';
  }

  private async favCall(fn: (b: Backend) => Promise<Favorite[]>, done?: string) {
    try {
      this.favorites = await this.run(() => fn(this.backend!));
      if (done) this.say(done);
      return true;
    } catch (e) {
      this.say(errorText(e), 'error');
      return false;
    }
  }

  /** another favorite already has `name`: asked whether to replace it; its key, null for none, undefined = no */
  private async clashing(name: string, self: number | null) {
    const other = this.favorites.find((f) => f.name === name && f.key !== self);
    if (!other) return null;
    const id = await this.ask({
      title: t('fav.exists_title', { name }), text: t('fav.exists_text'),
      actions: [{ id: 'replace', label: t('fav.replace'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    return id === 'replace' ? other.key : undefined;
  }

  /** the block in `slot` saved as a favorite, under a name asked for */
  async saveFavorite(slot: number) {
    const blk = this.rig?.blocks.find((b) => b.slot === slot);
    if (!blk || !this.canFavorites) return;
    const got = await this.askText({
      title: t('fav.save_title'), text: t('fav.save_text', { name: blk.name }),
      input: { value: blk.name.slice(0, 16), max: 16 },
      actions: [{ id: 'save', label: t('fav.save'), kind: 'primary' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (got?.id !== 'save' || !got.value) return;
    const key = await this.clashing(got.value, null);
    if (key === undefined) return;
    await this.favCall((b) => b.favoriteSave(slot, got.value, key), t('fav.saved', { name: got.value }));
  }

  /** a favorite into the selected block, the selected (or given) empty cell, or the first empty one */
  async applyFavorite(key: number, slot?: number, cell?: number) {
    const sel = this.selection;
    let s = slot ?? (sel?.kind === 'block' && cell === undefined ? sel.slot : -1);
    const c = s >= 0 ? -1 : await this.freeCell(cell);
    if (s < 0 && c < 0) {
      this.say(t('store.chain_full'), 'error');
      return;
    }
    try {
      s = await this.run(() => this.backend!.favoriteApply(key, s, c));
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    await this.refresh(true);
    await this.select({ kind: 'block', slot: s });
  }

  async renameFavorite(key: number) {
    const f = this.favorites.find((x) => x.key === key);
    if (!f) return;
    const got = await this.askText({
      title: t('fav.rename_title'), text: t('fav.rename_text', { name: f.name }), input: { value: f.name, max: 16 },
      actions: [{ id: 'save', label: t('fav.rename'), kind: 'primary' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (got?.id !== 'save' || !got.value || got.value === f.name) return;
    const other = await this.clashing(got.value, key);
    if (other === undefined) return;
    if (!(await this.favCall((b) => b.favoriteRename(key, got.value)))) return;
    if (other !== null) await this.favCall((b) => b.favoriteDelete(other));
  }

  async toggleFavoriteDefault(key: number) {
    const f = this.favorites.find((x) => x.key === key);
    if (!f) return;
    await this.favCall((b) => b.favoriteDefault(key, !f.default),
                       t(f.default ? 'fav.default_off' : 'fav.default_on', { name: f.name }));
  }

  async deleteFavorite(key: number) {
    const f = this.favorites.find((x) => x.key === key);
    if (!f) return;
    const id = await this.ask({
      title: t('fav.delete_title', { name: f.name }), text: t('fav.delete_text'),
      actions: [{ id: 'go', label: t('common.remove'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id === 'go') await this.favCall((b) => b.favoriteDelete(key), t('fav.deleted', { name: f.name }));
  }

  async exportFavorites(keys: number[]) {
    try {
      const r = await this.run(() => this.backend!.favoriteExport(keys));
      if (r) this.say(tn('fav.exported', r.count, { file: r.file }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  async importFavorites() {
    try {
      const r = await this.run(() => this.backend!.favoriteImport());
      if (!r) return;
      this.favorites = r.favorites;
      this.say(tn('fav.imported', r.added, { file: r.file }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  // ---------------------------------------------------------------- the block clipboard (protocol 19)
  blockClip = $state<BlockClip | null>(null);

  /** the pedal copies and pastes a block itself (protocol 19; the demonstration too) */
  get canClipboard() { return (this.hello?.protocol ?? 0) >= 19 || this.link?.transport === 'demonstração'; }

  /** the block in `slot` (the selected one by default) onto the clipboard: its model and values as the pedal has
   *  them now. It stays there across presets, so a block goes from one preset to another. */
  async copyBlock(slot?: number) {
    const s = slot ?? (this.selection?.kind === 'block' ? this.selection.slot : -1);
    const blk = this.rig?.blocks.find((b) => b.slot === s);
    if (!blk || !this.canClipboard) return;
    if (blk.kind === 'missing') {
      this.say(t('store.clip_missing', { name: blk.name }), 'error');
      return;
    }
    try {
      const m = await this.run(() => this.backend!.blockCopy(blk.slot));
      this.blockClip = { ...m, name: blk.name };
      this.say(t('store.clip_copied', { name: blk.name }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  /** the clipboard's block over the selected (or given) block, else into the selected (or given) empty cell, else
   *  into the first empty one; the pedal finds the model by its id and keeps the values the block's own */
  async pasteBlock(slot?: number, cell?: number) {
    const clip = this.blockClip;
    if (!clip || !this.rig || !this.canClipboard) return;
    const sel = this.selection;
    const s = slot ?? (cell === undefined && sel?.kind === 'block' ? sel.slot : -1);
    const c = s >= 0 ? -1 : await this.freeCell(cell);
    if (s < 0 && (c < 0 || this.rig.blocks.length >= 12)) {   // a new block needs one of the 12 slots too
      this.say(t('store.chain_full'), 'error');
      return;
    }
    let got: number;
    try {
      got = await this.run(() => this.backend!.blockPaste(s, c));
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    await this.refresh(true);
    await this.select({ kind: 'block', slot: got });
    this.say(t('store.clip_pasted', { name: clip.name }));
  }

  /** a model chosen in the browser: into the selected block, or the selected (or given) empty cell */
  async choose(menu: number, index: number, cell?: number) {
    const sel = this.selection;
    if (cell === undefined && sel?.kind === 'block') {
      await this.edit(EDIT.REPLACE, sel.slot, menu, index);
      await this.refresh(true);
      return;
    }
    const target = await this.freeCell(cell);
    if (target < 0) {
      this.say(t('store.chain_full'), 'error');
      return;
    }
    const r = await this.edit(EDIT.PLACE, target, menu, index);
    await this.refresh(true);
    if (r && r.result >= 0) await this.select({ kind: 'block', slot: r.result });
  }

  /** a model over the block in `slot`: the pedal's answer (null when the call failed), the rig read again */
  async replaceAt(slot: number, menu: number, index: number): Promise<EditResult | null> {
    const r = await this.edit(EDIT.REPLACE, slot, menu, index);
    await this.refresh(true);
    return r;
  }

  /** what the grid shows: the rows, the places and the empty ones to add a block, one per path (lib/route.ts viewOf) */
  get view() {
    const r = this.rig, shape = this.shape;
    if (!r || !shape) return viewOf({ mode: 0, split: 0, merge: 6 }, new Set(), 2, true);
    const ends = r.lanes?.row ?? plainEnds(shape);
    return viewOf(shape, new Set(r.blocks.filter((b) => b.cell >= 0).map((b) => b.cell)), r.lanes?.rows === 3 ? 3 : 2,
                  ends[1].src === SRC.PREV);
  }

  /** the cell a new block goes into: the given or the selected empty one, else the first the grid shows; -1 = full.
   *  In series it comes after the last block: with the last cell taken, the blocks after the gap move up first */
  private async freeCell(cell?: number) {
    const sel = this.selection, view = this.view;
    let c = cell ?? (sel?.kind === 'cell' ? sel.cell : view.add[0] ?? -1);
    if (c < 0 || !view.packed) return c;
    c = view.add[0] ?? -1;
    for (; c >= 0 && c < 11; c++) {
      const next = this.rig?.blocks.find((b) => b.cell === c + 1);
      if (!next) break;
      await this.edit(EDIT.MOVE, next.slot, c);
      next.cell = c;
    }
    return c;
  }

  /** the routing as lib/route.ts takes it: with lanes, the pedal's own lane of each cell */
  get shape(): RouteShape | null {
    const r = this.rig;
    return r ? { mode: r.route.mode, split: r.route.split, merge: r.route.merge, cells: r.lanes?.cells } : null;
  }

  /** a model into the selected block (when it takes a model) or the first empty cell; the slot, or 'full' (no
   *  free cell) / 'refused' (the pedal did not take it, or the block does not show the model asked for) */
  async placeModel(menu: number, index: number): Promise<number | 'full' | 'refused'> {
    const sel = this.selection;
    if (sel?.kind === 'block') {
      const b = this.rig?.blocks.find((x) => x.slot === sel.slot);
      // the loop's FX Loop/Send/Return are the chain's own links, not models: a model goes to a free cell instead
      // of replacing one of them
      if (b && !LINK_MENUS.has(b.menu)) {
        const slot = b.slot;
        const r = await this.replaceAt(slot, menu, index);
        if (!r || r.result < 0) return 'refused';
        // the pedal is the truth: the block re-read must carry the model asked for
        const blk = this.rig?.blocks.find((x) => x.slot === slot);
        if (!blk || blk.menu !== menu || blk.index !== index) return 'refused';
        await this.select({ kind: 'block', slot });
        return slot;
      }
    }
    const cell = await this.freeCell(this.view.add[0]);
    if (cell < 0) return 'full';
    const r = await this.edit(EDIT.PLACE, cell, menu, index);
    await this.refresh(true);
    if (!r || r.result < 0) return 'refused';
    await this.select({ kind: 'block', slot: r.result });
    return r.result;
  }

  async route(mode: number, split?: number, merge?: number) {
    const r = this.rig?.route;
    if (!r) return;
    await this.edit(EDIT.ROUTE, mode, split ?? r.split, merge ?? r.merge, 0, true);
    await this.refresh(true);
  }

  /** a routing parameter (lib/route.ts RP: the joints, the third row's, a row's levels and pan), 0..100 */
  async joint(k: number, value: number) {
    const r = this.rig, v = Math.round(value);
    if (!r) return;
    const row = r.lanes?.row[k % 3];        // the rows' parameters come in threes, row by row
    if (k < RP.JOINT3) r.route.joints[k] = v;
    else if (!r.lanes || !row) return;
    else if (k < RP.IN_LEVEL) r.lanes.joint3[k - RP.JOINT3] = v;
    else if (k < RP.OUT_LEVEL) row.in.level = v;
    else if (k < RP.OUT_PAN) row.out.level = v;
    else row.out.pan = v;
    await this.edit(EDIT.JOINT, k, v);
  }

  // ---------------------------------------------------------------- lanes (protocol 18)
  /** rows with a source and a destination of their own, and the third row */
  get canLanes() { return !!this.rig?.lanes; }

  /** a mode chip: with lanes the mode as a whole, rows 1 and 2 linked as it says again */
  async mode(mode: number) {
    if (!this.canLanes) return this.route(mode);
    await this.edit(EDIT.MODE, mode, 0, 0, 0, true);
    await this.refresh(true);
  }

  /** the third row on (beside the others: a copy of the input, mixed in at the end) or off (an empty one only) */
  async row3(on: boolean) {
    const r = await this.edit(EDIT.ROW3, on ? 1 : 0, 0, 0, 0, true);
    if (r && r.result <= 0) this.say(t(on ? 'grid.not_here' : 'grid.row3_busy'));
    await this.refresh(true);
  }

  /** a row's source (RIN.*) or destination (ROUT.*); `at` / `col`: the row and the column the third row's split or
   *  merge hangs on. The pedal refuses what cannot be played (a loop). */
  async rowEnd(row: number, out: boolean, kind: number, at = 0, col = 0) {
    const r = await this.edit(out ? EDIT.ROW_OUT : EDIT.ROW_IN, row, kind, at | (col << 8), 0, true);
    if (r && r.result <= 0) this.say(t('grid.not_here'));
    await this.refresh(true);
  }

  /** the scene menu's edits (protocol 10; the demonstration has them too) */
  get canEditScenes() { return (this.hello?.protocol ?? 0) >= 10 || this.link?.transport === 'demonstração'; }

  /** a scene button: with the scene menu, the scene plays and edits go to it (as picking it in the pedal's menu) */
  async scene(n: number) {
    await this.edit(this.canEditScenes ? EDIT.SCENE_PICK : EDIT.SCENE, n);
    await this.refresh(true);
  }

  async sceneCopy(from: number, to: number) {
    const r = await this.edit(EDIT.SCENE_COPY, from, to);
    if (r && r.result >= 0) this.say(t('store.scene_copied', { from: from + 1, to: to + 1 }));
    await this.refresh(true);
  }

  async sceneRename(n: number, name: string) {
    await this.edit(EDIT.SCENE_NAME, n, 0, 0, 0, false, name.trim().toUpperCase().slice(0, 10));
    await this.refresh(true);
  }

  async sceneRevert(n: number) {
    const r = await this.edit(EDIT.SCENE_REVERT, n, 0, 0, 0, true);
    this.say(r && r.result >= 0 ? t('store.scene_reverted', { n: n + 1 }) : t('store.scene_not_saved'), r && r.result >= 0 ? 'info' : 'error');
    await this.refresh(true);
  }

  /** parameter k of slot: a value per scene, or the preset's again */
  async sceneParam(slot: number, k: number) {
    const r = await this.edit(EDIT.SCENE_PARAM, slot, k, 0, 0, true);
    if (r && r.result < 0) this.say(t('store.scene_param_full'), 'error');
    await this.refresh(true);
    await this.fetchParams(slot);
  }

  /** the active scene's value of parameter k of slot (a scene parameter), or with k = -1 the block's switch, in
   *  every scene */
  async sceneFill(slot: number, k: number) {
    const r = await this.edit(EDIT.SCENE_FILL, slot, k);
    if (r && r.result > 0)
      this.say(t(k < 0 ? 'store.scene_fill_block' : 'store.scene_fill_param', { n: (this.rig?.scene.active ?? 0) + 1 }));
    await this.refresh(true);
  }

  /** the edited preset's name goes with EDIT_SAVE (protocol 12; the demonstration has it too) */
  get canName() { return (this.hello?.protocol ?? 0) >= 12 || this.link?.transport === 'demonstração'; }

  /** the pedal's SAVE: the edited preset into `target` (its own place by default), under `name` when given (the
   *  save screen's NOME); it becomes the active one. True when stored. */
  async save(target?: number, name?: string) {
    if (!this.rig) return false;
    const from = this.rig.index;
    const i = target ?? from;
    const n = name?.trim().slice(0, 17);
    const renamed = n !== undefined && n !== this.rig.name.trim();
    if (renamed && this.canName) {
      const r = await this.edit(EDIT.NAME, 0, 0, 0, 0, false, n);
      if (!r || r.result < 0) return false;
    }
    const r = await this.edit(EDIT.SAVE, i);
    const ok = !!r && r.result >= 0;
    if (ok && renamed && !this.canName) {
      // an older firmware: the stored preset renamed after the save (the pedal reloads it; nothing unsaved is lost)
      await this.run(() => this.backend!.rename(i, n!)).catch((e) => this.say(errorText(e), 'error'));
    }
    if (ok) this.say(renamed ? t('store.saved_as', { label: presetLabel(i), name: n || t('ctl.unnamed') })
                             : t('store.saved', { label: presetLabel(i) }));
    this.forget([i, from]);
    await this.refresh(true);
    await this.reloadList();
    return ok;
  }

  async load(index: number) {
    if (!this.backend || index < 0 || index >= 240) return;
    await this.run(() => this.backend!.load(index));
    await this.refresh(true);
    this.presets = await this.run(() => this.backend!.presets());
  }

  // ---------------------------------------------------------------- screens and questions
  show(screen: Screen) {
    this.screen = screen;
    if (screen === 'presets') {
      if (this.picked === null && this.rig) this.pick(this.rig.index);
      void this.prefetch();
    }
  }

  ask(spec: DialogSpec): Promise<string | null> {
    this.dialog?.answer(null);
    return new Promise((resolve) => {
      this.dialog = { ...spec, answer: (id) => { this.dialog = null; resolve(id); } };
    });
  }

  /** a question with a line to type: the action and the text (trimmed), null when dismissed */
  askText(spec: DialogSpec & { input: { value: string; max: number } }): Promise<{ id: string; value: string } | null> {
    this.dialog?.answer(null);
    return new Promise((resolve) => {
      this.dialog = { ...spec, input: { ...spec.input }, answer: (id) => {
        const value = (this.dialog?.input?.value ?? '').trim();
        this.dialog = null;
        resolve(id === null ? null : { id, value });
      } };
    });
  }

  /** the active preset has edits the pedal has not stored: what to do with them before `what` */
  /** the active preset's unsaved edits before something that drops them: saved, let go (true) or cancelled */
  async keepEdits(what: string): Promise<boolean> {
    const r = this.rig;
    if (!r?.dirty) return true;
    const id = await this.ask({
      title: t('ctl.unsaved_title', { label: presetLabel(r.index) }),
      text: r.name ? t('store.unsaved_text_named', { label: presetLabel(r.index), name: r.name, what })
                   : t('store.unsaved_text', { label: presetLabel(r.index), what }),
      actions: [{ id: 'save', label: t('ctl.save_continue'), kind: 'primary' }, { id: 'discard', label: t('store.discard_continue') },
                { id: 'cancel', label: t('common.cancel') }],
    });
    if (id === 'save') await this.save();
    return id === 'save' || id === 'discard';
  }

  // ---------------------------------------------------------------- the presets screen
  pick(index: number) {
    if (index < 0 || index >= 240) return;
    this.picked = index;
    void this.prefetch();                 // reads the picked one first (and goes on with the rest)
  }

  /** a stored block's model name, from its menu's catalog (by id, else by its catalog index) */
  modelName(menu: number, id: number, index: number): string | null {
    const c = this.catalogs[menu];
    return c?.find((i) => i.id === id)?.name ?? c?.find((i) => i.index === index)?.name ?? null;
  }

  /** a stored preset's details, read once (forget() drops them when the preset changes) */
  async detail(index: number) {
    if (this.details[index] || !this.backend || isVacant(this.presets[index])) return;
    const epoch = this.epoch;
    try {
      const d = await this.run(() => this.backend!.preset(index));
      if (epoch === this.epoch) this.details = { ...this.details, [index]: d };   // else read before a change
    } catch (e) {
      if (index === this.picked) this.say(errorText(e), 'error');
    }
  }

  /** the details read so far, where a MOVE from src to dst put their presets */
  private slideDetails(src: number, dst: number) {
    const at = (i: number) =>
      i === src ? dst : src < i && i <= dst ? i - 1 : dst <= i && i < src ? i + 1 : i;
    const out: Record<number, PresetDetail> = {};
    for (const [k, d] of Object.entries(this.details)) {
      const i = at(Number(k));
      out[i] = { ...d, index: i };
    }
    this.details = out;
  }

  /** stored presets another screen's store changed: their details read again, the list and the rig too */
  async reread(indexes: number[] | 'all') {
    this.epoch++;
    this.forget(indexes);
    await this.refresh(true).catch(() => undefined);
    await this.reloadList().catch(() => undefined);
  }

  private forget(indexes: number[] | 'all') {
    if (indexes === 'all') { this.details = {}; return; }
    const d = { ...this.details };
    for (const i of indexes) delete d[i];
    this.details = d;
  }

  /** every stored preset's details in the background (the cards' chains), one at a time, when nothing else waits */
  private async prefetch() {
    if (this.prefetching) return;
    this.prefetching = true;
    try {
      while (this.screen === 'presets' && this.backend) {
        const want = (p: PresetEntry | undefined) => !!p && !isVacant(p) && !this.details[p.index];
        const picked = this.picked === null ? undefined : this.presets[this.picked];
        const next = want(picked) ? picked : this.presets.find(want);       // the one shown first
        if (!next) break;
        if (this.pending > 0 || this.dialog || this.progress) { await sleep(120); continue; }
        await this.detail(next.index);
      }
    } finally {
      this.prefetching = false;
    }
  }

  private async reloadList() {
    if (!this.backend) return;
    this.presets = await this.run(() => this.backend!.presets());
    if (this.screen === 'presets') void this.prefetch();
  }

  /** a pedal call that changes stored presets: its error shown, true when it went through */
  private async change(fn: () => Promise<unknown>) {
    this.epoch++;
    try {
      await this.run(fn);
      return true;
    } catch (e) {
      this.say(errorText(e), 'error');
      return false;
    } finally {
      await this.refresh(true).catch(() => undefined);
      await this.reloadList().catch(() => undefined);
    }
  }

  /** make `index` the pedal's preset; edits of the active one are dealt with first */
  async activate(index: number) {
    if (this.rig?.index === index) return true;
    if (!(await this.keepEdits(t('store.activate_loses', { label: presetLabel(index) })))) return false;
    await this.load(index);
    return true;
  }

  async renamePreset(index: number, name: string) {
    const n = name.trim();
    const p = this.presets[index];
    if (!this.backend || !p || n === p.name.trim()) return;
    if (this.rig?.index === index && this.rig.dirty &&
        !(await this.keepEdits(t('store.rename_reloads')))) return;
    let got = n;
    const ok = await this.change(async () => { got = await this.backend!.rename(index, n); });
    this.forget([index]);
    if (ok) this.say(t('store.renamed', { label: presetLabel(index), name: got }));
  }

  /** a preset's edited control table (and modulators) into the stored preset; the pedal reloads it when it is the
   *  active one, so its unsaved edits go: asked first. True when written. */
  async writeControls(index: number, table: CtlTable, mods: ModSettings[] | null) {
    if (!this.backend) return false;
    if (this.rig?.index === index && this.rig.dirty) {
      const id = await this.ask({
        title: t('ctl.unsaved_title', { label: presetLabel(index) }),
        text: t('store.controls_text'),
        actions: [{ id: 'go', label: t('store.write_anyway'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return false;
    }
    let n = 0;
    const ok = await this.change(async () => { n = await this.backend!.writeControls(index, table, mods); });
    this.forget([index]);
    if (ok) this.say(tn('store.controls_saved', n, { label: presetLabel(index) }));
    return ok;
  }

  /** the pedal's MOVE: out of src, into dst, the presets between slide one place (undone by moving it back) */
  async movePreset(src: number, dst: number, undo = false) {
    if (!this.backend || src === dst) return;
    const name = this.presets[src]?.name || t('ctl.unnamed');
    const other = this.presets[dst]?.name || t('ctl.unnamed');
    const ok = await this.change(() => this.backend!.move(src, dst));
    if (!ok) {
      this.forget('all');
      return;
    }
    this.slideDetails(src, dst);
    this.picked = dst;
    if (undo) {
      this.say(t('store.moved_back', { name, label: presetLabel(dst) }));
      return;
    }
    const between = Math.abs(dst - src) === 1 ? t('store.move_swapped', { name: other })
      : src < dst ? t('store.move_slid_later', { from: presetLabel(src), to: presetLabel(dst - 1) })
                  : t('store.move_slid_earlier', { from: presetLabel(dst + 1), to: presetLabel(src) });
    this.say(t('store.moved', { name, from: presetLabel(src), to: presetLabel(dst), between }), 'info',
             { label: t('store.undo'), run: () => void this.movePreset(dst, src, true) });
  }

  async copyPreset(src: number, dst: number) {
    if (!this.backend || src === dst) return;
    if (isVacant(this.presets[src])) {                    // deleted since it was picked (Ctrl+C, "Copy to…")
      this.say(t('store.copy_vacant', { label: presetLabel(src) }), 'error');
      return;
    }
    const to = this.presets[dst];
    if (!isVacant(to)) {
      const live = this.rig?.index === dst && this.rig.dirty ? t('store.copy_live_lost') : '';
      const id = await this.ask({
        title: t('store.copy_over_title', { label: presetLabel(dst) }),
        text: t('store.copy_over_text', { dst: presetLabel(dst), dst_name: to.name || t('ctl.unnamed'), src: presetLabel(src),
                                          src_name: this.presets[src]?.name || t('ctl.unnamed'), live }),
        actions: [{ id: 'go', label: t('store.replace'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return;
    }
    const ok = await this.change(() => this.backend!.copy(src, dst));
    this.forget([dst]);
    if (ok) {
      this.picked = dst;
      this.say(t('store.copied', { src: presetLabel(src), dst: presetLabel(dst) }));
    }
  }

  /** protocol 22: the pedal deletes stored presets (its place empty from then on) */
  get canErase() { return (this.hello?.protocol ?? 0) >= 22 || this.link?.transport === 'demonstração'; }

  /** protocol 35: the pedal empties a user IR or a Clone slot */
  get canDeleteSlots() { return (this.hello?.protocol ?? 0) >= 35 || this.link?.transport === 'demonstração'; }

  /** protocol 23: the controls editor plays the preset that plays as it is edited (links and modulators heard at
   *  once, stored only by Save) */
  get canLive() { return (this.hello?.protocol ?? 0) >= 23 || this.link?.transport === 'demonstração'; }

  /** protocol 25: the ADSR's Pick mode and the footswitch functions that play the global EQ's profiles (an older
   *  pedal plays Pick as While held and does nothing for those functions) */
  get canPick() { return (this.hello?.protocol ?? 0) >= 25 || this.link?.transport === 'demonstração'; }
  /** protocol 28: block links that flip their block (an older pedal plays them as Reversed) */
  get canToggle() { return (this.hello?.protocol ?? 0) >= 28 || this.link?.transport === 'demonstração'; }
  /** protocol 30: a MIDI CC's actions that act at one value of it only (an older pedal drops them) */
  get canExact() { return (this.hello?.protocol ?? 0) >= 30 || this.link?.transport === 'demonstração'; }
  /** what each block does to the level (the pedal's Levels screen; lib/levels.svelte.ts) */
  get canLevels() { return (this.hello?.protocol ?? 0) >= 29 || this.link?.transport === 'demonstração'; }
  /** the pedal tells what a block shows of itself as it runs (protocol 32: lib/status.ts) */
  get canStatus() { return (this.hello?.protocol ?? 0) >= 32 || this.link?.transport === 'demonstração'; }
  get canEqProfiles() { return (this.hello?.protocol ?? 0) >= 25 || this.link?.transport === 'demonstração'; }

  /** the stored preset deleted, asked first (the active one's unsaved edits go too); undone while its place stays
   *  empty (the stored preset comes back, not the unsaved edits) */
  async erasePreset(index: number) {
    const p = this.presets[index];
    if (!this.backend || !this.canErase || !p || isVacant(p)) return;
    const name = p.name || t('ctl.unnamed');
    const live = this.rig?.index === index;
    const id = await this.ask({
      title: t('store.erase_title', { label: presetLabel(index) }),
      text: t('store.erase_text', { label: presetLabel(index), name }) +
            (live ? ' ' + t(this.rig?.dirty ? 'store.erase_live_dirty' : 'store.erase_live') : '') +
            (p.place === 1 ? ' ' + t('store.erase_original') : ''),
      actions: [{ id: 'go', label: t('store.erase_go'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id !== 'go') return;
    if (this.placing?.src === index) this.placing = null;
    const ok = await this.change(() => this.backend!.erase(index));
    this.forget([index]);
    if (!ok) return;
    this.say(t('store.erased', { label: presetLabel(index), name }), 'info',
             { label: t('store.undo'), run: () => void this.undoErase(index, name) });
  }

  private async undoErase(index: number, name: string) {
    if (!this.backend) return;
    const ok = await this.change(() => this.backend!.undoErase(index));
    this.forget([index]);
    if (ok) this.say(t('store.erase_undone', { label: presetLabel(index), name }));
  }

  /** the stored preset `src` copied into the first empty place after it (around to 01A), which is then shown. The
   *  active preset's unsaved edits are not in the stored one: saved first or left out, as the user says. */
  async duplicatePreset(src: number) {
    if (!this.backend || isVacant(this.presets[src])) return;
    let dst = -1;
    for (let k = 1; k < 240 && dst < 0; k++) if (isVacant(this.presets[(src + k) % 240])) dst = (src + k) % 240;
    if (dst < 0) {
      this.say(t('store.duplicate_full'), 'error');
      return;
    }
    if (this.rig?.index === src && this.rig.dirty) {
      const id = await this.ask({
        title: t('ctl.unsaved_title', { label: presetLabel(src) }),
        text: t('store.duplicate_unsaved', { label: presetLabel(src) }),
        actions: [{ id: 'save', label: t('store.duplicate_save'), kind: 'primary' },
                  { id: 'stored', label: t('store.duplicate_stored') }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id === 'save') {
        if (!(await this.save())) return;
      } else if (id !== 'stored') {
        return;
      }
    }
    const ok = await this.change(() => this.backend!.copy(src, dst));
    this.forget([dst]);
    if (!ok) return;
    this.pick(dst);
    this.say(t('store.duplicated', { src: presetLabel(src), dst: presetLabel(dst) }));
  }

  /** the preset into a file: a pack (.wvpack: the preset and the captures, IRs and modules it uses) or the preset
   *  alone (.wvp), as the save dialog's name says */
  async exportPreset(index: number) {
    if (!this.backend) return;
    try {
      // the box shows once the pack is being made (not while the save dialog is open)
      const r = await this.withProgress(t('store.pack_exporting'), () => this.backend!.exportPreset(index), true);
      if (!r) return;
      if (!r.pack) {
        this.say(t('store.exported', { label: presetLabel(index), file: r.file }));
        return;
      }
      const parts = [r.clones ? tn('store.pack_n_clones', r.clones) : '', r.irs ? tn('store.pack_n_irs', r.irs) : '',
                     r.modules ? tn('store.pack_n_modules', r.modules) : '',
                     r.editors ? tn('store.pack_n_editors', r.editors) : ''].filter(Boolean);
      this.say(t('store.exported_pack', { label: presetLabel(index), file: r.file,
                                          what: parts.length ? parts.join(', ') : t('store.pack_preset_only') }) +
               (r.missing.length ? ' ' + t('store.export_missing', { list: r.missing.join(', ') }) : ''));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  /** a pack on its way into a place (PackImport.svelte): where each thing it brings goes, the user's choices */
  pack = $state<{ index: number; path: string; plan: PackPlan; choices: Record<string, PackChoice>; busy: boolean } | null>(null);

  private async openPack(index: number, path: string) {
    try {
      const plan = await this.withProgress(t('store.pack_reading'), () => this.backend!.packPlan(index, path, {}, true), true);
      this.pack = { index, path, plan, choices: {}, busy: false };
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  /** a choice in the pack dialog (a slot, 'skip', 'install', 'replace', 'keep'); null takes it back */
  async packChoose(key: string, value: PackChoice | null) {
    const pk = this.pack;
    if (!pk || !this.backend) return;
    const choices = { ...pk.choices };
    if (value === null) delete choices[key];
    else choices[key] = value;
    pk.busy = true;
    try {
      const plan = await this.run(() => this.backend!.packPlan(pk.index, pk.path, choices));
      if (this.pack === pk) Object.assign(pk, { plan, choices });
    } catch (e) {
      this.say(errorText(e), 'error');
    } finally {
      pk.busy = false;
    }
  }

  async packCommit() {
    const pk = this.pack;
    if (!pk || !this.backend || !pk.plan.ready) return;
    pk.busy = true;
    this.epoch++;
    const wrote = pk.plan.items.filter((it) => ['write', 'replace', 'install'].includes(it.action));
    try {
      const r = await this.withProgress(t('store.pack_importing'), () => this.backend!.importPack(pk.index, pk.path, pk.choices));
      this.pack = null;
      const done = t('store.pack_imported', { name: pk.plan.name || t('ctl.unnamed'), label: presetLabel(pk.index) });
      this.say([done, ...(r.notes ?? [])].join(' '), r.notes?.length ? 'error' : 'info');
      this.reloadEditors();
    } catch (e) {
      this.say(errorText(e), 'error');
      // part of it may be written: the dialog shows the pedal as it is now
      try {
        pk.plan = await this.run(() => this.backend!.packPlan(pk.index, pk.path, pk.choices, true));
      } catch { this.pack = null; }
      pk.busy = false;
    }
    const mods = wrote.some((it) => it.type === 'module');
    if (mods) this.libraryGen++;                    // the effects screen reads the library again
    // the grid's browser names the Clone / User IR slots and lists the modules: those menus again (modules: all)
    const menus = mods ? undefined : [...new Set(wrote.map((it) => (it.type === 'clone' ? 11 : 6)))];
    this.forget([pk.index]);
    await this.refresh(true).catch(() => undefined);
    await this.reloadList().catch(() => undefined);
    if (wrote.length) await this.reloadCatalogs(menus).catch(() => undefined);
  }

  /** moves when waveod's effect library was written outside the effects screen (a pack's modules) */
  libraryGen = $state(0);

  async importPreset(index: number) {
    if (!this.backend) return;
    let f;
    try {
      f = await this.backend.pickPreset();
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    if (!f) return;
    if (f.pack) {
      await this.openPack(index, f.path);           // the dialog says what it replaces
      return;
    }
    const to = this.presets[index];
    const over = !isVacant(to) || (this.rig?.index === index && this.rig.dirty);
    const overText = () => t('store.import_over_text', {
      name: f.name || t('ctl.unnamed'), file: f.file, label: presetLabel(index), old: to?.name || t('ctl.unnamed'),
      live: this.rig?.index === index && this.rig.dirty ? t('store.import_live_lost') : '' });
    if (f.native) {
      // an original preset: what each of its blocks becomes here, always shown before anything is written
      const list = (f.blocks_report ?? []).map(nativeLine);
      const bad = list.filter((l) => l.warn).length;
      const id = await this.ask({
        title: t('store.native_title', { label: presetLabel(index) }),
        text: [t('store.native_text', { name: f.name || t('ctl.unnamed'), file: f.file }),
               bad ? t('store.native_some', { n: bad, total: list.length }) : t('store.native_all'),
               over ? overText() : ''].filter(Boolean).join(' '),
        list,
        actions: [{ id: 'go', label: t('store.import'), kind: over ? 'danger' : 'primary' },
                  { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return;
    } else if (over) {
      const id = await this.ask({
        title: t('store.import_over_title', { label: presetLabel(index) }),
        text: overText(),
        actions: [{ id: 'go', label: t('store.import'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return;
    }
    const ok = await this.change(() => this.backend!.importPreset(index, f.path));
    this.forget([index]);
    if (ok) this.say(t('store.imported', { name: f.name, label: presetLabel(index) }));
  }

  /** a long call with the pedal's progress shown (the backend's progress() runs beside it) */
  private async withProgress<T>(label: string, fn: () => Promise<T>, lazy = false): Promise<T> {
    // lazy: the box only once the backend reports a task (a file dialog may come first)
    if (!lazy) this.progress = { label, done: 0, total: 0 };
    let on = true;
    void (async () => {
      while (on) {
        await sleep(200);
        const p = await this.backend!.progress().catch(() => null);
        if (on && p) this.progress = p;
      }
    })();
    try {
      return await this.run(fn);
    } finally {
      on = false;
      this.progress = null;
    }
  }

  async backup() {
    if (!this.backend) return;
    try {
      const r = await this.withProgress(t('store.backup'), () => this.backend!.backup());
      if (r) this.say(tn(r.global ? 'store.backup_done_global' : 'store.backup_done', r.presets, { file: r.file }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  async restore() {
    if (!this.backend) return;
    let b;
    try {
      b = await this.backend.pickBackup();
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    if (!b?.path) return;
    const when = b.created ? t('store.restore_when', { date: b.created.replace('T', ' ') }) : '';
    const id = await this.ask({
      title: t('store.restore_title'),
      text: tn('store.restore_text', b.presets, { file: b.file, when }) +
            (b.global ? t('store.restore_global') : t('store.restore_no_global')),
      actions: [{ id: 'go', label: t('store.restore'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id !== 'go') return;
    const path = b.path;
    this.epoch++;
    try {
      const n = await this.withProgress(t('store.restoring'), () => this.backend!.restore(path));
      this.say(tn(b.global ? 'store.restored_global' : 'store.restored', n));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
    this.forget('all');
    await this.refresh(true).catch(() => undefined);
    await this.reloadList().catch(() => undefined);
  }
}

const EDIT_ERRORS: Record<number, MsgKey> = {
  [EDIT.PLACE]: 'store.err_place',
  [EDIT.REPLACE]: 'store.err_replace',
  [EDIT.MOVE]: 'store.err_move',
  [EDIT.INSERT]: 'store.err_move',
  [EDIT.SAVE]: 'store.err_save',
  [EDIT.NAME]: 'store.err_name',
};

export function presetLabel(i: number) {
  return `${String(Math.floor(i / 4) + 1).padStart(2, '0')}${'ABCD'[i % 4]}`;
}

export const studio = new Studio();
