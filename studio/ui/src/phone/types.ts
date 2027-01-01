// What the phone screens read and send, as specs/010-remote-service (contracts/remote-api.md, data-model.md).

export interface LiveBlock {
  slot: number;
  position: number;
  name: string;
  type: string;
  on: boolean;
  /** the effect menu, for the block's colour; not in the contract yet */
  menu?: number;
}

/** live_state(): only `pedal` is there unless the pedal is connected */
export interface LiveState {
  pedal: { phase: string; message: string; code: string; version: string; protocol: number };
  preset?: { index: number; label: string; name: string; modified: boolean };
  volume?: number;
  bpm?: number;
  scene?: { active: number; names: string[] };
  blocks?: LiveBlock[];
  gen?: number;
  loads?: number;
}

export type Kind = 'presets' | 'stomp' | 'scenes';

export type Action =
  | { type: 'preset'; index: number }
  | { type: 'preset_step'; by: -1 | 1 }
  | { type: 'scene'; n: number }
  | { type: 'block'; position: number; set: 'toggle' | 'on' | 'off' }
  | { type: 'tap' }
  | { type: 'knob'; n: 1 | 2 | 3; value: number }
  | { type: 'tuner'; set: 'on' | 'off' }
  | { type: 'looper'; cmd: 'record' | 'play' | 'stop' | 'undo' | 'erase' };
