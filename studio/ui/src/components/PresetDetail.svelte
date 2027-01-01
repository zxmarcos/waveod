<script lang="ts">
  // The picked preset as it is stored: name (renamed in place), facts, its chain on the grid, its blocks in
  // signal order, its scenes; and what can be done with it.
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import MiniGrid from './MiniGrid.svelte';
  import { menuInfo } from '../lib/menus';
  import { ctl } from '../lib/ctl.svelte';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { t, tn, type MsgKey } from '../lib/i18n.svelte';
  import type { PresetDetail } from '../lib/types';

  const ROUTES: MsgKey[] = ['preset.route_series', 'preset.route_parallel', 'preset.route_dual'];
  const ORIGINS: Record<number, MsgKey> = { 0: 'preset.origin_user', 1: 'preset.origin_factory' };

  const i = $derived(studio.picked);
  const entry = $derived(i === null ? undefined : studio.presets[i]);
  const d = $derived(i === null ? undefined : studio.details[i]);
  const vacant = $derived(isVacant(entry));
  const live = $derived(!!entry?.active);
  const dirty = $derived(live && !!studio.rig?.dirty);

  const nameOf = (b: PresetDetail['blocks'][number]) =>
    studio.modelName(b.menu, b.id, b.index) ?? menuInfo(b.menu).name;

  // ---------------------------------------------------------------- rename in place
  let draft = $state('');
  let input = $state<HTMLInputElement>();
  $effect(() => {
    if (studio.renaming && input) {
      draft = untrack(() => entry?.name ?? '');
      input.focus();
      input.select();
    }
  });
  function renameKey(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      studio.renaming = false;
      if (i !== null) void studio.renamePreset(i, draft);
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      studio.renaming = false;
    }
  }

  async function edit() {
    if (i !== null && (await studio.activate(i))) studio.show('grid');
  }
  function place(op: 'move' | 'copy') {
    if (i !== null) studio.placing = { op, src: i };
  }
</script>

