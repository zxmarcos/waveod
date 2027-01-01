<script lang="ts">
  // A pack (.wvpack) on its way into a place: the preset and every capture, IR and effect module it brings, each
  // with where it goes on this pedal (already there, a free slot, or one the user picks). Nothing is written until
  // "Importar"; nothing the pedal holds is replaced unless the user picks its slot, and a module (native code from
  // whoever made the pack) is installed only when its box is ticked.
  import Icon from './Icon.svelte';
  import { presetLabel, studio, isVacant } from '../lib/store.svelte';
  import { t, tn } from '../lib/i18n.svelte';
  import { runsOne } from '../lib/editors';
  import { effects } from '../lib/fx.svelte';
  import type { PackItem, PackChoice } from '../lib/types';

  const pk = $derived(studio.pack!);
  const plan = $derived(pk.plan);
  const things = $derived(plan.items.filter((it) => it.type !== 'module'));
  const modules = $derived(plan.items.filter((it) => it.type === 'module'));
  const to = $derived(studio.presets[pk.index]);
  const live = $derived(studio.rig?.index === pk.index && studio.rig.dirty);
  const writes = $derived(things.filter((it) => it.action === 'write' || it.action === 'replace').length);
  const installs = $derived(modules.filter((it) => it.action === 'install' || it.action === 'replace').length);

  const typeLabel = (it: PackItem) =>
    it.type === 'ir' ? t('pack.type_ir') : it.kind === 'nam' ? t('pack.type_nam') : t('pack.type_clone');
  const slotName = (it: PackItem, n: number | null) => {
    if (n === null) return '';
    const o = it.options?.[n];
    return o?.name || (it.type === 'ir' ? `User IR ${n + 1}` : `Clone ${n + 1}`);
  };

  /** what the pack's module does to the pedal's of the same id, once its box is ticked */
  function replacing(it: PackItem): string {
    const v = { name: it.old?.name ?? '', uid: it.old?.uid ?? '', old: it.old?.release ?? '', release: it.release ?? '' };
    switch (it.fate) {
      case 'update': return t('fx.update', v);
      case 'back': return t('fx.ask_back', v);
      case 'other': return t('fx.ask_other', v);
      case 'unknown': return t('fx.ask_unknown', v);
      case 'unnamed': return t('fx.ask_unnamed', v);
      default: return t('fx.replaces');
    }
  }
  /** the module's editor for the Studio: a line under its state ('' when there is nothing to say) */
  function editorLine(it: PackItem): string {
    const e = it.editor;
    if (!e) return '';
    if (e.error) return t('pack.editor_bad', { error: e.error });
    if (!e.runs) return t('fx.editor_macos');
    if (it.action === 'installed') return e.here ? '' : t('fx.with_editor');
    return runsOne(e.kinds) ? t('fx.with_editor') : t('fx.editor_newer');
  }

  /** the module this pack puts (or could put) on the pedal, or the same one there, has a screen the firmware does not show */
  const screenOld = (it: PackItem) =>
    ['install', 'skip', 'replace', 'installed'].includes(it.action) && effects.hidesScreen(it);

  function status(it: PackItem): { text: string; tone: 'ok' | 'warn' | 'lost' | 'muted' } {
    const n = it.dst === null ? 0 : it.dst + 1;
    switch (it.action) {
      case 'reuse': return { text: t('pack.reuse', { n }), tone: 'ok' };
      case 'write': return { text: t('pack.write', { n }), tone: 'ok' };
      case 'replace': if (it.type === 'module') return { text: replacing(it), tone: it.fate === 'update' ? 'ok' : 'lost' };
                      return { text: t('pack.replace', { n, name: slotName(it, it.dst) }), tone: 'lost' };
      case 'factory': return { text: t('pack.factory', { n }), tone: 'ok' };
      case 'changed': return { text: t('pack.changed', { n, name: slotName(it, it.dst) }), tone: 'warn' };
      case 'empty': return { text: t('pack.empty', { n }), tone: 'muted' };
      case 'skip': return it.type === 'module' ? { text: t('pack.module_skip'), tone: 'warn' }
                                               : { text: t('pack.skip', { n: it.src + 1 }), tone: 'warn' };
      case 'pick': return { text: t('pack.pick'), tone: 'lost' };
      case 'conflict': return { text: t('pack.conflict', { n }), tone: 'lost' };
      case 'firmware': return { text: t('pack.firmware'), tone: 'ok' };
      case 'installed': return { text: t('pack.installed'), tone: 'ok' };
      case 'keep': return it.fate === 'other' ? { text: t('pack.keep_other', { name: it.old?.name ?? '', uid: it.old?.uid ?? '' }), tone: 'warn' }
                                              : { text: t('pack.keep'), tone: 'muted' };
      case 'install': return { text: t('pack.install'), tone: 'ok' };
      case 'missing': return { text: t('pack.missing'), tone: 'warn' };
      case 'no_room': return { text: t('pack.no_room'), tone: 'lost' };
      default: return { text: '', tone: 'muted' };
    }
  }

  function pickSlot(it: PackItem, v: string) {
    const choice: PackChoice | null = v === 'auto' ? null : v === 'skip' ? 'skip' : Number(v);
    void studio.packChoose(it.key, choice);
  }
  const current = (it: PackItem) => {
    const c = pk.choices[it.key];
    return c === undefined ? (it.action === 'pick' ? '' : 'auto') : String(c);
  };
  function optionText(it: PackItem, o: { slot: number; name: string; used: boolean; same: boolean }) {
    const state = o.same ? t('pack.opt_same') : o.used ? t('pack.opt_used') : t('pack.opt_free');
    return `${o.slot + 1} · ${o.name || (it.type === 'ir' ? `User IR ${o.slot + 1}` : `Clone ${o.slot + 1}`)} (${state})`;
  }

  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      if (!pk.busy) studio.pack = null;
    }
  }
  const sizeText = (b: number) => (b >= 1024 ? `${Math.round(b / 1024)} KB` : `${b} B`);
