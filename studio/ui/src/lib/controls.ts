// The control table (waveod_studio/controls.py, the pedal's model/control.c): links "key -> what" per footswitch
// mode, and a name and LED colour per footswitch. The same rules as the classic editor (ui/controlsview.py), so a
// table edited here is the one the pedal's CONTROLES / PARA ONDE screens would make.

import { isAny, t, type MsgKey } from './i18n.svelte';
import type { CtlBlock, CtlLink, CtlParam, CtlTable, ModSettings } from './types';

// keys
export const A = 0, B = 1, C = 2, D = 3, BANK_DOWN = 4, BANK_UP = 5;
export const COMBO = 6;                                  // .. +3: A+B, B+C, C+D, BANK- + BANK+
export const AGAIN = 10, TOE = 11, EXP1A = 12, EXP1B = 13, EXP2 = 14, MOD1 = 15;
/** the EXP 2 jack's footswitches (GLOBAL > EXP 2 jack): every mode, but press / hold / while held like A-D */
export const EXT1 = MOD1 + 4, EXT2 = EXT1 + 1;
export const KEY_COUNT = EXT2 + 1;
export const MIDI_KEY = 0x80;
export const FOOTSWITCH_KEYS = 6;
// modes (bits), when, actions, curves, flags
export const PRESET = 1, STOMP = 2, SCENE = 4, ALL = 7;
export const PRESS = 0, HOLD = 1, MOMENT = 2;
export const NONE = 0, FN = 1, BLOCK = 2, PARAM = 3, SCENE_ACT = 4, MIDI = 5, NOTHING = 6;
/** triggers ADSR modulator arg (slot -1; the preset's table only) */
export const MOD_TRIG = 7;
export const LINEAR = 0, SLOW = 1, FAST = 2;
export const CF_ORDER = 1, CF_PC = 2;
/** an ALTERNATE footswitch's second function (A-D, BANK -/+): its links play instead of the others once the key is
 *  held 2 s on the pedal, until it is held 2 s again; a FREE key keeps them but they do nothing */
export const CF_ALT = 4;
/** CtlTable.keymode[key] (fw/preset_format.h): the mode's bit = ALTERNATE in that footswitch mode, clear = FREE;
 *  KM_SET(mode) = a preset sets it (else the global table's counts) */
export const KM_SET = (mode: number) => mode << 4;
export const SCENE_NEXT = 0xfe, SCENE_PREV = 0xfd;
export const SCENE_COUNT = 4, CONTROL_MAX = 48, LABEL_LEN = 8, KNOBS = 15;

// the texts are the shared catalog's (i18n/): getters and functions, so a page shows them in the language now
const KEY_NAMES: (string | MsgKey)[] = ['A', 'B', 'C', 'D', 'BANK −', 'BANK +', 'A + B', 'B + C', 'C + D', 'shared.key.banks',
                          'shared.key.again', 'shared.key.toe', 'EXP 1A', 'EXP 1B', 'EXP 2', 'MOD 1', 'MOD 2', 'MOD 3', 'MOD 4',
                          'shared.key.ext1', 'shared.key.ext2'];
export const MODES = [
  { mode: PRESET, get label() { return t('ctl.mode_preset'); }, get name() { return t('ctl.mode_name_preset'); } },
  { mode: STOMP, get label() { return t('ctl.mode_stomp'); }, get name() { return t('ctl.mode_name_stomp'); } },
  { mode: SCENE, get label() { return t('ctl.mode_scenes'); }, get name() { return t('ctl.mode_name_scenes'); } },
];
export const modeName = (mode: number) => MODES.find((m) => m.mode === mode)?.name ?? '?';
const WHEN_KEYS: MsgKey[] = ['ctl.when_press', 'ctl.when_hold', 'ctl.when_moment'];
const CURVE_KEYS: MsgKey[] = ['shared.curve.linear', 'shared.curve.slow', 'shared.curve.fast'];
const COLOUR_KEYS: MsgKey[] = ['shared.colour.auto', 'shared.colour.red', 'shared.colour.green', 'shared.colour.yellow',
                               'shared.colour.blue', 'shared.colour.magenta', 'shared.colour.cyan', 'shared.colour.white'];
