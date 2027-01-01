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
/** a MIDI CC's link that acts only when the CC arrives with one value, kept in `curve` (0-127; protocol 30) */
export const VALUE = 3;
export const NONE = 0, FN = 1, BLOCK = 2, PARAM = 3, SCENE_ACT = 4, MIDI = 5, NOTHING = 6;
/** triggers ADSR modulator arg (slot -1; the preset's table only) */
export const MOD_TRIG = 7;
export const LINEAR = 0, SLOW = 1, FAST = 2;
export const CF_ORDER = 1, CF_PC = 2;
/** a block link's arg (not a pedal's; enum control_block): on with the key, off with it, or each press (a MIDI CC:
 *  each value from 64 up) flips the block by itself */
export const CB_ON = 0, CB_REVERSED = 1, CB_TOGGLE = 2;
/** an ALTERNATE footswitch's second function (A-D, BANK -/+): its links play instead of the others once the key is
 *  held 2 s on the pedal, until it is held 2 s again; a FREE key keeps them but they do nothing */
export const CF_ALT = 4;
/** CtlTable.keymode[key] (fw/preset_format.h): the mode's bit = ALTERNATE in that footswitch mode, clear = FREE;
 *  KM_SET(mode) = a preset sets it (else the global table's counts) */
export const KM_SET = (mode: number) => mode << 4;
export const SCENE_NEXT = 0xfe, SCENE_PREV = 0xfd;
export const SCENE_COUNT = 4, CONTROL_MAX = 48, LABEL_LEN = 8, KNOBS = 32;

// the texts are the shared catalog's (i18n/): getters and functions, so a page shows them in the language now
const KEY_NAMES: (string | MsgKey)[] = ['A', 'B', 'C', 'D', 'BANK −', 'BANK +', 'A + B', 'B + C', 'C + D', 'shared.key.banks',
                          'ctl.k_preset', 'ctl.k_toe', 'EXP 1A', 'EXP 1B', 'EXP 2', 'MOD 1', 'MOD 2', 'MOD 3', 'MOD 4',
                          'ctl.k_ext1', 'ctl.k_ext2'];
export const MODES = [
  { mode: PRESET, get label() { return t('ctl.mode_preset'); }, get name() { return t('ctl.mode_name_preset'); } },
  { mode: STOMP, get label() { return t('ctl.mode_stomp'); }, get name() { return t('ctl.mode_name_stomp'); } },
  { mode: SCENE, get label() { return t('ctl.mode_scenes'); }, get name() { return t('ctl.mode_name_scenes'); } },
];
export const modeName = (mode: number) => MODES.find((m) => m.mode === mode)?.name ?? '?';
const CURVE_KEYS: MsgKey[] = ['ctl.curve_linear', 'ctl.curve_slow', 'ctl.curve_fast'];
/** a curve after a chip's values, in small letters (linear is not written) */
const CURVE_WORDS: MsgKey[] = ['ctl.curve_linear', 'ctl.c_slow', 'ctl.c_fast'];
const COLOUR_KEYS: MsgKey[] = ['shared.colour.auto', 'shared.colour.red', 'shared.colour.green', 'shared.colour.yellow',
                               'shared.colour.blue', 'shared.colour.magenta', 'shared.colour.cyan', 'shared.colour.white'];
export const curveNames = () => CURVE_KEYS.map((k) => t(k));
export const colourNames = () => COLOUR_KEYS.map((k) => t(k));
/** the LED colours as the page draws them (0: the block's own colour, picked by the pedal) */
export const COLOUR_CSS = ['transparent', '#ff4d4a', '#39d36b', '#ffd53d', '#3d8bff', '#ff4dd2', '#3de0ff', '#f2f2f2'];

