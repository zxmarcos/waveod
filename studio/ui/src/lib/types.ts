// What waveod_studio/webapp.py hands over: the answers of protocol 8 (src/editor/wv_rig_msgs.c) as
// waveod_studio/protocol.py decodes them.

import type { RowEnd } from './route';

export type ItemKind = 'library' | 'builtin' | 'module' | 'missing';

export interface Block {
  slot: number;         // 0..11, storage index (not the chain position)
  on: boolean;
  menu: number;
  index: number;        // catalog index in the menu
  id: number;
  cell: number;         // 0..17 = row * 6 + column (the third row from 12 on), -1 = none
  kind: ItemKind;
  params: number;
  name: string;
  type: string;         // the browser's group
}

/** the model of the block on the clipboard (webapp.block_copy); the values stay in the backend */
export interface ClipModel {
  menu: number;
  index: number;
  id: number;
}
/** the block clipboard as the page shows it: the model and the block's name when it was copied */
export interface BlockClip extends ClipModel {
  name: string;
}

export interface Route {
  mode: number;         // 0 series, 1 parallel, 2 dual L/R
  split: number;        // first column of lane A
  merge: number;        // column after lane A (parallel)
  joints: number[];     // split balance, level A, level B, merge mix, pan A, pan B (0..100)
}

/** a row's ends (protocol 18, src/model/route.h): as the preset keeps them (lib/route.ts RIN / ROUT; LINK = what
 *  the mode says) and as the routing resolves them (SRC / DST), which is what the grid draws */
export interface RowEnds {
  in: { kind: number; row: number; col: number; level: number };
  out: { kind: number; row: number; col: number; level: number; pan: number };
  src: number; srow: number; scol: number;
  dst: number; drow: number; dcol: number;
  live: { in: boolean; out: boolean; pan: boolean };   // whether its levels and its pan do anything now
}

export interface Lanes {
  rows: number;         // 2, or 3 with the third row on
  holds: boolean;       // rows 1 and 2 are linked as the mode says
  row: RowEnds[];       // 3
  joint3: number[];     // the third row's split and merge, as Route.joints
  cells: number[];      // the lane of each of the 18 cells, -1 = none (what EDIT.INSERT names)
}

export interface Rig {
  gen: number;
  loads: number;
  index: number;
  dirty: boolean;
  volume: number;      // the preset volume, 0..100 (50 = unity)
  tempo: number;       // the tempo the effects follow: the global one while that is on
  bpm?: number;        // the preset's own BPM, 40..300 (newer pedals; older ones: tempo)
  global_tempo?: number;  // the global tempo, 0 = off (newer pedals)
  route: Route;
  lanes?: Lanes;       // protocol 18
  name: string;
  scene: { active: number; editing: boolean; names: string[] };
  /** protocol 24: each scene's blocks (bit = slot) and the scene parameters' values per scene (knob = position) */
  scenes?: { on: number[]; params: { slot: number; knob: number; values: number[] }[] };
  order: number[];
  blocks: Block[];
}

export interface Param {
  k: number;            // library order: what an edit names
  knob: number;
  synced: boolean;
  scene: boolean;
  min: number;
  max: number;
  step: number;
  default: number;
  value: number;
  name: string;
  text: string;         // as the pedal shows it
  options: string[];    // named values, indexed by the value
}

export interface CatalogItem {
  index: number;
  id: number;
  kind: ItemKind;
  name: string;
  type: string;
}

export interface PresetEntry {
  index: number;
  origin: number;
  place: number;        // 0 waveod's, 1 the original's, 2 empty
  name: string;
  active: boolean;
}

/** a stored preset as the presets screen shows it (webapp.preset_view) */
export interface PresetDetail {
  index: number;
  origin: number;       // 0 user, 1 factory, 2 empty
  name: string;
  style: string;
  volume: number | null;
  bpm: number | null;
  bytes: number;
  // with lanes stored (src/model/route.h): the rows in use and what each starts from and ends in (lib/route.ts)
  route: { mode: number; split: number; merge: number; rows?: number; ends?: RowEnd[] };
  blocks: { slot: number; on: boolean; menu: number; index: number; id: number; cell: number }[];  // signal order
  scenes: { own: boolean; active: number; names: string[]; on: number[][]; params: number };
  mods: number;         // modulators in use
  controls: boolean;    // a control table of its own
}

/** a .wvp or .wvpack picked for import */
export interface PresetFile {
  path: string; file: string; name: string; blocks: number; pack?: boolean;
  native?: boolean; blocks_report?: NativeBlock[];          // a preset of the original firmware (.prst)
}

