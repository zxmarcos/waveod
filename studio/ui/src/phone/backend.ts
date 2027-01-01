// Where the screens' calls go: the paired computer, through the app shell (host.ts), or the demonstration when no
// computer is paired or there is no shell (a browser).

import { EDIT, type Param, type PresetEntry } from '../lib/types';
import type { Action, LiveState } from './types';
import type { CompareResult } from '../lib/types';
import { Demo } from './demo';
import { ask, host, type Status } from './host';

export interface PhoneBackend {
  readonly demo: boolean;
  /** the paired computer's name */
  readonly name?: string;
  /** 'edit' and 'full' may store on the pedal; 'play' may not */
  level(): 'play' | 'edit' | 'full';
  liveState(): Promise<LiveState>;
  presets(): Promise<PresetEntry[]>;
  /** the stored preset `index` against the playing one: what differs, the stored value as `a` */
  compare(index: number): Promise<CompareResult>;
  block(slot: number): Promise<Param[]>;
  load(index: number): Promise<void>;
  edit(op: number, a?: number, b?: number, c?: number, value?: number, text?: string | null): Promise<{ result: number }>;
  runAction(action: Action): Promise<void>;
  /** a Studio operation by its name, for the advanced screens; the computer's own list decides what it allows */
  call<T>(name: string, ...args: unknown[]): Promise<T>;
  /** called when the state may have changed; returns the way to stop */
  watch(changed: () => void): () => void;
}

class Computer implements PhoneBackend {
  readonly demo = false;
  private status: Status;
  constructor(status: Status) { this.status = status; }

  get name() { return this.status.saved?.name ?? ''; }
  level() { return this.status.level; }
  async liveState(): Promise<LiveState> {
    this.status = await ask<Status>('status');
    const { link, state } = this.status;
    if (link.state === 'connected' && state) return state;
    return { pedal: { phase: link.state, message: link.message, code: link.code, version: '', protocol: 0 } };
  }
  presets() { return ask<PresetEntry[]>('presets'); }
  compare(index: number) { return ask<CompareResult>('call', 'compare', [index, -1]); }
  block(slot: number) { return ask<Param[]>('block', slot); }
  async load(index: number) { await ask('load', index); }
  edit(op: number, a = 0, b = 0, c = 0, value = 0, text: string | null = null) {
    return ask<{ result: number }>('edit', op, a, b, c, value, text);
  }
  async runAction(action: Action) { await ask('run_action', action); }
  call<T>(name: string, ...args: unknown[]) { return ask<T>('call', name, args); }
  watch(changed: () => void) {
    const event = (e: Event) => {
      const name = (e as CustomEvent<{ event: string }>).detail.event;
      if (name === 'state' || name === 'link') changed();
    };
    window.addEventListener('waveod', event);
    return () => window.removeEventListener('waveod', event);
  }
}

export const SAVE = EDIT.SAVE;

export async function connect(): Promise<PhoneBackend> {
  const query = new URLSearchParams(location.search);
  if (host && !query.has('demo')) {
    const status = await ask<Status>('status');
    if (status.saved) return new Computer(status);
  }
  return new Demo(query);
}