export const whenNames = () => WHEN_KEYS.map((k) => t(k));
export const curveNames = () => CURVE_KEYS.map((k) => t(k));
export const colourNames = () => COLOUR_KEYS.map((k) => t(k));
/** the LED colours as the page draws them (0: the block's own colour, picked by the pedal) */
export const COLOUR_CSS = ['transparent', '#ff4d4a', '#39d36b', '#ffd53d', '#3d8bff', '#ff4dd2', '#3de0ff', '#f2f2f2'];

// footswitch functions (enum fs_function), in the order the pedal offers them (ui_functions in ui/ui.c)
const FUNCTION_NAMES: [number, string | MsgKey][] = [
  [8, 'shared.fn.tap'], [36, 'shared.fn.tap_toggle'], [7, 'shared.fn.tuner'], [5, 'shared.fn.looper'], [6, 'shared.fn.drum'], [19, 'shared.fn.drum_prev'],
  [18, 'shared.fn.drum_next'], [20, 'shared.fn.exp_ab'], [12, 'shared.fn.preset_down'], [11, 'shared.fn.preset_up'],
  [10, 'shared.fn.bank_down'], [9, 'shared.fn.bank_up'], [17, 'shared.fn.bank_menu'], [13, 'PRESET A'],
  [14, 'PRESET B'], [15, 'PRESET C'], [16, 'PRESET D'], [23, 'shared.fn.mode'],
];
/** a catalog key's text, or the text itself (the names every language writes alike) */
const word = (k: string | MsgKey) => (k.startsWith('shared.') ? t(k as MsgKey) : k);
export const functions = (): [number, string][] => FUNCTION_NAMES.map(([fn, k]) => [fn, word(k)]);
const FN_NAMES: Record<number, string | MsgKey> = Object.fromEntries([
  ...FUNCTION_NAMES, [0, '-'], [1, 'CTRL 1'], [2, 'CTRL 2'], [3, 'CTRL 3'], [4, 'CTRL 4'],
]);

export const midiCcOk = (cc: number) => Number.isInteger(cc) && cc > 0 && cc < 128 && cc !== 68 && cc !== 69;
export const isMidi = (key: number) => key >= MIDI_KEY;
export const isPedal = (key: number) => key >= EXP1A && key <= EXP2;
export const isMod = (key: number) => key >= MOD1 && key < MOD1 + 4;
export const isExt = (key: number) => key === EXT1 || key === EXT2;
/** a pedal, a MIDI CC or a modulator: its links follow a position (heel / toe values, a curve) */
export const sweeps = (key: number) => isPedal(key) || isMidi(key) || isMod(key);
/** the toe switch, the pedals, the modulators, MIDI and the external footswitches work in every mode */
export const everyMode = (key: number) => key >= TOE;
/** every-mode keys take presses only, but the external footswitches (press / hold / while held) */
export const pressOnly = (key: number) => everyMode(key) && !isExt(key);
export const keyName = (key: number) =>
  isMidi(key) ? `MIDI CC ${key - MIDI_KEY}` : KEY_NAMES[key] !== undefined ? word(KEY_NAMES[key]) : '?';
export const fnName = (fn: number) => (FN_NAMES[fn] !== undefined ? word(FN_NAMES[fn]) : t('ctl.fn_unknown', { n: fn }));
export const isPc = (l: CtlLink) => l.action === MIDI && !!(l.flags & CF_PC);
/** a link may be in the global table: nothing tied to a preset's blocks */
export const globalOk = (l: CtlLink) => l.action === FN || l.action === SCENE_ACT || l.action === MIDI;