/** what one block of an original preset becomes on the pedal (waveod_studio/native.py survey):
 *  exact (the same effect), routing (the original's Split / Path B / Merge: waveod's routing took their place),
 *  missing (a waveod effect not installed), replaced (the menu's first effect with its defaults), dropped */
export interface NativeBlock {
  slot: number; position: number; menu: string; id: number; on: boolean; name: string;
  status: 'exact' | 'routing' | 'missing' | 'replaced' | 'dropped'; note: '' | 'clone' | 'ir';
}

/** what Exportar wrote: the preset alone (.wvp) or a pack with what it uses (.wvpack) */
export interface ExportDone { file: string; pack: boolean; clones: number; irs: number; modules: number; editors: number; missing: string[] }

/** where one thing a pack brings goes (waveod_studio/pack.py plan) */
export type PackAction =
  | 'reuse' | 'write' | 'replace' | 'factory' | 'changed' | 'empty' | 'skip' | 'pick' | 'conflict'
  | 'firmware' | 'installed' | 'keep' | 'install' | 'missing' | 'no_room';
export interface PackSlotOption { slot: number; name: string; used: boolean; same: boolean }
export interface PackItem {
  key: string;                          // 'clone:N', 'ir:N', 'module:XXXXXXXX': the choices' keys
  type: 'clone' | 'ir' | 'module';
  src: number;                          // the slot it had where the pack was made (a module: its id)
  name: string;
  kind: string;                         // clone: nam, original, broken, factory, empty; ir: user, empty; module: module, firmware, missing
  action: PackAction;
  dst: number | null;                   // the slot it goes to
  options?: PackSlotOption[];           // the slots it may go to
  size: number;
  category?: string;
  // a module: against the pedal's one of the same id (keep, replace), whose the pack's is, and what was there
  fate?: FxFate | '';
  uid?: string;
  release?: string;
  old?: { name: string; uid: string; release: string } | null;
  screen?: boolean;                     // the module in the pack carries its block's screen on the pedal
  /** its editor for the Studio, when the pack has one (webapp.Api._pack_editors) */
  editor?: { kinds: Partial<Record<'web' | 'wvui', number>>; runs: boolean; here: boolean; keep: boolean; error: string } | null;
}
export type PackChoice = number | 'skip' | 'install' | 'replace' | 'keep' | 'editor';
export interface PackPlan {
  file: string; name: string; label: string; created: string; firmware: string;
  items: PackItem[];
  ready: boolean;                       // nothing needs a choice: it can be imported
}

/** a .wvbak written or picked for restore */
export interface BackupInfo {
  path?: string;
  file: string;
  presets: number;
  global: boolean;
  created?: string;
  firmware?: string;
}

export interface Progress {
  label: string; done: number; total: number; unit?: string;
  cancel?: boolean;      // the box offers Cancelar
  task?: string;         // what Cancelar stops: 'dump' / 'level' (cancel_task) or the firmware update (cancel_update;
                         // 'send': on its way to a pedal that writes it itself, nothing written yet)
}

/** an effect module of waveod's library (protocol 5; webapp.module_view) */
export interface FxParam {
  name: string;
  min: number;
  max: number;
  step: number;
  default: number;
  unit: string;         // a printf format as the pedal uses it ('%.1f dB', 'x%.2f'), '' for a plain number
  options: string[];    // named values, indexed by the value
  knob: number;
  sync: boolean;
}
export interface FxModule {
  id: number;
  hex: string;
  menu: number;
  name: string;
  category: string;
  flags: number;
  state: number;        // bytes per instance
  buffer: number;
  size: number;         // bytes of the module
  problem?: string;     // why this Studio cannot read it ('' = it can); state and buffer are then unknown
  abi?: number | null;  // its version of the module interface, null when that could not be read
  uid?: string;         // whose block it is (author.effect) and its release: '' when the module does not say them
  release?: string;
  screen?: boolean;     // it carries its block's screen on the pedal
  params: FxParam[];
}
export interface FxLibrary { capacity: number; used: number; modules: FxModule[] }
/** a module picked for install: the module, or why it cannot be; one from a file (path) or from the community's
 *  library (slug, source 'wvlib') */
