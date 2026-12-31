<script lang="ts">
  import Icon from './Icon.svelte';
  import Knob from './Knob.svelte';
  import MicEditor from './MicEditor.svelte';
  import { gearOf } from '../lib/gear';
  import BlockEditor from './BlockEditor.svelte';
  import { menuInfo } from '../lib/menus';
  import { editorWord, editorsFor } from '../lib/editors';
  import { effects } from '../lib/fx.svelte';
  import { meters } from '../lib/meters.svelte';
  import { paramKey, sceneDiff } from '../lib/scenes';
  import { studio } from '../lib/store.svelte';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import type { Param } from '../lib/types';
  import { PARALLEL, RIN, ROUT, RP, SERIAL, SRC } from '../lib/route';
  import type { JointName } from '../lib/wires';

  const blk = $derived(studio.selectedBlock);
  const m = $derived(blk ? menuInfo(blk.menu) : null);
  const joint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  /** a Cab / IR block of waveod's engine: its knobs 8..11 are the virtual mic (src/engine/cabmic.h) */
  const hasMic = $derived(studio.params.some((p) => p.knob === 8 && /mic/i.test(p.name)));
  /** what changes from scene to scene (protocol 24): ticks on the knobs, "in every scene" buttons */
  const diff = $derived(sceneDiff(studio.rig));
  const active = $derived(studio.rig?.scene.active ?? 0);
  const blockScenes = $derived(blk ? diff.blocks.get(blk.slot) ?? null : null);
  let micOpen = $state(false);
  $effect(() => { if (!hasMic) micOpen = false; });
  /** the block's own editors: the Studio's and the pedal's (lib/editors.ts) */
  const owns = $derived(editorsFor(blk, studio.ownEditors, blk ? effects.uidOf(blk.id >>> 0) : undefined));
  const own = $derived(owns.web ?? owns.pedal);
  let ownOpen = $state(false);
  $effect(() => { void blk?.slot; if (!own) ownOpen = false; });

  // the routing joints (src/fw/preset_format.h enum route_joint): 0..100 each
  // (the third row's are the same six, from 6 on: lib/route.ts RP)
  const JOINTS: Record<JointName, [number, MsgKey][]> = {
    split: [[0, 'params.balance'], [1, 'params.level_a'], [2, 'params.level_b']],
    merge: [[3, 'params.mix'], [4, 'params.pan_a'], [5, 'params.pan_b']],
    split3: [[6, 'params.balance'], [7, 'params.level_a'], [8, 'params.level_b']],
    merge3: [[9, 'params.mix'], [10, 'params.pan_a'], [11, 'params.pan_b']],
  };
  const JOINT_NAME: Record<JointName, MsgKey> = {
    split: 'grid.split', merge: 'grid.merge', split3: 'grid.split3', merge3: 'grid.merge3',
  };

  /** the browser's group next to the menu, when it says more than the menu (not "-", not "Gabinetes") */
  const showType = (menu: number, type: string) =>
    !!type && type !== '-' && type !== '/' && menu !== 5 && menu !== 6 && type !== menuInfo(menu).name;

  const panText = (v: number) => (v === 50 ? 'C' : v < 50 ? `L${(50 - v) * 2}` : `R${(v - 50) * 2}`);
  const routeParam = (k: number, name: string, value: number, def: number, text: string): Param =>
    ({ k, knob: k, synced: false, scene: false, min: 0, max: 100, step: 1, default: def, value, name, text, options: [] });

  function jointParam(k: number, name: string): Param {
    const j = k % 6;
    const v = (k < 6 ? studio.rig?.route.joints[j] : studio.rig?.lanes?.joint3[j]) ?? 50;
    return routeParam(k, name, v, j === 1 || j === 2 ? 100 : 50, j >= 4 ? panText(v) : j === 0 ? `${100 - v} / ${v}` : `${v}%`);
  }

  // ---------------------------------------------------------------- a row's end (lanes, protocol 18)
  // What a row starts from or ends in, as the pedal's chain screen offers it (src/ui/screens/scr_chain.c
  // end_options): row 1 starts at the guitar input unless told otherwise, row 2 at what the mode links it to, the
  // third row at a split; the destinations likewise. Then the row's level there, and its pan at the outputs.
  const end = $derived(studio.selection?.kind === 'end' ? studio.selection : null);
  const lanes = $derived(studio.rig?.lanes ?? null);
  const mode = $derived(studio.rig?.route.mode ?? SERIAL);
  const endRow = $derived(end && lanes ? lanes.row[end.row] : null);
  const endKinds = $derived.by(() => {
    if (!end) return [];
    const row = end.row;
    if (!end.out) return [row === 2 ? RIN.SPLIT : RIN.LINK, ...(row ? [RIN.IN] : []), RIN.RTN, RIN.AUX];
    return [...(row === 2 ? [ROUT.MERGE] : []), ROUT.LINK, ...(row === 1 && mode === PARALLEL ? [ROUT.OUT] : []), ROUT.SND];
  });
  const endKind = $derived.by(() => {
    if (!end || !endRow) return -1;
    if (!end.out) return end.row === 0 && endRow.in.kind === RIN.IN ? RIN.LINK : endRow.in.kind;
    return endRow.out.kind === ROUT.OUT && !(end.row === 1 && mode === PARALLEL) ? ROUT.LINK : endRow.out.kind;
  });
  function endText(kind: number) {
    if (!end) return '';
    const row = end.row;
    if (!end.out) {
      if (kind === RIN.LINK && row === 1 && mode === SERIAL) return t('grid.row_n', { n: 1 });   // goes on from row 1
      if (kind === RIN.SPLIT || (kind === RIN.LINK && row === 1)) return t('grid.split');
      return kind === RIN.RTN ? 'RTN' : kind === RIN.AUX ? 'AUX' : 'IN';
    }
    if (kind === ROUT.MERGE || (kind === ROUT.LINK && row === 1 && mode === PARALLEL)) return t('grid.merge');
    return kind === ROUT.SND ? 'SND' : 'OUT';
  }
  function endPick(kind: number) {
    if (!end || !lanes || kind === endKind) return;
    // a merge goes into the end of the chain first; the diamond moves it from there
    if (end.out && kind === ROUT.MERGE) void studio.rowEnd(end.row, true, kind, lanes.row[1].src === SRC.PREV ? 1 : 0, 6);
    else void studio.rowEnd(end.row, end.out, kind);
  }
  const endParams = $derived.by(() => {
    if (!end || !endRow) return [];
    const out: Param[] = [];
    const level = end.out ? endRow.out.level : endRow.in.level;
    if (end.out ? endRow.live.out : endRow.live.in)
      out.push(routeParam((end.out ? RP.OUT_LEVEL : RP.IN_LEVEL) + end.row, t('params.level'), level, 100, `${level}%`));
    if (end.out && endRow.live.pan)
      out.push(routeParam(RP.OUT_PAN + end.row, t('params.pan'), endRow.out.pan, 50, panText(endRow.out.pan)));
    return out;
  });

  /** the row a diamond of the third row hangs on */
  const jointRow = $derived.by(() => {
    const e = lanes?.row[2];
    return !e || !joint ? -1 : joint === 'split3' ? e.srow : joint === 'merge3' ? e.drow : -1;
  });
  function jointRowPick(row: number) {
    const e = lanes?.row[2];
    if (!e || row === jointRow) return;
    if (joint === 'split3') void studio.rowEnd(2, false, RIN.SPLIT, row, e.scol);
    else if (joint === 'merge3') void studio.rowEnd(2, true, ROUT.MERGE, row, e.dcol);
  }
