<!--
  Re-amping (lib/reamp.svelte.ts): a sound file looped into the pedal's chain over USB, over every screen above the
  status bar. The wave shows the file; a drag over it picks the part that loops, a click moves the playhead, a
  double click loops the whole file. The level is the file's gain on its way to the pedal (the pedal adds nothing:
  its USB channel 3 runs at unity), the meter what reaches the chain; below it, while the loop plays, what the chain
  gives back (Saída do preset: short-term LUFS and peak, waveod_studio/level.py).
-->
<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  import Icon from './Icon.svelte';
  import { reamp, RATE } from '../lib/reamp.svelte';
  import { t } from '../lib/i18n.svelte';

  const info = $derived(reamp.info);
  const st = $derived(reamp.st);
  const frames = $derived(info?.frames ?? 0);
  const whole = $derived(!!info && info.start === 0 && info.end === frames);
  let input = $state<HTMLInputElement>();
  let over = $state(false);

  const time = (n: number) => {
    const s = n / RATE, m = Math.floor(s / 60);
    return `${m}:${(s - m * 60).toFixed(1).padStart(4, '0')}`;
  };
  const dbText = (v: number) => `${v > 0 ? '+' : v < 0 ? '−' : ''}${Math.abs(v).toFixed(1)} dB`;
  const meter = $derived.by(() => {
    const v = st?.level ?? 0, db = v > 0 ? 20 * Math.log10(v) : -99;
    return { w: Math.max(0, Math.min(1, (db + 48) / 48)), clip: v >= 0.99, db };
  });

  // what comes back from the chain (recording 3 / 4): short-term loudness over a -48..0 LUFS bar
  const out = $derived(st?.out);
  const outW = $derived(out?.short == null ? 0 : Math.max(0, Math.min(1, (out.short + 48) / 48)));

  // ---------------------------------------------------------------- the wave: viewBox 0..W x -1..1
  const W = 800;
  const wave = $derived.by(() => {
    const ov = info?.overview ?? [];
    if (!ov.length) return '';
    const n = ov.length, x = (i: number) => ((i + 0.5) / n) * W;
    const top = ov.map(([, hi], i) => `${i ? 'L' : 'M'}${x(i).toFixed(1)},${(-Math.max(hi, 0.004)).toFixed(3)}`).join('');
    const bottom = ov.map(([lo], i) => [i, lo] as const).reverse()
      .map(([i, lo]) => `L${x(i).toFixed(1)},${(-Math.min(lo, -0.004)).toFixed(3)}`).join('');
    return top + bottom + 'Z';
  });
  const fx = (s: number) => (frames ? (s / frames) * W : 0);
  let svg = $state<SVGSVGElement>();
  let drag = $state<{ from: number; to: number; x0: number; moved: boolean } | null>(null);
  const sel = $derived(drag?.moved ? [Math.min(drag.from, drag.to), Math.max(drag.from, drag.to)] :
                       info ? [info.start, info.end] : [0, 0]);
  function sampleAt(e: PointerEvent) {
    const r = svg!.getBoundingClientRect();
    return Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)) * frames;
  }
  function down(e: PointerEvent) {
    if (e.button !== 0 || !frames) return;
    svg!.setPointerCapture(e.pointerId);
    const s = sampleAt(e);
    drag = { from: s, to: s, x0: e.clientX, moved: false };
  }
  function move(e: PointerEvent) {
    if (!drag) return;
    drag.to = sampleAt(e);
    if (Math.abs(e.clientX - drag.x0) > 4) drag.moved = true;
  }
  function up() {
    const d = drag;
    drag = null;
    if (!d) return;
    if (d.moved) void reamp.region(Math.min(d.from, d.to), Math.max(d.from, d.to));
    else void reamp.seek(d.from);
  }

  function pick(files: FileList | null | undefined) {
    const f = files?.[0];
    if (f) void reamp.load(f);
  }
  function drop(e: DragEvent) {
    e.preventDefault();
    over = false;
    pick(e.dataTransfer?.files);
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      reamp.open = false;
    }
  }
  function take(node: HTMLElement) { node.focus(); }
</script>