export type ModulePick = Partial<FxModule> & {
  path?: string; slug?: string; source?: 'file' | 'wvlib'; file: string; error: string;
  fate?: FxFate | '';                 // against the pedal's module of the same id; '' when that is not known
  package?: FxPackage | null;         // from an effect package (.wvfx)
};
/** what installing a module does to the pedal's one of the same id (waveod_studio/wvfxpkg.py: fate) */
export type FxFate = 'new' | 'same' | 'update' | 'replace' | 'rebuilt' | 'back' | 'other' | 'unknown' | 'unnamed';
/** what an effect package says of itself (docs/wvfx_package.md); its editor for the Studio, when it has one */
export interface FxPackage {
  author: string;
  license: string;
  description: Record<string, string>;
  editor: { kinds: Partial<Record<'web' | 'wvui', number>>; runs: boolean } | null;      // kind: the version it is for
}

/** an effect of the community's library (wvlib's /api/effects, waveod_studio/wvstore.py) */
export interface WvlibItem {
  slug: string;
  name: string;
  menu: string;         // the menu's tag ('DRV', 'MOD'...)
  description: string;
  fileName: string;
  fileSize: number;
  abi: number;
  downloads: number;
  rating: { avg: number | null; count: number };
  author: { handle: string; name: string };
  createdAt: string;
  download: string;     // the API's path for the .elf
}
/** what wvlibList answers: the items matching the search and how many each menu holds (v is the API's version) */
export interface WvlibList {
  v: 1;
  total: number;
  menus: Record<string, number>;
  items: WvlibItem[];
}

// ---------------------------------------------------------------- the Desempenho screen (protocol 11, waveod_studio/bench.py)
/** a slot of the preset playing, timed in the audio interrupt (cycles per 64-frame block) */
export interface ProfileSlot { slot: number; menu: number; id: number; blocks: number; mean: number; max: number; last: number }
export interface Profile {
  core_hz: number;
  budget: number;       // the cycles of one block at the core clock (0 in the emulator's answer when it has none)
  block_ms: number;     // the engine's whole block, mean
  worst_ms: number;
  blocks: number;
  slots: ProfileSlot[]; // chain order
  sections: number[];   // mean cycles of each section of the interrupt (perf.svelte.ts sectionName), the chain's with the slots
}
/** a module to measure, a .elf or a block's .c (built by the SDK): read again (built again) at every measurement;
 *  a source that does not build has error and the compiler's log instead of the module */
export type BenchModule = Partial<FxModule> & {
  path: string; file: string; source: boolean; modified: number; error: string; log: string; seconds: number;
};
export type BenchTarget = { kind: 'catalog'; menu: number; index: number } | { kind: 'file'; path: string };
export interface BenchOpts { blocks: number; skip: number; cold: boolean; bypass: boolean }
export interface BenchResult {
  status: number;       // 0, or the load's error (bench.STATUS)
  status_text: string;
  load: number;         // load + init cycles
  overhead: number;
  blocks: number;
  min: number; median: number; p99: number; max: number; mean: number;
  crc: string;          // CRC-32 of the output and FX send: the same where the effect computes the same
  peak: number;
  pools: { code: number; const: number; state: number; buffer: number };
  core_hz: number;
  budget: number;
  cold: boolean;
  bypass: boolean;
  cycles: number[];     // every measured block
  menu: number;
  emu: boolean;         // the emulator: its cycles mean nothing, its CRC does
  modified?: number;    // a file's time when it was read
  size?: number;
  error?: string;       // status -100: the source did not build (log: the compiler's words)
  log?: string;         // a source's build output
  build_s?: number;
  name?: string;        // a file's module: its descriptor's name
}
export const CHAIN_SECTION = 5;

/** a Clone slot (protocol 6): empty, the original's capture, or a NAM capture run by waveod's engine */
export interface CloneSlot {
  slot: number;
  kind: number;         // 0 empty, 1 the original's capture, 2 NAM 44.1 kHz, 3 NAM 48 kHz resampled, 4 NAM broken
  kind_text: string;
  named: boolean;
  name: string;
  sample_rate?: number;
  loudness?: number;
  crc?: number;
}
/** a .nam picked for a slot, nothing written yet */
export interface NamFile {
  path: string;
  file: string;
  name: string;
  arch: string;         // the network in words: 'WaveNet A1 (16 / 8 canais)', 'A2 (SlimmableContainer)', 'LSTM'
  lite: boolean;        // it holds the A2-Lite network the NAM engine runs
  convert: boolean;     // it can be converted for the original's Clone (the converter is built)
  di: 'editor' | 'builtin';   // the reference DI the conversion uses
  weights: number;
  loudness: number | null;
  sample_rate: number;
  bytes: number;
  rate48: boolean;      // trained at 48 kHz: resampled, or written to run at 44.1 kHz
  source?: T3kSource;   // downloaded from TONE3000
  // a Clone capture file (.tone, .clo; webapp.capture_preview), not a .nam: its two filters' taps in the file, IR 2's
  // taps the slot keeps, its levels brought to the pedal's (made on another unit)
  capture?: boolean;
  ir1?: number;
  ir2?: number;
  kept?: number;
  levels?: boolean;
}