// footswitch functions (enum fs_function), in the order the pedal offers them (ui_functions in ui/ui.c), named as
// its destination screen names them (fs_fn_name)
const FUNCTION_NAMES: [number, string | MsgKey][] = [
  [8, 'ctl.fn_tap'], [7, 'ctl.fn_tuner'], [5, 'ctl.fn_looper'], [6, 'ctl.fn_drum'], [19, 'ctl.fn_drum_prev'],
  [18, 'ctl.fn_drum_next'], [20, 'ctl.fn_exp_ab'], [12, 'ctl.fn_preset_down'], [11, 'ctl.fn_preset_up'],
  [10, 'ctl.fn_bank_down'], [9, 'ctl.fn_bank_up'], [17, 'ctl.fn_bank_menu'], [13, 'A'], [14, 'B'], [15, 'C'], [16, 'D'],
  [23, 'ctl.fn_mode'], [52, 'ctl.fn_standby'], [40, 'ctl.fn_eq_prev'], [41, 'ctl.fn_eq_next'],
  ...Array.from({ length: 10 }, (_, i): [number, MsgKey] => [42 + i, 'ctl.fn_eq_n']),
];
/** a catalog key's text, or the text itself (the names every language writes alike) */
const word = (k: string | MsgKey) => (k.includes('.') ? t(k as MsgKey) : k);
/** PRESET A-D: "Preset A" */
const fnWord = (fn: number, k: string | MsgKey) =>
  fn >= 13 && fn <= 16 ? t('ctl.fn_preset_n', { k }) : fn >= 42 && fn <= 51 ? t('ctl.fn_eq_n', { n: fn - 41 }) : word(k);
/** the global EQ's profile functions (protocol 25): EQ profile - / + and EQ profile 1..10 */
export const isEqFn = (fn: number) => fn >= 40 && fn <= 51;
/** the functions offered; without `eq` (a pedal before protocol 25) the EQ profile ones but `keep` (the one set) */
export const functions = (eq = true, keep = -1): [number, string][] =>
  FUNCTION_NAMES.filter(([fn]) => eq || !isEqFn(fn) || fn === keep).map(([fn, k]) => [fn, fnWord(fn, k)]);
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
export const fnName = (fn: number) => (FN_NAMES[fn] !== undefined ? fnWord(fn, FN_NAMES[fn]) : t('ctl.fn_unknown', { n: fn }));
/** a key's screen title (scr_controls.c bar_refresh): "Switch A", "Pair A + B", "Expression pedal 1" */
export function keyTitle(key: number): string {
  if (key < FOOTSWITCH_KEYS) return t('ctl.k_switch', { k: keyName(key) });
  if (key >= COMBO && key < AGAIN) return t('ctl.k_pair', { k: keyName(key) });
  if (isPedal(key)) return t('ctl.k_exp', { n: key === EXP2 ? 2 : 1 });
  if (isMod(key)) return t('ctl.modulator', { n: key - MOD1 + 1 });
  return keyName(key);
}
export const isPc = (l: CtlLink) => l.action === MIDI && !!(l.flags & CF_PC);
/** the link waits for one value of its MIDI CC (CONTROL_EXACT) */
export const isExact = (l: CtlLink) => l.when === VALUE;
/** a MIDI CC's link acts at `value` of the CC only, or (null) at every value again (control_set_exact) */
export function setExact(l: CtlLink, value: number | null) {
  l.when = value === null ? PRESS : VALUE;
  l.curve = value === null ? LINEAR : Math.max(0, Math.min(127, Math.round(value)));
}
/** the curve's byte in range (a link for one value keeps the CC's value there) */
export function fixCurve(l: CtlLink) {
  if (!isExact(l) && l.curve > FAST) l.curve = LINEAR;
}
/** a link may be in the global table: nothing tied to a preset's blocks */
export const globalOk = (l: CtlLink) => l.action === FN || l.action === SCENE_ACT || l.action === MIDI;

export function link(key: number, modes: number, when: number, action: number, slot = -1, arg = 0): CtlLink {
  return { key, modes, when, action, slot, arg, curve: LINEAR, flags: 0, off: 0, on: 0 };
}
export const copyLink = (l: CtlLink): CtlLink => ({ ...l });
export const copyTable = (t: CtlTable): CtlTable =>
  ({ links: t.links.map(copyLink), colour: [...t.colour], label: [...t.label], keymode: keymodes(t),
     sceneColour: sceneColours(t), altColour: altColours(t), altSceneColour: altSceneColours(t), altLabel: altLabels(t), altAuto: altAutos(t) });
