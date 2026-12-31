<!--
  The 20 user IR slots as the pedal's flash holds them: each with its response drawn from its own samples (waveod
  reads the flash for the PC, so this is what really plays), and a .wav going into one after a look at what the
  pedal keeps of it (1024 samples at 44.1 kHz) and at what the slot loses.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import T3kSheet from './T3kSheet.svelte';
  import t3kMark from '../assets/tone3000/t3k-mark.svg';
  import { irs } from '../lib/irs.svelte';
  import { t3k } from '../lib/t3k.svelte';
  import type { IrFile } from '../lib/types';
  import { curvePath, response, topOf } from '../lib/irmath';
  import { num, t, tn } from '../lib/i18n.svelte';

  $effect(() => { untrack(() => void irs.enter()); });

  const slots = $derived(irs.slots);
  const s = $derived(irs.slot);
  const d = $derived(irs.draft);
  const used = $derived(slots ? slots.filter((x) => x.used).length : 0);
  const curves = $derived(slots ? slots.map((x) => (x.samples ? response(x.samples, 96) : null)) : []);
  const big = $derived(s?.samples ? response(s.samples) : null);
  const fresh = $derived(d ? response(d.file.samples) : null);
  const old = $derived(d && slots?.[d.slot]?.samples ? response(slots[d.slot].samples!) : null);
  const bigTop = $derived(big ? topOf(big) : 0);
  const sheetTop = $derived(fresh ? Math.max(topOf(fresh), old ? topOf(old) : -999) : 0);
  const pct = (v: number) => `${num(v * 100, v > 0.999 ? 0 : 1)}%`;

  /** the impulse itself, the first 300 samples (6.8 ms), as a line */
  function wave(x: number[], w: number, h: number) {
    const n = 300, peak = Math.max(...x.slice(0, n).map(Math.abs), 1e-9);
    return x.slice(0, n).map((v, i) => `${i ? 'L' : 'M'}${((i / (n - 1)) * w).toFixed(1)},${(h / 2 - (v / peak) * (h / 2 - 2)).toFixed(1)}`).join('');
  }

  let draftName = $state('');
  function startRename() {
    if (!s) return;
    draftName = s.name;
    irs.renaming = true;
  }
  function take(node: HTMLInputElement) { node.focus(); node.select(); }
  function renameKey(e: KeyboardEvent) {
    if (e.key === 'Enter') void irs.rename(draftName);
    else if (e.key === 'Escape') { e.stopPropagation(); irs.renaming = false; }
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'F2' && !d && s?.used) { e.preventDefault(); startRename(); }
  }
  function sheetKey(e: KeyboardEvent) {
    if (e.key === 'Escape' && d && !d.busy) { e.stopPropagation(); irs.draft = null; }
  }
</script>