/** a firmware .bin checked as the original editor checks it */
export interface FirmwareFile {
  path: string;
  file: string;
  version: string;
  size: number;
  sections: { name: string; size: number }[];
}
export interface UpdateDone {
  seconds: number; version: string; log: string;
  fast?: boolean;        // the pedal wrote it itself (docs/update.md)
  written?: boolean;     // false: its flash held the file already
  cancelled?: boolean;   // given up while sending: nothing written, the pedal plays on
}

/** the latest waveod release on GitHub (webapp.Api.update_check, updates.latest) */
export interface Release {
  version: string;      // 'X.Y.Z'
  tag: string;          // 'vX.Y.Z'
  name: string;
  notes: string;        // the changelog's section (Markdown), in the page's language when the repository has it
  url: string;          // the release's page
  published: string;
  assets: Record<string, string>;   // file name -> download link
  platform: string;     // this computer's: 'win32', 'darwin'...
  firmware: boolean;    // the release has the pedal's update file
  studio: boolean;      // ... and the Studio for this computer
}

/** the pedal screen: protocol.Pedal.info() and what the places hold */
export interface PedalInfo {
  name: string;
  version: string;
  protocol: number;
  presets: number;
  active: number;
  modified: boolean;
  store: { sectors: number; used: number; free: number; live: number };   // waveod's store (sectors of 4 KB)
  own: number;
  original: number;
  vacant: number;
}

/** the pedal's latency test (protocol 4, protocol.Pedal.latency_result) */
export interface Latency {
  status: number;       // 0 none, 1 measuring, 2 ok, 3 unstable, 4 no signal, 5 clipped, 6 cancelled
  status_text: string;
  route: number;        // 0 out L -> input, 1 out R -> input, 2 send -> return, 3 the active preset (no cable)
  runs: number;
  total: number;
  level_db: number;
  min: number;          // samples
  max: number;
  mean: number;
  match: number;        // 0..1
  buffers: number;      // samples the buffers alone take
  rate: number;
  ms: number;
}

/** MEUS RITMOS (protocol 7): the 20 places of the pedal's own drum patterns */
export interface DrumSlot { place: number; once: boolean; bpm: number; events: number; name: string }
export interface DrumState {
  places: number;
  sounds: number;
  max_events: number;
  playing_place: number | null;   // null: the bank's pattern is chosen
  playing: boolean;
  slots: (DrumSlot | null)[];
}

/** what a pattern plays: hits [tick, sound 0..12, velocity] over `length` ticks of 1/120 beat */
export interface DrumRoll { hits: [number, number, number][]; length: number; once: boolean }
export interface DrumPattern extends DrumRoll { name: string; bpm: number; events: number }

/** a MIDI file converted for import, nothing written yet (drums.summary) */
export interface MidiPreview extends DrumRoll {
  path: string;
  file: string;
  name: string;
  bpm: number;          // 0: none in the file
  bars: number;
  bar: number;          // ticks per bar
  beats: number;
  seconds: number;
  notes: number;
  events: number;
  dropped: string;      // what has no sound on the pedal ('' none)
  cut: number;          // bars left out to fit
  all_channels: boolean;
  kit: 'acustico' | 'eletronico';
}

/** where the connection stands (webapp.Api.status); asked every second or so, never blocked by a pedal call */
export type LinkPhase = 'starting' | 'searching' | 'busy' | 'silent' | 'boot' | 'old' | 'connected' | 'failed' | 'updating';
export interface LinkStatus {
  phase: LinkPhase;
  message: string;
  code?: string;        // the message's catalog key ('py.link_none'...), '' for a text of its own
  transport: string;    // 'usb' | 'emulador' | 'demonstração'
  attempts: number;
  connections: number;  // bumped on every connection: everything is read again
  name: string;
  version: string;
  protocol: number;
}

export interface Hello {
  connected: boolean;
  transport: string;    // 'usb' | 'emulador' | 'demonstração'
  name: string;
  version: string;
  protocol: number;
  error?: string;
}

