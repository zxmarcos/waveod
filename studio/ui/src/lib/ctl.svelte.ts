// The controls editor's state: a preset's control table (or the pedal's global one) as a draft, edited like the
// pedal's key and destination screens (ui/screens/scr_controls.c, scr_target.c; lib/controls.ts, lib/ctlgroups.ts):
// a key's rows (Press, Hold or Second, a pedal's sides, Moves), where each row's actions come from (every preset,
// this preset, nothing here), and the action picked. On the preset that plays (protocol 23: `live`) the pedal plays
// the draft as it changes, actions and modulators heard at once, and Save stores it with the preset's other edits
// (the pedal's SAVE); elsewhere nothing reaches the pedal before Save writes the stored preset.

import { errorText } from './api';
import * as C from './controls';
import * as G from './ctlgroups';
import { t, tn } from './i18n.svelte';
import { presetLabel, studio, type Screen } from './store.svelte';
import type { CtlBlock, CtlLink, CtlParam, CtlTable, ModSettings } from './types';

export interface CtlOpen {
  kind: 'preset' | 'global';
  index: number;                    // the preset (-1 for the global table)
  name: string;
  own: boolean;                     // the preset stores a table of its own
  from: Screen;                     // the screen the editor replaces while open (Presets, or the GRID's live preset)
}

const snapshot = (t: CtlTable, mods: ModSettings[] | null) => JSON.stringify([
  t.links.filter((l) => !C.unset(l)), t.colour, t.label.map((s) => s.toUpperCase()), C.keymodes(t), C.sceneColours(t), mods,
  C.altColours(t), C.altSceneColours(t), C.altLabels(t).map((s) => s.toUpperCase()), C.altAutos(t),
]);

/** no global table read (a pedal that has none): every group the preset's own */
const EMPTY: CtlTable = { links: [], colour: [], label: [], keymode: [] };

class Ctl {
  open = $state<CtlOpen | null>(null);
  loading = $state(false);
  busy = $state(false);
  table = $state<CtlTable>({ links: [], colour: [], label: [], keymode: [] });
  mods = $state<ModSettings[] | null>(null);
  glob = $state<CtlTable | null>(null);
  blocks = $state<CtlBlock[]>([]);
  knobs = $state<Record<string, number[]>>({});
  scenes = $state<string[]>(['', '', '', '']);
  bpm = $state(120);                  // the preset's tempo: the modulators' synced rates
  mode = $state(C.STOMP);
  key = $state(C.A);
  sel = $state<number | null>(null);
  extra = $state<number[]>([]);       // MIDI keys added here that have no link yet
  /** the preset that plays, edited live: every change goes to the pedal at once, unstored (protocol 23) */
  live = $state(false);
  /** it was live and another preset plays now: changes are no longer heard (shown in the header) */
  liveLost = $state(false);
  private base = '';
  private opened: { table: CtlTable; mods: ModSettings[] | null } | null = null;   // live: the table as opened
  private cleanAtOpen = false;        // live: the preset had no unsaved edits then (a discard loads it again)
  private sent = '';                  // live: the draft the pedal plays
  private sending = false;
  private failedSnap = '';            // live: the draft the pedal did not take (not sent again until it changes)
  private liveError = '';             // ... and why (told once)

  get isGlobal() { return this.open?.kind === 'global'; }
  get dirty() { return !!this.open && snapshot(this.settled, this.mods) !== this.base; }
  /** the draft as the pedal would be told it (live: what goes out on each change) */
  get draft() { return snapshot(this.settled, this.mods); }
  get link(): CtlLink | null { return this.sel === null ? null : this.table.links[this.sel] ?? null; }
  /** the table as it stands once a look that came to nothing is taken back (a new action never given a choice, a
   *  global group copied in and left as it was): what dirty, the live pedal and Save see */
  private get settled(): CtlTable {
    const p = this.peek;
    if (!p) return this.table;
    const l = this.link;
    const idle = p.isNew ? !l || C.unset(l) : this.links() === p.after;
    return idle ? { ...this.table, links: p.base } : this.table;
  }

  // ---------------------------------------------------------------- open, close, write
  /** the editor shows in place of this screen */
  showsOn(screen: Screen) { return this.open?.from === screen; }

