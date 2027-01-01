<script lang="ts">
  import { t } from '../lib/i18n.svelte';
  import { menuInfo } from '../lib/menus';
  import { look } from '../lib/theme.svelte';
  import { remote } from './store.svelte';
  import type { LiveBlock } from './types';

  const state = $derived(remote.state!);
  const banks = $derived(Math.max(1, Math.ceil(remote.presets.length / 4)));
  const shown = $derived(remote.presets.slice(remote.bank * 4, remote.bank * 4 + 4));
  // the four places of a bank and the four scenes: one colour each in the colourful themes, else the theme's own
  const PLACES = [8, 6, 11, 10];                      // the menus whose colours they borrow
  const place = (n: number) => (look.theme.endsWith('rainbow') ? menuInfo(PLACES[n]).color : 'var(--accent)');
  const step = (by: number) => (remote.bank = (remote.bank + by + banks) % banks);
  const colour = (b: LiveBlock) => (b.menu === undefined ? 'var(--accent)' : menuInfo(b.menu).color);

  // a held Stomp tile opens the block's settings; a tap turns it on or off
  let held = false;
  let timer: ReturnType<typeof setTimeout> | undefined;
  function down(b: LiveBlock) {
    held = false;
    timer = setTimeout(() => { held = true; remote.selected = b.slot; }, 500);
  }
  const up = () => clearTimeout(timer);
  function tap(b: LiveBlock) {
    if (!held) remote.run({ type: 'block', position: b.position, set: 'toggle' });
    held = false;
  }
</script>

<section>
  {#if remote.view === 'presets'}
    <div class="bank">
      <button onclick={() => step(-1)}>{t('phone.bank_down')}</button>
      <span>{t('phone.bank', { n: remote.bank + 1 })}</span>
      <button onclick={() => step(1)}>{t('phone.bank_up')}</button>
    </div>
    <div class="tiles">
      {#each shown as p (p.index)}
        <button class={["tile", { lit: p.index === state.preset?.index }]} style:--tile={place(p.index % 4)}
                onclick={() => remote.run({ type: 'preset', index: p.index })}>
          <small>{'ABCD'[p.index % 4]}</small>
          <strong>{p.name || t('phone.empty')}</strong>
        </button>
      {/each}
    </div>
  {:else if remote.view === 'scenes'}
    <div class="tiles">
      {#each state.scene?.names ?? [] as name, n (n)}
        <button class={["tile", { lit: n === state.scene?.active }]} style:--tile={place(n)} onclick={() => remote.run({ type: 'scene', n })}>
          <small>{n + 1}</small>
          <strong>{name}</strong>
        </button>
      {/each}
    </div>
  {:else}
    <div class="tiles many">
      {#each state.blocks ?? [] as b (b.slot)}
        <button class={["tile", { lit: b.on, changed: remote.blockChanged(b.slot, b.name) }]} style:--tile={colour(b)}
                onpointerdown={() => down(b)} onpointerup={up} onpointerleave={up} onpointercancel={up}
                oncontextmenu={(e) => e.preventDefault()} onclick={() => tap(b)}>
          <small>{b.type}</small>
          <strong>{b.name}</strong>
        </button>
      {/each}
    </div>
    <p class="help">{t('phone.hold_block')}</p>
  {/if}
</section>

<style>
  section { flex: 1; min-height: 0; min-width: 0; display: flex; flex-direction: column; gap: 8px; }
  button {
    font: inherit; color: inherit; background: var(--surface); border: 2px solid var(--deep);
    border-radius: var(--r-lg); min-height: 44px; touch-action: manipulation; cursor: pointer;
  }
  .bank { display: grid; grid-template-columns: 1fr auto 1fr; align-items: center; gap: 10px; }
  .tiles {
    flex: 1; min-height: 0; overflow: auto; display: grid; grid-template-columns: repeat(2, minmax(0, 1fr));
    grid-auto-rows: minmax(64px, 1fr); gap: 10px;
  }
  .tiles.many { grid-auto-rows: minmax(58px, 1fr); }
  .tile {
    --tile: var(--accent); display: flex; flex-direction: column; align-items: flex-start; justify-content: space-between;
    padding: 6px 12px; text-align: left; overflow: hidden;
  }
  .tile {
    background: linear-gradient(160deg, color-mix(in srgb, var(--tile) 16%, var(--surface)), var(--surface) 70%);
    border-color: color-mix(in srgb, var(--tile) 30%, var(--deep));
  }
  .tile small { color: var(--tile); font-size: 17px; font-weight: 700; }
  .tile strong { font-size: 22px; line-height: 1.1; overflow-wrap: anywhere; }
  .tile.lit {
    border-color: var(--tile); background: color-mix(in srgb, var(--tile) 34%, var(--bg));
    box-shadow: 0 0 18px color-mix(in srgb, var(--tile) 45%, transparent);
  }
  .tile.changed small::after { content: ' ●'; color: var(--accent); }
  .help { margin: 0; color: var(--quiet); font-size: 14px; text-align: center; }
</style>