export interface EditResult {
  result: number;
  gen: number;
  param?: Param;
}

export const EDIT = {
  PARAM: 0, ON: 1, PLACE: 2, MOVE: 3, REMOVE: 4, REPLACE: 5, ROUTE: 6, JOINT: 7, SCENE: 8, VOLUME: 9, BPM: 10,
  SAVE: 11,
  // protocol 10: the scene menu
  SCENE_PICK: 12, SCENE_COPY: 13, SCENE_REVERT: 14, SCENE_NAME: 15, SCENE_PARAM: 16,
  // protocol 12: the edited preset's name (the save screen's NOME)
  NAME: 17,
  // protocol 16: a block inserted into a lane, the others moving along it (lib/route.ts)
  INSERT: 18,
  // protocol 18, the lanes: a row's source (a row, b RIN.*, c = row | column << 8 for a split) and destination
  // (b ROUT.*, c likewise for a merge), the third row on / off, the mode with rows 1 and 2 linked as it says
  ROW_IN: 19, ROW_OUT: 20, ROW3: 21, MODE: 22,
  // protocol 24: the active scene's value of a scene parameter (b = its k), or the block's switch (b = -1), in
  // every scene
  SCENE_FILL: 23,
} as const;

// ---------------------------------------------------------------- the control tables (waveod_studio/controls.py)
/** a link "key -> what" (struct control_link): see lib/controls.ts for the codes */
export interface CtlLink {
  key: number; modes: number; when: number; action: number; slot: number; arg: number;
  curve: number; flags: number; off: number; on: number;
}
/** keymode: the footswitches' FREE / ALTERNATE per footswitch mode (lib/controls.ts KM_SET); absent = every key FREE */
/** colour: the LED / card colour in preset and stomp mode, sceneColour in scene mode (0 = automatic) */
/** altColour, altSceneColour, altLabel: an ALTERNATE key's second function's (colour 0 = the first one's) */
export interface CtlTable {
  links: CtlLink[]; colour: number[]; label: string[]; keymode?: number[]; sceneColour?: number[];
  altColour?: number[]; altSceneColour?: number[]; altLabel?: string[]; altAuto?: number[];
}
export interface CtlParam { index: number; knob: number; name: string; min: number; max: number; step: number }
export interface CtlBlock { slot: number; menu: number; name: string; params: CtlParam[] }
/** a modulator (wvpreset.Preset.mods) */
export interface ModSettings {
  type: 'off' | 'lfo' | 'env' | 'seq' | 'adsr'; shape: string; sync: number; rate: number; steps: number; phase: number;
  glide: number; sens: number; attack: number; release: number; step: number[];
  // ADSR (wvpreset.mods): decay / hold ms, sustain 0..100, trig, curves [attack, decay, release] -100..100, retrig
  decay?: number; hold?: number; sustain?: number; trig?: 'hold' | 'latch' | 'shot' | 'pick'; curve?: number[]; retrig?: number;
  // an ADSR's pick level in PICK mode, dB
  thresh?: number;
}
export interface ControlsData {
  index: number;
  live?: boolean;                   // asked for the edited preset: it was the one that plays, read as it is now
  modified?: boolean;               // ... and it had unsaved edits then
  name: string;
  own: boolean;                     // the preset stores a table (else it is converted from the original's fields)
  table: CtlTable;
  blocks: CtlBlock[];
  knobs: Record<string, number[]>;  // slot -> the stored knob values
  scenes: string[];
  mods: ModSettings[];
  bpm?: number | null;              // the preset's tempo (the modulators' synced rates)
  global: CtlTable | null;          // null: the pedal has no global table (protocol < 3)
}
// ---------------------------------------------------------------- flash dumps (webapp.flash_view)
export interface FlashArea { name: string; start: number; end: number; used: number; last: number | null; note: string; detail: string }
export interface DumpDone { file: string; size: number; seconds: number; summary: FlashArea[] | null }
// ---------------------------------------------------------------- the GLOBAL screen's settings (protocol 9)
export interface Setting { value: number; min: number; max: number; step: number; ro: boolean }
/** protocol.Pedal.settings: each setting by name (protocol.SETTING_IDS), the global EQ's 31 parameters as eq */
export interface SettingsReply { eq: Setting[]; [name: string]: Setting | Setting[] }
/** protocol 25: the global EQ's profiles (model/eq_profile.h): the one playing and each one's switch and name */
export interface EqProfiles { playing: number; profiles: { on: boolean; name: string }[] }
export type SettingChanges = Record<string, number | Record<number, number>>;
// ---------------------------------------------------------------- user IRs (waveod_studio/irs.py)
export interface IrSlot { slot: number; name: string; used: boolean; samples: number[] | null }
/** a .wav as a slot would hold it (webapp.ir_preview) */
export interface IrFile {
  path: string; file: string; name: string; samples: number[];
  rate: number; channels: number; bits: number; fmt: string; frames: number; ms: number; peak_db: number;
  kept: number; resampled: boolean; cut: boolean; normalized: boolean; gain_db: number; clipped: number;
  source?: T3kSource;
}

