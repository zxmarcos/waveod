<script lang="ts">
  // The three quick knobs: an empty one asks what it should turn.
  import { EDIT } from '../lib/types';
  import { t } from '../lib/i18n.svelte';
  import { menuInfo } from '../lib/menus';
  import { remote } from './store.svelte';
  import { quick, type Target } from './quick.svelte';
  import { change, markParam } from './params';
  import Control from './Control.svelte';
  import Sheet from './Sheet.svelte';

  const NUMBERS = [1, 2, 3] as const;
  const preset = $derived(remote.state!.preset!.index);
  const blocks = $derived(remote.state!.blocks ?? []);
  let choosing = $state<1 | 2 | 3 | null>(null);

  // a parameter's place holds only while the same block is in that slot
  function found(target: Target | null) {
    if (target?.kind !== 'param') return undefined;
    const block = blocks.find((b) => b.slot === target.slot && b.name === target.block);
    const p = block && remote.params[target.slot]?.find((x) => x.k === target.k);
    return p ? { block, p } : undefined;
  }

  function pick(target: Target | null) {
    quick.set(preset, choosing!, target);
    choosing = null;
  }

  const volume = (v: number) => remote.set('volume', (b) => b.edit(EDIT.VOLUME, v));
  const tempo = (v: number) => remote.set('bpm', (b) => b.edit(EDIT.BPM, v));
</script>

<div class="quick">
  {#each NUMBERS as n (n)}
    {const target = $derived(quick.get(preset, n))}
    {const param = $derived(found(target))}
    <div class="place" style:--knob={param?.block.menu === undefined ? null : menuInfo(param.block.menu).color}>
      {#if target?.kind === 'volume'}
        <Control label={t('phone.volume')} value={remote.state!.volume!} min={0} max={100}
                 text={String(remote.state!.volume)} change={volume}
                 {...remote.mark('volume', remote.state!.volume!, remote.keptField('volume'), undefined, volume)} />
      {:else if target?.kind === 'bpm'}
        <Control label={t('phone.tempo')} value={remote.state!.bpm!} min={40} max={300} text={String(remote.state!.bpm)}
                 change={tempo}
                 {...remote.mark('bpm', remote.state!.bpm!, remote.keptField('bpm'), undefined, tempo)} />
      {:else if target?.kind === 'pedal'}
        <Control label={t('phone.quick', { n })} value={remote.quick[n - 1] ?? 50} min={0} max={100}
                 text={remote.quick[n - 1]?.toString() ?? '–'} change={(v) => remote.turnQuick(n, v)}
                 {...remote.markQuick(n)} />
      {:else if param}
        <Control label={param.p.name} value={param.p.value} min={param.p.options.length ? 0 : param.p.min}
                 max={param.p.options.length ? param.p.options.length - 1 : param.p.max}
                 step={param.p.options.length ? 1 : param.p.step} text={param.p.text}
                 change={(v) => change(param.block.slot, param.p, v)}
                 {...markParam(param.block.slot, param.block.name, param.p)} />
      {/if}
      <button class={{ empty: !param && (!target || target.kind === 'param') }} onclick={() => (choosing = n)}>
        {param ? param.block.name : t('phone.quick', { n })} ▾
      </button>
    </div>
  {/each}
</div>

{#if choosing}
  <Sheet title={t('phone.quick_title', { n: choosing })} close={() => (choosing = null)}>
    <div class="choices">
      <button onclick={() => pick({ kind: 'volume' })}>{t('phone.volume')}</button>
      <button onclick={() => pick({ kind: 'bpm' })}>{t('phone.tempo')}</button>
      <button onclick={() => pick({ kind: 'pedal' })}>{t('phone.quick_pedal', { n: choosing })}</button>
      <button onclick={() => pick(null)}>{t('phone.quick_none')}</button>
    </div>
    {#each blocks as b (b.slot)}
      <h3 style:color={b.menu === undefined ? null : menuInfo(b.menu).color}>{b.name}</h3>
      <div class="choices">
        {#each remote.params[b.slot] ?? [] as p (p.k)}
          <button onclick={() => pick({ kind: 'param', slot: b.slot, block: b.name, k: p.k })}>{p.name}</button>
        {/each}
      </div>
    {/each}
  </Sheet>
{/if}

<style>
  .quick { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 6px; align-items: end; }
  .place { display: flex; flex-direction: column; align-items: center; gap: 4px; min-width: 0; }
  button {
    font: inherit; font-size: 15px; color: var(--primary); background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-sm); min-height: 40px; padding: 0 10px; max-width: 100%; overflow: hidden;
    white-space: nowrap; text-overflow: ellipsis; touch-action: manipulation; cursor: pointer;
  }
  button.empty { width: 100%; min-height: 72px; border: 2px dashed var(--edge); color: var(--second); }
  .choices { display: flex; flex-wrap: wrap; gap: 6px; }
  h3 { margin: 12px 0 6px; font-size: 16px; }
</style>