export function link(key: number, modes: number, when: number, action: number, slot = -1, arg = 0): CtlLink {
  return { key, modes, when, action, slot, arg, curve: LINEAR, flags: 0, off: 0, on: 0 };
}
export const copyLink = (l: CtlLink): CtlLink => ({ ...l });
export const copyTable = (t: CtlTable): CtlTable =>
  ({ links: t.links.map(copyLink), colour: [...t.colour], label: [...t.label], keymode: keymodes(t),
     sceneColour: sceneColours(t) });
/** the table's scene mode colours, six of them (a table from before them: automatic) */
export const sceneColours = (t: CtlTable) => [0, 1, 2, 3, 4, 5].map((k) => (t.sceneColour?.[k] ?? 0) & 7);
/** the colour array a table keeps for a footswitch mode (scene mode its own, preset and stomp mode share one) */
export const colourOf = (t: CtlTable, key: number, mode: number) =>
  ((mode === SCENE ? t.sceneColour?.[key] : t.colour[key]) ?? 0) & 7;
/** the table's keys' modes, six of them (a table from before them: every key FREE) */
export const keymodes = (t: CtlTable) => Array.from({ length: FOOTSWITCH_KEYS }, (_, k) => (t.keymode?.[k] ?? 0) & 0x77);

// ---------------------------------------------------------------------- queries
/** the keys that may be ALTERNATE (two functions, CF_ALT): the footswitches */
export const hasFunctions = (key: number) => key >= 0 && key < FOOTSWITCH_KEYS;
/** a link of the key's second function (alt) or of its first one (the other keys have the first one only) */
const inFunction = (l: CtlLink, alt: boolean) => !!(l.flags & CF_ALT) === (alt && hasFunctions(l.key));

/** a key's mode in table t: 1 ALTERNATE, 0 FREE, -1 the global table's (a preset that did not set it; isGlobal: t
 *  is the global table, never -1) */
export function keyMode(t: CtlTable, key: number, mode: number, isGlobal: boolean): number {
  if (!hasFunctions(key)) return 0;
  const m = t.keymode?.[key] ?? 0;
  if (!isGlobal && !(m & KM_SET(mode))) return -1;
  return m & mode ? 1 : 0;
}

export function setKeyMode(t: CtlTable, key: number, mode: number, value: number) {
  if (!hasFunctions(key)) return;
  t.keymode = keymodes(t);
  let m = t.keymode[key] & ~(mode | KM_SET(mode));
  if (value >= 0) m |= KM_SET(mode) | (value ? mode : 0);
  t.keymode[key] = m;
}

/** the key is ALTERNATE in `mode` as the pedal plays table t (glob: the global table, null when t is it): two
 *  functions, only press links act */
export function alternate(t: CtlTable, glob: CtlTable | null, key: number, mode: number): boolean {
  const v = keyMode(t, key, mode, !glob);
  return (v < 0 ? (glob ? keyMode(glob, key, mode, true) : 0) : v) === 1;
}

/** a link that does something in its key's mode (alternate: an ALTERNATE key's, whose long press and while-down
 *  links do nothing) */
export const acts = (l: CtlLink, alternated: boolean) => !alternated || l.when === PRESS;

/** table indexes of key's links in `mode` (every mode for the keys that have no modes), of its first function
 *  or (alt) its second one */
export function linksOf(t: CtlTable, key: number, mode: number, alt = false): number[] {
  const out: number[] = [];
  t.links.forEach((l, i) => {
    if (l.key === key && (everyMode(key) || l.modes & mode) && inFunction(l, alt)) out.push(i);
  });
  return out;
}
export const midiKeys = (t: CtlTable) => [...new Set(t.links.filter((l) => isMidi(l.key)).map((l) => l.key))].sort((a, b) => a - b);

/** a key's group in `mode` (the links that act, model/control.c): a FREE key's press (and while down) links, or
 *  its long press ones; an ALTERNATE key's (alternated) press links, none for the long press */
