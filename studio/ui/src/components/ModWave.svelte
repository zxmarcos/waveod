<!--
  A modulator drawn as the pedal plays it (lib/modwave.ts follows src/engine/modulators.c):
    LFO        `cycles` cycles of its shape (the random ones: the values it takes after the preset loads), where it
               starts, and a point running along it at its rate
    ENVELOPE   two plucked notes (the guitar, grey, on the modulator's -60..0 dB scale) and what the modulator does
               with them (attack, release, sensitivity), a point sweeping the time
    SEQUÊNCIA  a bar per step (drag them: the values), the glides as ramps, the step playing lit
    ADSR       played once on a time axis (the key held through attack, decay and a while at the sustain, the band
               under it; ONE SHOT: a tap): drag the corners (the stages' times, the sustain's level, ONE SHOT's hold
               time) and the round handles in the stages' middles (their curves, up = faster start for a rise)
  The point is a preview at the preset's tempo, not read from the pedal. `ends`: the first parameter it moves, its
  values at 0 % and 100 % on the right edge. `mini`: a still thumbnail (no axes, no point).
-->
<script lang="ts">
  import * as W from '../lib/modwave';
  import * as C from '../lib/controls';
  import { num, t } from '../lib/i18n.svelte';
  import type { ModSettings } from '../lib/types';

  interface Props {
    m: ModSettings;
    bpm?: number;
    mini?: boolean;
    shape?: string;                   // mini: this shape instead of m's (the shape buttons)
    ends?: { name: string; lo: string; hi: string } | null;
    selStep?: number | null;          // SEQ: the step whose field has the focus
    onstep?: (i: number) => void;     // SEQ: a step was dragged
  }
  let { m, bpm = 120, mini = false, shape, ends = null, selStep = null, onstep }: Props = $props();

  const H = 150, PL = 42, PT = 26, PB = 22;
  let w = $state(640);
  const PR = $derived(ends ? 118 : 12);
  const pw = $derived(Math.max(60, w - PL - PR));
  const ph = H - PT - PB;
  const sh = $derived(shape ?? m.shape);
  const n = $derived(Math.min(Math.max(m.steps, 1), m.step.length));
  const cycles = $derived(W.isRandom(sh) ? 4 : 2);
  const ENV_S = 1.6;
  const levels = W.pluck(ENV_S);
  const env = $derived(m.type === 'env' ? W.envelope(m, levels) : []);
  const per = $derived(W.period(m, bpm));
  /** ADSR: a node or curve handle being dragged (its time scale kept meanwhile) */
  let drag = $state<{ what: number; span: number; y0: number; c0: number } | null>(null);
  const ad = $derived(m.type === 'adsr' ? W.adsrShape(m, drag?.span) : null);
  const BLOCK_MS = (1000 * 64) / 44100;
  const AD_REST = 500;                // ms at rest before the preview plays it again

  // ---------------------------------------------------------------- the running point (a preview)
  let now = $state(0);
  const t0 = performance.now();
  const still = typeof matchMedia === 'function' && matchMedia('(prefers-reduced-motion: reduce)').matches;
  $effect(() => {
    if (mini || still || m.type === 'off') return;
    let raf = 0;
    const frame = (t: number) => { now = (t - t0) / 1000; raf = requestAnimationFrame(frame); };
    raf = requestAnimationFrame(frame);
    return () => cancelAnimationFrame(raf);
  });
  const rnd = $derived(W.randomCycles(cycles));
  /** where the point is: x 0..1 across the drawing, value 0..1 */
  const head = $derived.by((): [number, number] => {
    if (m.type === 'lfo') {
      const c = m.phase / 100 + now / per, k = Math.floor(c), p = c - k;
      return [((k % cycles) + p) / cycles, W.lfoAt(sh, p, rnd[k % cycles])];
    }
    if (m.type === 'seq') {
      const c = now / per, k = Math.floor(c), p = c - k;
      return [((k % n) + p) / n, W.seqAt(m, k, p, k === 0)];
    }
    if (m.type === 'env' && env.length) {
      const x = (now % (ENV_S + 0.4)) / ENV_S, b = Math.min(env.length - 1, Math.floor(x * env.length));
      return [Math.min(x, 1), env[b]];
    }
    if (ad) {
      const ms = (now * 1000) % (ad.span + AD_REST), b = Math.floor(ms / BLOCK_MS);
      return [Math.min(ms / ad.span, 1), ad.vals[b] ?? 0];
    }
    return [0, 0];
  });

  // ---------------------------------------------------------------- ADSR: time ticks, handles, dragging
  const ticks = $derived.by(() => {
    if (!ad) return [];
    const raw = ad.span / 4, mag = Math.pow(10, Math.floor(Math.log10(raw)));
    const step = [1, 2, 5, 10].map((k) => k * mag).find((s) => s >= raw) ?? raw;
    const out: number[] = [];
    for (let v = 0; v <= ad.span; v += step) out.push(v);
    return out;
  });
  const msText = (v: number) => (v >= 1000 ? `${num(v / 1000, v % 1000 ? 1 : 0)} s` : `${Math.round(v)} ms`);
  /** the curve handles: the middle (in time) of the attack, the decay and the release, where the drawing is there */
  const handles = $derived.by((): [number, number, number][] => {
    if (!ad) return [];
    const a = C.adsrOf(m), [n1, n2, n3] = ad.nodes;
    const at = (ms: number): number => ad.vals[Math.max(0, Math.round(ms / BLOCK_MS) - 1)] ?? 0;
    const out: [number, number, number][] = [];
    for (const [i, from, len] of [[0, 0, a.attack], [1, n1[0], a.decay], [2, n3[0], a.release]] as const)
      if ((len / ad.span) * pw > 18 && (i !== 1 || n2[1] < 0.98)) out.push([i, from + len / 2, at(from + len / 2)]);
    return out;
  });
  function nodeDown(e: PointerEvent, what: number) {
    if (mini || e.button !== 0 || !ad) return;
    e.stopPropagation();
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    drag = { what, span: ad.span, y0: e.clientY, c0: what >= 10 ? C.adsrOf(m).curve[what - 10] : 0 };
  }
  function nodeMove(e: PointerEvent) {
    if (!drag || !svg) return;
    const r = svg.getBoundingClientRect();
    const ms = Math.round(Math.max(0, ((e.clientX - r.left - PL) / pw) * drag.span));
    const lvl = Math.round(Math.min(1, Math.max(0, (PT + ph - (e.clientY - r.top)) / ph)) * 100);
    const a = C.adsrOf(m), lim = (v: number) => Math.min(C.ADSR_MS, Math.max(0, v));
    if (drag.what === 0) m.attack = lim(ms);
    else if (drag.what === 1) { m.decay = lim(ms - a.attack); m.sustain = lvl; }
    else if (drag.what === 2) { if (a.trig === 'shot' || a.trig === 'pick') m.hold = lim(ms - a.attack - a.decay); m.sustain = lvl; }
    else if (drag.what === 3) m.release = lim(ms - (ad?.nodes[2][0] ?? 0));
    else {                                                  // a curve: up = faster start for the rise, the falls inverted
      const i = drag.what - 10, sign = i === 0 ? 1 : -1;
      const c = a.curve;
      c[i] = Math.round(Math.max(-100, Math.min(100, drag.c0 + (sign * (drag.y0 - e.clientY) * 200) / ph)) / 5) * 5;
      m.curve = c;
    }
  }
  const nodeUp = () => { drag = null; };

  // ---------------------------------------------------------------- shapes
  const pts = $derived.by((): [number, number][] => {
    if (mini && m.type === 'env') return W.envelope({ ...m, attack: 20, release: 260, sens: 6 }, W.pluck(1)).map((v, i, a) => [i / (a.length - 1), v]);
    if (m.type === 'lfo' || (mini && shape)) return W.lfoPoints(sh, mini ? (W.isRandom(sh) ? 5 : 2) : cycles, mini ? 48 : 240);
    if (m.type === 'seq') return W.seqPoints(m);
    if (m.type === 'env') return env.map((v, i) => [i / (env.length - 1), v]);
    if (ad) return ad.pts;
    return [];
  });
  const guitar = $derived(m.type === 'env' && !mini
    ? `M${PL} ${PT + ph} ` + levels.map((a, i) => `L${(PL + (i / (levels.length - 1)) * pw).toFixed(1)} ${(PT + (1 - W.levelPos(a)) * ph).toFixed(1)}`).join(' ') + ` L${PL + pw} ${PT + ph} Z`
    : '');
  const X = (x: number) => PL + x * pw;
  const Y = (y: number) => PT + (1 - y) * ph;

  // ---------------------------------------------------------------- dragging the steps
  let svg: SVGSVGElement | undefined = $state();
  let painting = false;
  function stepAt(e: PointerEvent) {
    if (!svg) return;
    const r = svg.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
    const i = Math.floor(((x - PL) / pw) * n);
    if (i < 0 || i >= n) return;
    const v = Math.round(Math.min(1, Math.max(0, (PT + ph - y) / ph)) * 100);
    if (m.step[i] !== v) m.step[i] = v;
    onstep?.(i);
  }
  function down(e: PointerEvent) {
    if (mini || m.type !== 'seq' || e.button !== 0) return;
    painting = true;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    stepAt(e);
  }
  const move = (e: PointerEvent) => { if (painting) stepAt(e); };
  const up = () => { painting = false; };
  /** the wheel over a bar: its value by 1 (Shift: 10) */
  function wheel(e: WheelEvent) {
    if (mini || m.type !== 'seq' || !svg) return;
    const i = Math.floor(((e.clientX - svg.getBoundingClientRect().left - PL) / pw) * n);
    if (i < 0 || i >= n) return;
    e.preventDefault();
    m.step[i] = Math.min(100, Math.max(0, m.step[i] + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 10 : 1)));
    onstep?.(i);
  }

  const pct = (v: number) => `${Math.round(v * 100)}%`;
