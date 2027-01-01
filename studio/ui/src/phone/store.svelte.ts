// The screens' state: what the pedal plays, and what the player is looking at.

import type { CompareResult, Param, PresetEntry } from '../lib/types';
import { errorText } from '../lib/api';
import { t } from '../lib/i18n.svelte';
import { SAVE, type PhoneBackend } from './backend';
import type { Action, Kind, LiveState } from './types';

/** what is waiting for a yes */
export type Ask = { kind: 'save' } | { kind: 'revert' } | { kind: 'unlock' } | { kind: 'discard'; action: Action };

class Remote {
  backend: PhoneBackend | null = null;
  state = $state<LiveState | null>(null);
  presets = $state<PresetEntry[]>([]);
  view = $state<Kind>((localStorage.getItem('phone.view') as Kind) || 'presets');
  bank = $state(0);                                   // the bank shown, which browsing moves without loading
  ask = $state<Ask | null>(null);
  params = $state<Record<number, Param[]>>({});      // each block's settings, by slot
  selected = $state<number | null>(null);             // the block a phone shows the settings of
  style = $state<'knobs' | 'sliders'>(localStorage.getItem('phone.style') === 'sliders' ? 'sliders' : 'knobs');
  wide = $state(false);                               // a tablet: room for every block and for Configuration
  listing = $state(false);
  advanced = $state(localStorage.getItem('phone.advanced') === 'on');   // the Advanced tab is offered
  advancedOpen = $state(false);                       // and is the one shown
  version = $state(0);                                // moves with every change made here, for what reads the chain
  error = $state('');
  diff = $state<CompareResult | null>(null);          // the stored preset against the playing one
  touched = $state<Record<string, boolean>>({});      // what this device changed since the preset was clean
  quick = $state<(number | null)[]>([null, null, null]);   // the quick knobs: the pedal does not say where they are

  // the stored preset's values, noted while the playing ones are known to equal them: what a single knob goes back to
  private kept = $state<Record<string, number>>({});
  private keptOf: number | undefined;
  private paramsOf = '';
  private diffOf = '';
  private changes = 0;                                // sent by this device: each one asks for a new comparison
  private reading = false;
  private again = false;
  private pending = new Map<string, () => Promise<unknown>>();
  private sending = false;

  get connected() { return this.state?.pedal.phase === 'connected'; }
  get canSave() { return !!this.backend && this.backend.level() !== 'play'; }

  async start(backend: PhoneBackend) {
    this.backend = backend;
    const tablet = matchMedia('(min-width: 700px) and (min-height: 600px)');
    this.wide = tablet.matches;
    tablet.addEventListener('change', () => (this.wide = tablet.matches));
    backend.watch(() => this.refresh());
    await this.refresh();
  }

  useAdvanced(on: boolean) {
    this.advanced = on;
    if (!on) this.advancedOpen = false;
    localStorage.setItem('phone.advanced', on ? 'on' : 'off');
  }

  /** a change to the preset's build (blocks, routing, names, places): everything read is read again */
  async change(call: (b: PhoneBackend) => Promise<unknown>): Promise<boolean> {
    const b = this.backend;
    if (!b) return false;
    let ok = false;
    try {
      const r = await call(b) as { result?: number } | undefined;
      ok = !(r?.result !== undefined && r.result < 0);
      this.error = ok ? '' : t('phone.err_refused');
    } catch (e) {
      this.error = errorText(e);
    }
    const failed = this.error;
    this.changes++;
    this.paramsOf = '';
    this.kept = {};
    try { this.presets = await b.presets(); } catch { /* the next refresh says */ }
    await this.refresh();
    if (!ok) this.error = failed;
    this.version++;
    return ok;
  }

  show(view: Kind) {
    this.advancedOpen = false;
    this.view = view;
    localStorage.setItem('phone.view', view);
  }