export const group = (t: CtlTable, key: number, mode: number, hold: boolean, alt = false, alternated = false) =>
  linksOf(t, key, mode, alt).filter((i) =>
    alternated ? !hold && t.links[i].when === PRESS : (t.links[i].when === HOLD) === hold);

/** indexes in the global table of key's links that run in a preset with `t`: the groups it has no link in */
export function inherited(t: CtlTable, glob: CtlTable | null, key: number, mode: number, alt = false,
                          alternated = false): number[] {
  if (!glob) return [];
  const out: number[] = [];
  for (const hold of [false, true])
    if (!group(t, key, mode, hold, alt, alternated).length) out.push(...group(glob, key, mode, hold, alt, alternated));
  return out;
}

/** [link, fromGlobal] key does in `mode` (NOTHING links and those that do nothing left out) */
export function runs(t: CtlTable, glob: CtlTable | null, key: number, mode: number, alt = false,
                     alternated = false): [CtlLink, boolean][] {
  const out: [CtlLink, boolean][] = linksOf(t, key, mode, alt).map((i) => [t.links[i], false]);
  for (const i of inherited(t, glob, key, mode, alt, alternated)) out.push([glob!.links[i], true]);
  return out.filter(([l]) => l.action !== NOTHING && acts(l, alternated));
}

// ---------------------------------------------------------------------- changes (in place)
export class TableFull extends Error {
  constructor() { super(t('ctl.table_full', { max: CONTROL_MAX })); }
}

/** link i made `mode`'s own: a link shared with other modes splits (the copy right after it); its index */
export function own(t: CtlTable, i: number, mode: number): number {
  const l = t.links[i];
  if (everyMode(l.key) || l.modes === mode) return i;
  if (t.links.length >= CONTROL_MAX) throw new TableFull();
  const c = { ...l, modes: mode };
  l.modes &= ~mode;
  t.links.splice(i + 1, 0, c);
  return i + 1;
}

export function add(t: CtlTable, l: CtlLink): number {
  if (t.links.length >= CONTROL_MAX) throw new TableFull();
  t.links.push(l);
  return t.links.length - 1;
}

/** the link out of `mode` (out of the table when that was its only mode) */
export function remove(t: CtlTable, i: number, mode: number) {
  const l = t.links[i];
  if (!everyMode(l.key) && l.modes !== mode && l.modes & mode) l.modes &= ~mode;
  else t.links.splice(i, 1);
}

const sameLink = (a: CtlLink, b: CtlLink) =>
  a.key === b.key && a.when === b.when && a.action === b.action && a.slot === b.slot && a.arg === b.arg &&
  a.curve === b.curve && a.flags === b.flags && a.off === b.off && a.on === b.on;

/** link i out of the table with every link like it on its key (the same link in the key's other modes, split when
 *  it was picked in one): the global table's removal, a function off a key everywhere (the pedal's
 *  preset_control_remove_alike); how many links went */
export function removeAlike(t: CtlTable, i: number): number {
  const l = t.links[i];
  if (!l) return 0;
  const before = t.links.length;
  t.links = t.links.filter((x) => !sameLink(x, l));
  return before - t.links.length;
}

/** the functions' first choice: no function, the link removed (the pedal's NENHUMA (REMOVER)) */
export const REMOVE_CHOICE = 'none';

/** a link that does nothing yet (the pedal's + NOVA LIGAÇÃO): the editor gives it a destination */
export const newLink = (key: number, mode: number, alt = false) =>
  ({ ...link(key, everyMode(key) ? ALL : mode, PRESS, FN, -1, 0), flags: alt && hasFunctions(key) ? CF_ALT : 0 });
/** a link still without a destination (left out when the table is written) */
export const unset = (l: CtlLink) => l.action === FN && l.arg === 0;

