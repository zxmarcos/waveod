// The Tone Capture screen's state: the pedal's 50 capture memories (protocol 27), the record the picked slot holds
// (read when it is picked: the list itself says only used / mode / name) and a .tcap on its way into one.

import { errorText } from './api';
import { t } from './i18n.svelte';
import { studio } from './store.svelte';
import type { TcapFile, TcapRecord, TcapSlot } from './types';

const MENU_CLONE = 11;                      // the browser's Clone menu, which lists the captures by name

export interface TcapDraft { slot: number; file: TcapFile; name: string; busy: boolean }

class Tcap {
  slots = $state<TcapSlot[] | null>(null);
  picked = $state(0);
  detail = $state<TcapRecord | null>(null);
  detailOf = $state(-1);                    // the slot `detail` was read from
  reading = $state(false);
  failed = $state(false);                   // the list says used, the read gave nothing: a damaged record
  old = $state(false);                      // a waveod before protocol 27: it has no capture bank
  draft = $state<TcapDraft | null>(null);

  get slot() { return this.slots?.[this.picked] ?? null; }
  /** the picked slot's record, only when it is the one on screen */
  get record() { return this.detailOf === this.picked ? this.detail : null; }

  async enter() {
    // an older waveod never answers 0x1F000034: asking would stall for the timeout and leave the screen reading
    this.old = !studio.canTcap;
    if (this.old) {
      this.slots = null;
      return;
    }
    const first = this.slots === null;
    try {
      this.slots = await studio.call((b) => b.tcaps());
    } catch (e) {
      studio.say(errorText(e), 'error');
      return;
    }
    // opened: a capture to look at rather than 50 empty slots (the picked slot after that is the user's)
    const used = first ? this.slots.find((x) => x.used) : undefined;
    if (used) this.picked = used.slot;
    await this.load();
  }

  /** the picked slot's record: the list says whether there is one, the read gives its fields and its FIR */
  async load() {
    const n = this.picked;
    const s = this.slots?.[n];
    this.detail = null;
    this.detailOf = -1;
    this.failed = false;
    if (!s?.used) return;
    this.reading = true;
    try {
      const d = await studio.call((b) => b.tcapSlot(n));
      this.detail = d;
      this.detailOf = d ? n : -1;
      this.failed = !d;                      // used in the list, nothing came back: damaged
    } catch (e) {
      this.failed = true;
      studio.say(errorText(e), 'error');
    } finally {
      this.reading = false;
    }
  }

  async pick(slot: number) {
    if (this.picked === slot) return;
    this.picked = slot;
    await this.load();
  }

  /** the bank read again (a capture written on the pedal meanwhile, a card in) */
  async refresh() {
    await this.enter();
  }

  /** a .tcap for the picked slot: checked and shown, nothing written yet */
  async pickFile() {
    try {
      const f = await studio.call((b) => b.pickTcap());
      if (f) this.offer(f);
    } catch (e) {
      studio.ask({ title: t('tcap.import'), text: errorText(e), actions: [{ id: 'ok', label: t('tcap.close') }] });
    }
  }

  /** the .tcap (picked on disk) for the picked slot: the sheet that writes it */
  offer(f: TcapFile) {
    this.draft = { slot: this.picked, file: f, name: (f.name || f.file.slice(0, 17)).slice(0, 17), busy: false };
  }

  async write() {
    const d = this.draft;
    if (!d || !d.name.trim()) return;
    d.busy = true;
    try {
      this.slots = await studio.call((b) => b.tcapImport(d.slot, d.file.path, d.name));
      this.draft = null;
      this.picked = d.slot;
      await this.load();
      studio.say(t('tcap.written', { n: d.slot + 1, name: d.name.trim(), mode: d.file.mode_text }));
      void studio.reloadCatalogs([MENU_CLONE]);
    } catch (e) {
      d.busy = false;
      studio.say(errorText(e), 'error');
    }
  }

  /** the picked slot's capture deleted, after saying what goes: the record is gone, and a preset whose Clone block
      holds the slot shows it as missing (the block passes the signal). The list comes back with the slot empty. */
  async remove() {
    const s = this.slot;
    if (!s?.used) return;
    const id = await studio.ask({
      title: t('tcap.delete_title', { n: s.slot + 1 }),
      text: t('tcap.delete_text'),
      actions: [{ id: 'go', label: t('tcap.delete_go'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id !== 'go') return;
    try {
      this.slots = await studio.call((b) => b.tcapDelete(s.slot));
      this.picked = s.slot;
      await this.load();                     // the slot now empty: the details go, the list says so
      studio.say(t('tcap.deleted', { n: s.slot + 1, name: s.name }));
      void studio.reloadCatalogs([MENU_CLONE]);
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  /** the picked slot's record into a .tcap (the 1184 bytes as the bank keeps them) */
  async exportTcap() {
    try {
      const r = await studio.call((b) => b.tcapExport(this.picked));
      if (r) studio.say(t('tcap.exported', { file: r.file }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  /** the picked slot's FIR into an IR .wav the IRs screen imports */
  async exportWav() {
    try {
      const r = await studio.call((b) => b.tcapExportWav(this.picked));
      if (r) studio.say(t('tcap.wav_exported', { file: r.file }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }
}

export const tcap = new Tcap();