  async openPreset(index: number, from: Screen = 'presets') {
    if (this.open && !(await this.close())) return;     // one opened on another screen, with changes
    const r = studio.rig;
    const live = studio.canLive && r?.index === index;
    if (!live && r?.index === index && r.dirty) {
      const id = await studio.ask({
        title: t('ctl.unsaved_title', { label: presetLabel(index) }),
        text: t('ctl.unsaved_text'),
        actions: [{ id: 'save', label: t('ctl.save_continue'), kind: 'primary' }, { id: 'go', label: t('ctl.continue') },
                  { id: 'cancel', label: t('common.cancel') }],
      });
      if (id === 'save') await studio.save();
      else if (id !== 'go') return;
    }
    this.reset({ kind: 'preset', index, name: studio.presets[index]?.name ?? '', own: false, from });
    this.loading = true;
    try {
      const d = await studio.call((b) => b.controls(index, live));
      if (this.open?.index !== index) return;
      this.open = { kind: 'preset', index, name: d.name, own: d.own, from };
      this.bpm = d.bpm && d.bpm > 0 ? d.bpm : 120;
      this.fill(d.table, d.mods, d.global, d.blocks, d.knobs, d.scenes);
      if (live && d.live !== false) {             // the pedal said which it read (older Studio backends: as asked)
        this.live = true;
        this.cleanAtOpen = !(d.modified ?? studio.rig?.dirty);
        this.opened = { table: C.copyTable(this.table), mods: this.copyMods() };
        this.sent = this.base;
      }
    } catch (e) {
      this.open = null;
      studio.say(errorText(e), 'error');
    } finally {
      this.loading = false;
    }
  }

  async openGlobal() {
    if ((studio.hello?.protocol ?? 0) < 3 && studio.link?.transport !== 'demonstração') {
      studio.say(t('ctl.no_global_fw'), 'error');
      return;
    }
    if (this.open && !(await this.close())) return;
    this.reset({ kind: 'global', index: -1, name: '', own: true, from: 'presets' });
    this.loading = true;
    try {
      const t = await studio.call((b) => b.globalControls());
      if (this.open?.kind !== 'global') return;
      this.fill(t, null, null, [], {}, ['', '', '', '']);
    } catch (e) {
      this.open = null;
      studio.say(errorText(e), 'error');
    } finally {
      this.loading = false;
    }
  }

  private reset(o: CtlOpen) {
    this.open = o;
    this.table = { links: [], colour: [0, 0, 0, 0, 0, 0], label: ['', '', '', '', '', ''], keymode: [0, 0, 0, 0, 0, 0],
                   sceneColour: [0, 0, 0, 0, 0, 0], altColour: [0, 0, 0, 0, 0, 0], altSceneColour: [0, 0, 0, 0, 0, 0],
                   altLabel: ['', '', '', '', '', ''], altAuto: [0, 0, 0, 0, 0, 0] };
    this.mods = null;
    this.glob = null;
    this.blocks = [];
    this.mode = C.STOMP;
    this.key = C.A;
    this.sel = null;
    this.extra = [];
    this.peek = null;
    this.forget();
    this.base = snapshot(this.table, null);
    this.live = false;
    this.liveLost = false;
    this.opened = null;
    this.cleanAtOpen = false;
    this.sent = '';
    this.failedSnap = '';
    this.liveError = '';
  }

  private copyMods() { return this.mods ? this.mods.map((m) => ({ ...$state.snapshot(m), step: [...m.step] })) : null; }

  /** the table as it is written: links not set yet left out, a global table's links that may not be global too */
  private written(): CtlTable {
    const global = this.open?.kind === 'global';
    return {
      links: this.settled.links.filter((l) => !C.unset(l) && (!global || C.globalOk(l))).map(C.copyLink),
      colour: [...this.table.colour],
      label: this.table.label.map((s) => s.toUpperCase().slice(0, C.LABEL_LEN)),
      keymode: C.keymodes(this.table),
      sceneColour: C.sceneColours(this.table),
      altColour: C.altColours(this.table),
      altSceneColour: C.altSceneColours(this.table),
      altLabel: C.altLabels(this.table).map((s) => s.toUpperCase().slice(0, C.LABEL_LEN)),
      altAuto: C.altAutos(this.table),
    };
  }