// ---------------------------------------------------------------------- parameters
export function paramFmt(p: CtlParam, v: number): string {
  const step = p.step > 0 ? p.step : 1;
  if (Math.abs(step - Math.round(step)) < 1e-6 && Math.abs(p.min - Math.round(p.min)) < 1e-6) return `${Math.round(v)}`;
  return v.toFixed(step >= 0.1 - 1e-6 ? 1 : 2);
}
export function quantize(p: CtlParam, v: number): number {
  const step = p.step > 0 ? p.step : 1;
  v = Math.min(Math.max(v, p.min), p.max);
  const n = Math.floor((v - p.min) / step + 0.5);
  return Math.min(p.min + n * step, p.max);
}
export const blockOf = (blocks: CtlBlock[], slot: number) => blocks.find((b) => b.slot === slot);

/** the parameter a parameter link moves */
export function linkParam(l: CtlLink, blocks: CtlBlock[]): CtlParam | undefined {
  const blk = blockOf(blocks, l.slot);
  if (!blk || l.action !== PARAM) return undefined;
  if (l.flags & CF_ORDER) return blk.params[l.arg];
  return blk.params.find((p) => p.knob === l.arg);
}

/** a parameter link with the pedal's defaults: a pedal or a MIDI CC sweeps the whole range, a key goes from the
 *  value now (the slot's stored knob) to the other end */
export function setParam(l: CtlLink, blk: CtlBlock, p: CtlParam, knobs?: number[]) {
  l.action = PARAM; l.slot = blk.slot; l.arg = p.knob;
  l.flags &= ~(CF_ORDER | CF_PC);
  if (sweeps(l.key)) {
    l.off = p.min; l.on = p.max;
  } else {
    const now = knobs && p.knob < knobs.length ? knobs[p.knob] : p.min;
    l.off = now;
    l.on = now < p.max ? p.max : p.min;
  }
}

/** a MIDI out link with the pedal's defaults (control_set_midi) */
export function setMidi(l: CtlLink, program: boolean) {
  const channel = l.action === MIDI ? l.slot & 15 : 0;
  l.action = MIDI; l.slot = channel;
  l.arg = program ? 0 : isMidi(l.key) ? l.key - MIDI_KEY : 80;
  l.flags = (l.flags & CF_ALT) | (program ? CF_PC : 0);
  l.off = 0; l.on = 127;
}

/** a block, scene or function link */
export function setSimple(l: CtlLink, action: number, slot: number, arg: number) {
  l.action = action; l.slot = action === BLOCK ? slot : -1; l.arg = arg; l.flags &= CF_ALT;
}

// ---------------------------------------------------------------------- text (the pedal's words)
export const sceneText = (arg: number, names?: string[]) =>
  arg === SCENE_NEXT ? t('shared.scene_next') : arg === SCENE_PREV ? t('shared.scene_prev')
    : names?.[arg] && !isAny('ctl.scene', names[arg].toUpperCase(), { n: arg + 1 })
      ? t('ctl.scene_named', { n: arg + 1, name: names[arg].toUpperCase() }) : t('ctl.scene', { n: arg + 1 });

export const blockChoiceText = (l: CtlLink) =>
  t(isPedal(l.key) ? (l.arg ? 'ctl.on_move' : 'ctl.with_group') : (l.arg ? 'ctl.block_off' : 'ctl.block_on'));

/** a trigger's modulator and its type: "MOD 1 · ADSR" (the type unknown: ADSR) */
export function trigText(mod: number, mods?: ModSettings[] | null): string {
  const ty = mods?.[mod & 3]?.type ?? 'adsr';
  return `MOD ${(mod & 3) + 1} · ${MOD_TYPES.find((x) => x.id === ty)?.short ?? 'ADSR'}`;
}

