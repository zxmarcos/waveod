// A pedal made up from the captured demo data, so the phone screens run with no pedal and no computer.
// ?level=play takes saving away; ?link=searching poses as a pedal that is not there.

import data from '../lib/demo.json';
import { DemoBackend } from '../lib/demo';
import type { SettingChanges } from '../lib/types';
import { EDIT, type CompareResult, type Param, type PresetEntry } from '../lib/types';
import type { PhoneBackend } from './backend';
import type { Action, LiveState } from './types';

interface Rig {
  volume: number;
  tempo: number;
  name: string;
  scene: { active: number; names: string[] };
  order: number[];
  blocks: { slot: number; on: boolean; menu: number; cell: number; name: string; type: string }[];
  params: Record<string, Param[]>;
}

const RIGS = data.rigs as unknown as Record<string, Rig>;
const labelOf = (i: number) => String(Math.floor(i / 4) + 1).padStart(2, '0') + 'ABCD'[i % 4];

export class Demo implements PhoneBackend {
  readonly demo = true;
  private entries: PresetEntry[] = structuredClone(data.presets as PresetEntry[]);
  private index = 0;
  private rig!: Rig;
  private stored!: Rig;                               // as opened, or as last saved
  private scenes: Set<number>[] = [];
  private modified = false;
  private listeners = new Set<() => void>();
  private taps: number[] = [];
  private studio = new DemoBackend();                 // Studio's own demonstration, for the catalog, settings and drums

  constructor(private query: URLSearchParams = new URLSearchParams()) { this.open(0); }

  private open(index: number) {
    const captured = RIGS[String(index)] ?? RIGS[String(index % Object.keys(RIGS).length)] ?? RIGS['0'];
    this.rig = structuredClone(captured);
    this.rig.name = this.entries[index]?.name ?? '';
    this.index = index;
    this.modified = false;
    // four scenes that differ, so that picking one shows
    const all = this.rig.blocks.map((b) => b.slot);
    this.scenes = [0, 1, 2, 3].map((n) => new Set(all.filter((s, i) => n === 0 || (i + n) % 4 !== 0)));
    this.rig.scene.active = 0;
    this.stored = structuredClone(this.rig);
  }

  private changed() { for (const l of this.listeners) l(); }

  level(): 'play' | 'edit' { return this.query.get('level') === 'play' ? 'play' : 'edit'; }

  watch(changed: () => void) {
    this.listeners.add(changed);
    return () => this.listeners.delete(changed);
  }

  async liveState(): Promise<LiveState> {
    const phase = this.query.get('link') ?? 'connected';
    const pedal = { phase, message: '', code: '', version: data.info.version, protocol: data.info.protocol };
    if (phase !== 'connected') return { pedal };
    const r = this.rig;
    return {
      pedal,
      preset: { index: this.index, label: labelOf(this.index), name: r.name, modified: this.modified },
      volume: r.volume,
      bpm: r.tempo,
      scene: structuredClone(r.scene),
      blocks: [...r.blocks].sort((a, b) => a.cell - b.cell)
        .map((b, i) => ({ slot: b.slot, position: i + 1, name: b.name, type: b.type, on: b.on, menu: b.menu })),
    };
  }

  async presets() {
    return this.entries.map((e, i) => ({ ...e, active: i === this.index }));
  }

  async compare(index: number): Promise<CompareResult> {
    const a = this.stored, b = this.rig;
    const side = { index, label: labelOf(index), name: b.name };
    const fields: CompareResult['fields'] = [];
    if (a.volume !== b.volume) fields.push({ key: 'volume', a: a.volume, b: b.volume });
    if (a.tempo !== b.tempo) fields.push({ key: 'bpm', a: a.tempo, b: b.tempo });
    const blocks = b.blocks.map((block) => {
      const was = a.blocks.find((x) => x.slot === block.slot)!;
      const params = (b.params[block.slot] ?? []).flatMap((p) => {
        const old = a.params[block.slot].find((x) => x.k === p.k)!;
        return old.value === p.value ? [] : [{ name: p.name, a: old.text, b: p.text }];
      });
      const moved = params.length > 0 || was.on !== block.on;
      return { menu: block.menu, name: block.name, status: moved ? 'changed' as const : 'same' as const,
               on: [was.on, block.on], moved: false, params };
    });
    return { a: side, b: { ...side, index: -1 }, fields, blocks, routing: false, scenes: false, controls: false,
             mods: false, same: false };
  }

  async block(slot: number) { return structuredClone(this.rig.params[slot] ?? []); }