</script>

<section class="panel" style:--c={m?.color ?? 'var(--accent)'} style:--dark={m?.dark}>
  {#if blk && m}
    <header>
      <span class="tagchip" class:off={!blk.on} title={m.name}>{m.tag}</span>
      <h2 title={blk.name}>{blk.name}</h2>
      <span class="sub">{m.name}{showType(blk.menu, blk.type) ? ` · ${blk.type}` : ''}{gearOf(blk.id) ? ` · ${gearOf(blk.id)}` : ''}</span>
      <span class="grow"></span>
      {#if blockScenes}
        <!-- on in some scenes, off in others: which, and the active scene's switch in all four -->
        <span class="inscenes" aria-label={t('params.block_scenes_aria')}>
          {#each blockScenes as on, n (n)}
            <i class:lit={on} class:cur={n === active} title="C{n + 1}: {on ? t('params.on') : t('params.off')}">C{n + 1}</i>
          {/each}
        </span>
        <button class="pill" onclick={() => studio.sceneFill(blk.slot, -1)} title={t('params.block_fill_title', { n: active + 1 })}>
          {t('params.block_fill')}
        </button>
      {/if}
      {#if hasMic}
        <button class="pill" onclick={() => (micOpen = true)} title={t('params.mic_title')}>
          <Icon name="mic" size={16} stroke={1.9} /> {t('params.mic')}
        </button>
      {/if}
      {#if own}
        <button class="pill" onclick={() => (ownOpen = true)} title={t('blocked.open_title')}>
          <Icon name="sliders" size={16} stroke={1.9} /> {editorWord(own)}
        </button>
      {/if}
      <button class="pill switch" class:on={blk.on} role="switch" aria-checked={blk.on} onclick={() => studio.toggle(blk.slot)}>
        <Icon name="power" size={16} stroke={2.2} /> {blk.on ? t('params.on') : t('params.off')}
      </button>
      {#if studio.canClipboard}
        <button class="pill" disabled={blk.kind === 'missing'} onclick={() => studio.copyBlock(blk.slot)}>
          <Icon name="copy" size={16} stroke={1.9} /> {t('grid.clip_copy')}
        </button>
      {/if}
      <button class="round" onclick={() => studio.remove(blk.slot)} title={t('params.remove_title')}
              aria-label={t('common.remove')}>
        <Icon name="trash" size={16} stroke={1.9} />
      </button>
    </header>
    <div class="knobs" class:dimmed={!blk.on}>
      {#each studio.params as p (p.k)}
        {@const per = diff.params.get(paramKey(blk.slot, p.knob)) ?? null}
        <Knob param={p} color={blk.on ? m.color : 'var(--mid)'}
              onchange={(v) => studio.setParam(p.k, v)} onreset={() => studio.resetParam(p.k)}
              onhold={(h) => (studio.dragging = h)}
              onscene={studio.canEditScenes ? () => studio.sceneParam(blk.slot, p.k) : undefined}
              mod={meters.mods.get(paramKey(blk.slot, p.knob)) ?? null} scenes={per} {active}
              onfill={per ? () => studio.sceneFill(blk.slot, p.k) : undefined} />
      {:else}
        <p class="note">{t('params.reading')}</p>
      {/each}
    </div>
  {:else if joint}
    <header>
      <span class="badge joint"></span>
      <div class="what">
        <span class="menu">{t('preset.routing')}</span>
        <h2>{t(JOINT_NAME[joint])}</h2>
      </div>
    </header>
    <div class="knobs">
      {#each JOINTS[joint] as [k, name] (k)}
        <Knob param={jointParam(k, t(name))} color="var(--accent)" onchange={(v) => studio.joint(k, v)}
              onreset={() => studio.joint(k, jointParam(k, t(name)).default)} onhold={(h) => (studio.dragging = h)} />
      {/each}
      {#if jointRow >= 0}
        <div class="pick">
          <span class="pick-name">{t('params.on_row')}</span>
          <div class="choices" role="radiogroup" aria-label={t('params.on_row')}>
            {#each [0, 1] as row (row)}
              <button role="radio" aria-checked={jointRow === row} class:on={jointRow === row}
                      onclick={() => jointRowPick(row)}>{t('grid.row_n', { n: row + 1 })}</button>
            {/each}
          </div>
          <span class="pick-hint">{t('params.joint_hint')}</span>
        </div>
      {/if}
    </div>
  {:else if end && endRow}
    <header>
      <span class="badge end" class:out={end.out}></span>
      <div class="what">
        <span class="menu">{t('preset.routing')}</span>
        <h2>{t(end.out ? 'grid.end_out' : 'grid.end_in', { row: end.row + 1 })}</h2>
      </div>
    </header>
    <div class="knobs">
      <div class="pick">
        <span class="pick-name">{t(end.out ? 'params.dest' : 'params.source')}</span>
        <div class="choices" role="radiogroup" aria-label={t(end.out ? 'params.dest' : 'params.source')}>
          {#each endKinds as kind (kind)}
            <button role="radio" aria-checked={endKind === kind} class:on={endKind === kind}
                    onclick={() => endPick(kind)}>{endText(kind)}</button>
          {/each}
        </div>
        {#if !endParams.length}<span class="pick-hint">{t('params.end_note')}</span>{/if}
      </div>
      {#each endParams as p (p.k)}
        <Knob param={p} color="var(--accent)" onchange={(v) => studio.joint(p.k, v)}
              onreset={() => studio.joint(p.k, p.default)} onhold={(h) => (studio.dragging = h)} />
      {/each}
    </div>
  {:else if studio.selection?.kind === 'cell'}
    <p class="empty-note">{t('params.cell_note')}</p>
  {:else}
    <div class="empty-note">
      <p>{t('params.select_note')}</p>
      <p class="keys">{t('params.keys')}</p>
    </div>
  {/if}
</section>

{#if micOpen && hasMic}<MicEditor onclose={() => (micOpen = false)} />{/if}
{#if ownOpen && own}{#key blk?.slot}<BlockEditor editors={owns} onclose={() => (ownOpen = false)} />{/key}{/if}

<style>
  /* the selected thing's controls: a sunk panel under the chain, its knobs in cards */
  .panel {
    flex: none;
    height: 266px;               /* fixed: a knob row that scrolls must not resize the chain above */
    margin: 0 20px 12px;
    padding: 12px 20px 14px;
    border-radius: var(--r-lg);
    background: var(--sunk);
    display: flex;
    flex-direction: column;
    gap: 10px;
  }
  header { display: flex; align-items: center; gap: 10px; height: 34px; min-width: 0; }
  .tagchip {
    flex: none;
    height: 24px;
    padding: 0 9px;
    display: flex;
    align-items: center;
    border-radius: 12px;
    background: var(--dark, var(--accent-bg));
    color: var(--c);
    font: 700 13px/1 var(--f-display);
  }
  .tagchip.off { background: var(--raised); color: var(--mid); }
  h2 { margin: 0; min-width: 0; font: 600 26px/30px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .sub { flex: 0 9999 auto; min-width: 0; margin-left: 4px; font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .grow { flex: 1; }
  .pill, .round {
    flex: none;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 7px;
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--surface);
    color: var(--primary);
    font: 600 15px/1 var(--f-display);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .round { width: 32px; padding: 0; }
  .pill :global(svg), .round :global(svg) { color: var(--second); }
  .pill:hover:not(:disabled), .round:hover { background: var(--raised); }
  .round:hover :global(svg) { color: var(--error); }
  .pill:disabled { color: var(--faint); cursor: default; }
  /* on: filled in the menu's colour */
  .switch.on { background: var(--c); color: var(--on-fill); }
  .switch.on :global(svg) { color: var(--on-fill); }
  .switch.on:hover { background: var(--c); filter: brightness(1.1); }
  .badge.joint { flex: none; width: 18px; height: 18px; border-radius: 3px; transform: rotate(45deg); margin: 0 8px;
                 border: 2px solid var(--accent); background: var(--accent-bg); }
  .badge.end { flex: none; width: 20px; height: 20px; border-radius: 50%; margin: 0 7px; border: 2px solid var(--edge); }
  .badge.end.out { border-color: var(--second); }
  .what { display: flex; align-items: baseline; gap: 10px; min-width: 0; flex: 1; }
  .menu { order: 2; font-size: 14px; color: var(--quiet); }
  /* a choice among a few names beside the knobs: a row's source or destination, the row a diamond hangs on */
  .pick { display: flex; flex-direction: column; justify-content: center; gap: 10px; padding: 0 16px 0 4px; min-width: 0; }
  .pick-name { font-size: 14px; color: var(--second); }
  .pick-hint { font-size: 13px; color: var(--quiet); max-width: 300px; }
  .choices { display: flex; gap: 2px; height: 32px; padding: 3px; border-radius: 16px; background: var(--surface); width: max-content; }
  .choices button {
    height: 26px;
    padding: 0 14px;
    border-radius: 13px;
    font: 600 15px var(--f-display);
    color: var(--second);
    white-space: nowrap;
  }
  .choices button:hover:not(.on) { background: var(--raised); color: var(--primary); }
  .choices button.on { background: var(--picked); color: var(--primary); }
  .inscenes { display: flex; gap: 3px; }
  .inscenes i {
    font: 600 12px/22px var(--f-display); font-style: normal; padding: 0 6px; border-radius: 11px;
    color: var(--quiet); background: var(--surface);
  }
  .inscenes i.lit { color: var(--c); background: var(--dark, var(--surface)); }
  .inscenes i.cur { box-shadow: inset 0 0 0 1.5px var(--primary); }
  .knobs {
    flex: 1;
    min-height: 0;
    display: flex;
    align-items: stretch;
    gap: 10px;
    overflow-x: auto;
    overflow-y: hidden;
  }
  .knobs.dimmed { opacity: 0.85; }
  .note { color: var(--second); margin: auto 6px; }
  .empty-note {
    margin: auto;
    text-align: center;
    color: var(--second);
    font-size: 15px;
  }
  .empty-note p { margin: 4px 0; }
  .keys { font-size: 13px; color: var(--quiet); }
</style>