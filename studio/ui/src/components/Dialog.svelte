<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  // The questions the app asks (studio.ask) and the progress of a long task (backup, restore), in the middle of
  // the window over a dimmed page.
  import { studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';

  const d = $derived(studio.dialog);
  const p = $derived(studio.progress);
  const pct = $derived(p && p.total ? Math.round((100 * p.done) / p.total) : 0);

  function focusFirst(node: HTMLElement) {
    const field = node.querySelector<HTMLInputElement>('input.field');
    if (field) {
      field.focus();
      field.select();
      return;
    }
    node.querySelector<HTMLElement>('button.primary, button.danger, button')?.focus();
  }
  function enter(e: KeyboardEvent) {
    const primary = d?.actions.find((a) => a.kind === 'primary');
    if (e.key === 'Enter' && d && primary) {
      e.preventDefault();
      d.answer(primary.id);
    }
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && d) {
      e.stopPropagation();
      d.answer(null);
    }
  }
</script>

{#if d}
  <div class="veil" role="presentation" onclick={() => d.answer(null)}></div>
  <div class="box" role="alertdialog" aria-modal="true" aria-labelledby="dlg-title" aria-describedby="dlg-text"
       tabindex="-1" onkeydown={key} {@attach fromAction(focusFirst)}>
    <h3 id="dlg-title">{d.title}</h3>
    <p id="dlg-text">{d.text}</p>
    {#if d.list?.length}
      <ul class="list">
        {#each d.list as l, i (i)}<li class={{ warn: l.warn }}>{l.text}</li>{/each}
      </ul>
    {/if}
    {#if d.input}
      <input class="field" type="text" maxlength={d.input.max} bind:value={d.input.value} spellcheck="false"
             onkeydown={enter} aria-labelledby="dlg-title" />
    {/if}
    <div class="actions">
      {#each d.actions as a (a.id)}
        <button class={a.kind ?? ''} onclick={() => d.answer(a.id)}>{a.label}</button>
      {/each}
    </div>
  </div>
{:else if p}
  <div class="veil" role="presentation"></div>
  <div class="box busy" role="status" aria-live="polite">
    <h3>{p.label}</h3>
    <p>{p.total ? t('store.progress', { done: p.done, total: p.total, unit: p.unit ?? 'presets' }) : t('store.progress_wait')}</p>
    <div class="bar" role="progressbar" aria-valuemin="0" aria-valuemax="100" aria-valuenow={pct}>
      <span style:transform="scaleX({p.total ? pct / 100 : 0.06})" class={{ wait: !p.total }}></span>
    </div>
    {#if p.cancel}<div class="actions cancel"><button onclick={() => studio.cancelLong()}>{t('common.cancel')}</button></div>{/if}
  </div>
{/if}

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); animation: fade 0.18s; }
  .box {
    position: fixed; z-index: 61; left: 50%; top: 40%; transform: translate(-50%, -50%);
    width: min(460px, calc(100vw - 32px)); padding: 24px 24px 22px; border-radius: 16px;
    background: var(--deep); box-shadow: var(--float-shadow); animation: rise 0.24s var(--ease-out);
  }
  .box:focus { outline: none; }
  h3 { margin: 0 0 10px; font: 600 26px/30px var(--f-display); color: var(--primary); }
  p { margin: 0 0 22px; font-size: 15px; line-height: 1.5; color: var(--second); }
  .list {
    max-height: 40vh; overflow: auto; margin: -10px 0 22px; padding: 10px 14px; border-radius: 12px;
    background: var(--sunk); list-style: none; font-size: 14px; line-height: 1.6; color: var(--second);
  }
  .list .warn { color: var(--error); }
  /* the main action comes first in the list and sits at the right */
  .actions { display: flex; flex-direction: row-reverse; flex-wrap: wrap; gap: 8px; }
  .field {
    display: block; width: 100%; height: 40px; margin: -8px 0 20px; padding: 0 14px; border: 0; border-radius: 12px;
    background: var(--sunk); font: 600 17px var(--f-display); color: var(--primary);
  }
  .field:focus { outline: 2px solid var(--accent); outline-offset: -2px; }
  .actions button {
    height: 36px; padding: 0 16px; border-radius: 18px; background: var(--raised); color: var(--primary);
    font: 600 15px var(--f-display); white-space: nowrap;
  }
  .actions button:hover { background: var(--picked); }
  .actions .primary { background: var(--accent); color: var(--on-fill); }
  .actions .primary:hover { background: var(--accent); filter: brightness(1.08); }
  .actions .danger { background: var(--error); color: var(--on-error); }
  .actions .danger:hover { background: var(--error); filter: brightness(1.08); }
  .actions button:focus-visible { outline: 2px solid var(--primary); outline-offset: 2px; }
  .busy p { margin-bottom: 14px; font-size: 14px; color: var(--second); }
  .cancel { margin-top: 18px; }
  .bar { height: 6px; border-radius: 3px; background: var(--raised); overflow: hidden; }
  .bar span { display: block; height: 100%; background: var(--accent); transform-origin: left; transition: transform 0.2s; }
  .bar .wait { width: 6%; transform: none !important; animation: slide 1.1s ease-in-out infinite alternate; }
  @keyframes fade { from { opacity: 0; } }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, calc(-50% + 8px)); } }
  @keyframes slide { from { translate: 0; } to { translate: 1567%; } }
  @media (prefers-reduced-motion: reduce) { .veil, .box { animation: none; } }
</style>