/** what a link does (controls.link_text); mods: the preset's modulators (a trigger names its modulator's type) */
export function linkText(l: CtlLink, blocks: CtlBlock[], scenes?: string[], mods?: ModSettings[] | null): string {
  const blk = blockOf(blocks, l.slot);
  const bname = blk ? blk.name : t('ctl.block_n', { n: l.slot + 1 });
  if (l.action === BLOCK) return `${bname} · ${blockChoiceText(l)}`;
  if (l.action === PARAM) {
    const p = linkParam(l, blocks);
    if (!p) return `${bname} · ${t('ctl.param_unknown')}`;
    let text = `${bname} · ${p.name.toUpperCase()} ${paramFmt(p, l.off)} » ${paramFmt(p, l.on)}`;
    if (sweeps(l.key) && l.curve !== LINEAR) text += ` · ${curveNames()[l.curve % 3]}`;
    return text;
  }
  if (l.action === SCENE_ACT) return sceneText(l.arg, scenes);
  if (l.action === MIDI) {
    if (isPc(l)) return t('ctl.midi_pc', { n: l.arg, ch: (l.slot & 15) + 1 });
    let text = t('ctl.midi_cc', { n: l.arg, off: Math.round(l.off), on: Math.round(l.on), ch: (l.slot & 15) + 1 });
    if (sweeps(l.key) && l.curve !== LINEAR) text += ` · ${curveNames()[l.curve % 3]}`;
    return text;
  }
  if (l.action === NOTHING) return t('ctl.nothing');
  if (l.action === MOD_TRIG) return trigText(l.arg, mods);
  if (l.action === FN && l.arg === 0) return t('ctl.unset');
  return fnName(l.arg);
}

/** a link in a word or two (controls.brief) */
export function brief(l: CtlLink, blocks: CtlBlock[], mods?: ModSettings[] | null): string {
  const blk = blockOf(blocks, l.slot);
  if (l.action === BLOCK) return blk ? blk.name : '?';
  if (l.action === PARAM) return linkParam(l, blocks)?.name ?? '?';
  if (l.action === MIDI) return `» ${isPc(l) ? 'PC' : 'CC'} ${l.arg}`;
  if (l.action === MOD_TRIG) return `MOD ${(l.arg & 3) + 1}`;
  return linkText(l, blocks, undefined, mods);
}

/** a footswitch that holds an ADSR's gate in `mode` (model/control.c control_gates): a while-down trigger in its
 *  group, to a modulator that is an ADSR; its long press links then do nothing */
export function gates(t: CtlTable, glob: CtlTable | null, key: number, mode: number, mods: ModSettings[] | null,
                      alternated: boolean): boolean {
  if (key >= FOOTSWITCH_KEYS || alternated || !mods) return false;      // no modulators: the global table
  return group(t, key, mode, false).some((i) => {
    const l = t.links[i];
    return l.action === MOD_TRIG && l.when === MOMENT && mods[l.arg & 3]?.type === 'adsr';
  });
}

/** the press kind of a footswitch link; '' for the keys that have none */
export const whenText = (l: CtlLink) => (pressOnly(l.key) ? '' : whenNames()[l.when % 3]);

/** the names of a link's two values */
export function ends(key: number): [string, string] {
  if (isPedal(key)) return [t('ctl.heel'), t('ctl.toe')];
  if (isMidi(key)) return [t('ctl.at_0'), t('ctl.at_127')];
  if (isMod(key)) return ['MOD 0%', 'MOD 100%'];
  return ['OFF', 'ON'];
}

// ---------------------------------------------------------------------- where a link goes (PARA ONDE / O QUÊ)
export type DestKind = 'block' | 'scenes' | 'fn' | 'mod' | 'midi';
export interface Dest { id: string; label: string; kind: DestKind; block?: CtlBlock }
export interface Choice { id: string; label: string; apply: (l: CtlLink) => void }

/** the destinations of a key's links: the preset's blocks (numbered when two share a name), scenes, functions, the
 *  modulators (an ADSR's trigger: a preset's table, `mods` given), MIDI */
