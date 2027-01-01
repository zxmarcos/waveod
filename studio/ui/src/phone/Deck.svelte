<script lang="ts">
  // The adjustments under or beside the surface: volume and tempo, then the blocks' settings. A tablet shows every
  // block; a phone one at a time.
  import { EDIT } from '../lib/types';
  import { t } from '../lib/i18n.svelte';
  import { menuInfo } from '../lib/menus';
  import { remote } from './store.svelte';
  import Control from './Control.svelte';
  import Params from './Params.svelte';
  import QuickKnobs from './QuickKnobs.svelte';

  const live = $derived(remote.state!);
  const blocks = $derived(live.blocks ?? []);
  const chosen = $derived(blocks.find((b) => b.slot === remote.selected) ?? blocks[0]);
  const colour = (menu?: number) => (menu === undefined ? 'var(--accent)' : menuInfo(menu).color);

  const volume = (v: number) => remote.set('volume', (b) => b.edit(EDIT.VOLUME, v));
  const tempo = (v: number) => remote.set('bpm', (b) => b.edit(EDIT.BPM, v));

  // on a tablet, the block a held Stomp tile names is brought into view
  const cards: Record<number, HTMLElement> = $state({});
  $effect(() => {
    if (remote.selected !== null) cards[remote.selected]?.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  });
</script>

<aside>
  <div class="master">
    <Control label={t('phone.volume')} value={live.volume!} min={0} max={100} text={String(live.volume)} change={volume}
             {...remote.mark('volume', live.volume!, remote.keptField('volume'), undefined, volume)} />
    <Control label={t('phone.tempo')} value={live.bpm!} min={40} max={300} text={String(live.bpm)} change={tempo}
             {...remote.mark('bpm', live.bpm!, remote.keptField('bpm'), undefined, tempo)} />
    <button onclick={() => remote.run({ type: 'tap' })}>{t('phone.tap')}</button>
  </div>
  <QuickKnobs />

  {#if remote.wide}
    <div class="cards">
      {#each blocks as b (b.slot)}
        <section class={{ off: !b.on, changed: remote.blockChanged(b.slot, b.name) }} style:--tile={colour(b.menu)} bind:this={cards[b.slot]}>
          <h3>{b.name}</h3>
          <Params slot={b.slot} />
        </section>
      {/each}
    </div>
  {:else if chosen}
    <div class="chips">
      {#each blocks as b (b.slot)}
        <button class={{ on: b.slot === chosen.slot, changed: remote.blockChanged(b.slot, b.name) }} style:--tile={colour(b.menu)}
                onclick={() => (remote.selected = b.slot)}>{b.name}</button>
      {/each}
    </div>
    <div class="one" style:--knob={colour(chosen.menu)} style:--tile={colour(chosen.menu)}><Params slot={chosen.slot} /></div>
  {/if}
</aside>

<style>
  aside { flex: none; max-height: 52%; min-height: 0; display: flex; flex-direction: column; gap: 8px; overflow-y: auto; }
  .master { display: flex; flex-wrap: wrap; align-items: center; justify-content: space-around; gap: 8px 12px; }
  button {
    font: inherit; color: inherit; background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-md); min-height: 44px; min-width: 76px; touch-action: manipulation; cursor: pointer;
  }
  button:active { background: var(--picked); }
  .chips { display: flex; gap: 6px; overflow-x: auto; flex: none; }
  .chips button { flex: none; white-space: nowrap; padding: 0 12px; border-bottom: 3px solid var(--tile); }
  .chips button.on { background: color-mix(in srgb, var(--tile) 30%, var(--surface)); }
  .one { overflow: auto; min-height: 0; }
  .cards { overflow: auto; min-height: 0; display: flex; flex-direction: column; gap: 10px; }
  section { --knob: var(--tile); background: color-mix(in srgb, var(--tile) 9%, var(--sunk)); border-radius: var(--r-md); border-left: 4px solid var(--tile); padding: 8px 12px; }
  section.off h3 { color: var(--quiet); }
  .changed h3::after, .chips button.changed::after { content: ' ●'; color: var(--accent); }
  h3 { margin: 0 0 6px; font-size: 17px; }

  /* a tablet, or anything wide on its side: the adjustments beside the surface */
  @media (orientation: landscape) and (min-width: 640px) {
    aside { max-height: none; width: 52%; }
  }
</style>