// TONE3000's catalog (waveod_studio/tone3000.py): a tone picked there and its models
export type T3kKind = 'nam' | 'ir';
export interface T3kTone {
  id: number; title: string; description: string; gear: string; format: string; license: string; url: string;
  image: string; sizes: string[]; makes: string[];
  creator: string; username: string; avatar: string; creator_url: string; verified: boolean;
}
export interface T3kModel { id: number; name: string; size: string; arch: number | null }
export interface T3kState {
  state: 'intro' | 'idle' | 'waiting' | 'loading' | 'tone' | 'canceled' | 'error';   // intro: the page's own
  error?: string;
  tone?: T3kTone;
  models?: T3kModel[];
}
/** where a downloaded file came from (shown with it: TONE3000's attribution rules) */
export interface T3kSource { title: string; creator: string; license: string; url: string; model: string }
// re-amping (waveod_studio/reamp.py): a sound file looped into the chain over USB playback 3
/** the pedal's meters since the last read (protocol 21): peaks 0..1 of full scale, the slowest block and the block period */
export interface Meters {
  in_peak: number; out_peak: number; worst_ms: number; period_ms: number;
  /** the preset's RMS before MASTER, on the same scale (the PRESET meter); null from a firmware without it */
  preset_rms?: number | null;
  temp_c: number | null;               // the CPU's temperature, null unknown
  core_mhz: number;                    // the core clock, measured
  /** per effect pool (code, constants, state, buffers: src/engine/pools.h) the preset in play's bytes; null from a
   *  firmware that does not send them */
  pools: { used: number; size: number }[] | null;
  /** protocol 24: the parameters the modulators move, as the chain plays them now */
  mods?: ModNow[] | null;
}
/** a step of the chain and what it does to the level (protocol.levels; the pedal's Levels screen, docs/levels.md) */
export interface LevelsCol {
  kind: number;                        // 0 a block, 1 a merge, 2 the outputs
  slot: number;                        // a block's, else -1
  third: boolean;                      // a merge: the third row's
  group: number;                       // 0 none, 1 path A, 2 path B, 3 left, 4 right, 5.. row 1..
  on: boolean;
  db: number | null;                   // the change it makes, dB; null without a reading
  in_db: number | null;                // the level at its input, dB on the PRESET meter's scale; null likewise
  /** the slot of the last drive, amp or capture after it on its path, -1 none: a change before it is more drive
   *  than volume */
  drive: number;
}
/** what a block shows of itself as it runs (protocol 32), for its own editor (lib/wvui.ts): `data` is the block's
 *  bytes (what they are is between the block and its editor; empty: it gives none), `id` and `loads` say whose they
 *  are (the block in the slot, the rig's count of preset loads) */
export interface BlockStatus { slot: number; id: number; loads: number; data: number[] }

/** what each block of the edited preset does to the level, the mean of the last 3 s played (protocol 29) */
export interface Levels {
  gen: number; loads: number;
  state: number;                       // 0 nothing played yet, 1 live, 2 held: the last reading stays
  scale: number;                       // the dB the pedal's own chart goes to
  plain: boolean;
  in_db: number | null;                // the chain's input and the preset, dB on the PRESET meter's scale
  preset_db: number | null;
  cols: LevelsCol[];                   // in the order the signal passes them
}

/** a modulated parameter (protocol.meters): knob = its knob position (Param.knob); off / on = the values at the
 *  modulator's 0 and 1 (the range it sweeps) */
export interface ModNow { mod: number; slot: number; knob: number; value: number; off: number; on: number }