export function dests(key: number, blocks: CtlBlock[], mods?: ModSettings[] | null): Dest[] {
  const out: Dest[] = [];
  const seen: Record<string, number> = {};
  for (const b of blocks) {
    seen[b.name] = (seen[b.name] ?? 0) + 1;
    out.push({ id: `b${b.slot}`, label: seen[b.name] === 1 ? b.name : `${b.name} (${seen[b.name]})`, kind: 'block', block: b });
  }
  if (isMod(key)) return out;                              // a modulator moves parameters only
  if (!isPedal(key)) out.push({ id: 'scenes', label: t('ctl.dest_scenes'), kind: 'scenes' }, { id: 'fn', label: t('ctl.dest_fn'), kind: 'fn' });
  if (!isPedal(key) && mods) out.push({ id: 'mod', label: t('ctl.dest_mod'), kind: 'mod' });
  out.push({ id: 'midi', label: 'MIDI', kind: 'midi' });
  return out;
}

/** what of a destination (the pedal's O QUÊ list) */
export function choices(key: number, d: Dest, scenes: string[], knobs?: Record<string, number[]>,
                        mods?: ModSettings[] | null): Choice[] {
  if (d.kind === 'mod')
    return [0, 1, 2, 3].map((n) => ({ id: `m${n}`, label: trigText(n, mods), apply: (l: CtlLink) => setSimple(l, MOD_TRIG, -1, n) }));
  if (d.kind === 'scenes') {
    const out: Choice[] = scenes.map((_, k) => ({ id: `s${k}`, label: sceneText(k, scenes), apply: (l) => setSimple(l, SCENE_ACT, -1, k) }));
    return [...out,
      { id: 'next', label: t('shared.scene_next'), apply: (l) => setSimple(l, SCENE_ACT, -1, SCENE_NEXT) },
      { id: 'prev', label: t('shared.scene_prev'), apply: (l) => setSimple(l, SCENE_ACT, -1, SCENE_PREV) }];
  }
  if (d.kind === 'fn') {
    return [{ id: REMOVE_CHOICE, label: t('ctl.remove_choice'), apply: () => {} },     // taken by the editor: removes
      ...functions().map(([fn, name]) => ({ id: `f${fn}`, label: name, apply: (l: CtlLink) => setSimple(l, FN, -1, fn) }))];
  }
  if (d.kind === 'midi') {
    const out: Choice[] = [{ id: 'cc', label: t('ctl.send_cc'), apply: (l) => setMidi(l, false) }];
    if (!isPedal(key)) out.push({ id: 'pc', label: t('ctl.send_pc'), apply: (l) => setMidi(l, true) });
    return out;
  }
  const blk = d.block!;
  const out: Choice[] = [];
  if (isPedal(key)) {
    out.push({ id: 'on1', label: t('ctl.on_move'), apply: (l) => setSimple(l, BLOCK, blk.slot, 1) });
    if (key !== EXP2) out.push({ id: 'on0', label: t('ctl.with_group'), apply: (l) => setSimple(l, BLOCK, blk.slot, 0) });
  } else if (!isMod(key)) {
    out.push({ id: 'on0', label: t('ctl.block_on'), apply: (l) => setSimple(l, BLOCK, blk.slot, 0) },
             { id: 'on1', label: t('ctl.block_off'), apply: (l) => setSimple(l, BLOCK, blk.slot, 1) });
  }
  for (const p of blk.params) {
    if (p.knob < KNOBS) out.push({ id: `k${p.knob}`, label: p.name.toUpperCase(), apply: (l) => setParam(l, blk, p, knobs?.[String(blk.slot)]) });
  }
  return out;
}

/** [destination id, choice id] a link has now ('' when it has none yet) */
export function current(l: CtlLink, blocks: CtlBlock[]): [string, string] {
  if (l.action === BLOCK) return [`b${l.slot}`, `on${l.arg ? 1 : 0}`];
  if (l.action === PARAM) {
    const p = linkParam(l, blocks);
    return [`b${l.slot}`, p ? `k${p.knob}` : ''];
  }
  if (l.action === SCENE_ACT) return ['scenes', l.arg === SCENE_NEXT ? 'next' : l.arg === SCENE_PREV ? 'prev' : `s${l.arg}`];
  if (l.action === MIDI) return ['midi', isPc(l) ? 'pc' : 'cc'];
  if (l.action === FN && l.arg) return ['fn', `f${l.arg}`];
  if (l.action === MOD_TRIG) return ['mod', `m${l.arg & 3}`];
  return ['', ''];
}

