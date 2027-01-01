<script lang="ts">
  // What each block of the chain does to the level, all of them at once, to see which one to turn: the pedal's
  // Levels screen (src/ui/screens/scr_levels.c, docs/levels.md) under the chain, in the place of the selected
  // block's knobs while the Levels switch of the preset bar is on.
  //
  // One column per step of the chain in the order the signal passes them: the blocks, MIX where two rows meet,
  // OUT (the outputs: the rows' levels and pans, the preset's volume). A bar from the 0 dB line: up = the step
  // adds level, down = it takes level away, its height the dB on the pedal's scale (12, 18 or 24 dB; a bar past
  // it is cut by a notch) and the number at its end. A change under 0.5 dB is a grey dash, a block that is off
  // only its tag, greyed. The reading is the pedal's: the mean of the last 3 s played, held while nothing is.
  //
  // A click on a column selects that block in the chain too (and the other way round). Beside the chart, what
  // sets the level there: the selected block's level knob (a merge: its Mix) and the preset's volume.
  import Icon from './Icon.svelte';
  import Knob from './Knob.svelte';
  import { menuInfo } from '../lib/menus';
  import { dbText, levelKnob, levels, small, volumeDb, type LevelsCol } from '../lib/levels.svelte';
  import { studio } from '../lib/store.svelte';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import type { Param } from '../lib/types';

  const LABEL = 17;                    // the room a bar's number takes past its end

  const rig = $derived(studio.rig);
  const lv = $derived(levels.current);
  const cols = $derived(lv?.cols ?? []);
  const phase = $derived(levels.state);
  const full = $derived(lv?.scale || 12);
  const blockOf = (slot: number) => rig?.blocks.find((b) => b.slot === slot) ?? null;

  // ---------------------------------------------------------------- the selection: the chain's own
  let outPicked = $state(true);        // nothing selected in the chain: the outputs' column
  const sel = $derived.by(() => {
    const s = studio.selection;
    if (s?.kind === 'block') return cols.findIndex((c) => c.kind === 0 && c.slot === s.slot);
    if (s?.kind === 'joint' && (s.which === 'merge' || s.which === 'merge3'))
      return cols.findIndex((c) => c.kind === 1 && c.third === (s.which === 'merge3'));
    return outPicked ? cols.findIndex((c) => c.kind === 2) : -1;
  });
  function pick(i: number) {
    const c = cols[i];
    if (!c) return;
    outPicked = c.kind === 2;
    if (c.kind === 0) void studio.select({ kind: 'block', slot: c.slot });
    else if (c.kind === 1) void studio.select({ kind: 'joint', which: c.third ? 'merge3' : 'merge' });
    else void studio.select(null);
  }
  function key(e: KeyboardEvent, i: number) {
    const d = e.key === 'ArrowLeft' ? -1 : e.key === 'ArrowRight' ? 1 : 0;
    if (!d || !cols.length) return;
    e.preventDefault();
    const n = (i + d + cols.length) % cols.length;
    pick(n);
    (e.currentTarget as HTMLElement).parentElement?.querySelectorAll<HTMLElement>('button.col')[n]?.focus();
  }

  // ---------------------------------------------------------------- texts
  const tagOf = (c: LevelsCol) => (c.kind === 0 ? menuInfo(blockOf(c.slot)?.menu ?? -1).tag : c.kind === 1 ? 'MIX' : 'OUT');
  const nameOf = (c: LevelsCol) =>
    c.kind === 0 ? blockOf(c.slot)?.name ?? '' : t(c.kind === 1 ? 'grid.merge' : 'levels.outputs');
  const GROUPS: (MsgKey | null)[] = [null, 'grid.path_a', 'grid.path_b', 'levels.left', 'levels.right'];
  const groupText = (g: number) => (g >= 5 ? t('grid.row_n', { n: g - 4 }) : GROUPS[g] ? t(GROUPS[g]!) : '');
  const read = (c: LevelsCol) => phase !== 0 && c.on && c.db != null;
  function changeText(c: LevelsCol) {
    if (!c.on) return t('params.off');
    return read(c) ? `${dbText(c.db!, true)} dB` : '–';
  }
  /** a column in words: its name, what it does, the levels either side of it */
  function about(c: LevelsCol) {
    const head = `${nameOf(c)}: ${changeText(c)}`;
    if (!c.on || phase === 0) return head;
    if (c.db == null || c.in_db == null) return `${nameOf(c)}: ${t('levels.none')}`;
    return `${head} (${t('levels.reads', { in: dbText(c.in_db), out: dbText(c.in_db + c.db) })})`;
  }
  const total = $derived(
    !lv || phase === 0 || lv.in_db == null || lv.preset_db == null ? t('levels.no_signal')
      : `${phase === 2 ? `${t('levels.held')} · ` : ''}${t('levels.total', { in: dbText(lv.in_db), out: dbText(lv.preset_db) })}`);

  // the column the header tells about: the selected one (pointing at another gives its own in a tooltip)
  const shown = $derived(cols[sel] ?? null);
  const shownBlock = $derived(shown?.kind === 0 ? blockOf(shown.slot) : null);
  const shownMenu = $derived(shownBlock ? menuInfo(shownBlock.menu) : null);
  // before a drive, an amp or a capture on its path, a change is more drive than volume
  const selCol = $derived(cols[sel] ?? null);
  const before = $derived(selCol && selCol.kind === 0 && selCol.on && selCol.drive >= 0 ? blockOf(selCol.drive) : null);

  // ---------------------------------------------------------------- geometry
  let plotH = $state(0);
  const half = $derived(Math.max(10, plotH / 2 - LABEL));
  /** a bar: its height in px, cut at the scale's end */
  const barH = (db: number) => Math.max(3, Math.min(half, Math.round((Math.abs(db) * half) / full)));
  /** the columns two paths (two outputs, a row of its own) hold: runs of the same group, for the names under them */
  const runs = $derived.by(() => {
    const out: { group: number; n: number }[] = [];
    for (const c of cols) {
      if (out.length && out[out.length - 1].group === c.group) out[out.length - 1].n++;
      else out.push({ group: c.group, n: 1 });
    }
    return out;
  });
  const grouped = $derived(cols.some((c) => c.group !== 0));

  // ---------------------------------------------------------------- what sets the level
  const selBlock = $derived(selCol?.kind === 0 ? blockOf(selCol.slot) : null);
  const selMenu = $derived(selBlock ? menuInfo(selBlock.menu) : null);
  const knob = $derived(selBlock && studio.selectedBlock?.slot === selBlock.slot ? levelKnob(studio.params) : null);
  const reading = $derived(!!selBlock && !studio.params.length);
  const plain = (k: number, name: string, value: number, def: number, text: string): Param =>
    ({ k, knob: k, synced: false, scene: false, min: 0, max: 100, step: 1, default: def, value, name, text, options: [] });
  const mixK = $derived(selCol?.kind === 1 ? (selCol.third ? 9 : 3) : -1);
  const mix = $derived.by(() => {
    if (mixK < 0 || !rig) return null;
    const v = (mixK < 6 ? rig.route.joints[mixK] : rig.lanes?.joint3[mixK - 6]) ?? 50;
    return plain(mixK, t('params.mix'), v, 50, `${v}%`);
  });
  const volume = $derived.by(() => {
    const v = rig?.volume ?? 50, db = volumeDb(v);
    return plain(-1, t('levels.preset_vol'), v, 50, db == null ? t('params.off') : `${v} · ${dbText(db, true)} dB`);
  });
