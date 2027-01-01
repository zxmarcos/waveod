// Author: Matt Lalumiere
// The memory screen's state: what the pedal holds by kind, what uses it, and the copies of what was deleted
// (webapp.Api memory / memory_usage / vault_list, spec 004).

import { errorText, type Backend } from './api';
import { t, type MsgKey } from './i18n.svelte';
import { presetLabel, studio } from './store.svelte';
import type { MemoryInfo, MemoryUsage, MemoryUser, VaultItem } from './types';

export const KIND_NAMES: Record<VaultItem['kind'], MsgKey> = {
  preset: 'mem.kind_preset', module: 'mem.kind_module', drum: 'mem.kind_drum', favorite: 'mem.kind_favorite',
  theme: 'mem.kind_theme', ir: 'mem.kind_ir', capture: 'mem.kind_capture',
};

/** what uses an item, one line each; `null`: not looked up yet */
export function usedBy(u: MemoryUser | undefined): string[] {
  const out: string[] = [];
  if (u?.presets.length) {
    out.push(t('mem.used_presets', { list: u.presets.map((p) => `${presetLabel(p.index)} ${p.name}`.trim()).join(', ') }));
  }
  if (u?.favorites.length) out.push(t('mem.used_favorites', { list: u.favorites.join(', ') }));
  return out;
}

class Memory {
  info = $state<MemoryInfo | null>(null);
  usage = $state<MemoryUsage | null>(null);
  vault = $state<VaultItem[]>([]);
  busy = $state(false);

  /** the screen is shown, or "read again" */
  async enter() {
    if (this.busy) return;
    this.busy = true;
    this.usage = null;
    try {
      this.vault = await studio.direct((b) => b.vaultList());
      this.info = await studio.callLong(t('py.task_memory'), (b) => b.memory());
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
    this.busy = false;
  }

  async readUsage(): Promise<boolean> {
    try {
      this.usage = await studio.callLong(t('py.task_memory_use'), (b) => b.memoryUsage());
      return true;
    } catch (e) {
      studio.say(errorText(e), 'error');
      return false;
    }
  }

  async deleteModule(id: number, name: string) {
    // the question names the presets that use it, so they are looked up first
    if (!this.usage && !(await this.readUsage())) return;
    await this.remove(name, usedBy(this.usage?.modules[id]), async (b) => {
      await b.removeModules([id]);
      studio.libraryGen++;
    });
  }

  deleteDrum(place: number, name: string) {
    return this.remove(name, [], (b) => b.drumEmpty(place));
  }

  async deleteFavorite(key: number, name: string) {
    await this.remove(name, [], (b) => b.favoriteDelete(key));
    await studio.loadFavorites();
  }

  // the question names the presets that use it, so they are looked up first
  async deleteIr(slot: number, name: string) {
    if (!this.usage && !(await this.readUsage())) return;
    await this.remove(name, usedBy(this.usage?.irs[slot]), (b) => b.irDelete(slot));
  }

  async deleteCapture(slot: number, name: string) {
    if (!this.usage && !(await this.readUsage())) return;
    await this.remove(name, usedBy(this.usage?.captures[slot]), (b) => b.captureDelete(slot));
  }

  deleteTheme(place: number, name: string) {
    return this.remove(name, [], (b) => b.themeRemove(place));
  }

  private async remove(name: string, uses: string[], fn: (b: Backend) => Promise<unknown>) {
    const id = await studio.ask({
      title: t('mem.delete_title', { name }),
      text: t('mem.delete_body'),
      list: uses.map((text) => ({ text, warn: true })),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'delete', label: t('mem.delete'), kind: 'danger' }],
    });
    if (id !== 'delete') return;
    try {
      await studio.callLong(t('mem.delete'), fn);
      studio.say(t('mem.deleted', { name }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
    await this.enter();
  }

  async restore(v: VaultItem) {
    const id = await studio.ask({
      title: t('mem.restore_title', { name: v.name || t(KIND_NAMES[v.kind]) }),
      text: t('mem.restore_body'),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'restore', label: t('mem.restore'), kind: 'primary' }],
    });
    if (id !== 'restore') return;
    try {
      const r = await studio.callLong(t('py.task_vault_restore'), (b) => b.vaultRestore(v.id));
      if (r.kind === 'module') studio.libraryGen++;
      if (r.kind === 'preset') await studio.reread([r.place]);
      if (r.kind === 'favorite') await studio.loadFavorites();
      studio.say(t('mem.restored', { name: v.name || t(KIND_NAMES[v.kind]) }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
    await this.enter();
  }
}

export const memory = new Memory();