/** the when (footswitch) or curve (pedal, MIDI, modulator) choice of a link: [which, names, value] or null */
export function whenChoice(l: CtlLink, alternated = false): ['curve' | 'when', string[], number] | null {
  if (sweeps(l.key)) {
    if (l.action === PARAM || (l.action === MIDI && !isPc(l))) return ['curve', curveNames(), l.curve % 3];
    return null;
  }
  if (pressOnly(l.key) || alternated || l.flags & CF_ALT) return null;   // the toe switch, an ALTERNATE key: press links only
  return ['when', whenNames(), l.when % 3];
}

// ---------------------------------------------------------------------- modulators (docs/modulators.md)
const labelled = <I extends string>(id: I, key: MsgKey) => ({ id, get label() { return t(key); } });
const SHORT: Record<ModSettings['type'], string> = { off: '–', lfo: 'LFO', env: 'ENV', seq: 'SEQ', adsr: 'ADSR' };
export const MOD_TYPES: { id: ModSettings['type']; readonly label: string; short: string }[] = (
  [['off', 'ctl.mod_off'], ['lfo', 'ctl.mod_lfo'], ['env', 'ctl.mod_env'], ['seq', 'ctl.mod_seq'], ['adsr', 'ctl.mod_adsr']] as const
).map(([id, key]) => ({ id, short: SHORT[id], get label() { return t(key); } }));     // a getter: the page's language
/** an ADSR's trigger modes (enum mod_trig) */
export const MOD_TRIGS: { id: NonNullable<ModSettings['trig']>; readonly label: string }[] = [
  labelled('hold', 'ctl.trig_hold'), labelled('latch', 'ctl.trig_latch'), labelled('shot', 'ctl.trig_shot'),
];
export const ADSR_MS = 10000;
export const MOD_SHAPES: { id: string; readonly label: string }[] = [
  labelled('sine', 'ctl.shape_sine'), labelled('triangle', 'ctl.shape_triangle'), labelled('square', 'ctl.shape_square'),
  labelled('saw up', 'ctl.shape_saw_up'), labelled('saw down', 'ctl.shape_saw_down'), labelled('random', 'ctl.shape_random'),
  labelled('smooth', 'ctl.shape_smooth'),
];
/** the sync choices: free (0), then the note divisions (sync 1..11) */
export const divisions = () => [t('ctl.free'), '1/1', '1/2', '1/2D', '1/2T', '1/4', '1/4D', '1/4T', '1/8', '1/8D', '1/8T', '1/16'];
export const DIVISION_COUNT = 12;
export const MOD_STEPS = 16;

/** a modulator as the pedal starts one of that type (wvpreset.mod_default) */
export function modDefault(type: ModSettings['type']): ModSettings {
  const adsr = type === 'adsr';
  return { type, shape: 'sine', sync: 0, rate: 1, steps: 8, phase: 0, glide: 0, sens: 0, attack: adsr ? 50 : 10,
           release: adsr ? 400 : 200, step: Array.from({ length: MOD_STEPS }, (_, i) => Math.floor(((i % 8) * 100) / 7)),
           decay: 250, hold: 0, sustain: 60, trig: 'hold', curve: [0, 0, 0], retrig: 0 };
}

/** an ADSR's settings with the ones a modulator from before them lacks filled in (modDefault's) */
export function adsrOf(m: ModSettings) {
  return { attack: m.attack, decay: m.decay ?? 250, sustain: m.sustain ?? 60, release: m.release, hold: m.hold ?? 0,
           trig: m.trig ?? 'hold', curve: [...(m.curve ?? []), 0, 0, 0].slice(0, 3), retrig: m.retrig ?? 0 };
}