// ---------------------------------------------------------------- two presets side by side (compare.py)
export interface CompareSide { index: number; label: string; name: string }   // index -1 = the edited preset
export interface CompareBlock {
  menu: number; name: string;
  status: 'same' | 'changed' | 'only_a' | 'only_b';
  on: (boolean | null)[];             // [a, b]; null where the block is missing
  moved: boolean;                     // another place among the blocks both have
  params: { name: string; a: string; b: string }[];
}
export interface CompareResult {
  a: CompareSide; b: CompareSide;
  fields: { key: 'name' | 'volume' | 'bpm' | 'route' | 'style'; a: string | number | null; b: string | number | null }[];
  blocks: CompareBlock[];
  routing: boolean; scenes: boolean; controls: boolean; mods: boolean; same: boolean;
}

export interface ReampState {
  available: boolean;   // the computer can play to the pedal (sounddevice installed)
  playing: boolean;
  pos: number;          // the sample playing (44.1 kHz)
  level: number;        // peak going into the chain, 0..1 (USB full scale)
  error: string;        // why it stopped ('' when it did not)
  out?: ReampOut;       // what the chain gives back (level.Capture)
}

/** the chain's output read back over USB (recording 3 / 4, after the preset volume, before the global EQ / MASTER) */
export interface ReampOut {
  on: boolean;
  short: number | null;       // LUFS over the last 3 s
  momentary: number | null;   // LUFS over the last 400 ms
  peak: number | null;        // dBFS, the highest sample since it opened
  error: string;
}

/** a preset measured by the levelling (level.measure) */
export interface LevelRow {
  index: number;
  label: string;
  name: string;
  volume: number;             // the stored preset volume, 0..100 (50 = unity)
  lufs: number | null;        // integrated loudness (BS.1770), null when silent
  peak: number | null;        // sample peak, dBFS
}
export interface LevelResult { rows: LevelRow[]; loop: number; window: number; cancelled: boolean }
export interface LevelPlan { loop: number; window: number; total: number }   // seconds
export interface LevelUndo { created: string; count: number }

export interface ReampInfo extends ReampState {
  name: string;         // '' when nothing is loaded
  frames: number;
  rate: number;
  start: number;        // the loop, in samples
  end: number;
  gain_db: number;
  peak: number;         // the file's own peak, 0..1
  overview: [number, number][];   // min / max per bin
}
/** a favorite on the pedal (protocol 17): a block saved by name, its model and values (src/fw/wv_favorite.h) */
export interface Favorite {
  key: number;
  name: string;
  default: boolean;           // its model's default: choosing the model starts from its values
  menu: number;
  index: number;
  id: number;
  missing: boolean;           // its model is not on the pedal
}

/** the sound catalogue (studio/waveod_studio/catalog.py) */
export interface SoundParam {
  name: string; min: number; max: number; step: number; default: number;
  options?: string[]; unit?: string; min_text?: string; max_text?: string;
}
export interface SoundModel { id: number; name: string; type: string; params: SoundParam[] }
export interface SoundCatalog {
  firmware: string; version: string; protocol: number; blocks: number; pedal: boolean;
  menus: { menu: number; tag: string; user: boolean; params: SoundParam[]; items: SoundModel[] }[];
  unknown: { menu: number; id: number; name: string }[];
}

/** the pedal's memory (studio/waveod_studio/api/storage.py) */
export interface MemoryInfo {
  presets: { used: number; total: number };
  modules: { used: number; capacity: number; items: { id: number; name: string; menu: number; size: number }[] } | null;
  irs: { total: number; items: { slot: number; name: string; size: number }[] } | null;
  captures: { total: number; items: { slot: number; name: string; kind: number }[] } | null;
  drums: { total: number; items: { place: number; name: string; bpm: number }[] } | null;
  favorites: { total: number; items: { key: number; name: string; menu: number }[] } | null;
  themes: { total: number; items: { place: number; name: string }[] } | null;
  can_free: boolean;                  // IRs and captures can be deleted (protocol 32)
}
export interface MemoryUser { presets: { index: number; label: string; name: string }[]; favorites: string[] }
export interface MemoryUsage {
  modules: Record<string, MemoryUser>;
  irs: Record<string, MemoryUser>;
  captures: Record<string, MemoryUser>;
}
export interface VaultItem {
  id: string; kind: 'preset' | 'module' | 'drum' | 'favorite' | 'theme' | 'ir' | 'capture'; place: number; name: string; size: number; created: number;
}