  // ---------------------------------------------------------------- live (protocol 23)
  /** the pedal plays the draft as it is now: one request at a time, the latest draft wins (the editor calls it on
   *  every change) */
  async sync() {
    const o = this.open;
    if (!this.live || !o || o.kind !== 'preset' || this.loading || this.sending) return;
    if (studio.rig && studio.rig.index !== o.index) {       // another preset plays now: not this one's table
      this.live = false;
      this.liveLost = true;
      return;
    }
    const snap = snapshot(this.settled, this.mods);
    if (snap === this.sent || snap === this.failedSnap) return;
    this.sending = true;
    try {
      const table = this.written();
      const mods = this.mods ? $state.snapshot(this.mods) : null;
      await studio.call((b) => b.liveControls(o.index, table, mods));
      this.sent = snap;
      this.liveError = '';
      this.failedSnap = '';
    } catch (e) {
      // a draft the pedal would not take (a link still half set), or no answer: told, tried again at the next change;
      // another preset playing ends live mode above once the rig is read again
      const text = errorText(e);
      if (text !== this.liveError) studio.say(text, 'error');
      this.liveError = text;
      this.failedSnap = snap;
    } finally {
      this.sending = false;
    }
    const now = snapshot(this.settled, this.mods);
    if (this.live && this.open === o && now !== this.sent && now !== this.failedSnap) void this.sync();
  }

  /** live: the pedal plays the draft as it is now */
  private get heard() { return snapshot(this.settled, this.mods) === this.sent; }

  /** wait for the draft to be what the pedal plays */
  private async settle() {
    for (let i = 0; i < 100 && this.sending; i++) await new Promise((r) => setTimeout(r, 20));
    if (this.live && snapshot(this.settled, this.mods) !== this.sent) await this.sync();
  }

  private fill(t: CtlTable, mods: ModSettings[] | null, glob: CtlTable | null, blocks: CtlBlock[],
               knobs: Record<string, number[]>, scenes: string[]) {
    this.table = C.copyTable(t);
    this.mods = mods ? mods.map((m) => ({ ...m, step: [...m.step] })) : null;
    this.glob = glob;
    this.blocks = blocks;
    this.knobs = knobs;
    this.scenes = scenes;
    this.peek = null;
    this.forget();
    this.base = snapshot(this.settled, this.mods);
  }

  /** close, asking first when there are changes; true when closed */
  async close(): Promise<boolean> {
    if (this.busy) return false;
    this.deselect();                                    // a new action left without a choice goes, as on the pedal
    const o = this.open;
    if (o && this.live && this.dirty) {
      // the pedal plays the changes already: kept as unsaved edits of the preset (like the chain's), saved, or undone
      const id = await studio.ask({
        title: t('ctl.live_close_title'),
        text: t('ctl.live_close_text'),
        actions: [{ id: 'save', label: t('ctl.live_save'), kind: 'primary' }, { id: 'keep', label: t('ctl.live_keep') },
                  { id: 'drop', label: t('ctl.live_undo'), kind: 'danger' }, { id: 'cancel', label: t('common.keep_editing') }],
      });
      if (id === 'save') {
        await this.write();
        if (this.dirty) return false;                     // not saved: the editor stays
      } else if (id === 'drop') {
        if (!(await this.undoLive())) return false;
      } else if (id !== 'keep') {
        return false;
      }
      this.open = null;
      this.live = false;
      return true;
    }
    if (o && this.live) await this.settle();
    if (this.dirty && !this.live) {
      const id = await studio.ask({
        title: t('ctl.discard_title'),
        text: t('ctl.discard_text'),
        actions: [{ id: 'drop', label: t('common.discard'), kind: 'danger' }, { id: 'cancel', label: t('common.keep_editing') }],
      });
      if (id !== 'drop') return false;
    }
    this.open = null;
    this.live = false;
    return true;
  }

  /** live: the preset back as the editor found it (loaded again when it had no unsaved edits then, else the table
   *  it had sent back); true when done */
  private async undoLive(): Promise<boolean> {
    const o = this.open;
    if (!o) return false;
    await this.settle();
    try {
      if (studio.rig?.index !== o.index) return true;     // another preset plays: nothing of this one's is left
      if (this.cleanAtOpen) {
        await studio.load(o.index);
      } else if (this.opened) {
        const { table, mods } = this.opened;
        await studio.call((b) => b.liveControls(o.index, table, mods));
      }
      return true;
    } catch (e) {
      studio.say(errorText(e), 'error');
      return false;
    }
  }

