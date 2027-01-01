<script lang="ts">
  import { remote } from './store.svelte';
  import { change, markParam } from './params';
  import Control from './Control.svelte';

  let { slot }: { slot: number } = $props();

  const name = $derived(remote.state?.blocks?.find((b) => b.slot === slot)?.name ?? '');
</script>

<div>
  {#each remote.params[slot] ?? [] as p (p.k)}
    {const m = $derived(markParam(slot, name, p))}
    {#if p.options.length}
      <label class={{ changed: m.changed }}>
        <select value={p.value} onchange={(e) => change(slot, p, Number(e.currentTarget.value))}>
          {#each p.options as option, i (i)}<option value={i}>{option}</option>{/each}
        </select>
        <span>{p.name}</span>
        {#if m.revert}<button onclick={(e) => { e.preventDefault(); m.revert(); }}>↺ {m.saved}</button>{/if}
      </label>
    {:else}
      <Control label={p.name} value={p.value} min={p.min} max={p.max} step={p.step} text={p.text}
               change={(v) => change(slot, p, v)} {...m} />
    {/if}
  {/each}
</div>

<style>
  div { display: flex; flex-wrap: wrap; gap: 8px 10px; align-items: flex-end; }
  label { display: flex; flex-direction: column; align-items: center; gap: 4px; color: var(--second); font-size: 14px; }
  .changed select { border-color: var(--accent); background: var(--picked); }
  button {
    font: inherit; font-size: 14px; min-height: 32px; color: var(--primary); background: var(--surface);
    border: 1px solid var(--accent); border-radius: var(--r-sm); cursor: pointer;
  }
  select {
    font: inherit; font-size: 16px; min-height: 44px; max-width: 160px; color: var(--primary); background: var(--surface);
    border: 1px solid var(--deep); border-radius: var(--r-sm);
  }
</style>