/** a custom theme (studio/waveod_studio/themes.py): colours as #rrggbb in the pedal's order */
export type ThemeGroup = 'roles' | 'bright' | 'dim' | 'ink' | 'edge';
export interface PedalTheme extends Record<ThemeGroup, string[]> { name: string; author: string; base: number }
export interface ThemePalettes {
  roles: string[]; menus: string[];
  themes: (Record<ThemeGroup, string[]> & { id: string })[];
}
export interface ThemeProblem { what: string; group: string; ratio: number; need: number }
export interface PedalThemes {
  supported: boolean; places: number; chosen: number; themes: { place: number; base: number; name: string }[];
}
export interface ThemePicture { width: number; height: number; data: string }
export interface AiLooks { note: string; options: { why: string; theme: PedalTheme }[] }

/** the service for the person's own assistant app (api/assistant.py assistant_service) */
export type AiAppId = 'code' | 'desktop';
export interface AiService {
  on: boolean; clients: string[]; last: { client: string; action: string; at: number } | null;
  apps: { id: AiAppId; found: boolean; added: boolean; current: boolean }[]; command: string;
}

/** the AI Assistant (studio/waveod_studio/api/assistant.py) */
export type AiProvider = 'claude' | 'openai' | 'chatgpt' | 'openrouter' | 'gemini' | 'local';
export interface AiLocalModel {
  id: string; name: string; size: number; memory: number; repo: string; licence: string;
  fits: boolean; recommended: boolean; downloaded: boolean;
}
export interface AiLocalJob {
  model: string; step: 'runtime' | 'download' | 'start' | 'test'; done: number; total: number;
  state: 'running' | 'done' | 'failed' | 'cancelled'; error: string; seconds: number;
}
export interface AiLocal {
  kind: 'mlx' | 'llama' | null; chip: string; memory: number; disk: number; runtime_size: number;
  server: string; models: AiLocalModel[]; servers: AiServer[]; setup: AiLocalJob | null;
}
export interface AiStatus {
  providers: { id: AiProvider; key: string; sign_in: boolean; signed_in: boolean }[];
  app: boolean; command: string; consent: boolean;
}
export interface AiBlock {
  menu: number; tag: string; id: number; model: string; on: boolean;
  params: { name: string; value: number; text: string }[];
}
export interface AiOption { name: string; why: string; tempo: number | null; blocks: AiBlock[] }
export interface AiSounds { note: string; options: AiOption[] }
export type AiWay = 'local' | 'online' | 'app';
/** where a proposal goes: the empty place offered, a place the person picks, or onto the preset playing */
export type AiHow = 'new' | 'pick' | 'replace' | 'add';
export interface AiServer {
  id: string; name: string; port: number; url: string; running: boolean; locked: boolean; has_key: boolean; models: string[];
}
export interface AiJob {
  id: number; kind: 'patches' | 'themes'; state: 'running' | 'done' | 'failed' | 'cancelled';
  stage: 'connecting' | 'loading' | 'reading' | 'writing' | 'waiting' | 'checking';
  attempt: number; chars: number; seconds: number; error: string; result: AiSounds | AiLooks | null;
  where: 'local' | 'online'; provider: AiProvider; model: string;
}
export type AiMode = 'new' | 'replace' | 'add';

/** remote control from a phone (specs/010-remote-service): the computer's side */
export type RemoteLevel = 'play' | 'edit' | 'full';
export interface RemoteDevice {
  id: string; name: string; platform: string; level: RemoteLevel; paired: number; seen: number; secure: boolean; connected: boolean;
}
export interface RemoteStatus {
  enabled: boolean; running: boolean; port: number; secure: boolean; login: boolean; error: string; name: string; addresses: string[];
  devices: RemoteDevice[];
}
export interface RemotePairing { open: boolean; seconds: number; code: string | null; device: { name: string; platform: string } | null }
export interface RemoteConfirm {
  id: string; device: string; action: 'firmware'; file: string; version: string; size: number; sha256: string; seconds: number;
}
export interface RemoteChanges { enabled?: boolean; port?: number; secure?: boolean; login?: boolean }

export interface RemoteAction { type: string; [key: string]: unknown }
export interface RemoteButton { id: string; label: string; colour: number; action: RemoteAction }
export interface RemoteLayout {
  id: string; kind: 'presets' | 'stomp' | 'scenes' | 'custom'; name: string; columns: number;
  options: Record<string, unknown>; buttons: RemoteButton[];
}
export interface LiveState {
  pedal: { phase: string; message: string; code: string; version: string; protocol: number };
  preset?: { index: number; label: string; name: string; modified: boolean };
  volume?: number; bpm?: number; gen?: number; loads?: number;
  scene?: { active: number; names: string[] };
  blocks?: { slot: number; position: number; name: string; type: string; menu: number; on: boolean }[];
}