</script>

{#if mini}
  <svg class="mini" viewBox="0 0 44 16" aria-hidden="true">
    {#if m.type === 'seq' && !shape}
      {#each m.step.slice(0, n) as v, i (i)}
        <rect x={1 + (i * 42) / n + 0.6} y={15 - (Math.min(v, 100) / 100) * 13} width={Math.max(1, 42 / n - 1.2)}
              height={(Math.min(v, 100) / 100) * 13 + 0.5} rx="0.6" />
      {/each}
    {:else if pts.length}
      <path d={W.path(pts, 42, 13, 1, 1.5)} />
    {/if}
  </svg>
{:else}
  <div class="wave" bind:clientWidth={w}>
    <svg bind:this={svg} width={w} height={H} class={{ edit: m.type === 'seq' }} role={m.type === 'seq' ? 'application' : 'img'}
         aria-label={t(m.type === 'seq' ? 'mod.seq_aria' : 'mod.drawing')}
         onpointerdown={down} onpointermove={(e) => { move(e); nodeMove(e); }} onpointerup={() => { up(); nodeUp(); }}
         onpointercancel={() => { up(); nodeUp(); }} onwheel={wheel}>
      <defs>
        <linearGradient id="mw-fill" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stop-color="var(--accent)" stop-opacity="0.22" />
          <stop offset="1" stop-color="var(--accent)" stop-opacity="0" />
        </linearGradient>
      </defs>

      <!-- the grid: 0 / 50 / 100 %, the cycles or steps -->
      {#each [0, 0.5, 1] as g (g)}
        <line class={['grid', { mid: g === 0.5 }]} x1={PL} x2={PL + pw} y1={Y(g)} y2={Y(g)} />
        {#if g !== 0.5}<text class="ax" x={PL - 8} y={Y(g) + 4} text-anchor="end">{pct(g)}</text>{/if}
      {/each}
      {#if m.type === 'lfo'}
        {#each Array.from({ length: cycles + 1 }, (_, k) => k) as k (k)}
          <line class="grid v" x1={X(k / cycles)} x2={X(k / cycles)} y1={PT} y2={PT + ph} />
        {/each}
        {#each Array.from({ length: cycles }, (_, k) => k) as k (k)}
          <text class="ax" x={X((k + 0.5) / cycles)} y={H - 6} text-anchor="middle">{t('mod.cycle_n', { n: k + 1 })}</text>
        {/each}
      {:else if m.type === 'env'}
        {#each [0, 0.5, 1, 1.5] as s (s)}
          <line class="grid v" x1={X(s / ENV_S)} x2={X(s / ENV_S)} y1={PT} y2={PT + ph} />
          <text class="ax" x={X(s / ENV_S)} y={H - 6} text-anchor="middle">{num(s, s % 1 ? 1 : 0)} s</text>
        {/each}
      {:else if ad}
        {#each ticks as v (v)}
          <line class="grid v" x1={X(v / ad.span)} x2={X(v / ad.span)} y1={PT} y2={PT + ph} />
          <text class="ax" x={X(v / ad.span)} y={H - 6} text-anchor="middle">{msText(v)}</text>
        {/each}
        {#if ad.gate > 0}
          <rect class="gate" x={X(0)} y={PT + ph + 2} width={Math.max(2, (ad.gate / ad.span) * pw)} height="3" rx="1.5">
            <title>{t('mod.gate_title')}</title>
          </rect>
        {/if}
      {/if}

      {#if m.type === 'off'}
        <text class="empty" x={PL + pw / 2} y={PT + ph / 2 + 5} text-anchor="middle">{t('mod.off_hint')}</text>
      {:else if m.type === 'seq'}
        {#each m.step.slice(0, n) as v, i (i)}
          {const x = $derived(X(i / n) + 3)}
          {const bw = $derived(pw / n - 6)}
          {const playing = $derived(Math.floor(head[0] * n) === i && !still)}
          <rect class={['slot', { sel: selStep === i }]} x={x} y={PT} width={bw} height={ph} rx="4" />
          <rect class={['bar', { playing }]} x={x} y={Y(Math.min(v, 100) / 100)} width={bw} height={Math.max(2, (Math.min(v, 100) / 100) * ph)} rx="4" />
          {#if bw > 22}<text class="val" x={x + bw / 2} y={Math.max(PT + 12, Y(Math.min(v, 100) / 100) - 6)} text-anchor="middle">{v}</text>{/if}
          <text class={['ax', { on: playing }]} x={x + bw / 2} y={H - 6} text-anchor="middle">{i + 1}</text>
        {/each}
        {#if m.glide}<path class="glide" d={W.path(pts, pw, ph, PL, PT)} />{/if}
      {:else}
        {#if m.type === 'env'}
          <path class="guitar" d={guitar} />
          <text class="legend g" x={PL + pw - 6} y={PT + 12} text-anchor="end">{t('mod.guitar')}</text>
          <text class="legend" x={PL + pw - 6} y={PT + 24} text-anchor="end">{t('mod.modulator')}</text>
        {/if}
        <path class="fill" d={W.path(pts, pw, ph, PL, PT) + ` L${PL + pw} ${PT + ph} L${PL} ${PT + ph} Z`} />
        <path class="line" d={W.path(pts, pw, ph, PL, PT)} />
        {#if m.type === 'lfo' && m.phase}
          {const x = $derived(X(m.phase / 100 / cycles))}
          <path class="start" d="M{x} {PT + ph + 2} l-5 8 h10 z" />
        {/if}
        {#if ad}
          {#each handles as [i, ms, v] (i)}
            <circle class={['chandle', { on: drag?.what === 10 + i }]} cx={X(ms / ad.span)} cy={Y(v)} r="4.5" role="slider"
                    tabindex="-1" aria-label={t('mod.curve_aria')} aria-valuenow={C.adsrOf(m).curve[i]}
                    onpointerdown={(e) => nodeDown(e, 10 + i)}><title>{t('mod.curve_title')}</title></circle>
          {/each}
          {#each ad.nodes as [ms, v], i (i)}
            <rect class={['node', { on: drag?.what === i }]} x={X(ms / ad.span) - 5} y={Y(v) - 5} width="10" height="10" rx="2"
                  role="slider" tabindex="-1" aria-label={t('mod.node_aria')} aria-valuenow={Math.round(ms)}
                  onpointerdown={(e) => nodeDown(e, i)}><title>{t(i === 0 ? 'mod.node_attack' : i === 1 ? 'mod.node_decay' :
                  i === 2 ? (C.adsrOf(m).trig === 'shot' || C.adsrOf(m).trig === 'pick' ? 'mod.node_hold' : 'mod.node_sustain') : 'mod.node_release')}</title></rect>
          {/each}
        {/if}
      {/if}

      {#if m.type !== 'off' && !still}
        <line class="head" x1={X(head[0])} x2={X(head[0])} y1={PT} y2={PT + ph} />
        <circle class="dot" cx={X(head[0])} cy={Y(head[1])} r="5.5" />
      {/if}

      <!-- the caption: the rate, the value now -->
      {#if m.type === 'lfo' || m.type === 'seq'}
        <text class="cap" x={PL} y={14}>{W.rateText(m, bpm)}</text>
      {:else if m.type === 'env'}
        <text class="cap" x={PL} y={14}>{t('mod.env_caption', { attack: m.attack, release: m.release, sens: (m.sens > 0 ? '+' : '') + m.sens })}</text>
      {:else if m.type === 'adsr'}
        <text class="cap" x={PL} y={14}>{W.adsrText(m)}</text>
      {/if}
      {#if m.type !== 'off' && !still}
        <text class="now" x={PL + pw} y={14} text-anchor="end">{pct(head[1])}</text>
      {/if}

      <!-- what it moves: the first parameter's values at 0 % and 100 % -->
      {#if ends && m.type !== 'off'}
        <line class="end" x1={PL + pw + 6} x2={PL + pw + 6} y1={Y(1)} y2={Y(0)} />
        <text class="pname" x={PL + pw + 14} y={Y(0.5) + 4}>{ends.name}</text>
        <text class="pv" x={PL + pw + 14} y={Y(1) + 4}>{ends.hi}</text>
        <text class="pv" x={PL + pw + 14} y={Y(0) + 4}>{ends.lo}</text>
      {/if}
    </svg>
  </div>
{/if}

<style>
  .wave { width: 100%; min-width: 0; }
  svg { display: block; overflow: visible; }
  svg.edit { cursor: ns-resize; touch-action: none; }
  .grid { stroke: var(--deep); stroke-width: 1; }
  .grid.mid { stroke-dasharray: 3 4; }
  .grid.v { stroke: var(--sunk); }
  .ax { font: 500 12px var(--f-value); fill: var(--quiet); }
  .ax.on { fill: var(--accent); }
  .empty { font: 500 15px var(--f-body); fill: var(--quiet); }
  .cap { font: 500 13px var(--f-display); fill: var(--second); }
  .now { font: 600 14px var(--f-value); fill: var(--primary); }
  .line { fill: none; stroke: var(--accent); stroke-width: 2.25; stroke-linejoin: round; stroke-linecap: round; }
  .fill { fill: url(#mw-fill); stroke: none; }
  .guitar { fill: var(--raised); stroke: var(--edge); stroke-width: 1; }
  .legend { font: 600 12px var(--f-display); fill: var(--accent); }
  .legend.g { fill: var(--quiet); }
  .start { fill: var(--label); }
  .head { stroke: var(--text); stroke-opacity: 0.35; stroke-width: 1; }
  .dot { fill: var(--accent); stroke: var(--text); stroke-width: 1.5; }
  .slot { fill: var(--sunk); stroke: none; }
  .slot.sel { stroke: var(--primary); stroke-width: 1.5; }
  .bar { fill: var(--edge); transition: fill 80ms; }
  .bar.playing { fill: var(--accent); }
  .val { font: 500 12px var(--f-value); fill: var(--second); pointer-events: none; }
  .glide { fill: none; stroke: var(--text); stroke-opacity: 0.6; stroke-width: 1.25; pointer-events: none; }
  .end { stroke: var(--edge); stroke-width: 2; stroke-linecap: round; }
  .pname { font: 500 13px var(--f-display); fill: var(--second); }
  .pv { font: 600 13px var(--f-value); fill: var(--primary); }
  .gate { fill: var(--accent); fill-opacity: 0.45; }
  .node { fill: var(--bg); stroke: var(--accent); stroke-width: 2; cursor: grab; }
  .node:hover, .node.on { fill: var(--accent); }
  .chandle { fill: var(--bg); stroke: var(--text); stroke-opacity: 0.7; stroke-width: 1.5; cursor: ns-resize; }
  .chandle:hover, .chandle.on { fill: var(--text); }
  .mini { width: 44px; height: 16px; flex: none; }
  .mini path { fill: none; stroke: currentColor; stroke-width: 1.4; stroke-linejoin: round; stroke-linecap: round; }
  .mini rect { fill: currentColor; }
</style>