  async write() {
    const o = this.open;
    if (!o || this.busy) return;
    if (this.peek) this.deselect();                     // a copy only looked at, a new action never given a choice
    if (!this.dirty) return;
    const table = this.written();
    this.busy = true;
    try {
      if (o.kind === 'preset' && this.live) {
        // the pedal plays the draft: its SAVE stores it with the preset's other edits; the editor stays open
        await this.settle();
        if (!this.live) return;                           // lost on the way (another preset plays)
        if (!this.heard) {                                // the pedal did not take the draft: nothing to save yet
          studio.say(this.liveError || t('ctl.live_not_heard'), 'error');
          return;
        }
        if (await studio.save()) {
          this.base = snapshot(this.settled, this.mods);
          this.opened = { table: C.copyTable(this.table), mods: this.copyMods() };
          this.cleanAtOpen = true;
          this.open = { ...o, own: true };
        }
      } else if (o.kind === 'preset' && this.liveLost && !this.cleanAtOpen) {
        // read with the chain's unsaved edits, which are gone with the preset change: its links may point at blocks
        // the stored preset holds differently
        studio.say(t('ctl.live_lost_unsafe'), 'error');
      } else if (o.kind === 'global') {
        const n = await studio.call((b) => b.writeGlobalControls(table));
        studio.say(tn('ctl.global_saved', n));
        this.open = null;
      } else if (await studio.writeControls(o.index, table, this.mods ? $state.snapshot(this.mods) : null)) {
        this.open = null;
      }
    } catch (e) {
      studio.say(errorText(e), 'error');
    } finally {
      this.busy = false;
    }
  }

  // ---------------------------------------------------------------- keys and modes
  setMode(mode: number) {
    this.deselect();
    this.mode = mode;
    if (this.key === C.AGAIN && mode !== C.PRESET) this.key = C.A;
    this.forget();
  }

  /** a key's screen (expression pedal 1: both sides on one, as EXP 1A) */
  setKey(key: number) {
    this.deselect();
    this.key = key === C.EXP1B ? C.EXP1A : key;
    this.forget();
  }

  /** a footswitch ALTERNATE in the mode (two functions, press actions only), as the pedal plays this table */
  alternateKey(key: number) { return C.alternate(this.table, this.glob, key, this.mode); }
  get alternate() { return this.alternateKey(this.key); }
  /** the picked key's second function here: 1 on, 0 off, -1 as every preset (a preset only) */
  get keyMode() { return C.keyMode(this.table, this.key, this.mode, this.isGlobal); }
  /** the second function as every preset has it (on / off) */
  get globalKeyMode() { return this.glob ? C.keyMode(this.glob, this.key, this.mode, true) : 0; }
  /** the second function turned on or off here (-1: as every preset); turned on, the actions that stop working
   *  are told (scr_controls.c set_keymode) */
  setKeyMode(v: number) {
    if (!C.hasFunctions(this.key) || this.keyMode === v) return;
    this.deselect();
    const had = this.alternate;
    C.setKeyMode(this.table, this.key, this.mode, v);
    this.forget();
    if (this.alternate && !had && this.table.links.some((l) => l.key === this.key && l.modes & this.mode &&
                                                       !(l.flags & C.CF_ALT) && l.when !== C.PRESS))
      studio.say(t('ctl.press_only_note'));
  }

  /** the MIDI CC keys either table uses or that were added here */
  get midiKeys(): number[] {
    const midi = new Set([...C.midiKeys(this.table), ...(this.glob ? C.midiKeys(this.glob) : []), ...this.extra]);
    if (C.isMidi(this.key)) midi.add(this.key);
    return [...midi].sort((a, b) => a - b);
  }

  /** a MIDI CC key (1-127 but 68 / 69, the tempo); false when it cannot be one */
  addCc(cc: number): boolean {
    if (!C.midiCcOk(cc)) return false;
    const key = C.MIDI_KEY + cc;
    if (!this.extra.includes(key)) this.extra = [...this.extra, key];
    this.setKey(key);
    return true;
  }

  // ---------------------------------------------------------------- the key's rows (scr_controls.c)
  /** the global table for the group rules: null while it is the table edited (none read: an empty one) */
  private get gt(): CtlTable | null { return this.isGlobal ? null : this.glob ?? EMPTY; }

  /** the picked key's rows: Press and Hold (or Second), a pedal's sides, Moves */
  get rows(): G.Row[] { return G.rowsOf(this.table, this.gt, this.key, this.mode); }
  /** the picked footswitch holds an ADSR's gate here: its Hold actions do nothing */
  get gates() {
    return !this.isGlobal && C.gates(this.table, this.glob, this.key, this.mode, this.mods, this.alternate);
  }
  /** a row's chips: the table's actions, then on a preset the global ones it plays */
  items(w: G.Row): G.Item[] { return G.rowItems(this.table, this.gt, w, this.alternate, this.gates); }
  itemLink(it: G.Item): CtlLink { return it.global ? this.glob!.links[it.idx] : this.table.links[it.idx]; }
  /** where a row's actions come from (a preset) */
  sourceOf(w: G.Row): G.Source { return G.source(this.table, this.gt, w); }
  /** the global table's actions of a row (on a preset: the ones "Every preset" plays) */
  globalOf(w: G.Row): CtlLink[] {
    const g = this.glob;
    return g && !this.isGlobal ? G.groupIn(g, this.table, g, w).map((i) => g.links[i]) : [];
  }