/** the table's scene mode colours, six of them (a table from before them: automatic) */
export const sceneColours = (t: CtlTable) => [0, 1, 2, 3, 4, 5].map((k) => (t.sceneColour?.[k] ?? 0) & 7);
/** the second functions' colours (0 = the first function's) and card names, six of each (a table from before them: none) */
export const altColours = (t: CtlTable) => [0, 1, 2, 3, 4, 5].map((k) => (t.altColour?.[k] ?? 0) & 15);
export const altSceneColours = (t: CtlTable) => [0, 1, 2, 3, 4, 5].map((k) => (t.altSceneColour?.[k] ?? 0) & 15);
/** the second functions' auto off, six of them: an index of ALT_AUTO_SECONDS (0 = never; a table from before it: never) */
export const ALT_AUTO_SECONDS = [0, 5, 10, 15, 30, 60];
export const altAutos = (t: CtlTable) => [0, 1, 2, 3, 4, 5].map((k) => {
  const a = t.altAuto?.[k] ?? 0;
  return a >= 0 && a < ALT_AUTO_SECONDS.length ? a : 0;
});
export const altLabels = (t: CtlTable) => [0, 1, 2, 3, 4, 5].map((k) => t.altLabel?.[k] ?? '');
/** a key's own colour in a footswitch mode (scene mode its own, preset and stomp mode share one); alt: the one set for
 *  its second function (0 = the first one's) */
export const colourOf = (t: CtlTable, key: number, mode: number, alt = false) =>
  ((alt ? (mode === SCENE ? t.altSceneColour?.[key] : t.altColour?.[key])
        : (mode === SCENE ? t.sceneColour?.[key] : t.colour[key])) ?? 0) & 7;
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

export const sameLink = (a: CtlLink, b: CtlLink) =>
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
/** a scene's own name ('' when it has none, or the pedal's default one) */
export const sceneName = (arg: number, names?: string[]) =>
  names?.[arg] && !isAny('ctl.scene', names[arg].toUpperCase(), { n: arg + 1 }) ? names[arg].toUpperCase() : '';

export const sceneText = (arg: number, names?: string[]) =>
  arg === SCENE_NEXT ? t('ctl.scene_next') : arg === SCENE_PREV ? t('ctl.scene_prev')
    : sceneName(arg, names) ? t('ctl.scene_named_w', { n: arg + 1, name: sceneName(arg, names) }) : t('ctl.scene_n', { n: arg + 1 });

export const blockChoiceText = (l: CtlLink) =>
  t(isExact(l) && l.arg !== CB_TOGGLE ? (l.arg ? 'ctl.exact_off' : 'ctl.exact_on') : isPedal(l.key) ? (l.arg ? 'ctl.on_move' : 'ctl.with_group')
    : l.arg === CB_TOGGLE ? 'ctl.block_flip' : l.arg ? 'ctl.block_off' : 'ctl.block_on');

/** a modulator named as the pedal's chips name it: "MOD 1" (mod: 0-3) */
const modWord = (mod: number) => `MOD ${(mod & 3) + 1}`;

/** a trigger's modulator and its type: "Mod 1 · ADSR" (the type unknown: ADSR) */
export function trigText(mod: number, mods?: ModSettings[] | null): string {
  const ty = mods?.[mod & 3]?.type ?? 'adsr';
  return `${modWord(mod)} · ${MOD_TYPES.find((x) => x.id === ty)?.short ?? 'ADSR'}`;
}

/** "= 5 · " before what a link does at one value of its CC only */
const exactMark = (l: CtlLink) => (isExact(l) ? `= ${l.curve} · ` : '');
/** a curve after the values (linear is not written) */
const curveWords = (l: CtlLink) =>
  sweeps(l.key) && !isExact(l) && l.curve !== LINEAR ? ` · ${t(CURVE_WORDS[l.curve % 3])}` : '';
