<script lang="ts">
  import Icon from './Icon.svelte';
  import LevelField from './LevelField.svelte';
  import { ctl } from '../lib/ctl.svelte';
  import { levels } from '../lib/levels.svelte';
  import { scrollTo } from '../lib/floating';
  import { presetLabel, studio } from '../lib/store.svelte';
  import { t, isAny } from '../lib/i18n.svelte';

  const rig = $derived(studio.rig);
  // the room the bar has (the window less the model list and the presets list): fewer words as it narrows
  let width = $state(0);
  let listOpen = $state(false);
  let filter = $state('');
  let ask = $state<number | null>(null);   // a load waiting for "discard the edits?"

  function go(i: number) {
    listOpen = false;
    if (!rig || i === rig.index || i < 0 || i >= 240) return;
    if (rig.dirty) ask = i;
    else void studio.load(i);
  }
  async function resolve(how: 'discard' | 'save') {
    const i = ask;
    ask = null;
    if (i === null) return;
    if (how === 'save') await studio.save();
    await studio.load(i);
  }
  const shown = $derived(
    studio.presets.filter((p) => {
      const q = filter.trim().toLowerCase();
      return !q || p.name.toLowerCase().includes(q) || presetLabel(p.index).toLowerCase().includes(q);
    }));
  const isDefault = (name: string, n: number) => !name || isAny('ctl.scene', name.toUpperCase(), { n: n + 1 });
  /** the list opens on the active preset, not on 01A */
  function showCurrent(list: HTMLElement) {
    scrollTo(list, list.querySelector<HTMLElement>('button.current'));
  }

  // ---------------------------------------------------------------- the save sheet (the pedal's SAVE + NOME)
  let saving = $state(false);
  let saveName = $state('');
  let saveTo = $state(0);
  const dest = $derived(studio.presets[saveTo]);
  function openSave() {
    if (!rig) return;
    saveName = rig.name;
    saveTo = rig.index;
    saving = true;
  }
  async function doSave() {
    saving = false;
    await studio.save(saveTo, saveName);
  }
  function saveKey(e: KeyboardEvent) {
    if (e.key === 'Enter') { e.preventDefault(); void doSave(); }
    else if (e.key === 'Escape') { e.stopPropagation(); saving = false; }
  }

  // ---------------------------------------------------------------- the scene menu (the pedal's C1-C4 menu)
  let sceneMenu = $state(false);
  let renaming = $state(false);
  let sceneName = $state('');
  const act = $derived(rig?.scene.active ?? 0);
  function openScenes() {
    sceneMenu = !sceneMenu;
    renaming = false;
  }
  function startRename() {
    sceneName = rig?.scene.names[act] ?? '';
    renaming = true;
  }
  function takeFocus(node: HTMLInputElement) { node.focus(); node.select(); }
  function focusNode(node: HTMLElement) { node.focus(); }     // the confirm's default: Enter saves and switches
  function confirmKey(e: KeyboardEvent) {
    if (e.key === 'Escape') { e.stopPropagation(); ask = null; }
  }
  function nameKey(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      sceneMenu = renaming = false;
      void studio.sceneRename(act, sceneName);
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      renaming = false;
    }
  }
</script>

