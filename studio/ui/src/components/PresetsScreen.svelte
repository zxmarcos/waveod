<!--
  THESIS: the pedal's memory as the pedal has it: 60 banks of four footswitches, every preset's chain at a glance.
  FORM: bank rows (01 … 60) of four cards A-D; the chain under each name as a strip of its blocks' colours;
  the picked preset's details on the right. Drag a card to move it (Ctrl copies); arrows walk, Enter activates,
  Delete deletes (asked first). Away to another screen and back: the list where it was, the search kept.
-->
<script lang="ts" module>
  /** where the list was left (the screen is built again each time it is shown): -1 = never shown yet */
  const kept = { scroll: -1, query: '' };
</script>

<script lang="ts">
  import Icon from './Icon.svelte';
  import PresetDetailPanel from './PresetDetail.svelte';
  import { menuInfo } from '../lib/menus';
  import { ctl } from '../lib/ctl.svelte';
  import { level } from '../lib/level.svelte';
  import { scrollTo } from '../lib/floating';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { PresetEntry } from '../lib/types';

  let query = $state(kept.query);
  $effect(() => { kept.query = query; });
  // back where it was, once the cards are there (the list may come after the screen); the first time, on the picked
  // preset (the active one) instead of bank 01
  let placed = false;
  $effect(() => {
    if (placed || !list || !studio.presets.length) return;
    placed = true;
    if (kept.scroll >= 0) list.scrollTop = kept.scroll;
    else scrollTo(list, list.querySelector<HTMLElement>(`[data-i="${studio.picked ?? studio.rig?.index ?? 0}"]`));
  });
  function scrolled() {
    if (placed && list) kept.scroll = list.scrollTop;
  }
  let over = $state(-1);
  let dragFrom = $state(-1);
  let copying = $state(false);
  let list = $state<HTMLDivElement>();

  const banks = $derived.by(() => {
    const out: PresetEntry[][] = [];
    for (let b = 0; b < 60; b++) out.push(studio.presets.slice(b * 4, b * 4 + 4));
    return out;
  });
  const q = $derived(query.trim().toLowerCase());
  const matches = (p: PresetEntry) =>
    !q || (!isVacant(p) && p.name.toLowerCase().includes(q)) || presetLabel(p.index).toLowerCase() === q;
  const shownBanks = $derived(banks.map((row, b) => ({ b, row })).filter(({ row }) => !q || row.some(matches)));
  const counts = $derived({
    stored: studio.presets.filter((p) => !isVacant(p)).length,
    vacant: studio.presets.filter((p) => isVacant(p)).length,
  });

  // ---------------------------------------------------------------- clicks, keys
  function choose(i: number) {
    const pl = studio.placing;
    if (pl) {
      studio.placing = null;
      if (pl.op === 'move') void studio.movePreset(pl.src, i);
      else void studio.copyPreset(pl.src, i);
      return;
    }
    studio.renaming = false;
    studio.pick(i);
  }
  let clip = -1;                                          // Ctrl+C: the preset Ctrl+V copies
  function key(e: KeyboardEvent) {
    if ((e.target as HTMLElement).tagName === 'INPUT') return;
    const i = studio.picked ?? 0;
    const step = { ArrowRight: 1, ArrowLeft: -1, ArrowDown: 4, ArrowUp: -4 }[e.key];
    if (step) {
      e.preventDefault();
      const to = Math.max(0, Math.min(239, i + step));
      studio.pick(to);
      list?.querySelector<HTMLElement>(`[data-i="${to}"]`)?.focus();
    } else if (e.key === 'Enter' && studio.picked !== null && !studio.placing) {
      e.preventDefault();
      void studio.activate(i);
    } else if (e.key === 'F2' && studio.picked !== null) {
      e.preventDefault();
      studio.renaming = true;
    } else if (e.key === 'Delete' && studio.picked !== null && !studio.placing && !isVacant(studio.presets[i])) {
      e.preventDefault();
      void studio.erasePreset(i);
    } else if (e.key === 'Escape' && studio.placing) {
      e.stopPropagation();
      studio.placing = null;
    } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'c' && !isVacant(studio.presets[i])) {
      clip = i;
      studio.say(t('presets.clip', { label: presetLabel(i) }));
    } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'v' && clip >= 0 && studio.picked !== null) {
      void studio.copyPreset(clip, studio.picked);
    }
  }

  // ---------------------------------------------------------------- drag and drop
  const TYPE = 'application/x-waveod-preset';
  function dragStart(e: DragEvent, i: number) {
    e.dataTransfer?.setData(TYPE, String(i));
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'copyMove';
    dragFrom = i;
  }
  function dragOver(e: DragEvent, i: number) {
    if (!e.dataTransfer?.types.includes(TYPE)) return;
    e.preventDefault();
    copying = e.ctrlKey || e.altKey;
    e.dataTransfer.dropEffect = copying ? 'copy' : 'move';
    over = i;
  }
  function drop(e: DragEvent, i: number) {
    e.preventDefault();
    const src = Number(e.dataTransfer?.getData(TYPE));
    over = dragFrom = -1;
    if (Number.isNaN(src) || src === i) return;
    if (e.ctrlKey || e.altKey) void studio.copyPreset(src, i);
    else void studio.movePreset(src, i);
  }
  function dragEnd() {
    over = dragFrom = -1;
  }