/** a knob's two values, or the one a link for one value sets */
const paramValues = (l: CtlLink, p: CtlParam) =>
  isExact(l) ? paramFmt(p, l.on) : `${paramFmt(p, l.off)} » ${paramFmt(p, l.on)}`;

/** what a link does (controls.link_text); mods: the preset's modulators (a trigger names its modulator's type) */
export const linkText = (l: CtlLink, blocks: CtlBlock[], scenes?: string[], mods?: ModSettings[] | null): string =>
  exactMark(l) + doesText(l, blocks, scenes, mods);

function doesText(l: CtlLink, blocks: CtlBlock[], scenes?: string[], mods?: ModSettings[] | null): string {
  const blk = blockOf(blocks, l.slot);
  const bname = blk ? blk.name : t('ctl.block_n', { n: l.slot + 1 });
  if (l.action === BLOCK) return `${bname} · ${blockChoiceText(l)}`;
  if (l.action === PARAM) {
    const p = linkParam(l, blocks);
    if (!p) return `${bname} · ${t('ctl.param_unknown')}`;
    return `${bname} · ${p.name} ${paramValues(l, p)}${curveWords(l)}`;
  }
  if (l.action === SCENE_ACT) return sceneText(l.arg, scenes);
  if (l.action === MIDI) {
    if (isPc(l)) return t('ctl.midi_pc', { n: l.arg, ch: (l.slot & 15) + 1 });
    if (isExact(l)) return `MIDI CC ${l.arg} ${Math.round(l.on)} · ${t('ctl.ch_n', { n: (l.slot & 15) + 1 })}`;
    return t('ctl.midi_cc', { n: l.arg, off: Math.round(l.off), on: Math.round(l.on), ch: (l.slot & 15) + 1 }) + curveWords(l);
  }
  if (l.action === NOTHING) return t('ctl.nothing');
  if (l.action === MOD_TRIG) return trigText(l.arg, mods);
  if (l.action === FN && l.arg === 0) return t('ctl.unset');
  return fnName(l.arg);
}

/** a chip's words (scr_controls.c chip_words): the name, and what it does ("on / off", "20 » 80", "while held") */
export function chipWords(l: CtlLink, blocks: CtlBlock[], scenes?: string[], mods?: ModSettings[] | null): { name: string; what: string } {
  const blk = blockOf(blocks, l.slot);
  let name = '', what = '';
  if (l.action === BLOCK) {
    name = blk ? blk.name : t('ctl.block_n', { n: l.slot + 1 });
    what = blockChoiceText(l);
  } else if (l.action === PARAM) {
    const p = linkParam(l, blocks);
    name = p ? p.name : blk ? blk.name : t('ctl.block_n', { n: l.slot + 1 });
    if (p) what = paramValues(l, p) + curveWords(l);
  } else if (l.action === SCENE_ACT) {
    name = l.arg < SCENE_COUNT ? sceneName(l.arg, scenes) || t('ctl.scene_n', { n: l.arg + 1 }) : sceneText(l.arg);
  } else if (l.action === MIDI) {
    name = `MIDI ${isPc(l) ? 'PC' : 'CC'} ${l.arg}`;
    const ch = t('ctl.ch_n', { n: (l.slot & 15) + 1 });
    what = isPc(l) ? ch : isExact(l) ? `${Math.round(l.on)} · ${ch}` : `${Math.round(l.off)} » ${Math.round(l.on)} · ${ch}`;
  } else if (l.action === MOD_TRIG) {
    name = modWord(l.arg);
    what = MOD_TYPES.find((x) => x.id === (mods?.[l.arg & 3]?.type ?? 'adsr'))?.short ?? '';
  } else if (l.action === NOTHING) {
    name = t('ctl.nothing_chip');
  } else {
    name = l.arg ? fnName(l.arg) : '–';
  }
  if (isExact(l)) what = `= ${l.curve}${what ? ` · ${what}` : ''}`;
  if (l.when === MOMENT && !sweeps(l.key)) what = t(holdsDown(l) ? 'ctl.w_while_held' : 'ctl.w_right_away');
  return { name, what };
}