</script>

<section class="panel" style:--c={selMenu?.color ?? 'var(--accent)'} style:--dark={selMenu?.dark}>
  <header>
    <span class="mark"><Icon name="levels" size={18} stroke={2} /></span>
    <h2>{t('levels.title')}</h2>
    <span class={['total', { quiet: phase !== 1 }]}>{total}</span>
    <span class="grow"></span>
    {#if shown}
      {#if shownMenu}<span class={['tagchip', { off: !shown.on }]} style:--c={shownMenu.color} style:--dark={shownMenu.dark}>{shownMenu.tag}</span>{/if}
      <span class="who" title={nameOf(shown)}>{nameOf(shown)}</span>
      <span class={['change', { quiet: phase !== 1 || !read(shown) }]}>{changeText(shown)}</span>
    {/if}
    {#if selBlock}
      <button class={['pill switch', { on: selBlock.on }]} role="switch" aria-checked={selBlock.on}
              onclick={() => studio.toggle(selBlock.slot)}>
        <Icon name="power" size={16} stroke={2.2} /> {selBlock.on ? t('params.on') : t('params.off')}
      </button>
    {/if}
  </header>

  <div class="body">
    <div class={['chart', { held: phase === 2 }]} role="group" aria-label={t('levels.chart_aria')}>
      <div class="legend">
        <span><i class="adds"></i>{t('levels.adds')}</span>
        <span><i class="takes"></i>{t('levels.takes')}</span>
        {#if before}<span class="before">{t('levels.before', { name: before.name })}</span>{/if}
      </div>
      <div class="plot" bind:clientHeight={plotH}>
        <!-- the scale: 0 in the middle, the full and the half way lines, their numbers at the right -->
        {#each [1, 0.5, 0, -0.5, -1] as m (m)}
          <i class={['line', { zero: m === 0 }]} style:top="{plotH / 2 - m * half}px"></i>
          {#if m === 1 || m === 0 || m === -1}
            <span class="tick" style:top="{plotH / 2 - m * half}px">{m ? dbText(m * full, true).replace('.0', '') : '0'}</span>
          {/if}
        {/each}
        <div class="cols">
          {#each cols as c, i (i)}
            {const r = $derived(read(c))}
            <button class={['col', { sel: i === sel, off: !c.on }]} aria-pressed={i === sel} aria-label={about(c)}
                    title={about(c)} onclick={() => pick(i)} onkeydown={(e) => key(e, i)}>
              {#if r && small(c.db!)}
                <i class="dash" style:top="{plotH / 2 - 1}px"></i>
              {:else if r}
                {const h = $derived(barH(c.db!))}
                {const up = $derived(c.db! > 0)}
                <i class={['bar', { up, cut: Math.abs(c.db!) > full }]}
                   style:top="{up ? plotH / 2 - h : plotH / 2 + 1}px" style:height="{h}px"></i>
                <span class="num" style:top="{up ? plotH / 2 - h - LABEL + 1 : plotH / 2 + h + 3}px">{dbText(c.db!, true)}</span>
              {/if}
            </button>
          {/each}
        </div>
        {#if phase === 0}<p class="play">{t('levels.play')}</p>{/if}
      </div>
      <div class="tags" aria-hidden="true">
        {#each cols as c, i (i)}
          <span class={{ sel: i === sel, off: !c.on }}>{tagOf(c)}</span>
        {/each}
      </div>
      {#if grouped}
        <div class="groups" aria-hidden="true">
          {#each runs as run, i (i)}
            <span style:flex-grow={run.n} class={{ named: run.group !== 0 }}>{#if run.group}<b>{groupText(run.group)}</b>{/if}</span>
          {/each}
        </div>
      {/if}
    </div>

    <div class="side">
      {#if knob && selBlock}
        <Knob param={knob} color={selBlock.on ? selMenu?.color ?? 'var(--accent)' : 'var(--mid)'}
              onchange={(v) => studio.setParam(knob.k, v)} onreset={() => studio.resetParam(knob.k)}
              onhold={(h) => (studio.dragging = h)} />
      {:else if mix}
        <Knob param={mix} color="var(--accent)" onchange={(v) => studio.joint(mix.k, v)}
              onreset={() => studio.joint(mix.k, 50)} onhold={(h) => (studio.dragging = h)} />
      {:else}
        <p class="none">{reading ? t('params.reading') : selBlock ? t('levels.no_knob') : t('levels.out_note')}</p>
      {/if}
      <Knob param={volume} color="var(--accent)" onchange={(v) => studio.setVolume(v)}
            onreset={() => studio.setVolume(50)} onhold={(h) => (studio.dragging = h)} />
    </div>
  </div>
</section>

<style>
  /* the panel under the chain, the size of the knobs' panel it stands in for (ParamPanel.svelte) */
  .panel {
    flex: none;
    height: 284px;
    margin: 0 20px 12px;
    padding: 16px 20px 18px;
    border-radius: var(--r-lg);
    background: var(--sunk);
    display: flex;
    flex-direction: column;
    gap: 14px;
    /* orange adds, blue takes away: a pair that stays apart without red and green (the pedal's, a step darker
       where the validator asked: dataviz, lightness band) */
    --adds: #e67f33;
    --takes: #5b9bf0;
  }
  :global(:root[data-theme='light']) .panel { --adds: #c2570a; --takes: #2468c2; }
  header { display: flex; align-items: center; gap: 10px; height: 34px; min-width: 0; }
  .mark { flex: none; display: grid; place-items: center; width: 28px; height: 28px; border-radius: 14px;
          background: var(--surface); color: var(--second); }
  h2 { margin: 0; flex: none; font: 600 26px/30px var(--f-display); }
  .total { flex: none; margin-left: 6px; font: 500 15px/1 var(--f-display); color: var(--primary); font-variant-numeric: tabular-nums; white-space: nowrap; }
  .total.quiet, .change.quiet { color: var(--second); }
  .grow { flex: 1; }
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
  .who { min-width: 0; font: 600 17px/1 var(--f-display); color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .change { flex: none; min-width: 78px; text-align: right; font: 600 17px/1 var(--f-display); font-variant-numeric: tabular-nums; white-space: nowrap; }
  .pill {
    flex: none;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 7px;
    height: 32px;
    margin-left: 6px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--surface);
    color: var(--primary);
    font: 600 15px/1 var(--f-display);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover { background: var(--raised); }
  .switch.on { background: var(--c); color: var(--on-fill); }
  .switch.on :global(svg) { color: var(--on-fill); }
  .switch.on:hover { background: var(--c); filter: brightness(1.1); }

  .body { flex: 1; min-height: 0; display: flex; gap: 14px; }
  .chart { flex: 1; min-width: 0; display: flex; flex-direction: column; padding-right: 34px; }
  .legend { flex: none; display: flex; align-items: center; gap: 16px; height: 18px; font: 500 13px/1 var(--f-display); color: var(--second); white-space: nowrap; }
  .legend span { display: flex; align-items: center; gap: 6px; }
  .legend i { width: 9px; height: 9px; border-radius: 2px; }
  .legend .adds { background: var(--adds); }
  .legend .takes { background: var(--takes); }
  .legend .before { margin-left: auto; min-width: 0; color: var(--primary); overflow: hidden; text-overflow: ellipsis; display: block; }

  .plot { position: relative; flex: 1; min-height: 0; }
  .line { position: absolute; left: 0; right: 0; height: 0; border-top: 1px dotted var(--raised); }
  .line.zero { border-top: 1px solid var(--edge); }
  .tick { position: absolute; left: 100%; width: 32px; margin-top: -7px; text-align: right; font: 500 12px/14px var(--f-display); color: var(--quiet); font-variant-numeric: tabular-nums; }
  .cols { position: absolute; inset: 0; display: flex; }
  .col { position: relative; flex: 1 1 0; min-width: 0; height: 100%; padding: 0; border-radius: 8px; transition: background 0.15s; }
  .col:hover { background: color-mix(in srgb, var(--surface) 70%, transparent); }
  .col.sel { background: var(--surface); }
  .col:focus-visible { outline: 1.5px solid var(--edge); outline-offset: -1.5px; }
  .bar, .dash { position: absolute; left: 50%; width: min(34px, calc(100% - 14px)); transform: translateX(-50%); }
  .bar { background: var(--takes); border-radius: 0 0 4px 4px; transition: top 0.2s var(--ease-out), height 0.2s var(--ease-out), opacity 0.2s; }
  .bar.up { background: var(--adds); border-radius: 4px 4px 0 0; }
  /* more than the scale holds: a notch near the bar's end */
  .bar.cut::after { content: ''; position: absolute; left: 0; right: 0; bottom: 5px; height: 2px; background: var(--sunk); }
  .bar.cut.up::after { bottom: auto; top: 5px; }
  .col.sel .bar.cut::after { background: var(--surface); }
  .dash { height: 3px; border-radius: 1.5px; background: var(--mid); }
  .num { position: absolute; left: -6px; right: -6px; text-align: center; font: 600 13px/14px var(--f-display); color: var(--primary);
         font-variant-numeric: tabular-nums; white-space: nowrap; pointer-events: none; transition: top 0.2s var(--ease-out), opacity 0.2s; }
  /* held: the last reading stays, dimmed */
  .held .bar { opacity: 0.4; }
  .held .dash { opacity: 0.5; }
  .held .num { color: var(--second); }
  .play { position: absolute; inset: 0; margin: 0; display: grid; place-items: center; padding-bottom: 46px; font-size: 15px; color: var(--second); pointer-events: none; }

  .tags, .groups { flex: none; display: flex; }
  .tags { height: 22px; }
  .tags span { flex: 1 1 0; min-width: 0; text-align: center; font: 600 12px/22px var(--f-display); letter-spacing: 0.02em; color: var(--second); overflow: hidden; white-space: nowrap; }
  .tags span.sel { color: var(--primary); }
  .tags span.off { color: var(--faint); }
  .groups { height: 16px; }
  .groups span { flex: 0 1 0; min-width: 0; display: flex; align-items: center; gap: 6px; padding: 0 4px; }
  .groups span.named::before, .groups span.named::after { content: ''; flex: 1; height: 1px; background: var(--edge); }
  .groups b { flex: none; font: 500 12px/16px var(--f-display); color: var(--second); white-space: nowrap; }

  .side { flex: none; display: flex; gap: 10px; width: 300px; }
  .side :global(.knob) { max-width: none; }
  .none { flex: 1 1 0; min-width: 106px; margin: 0; padding: 12px; border-radius: 12px; background: var(--surface);
          display: grid; place-items: center; text-align: center; font-size: 14px; line-height: 1.4; color: var(--second); }
  @media (prefers-reduced-motion: reduce) { .bar, .num { transition: none; } }
</style>