  async call<T>(name: string, ...args: unknown[]): Promise<T> {
    const [a, b] = args as number[];
    const r = this.rig;
    let out: unknown;
    if (name === 'rig') out = { blocks: structuredClone(r.blocks), route: { mode: 0, split: 0, merge: 6, joints: [] } };
    else if (name === 'catalog') out = await this.studio.catalog(a);
    else if (name === 'settings') out = await this.studio.settings();
    else if (name === 'set_settings') out = await this.studio.setSettings(args[0] as SettingChanges);
    else if (name === 'drums') out = await this.studio.drums();
    else if (name === 'drum_play') out = await this.studio.drumPlay(args[0] as number | null, b === 1 || !!args[1]);
    else if (name === 'move') {
      const [entry] = this.entries.splice(a, 1);
      this.entries.splice(b, 0, entry);
      this.entries.forEach((e, i) => (e.index = i));
    } else throw new Error(name);
    return out as T;
  }

  // the chain's edits, as far as the demonstration shows them
  private async chain(op: number, a: number, b: number, c: number, text: string | null): Promise<boolean> {
    const r = this.rig;
    const block = r.blocks.find((x) => x.slot === a);
    const model = async (menu: number, index: number) => (await this.studio.catalog(menu)).find((x) => x.index === index)!;
    if (op === EDIT.ON && block) block.on = !!b;
    else if (op === EDIT.MOVE && block) {
      const other = r.blocks.find((x) => x.cell === b);
      if (other) other.cell = block.cell;
      block.cell = b;
    } else if (op === EDIT.REMOVE && block) r.blocks.splice(r.blocks.indexOf(block), 1);
    else if (op === EDIT.REPLACE && block) {
      const m = await model(b, c);
      Object.assign(block, { menu: b, name: m.name, type: m.type });
      r.params[a] = [];
    } else if (op === EDIT.PLACE) {
      const m = await model(b, c);
      const slot = [...Array(12).keys()].find((s) => !r.blocks.some((x) => x.slot === s));
      if (slot === undefined) return false;
      r.blocks.push({ slot, on: true, menu: b, cell: a, name: m.name, type: m.type });
      r.params[slot] = [];
    } else if (op === EDIT.NAME && text !== null) r.name = text;
    else if (op === EDIT.SCENE_NAME && text !== null) r.scene.names[a] = text;
    else if (op === EDIT.SCENE_COPY) this.scenes[b] = new Set(this.scenes[a]);
    else if (op !== EDIT.ROUTE && op !== EDIT.MODE && op !== EDIT.SCENE_REVERT) return false;
    return true;
  }

  async load(index: number) {
    this.open(index);
    this.changed();
  }

  async edit(op: number, a = 0, b = 0, c = 0, value = 0, text: string | null = null) {
    const r = this.rig;
    if (op === EDIT.VOLUME) r.volume = a;
    else if (op === EDIT.BPM) r.tempo = a;
    else if (op === EDIT.PARAM) {
      const p = r.params[a]?.find((x) => x.k === b);
      if (!p) return { result: -21 };
      p.value = value;
      p.text = p.options.length ? p.options[value] ?? '' : p.text.replace(/-?\d+(\.\d+)?/, String(value));
    } else if (op === EDIT.SAVE) {
      if (this.level() === 'play') return { result: -21 };
      this.modified = false;
      if (a !== this.index) this.entries[a] = { ...this.entries[a], name: r.name, origin: 0, place: 0 };
      this.stored = structuredClone(r);
      this.changed();
      return { result: 0 };
    } else if (!await this.chain(op, a, b, c, text)) return { result: -21 };
    this.modified = true;
    this.changed();
    return { result: 0 };
  }

  async runAction(action: Action) {
    const r = this.rig;
    if (action.type === 'preset') return this.load(action.index);
    if (action.type === 'preset_step') return this.load((this.index + action.by + this.entries.length) % this.entries.length);
    if (action.type === 'scene') {
      r.scene.active = action.n;
      for (const b of r.blocks) b.on = this.scenes[action.n].has(b.slot);
    } else if (action.type === 'block') {
      const b = [...r.blocks].sort((x, y) => x.cell - y.cell)[action.position - 1];
      if (!b) return;
      b.on = action.set === 'toggle' ? !b.on : action.set === 'on';
      this.scenes[r.scene.active][b.on ? 'add' : 'delete'](b.slot);
      this.modified = true;
    } else if (action.type === 'knob') {
      // the demonstration's quick knob 1 is the volume, 2 and 3 turn nothing
      if (action.n === 1) r.volume = action.value;
      this.modified = true;
    } else if (action.type === 'tap') {
      const now = performance.now();
      this.taps = [...this.taps.filter((t) => now - t < 2000), now];
      if (this.taps.length > 1) {
        const gap = (now - this.taps[0]) / (this.taps.length - 1);
        r.tempo = Math.min(300, Math.max(40, Math.round(60000 / gap)));
      }
    }
    this.changed();
  }
}