  async refresh() {
    if (!this.backend) return;
    if (this.reading) { this.again = true; return; }
    this.reading = true;
    try {
      do {
        this.again = false;
        const before = this.state?.preset?.index;
        const state = await this.backend.liveState();
        const moved = state.preset && state.preset.index !== before;
        // the names are read again when the preset moves: they may have changed on the pedal
        if (moved) {
          this.presets = await this.backend.presets();
          this.bank = Math.floor(state.preset!.index / 4);
          this.selected = null;
          this.quick = [null, null, null];
          this.touched = {};
        }
        if (!state.preset?.modified) this.touched = {};
        this.state = state;
        await this.readParams(state);
        await this.readDiff(state);
        this.note(state);
      } while (this.again);
      this.error = '';
    } catch (e) {
      this.error = errorText(e);
    } finally {
      this.reading = false;
    }
  }

  private async attempt(call: () => Promise<unknown>) {
    try {
      const r = await call() as { result?: number } | undefined;
      if (r?.result) this.error = t('phone.err_refused');
      else this.error = '';
    } catch (e) {
      this.error = errorText(e);
    }
    await this.refresh();
  }

  /** a tile: changing preset with unsaved changes asks first */
  run(action: Action) {
    const b = this.backend;
    if (!b) return;
    const leaves = action.type === 'preset_step' || (action.type === 'preset' && action.index !== this.state?.preset?.index);
    if (leaves && this.state?.preset?.modified) { this.ask = { kind: 'discard', action }; return; }
    this.listing = false;
    this.attempt(() => b.runAction(action));
  }

  confirm() {
    const ask = this.ask;
    const b = this.backend;
    this.ask = null;
    if (!ask || !b) return;
    if (ask.kind === 'revert' && this.state?.preset) {
      const { index } = this.state.preset;             // loading the preset again drops the changes
      this.touched = {};
      this.quick = [null, null, null];
      this.attempt(() => b.load(index));
    } else if (ask.kind === 'discard') {
      this.listing = false;
      this.attempt(() => b.runAction(ask.action));
    } else if (ask.kind === 'save' && this.state?.preset) {
      const { index, name } = this.state.preset;
      this.attempt(() => b.edit(SAVE, index, 0, 0, 0, name));
    }
  }

  /** a dragged value: only the latest of each control is sent, one call at a time, so nothing queues up */
  set(key: string, call: (b: PhoneBackend) => Promise<unknown>) {
    const b = this.backend;
    if (!b) return;
    this.pending.set(key, () => call(b));
    this.changes++;
    this.touched[key] = true;
    if (!this.sending) this.drain();
  }

  private async drain() {
    this.sending = true;
    while (this.pending.size) {
      const [key, call] = this.pending.entries().next().value!;
      this.pending.delete(key);
      await this.attempt(call);
    }
    this.sending = false;
    await this.refresh();                             // what the changes moved, and what now differs
  }

  private async readDiff(state: LiveState) {
    const preset = state.preset;
    if (!preset?.modified) { this.diff = null; this.diffOf = ''; return; }
    if (this.sending) return;
    const key = `${preset.index}:${this.changes}:${state.gen}:${state.loads}:${state.volume}:${state.bpm}:${state.blocks?.map((b) => +b.on)}`;
    if (key === this.diffOf) return;
    this.diffOf = key;
    try {
      this.diff = await this.backend!.compare(preset.index);
    } catch {
      this.diff = null;                               // an older computer: only what this device changed is marked
    }
  }

  /** the stored value of volume or tempo, when the playing one differs */
  savedField(key: 'volume' | 'bpm'): number | undefined {
    const f = this.diff?.fields.find((x) => x.key === key);
    return f ? Number(f.a) : undefined;
  }

  savedBlock(name: string) { return this.diff?.blocks.find((x) => x.name === name && x.status !== 'same'); }

  /** marked because this device changed it: only where the comparison cannot tell (none, or scene values) */
  marked(key: string) { return !!this.touched[key] && (!this.diff || this.diff.scenes); }