<svelte:window onkeydown={key} />

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>IRs</h1>
      <span class="sub">{t('irs.sub')}</span>
    </div>
    {#if slots}<span class="count">{t('irs.count', { n: used })}</span>{/if}
  </header>

  {#if !slots}
    <p class="note">{t('irs.loading')}</p>
  {:else}
    <div class="body">
      <div class="slots" role="listbox" aria-label={t('irs.slots_aria')}>
        {#each slots as x, i (x.slot)}
          <button role="option" aria-selected={x.slot === irs.picked} class="slot" class:empty={!x.used}
                  class:picked={x.slot === irs.picked} onclick={() => { irs.picked = x.slot; irs.renaming = false; }}
                  ondblclick={() => { irs.picked = x.slot; void irs.choose(); }}>
            <span class="num">{x.slot + 1}</span>
            <span class="nm">{x.used ? x.name : t('irs.empty')}</span>
            {#if curves[i]}
              {@const c = curves[i]!}
              <svg class="spark" viewBox="0 0 120 26" preserveAspectRatio="none" aria-hidden="true">
                <path d={curvePath(c, 120, 26, topOf(c), 36)} />
              </svg>
            {/if}
          </button>
        {/each}
      </div>

      {#if s}
        <section class="detail" class:empty={!s.used} aria-label="IR {s.slot + 1}">
          <div class="headrow">
            <div class="who">
              <span class="label">IR {s.slot + 1}</span>
              {#if irs.renaming}
                <input class="rename" bind:value={draftName} maxlength="16" spellcheck="false" use:take onkeydown={renameKey}
                       onblur={() => (irs.renaming = false)} aria-label={t('irs.name_aria')} />
                <p class="hint">{t('irs.rename_hint')}</p>
              {:else}
                <h2>{s.used ? s.name : t('irs.empty_title')}</h2>
              {/if}
            </div>
            {#if s.used && !irs.renaming}<button class="pill" onclick={startRename} title="F2"><Icon name="pencil" size={15} stroke={2} /> {t('irs.rename')}</button>{/if}
          </div>
          {#if big && s.samples}
            <div class="graph">
              <svg viewBox="0 0 1000 220" preserveAspectRatio="none" role="img" aria-label={t('irs.response_aria')}>
                {#each [100, 1000, 10000] as f (f)}<line x1={(Math.log10(f / 20) / 3) * 1000} x2={(Math.log10(f / 20) / 3) * 1000} y1="0" y2="220" />{/each}
                {#each [1, 2, 3, 4, 5, 6, 7] as k (k)}<line x1="0" x2="1000" y1={(k * 220) / 8} y2={(k * 220) / 8} />{/each}
                <path class="curve" d={curvePath(big, 1000, 220, bigTop)} />
              </svg>
              <div class="axis"><span style:left="22.6%">100 Hz</span><span style:left="56%">1 kHz</span><span style:left="89.3%">10 kHz</span>
                <span class="db">{bigTop} dB</span><span class="db low">{bigTop - 48} dB</span></div>
            </div>
            <div class="imp">
              <span>{t('irs.impulse', { ms: num(6.8, 1) })}</span>
              <svg viewBox="0 0 600 60" preserveAspectRatio="none" aria-hidden="true"><path d={wave(s.samples, 600, 60)} /></svg>
            </div>
            <p class="hint">{t('irs.hint_used')}</p>
          {:else}
            <p class="hint">{t('irs.hint_empty')}</p>
          {/if}
          <div class="acts">
            <button class={s.used ? 'warn' : 'primary'} onclick={() => irs.choose()}>
              <Icon name="upload" size={16} stroke={2.1} /> {s.used ? t('irs.replace_wav') : t('irs.write_wav')}
            </button>
            <button onclick={() => t3k.begin('ir', (f) => irs.offer(f as IrFile))}>
              <img class="t3k" src={t3kMark} alt="" /> {t('t3k.browse')}
            </button>
          </div>
        </section>
      {/if}
    </div>
  {/if}
</div>

{#if d && fresh}
  {@const was = slots?.[d.slot]}
  <div class="veil" role="presentation" onclick={() => !d.busy && (irs.draft = null)}></div>
  <div class="sheet" role="dialog" aria-modal="true" aria-labelledby="ir-title" tabindex="-1" onkeydown={sheetKey}>
    <h3 id="ir-title">{t('irs.confirm_title', { n: d.slot + 1 })}</h3>
    <p class="file"><Icon name="file" size={15} stroke={2} /> {d.file.file} · {d.file.fmt} {d.file.bits} bits · {num(d.file.rate / 1000, 1)} kHz
      · {d.file.channels === 1 ? t('irs.mono') : t('irs.channels', { n: d.file.channels })} · {num(d.file.ms, 1)} ms</p>
    {#if d.file.source}
      {@const src = d.file.source}
      <p class="source"><img src={t3kMark} alt="TONE3000" />
        <button onclick={() => t3k.open(src.url)}>{t('t3k.source', { title: src.title, creator: src.creator })}</button>
        {#if src.license}<span>· {src.license.toUpperCase()}</span>{/if}</p>
    {/if}
    <div class="graph small">
      <svg viewBox="0 0 1000 160" preserveAspectRatio="none" role="img" aria-label={t('irs.compare_aria')}>
        {#each [100, 1000, 10000] as f (f)}<line x1={(Math.log10(f / 20) / 3) * 1000} x2={(Math.log10(f / 20) / 3) * 1000} y1="0" y2="160" />{/each}
        {#if old}<path class="was" d={curvePath(old, 1000, 160, sheetTop)} />{/if}
        <path class="curve" d={curvePath(fresh, 1000, 160, sheetTop)} />
      </svg>
      <div class="legend"><span class="k new"></span>{t('irs.legend_new')}{#if old}<span class="k old"></span>{t('irs.legend_old')}{/if}</div>
    </div>
    <dl class="facts">
      <div><dt>{t('irs.kept')}</dt><dd>{t('irs.kept_energy', { pct: pct(d.file.kept) })}</dd></div>
      <div><dt>{t('irs.conversion')}</dt><dd>{[d.file.resampled ? t('irs.resampled', { rate: num(d.file.rate / 1000, 1) }) : '', d.file.cut ? t('irs.cut') : '',
                                   ].filter(Boolean).join(', ') || t('irs.none')}</dd></div>
      <div><dt>{t('irs.peak')}</dt><dd>{num(d.file.peak_db, 1)} dBFS{d.file.normalized ? ` · ${d.file.gain_db >= 0 ? '+' : ''}${num(d.file.gain_db, 1)} dB` : ''}</dd></div>
    </dl>
    <div class="seg" role="radiogroup" aria-label={t('irs.level_aria')}>
      <button role="radio" aria-checked={!d.normalize} class:on={!d.normalize} onclick={() => irs.normalize(false)}>{t('irs.level_file')}</button>
      <button role="radio" aria-checked={d.normalize} class:on={d.normalize} onclick={() => irs.normalize(true)}>{t('irs.level_match')}</button>
    </div>
    {#if d.file.clipped}<p class="lost">{tn('irs.clipped', d.file.clipped)}</p>{/if}
    <div class="where">
      <label class="name"><span>{t('nam.slot_label')}</span>
        <select bind:value={d.slot} disabled={d.busy}>
          {#each slots ?? [] as x (x.slot)}<option value={x.slot}>{x.slot + 1} · {x.used ? x.name : t('irs.empty')}</option>{/each}
        </select>
      </label>
      <label class="name"><span>{t('irs.name_label')}</span>
        <input bind:value={d.name} maxlength="16" spellcheck="false" use:take />
      </label>
    </div>
    <p class="lost" class:safe={!was?.used}>
      {#if !was?.used}{t('irs.slot_empty')}
      {:else}{t('irs.replaces_before', { n: d.slot + 1 })} <b>{was.name}</b>. {t('irs.replaces_after')}{/if}
    </p>
    <footer>
      <button onclick={() => (irs.draft = null)} disabled={d.busy}>{t('common.cancel')}</button>
      <button class={was?.used ? 'danger' : 'primary'} disabled={d.busy || !d.name.trim()} onclick={() => irs.write()}>
        {d.busy ? t('common.writing') : was?.used ? t('irs.replace_in', { n: d.slot + 1 }) : t('irs.write_to', { n: d.slot + 1 })}</button>
    </footer>
  </div>
{/if}

{#if t3k.st && t3k.kind === 'ir'}<T3kSheet />{/if}

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 12px; padding: 8px 20px 14px; }
  .title { display: flex; align-items: baseline; gap: 14px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .count { font-size: 14px; color: var(--second); white-space: nowrap; }
  .note { margin: 24px; color: var(--second); }
  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }

  /* the slots: two columns; a used one's number in amber and its response at the right, empty ones sunk */
  .slots {
    flex: none; width: 400px; display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px;
    align-content: start; overflow-y: auto;
  }
  .slot {
    display: grid; grid-template-columns: 26px minmax(0, 1fr) 48px; column-gap: 8px; align-items: center;
    height: 56px; padding: 0 12px 0 14px; border-radius: 12px; background: var(--surface); text-align: left;
    transition: background 0.15s, box-shadow 0.15s;
  }
  .slot:hover { background: var(--deep); }
  .slot.picked { box-shadow: inset 0 0 0 2px var(--primary); }
  .slot.empty { background: var(--sunk); }
  .slot.empty:hover { background: var(--surface); }
  .slot.empty.picked { box-shadow: inset 0 0 0 2px var(--mid); }
  .num { font: 700 17px var(--f-display); color: var(--accent); }
  .empty .num { color: var(--faint); font-size: 15px; }
  .nm { font: 600 16px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .empty .nm { color: var(--faint); font-weight: 500; font-size: 15px; grid-column: 2 / 4; }
  .spark { width: 48px; height: 20px; }
  .spark path { fill: none; stroke: var(--accent); stroke-width: 1.5; vector-effect: non-scaling-stroke; }

  .detail {
    flex: 1; min-width: 0; overflow-y: auto; display: flex; flex-direction: column; padding: 20px 24px 24px;
    border-radius: 16px; background: var(--sunk);
  }
  .headrow { display: flex; align-items: flex-start; gap: 12px; margin-bottom: 16px; }
  .who { flex: 1; min-width: 0; }
  .label { font: 700 15px var(--f-display); color: var(--accent); }
  h2 { margin: 2px 0 0; font: 600 32px/36px var(--f-display); overflow-wrap: anywhere; }
  .empty h2 { color: var(--faint); }
  .rename {
    display: block; width: min(420px, 100%); height: 40px; margin: 4px 0 4px; padding: 0 12px; border-radius: 10px;
    background: var(--deep); border: 0; box-shadow: inset 0 0 0 1.5px var(--accent); outline: none;
    font: 600 24px var(--f-display); user-select: text;
  }
  .graph { position: relative; }
  .detail .graph { padding: 16px 20px 6px; border-radius: 12px; background: var(--bg); }
  .graph svg { display: block; width: 100%; height: 220px; }
  .graph.small svg { height: 160px; border-radius: 10px; background: var(--sunk); }
  .graph line { stroke: var(--surface); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .graph .curve { fill: none; stroke: var(--accent); stroke-width: 2.5; vector-effect: non-scaling-stroke; }
  .graph .was { fill: none; stroke: var(--second); stroke-width: 1.5; stroke-dasharray: 5 4; vector-effect: non-scaling-stroke; }
  .axis { position: relative; height: 20px; font-size: 13px; color: var(--quiet); }
  .axis span { position: absolute; top: 4px; transform: translateX(-50%); white-space: nowrap; }
  .axis .db { right: 0; left: auto !important; transform: none; top: -220px; padding: 2px 4px; }
  .axis .db.low { top: -22px; }
  .legend { display: flex; align-items: center; gap: 6px; margin: 8px 0 2px; font-size: 13px; color: var(--second); }
  .k { width: 18px; height: 0; border-top: 2.5px solid var(--accent); margin-left: 8px; }
  .k:first-child { margin-left: 0; }
  .k.old { border-top: 1.5px dashed var(--second); }
  .imp { display: flex; align-items: center; gap: 12px; margin: 12px 0 14px; }
  .imp span { flex: none; font-size: 13px; color: var(--quiet); }
  .imp svg { flex: 1; height: 56px; border-radius: 10px; background: var(--bg); }
  .imp path { fill: none; stroke: var(--second); stroke-width: 1.2; vector-effect: non-scaling-stroke; }
  .hint { margin: 0 0 16px; max-width: 680px; font-size: 15px; line-height: 1.45; color: var(--second); }
  .acts { display: flex; gap: 8px; flex-wrap: wrap; margin-top: auto; padding-top: 12px; }
  .acts button, .pill, .sheet footer button {
    display: flex; align-items: center; gap: 7px; height: 40px; padding: 0 18px; border-radius: 20px;
    background: var(--surface); font: 600 15px/1 var(--f-display); white-space: nowrap; transition: background 0.15s;
  }
  .pill { height: 32px; padding: 0 14px; flex: none; }
  .acts button :global(svg), .pill :global(svg) { color: var(--second); }
  .acts button:hover, .pill:hover { background: var(--raised); }
  .acts button .t3k { height: 13px; width: auto; }
  .acts .primary, .sheet .primary { background: var(--accent); color: var(--on-fill); }
  .acts .primary :global(svg) { color: var(--on-fill); }
  .acts .primary:hover:not(:disabled), .sheet .primary:hover:not(:disabled) { background: var(--accent-hover); }
  .acts .warn { background: var(--accent-bg); color: var(--accent); }
  .acts .warn :global(svg) { color: var(--accent); }
  .acts .warn:hover { background: var(--accent-low); }

  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 48%; transform: translate(-50%, -50%); width: min(640px, calc(100vw - 48px));
    max-height: calc(100vh - 40px); overflow-y: auto;
    padding: 22px 22px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  .sheet h3 { margin: 0 0 6px; font: 600 22px var(--f-display); }
  .file { display: flex; align-items: center; gap: 6px; flex-wrap: wrap; margin: 0 0 12px; font-size: 14px; color: var(--second); }
  .source { display: flex; align-items: center; gap: 6px; margin: -6px 0 12px; font-size: 14px; color: var(--second); }
  .source img { height: 11px; width: auto; }
  .source button { padding: 0; font: 600 14px var(--f-display); color: var(--primary); text-align: left; }
  .source button:hover { text-decoration: underline; }
  .facts { display: flex; gap: 28px; flex-wrap: wrap; margin: 12px 0 14px; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 16px var(--f-display); }
  .seg { display: flex; gap: 2px; height: 34px; padding: 3px; border-radius: 17px; background: var(--sunk); margin-bottom: 12px; }
  .seg button { flex: 1; border-radius: 14px; font: 600 15px var(--f-display); color: var(--second); transition: background 0.15s, color 0.15s; }
  .seg button:hover { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  .where { display: grid; grid-template-columns: 200px minmax(0, 1fr); gap: 12px; }
  .name { display: flex; flex-direction: column; gap: 6px; min-width: 0; margin-bottom: 12px; }
  .name span { font-size: 13px; color: var(--quiet); }
  .name input, .name select {
    height: 38px; padding: 0 12px; border-radius: 10px; background: var(--sunk); border: 0; outline: none;
    font: 600 17px var(--f-display); user-select: text;
  }
  .name select { color: var(--primary); }
  .name input:focus, .name select:focus { box-shadow: inset 0 0 0 1.5px var(--accent); }
  .lost { margin: 6px 0 16px; font-size: 15px; line-height: 1.45; color: var(--accent); }
  .lost.safe { color: var(--second); }
  .lost b { font-weight: 600; color: var(--primary); }
  .sheet footer { display: flex; justify-content: flex-end; gap: 8px; }
  .sheet footer button { height: 36px; padding: 0 16px; background: var(--raised); }
  .sheet footer button:not(.primary):not(.danger):hover:not(:disabled) { background: var(--picked); }
  .sheet footer button:disabled { opacity: 0.5; cursor: default; }
  .danger { background: var(--error) !important; color: var(--on-error); }
  .danger:hover:not(:disabled) { background: var(--error-hover) !important; }
  @media (max-width: 1240px) { .slots { width: 300px; grid-template-columns: 1fr; } }
</style>