  /** where the links a row had in the preset wait while its source is another (scr_controls.c kept_of) */
  private keptOf(w: G.Row) { return C.isPedal(w.key) ? w.key - C.EXP1A : w.alt ? 2 : w.hold ? 1 : 0; }
  private kept: CtlLink[][] = [[], [], []];
  /** another key or mode: the links kept aside are not its own */
  private forget() { this.kept = [[], [], []]; }

  /** a row's source changed by its pill: every preset's actions, the preset's own (a copy of every preset's, or
   *  the ones it had before), nothing here */
  setSource(w: G.Row, to: G.Source) {
    if (this.isGlobal) return;
    this.deselect();
    const k = this.keptOf(w);
    const { r, kept } = G.setSource(this.table, this.gt, w, to, this.kept[k]);
    if (r < 0) studio.say(t('ctl.table_full'), 'error');
    else this.kept[k] = kept;
  }

  // ---------------------------------------------------------------- picking, adding, removing
  /** the table as it was before a new action or a look at a global one (taken back unless something was chosen or
   *  changed there: the pedal's ui_ctl_peek); after: the table right after the copy */
  private peek = $state.raw<{ base: CtlLink[]; after: string; isNew: boolean } | null>(null);
  private links() { return JSON.stringify($state.snapshot(this.table.links)); }

  /** the peek ended: the table taken back when nothing came of it; true when it was */
  private endPeek(): boolean {
    const p = this.peek;
    this.peek = null;
    if (!p) return false;
    const l = this.link;
    const back = p.isNew ? !l || C.unset(l) : this.links() === p.after;
    if (back) this.table.links = p.base;
    return back;
  }

  /** the picked action let go (a new one never given a choice dropped, a global one looked at and left as it was
   *  taken back) */
  deselect() {
    this.endPeek();
    this.sel = null;
  }

  /** an item found again after the table was taken back: the same action, global or now the preset's */
  private refind(w: G.Row, global: boolean, l: CtlLink): G.Item | null {
    const like = (x: CtlLink) => C.sameLink(x, l);
    const all = this.items(w);
    return all.find((it) => it.global === global && like(this.itemLink(it)))
      ?? all.find((it) => like(this.itemLink(it))) ?? null;
  }

  /** ends a peek before acting on item `it` of row w; the item as the table is then (null: gone) */
  private settleItem(w: G.Row, it: G.Item): G.Item | null {
    const l = { ...this.itemLink(it) };
    const back = this.endPeek();                        // while the picked action is still picked: it decides
    this.sel = null;
    return back ? this.refind(w, it.global, l) : it;
  }

  /** the global actions of row w copied into the preset, which then has that group; the table index of the copy of
   *  global link gi (-1: no room) */
  private copyGroup(w: G.Row, gi: number): number {
    const at = G.groupIn(this.glob!, this.table, this.glob, w).indexOf(gi);
    const base = this.table.links.length;
    if (!G.ownGroup(this.table, this.gt, w) || this.table.links.length === base || at < 0) {
      studio.say(t('ctl.table_full'), 'error');
      return -1;
    }
    this.kept[this.keptOf(w)] = [];
    return base + at;
  }

  /** a chip opened: its action picked; a global one on a copy of its group in the preset, kept only if something
   *  is changed there */
  openItem(w: G.Row, item: G.Item) {
    const it = this.settleItem(w, item);
    if (!it) return;
    if (it.global) {
      const base = $state.snapshot(this.table.links) as CtlLink[];
      const i = this.copyGroup(w, it.idx);
      if (i < 0) return;
      this.peek = { base, after: this.links(), isNew: false };
      this.sel = i;
      return;
    }
    this.guard(() => { this.sel = C.own(this.table, it.idx, this.mode); });
  }

  /** a link picked by its table index (a modulator's trigger): one shared by several modes becomes this mode's */
  select(i: number) {
    this.deselect();
    this.guard(() => { this.sel = C.own(this.table, i, this.mode); });
  }