  blockChanged(slot: number, name: string) {
    return !!this.savedBlock(name) || Object.keys(this.touched).some((k) => k.startsWith(`${slot}:`) && this.marked(k));
  }

  private keys(slot: number, k: number) { return `${this.state?.scene?.active}:${slot}:${k}`; }

  /** true while a value the comparison does not list is the stored one */
  private get comparable() { return !this.state?.preset?.modified || (!!this.diff && !this.diff.scenes); }

  private note(state: LiveState) {
    if (this.sending || !state.preset) return;
    if (state.preset.index !== this.keptOf) { this.kept = {}; this.keptOf = state.preset.index; }
    if (!this.comparable) return;
    // while the preset is changed, only what is not noted yet and not changed here: a noted value is never replaced
    // by a changed one
    const clean = !state.preset.modified;
    const keep = (key: string, touched: string, value: number, differs: boolean) => {
      if (clean || (this.kept[key] === undefined && !this.touched[touched] && !differs)) this.kept[key] = value;
    };
    keep('volume', 'volume', state.volume!, this.savedField('volume') !== undefined);
    keep('bpm', 'bpm', state.bpm!, this.savedField('bpm') !== undefined);
    for (const block of state.blocks ?? []) {
      const differs = clean ? [] : this.diff!.blocks.filter((x) => x.name === block.name).flatMap((x) => x.params);
      for (const p of this.params[block.slot] ?? []) {
        keep(this.keys(block.slot, p.k), `${block.slot}:${p.k}`, p.value, differs.some((x) => x.name === p.name));
      }
    }
  }

  keptParam(slot: number, k: number): number | undefined { return this.kept[this.keys(slot, k)]; }
  keptField(key: 'volume' | 'bpm'): number | undefined { return this.savedField(key) ?? this.kept[key]; }

  /**
   * How a control shows against the stored preset. A changed one can always be put back: to its stored value where
   * that is known (`saved`), otherwise by reverting the whole preset, which asks first.
   */
  mark(key: string, now: number, saved: number | undefined, differs: string | undefined, write: (v: number) => void) {
    const changed = !!this.state?.preset?.modified &&
      (differs !== undefined || (saved !== undefined ? now !== saved : this.marked(key)));
    if (!changed) return { changed };
    if (saved !== undefined && saved !== now) return { changed, saved: differs ?? String(saved), revert: () => write(saved) };
    return { changed, saved: t('phone.revert'), revert: () => { this.ask = { kind: 'revert' }; } };
  }

  /** a turned quick knob: the pedal does not say what it moved, so it goes back with the whole preset */
  markQuick(n: 1 | 2 | 3) {
    if (this.quick[n - 1] === null || !this.state?.preset?.modified) return { changed: false };
    return { changed: true, saved: t('phone.revert'), revert: () => { this.ask = { kind: 'revert' }; } };
  }

  turnQuick(n: 1 | 2 | 3, value: number) {
    this.quick[n - 1] = value;
    this.set(`knob:${n}`, (b) => b.runAction({ type: 'knob', n, value }));
  }

  /** the blocks' settings, read again only when they can have changed as a whole: another preset, scene or chain */
  private async readParams(state: LiveState) {
    const slots = (state.blocks ?? []).map((b) => b.slot);
    // while this device is changing a value, the change it caused is not a reason to read everything again
    if (this.sending) return;
    const key = `${state.preset?.index}:${state.scene?.active}:${state.loads}:${state.gen}:${slots}`;
    if (key === this.paramsOf) return;
    const params: Record<number, Param[]> = {};
    for (const slot of slots) params[slot] = await this.backend!.block(slot);
    this.params = params;
    this.paramsOf = key;
  }

  useStyle(style: 'knobs' | 'sliders') {
    this.style = style;
    localStorage.setItem('phone.style', style);
  }
}

export const remote = new Remote();