<aside class="detail" aria-label={t('preset.aria')}>
  {#if i === null || !entry}
    <p class="empty">{t('preset.empty')}</p>
  {:else}
    <div class="scroll">
      <header>
        <span class="label">{presetLabel(i)}</span>
        {#if live}
          <span class={['live', { dirty }]}><i></i>{dirty ? t('preset.tag_live_dirty') : t('preset.tag_live')}</span>
        {/if}
        {#if !vacant}
          <span class="origin">{entry.place === 1 ? t('preset.tag_original', { origin: ORIGINS[entry.origin] ? t(ORIGINS[entry.origin]) : '?' }) : 'waveod'}</span>
        {/if}
      </header>

      {#if studio.renaming && !vacant}
        <input class="rename" bind:this={input} bind:value={draft} maxlength="17" spellcheck="false"
               aria-label={t('preset.name_aria')} onkeydown={renameKey} onblur={() => (studio.renaming = false)} />
        <p class="hint">{t('preset.rename_hint')}</p>
      {:else}
        <h2 class={{ vacant }}>{vacant ? t('preset.vacant_title') : entry.name || t('ctl.unnamed')}</h2>
      {/if}

      {#if vacant}
        <p class="note">{t('preset.vacant_note')}</p>
      {:else if !d}
        <p class="note">{t('preset.reading')}</p>
      {:else}
        {#if dirty}
          <p class="note warn">{t('preset.dirty_note')}</p>
        {/if}
        <dl class="facts">
          <div><dt>{t('preset.routing')}</dt><dd>{ROUTES[d.route.mode] ? t(ROUTES[d.route.mode]) : '?'}</dd></div>
          <div><dt>BPM</dt><dd>{d.bpm ?? '–'}</dd></div>
          <div><dt>{t('preset.volume')}</dt><dd>{d.volume ?? '–'}</dd></div>
          {#if d.style}<div><dt>{t('preset.style')}</dt><dd>{d.style}</dd></div>{/if}
        </dl>

        <h3>{t('preset.chain')} · {tn('preset.blocks', d.blocks.length)}</h3>
        {#if d.blocks.length}
          <MiniGrid detail={d} names={nameOf} />
          <ol class="blocks">
            {#each d.blocks as b (b.slot)}
              {const m = $derived(menuInfo(b.menu))}
              <li class={{ off: !b.on }} style:--c={m.color}>
                <Icon name={m.icon} size={16} stroke={2} />
                <span class="bn">{nameOf(b)}</span>
                <span class="bm">{b.on ? m.name : t('preset.block_off')}</span>
              </li>
            {/each}
          </ol>
        {:else}
          <p class="note">{t('preset.no_blocks')}</p>
        {/if}

        <h3>{t('preset.scenes')}</h3>
        {#if d.scenes.own}
          <ul class="scenes">
            {#each d.scenes.names as name, n (n)}
              <li class={{ cur: d.scenes.active === n }}>
                <span class="sn">C{n + 1}</span>
                <span class="sname">{name || t('preset.scene_n', { n: n + 1 })}</span>
                <span class="marks" aria-label={tn('preset.blocks_on', d.scenes.on[n].length)}>
                  {#each d.blocks as b (b.slot)}
                    <i class={{ lit: d.scenes.on[n].includes(b.slot) }} style:--c={menuInfo(b.menu).color}></i>
                  {/each}
                </span>
              </li>
            {/each}
          </ul>
          {#if d.scenes.params}
            <p class="more">{tn('preset.scene_params', d.scenes.params)}</p>
          {/if}
        {:else}
          <p class="note">{t('preset.no_scenes')}</p>
        {/if}
        <h3>{t('ctl.title')}</h3>
        <div class="ctlrow">
          <p class="note">
            {d.controls ? t('preset.own_table') : t('preset.no_own_table')}{d.mods
              ? ` · ${tn('preset.mods', d.mods)}` : ''}
          </p>
          <button class="pill" onclick={() => i !== null && ctl.openPreset(i)} title={t('preset.controls_title')}>
            <Icon name="fs" size={16} stroke={2} /> {t('preset.edit_controls')}
          </button>
        </div>
      {/if}
    </div>

    <footer class="actions">
      {#if vacant}
        <button class="primary wide" onclick={() => studio.importPreset(i)}>
          <Icon name="upload" size={16} stroke={2.1} /> {t('preset.import_here')}
        </button>
      {:else}
        <button class="primary wide" onclick={edit}>
          <Icon name="pencil" size={16} stroke={2.1} /> {live ? t('preset.edit_grid') : t('preset.activate_edit')}
        </button>
        {#if !live}
          <button class="wide" onclick={() => studio.activate(i)} title={t('preset.activate_title')}>
            <Icon name="play" size={15} stroke={2} /> {t('preset.activate')}
          </button>
        {/if}
        <button onclick={() => (studio.renaming = true)} title="F2"><Icon name="pencil" size={15} stroke={2} /> {t('preset.rename')}</button>
        <button onclick={() => place('move')}><Icon name="next" size={15} stroke={2} /> {t('preset.move_to')}</button>
        <button onclick={() => place('copy')} title={t('preset.copy_title')}><Icon name="copy" size={15} stroke={2} /> {t('preset.copy_to')}</button>
        <button onclick={() => studio.duplicatePreset(i)} title={t('preset.duplicate_title')}><Icon name="copy" size={15} stroke={2} /> {t('preset.duplicate')}</button>
        <button onclick={() => (studio.comparing = i)} title={t('preset.compare_title')}>
          <Icon name="compare" size={15} stroke={2} /> {t('preset.compare')}
        </button>
        <button onclick={() => studio.exportPreset(i)}><Icon name="download" size={15} stroke={2} /> {t('preset.export')}</button>
        <button class="wide" onclick={() => studio.importPreset(i)}><Icon name="upload" size={15} stroke={2} /> {t('preset.import_over')}</button>
        {#if studio.canErase}
          <button class="wide danger" onclick={() => studio.erasePreset(i)} title={t('preset.delete_title')}>
            <Icon name="trash" size={15} stroke={2} /> {t('preset.delete')}
          </button>
        {/if}
      {/if}
    </footer>
  {/if}
</aside>

<style>
  .detail {
    flex: none;
    width: 380px;
    display: flex;
    flex-direction: column;
    margin-right: 20px;
    border-radius: 16px;
    background: var(--sunk);
    overflow: hidden;
  }
  .scroll { flex: 1; overflow-y: auto; padding: 20px 20px 8px; }
  .empty { margin: auto; color: var(--second); }
  header { display: flex; align-items: center; gap: 10px; min-height: 20px; }
  .label { font: 700 15px var(--f-display); color: var(--accent); }
  .live { display: flex; align-items: center; gap: 5px; font-size: 13px; color: var(--ok); }
  .live i { width: 7px; height: 7px; border-radius: 50%; background: currentColor; }
  .live.dirty { color: var(--accent); }
  .origin { margin-left: auto; font-size: 13px; color: var(--quiet); }
  h2 { margin: 4px 0 16px; font: 600 26px/30px var(--f-display); overflow-wrap: anywhere; }
  h2.vacant { color: var(--faint); }
  .rename {
    width: 100%;
    margin: 4px 0 4px;
    height: 40px;
    padding: 0 10px;
    border-radius: 10px;
    background: var(--deep);
    border: 0;
    box-shadow: inset 0 0 0 1.5px var(--accent);
    outline: none;
    font: 600 24px var(--f-display);
    user-select: text;
  }
  .hint { margin: 0 0 14px; font-size: 13px; color: var(--quiet); }
  .note { margin: 0 0 16px; color: var(--second); font-size: 14px; line-height: 1.45; }
  .note.warn { color: var(--accent); }
  .facts { display: flex; justify-content: space-between; gap: 12px; margin: 0 0 20px; }
  .facts div { min-width: 0; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 17px var(--f-display); white-space: nowrap; }
  h3 { margin: 0 0 10px; font: 500 13px var(--f-display); color: var(--quiet); }
  .blocks { list-style: none; margin: 12px 0 20px; padding: 0; }
  .blocks li { display: flex; align-items: center; gap: 10px; height: 26px; color: var(--c); }
  .blocks li.off { color: var(--faint); }
  .bn { flex: 1; min-width: 0; font-size: 15px; color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .off .bn { color: var(--quiet); }
  .bm { font-size: 13px; }
  .scenes { list-style: none; margin: 0 0 8px; padding: 0; }
  .scenes li { display: flex; align-items: center; gap: 10px; height: 28px; }
  .sn { font: 700 13px var(--f-display); color: var(--second); width: 22px; }
  .cur .sn { color: var(--accent); }
  .sname { width: 110px; font-size: 15px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .marks { display: flex; gap: 3px; }
  .marks i { width: 12px; height: 4px; border-radius: 2px; background: var(--raised); }
  .marks i.lit { background: var(--c); }
  .more { margin: 4px 0 16px; font-size: 13px; color: var(--quiet); }
  .ctlrow { display: flex; align-items: center; gap: 12px; margin-bottom: 12px; }
  .ctlrow .note { flex: 1; margin: 0; }
  .pill {
    flex: none; display: flex; align-items: center; gap: 7px; height: 32px; padding: 0 14px;
    border-radius: 16px; background: var(--surface); font: 600 15px/1 var(--f-display);
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover { background: var(--raised); }

  .actions {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 8px;
    padding: 12px 20px 20px;
  }
  .actions button {
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 7px;
    height: 36px;
    border-radius: 18px;
    background: var(--surface);
    font: 600 15px/1 var(--f-display);
    color: var(--primary);
    white-space: nowrap;
    transition: background 0.15s;
  }
  .actions button :global(svg) { color: var(--second); flex: none; }
  .actions button:hover { background: var(--raised); }
  .actions .wide { grid-column: 1 / -1; }
  .actions .primary { height: 40px; border-radius: 20px; background: var(--accent); color: var(--on-fill); margin-bottom: 4px; }
  .actions .primary :global(svg) { color: var(--on-fill); }
  .actions .primary:hover { background: var(--accent-hover); }
  .actions .danger { background: transparent; color: var(--error); }
  .actions .danger :global(svg) { color: var(--error); }
  .actions .danger:hover { background: var(--error-bg); }
  /* a low window: the panel scrolls as a whole, the actions under the details */
  @media (max-height: 860px) {
    .detail { overflow-y: auto; }
    .scroll { flex: none; overflow: visible; }
  }
</style>