  /** a new action of row w that does nothing yet; on a preset playing every preset's group, that group is copied
   *  in first (the new action joins it) and a NOTHING link goes. All taken back if it is never given a choice. */
  add(w: G.Row) {
    this.deselect();
    const base = $state.snapshot(this.table.links) as CtlLink[];
    if (!this.isGlobal) {
      if (!G.ownGroup(this.table, this.gt, w)) {
        studio.say(t('ctl.table_full'), 'error');
        return;
      }
      G.takeGroup(this.table, this.gt, w, true);
    }
    if (this.table.links.length >= C.CONTROL_MAX) {
      this.table.links = base;
      studio.say(t('ctl.table_full'), 'error');
      return;
    }
    this.table.links.push(G.newLinkOf(w));
    this.kept[this.keptOf(w)] = [];
    this.extra = this.extra.filter((k) => k !== this.key);
    this.sel = this.table.links.length - 1;
    this.peek = { base, after: '', isNew: true };
  }

  /** a chip removed (scr_controls.c remove_item): a global one leaves this preset (its group becomes the preset's
   *  without it); on the global table out of every mode; on a preset out of this mode, a NOTHING link keeping the
   *  global ones out when the group is left empty */
  removeItem(w: G.Row, item: G.Item) {
    const it = this.settleItem(w, item);
    if (!it) return;
    if (it.global) {
      const i = this.copyGroup(w, it.idx);
      if (i < 0) return;
      this.table.links.splice(i, 1);
      G.keepOut(this.table, this.gt, w);
      studio.say(t('ctl.link_removed'));
      return;
    }
    const l = this.table.links[it.idx];
    if (this.isGlobal) {
      studio.say(this.removeAlike(it.idx));
      return;
    }
    const was = { ...l };
    if (l.modes !== this.mode && l.key < C.TOE) l.modes &= ~this.mode;      // still in the other modes
    else this.table.links.splice(it.idx, 1);
    if (was.action !== C.NOTHING)
      G.keepOut(this.table, this.gt, { key: was.key, modes: G.keyModes(was.key, this.mode),
                                       hold: was.when === C.HOLD && G.hasHold(was.key), alt: !!(was.flags & C.CF_ALT) });
    studio.say(t('ctl.link_removed'));
  }

  /** the global table: link i out of every mode it is in; the toast's words */
  private removeAlike(i: number): string {
    const l = this.table.links[i];
    const modes = this.table.links.filter((x) => C.sameLink(x, l)).reduce((m, x) => m | x.modes, 0);
    C.removeAlike(this.table, i);
    return t(l.key < C.TOE && modes & (modes - 1) ? 'ctl.removed_all' : 'ctl.link_removed');
  }

  /** the picked action out ("Remove this action", scr_target.c remove_here): a new one never given a choice just
   *  goes; on the global table out of every mode; on a preset a NOTHING link keeps the global ones out */
  removePicked() {
    const i = this.sel, l = this.link;
    if (i === null || !l) return;
    if (this.peek?.isNew && C.unset(l)) {
      this.deselect();
      return;
    }
    let text: string;
    if (this.isGlobal) {
      text = this.removeAlike(i);
    } else {
      const was = { ...l };
      this.table.links.splice(i, 1);
      if (was.action !== C.NOTHING)
        G.keepOut(this.table, this.gt, { key: was.key, modes: was.modes, hold: was.when === C.HOLD,
                                         alt: !!(was.flags & C.CF_ALT) });
      text = t(was.action === C.MOD_TRIG ? 'ctl.trigger_removed' : C.isMod(was.key) ? 'ctl.knob_removed' : 'ctl.link_removed');
    }
    this.peek = null;                                   // a copy made to come here stays, with this action out
    this.sel = null;
    studio.say(text);
  }

