<script lang="ts">
  import type { Snippet } from 'svelte';
  import { t } from '../lib/i18n.svelte';

  let { title, close, children }: { title: string; close: () => void; children: Snippet } = $props();
</script>

<div class="veil" role="presentation" onclick={(e) => e.target === e.currentTarget && close()}>
  <div class="sheet" role="dialog" aria-modal="true" aria-label={title}>
    <div class="head">
      <h2>{title}</h2>
      <button onclick={close} aria-label={t('phone.close')}>✕</button>
    </div>
    <div class="body">{@render children()}</div>
  </div>
</div>

<style>
  .veil { position: fixed; inset: 0; background: var(--veil); display: flex; align-items: flex-end; justify-content: center; z-index: 1; }
  .sheet {
    width: min(100%, 560px); max-height: 85%; display: flex; flex-direction: column; background: var(--sunk);
    border: 1px solid var(--edge); border-radius: var(--r-lg) var(--r-lg) 0 0; box-shadow: var(--float-shadow);
    padding: 12px 16px calc(env(safe-area-inset-bottom) + 16px);
  }
  .head { display: flex; align-items: center; justify-content: space-between; gap: 12px; margin-bottom: 8px; }
  h2 { margin: 0; font-size: 20px; }
  .head button { width: 44px; height: 44px; font: inherit; color: inherit; background: none; border: none; }
  .body { overflow: auto; }
</style>
