<!--
  The confirmation sheet for modules about to go into the pedal's library, shared by the effects screen and the
  community's library tab: what each file is, what it does to the installed module of the same id, and install/cancel.
  One that would take another effect's place, or go back a release, is left out until its box is ticked
  (docs/wvfx_package.md, "Installing over another block").
-->
<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  import Icon from './Icon.svelte';
  import { menuInfo } from '../lib/menus';
  import { effects, kb } from '../lib/fx.svelte';
  import { i18n, t } from '../lib/i18n.svelte';
  import { runsOne } from '../lib/editors';
  import type { ModulePick } from '../lib/types';

  let { picks, title, hint, hintError = '', note = '', installLabel, onInstall, onCancel }: {
    picks: ModulePick[]; title: string; hint: string; hintError?: string; note?: string; installLabel: (n: number) => string;
    onInstall: (good: ModulePick[]) => void; onCancel: () => void;
  } = $props();

  let agreed = $state<Record<string, boolean>>({});
  const keyOf = (p: ModulePick) => p.slug ?? p.path ?? p.file;
  const good = $derived(picks.filter((p) => !p.error && (!effects.asks(p) || agreed[keyOf(p)])));

  /** the word at the right of a file */
  function word(p: ModulePick): string {
    const f = effects.fate(p);
    if (f === 'new') return t('fx.new');
    if (f === 'same') return t('fx.same');
    if (f === 'update') return t('fx.update', { old: effects.installed(p.id)?.release ?? '' });
    return t('fx.replaces');
  }
  /** what the user has to know before it takes the installed one's place */
  function question(p: ModulePick): string {
    const old = effects.installed(p.id);
    const v = { name: old?.name ?? '', uid: old?.uid ?? '', old: old?.release ?? '', release: p.release ?? '' };
    switch (effects.fate(p)) {
      case 'rebuilt': return t('fx.ask_rebuilt', v);
      case 'back': return t('fx.ask_back', v);
      case 'other': return t('fx.ask_other', v);
      case 'unknown': return t('fx.ask_unknown', v);
      default: return t('fx.ask_unnamed', v);
    }
  }
  /** who made a package, and what comes in it for this Studio */
  function about(p: ModulePick): string[] {
    const k = p.package, out: string[] = [];
    if (!k) return out;
    const text = k.description[i18n.lang] ?? k.description.en;
    if (text) out.push(text);
    const who = k.author && k.license ? t('fx.by_licence', { author: k.author, license: k.license }) : k.author || k.license;
    if (who) out.push(who);
    if (k.editor) out.push(!k.editor.runs ? t('fx.editor_macos') : runsOne(k.editor.kinds) ? t('fx.with_editor') : t('fx.editor_newer'));
    return out;
  }
  function take(node: HTMLElement) {
    // Enter installs, unless there is something to read first
    const el = node.querySelector<HTMLElement>(picks.some((p) => effects.asks(p)) ? 'footer button' : 'footer .primary');
    (el ?? node).focus();
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      onCancel();
    }
  }
</script>

<div class="veil" role="presentation" onclick={onCancel}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="module-sheet-title" tabindex="-1" onkeydown={key} {@attach fromAction(take)}>
  <h3 id="module-sheet-title">{title}</h3>
  <ul>
    {#each picks as p (keyOf(p))}
      {const mi = $derived(p.menu !== undefined ? menuInfo(p.menu) : null)}
      {const f = $derived(p.error ? null : effects.fate(p))}
      <li class={{ bad: !!p.error }} style:--c={mi?.color ?? 'var(--error)'} style:--dark={mi?.dark ?? 'var(--error-bg)'}>
        <span class="ic">{#if mi}<Icon name={mi.icon} size={18} stroke={2} />{:else}<Icon name="close" size={18} stroke={2} />{/if}</span>
        <div class="txt">
          <b>{p.error ? p.file : p.name}</b>
          <small>{p.error ? p.error : t('fx.pick_info', { menu: `${mi?.name}${p.category ? ` · ${p.category}` : ''}`,
                                                          knobs: p.params?.length ?? 0, size: kb(p.size ?? 0), file: p.file })}</small>
          {#if p.uid}<small class="uid">{t('fx.origin', { uid: p.uid, release: p.release ?? '' })}</small>{/if}
          {#each about(p) as line, n (n)}<p class="about">{line}</p>{/each}
          {#if !p.error && effects.hidesScreen(p)}<p class="about warn">{t('fx.screen_old')}</p>{/if}
          {#if effects.asks(p)}
            <div class="ask">
              <p>{question(p)}</p>
              <label><input type="checkbox" bind:checked={agreed[keyOf(p)]} /> {t('fx.ask_ok')}</label>
            </div>
          {/if}
        </div>
        {#if f}<span class={['state', { replace: f !== 'new' && f !== 'same' }]}>{word(p)}</span>{/if}
      </li>
    {/each}
  </ul>
  <p class="hint">{hint} {#if picks.some((p) => p.error)}{hintError}{/if}{#if note} {note}{/if}</p>
  <footer>
    <button onclick={onCancel}>{t('common.cancel')}</button>
    <button class="primary" disabled={!good.length} onclick={() => onInstall(good)}>{installLabel(good.length)}</button>
  </footer>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%);
    width: min(620px, calc(100vw - 48px)); max-height: calc(100vh - 48px); overflow-y: auto;
    padding: 22px 22px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  .sheet h3 { margin: 0 0 14px; font: 600 22px var(--f-display); }
  .sheet ul { list-style: none; margin: 0 0 14px; padding: 0; display: flex; flex-direction: column; gap: 6px; }
  .sheet li { display: flex; align-items: flex-start; gap: 12px; padding: 8px 12px; border-radius: 12px; background: var(--surface); }
  .ic { width: 36px; height: 36px; display: grid; place-items: center; border-radius: 9px; background: var(--dark); color: var(--c); flex: none; }
  .txt { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .txt b { font: 600 16px var(--f-display); }
  .txt small { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .bad .txt small { color: var(--error); white-space: normal; }
  .about { margin: 4px 0 0; font-size: 14px; line-height: 1.4; color: var(--second); overflow-wrap: anywhere; }
  .about.warn { color: var(--problem); }
  .ask { margin: 8px 0 4px; padding: 10px 12px; border-radius: 10px; background: var(--problem-bg); font-size: 14px; line-height: 1.45; }
  .ask p { margin: 0 0 8px; overflow-wrap: anywhere; }
  .ask label { display: inline-flex; align-items: center; gap: 8px; font: 600 14px var(--f-display); cursor: pointer; }
  .ask input { width: 16px; height: 16px; accent-color: var(--accent); }
  .state { font: 600 13px/36px var(--f-display); color: var(--ok); white-space: nowrap; }
  .state.replace { color: var(--accent); }
  .hint { margin: 0 0 16px; font-size: 14px; color: var(--second); line-height: 1.45; }
  .sheet footer { display: flex; justify-content: flex-end; gap: 8px; }
  .sheet footer button {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 16px; border-radius: 18px;
    background: var(--raised); font: 600 15px/1 var(--f-display); transition: background 0.15s;
  }
  .sheet footer button:not(.primary):hover { background: var(--picked); }
  .sheet footer button.primary { background: var(--accent); color: var(--on-fill); }
  .sheet footer button.primary:hover:not(:disabled) { background: var(--accent-hover); }
  .sheet footer button.primary:disabled { opacity: 0.5; cursor: default; }
</style>