  private guard(fn: () => void) {
    try {
      fn();
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  // ---------------------------------------------------------------- the picked action (scr_target.c)
  /** what the picked action may be given: the preset's blocks (none on the global table), then scenes, functions,
   *  the modulators (a preset's table), MIDI; a pedal blocks and MIDI, a modulator blocks only */
  get dests() { return C.dests(this.link?.key ?? this.key, this.isGlobal ? [] : this.blocks, this.isGlobal ? null : this.mods); }

  /** the picked action may act only while held (or "Right away") */
  get momentOk() { const l = this.link; return !!l && !C.unset(l) && G.momentOk(this.table, this.gt, l); }

  /** a block on and off (arg: 0 on / off, 1 off / on; a pedal's: 1 on when it moves, 0 with this side); the same
   *  block's on / off again keeps its way round */
  takeBlock(slot: number, arg: number, keepArg = false) {
    const l = this.link;
    if (!l) return;
    if (keepArg && l.action === C.BLOCK && l.slot === slot) return;
    this.takeSimple(l, C.BLOCK, slot, arg);
  }

  /** a block's knob: the same one again keeps its values */
  takeParam(blk: CtlBlock, p: CtlParam) {
    const l = this.link;
    if (!l) return;
    if (l.action === C.PARAM && l.slot === blk.slot && C.linkParam(l, this.blocks)?.knob === p.knob) return;
    C.setParam(l, blk, p, this.knobs[String(blk.slot)]);
    if (l.curve > C.FAST) l.curve = C.LINEAR;
  }

  takeScene(arg: number) { if (this.link) this.takeSimple(this.link, C.SCENE_ACT, -1, arg); }
  takeFn(fn: number) { if (this.link) this.takeSimple(this.link, C.FN, -1, fn); }
  takeMod(n: number) { if (this.link) this.takeSimple(this.link, C.MOD_TRIG, -1, n); }

  takeMidi(program: boolean) {
    const l = this.link;
    if (!l || (l.action === C.MIDI && C.isPc(l) === program)) return;
    C.setMidi(l, program);
    if (l.curve > C.FAST) l.curve = C.LINEAR;
  }

  private takeSimple(l: CtlLink, action: number, slot: number, arg: number) {
    if (!C.unset(l) && l.action === action && l.arg === arg && (action !== C.BLOCK || l.slot === slot)) return;
    C.setSimple(l, action, slot, arg);
    if (l.curve > C.FAST) l.curve = C.LINEAR;
    if (action === C.MOD_TRIG) this.trigger(l, arg);
  }

  /** the action now starts modulator n (scr_target.c trigger): a footswitch's press holds its gate while down; an
   *  OFF modulator becomes an ADSR, another type is told it will not start */
  private trigger(l: CtlLink, n: number) {
    if (l.key < C.FOOTSWITCH_KEYS && l.when === C.PRESS && G.momentOk(this.table, this.gt, l)) l.when = C.MOMENT;
    if (!this.mods) return;
    const m = this.mods[n & 3];
    if (m.type === 'adsr') return;
    if (m.type === 'off') {
      this.mods[n & 3] = C.modDefault('adsr');
      studio.say(t('ctl.mod_made_adsr', { n: (n & 3) + 1 }));
    } else {
      studio.say(t('ctl.mod_not_adsr', { n: (n & 3) + 1 }), 'error');
    }
  }

  /** Only while held / Right away */
  flipMoment() {
    const l = this.link;
    if (l && this.momentOk) l.when = l.when === C.MOMENT ? C.PRESS : C.MOMENT;
  }

  /** Toggle: each press (a MIDI CC: each value from 64 up) flips the block by itself */
  flipToggle() {
    const l = this.link;
    if (!l || l.action !== C.BLOCK || C.isPedal(l.key)) return;
    l.arg = C.isToggle(l) ? C.CB_ON : C.CB_TOGGLE;
    if (C.isToggle(l) && l.when === C.MOMENT) l.when = C.PRESS;     // it flips on the press, never while held
  }

  /** Reversed: a block off while the switch is on */
  flipReverse() {
    const l = this.link;
    if (l && l.action === C.BLOCK && !C.isPedal(l.key)) l.arg = l.arg ? 0 : 1;
  }

  setCurve(v: number) { if (this.link) this.link.curve = ((v % 3) + 3) % 3; }

  /** the modulator's trigger links (indexes): what starts it */
  triggersOf(mod: number) {
    return this.table.links.flatMap((l, i) => (l.action === C.MOD_TRIG && (l.arg & 3) === mod && !C.isMod(l.key) ? [i] : []));
  }

  /** go to trigger i: its key, in one of its footswitch modes, the action picked */
  goTo(i: number) {
    const l = { ...this.table.links[i] };
    if (!this.table.links[i]) return;
    if (!C.everyMode(l.key) && !(l.modes & this.mode)) this.setMode(C.MODES.find((m) => l.modes & m.mode)?.mode ?? this.mode);
    if (C.isMidi(l.key) && !this.extra.includes(l.key)) this.extra = [...this.extra, l.key];
    this.setKey(l.key);
    const at = this.table.links.findIndex((x) => C.sameLink(x, l));
    if (at >= 0) this.select(at);
  }

  // ---------------------------------------------------------------- the overview (the footswitch map)
  /** what a key does in the mode, as the pedal's footswitch map says it: the first action that works (or the card's
   *  name), how many more, whether it is every preset's, and what holding it does */
  words(key: number): { name: string; global: boolean; more: number; hold: string; nothing: boolean } {
    const rows = G.rowsOf(this.table, this.gt, key, this.mode);
    const am = key < C.FOOTSWITCH_KEYS && this.alternateKey(key);
    const gate = !this.isGlobal && C.gates(this.table, this.glob, key, this.mode, this.mods, am);
    const acting = (w: G.Row) => G.rowItems(this.table, this.gt, w, am, gate)
      .filter((it) => !it.off && !C.unset(this.itemLink(it)) && this.itemLink(it).action !== C.NOTHING);
    const press = rows.filter((w) => !w.hold && !w.alt).flatMap(acting);
    const held = rows.filter((w) => w.hold).flatMap(acting);
    const first = press[0] ? this.itemLink(press[0]) : null;
    const label = key < C.FOOTSWITCH_KEYS ? this.table.label[key] : '';
    const hold = am ? t('ctl.hold_card', { what: 'F2' })
      : held.length ? t('ctl.hold_card', { what: C.brief(this.itemLink(held[0]), this.blocks, this.mods) }) : '';
    return { name: label || (first ? C.brief(first, this.blocks, this.mods) : ''), global: !!press[0]?.global,
             more: Math.max(0, press.length - 1), hold, nothing: !press.length && !held.length };
  }

  // ---------------------------------------------------------------- the footswitch cards
  /** the key's own colour in the mode shown (scene mode has its own); alt: its second function's (0 = the first's) */
  colourOf(key: number, alt = false) { return C.colourOf(this.table, key, this.mode, alt); }
  setColour(c: number, alt = false) {
    const scene = this.mode === C.SCENE;
    if (alt) {
      const a = scene ? C.altSceneColours(this.table) : C.altColours(this.table);
      a[this.key] = c;
      if (scene) this.table.altSceneColour = a;
      else this.table.altColour = a;
      return;
    }
    if (!scene) { this.table.colour[this.key] = c; return; }
    const sc = C.sceneColours(this.table);
    sc[this.key] = c;
    this.table.sceneColour = sc;
  }
  /** the key's card name (alt: its second function's), '' = from its actions */
  labelOf(key: number, alt = false) { return (alt ? this.table.altLabel?.[key] : this.table.label[key]) ?? ''; }
  /** the key's auto off as it plays here: an index of C.ALT_AUTO_SECONDS (0 = never), kept where its second function
   *  is decided (this table, or every preset's global one while the preset follows it) */
  get autoIndex() {
    const t = this.autoInherited && this.glob ? this.glob : this.table;
    return C.altAutos(t)[this.key];
  }
  /** a preset that follows every preset's second function: its auto off is changed there */
  get autoInherited() { return !this.isGlobal && this.keyMode < 0; }
  /** the next of never, 5, 10, 15, 30, 60 s (scr_controls.c step_auto); false = it is every preset's */
  stepAuto(): boolean {
    if (this.autoInherited) return false;
    const a = C.altAutos(this.table);
    a[this.key] = (a[this.key] + 1) % C.ALT_AUTO_SECONDS.length;
    this.table.altAuto = a;
    return true;
  }
  setLabel(text: string, alt = false) {
    const s = text.toUpperCase().slice(0, C.LABEL_LEN);
    if (!alt) { this.table.label[this.key] = s; return; }
    const a = C.altLabels(this.table);
    a[this.key] = s;
    this.table.altLabel = a;
  }

  // ---------------------------------------------------------------- modulators
  get mod(): ModSettings | null { return this.mods && C.isMod(this.key) ? this.mods[this.key - C.MOD1] : null; }

  setModType(type: ModSettings['type']) {
    const m = this.mod;
    if (!m || !this.mods) return;
    if (m.type === 'off' && type !== 'off') {
      this.mods[this.key - C.MOD1] = C.modDefault(type);
      return;
    }
    if (type === 'adsr' && m.type !== 'adsr') {            // the times the envelope left: the ADSR's own (scr_mods.c)
      const d = C.modDefault('adsr');
      Object.assign(m, { ...C.adsrOf({ ...d, ...m }), attack: d.attack, release: d.release });
    } else if (type === 'env') {                            // an ADSR's times may be out of the envelope's range
      m.attack = Math.min(2000, Math.max(1, m.attack));
      m.release = Math.min(5000, Math.max(10, m.release));
    }
    m.type = type;
  }
}

export const ctl = new Ctl();
