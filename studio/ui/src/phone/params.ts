// One block parameter as a control: turning it, and how it shows against the stored preset. Used by the blocks'
// settings (Params.svelte) and the quick knobs (QuickKnobs.svelte).

import { EDIT, type Param } from '../lib/types';
import { remote } from './store.svelte';

const stored = (block: string, p: Param) => remote.savedBlock(block)?.params.find((x) => x.name === p.name)?.a;

export function change(slot: number, p: Param, v: number) {
  p.value = v;
  p.text = p.options.length ? p.options[v] ?? '' : p.text.replace(/-?\d+([.,]\d+)?/, String(Number(v.toFixed(3))));
  remote.set(`${slot}:${p.k}`, (b) => b.edit(EDIT.PARAM, slot, p.k, 0, v));
}

// the stored value as a number, only when it is certain: an option's place, or a text that is the value itself
// followed by the same unit as the playing one's
function number(p: Param, text: string): number | undefined {
  if (p.options.length) return p.options.indexOf(text) < 0 ? undefined : p.options.indexOf(text);
  const split = (s: string) => /^([+-]?\d+(?:\.\d+)?)(.*)$/.exec(s);
  const now = split(p.text), was = split(text);
  return now && was && Number(now[1]) === p.value && now[2] === was[2] ? Number(was[1]) : undefined;
}

/** Control's `changed`, `saved` and `revert`: the noted value, or the stored text read as a number */
export function markParam(slot: number, block: string, p: Param) {
  const text = stored(block, p);
  const saved = remote.keptParam(slot, p.k) ?? (text === undefined ? undefined : number(p, text));
  const m = remote.mark(`${slot}:${p.k}`, p.value, saved, text, (v) => change(slot, p, v));
  // an option goes by its name, not its place
  if (p.options.length && saved !== undefined && m.saved === String(saved)) m.saved = p.options[saved];
  return m;
}
