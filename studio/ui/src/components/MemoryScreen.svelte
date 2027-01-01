<!-- Author: Matt Lalumiere -->
<!--
  THESIS: one place to see what the pedal holds and to free it without fear.
  FORM: a card per kind, its room as a count (or a bar in KB) and a row per item; what was deleted at the end,
  each with "put back".
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import { memory, usedBy, KIND_NAMES } from '../lib/memory.svelte';
  import { i18n, num, t } from '../lib/i18n.svelte';
  import { studio, type Screen } from '../lib/store.svelte';
  import type { MemoryUser } from '../lib/types';

  $effect(() => { untrack(() => void memory.enter()); });

  const info = $derived(memory.info);
  const kb = (bytes: number) => num(bytes / 1024, 0);
  const count = (used: number, total: number) => t('mem.of', { used, total });
</script>

{#snippet uses(u: MemoryUser | undefined)}
  {#if memory.usage}
    {#each usedBy(u) as line (line)}<span class="uses">{line}</span>{:else}<span class="uses none">{t('mem.unused')}</span>{/each}
  {/if}
{/snippet}

{#snippet go(screen: Screen)}
  <button class="quiet" onclick={() => studio.show(screen)}>{t('mem.manage')}</button>
{/snippet}

{#snippet del(run: () => void)}
  <button class="del" onclick={run} aria-label={t('mem.delete')} title={t('mem.delete')}><Icon name="trash" size={16} /></button>
{/snippet}

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>{t('tab.memory')}</h1>
      <span class="sub">{t('mem.sub')}</span>
    </div>
    <button class="quiet" disabled={memory.busy} onclick={() => memory.enter()}>{t('mem.refresh')}</button>
    <button class="quiet" disabled={!info} onclick={() => memory.readUsage()}>{t('mem.usage')}</button>
  </header>

  <div class="cards">
    {#if info}
      <section>
        <h2>{t('mem.presets')} <span>{count(info.presets.used, info.presets.total)}</span></h2>
        {@render go('presets')}
      </section>

      <section>
        <h2>{t('mem.modules')}
          {#if info.modules}<span>{t('mem.kb', { used: kb(info.modules.used), total: kb(info.modules.capacity) })}</span>{/if}</h2>
        {#if !info.modules}
          <p>{t('mem.unsupported')}</p>
        {:else}
          <div class="bar"><i style:width="{Math.min(100, (100 * info.modules.used) / (info.modules.capacity || 1))}%"></i></div>
          <ul>
            {#each info.modules.items as m (m.id)}
              <li>
                <div class="what"><b>{m.name}</b>{@render uses(memory.usage?.modules[m.id])}</div>
                <span class="size">{t('mem.size', { n: num(m.size / 1024, 1) })}</span>
                {@render del(() => memory.deleteModule(m.id, m.name))}
              </li>
            {:else}<li class="empty">{t('mem.empty')}</li>{/each}
          </ul>
          <p>{t('mem.modules_note')}</p>
          {@render go('effects')}
        {/if}
      </section>

      <section>
        <h2>{t('mem.drums')} {#if info.drums}<span>{count(info.drums.items.length, info.drums.total)}</span>{/if}</h2>
        {#if !info.drums}
          <p>{t('mem.unsupported')}</p>
        {:else}
          <ul>
            {#each info.drums.items as d (d.place)}
              <li>
                <div class="what"><b>M{d.place + 1} {d.name}</b></div>
                <span class="size">{d.bpm} BPM</span>
                {@render del(() => memory.deleteDrum(d.place, d.name))}
              </li>
            {:else}<li class="empty">{t('mem.empty')}</li>{/each}
          </ul>
          {@render go('drums')}
        {/if}
      </section>

      <section>
        <h2>{t('mem.favorites')} {#if info.favorites}<span>{count(info.favorites.items.length, info.favorites.total)}</span>{/if}</h2>
        {#if !info.favorites}
          <p>{t('mem.unsupported')}</p>
        {:else}
          <ul>
            {#each info.favorites.items as f (f.key)}
              <li>
                <div class="what"><b>{f.name}</b></div>
                {@render del(() => memory.deleteFavorite(f.key, f.name))}
              </li>
            {:else}<li class="empty">{t('mem.empty')}</li>{/each}
          </ul>
        {/if}
      </section>

      <section>
        <h2>{t('mem.irs')} {#if info.irs}<span>{count(info.irs.items.length, info.irs.total)}</span>{/if}</h2>
        {#if info.irs}
          <ul>
            {#each info.irs.items as r (r.slot)}
              <li>
                <div class="what"><b>{r.slot + 1}. {r.name}</b>{@render uses(memory.usage?.irs[r.slot])}</div>
                {#if info.can_free}{@render del(() => memory.deleteIr(r.slot, r.name))}{/if}
              </li>
            {:else}<li class="empty">{t('mem.empty')}</li>{/each}
          </ul>
          {#if !info.can_free}<p>{t('mem.no_delete')}</p>{/if}
          {@render go('irs')}
        {/if}
      </section>

      <section>
        <h2>{t('mem.captures')} {#if info.captures}<span>{count(info.captures.items.length, info.captures.total)}</span>{/if}</h2>
        {#if !info.captures}
          <p>{t('mem.unsupported')}</p>
        {:else}
          <ul>
            {#each info.captures.items as c (c.slot)}
              <li>
                <div class="what"><b>{c.slot + 1}. {c.name}</b>{@render uses(memory.usage?.captures[c.slot])}</div>
                {#if info.can_free}{@render del(() => memory.deleteCapture(c.slot, c.name))}{/if}
              </li>
            {:else}<li class="empty">{t('mem.empty')}</li>{/each}
          </ul>
          {#if !info.can_free}<p>{t('mem.no_delete')}</p>{/if}
          {@render go('nam')}
        {/if}
      </section>
    {/if}

    {#if info?.themes}
      <section>
        <h2>{t('mem.themes')} <span>{count(info.themes.items.length, info.themes.total)}</span></h2>
        <ul>
          {#each info.themes.items as th (th.place)}
            <li>
              <div class="what"><b>{th.name}</b></div>
              {@render del(() => memory.deleteTheme(th.place, th.name))}
            </li>
          {:else}<li class="empty">{t('mem.empty')}</li>{/each}
        </ul>
        {@render go('themes')}
      </section>
    {/if}

    <section class="vault">
      <h2>{t('mem.vault')} <span>{t('mem.vault_note')}</span></h2>
      <ul>
        {#each memory.vault as v (v.id)}
          <li>
            <div class="what"><b>{v.name || t(KIND_NAMES[v.kind])}</b>
              <span class="uses">{t(KIND_NAMES[v.kind])} · {new Date(v.created * 1000).toLocaleString(i18n.lang)}</span></div>
            <button class="quiet" onclick={() => memory.restore(v)}>{t('mem.restore')}</button>
          </li>
        {:else}<li class="empty">{t('mem.empty')}</li>{/each}
      </ul>
    </section>
  </div>
</div>

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 12px; padding: 8px 20px 14px; }
  .title { display: flex; align-items: baseline; gap: 14px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .cards {
    flex: 1; min-height: 0; overflow-y: auto; padding: 0 20px 20px; display: grid; gap: 16px;
    grid-template-columns: repeat(auto-fill, minmax(340px, 1fr)); align-content: start;
  }
  section { display: flex; flex-direction: column; gap: 10px; padding: 14px 16px; border-radius: 14px; background: var(--sunk); }
  h2 { display: flex; justify-content: space-between; gap: 10px; margin: 0; font: 600 18px/22px var(--f-display); }
  h2 span { font: 500 14px/22px var(--f-display); color: var(--quiet); font-variant-numeric: tabular-nums; }
  p { margin: 0; font-size: 13px; color: var(--quiet); }
  .bar { height: 6px; border-radius: 3px; background: var(--surface); overflow: hidden; }
  .bar i { display: block; height: 100%; background: var(--accent); }
  ul { list-style: none; margin: 0; padding: 0; max-height: 260px; overflow-y: auto; }
  li { display: flex; align-items: center; gap: 10px; min-height: 36px; padding: 2px 0; }
  .what { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .what b { font: 600 15px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .uses { font-size: 12px; color: var(--second); }
  .uses.none, .empty { color: var(--faint); }
  .size { font-size: 13px; color: var(--quiet); font-variant-numeric: tabular-nums; white-space: nowrap; }
  .quiet {
    align-self: center; height: 30px; padding: 0 14px; border-radius: 15px; background: var(--surface);
    font: 600 14px/1 var(--f-display); white-space: nowrap;
  }
  section > .quiet { align-self: flex-start; }
  .quiet:disabled { color: var(--faint); cursor: default; }
  .del { display: grid; place-items: center; width: 30px; height: 30px; border-radius: 15px; color: var(--quiet); }
  .del:hover { background: var(--surface); color: var(--primary); }
</style>