</script>

<div class="screen">
  <section class="browse" aria-label={t('presets.aria')}>
    <header class="tools">
      <div class="title">
        <h1>{t('tab.presets')}</h1>
        <span class="count">{t('presets.count', { stored: counts.stored, vacant: counts.vacant })}</span>
      </div>
      <label class="search">
        <Icon name="search" size={16} stroke={2} />
        <input type="search" placeholder={t('presets.search')} aria-label={t('presets.search')} bind:value={query} />
      </label>
      <button class="pill" onclick={() => level.show()} title={t('level.button_title')}>
        <Icon name="sliders" size={16} stroke={2} /> <span class="ptext">{t('level.button')}</span>
      </button>
      <button class="pill" onclick={() => ctl.openGlobal()} title={t('presets.global_title')}>
        <Icon name="fs" size={16} stroke={2} /> <span class="ptext">{t('presets.global')}</span>
      </button>
      <button class="pill" onclick={() => studio.restore()} title={t('presets.restore_title')}>
        <Icon name="upload" size={16} stroke={2} /> <span class="ptext">{t('presets.restore')}</span>
      </button>
      <button class="pill fill" onclick={() => studio.backup()} title={t('presets.backup_title')}>
        <Icon name="download" size={16} stroke={2.1} /> {t('store.backup')}
      </button>
    </header>

    {#if studio.placing}
      {const pl = $derived(studio.placing)}
      <div class="placing" role="status">
        <span><b>{t(pl.op === 'move' ? 'presets.place_move' : 'presets.place_copy', { label: presetLabel(pl.src) })}</b>
          “{studio.presets[pl.src]?.name || t('ctl.unnamed')}”:
          {t(pl.op === 'move' ? 'presets.place_hint_move' : 'presets.place_hint')}</span>
        <button onclick={() => (studio.placing = null)}>{t('common.cancel')} <kbd>Esc</kbd></button>
      </div>
    {:else if dragFrom >= 0}
      <div class="placing hint" role="status">
        <span>{t('presets.drop')} <b>{t(copying ? 'presets.drop_copy' : 'presets.drop_move')}</b> {presetLabel(dragFrom)}{copying ? '' : t('presets.drop_slide')}
          · {t('presets.hold')} <kbd>Ctrl</kbd> {t('presets.hold_copy')}</span>
      </div>
    {/if}

    <!-- svelte-ignore a11y_no_static_element_interactions -->
    <div class={['banks', { picking: !!studio.placing }]} bind:this={list} onkeydown={key} onscroll={scrolled}>
      {#each shownBanks as { b, row } (b)}
        <div class="bank">
          <span class="num" aria-hidden="true">{String(b + 1).padStart(2, '0')}</span>
          {#each row as p (p.index)}
            {const d = $derived(studio.details[p.index])}
            {const vacant = $derived(isVacant(p))}
            <button class={['card', { vacant, active: p.active, picked: studio.picked === p.index, dim: !matches(p), over: over === p.index, from: dragFrom === p.index }]} data-i={p.index}
                    aria-label="{presetLabel(p.index)} {vacant ? t('presets.vacant') : p.name || t('ctl.unnamed')}{p.active ? t('presets.active_suffix') : ''}"
                    aria-current={studio.picked === p.index ? 'true' : undefined}
                    tabindex={studio.picked === p.index || (studio.picked === null && p.index === 0) ? 0 : -1}
                    draggable={!vacant} ondragstart={(e) => dragStart(e, p.index)} ondragend={dragEnd}
                    ondragover={(e) => dragOver(e, p.index)} ondragleave={() => (over = -1)} ondrop={(e) => drop(e, p.index)}
                    onclick={() => choose(p.index)} ondblclick={() => !studio.placing && studio.activate(p.index)}>
              <span class="top">
                <span class="fs">{'ABCD'[p.index % 4]}</span>
                <span class="name">{vacant ? t('presets.vacant') : p.name || t('ctl.unnamed')}</span>
                {#if p.active}
                  <span class={['live', { dirty: studio.rig?.dirty }]} title={studio.rig?.dirty ? t('presets.live_dirty') : t('presets.live')}><i></i><span>{t(studio.rig?.dirty ? 'bar.edited' : 'presets.playing')}</span></span>
                {/if}
              </span>
              <span class="strip" aria-hidden="true">
                {#if d}
                  {#each d.blocks as blk (blk.slot)}
                    <i class={{ off: !blk.on }} style:--c={menuInfo(blk.menu).color}></i>
                  {/each}
                {:else if !vacant}
                  <i class="wait"></i><i class="wait"></i><i class="wait"></i>
                {/if}
              </span>
            </button>
          {/each}
        </div>
      {:else}
        <p class="none">{t('presets.none', { query })}</p>
      {/each}
    </div>
  </section>

  <PresetDetailPanel />
</div>

<style>
  .screen { flex: 1; display: flex; gap: 8px; min-height: 0; min-width: 0; padding-bottom: 16px; }
  .browse { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 8px 12px 14px 20px;
  }
  .title { display: flex; align-items: baseline; gap: 14px; flex: none; margin-right: auto; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .count { flex: none; font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  @media (max-width: 1260px) { .count { display: none; } }
  .search {
    display: flex;
    align-items: center;
    gap: 8px;
    flex: 0 1 240px;
    min-width: 140px;
    height: 32px;
    padding: 0 12px;
    border-radius: 16px;
    background: var(--surface);
    color: var(--second);
  }
  .search:focus-within { box-shadow: inset 0 0 0 1.5px var(--edge); }
  .search input { flex: 1; min-width: 0; background: none; border: 0; outline: none; height: 100%; font-size: 14px; }
  .search input::placeholder { color: var(--quiet); }
  .pill {
    flex: none;
    display: flex;
    align-items: center;
    gap: 7px;
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--surface);
    color: var(--primary);
    font: 600 15px/1 var(--f-display);
    white-space: nowrap;
    transition: background 0.15s;
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover { background: var(--raised); }
  .pill.fill { background: var(--accent); color: var(--on-fill); }
  .pill.fill :global(svg) { color: var(--on-fill); }
  .pill.fill:hover { background: var(--accent-hover); }
  @media (max-width: 1360px) { .ptext { display: none; } .pill:not(.fill) { padding: 0 9px; } }

  .placing {
    display: flex;
    align-items: center;
    gap: 14px;
    margin: 0 12px 10px 56px;
    padding: 6px 6px 6px 14px;
    border-radius: 12px;
    background: var(--accent-bg);
    font-size: 14px;
    color: var(--accent);
  }
  .placing span { flex: 1; }
  .placing.hint { background: var(--surface); color: var(--second); }
  .placing.hint b { color: var(--primary); }
  .placing button {
    height: 28px; padding: 0 12px; border-radius: 14px; background: var(--deep); color: var(--primary);
    font: 600 14px var(--f-display);
  }
  .placing button:hover { background: var(--raised); }
  kbd {
    font: 500 11px var(--f-value);
    padding: 1px 5px;
    border-radius: 4px;
    border: 1px solid currentColor;
    opacity: 0.75;
  }

  .banks { flex: 1; overflow-y: auto; padding: 0 12px 12px 20px; }
  .bank {
    display: grid;
    grid-template-columns: 26px repeat(4, minmax(0, 1fr));
    align-items: center;
    column-gap: 8px;
    margin-bottom: 8px;
  }
  .num { font-size: 15px; color: var(--quiet); margin-right: 2px; }
  .card {
    position: relative;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    height: 58px;
    padding: 9px 14px;
    border-radius: 12px;
    background: var(--surface);
    text-align: left;
    transition: background 0.15s, box-shadow 0.15s, opacity 0.15s;
  }
  .card:hover { background: var(--deep); }
  .card.picked { box-shadow: inset 0 0 0 2px var(--primary); }
  .card.vacant { justify-content: center; background: var(--sunk); }
  .card.vacant:hover { background: var(--surface); }
  .card.vacant.picked { box-shadow: inset 0 0 0 2px var(--mid); }
  .card.dim { opacity: 0.28; }
  .card.from { opacity: 0.45; }
  .card.over, .picking .card:hover { box-shadow: inset 0 0 0 2px var(--accent); background: var(--accent-bg); }
  .top { display: flex; align-items: center; gap: 10px; min-width: 0; }
  .fs { font: 700 15px var(--f-display); color: var(--second); flex: none; }
  .active .fs { color: var(--accent); }
  .vacant .fs { color: var(--faint); }
  .name {
    flex: 1;
    min-width: 0;
    font: 600 16px/1.15 var(--f-display);
    color: var(--primary);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .vacant .name { color: var(--faint); font-weight: 500; font-size: 15px; }
  .live { display: flex; align-items: center; gap: 5px; flex: none; font-size: 13px; color: var(--ok); }
  .live i { width: 7px; height: 7px; border-radius: 50%; background: currentColor; }
  .live.dirty { color: var(--accent); }
  @media (max-width: 1300px) { .live span { display: none; } }
  .strip { display: flex; gap: 3px; height: 4px; padding-left: 21px; overflow: hidden; }
  .strip i { flex: 0 1 12px; min-width: 4px; height: 4px; border-radius: 2px; background: var(--c); }
  .strip i.off { background: var(--edge); }
  .strip i.wait { background: var(--raised); }
  .none { color: var(--second); margin: 24px 0; text-align: center; }
</style>