/** a block link that flips its block by itself */
export const isToggle = (l: CtlLink) => l.action === BLOCK && !isPedal(l.key) && l.arg === CB_TOGGLE;

/** a momentary link holds something while the key is down (control_holds): a block, a knob, a MIDI CC, a gate */
export const holdsDown = (l: CtlLink) =>
  l.action === BLOCK || l.action === PARAM || (l.action === MIDI && !(l.flags & CF_PC)) || l.action === MOD_TRIG;

/** a link in a word or two (controls.brief) */
export const brief = (l: CtlLink, blocks: CtlBlock[], mods?: ModSettings[] | null): string =>
  exactMark(l) + briefText(l, blocks, mods);

function briefText(l: CtlLink, blocks: CtlBlock[], mods?: ModSettings[] | null): string {
  const blk = blockOf(blocks, l.slot);
  if (l.action === BLOCK) return blk ? blk.name : '?';
  if (l.action === PARAM) return linkParam(l, blocks)?.name ?? '?';
  if (l.action === MIDI) return `» ${isPc(l) ? 'PC' : 'CC'} ${l.arg}`;
  if (l.action === MOD_TRIG) return modWord(l.arg);
  return doesText(l, blocks, undefined, mods);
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

/** the names of a link's two values (scr_target.c end_label) */
export function ends(key: number): [string, string] {
  if (isPedal(key)) return [t('ctl.heel'), t('ctl.toe')];
  if (isMod(key)) return ['MOD 0 %', 'MOD 100 %'];
  if (isMidi(key)) return [t('ctl.at_0'), t('ctl.at_127')];
  return [t('ctl.value_off'), t('ctl.value_on')];
}

// ---------------------------------------------------------------------- where a link goes (PARA ONDE / O QUÊ)
export type DestKind = 'block' | 'scenes' | 'fn' | 'mod' | 'midi';
export interface Dest { id: string; label: string; kind: DestKind; block?: CtlBlock }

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

// ---------------------------------------------------------------------- modulators (docs/modulators.md)
const labelled = <I extends string>(id: I, key: MsgKey) => ({ id, get label() { return t(key); } });
const SHORT: Record<ModSettings['type'], string> = { off: '–', lfo: 'LFO', env: 'ENV', seq: 'SEQ', adsr: 'ADSR' };
export const MOD_TYPES: { id: ModSettings['type']; readonly label: string; short: string }[] = (
  [['off', 'ctl.mod_off'], ['lfo', 'ctl.mod_lfo'], ['env', 'ctl.mod_env'], ['seq', 'ctl.mod_seq'], ['adsr', 'ctl.mod_adsr']] as const
).map(([id, key]) => ({ id, short: SHORT[id], get label() { return t(key); } }));     // a getter: the page's language
/** an ADSR's trigger modes (enum mod_trig) */
export const MOD_TRIGS: { id: NonNullable<ModSettings['trig']>; readonly label: string }[] = [
  labelled('hold', 'ctl.trig_hold'), labelled('latch', 'ctl.trig_latch'), labelled('shot', 'ctl.trig_shot'),
  labelled('pick', 'ctl.trig_pick'),
];
export const ADSR_MS = 10000;
/** the lowest pick level (an ADSR's PICK mode), dB (MOD_DB_MIN) */
export const MOD_DB_MIN = -60;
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
           decay: 250, hold: 0, sustain: 60, trig: 'hold', curve: [0, 0, 0], retrig: 0,
           thresh: -40 };
}

/** an ADSR's pick level, filled in for a modulator from before it (modDefault's) */
export function pickOf(m: ModSettings) {
  return { thresh: m.thresh ?? -40 };
}

/** an ADSR's settings with the ones a modulator from before them lacks filled in (modDefault's) */
export function adsrOf(m: ModSettings) {
  return { attack: m.attack, decay: m.decay ?? 250, sustain: m.sustain ?? 60, release: m.release, hold: m.hold ?? 0,
           trig: m.trig ?? 'hold', curve: [...(m.curve ?? []), 0, 0, 0].slice(0, 3), retrig: m.retrig ?? 0 };
}