<div class={['panel', { over }]} role="dialog" aria-labelledby="reamp-title" tabindex="-1" onkeydown={key} {@attach fromAction(take)}
         ondragover={(e) => { e.preventDefault(); over = true; }} ondragleave={() => (over = false)} ondrop={drop}>
  <header>
    <h3 id="reamp-title"><span class="kicker">{t('reamp.kicker')}</span><span class={['name', { none: !info?.name }]} title={info?.name}>{info?.name || t('reamp.none')}</span></h3>
    <button class="ghost" onclick={() => input?.click()} disabled={reamp.loading !== null}>
      <Icon name="file" size={15} stroke={2} /> {t('reamp.open')}
    </button>
    <button class="close" onclick={() => (reamp.open = false)} aria-label={t('reamp.close')}>
      <Icon name="close" size={18} stroke={2.2} />
    </button>
    <input bind:this={input} type="file" hidden accept="audio/*,.wav,.mp3,.flac,.ogg,.m4a,.aif,.aiff"
           onchange={(e) => { pick(e.currentTarget.files); e.currentTarget.value = ''; }} />
  </header>

  {#if st && !st.available}
    <p class="warn">{t('reamp.unavailable')}</p>
  {/if}

  <div class="wavebox">
    {#if reamp.loading !== null}
      <div class="empty">{t('reamp.loading', { pct: Math.round(reamp.loading * 100) })}</div>
    {:else if !frames}
      <button class="empty drop" onclick={() => input?.click()}>{t('reamp.drop')}</button>
    {:else}
      <svg bind:this={svg} viewBox="0 -1 {W} 2" preserveAspectRatio="none" role="slider" tabindex="-1"
           aria-label={t('reamp.wave_aria')} aria-valuemin={0} aria-valuemax={frames} aria-valuenow={st?.pos ?? 0}
           onpointerdown={down} onpointermove={move} onpointerup={up} onpointercancel={() => (drag = null)}
           ondblclick={() => void reamp.region(0, frames)}>
        <rect x={fx(sel[0])} y="-1" width={Math.max(0, fx(sel[1]) - fx(sel[0]))} height="2" class="loop" />
        <path d={wave} class="wave" />
        {#if !whole || drag?.moved}
          <rect x="0" y="-1" width={fx(sel[0])} height="2" class="shade" />
          <rect x={fx(sel[1])} y="-1" width={Math.max(0, W - fx(sel[1]))} height="2" class="shade" />
        {/if}
        <line x1={fx(st?.pos ?? 0)} x2={fx(st?.pos ?? 0)} y1="-1" y2="1" class={['head', { on: st?.playing }]} />
      </svg>
    {/if}
  </div>
  {#if frames}
    <div class="times">
      <span>{time(st?.pos ?? 0)}</span>
      <span class="loopinfo">{whole ? t('reamp.loop_whole', { len: time(frames) })
                                   : t('reamp.loop_part', { from: time(info!.start), to: time(info!.end), len: time(frames) })}</span>
    </div>
  {/if}

  <div class="controls">
    <button class={['play', { on: st?.playing }]} disabled={!frames || reamp.loading !== null || !st?.available}
            onclick={() => void reamp.play()}>
      <Icon name={st?.playing ? 'stop' : 'play'} size={16} stroke={2.2} /> {st?.playing ? t('reamp.stop') : t('reamp.play')}
    </button>
    <label class="gain">
      <span class="n">{t('reamp.level')}</span>
      <b>{dbText(info?.gain_db ?? 0)}</b>
      <input type="range" min="-30" max="12" step="0.5" value={info?.gain_db ?? 0} disabled={!frames}
             style:--p="{(((info?.gain_db ?? 0) + 30) / 42) * 100}%"
             oninput={(e) => void reamp.gain(Number(e.currentTarget.value))}
             ondblclick={() => void reamp.gain(0)} />
    </label>
    <div class="meter" title={t('reamp.meter_title')}>
      <span class="n">{t('reamp.into_chain')}</span>
      <b class={{ clip: meter.clip }}>{st?.playing && meter.db > -99 ? `${meter.db.toFixed(1)} dBFS` : '—'}</b>
      <div class="bar"><i style:transform="scaleX({meter.w})" class={{ clip: meter.clip }}></i></div>
    </div>
  </div>
  {#if st?.playing && out}
    <div class="out" title={t('reamp.out_title')}>
      <span class="n">{t('reamp.out')}</span>
      {#if out.error}
        <span class="err">{out.error}</span>
      {:else}
        <div class="bar"><i style:transform="scaleX({outW})"></i></div>
        <b>{out.short === null ? '—' : `${out.short.toFixed(1)} LUFS`}</b>
        <span class="pk">{t('reamp.out_peak')} {out.peak === null ? '—' : `${out.peak.toFixed(1)} dBFS`}</span>
      {/if}
    </div>
  {/if}
  <p class="note">{t('reamp.hint')}</p>
</div>

<style>
  /* a floating sheet over the page, above the status bar */
  .panel {
    position: fixed; z-index: 55; right: 16px; bottom: 44px; width: min(620px, calc(100vw - 32px));
    padding: 18px 20px 18px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .panel:focus { outline: none; }
  .panel.over { outline: 2px solid var(--accent); outline-offset: -2px; }
  header { display: flex; align-items: center; gap: 8px; margin-bottom: 14px; }
  h3 { display: flex; align-items: center; gap: 10px; min-width: 0; margin: 0 auto 0 0; font: 600 22px/28px var(--f-display); color: var(--primary); }
  .kicker { flex: none; padding: 3px 10px; border-radius: 12px; background: var(--accent-bg); color: var(--accent); font: 600 13px/16px var(--f-display); }
  .name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .name.none { color: var(--quiet); }
  .ghost {
    display: flex; align-items: center; gap: 8px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--raised); font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap;
  }
  .ghost :global(svg) { color: var(--second); }
  .ghost:hover:not(:disabled) { background: var(--picked); }
  .ghost:disabled { opacity: 0.45; cursor: default; }
  .close { display: grid; place-items: center; width: 32px; height: 32px; border-radius: 16px; background: var(--raised); color: var(--second); }
  .close:hover { background: var(--picked); color: var(--primary); }
  .warn { margin: 0 0 12px; padding: 10px 14px; border-radius: 12px; background: var(--problem-bg); font: 500 14px/1.4 var(--f-display); color: var(--problem); }

  /* the sound in a black card */
  .wavebox { height: 96px; border-radius: 12px; background: var(--bg); overflow: hidden; }
  .wavebox svg { display: block; width: 100%; height: 100%; touch-action: none; cursor: crosshair; }
  .wave { fill: var(--second); }
  .loop { fill: var(--surface); }
  .shade { fill: var(--bg); opacity: 0.62; }
  .head { stroke: var(--quiet); stroke-width: 2; vector-effect: non-scaling-stroke; }
  .head.on { stroke: var(--accent); }
  .empty { display: grid; place-items: center; width: 100%; height: 100%; padding: 0 20px; font: 500 14px var(--f-display); color: var(--quiet); text-align: center; }
  .drop { border: 1.5px dashed var(--raised); border-radius: 12px; }
  .drop:hover { color: var(--primary); border-color: var(--edge); }
  .times { display: flex; justify-content: space-between; margin: 6px 2px 0; font: 500 13px var(--f-display); color: var(--second); }
  .loopinfo { color: var(--quiet); }

  /* Play, then the level and what reaches the chain as value cards */
  .controls { display: grid; grid-template-columns: auto minmax(0, 1fr) minmax(0, 1fr); gap: 12px; align-items: stretch; margin-top: 12px; }
  .play {
    display: flex; align-items: center; align-self: center; gap: 8px; height: 36px; padding: 0 18px; border-radius: 18px;
    background: var(--accent); color: var(--on-fill); font: 600 15px var(--f-display); white-space: nowrap;
  }
  .play:hover:not(:disabled) { background: var(--accent-hover); }
  .play.on { background: var(--raised); color: var(--primary); }
  .play.on:hover:not(:disabled) { background: var(--picked); }
  .play:disabled { opacity: 0.4; cursor: default; }
  .gain, .meter {
    display: grid; grid-template-columns: 1fr auto; gap: 2px 10px; align-items: baseline;
    padding: 10px 14px 10px; border-radius: 12px; background: var(--surface);
  }
  .n { font: 500 14px var(--f-display); color: var(--second); white-space: nowrap; }
  .gain b, .meter b { font: 600 17px var(--f-display); color: var(--primary); text-align: right; white-space: nowrap; }
  .meter b.clip { color: var(--error); }
  input[type='range'] {
    grid-column: 1 / -1; -webkit-appearance: none; appearance: none; width: 100%; height: 18px; margin: 4px 0 0;
    background: transparent; cursor: pointer;
  }
  input[type='range']::-webkit-slider-runnable-track {
    height: 4px; border-radius: 2px;
    background: linear-gradient(to right, var(--accent) var(--p, 0%), var(--raised) var(--p, 0%));
  }
  input[type='range']::-webkit-slider-thumb {
    -webkit-appearance: none; appearance: none; width: 16px; height: 16px; margin-top: -6px; border-radius: 50%;
    background: var(--thumb); box-shadow: 0 1px 3px rgba(0, 0, 0, 0.5); opacity: 0; transition: opacity 0.15s;
  }
  .gain:hover input[type='range']::-webkit-slider-thumb, input[type='range']:focus-visible::-webkit-slider-thumb { opacity: 1; }
  input[type='range']:disabled { cursor: default; }
  input[type='range']:focus-visible { outline: none; }
  .bar { grid-column: 1 / -1; height: 4px; margin: 11px 0 7px; border-radius: 2px; background: var(--raised); overflow: hidden; }
  .bar i { display: block; width: 100%; height: 100%; background: var(--ok); transform-origin: left;
           transition: transform 0.08s linear; }
  .bar i.clip { background: var(--error); }
  .out {
    display: grid; grid-template-columns: auto minmax(0, 1fr) auto auto; gap: 14px; align-items: center;
    margin-top: 12px; padding: 10px 14px; border-radius: 12px; background: var(--surface);
  }
  .out .bar { grid-column: auto; margin: 0; }
  .out .bar i { background: var(--accent); }
  .out b { font: 600 17px var(--f-display); color: var(--primary); min-width: 84px; text-align: right; white-space: nowrap; }
  .out .pk { font: 500 14px var(--f-display); color: var(--quiet); white-space: nowrap; }
  .out .err { grid-column: 2 / -1; font: 500 14px var(--f-display); color: var(--error); }
  .note { margin: 12px 2px 0; font: 500 14px/1.45 var(--f-display); color: var(--quiet); }
  @media (prefers-reduced-motion: reduce) { .bar i, input[type='range']::-webkit-slider-thumb { transition: none; } }
</style>