<div class="bar" bind:clientWidth={width} class:narrow={width > 0 && width <= 1220} class:narrowest={width > 0 && width <= 960}>
  <div class="preset">
    <button class="arrow rail" class:on={studio.rail} aria-pressed={studio.rail} onclick={() => studio.showRail(!studio.rail)}
            title={t(studio.rail ? 'rail.hide' : 'rail.show')} aria-label={t('rail.show')}><Icon name="presets" size={16} stroke={2} /></button>
    <button class="arrow" aria-label={t('bar.prev')} disabled={!rig || rig.index === 0}
            onclick={() => rig && go(rig.index - 1)}><Icon name="prev" size={16} stroke={2.2} /></button>
    <button class="arrow" aria-label={t('bar.next')} disabled={!rig || rig.index === 239}
            onclick={() => rig && go(rig.index + 1)}><Icon name="next" size={16} stroke={2.2} /></button>
    <button class="title" onclick={() => (listOpen = !listOpen)} aria-haspopup="listbox" aria-expanded={listOpen}>
      <span class="num">{rig ? presetLabel(rig.index) : '--'}</span>
      <span class="name">{rig?.name || t('ctl.unnamed')}</span>
      <Icon name="down" size={18} stroke={2.2} />
    </button>
    {#if rig?.dirty}<span class="edited" title={t('bar.dirty')}>{t('bar.edited')}</span>{/if}
  </div>

  {#if saving && rig}
    <div class="scrim" role="presentation" onclick={() => (saving = false)}></div>
    <div class="savesheet" role="dialog" aria-label={t('bar.save_aria')}>
      <label>
        <span>{t('bar.name')}</span>
        <input class="name" bind:value={saveName} maxlength="17" spellcheck="false" use:takeFocus onkeydown={saveKey}
               placeholder={t('ctl.unnamed')} aria-label={t('preset.name_aria')} />
      </label>
      <label>
        <span>{t('bar.place')}</span>
        <select bind:value={saveTo} onkeydown={saveKey}>
          {#each studio.presets as p (p.index)}
            <option value={p.index}>{presetLabel(p.index)} · {p.index === rig.index ? t('bar.this') : p.place === 2 ? t('presets.vacant') : p.name || t('ctl.unnamed')}</option>
          {/each}
        </select>
      </label>
      <p class="hint">
        {#if saveTo !== rig.index && dest && dest.place !== 2}
          <b>{t('bar.replaces', { label: presetLabel(saveTo), name: dest.name || t('ctl.unnamed') })}</b>
        {:else if saveTo !== rig.index}
          {t('bar.to_empty', { label: presetLabel(rig.index) })}
        {:else}
          {t('preset.rename_hint')}
        {/if}
      </p>
      <div class="actions">
        <button class="primary" onclick={doSave}>{t('bar.save_to', { label: presetLabel(saveTo) })}</button>
        <button onclick={() => (saving = false)}>{t('common.cancel')}</button>
      </div>
    </div>
  {/if}

  <div class="scenewrap">
  <div class="group" role="radiogroup" aria-label={t('preset.scenes')}>
    {#each rig?.scene.names ?? ['', '', '', ''] as name, n (n)}
      <button role="radio" aria-checked={rig?.scene.active === n} class:on={rig?.scene.active === n}
              title={name || t('preset.scene_n', { n: n + 1 })} onclick={() => studio.scene(n)}>
        <b>C{n + 1}</b>{#if n === rig?.scene.active && !isDefault(name, n)}<small>{name}</small>{/if}
      </button>
    {/each}
  </div>
  {#if studio.canEditScenes}
    <button class="round more" class:open={sceneMenu} onclick={openScenes} aria-haspopup="menu" aria-expanded={sceneMenu}
            title={t('bar.scene_menu_title', { n: act + 1 })} aria-label={t('bar.scene_menu_aria')}><Icon name="more" size={16} stroke={2} /></button>
  {/if}

  {#if sceneMenu && rig}
    <div class="scrim" role="presentation" onclick={() => (sceneMenu = false)}></div>
    <div class="scenes" role="menu" aria-label={t('bar.scene_aria', { n: act + 1 })}>
      <p class="head"><b>C{act + 1}</b> {isDefault(rig.scene.names[act], act) ? '' : rig.scene.names[act]}
        <span>{rig.scene.editing ? t('bar.scene_editing') : t('bar.scene_same')}</span></p>
      <div class="copy">
        <span>{t('bar.copy_to')}</span>
        {#each [0, 1, 2, 3] as n (n)}
          {#if n !== act}<button role="menuitem" onclick={() => { sceneMenu = false; void studio.sceneCopy(act, n); }}>C{n + 1}</button>{/if}
        {/each}
      </div>
      {#if renaming}
        <input class="rename" bind:value={sceneName} maxlength="10" spellcheck="false" use:takeFocus onkeydown={nameKey}
               aria-label={t('bar.scene_name_aria')} placeholder={t('ctl.scene', { n: act + 1 })} />
        <p class="hint">{t('bar.scene_name_hint')}</p>
      {:else}
        <button role="menuitem" class="item" onclick={startRename}><Icon name="pencil" size={15} stroke={2} /> {t('bar.rename')}</button>
      {/if}
      <button role="menuitem" class="item" onclick={() => { sceneMenu = false; void studio.sceneRevert(act); }}
              title={t('bar.revert_title')}><Icon name="loop" size={15} stroke={2} /> {t('bar.revert')}</button>
    </div>
  {/if}
  </div>

  <button class="pill" disabled={!rig} onclick={() => rig && ctl.openPreset(rig.index, 'grid')}
          title={t('preset.controls_title')} aria-label={t('ctl.title')}>
    <Icon name="fs" size={16} stroke={1.9} /> <span class="ptext">{t('ctl.title')}</span>
  </button>
  <button class="pill" disabled={!rig} onclick={() => rig && (studio.comparing = rig.index)}
          title={t('preset.compare_title')} aria-label={t('preset.compare_title')}>
    <Icon name="compare" size={16} stroke={1.9} /> <span class="ptext">{t('preset.compare')}</span>
  </button>
  {#if studio.canLevels}
    <!-- what each block does to the level, in the place of the knobs' panel (LevelsPanel.svelte) -->
    <button class="pill" class:on={levels.open} aria-pressed={levels.open} disabled={!rig}
            onclick={() => levels.show(!levels.open)} title={t('levels.pill_title')} aria-label={t('levels.title')}>
      <Icon name="levels" size={16} stroke={1.9} /> <span class="ptext">{t('levels.title')}</span>
    </button>
  {/if}

  {#if rig?.boost_allowed}
    <!-- the preset's CPU boost, only while the pedal's setting allows it, as on the pedal (its temperature: the status bar) -->
    <button class="pill boost" class:on={rig.boost} aria-pressed={rig.boost} aria-label={t('bar.boost')}
            onclick={() => void studio.setBoost(!rig.boost)}
            title={t('bar.boost_title')}>
      <Icon name="bolt" size={16} stroke={2} /> CPU
    </button>
  {/if}

  <div class="levels">
    <!-- the preset's own BPM; under the global tempo it is kept for when that is off (the pedal's BPM knob too) -->
    <LevelField icon="note" label="BPM" value={rig ? studio.presetBpm : null} min={40} max={300} disabled={!rig}
                dim={!!rig?.global_tempo} tag={rig?.global_tempo ? t('bar.global') : ''}
                title={rig?.global_tempo ? t('bar.bpm_global', { n: rig.global_tempo }) : t('bar.bpm_title')}
                onchange={(v) => studio.setBpm(v)} />
    <LevelField icon="VOL" label="Vol" value={rig?.volume ?? null} min={0} max={100} disabled={!rig}
                title={t('bar.volume_title')} onchange={(v) => studio.setVolume(v)} />
  </div>
  <button class="pill save" class:idle={!rig?.dirty} disabled={!rig} onclick={openSave} aria-haspopup="dialog" aria-expanded={saving}
          title={rig ? t('bar.save_title', { label: presetLabel(rig.index) }) : ''}>
    <Icon name="save" size={16} stroke={2} /> {t('bar.save')}
  </button>

  {#if listOpen}
    <div class="scrim" role="presentation" onclick={() => (listOpen = false)}></div>
    <div class="list" role="dialog" aria-label={t('tab.presets')}>
      <!-- svelte-ignore a11y_autofocus -->
      <input type="search" placeholder={t('bar.search')} bind:value={filter} autofocus />
      <ul role="listbox" use:showCurrent>
        {#each shown as p (p.index)}
          <li role="option" aria-selected={p.index === rig?.index}>
            <button class:current={p.index === rig?.index} class:vacant={p.place === 2} onclick={() => go(p.index)}>
              <span class="num">{presetLabel(p.index)}</span>
              <span>{p.place === 2 ? t('presets.vacant') : p.name || t('ctl.unnamed')}</span>
              {#if p.place === 1}<span class="orig" title={t('bar.original_title')}>{t('bar.original')}</span>{/if}
            </button>
          </li>
        {/each}
      </ul>
    </div>
  {/if}

  {#if ask !== null && rig}
    <div class="scrim" role="presentation" onclick={() => (ask = null)}></div>
    <div class="confirm" role="alertdialog" aria-modal="true" aria-labelledby="confirm-text" tabindex="-1"
         onkeydown={confirmKey}>
      <p id="confirm-text">{t('bar.confirm', { label: presetLabel(rig.index), to: presetLabel(ask) })}</p>
      <div class="actions">
        <button class="primary" use:focusNode onclick={() => resolve('save')}>{t('bar.save_switch')}</button>
        <button onclick={() => resolve('discard')}>{t('bar.discard_changes')}</button>
        <button onclick={() => (ask = null)}>{t('common.cancel')}</button>
      </div>
    </div>
  {/if}
</div>

<style>
  .bar {
    position: relative;
    display: flex;
    align-items: center;
    gap: 8px;
    height: 60px;
    flex: none;
    padding: 0 20px;
  }
  .preset { display: flex; align-items: center; gap: 8px; flex: 1; min-width: 0; }
  .arrow, .round {
    width: 32px;
    height: 32px;
    flex: none;
    display: grid;
    place-items: center;
    border-radius: 16px;
    background: var(--surface);
    color: var(--primary);
    transition: background 0.15s;
  }
  .arrow:hover:not(:disabled), .round:hover, .round.open { background: var(--raised); }
  .arrow:disabled { color: var(--faint); cursor: default; }
  /* the presets list at the left: shown = the button raised, as a segment's picked one */
  .rail { margin-right: 4px; color: var(--second); }
  .rail.on { background: var(--raised); color: var(--primary); }
  .title {
    display: flex;
    align-items: baseline;
    gap: 10px;
    min-width: 150px;
    height: 40px;
    margin-left: 4px;
    padding: 0 10px 0 8px;
    border-radius: 12px;
    color: var(--second);
    transition: background 0.15s;
  }
  .title :global(svg) { align-self: center; flex: none; }
  .title:hover { background: var(--surface); }
  .title .num { font: 600 26px/30px var(--f-display); color: var(--accent); flex: none; }
  .title .name {
    font: 600 26px/30px var(--f-display);
    color: var(--primary);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  /* the edits not saved yet: the app's own state, in amber */
  .edited {
    flex: none;
    height: 24px;
    padding: 0 10px;
    display: flex;
    align-items: center;
    border-radius: 12px;
    background: var(--accent-bg);
    color: var(--accent);
    font: 600 13px/1 var(--f-display);
  }
  .pill {
    display: flex;
    align-items: center;
    gap: 7px;
    flex: none;
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--surface);
    color: var(--primary);
    font: 600 15px/1 var(--f-display);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover:not(:disabled) { background: var(--raised); }
  .pill:disabled { color: var(--faint); cursor: default; }
  /* a view that is on: the button raised, as a segment's picked one */
  .pill.on { background: var(--picked); }
  .pill.on :global(svg) { color: var(--primary); }
  /* the boost changes how the preset plays: the accent, as on the pedal (the grey above is a panel that is open) */
  .boost.on, .boost.on:hover { background: var(--accent-bg); color: var(--accent); }
  .boost.on :global(svg) { color: var(--accent); }
  .save { background: var(--accent); color: var(--on-fill); }
  .save :global(svg) { color: var(--on-fill); }
  .save:hover:not(:disabled) { background: var(--accent-hover); }
  .save.idle { background: var(--surface); color: var(--second); }
  .save.idle :global(svg) { color: var(--second); }
  .save.idle:hover:not(:disabled) { background: var(--raised); color: var(--primary); }
  .save:disabled { background: var(--surface); color: var(--faint); }

  /* the sheets that drop from the bar: a raised surface, no border */
  .savesheet, .scenes, .list, .confirm {
    position: absolute;
    z-index: 31;
    background: var(--raised);
    border-radius: var(--r-lg);
    box-shadow: var(--float-shadow);
    animation: drop 0.22s var(--ease-out);
  }
  .savesheet { top: calc(100% - 6px); right: 20px; width: 380px; padding: 16px; display: grid; gap: 12px; }
  .savesheet label { display: grid; gap: 5px; }
  .savesheet label span { font-size: 13px; color: var(--second); }
  .savesheet input, .savesheet select {
    height: 36px; padding: 0 12px; border-radius: 10px; background: var(--sunk); border: 0; outline: none; color: var(--primary);
  }
  .savesheet input { font: 600 18px var(--f-display); user-select: text; }
  .savesheet select { font: 500 15px var(--f-display); }
  .savesheet input:focus, .savesheet select:focus { box-shadow: inset 0 0 0 1.5px var(--accent); }
  .savesheet .hint { margin: 0; font-size: 13px; line-height: 1.4; color: var(--second); }
  .savesheet .hint b { color: var(--accent); font-weight: 600; }

  /* the scenes: segments, the playing one in amber (the app's own state) */
  .scenewrap { position: relative; display: flex; align-items: center; gap: 6px; flex: none; margin-right: 6px; }
  .group { display: flex; gap: 2px; height: 32px; padding: 3px; border-radius: 16px; background: var(--surface); }
  .group button {
    display: flex;
    align-items: baseline;
    justify-content: center;
    gap: 5px;
    min-width: 40px;
    height: 26px;
    padding: 0 12px;
    border-radius: 13px;
    font: 600 15px/26px var(--f-display);
    color: var(--second);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .group button:hover:not(.on) { color: var(--primary); background: var(--raised); }
  .group button.on { background: var(--accent); color: var(--on-fill); }
  .group b { font-weight: 600; }
  .group small { font: 500 13px/26px var(--f-display); max-width: 72px; overflow: hidden; text-overflow: ellipsis; opacity: 0.85; }
  .scenes { top: calc(100% + 8px); right: 0; width: 290px; padding: 10px; }
  .scenes .head { margin: 2px 6px 10px; font: 600 16px var(--f-display); }
  .scenes .head b { color: var(--accent); margin-right: 4px; }
  .scenes .head span { display: block; margin-top: 2px; font: 500 13px var(--f-display); color: var(--second); }
  .scenes .copy { display: flex; align-items: center; gap: 6px; margin: 0 6px 8px; }
  .scenes .copy span { flex: 1; font-size: 14px; color: var(--second); }
  .scenes .copy button { width: 42px; height: 28px; border-radius: 14px; background: var(--surface); font: 600 14px var(--f-display); }
  .scenes .copy button:hover { background: var(--accent-bg); color: var(--accent); }
  .scenes .item { display: flex; align-items: center; gap: 8px; width: 100%; height: 34px; padding: 0 10px; border-radius: 10px; font: 600 15px var(--f-display); text-align: left; }
  .scenes .item:hover { background: var(--picked); }
  .scenes .rename { width: 100%; height: 34px; padding: 0 10px; border-radius: 10px; background: var(--sunk); border: 0; box-shadow: inset 0 0 0 1.5px var(--accent); outline: none; font: 600 15px var(--f-display); text-transform: uppercase; user-select: text; }
  .scenes .hint { margin: 4px 6px 6px; font-size: 13px; color: var(--second); }
  .levels { display: flex; gap: 6px; flex: none; }
  /* narrower (by the bar's own width, which the lists at the left take from): the pills keep their icons */
  .narrow .ptext { display: none; }
  .narrow .pill:not(.save) { padding: 0 9px; }
  /* the narrowest: the scene names go to the tooltips, the preset's name keeps the room left */
  .narrowest .group small { display: none; }
  .narrowest .title { min-width: 0; }
  .bar.narrowest { gap: 6px; }
  /* the presets list is not shown in a window this narrow (App.svelte): nor its switch */
  @media (max-width: 1239px) { .rail { display: none; } .bar .list, .bar .confirm { left: 64px; } }

  .scrim { position: fixed; inset: 0; z-index: 30; }
  .list, .confirm { top: calc(100% - 6px); left: 104px; }
  @keyframes drop { from { opacity: 0; transform: translateY(-6px); } }
  .list { width: 380px; padding: 8px; }
  .list input {
    width: 100%;
    height: 36px;
    padding: 0 14px;
    border-radius: 18px;
    background: var(--sunk);
    border: 0;
    outline: none;
  }
  .list input:focus { box-shadow: inset 0 0 0 1.5px var(--edge); }
  .list ul { list-style: none; margin: 8px 0 0; padding: 0; max-height: 460px; overflow-y: auto; }
  .list li button {
    display: flex;
    align-items: baseline;
    gap: 12px;
    width: 100%;
    padding: 7px 10px;
    border-radius: 10px;
    text-align: left;
    font: 600 16px var(--f-display);
  }
  .list li button:hover { background: var(--picked); }
  .list li button.current { background: var(--accent-bg); color: var(--accent); }
  .list li button.vacant { color: var(--quiet); font-weight: 500; }
  .list .num { font: 500 14px var(--f-display); color: var(--second); width: 34px; flex: none; }
  .list li button.current .num { color: var(--accent); }
  .orig { margin-left: auto; font: 500 13px var(--f-display); color: var(--quiet); }
  .confirm { padding: 18px; width: 440px; }
  .confirm p { margin: 0 0 14px; font-size: 15px; line-height: 1.45; }
  .actions { display: flex; gap: 8px; }
  .actions button {
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--picked);
    font: 600 15px var(--f-display);
  }
  .actions button:hover { background: var(--edge); }
  .actions .primary { background: var(--accent); color: var(--on-fill); }
  .actions .primary:hover { background: var(--accent-hover); }
</style>