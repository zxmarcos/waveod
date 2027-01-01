<script lang="ts">
  // The grid's context menu (a right click, or the keyboard's menu key): on a block, copy it, paste the clipboard over
  // it, turn it on or off, keep it as a favorite, take it out; on an empty cell, paste the clipboard there. It opens
  // at the pointer, kept inside the window; Esc, Tab or a click elsewhere close it, the arrows move between items.
  import { tick } from 'svelte';
  import Icon from './Icon.svelte';
  import { moveFocus } from '../lib/floating';
  import { studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { IconName } from '../lib/menus';

  let { x, y, slot = -1, cell = -1, onclose }:
    { x: number; y: number; slot?: number; cell?: number; onclose: () => void } = $props();

  const blk = $derived(slot >= 0 ? studio.rig?.blocks.find((b) => b.slot === slot) ?? null : null);
  const clip = $derived(studio.blockClip);
  const mac = typeof navigator !== 'undefined' && /Mac|iPhone|iPad/.test(navigator.platform || navigator.userAgent);
  const keyOf = (k: string) => (mac ? '⌘' : 'Ctrl+') + k;

  type Item = { icon: IconName; label: string; hint?: string; title?: string; off?: boolean; danger?: boolean;
                run: () => void } | 'line';
  const items = $derived.by<Item[]>(() => {
    const out: Item[] = [];
    if (studio.canClipboard) {
      if (blk) out.push({ icon: 'copy', label: t('grid.clip_copy'), hint: keyOf('C'),
                          off: blk.kind === 'missing',
                          run: () => void studio.copyBlock(blk.slot) });
      out.push({ icon: 'paste', label: blk ? t('grid.clip_paste_over') : t('grid.clip_paste_here'), hint: keyOf('V'),
                 title: clip ? t('grid.clip_paste_title', { name: clip.name }) : t('grid.clip_empty'), off: !clip,
                 run: () => void (blk ? studio.pasteBlock(blk.slot) : studio.pasteBlock(undefined, cell)) });
    }
    if (blk) {
      if (out.length) out.push('line');
      out.push({ icon: 'power', label: blk.on ? t('grid.turn_off') : t('grid.turn_on'),
                 run: () => void studio.toggle(blk.slot) });
      if (studio.canFavorites)
        out.push({ icon: 'star', label: t('fav.save_block_title'), run: () => void studio.saveFavorite(blk.slot) });
      out.push({ icon: 'trash', label: t('common.remove'), danger: true, run: () => void studio.remove(blk.slot) });
    }
    return out;
  });

  const MARGIN = 8;
  let menu = $state<HTMLDivElement>();
  let left = $state(0);
  let top = $state(0);
  let placed = $state(false);

  $effect(() => {                                   // measured once in the page, then kept inside the window
    if (!menu) return;
    left = Math.max(MARGIN, Math.min(x, window.innerWidth - menu.offsetWidth - MARGIN));
    top = Math.max(MARGIN, Math.min(y, window.innerHeight - menu.offsetHeight - MARGIN));
    placed = true;
    // hidden until placed: focus once the update that shows it is in
    void tick().then(() => menu?.querySelector<HTMLButtonElement>('button:not(:disabled)')?.focus());
  });

  $effect(() => {
    const away = (e: PointerEvent) => {
      if (!(e.target instanceof Node) || !menu?.contains(e.target)) onclose();
    };
    window.addEventListener('pointerdown', away, true);
    window.addEventListener('resize', onclose);
    window.addEventListener('blur', onclose);
    return () => {
      window.removeEventListener('pointerdown', away, true);
      window.removeEventListener('resize', onclose);
      window.removeEventListener('blur', onclose);
    };
  });

  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' || e.key === 'Tab') {
      e.preventDefault();
      e.stopPropagation();
      onclose();
    } else if (menu && moveFocus(menu, e)) {
      e.stopPropagation();
    }
  }

  function pick(run: () => void) {
    run();                                          // first: closing drops the props the action reads
    onclose();
  }
</script>

{#if items.length}
  <div class={['menu', { placed }]} bind:this={menu} role="menu" tabindex="-1"
       aria-label={blk ? blk.name : t('grid.empty_aria', { row: Math.floor(cell / 6) + 1, col: (cell % 6) + 1 })}
       style:left="{left}px" style:top="{top}px" onkeydown={key}>
    {#each items as it, n (n)}
      {#if it === 'line'}
        <hr />
      {:else}
        <button class={['item', { danger: it.danger }]} role="menuitem" disabled={it.off} title={it.title}
                onclick={() => pick(it.run)}>
          <Icon name={it.icon} size={17} stroke={2} />
          <span class="label">{it.label}</span>
          {#if it.hint}<span class="hint">{it.hint}</span>{/if}
        </button>
      {/if}
    {/each}
  </div>
{/if}

<style>
  .menu {
    position: fixed;
    z-index: 40;
    min-width: 220px;
    padding: 5px;
    background: var(--raised);
    border: 1px solid var(--border-off);
    border-radius: var(--r-md);
    box-shadow: var(--float-shadow);
    visibility: hidden;
  }
  .menu.placed { visibility: visible; animation: menu-in 0.14s var(--ease-out); }
  .item {
    display: flex;
    align-items: center;
    gap: 10px;
    width: 100%;
    height: 34px;
    padding: 0 10px;
    border-radius: var(--r-sm);
    text-align: left;
    font: 600 14.5px/1 var(--f-display);
    color: var(--text);
  }
  .item :global(svg) { flex: none; color: var(--label); }
  .label { flex: 1; }
  .hint { font: 500 12px/1 var(--f-value); color: var(--label); }
  .item:hover:not(:disabled), .item:focus-visible { background: var(--track); outline: none; }
  .item:hover:not(:disabled) :global(svg) { color: var(--text); }
  .item:disabled { color: var(--dim); cursor: default; }
  .item:disabled :global(svg), .item:disabled .hint { color: var(--dim); }
  .item.danger:hover:not(:disabled), .item.danger:hover:not(:disabled) :global(svg) { color: var(--error); }
  hr { height: 1px; margin: 4px 6px; border: 0; background: var(--line); }
  @keyframes menu-in { from { opacity: 0; transform: translateY(-3px); } }
  @media (prefers-reduced-motion: reduce) { .menu.placed { animation: none; } }
</style>
