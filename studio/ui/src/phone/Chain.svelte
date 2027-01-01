<script lang="ts">
  // The chain as the pedal lays it out: rows of six cells. A block is picked to switch, move, replace, remove or
  // adjust it; an empty cell takes a new one.
  import { EDIT, type Block, type CatalogItem, type Route } from '../lib/types';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import { MENUS, menuInfo } from '../lib/menus';
  import { remote } from './store.svelte';
  import Params from './Params.svelte';
  import Sheet from './Sheet.svelte';

  interface Chain { blocks: Block[]; route: Route; lanes?: { rows: number } }

  // the loop's FX Loop / Send / Return are the chain's own links, not models to swap (lib/store.svelte.ts)
  const LINK_MENUS = new Set([12, 13, 14]);
  const MODES: MsgKey[] = ['preset.route_series', 'preset.route_parallel', 'preset.route_dual'];

  let rig = $state<Chain | null>(null);
  let cell = $state<number | null>(null);             // the picked place
  let moving = $state(false);
  let picking = $state(false);
  let menu = $state<number | null>(null);
  let models = $state<CatalogItem[]>([]);

  const block = $derived(rig?.blocks.find((b) => b.cell === cell));
  const cells = $derived(Array.from({ length: (rig?.lanes?.rows ?? 2) * 6 }, (_, i) => i));

  // read again when the preset, the scene or anything changed here does
  $effect(() => {
    void [remote.version, remote.state?.gen, remote.state?.loads, remote.state?.preset?.index, remote.state?.scene?.active,
          remote.state?.blocks?.map((b) => b.on).join()];
    remote.backend?.call<Chain>('rig').then((r) => (rig = r), () => {});
  });

  function tap(c: number) {
    if (moving && block) {
      const slot = block.slot;
      moving = false;
      if (c !== cell) remote.change((b) => b.edit(EDIT.MOVE, slot, c)).then((ok) => ok && (cell = c));
      return;
    }
    cell = c;
    if (!rig?.blocks.some((b) => b.cell === c)) open();
  }

  function open() {
    menu = null;
    picking = true;
  }

  async function browse(m: number) {
    menu = m;
    models = [];
    models = await remote.backend!.call<CatalogItem[]>('catalog', m);
  }

  async function take(item: CatalogItem) {
    const m = menu!, at = cell!, slot = block?.slot;
    picking = false;
    await remote.change((b) => slot === undefined ? b.edit(EDIT.PLACE, at, m, item.index) : b.edit(EDIT.REPLACE, slot, m, item.index));
  }

  function mode(m: number) {
    const r = rig!.route;
    remote.change((b) => rig!.lanes ? b.edit(EDIT.MODE, m) : b.edit(EDIT.ROUTE, m, r.split, r.merge));
  }
</script>

{#if rig}
  <div class="line">
    {#each MODES as key, m (key)}
      <button class={{ on: rig.route.mode === m }} onclick={() => mode(m)}>{t(key)}</button>
    {/each}
  </div>

  <div class="grid">
    {#each cells as c (c)}
      {const b = $derived(rig!.blocks.find((x) => x.cell === c))}
      <button class={['cell', { filled: !!b, off: b && !b.on, picked: c === cell, target: moving }]}
              style:--tile={b ? menuInfo(b.menu).color : null} aria-label={b?.name ?? t('phone.add_block')} onclick={() => tap(c)}>
        {#if b}<small>{menuInfo(b.menu).tag}</small><span>{b.name}</span>{:else}＋{/if}
      </button>
    {/each}
  </div>

  {#if moving}
    <p class="note">{t('phone.move_hint')}</p>
  {:else if block}
    <h3>{block.name}</h3>
    <div class="line">
      <button class={{ on: block.on }} aria-pressed={block.on}
              onclick={() => { const { slot, on } = block; remote.change((b) => b.edit(EDIT.ON, slot, on ? 0 : 1)); }}>
        {block.on ? t('global.on') : t('global.off')}
      </button>
      <button onclick={() => (moving = true)}>{t('phone.move')}</button>
      <button disabled={LINK_MENUS.has(block.menu)} onclick={open}>{t('phone.replace')}</button>
      <button onclick={() => { const { slot } = block; remote.change((b) => b.edit(EDIT.REMOVE, slot)); }}>{t('phone.remove')}</button>
    </div>
    <div class="params" style:--knob={menuInfo(block.menu).color}>
      {#key `${block.slot}:${block.name}`}<Params slot={block.slot} />{/key}
    </div>
  {:else}
    <p class="note">{t('phone.chain_hint')}</p>
  {/if}
{/if}

{#if picking}
  <Sheet title={menu === null ? t('phone.add_block') : menuInfo(menu).name} close={() => (picking = false)}>
    <div class="choices">
      {#if menu === null}
        {#each MENUS as m (m.menu)}
          <button style:border-left="6px solid {m.color}" onclick={() => browse(m.menu)}>{m.name}</button>
        {/each}
      {:else}
        <button class="back" onclick={() => (menu = null)}>‹ {t('phone.back')}</button>
        {#each models as item (item.index)}
          <button onclick={() => take(item)}>{item.name}</button>
        {/each}
      {/if}
    </div>
  </Sheet>
{/if}

<style>
  .grid { display: grid; grid-template-columns: repeat(6, minmax(0, 1fr)); gap: 4px; margin-top: 8px; }
  .cell { display: flex; flex-direction: column; align-items: center; justify-content: center; min-height: 64px; }
  .grid .cell { padding: 2px; }
  .grid .cell.filled {
    background: color-mix(in srgb, var(--tile) 28%, var(--surface)); border: 2px solid var(--tile);
  }
  .grid .cell.off { background: var(--sunk); opacity: .6; }
  .grid .cell.picked { outline: 3px solid var(--primary); }
  .grid .cell.target { border-style: dashed; }
  small { font-size: 11px; color: var(--second); }
  span { font-size: 12px; max-width: 100%; overflow: hidden; display: -webkit-box; -webkit-line-clamp: 2; line-clamp: 2; -webkit-box-orient: vertical; }
  .params { margin-top: 8px; }
  .choices { display: grid; grid-template-columns: repeat(auto-fill, minmax(130px, 1fr)); gap: 6px; }
  .choices button {
    font: inherit; font-size: 15px; color: var(--primary); background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-sm); min-height: 44px; padding: 4px 8px;
  }
</style>