</script>

<div class="veil" role="presentation" onclick={() => !pk.busy && (studio.pack = null)}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="pack-title" tabindex="-1" onkeydown={key}>
  <header>
    <h3 id="pack-title">{t('pack.title', { label: presetLabel(pk.index) })}</h3>
    <span class="file"><Icon name="file" size={15} stroke={2} /> {plan.file}</span>
  </header>

  <dl class="facts">
    <div><dt>{t('pack.preset')}</dt><dd>{plan.name || t('ctl.unnamed')}</dd></div>
    {#if plan.label}<div><dt>{t('pack.made_at')}</dt><dd>{plan.label}</dd></div>{/if}
    {#if plan.created}<div><dt>{t('pack.created')}</dt><dd>{plan.created.replace('T', ' ')}</dd></div>{/if}
    {#if plan.firmware}<div><dt>{t('pack.firmware_ver')}</dt><dd>{plan.firmware}</dd></div>{/if}
  </dl>

  <div class={['list', { busy: pk.busy }]}>
    {#if !things.length && !modules.length}
      <p class="none">{t('pack.nothing')}</p>
    {/if}
    {#if things.length}
      <h4>{t('pack.captures')}</h4>
      <ul>
        {#each things as it (it.key)}
          {const s = $derived(status(it))}
          <li>
            <span class="kind">{typeLabel(it)}</span>
            <span class="name" title={it.name}>{it.name || slotName(it, it.src)}</span>
            <span class="state {s.tone}">{s.text}</span>
            {#if it.options}
              <select value={current(it)} disabled={pk.busy} aria-label={t('pack.slot_for', { name: it.name })}
                      onchange={(e) => pickSlot(it, e.currentTarget.value)}>
                {#if it.action === 'pick' && pk.choices[it.key] === undefined}<option value="" disabled>{t('pack.choose')}</option>{/if}
                <option value="auto">{t('pack.auto')}</option>
                {#each it.options as o (o.slot)}<option value={String(o.slot)}>{optionText(it, o)}</option>{/each}
                <option value="skip">{t('pack.leave_out')}</option>
              </select>
            {:else}
              <span></span>
            {/if}
          </li>
        {/each}
      </ul>
    {/if}
    {#if modules.length}
      <h4>{t('pack.modules')}</h4>
      <ul>
        {#each modules as it (it.key)}
          {const s = $derived(status(it))}
          <li>
            <span class="kind">{t('pack.type_module')}</span>
            <span class="name" title={it.category ? `${it.category} › ${it.name}` : it.name}>{it.name || `0x${it.src.toString(16).padStart(8, '0')}`}</span>
            <span class="state {s.tone}">{s.text}{#if editorLine(it)}<small>{editorLine(it)}</small>{/if}{#if screenOld(it)}<small class="warn">{t('fx.screen_old')}</small>{/if}</span>
            {#if it.action === 'install' || (it.action === 'skip' && it.kind === 'module')}
              <label class="tick">
                <input type="checkbox" checked={it.action === 'install'} disabled={pk.busy}
                       onchange={(e) => studio.packChoose(it.key, e.currentTarget.checked ? 'install' : null)} />
                {t('pack.install_box', { size: sizeText(it.size) })}
              </label>
            {:else if it.action === 'keep' || (it.action === 'replace')}
              <label class="tick">
                <input type="checkbox" checked={it.action === 'replace'} disabled={pk.busy}
                       onchange={(e) => studio.packChoose(it.key, e.currentTarget.checked ? 'replace' : null)} />
                {it.fate === 'other' ? t('fx.ask_ok') : t('pack.use_pack_version')}
              </label>
            {:else if it.action === 'installed' && it.editor?.runs && !it.editor.here}
              <label class="tick">
                <input type="checkbox" checked={it.editor.keep} disabled={pk.busy}
                       onchange={(e) => studio.packChoose(it.key, e.currentTarget.checked ? 'editor' : null)} />
                {t('pack.keep_editor')}
              </label>
            {:else if it.action === 'no_room'}
              <label class="tick">
                <input type="checkbox" checked disabled={pk.busy} onchange={() => studio.packChoose(it.key, null)} />
                {t('pack.install_box', { size: sizeText(it.size) })}
              </label>
            {:else}
              <span></span>
            {/if}
          </li>
        {/each}
      </ul>
      {#if modules.some((it) => it.kind === 'module' && (it.action === 'skip' || it.action === 'install'))}
        <p class="note">{t('pack.module_note')}</p>
      {/if}
    {/if}
  </div>

  <footer>
    <p class={{ lost: !isVacant(to) || live }}>
      {#if !plan.ready}
        {t('pack.not_ready')}
      {:else}
        {!isVacant(to) ? t('pack.replaces_preset', { label: presetLabel(pk.index), name: to?.name || t('ctl.unnamed') })
                       : t('pack.place_empty', { label: presetLabel(pk.index) })}{live ? ' ' + t('store.import_live_lost') : ''}
        {#if writes || installs}<br />{tn('pack.writes', writes + installs)}{/if}
      {/if}
    </p>
    <button onclick={() => (studio.pack = null)} disabled={pk.busy}>{t('common.cancel')}</button>
    <button class={!isVacant(to) || plan.items.some((it) => it.action === 'replace') ? 'danger' : 'primary'}
            onclick={() => studio.packCommit()} disabled={pk.busy || !plan.ready}>
      {t('pack.import_to', { label: presetLabel(pk.index) })}
    </button>
  </footer>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); animation: fade 0.18s; }
  .sheet {
    position: fixed;
    z-index: 61;
    left: 50%;
    top: 50%;
    transform: translate(-50%, -50%);
    width: min(900px, calc(100vw - 48px));
    max-height: calc(100vh - 48px);
    display: flex;
    flex-direction: column;
    padding: 22px 24px 18px;
    border-radius: 14px;
    background: var(--raised);
    border: 1px solid var(--border-off);
    box-shadow: var(--float-shadow);
    animation: rise 0.24s var(--ease-out);
  }
  .sheet:focus { outline: none; }
  header { display: flex; align-items: baseline; gap: 14px; margin-bottom: 14px; }
  h3 { margin: 0; font: 700 24px/1.1 var(--f-display); }
  .file { display: flex; align-items: center; gap: 6px; font: 500 13px var(--f-value); color: var(--label); min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .facts { display: flex; gap: 32px; margin: 0 0 14px; flex-wrap: wrap; }
  .facts dt { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .facts dd { margin: 3px 0 0; font: 500 14.5px var(--f-value); }
  .list { flex: 1; min-height: 0; overflow-y: auto; margin-bottom: 16px; transition: opacity 0.15s; }
  .list.busy { opacity: 0.55; }
  h4 { margin: 10px 0 6px; font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  ul { list-style: none; margin: 0; padding: 0; border-top: 1px solid var(--line); }
  li {
    display: grid;
    grid-template-columns: 74px minmax(120px, 1fr) minmax(180px, 1.4fr) 250px;
    align-items: center;
    gap: 12px;
    min-height: 44px;
    padding: 6px 2px;
    border-bottom: 1px solid var(--line);
  }
  .kind { font: 600 11.5px var(--f-display); letter-spacing: 0.06em; text-transform: uppercase; color: var(--label); }
  .name { font: 600 15.5px var(--f-display); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .state { font-size: 13.5px; line-height: 1.35; }
  .state small { display: block; margin-top: 2px; font-size: 13px; color: var(--label); overflow-wrap: anywhere; }
  .state small.warn { color: var(--problem); }
  .state.ok { color: var(--text); }
  .state.muted { color: var(--label); }
  .state.warn { color: var(--problem); }
  .state.lost { color: var(--error); }
  select {
    height: 32px;
    padding: 0 8px;
    border-radius: var(--r-sm);
    background: var(--bg);
    border: 1px solid var(--border-off);
    outline: none;
    font: 500 13px var(--f-value);
    cursor: pointer;
    min-width: 0;
  }
  select:focus { border-color: var(--accent); }
  .tick { display: flex; align-items: center; gap: 8px; font-size: 13.5px; cursor: pointer; }
  .tick input { accent-color: var(--accent); width: 16px; height: 16px; }
  .note { margin: 8px 0 0; font-size: 13px; line-height: 1.45; color: var(--label); }
  .none { margin: 6px 0; color: var(--label); }
  footer { display: flex; align-items: center; gap: 8px; }
  footer p { flex: 1; margin: 0; font-size: 13.5px; line-height: 1.4; color: var(--label); }
  footer p.lost { color: var(--problem); }
  footer button { height: 36px; padding: 0 16px; border-radius: var(--r-sm); border: 1px solid var(--border-off); font: 600 15px var(--f-display); }
  footer button:hover:not(:disabled) { background: var(--track); }
  footer button:disabled { opacity: 0.5; cursor: default; }
  footer .primary { background: var(--accent); color: var(--accent-ink); border-color: var(--accent); font-weight: 700; }
  footer .primary:hover:not(:disabled) { background: var(--accent-hover); }
  footer .danger { background: var(--error); color: var(--on-error); border-color: transparent; }
  footer .danger:hover:not(:disabled) { background: var(--error-hover); }
  @keyframes fade { from { opacity: 0; } }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, calc(-50% + 8px)); } }
</style>
