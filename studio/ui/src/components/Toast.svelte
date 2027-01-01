<script lang="ts">
  import { studio } from '../lib/store.svelte';

  let shown = $state<typeof studio.toast>(null);
  $effect(() => {
    const t = studio.toast;
    if (!t) return;
    shown = t;
    const ms = t.kind === 'error' ? 5200 : t.action ? 7000 : 2800;
    const id = setTimeout(() => { if (shown === t) shown = null; }, ms);
    return () => clearTimeout(id);
  });
  function act() {
    const a = shown?.action;
    shown = null;
    a?.run();
  }
</script>

{#if shown}
  {#key shown.at}
    <div class={['toast', { error: shown.kind === 'error', low: studio.screen !== 'grid' }]}
         role={shown.kind === 'error' ? 'alert' : 'status'}>
      <svg class="ic" width="16" height="16" viewBox="0 0 24 24" aria-hidden="true">
        <path d={shown.kind === 'error' ? 'M6 6l12 12M18 6L6 18' : 'M5 12.5l4.5 4.5L19 7.5'} />
      </svg>
      <span>{shown.text}</span>
      {#if shown.action}<button onclick={act}>{shown.action.label}</button>{/if}
    </div>
  {/key}
{/if}

<style>
  .toast {
    position: fixed; left: 50%; bottom: 254px; transform: translateX(-50%); z-index: 58;
    display: flex; align-items: center; gap: 12px; max-width: 640px; min-height: 40px; padding: 8px 18px;
    border-radius: 20px; background: var(--raised); box-shadow: var(--float-shadow);
    font: 600 15px/1.35 var(--f-display); color: var(--primary); animation: rise 0.3s var(--ease-out);
  }
  .toast.low { bottom: 28px; }
  .ic { flex: none; fill: none; stroke: var(--ok); stroke-width: 2.4; stroke-linecap: round; stroke-linejoin: round; }
  /* the pedal refusing or a step failing: amber, as the pedal's own notices */
  .toast.error { background: var(--accent-bg); color: var(--accent); }
  .toast.error .ic { stroke: var(--accent); }
  button {
    flex: none; height: 28px; margin: 0 -8px 0 4px; padding: 0 12px; border-radius: 14px;
    font: 600 15px var(--f-display); color: var(--accent); background: var(--picked);
  }
  .toast.error button { background: var(--accent-low); }
  button:hover { filter: brightness(1.15); }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, 8px); } }
  @media (prefers-reduced-motion: reduce) { .toast { animation: none; } }
</style>
