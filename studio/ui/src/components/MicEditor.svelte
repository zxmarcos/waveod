<!--
  The virtual mics of a Cab / IR block (waveod's engine), as the pedal's MIC screen shows them but with room to
  move them: the speaker from the front (where on the cone: POSITION), from the side (how far from the grille:
  DISTANCE, at what height, tilted by ANGLE), the mic type, and the change it makes in the response against the
  IR as captured. Two mics, A and B (src/engine/cabir.h): the sheet sets one, the other is drawn dimmed; mic B's
  cab, the A/B mix, B's delay and phase below. Every move is sent at once, like a knob.
-->
<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  import Icon from './Icon.svelte';
  import { studio } from '../lib/store.svelte';
  import * as M from '../lib/cabmic';
  import { t } from '../lib/i18n.svelte';

  let { onclose }: { onclose: () => void } = $props();

  const blk = $derived(studio.selectedBlock);
  const param = (knob: number) => studio.params.find((p) => p.knob === knob);
  const micOf = (b: 0 | 1): M.Mic => {
    const w = M.MIC_KNOBS[b];
    return { position: param(w.position)?.value ?? 0, distance: param(w.distance)?.value ?? 0,
             angle: param(w.angle)?.value ?? 0, type: param(w.type)?.value ?? 0 };
  };
  let which = $state<0 | 1>(0);                          // the mic the sheet sets: A, B
  const P = $derived({
    position: param(M.MIC_KNOBS[which].position), distance: param(M.MIC_KNOBS[which].distance),
    angle: param(M.MIC_KNOBS[which].angle), type: param(M.MIC_KNOBS[which].type),
  });
  const B = $derived({ source: param(M.KNOB_B_SOURCE), mix: param(M.KNOB_MIX), delay: param(M.KNOB_B_DELAY),
                       phase: param(M.KNOB_B_PHASE) });
  const hasB = $derived(!!B.source);
  const bOn = $derived((B.source?.value ?? 0) >= 0.5);
  const mic = $derived(micOf(which));
  const other = $derived(micOf(which ? 0 : 1));
  const showOther = $derived(which === 1 || bOn);        // A always plays; B when it is on
  const dimSelf = $derived(which === 1 && !bOn);
  const st = $derived(M.step(mic.position, M.POSITIONS));
  const sd = $derived(M.step(mic.distance, M.DISTANCES));
  const mt = $derived(M.micType(mic.type));
  const typeNames = $derived(P.type?.options.length ? P.type.options : ['Original', ...Array.from({ length: M.TYPES }, (_, i) => `${i + 1}`)]);

  function set(w: keyof typeof P, v: number) {
    const p = P[w];
    if (p) studio.setParam(p.k, v);
  }
  function setB(w: keyof typeof B, v: number) {
    const p = B[w];
    if (p) studio.setParam(p.k, v);
  }
  const mixText = (v: number) => `A ${Math.round(100 - (v + 100) / 2)} · B ${Math.round((v + 100) / 2)}`;
  function neutral() {
    set('position', 0);
    set('distance', 0);
    set('angle', 0);
  }

  // the pointer in a view's own units (the drawing is centred in its box when the box's shape differs)
  function at(svg: SVGSVGElement, e: PointerEvent): [number, number] {
    const m = svg.getScreenCTM();
    if (!m) return [0, 0];
    const p = new DOMPoint(e.clientX, e.clientY).matrixTransform(m.inverse());
    return [p.x, p.y];
  }

  // ---------------------------------------------------------------- the front view: viewBox -80..80
  let front = $state<SVGSVGElement>();
  let dirs = $state([0, Math.PI]);                       // where on the circle each mic is drawn (only the look)
  let ups = $state([1, 1]);                              // the side view's half for each mic, 1 = above the axis
  const dir = $derived(dirs[which]);
  const fr = $derived(M.stepRadius(st));
  const ofr = $derived(M.stepRadius(M.step(other.position, M.POSITIONS)));
  function frontAt(e: PointerEvent) {
    const [x, y] = at(front!, e);
    dirs[which] = Math.atan2(y, x);
    if (Math.abs(y) > 1) ups[which] = y < 0 ? 1 : -1;
    set('position', Math.round(M.knob(M.radiusStep(Math.hypot(x, y)), M.POSITIONS)));
  }

  // ---------------------------------------------------------------- the side view: x 0..300, y -118..118 (room for
  // a mic at the cone's edge tilted 45 degrees, either side of the axis: dragged past it, the mic goes on down)
  const TOP = 118, VH = 236;
  const GX = 64, D0 = 10, DW = 170, BODY = 64;
  let side = $state<SVGSVGElement>();
  let grab: 'tip' | 'tail' | null = null;
  const half = $derived(ups[which]);
  const tipX = $derived(GX + D0 + (sd / (M.DISTANCES - 1)) * DW);
  const tipY = $derived(-half * fr);
  const an = $derived((mic.angle * Math.PI) / 180);
  const ux = $derived(Math.cos(an)), uy = $derived(-half * Math.sin(an));   // tip -> tail, tilted away from the axis
  const tailX = $derived(tipX + BODY * ux);
  const tailY = $derived(tipY + BODY * uy);
  const oUp = $derived(ups[which ? 0 : 1]);
  const oTipX = $derived(GX + D0 + (M.step(other.distance, M.DISTANCES) / (M.DISTANCES - 1)) * DW);
  const oTipY = $derived(-oUp * ofr);
  const oAn = $derived((other.angle * Math.PI) / 180);
  const oux = $derived(Math.cos(oAn)), ouy = $derived(-oUp * Math.sin(oAn));
  function sideAt(e: PointerEvent) {
    const [x, y] = at(side!, e);
    if (grab === 'tail') {
      const deg = (Math.atan2(-half * (y - tipY), x - tipX) * 180) / Math.PI;
      set('angle', Math.round(Math.max(0, Math.min(45, deg))));
      return;
    }
    const s = Math.max(0, Math.min(M.DISTANCES - 1, ((x - GX - D0) / DW) * (M.DISTANCES - 1)));
    set('distance', Math.round(M.knob(s, M.DISTANCES)));
    if (Math.abs(y) > 1 && (y < 0 ? 1 : -1) !== half) {
      ups[which] = -half;                                  // past the axis: the mic carries on to the other half,
      dirs[which] = -dirs[which];                        // and the front view's mic with it
    }
    set('position', Math.round(M.knob(M.radiusStep(Math.abs(y)), M.POSITIONS)));
  }
  function down(e: PointerEvent, view: 'front' | 'side') {
    if (e.button !== 0) return;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    studio.dragging = true;
    if (view === 'side') {
      const [x, y] = at(side!, e);
      grab = Math.hypot(x - tailX, y - tailY) < 16 ? 'tail' : 'tip';
      sideAt(e);
    } else {
      grab = 'tip';
      frontAt(e);
    }
  }
  function move(e: PointerEvent, view: 'front' | 'side') {
    if (!grab) return;
    if (view === 'side') sideAt(e);
    else frontAt(e);
  }
  function up() {
    grab = null;
    studio.dragging = false;
  }

  // ---------------------------------------------------------------- the response change: 50 Hz .. 16 kHz, +-12 dB
  const CW = 1000, CH = 150, RANGE = 12;
  const cx = (hz: number) => (Math.log10(hz / 50) / Math.log10(16000 / 50)) * CW;
  const cy = (db: number) => CH / 2 - (Math.max(-RANGE, Math.min(RANGE, db)) / RANGE) * (CH / 2 - 4);
  const path = (m: M.Mic) => {
    const db = M.curve(m);
    return Array.from({ length: 120 }, (_, i) => {
      const hz = 50 * Math.pow(16000 / 50, i / 119);
      return `${i ? 'L' : 'M'}${cx(hz).toFixed(1)},${cy(M.dbAt(db, hz)).toFixed(1)}`;
    }).join('');
  };
  const change = $derived(path(mic));
  const otherChange = $derived(path(other));
  const signed = (v: number) => `${v > 0 ? '+' : ''}${Math.round(v)}`;
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      onclose();
    }
  }
  function take(node: HTMLElement) { node.focus(); }
</script>

<div class="veil" role="presentation" onclick={onclose}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="mic-title" tabindex="-1" onkeydown={key} {@attach fromAction(take)}>
  <header>
    <div class="title">
      <h3 id="mic-title"><span class="kicker">{t('mic.kicker')}</span>{blk?.name ?? ''}</h3>
    </div>
    <button class="ghost" onclick={neutral} title={t('mic.neutral_title')}>
      <Icon name="loop" size={16} stroke={2} />{t('mic.neutral')}
    </button>
    <button class="close" onclick={onclose} aria-label={t('mic.close')}><Icon name="close" size={18} stroke={2.2} /></button>
  </header>

  <div class="mics">
    {#if hasB}
      <div class="seg ab" role="radiogroup" aria-label={t('mic.which_aria')}>
        {#each [t('mic.mic_a'), t('mic.mic_b')] as name, n (n)}
          <button role="radio" aria-checked={which === n} class={{ on: which === n, off: n === 1 && !bOn }}
                  onclick={() => (which = n as 0 | 1)}>{name}</button>
        {/each}
      </div>
    {/if}
    <div class="seg" role="radiogroup" aria-label={t('mic.type_aria')}>
      {#each typeNames as name, n (n)}
        <button role="radio" aria-checked={mt === n} class={{ on: mt === n }} onclick={() => set('type', n)}>{name}</button>
      {/each}
    </div>
  </div>

  <div class="views">
    <figure class="front">
      <figcaption>{t('mic.front')} <span>{t('mic.front_hint')}</span></figcaption>
      <svg bind:this={front} viewBox="-80 -80 160 160" role="slider" tabindex="-1" aria-label={t('mic.front_aria')}
           aria-valuenow={mic.position} onpointerdown={(e) => down(e, 'front')} onpointermove={(e) => move(e, 'front')}
           onpointerup={up} onpointercancel={up}>
        <circle r={M.R_SURROUND} class="surround" />
        <circle r={M.R_CONE} class="cone" />
        {#each [48, 34] as r (r)}<circle r={r} class="ring" />{/each}
        <circle r={M.R_CAP} class="cap" />
        {#if showOther}
          {const od = $derived(dirs[which ? 0 : 1])}
          <line x1="0" y1="0" x2={ofr * Math.cos(od)} y2={ofr * Math.sin(od)} class="ray" />
          <circle cx={ofr * Math.cos(od)} cy={ofr * Math.sin(od)} r="6.5" class="mic dim" />
        {/if}
        <line x1="0" y1="0" x2={fr * Math.cos(dir)} y2={fr * Math.sin(dir)} class="ray" />
        <circle cx={fr * Math.cos(dir)} cy={fr * Math.sin(dir)} r="8" class={['mic', { dim: dimSelf }]} />
        <circle cx={fr * Math.cos(dir)} cy={fr * Math.sin(dir)} r="2.6" class="dot" />
      </svg>
    </figure>
    <figure class="side">
      <figcaption>{t('mic.side')} <span>{t('mic.side_hint')}</span></figcaption>
      <svg bind:this={side} viewBox="0 {-TOP} 300 {VH}" role="slider" tabindex="-1" aria-label={t('mic.side_aria')}
           aria-valuenow={mic.distance} onpointerdown={(e) => down(e, 'side')} onpointermove={(e) => move(e, 'side')}
           onpointerup={up} onpointercancel={up}>
        <line x1={GX - 4} y1="-70" x2={GX - 30} y2={-M.R_CAP} class="spk" />
        <line x1={GX - 4} y1="70" x2={GX - 30} y2={M.R_CAP} class="spk" />
        <line x1={GX - 30} y1={-M.R_CAP} x2={GX - 30} y2={M.R_CAP} class="spk" />
        <path d="M{GX - 30} {-M.R_CAP} L{GX - 22} 0 L{GX - 30} {M.R_CAP}" class="capside" />
        <line x1={GX} y1="-76" x2={GX} y2="76" class="grille" />
        <line x1={GX} y1="0" x2="300" y2="0" class="axis" />
        {#each Array.from({ length: M.DISTANCES }, (_, i) => i) as i (i)}
          <line x1={GX + D0 + (i / (M.DISTANCES - 1)) * DW} x2={GX + D0 + (i / (M.DISTANCES - 1)) * DW} y1="74" y2="78" class="tick" />
        {/each}
        {#if showOther}
          <line x1={oTipX} y1={oTipY} x2={oTipX + BODY * oux} y2={oTipY + BODY * ouy} class="body other" />
          <line x1={oTipX} y1={oTipY} x2={oTipX + 5 * oux} y2={oTipY + 5 * ouy} class="tip other" />
        {/if}
        <g class={{ dim: dimSelf }}>
          {#if mt === 1}
            <line x1={tipX} y1={tipY} x2={tipX + (BODY + 8) * ux} y2={tipY + (BODY + 8) * uy} class="body slim" />
            <line x1={tipX} y1={tipY} x2={tipX + 18 * ux} y2={tipY + 18 * uy} class="head" />
          {:else}
            <line x1={tipX} y1={tipY} x2={tailX} y2={tailY} class="body" />
          {/if}
          <line x1={tipX} y1={tipY} x2={tipX + 5 * ux} y2={tipY + 5 * uy} class="tip" />
          <circle cx={tailX} cy={tailY} r="6" class="tail" />
        </g>
      </svg>
    </figure>
  </div>

  <div class="values">
    {#each [
      { which: 'position', name: t('mic.position'), word: M.positionWord(st), v: mic.position, min: -100, max: 100, unit: '' },
      { which: 'distance', name: t('mic.distance'), word: M.distanceWord(sd), v: mic.distance, min: -100, max: 100, unit: '' },
      { which: 'angle', name: t('mic.angle'), word: mic.angle ? t('mic.tilted') : t('mic.on_axis'), v: mic.angle, min: 0, max: 45, unit: '°' },
    ] as x (x.which)}
      <label class="val">
        <span class="n">{x.name}</span>
        <b>{x.word} <em>{x.unit ? `${Math.round(x.v)}${x.unit}` : signed(x.v)}</em></b>
        <input type="range" min={x.min} max={x.max} step="1" value={x.v} style:--p="{((x.v - x.min) / (x.max - x.min)) * 100}%"
               oninput={(e) => set(x.which as keyof typeof P, Number(e.currentTarget.value))} />
      </label>
    {/each}
  </div>

  {#if hasB}
    <div class="pair">
      <label class="val src">
        <span class="n">{t('mic.b_source')}</span>
        <select value={Math.round(B.source?.value ?? 0)} onchange={(e) => setB('source', Number(e.currentTarget.value))}>
          {#each B.source?.options ?? [] as name, n (n)}<option value={n}>{name}</option>{/each}
        </select>
      </label>
      <label class={['val', { dimmed: !bOn }]}>
        <span class="n">{t('mic.mix')}</span>
        <b><em>{mixText(B.mix?.value ?? 0)}</em></b>
        <input type="range" min="-100" max="100" step="1" value={B.mix?.value ?? 0} disabled={!bOn} style:--p="{((B.mix?.value ?? 0) + 100) / 2}%"
               oninput={(e) => setB('mix', Number(e.currentTarget.value))} />
      </label>
      <label class={['val', { dimmed: !bOn }]}>
        <span class="n">{t('mic.delay')}</span>
        <b><em>{(B.delay?.value ?? 0).toFixed(2)} ms</em></b>
        <input type="range" min="0" max={B.delay?.max ?? 1} step="0.01" value={B.delay?.value ?? 0} disabled={!bOn} style:--p="{((B.delay?.value ?? 0) / (B.delay?.max || 1)) * 100}%"
               oninput={(e) => setB('delay', Number(e.currentTarget.value))} />
      </label>
      <label class={['check', { dimmed: !bOn }]}>
        <input type="checkbox" checked={(B.phase?.value ?? 0) >= 0.5} disabled={!bOn}
               onchange={(e) => setB('phase', e.currentTarget.checked ? 1 : 0)} />
        <span>{t('mic.phase')}</span>
      </label>
    </div>
    <p class="note">{bOn ? t('mic.both_hint') : t('mic.b_off_hint')}</p>
  {/if}

  <figure class="curve">
    <figcaption>{t('mic.change')} <span>{t('mic.change_hint')}</span></figcaption>
    <svg viewBox="0 0 {CW} {CH}" preserveAspectRatio="none" role="img" aria-label={t('mic.change_aria')}>
      {#each [100, 1000, 10000] as f (f)}<line x1={cx(f)} x2={cx(f)} y1="0" y2={CH} class="grid" />{/each}
      {#each [-6, 6] as d (d)}<line x1="0" x2={CW} y1={cy(d)} y2={cy(d)} class="grid" />{/each}
      <line x1="0" x2={CW} y1={cy(0)} y2={cy(0)} class="zero" />
      {#if showOther}<path d={otherChange} class="change other" />{/if}
      <path d={change} class={['change', { dim: dimSelf }]} />
    </svg>
    <div class="axis"><span style:left="{(cx(100) / CW) * 100}%">100 Hz</span><span style:left="{(cx(1000) / CW) * 100}%">1 kHz</span>
      <span style:left="{(cx(10000) / CW) * 100}%">10 kHz</span><span class="db">+12 dB</span><span class="db low">−12 dB</span></div>
  </figure>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 50%; transform: translate(-50%, -50%);
    /* the views and the curve follow the window's height, so the whole sheet fits a short screen */
    --view-h: clamp(120px, calc(52vh - 210px), 280px);
    --curve-h: clamp(60px, calc(22vh - 70px), 130px);
    width: min(980px, calc(100vw - 32px)); max-height: calc(100vh - 24px); overflow-y: auto;
    padding: 20px 24px 22px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  header { display: flex; align-items: center; gap: 10px; margin-bottom: 14px; }
  .title { display: flex; flex-direction: column; margin-right: auto; min-width: 0; }
  h3 { display: flex; align-items: center; gap: 12px; margin: 0; font: 600 28px/32px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .kicker {
    flex: none; padding: 4px 10px; border-radius: 12px; background: var(--accent-bg); color: var(--accent);
    font: 600 13px/16px var(--f-display);
  }
  .mics { display: flex; flex-wrap: wrap; align-items: center; gap: 8px 14px; margin-bottom: 14px; }
  .seg { display: flex; gap: 2px; height: 34px; padding: 3px; border-radius: 17px; background: var(--surface); }
  .seg button {
    padding: 0 12px; border-radius: 14px; font: 600 15px var(--f-display); color: var(--second); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .seg button:hover:not(.on) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  .ghost {
    display: flex; align-items: center; gap: 8px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--raised); font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap;
  }
  .ghost :global(svg) { color: var(--second); }
  .ghost:hover { background: var(--picked); }
  .close { display: grid; place-items: center; width: 32px; height: 32px; border-radius: 16px; background: var(--raised); color: var(--second); }
  .close:hover { background: var(--picked); color: var(--primary); }

  /* each view in a black card, its name inside */
  .views { display: grid; grid-template-columns: auto minmax(0, 1fr); gap: 12px; }
  figure { margin: 0; padding: 12px 14px 14px; border-radius: 12px; background: var(--bg); }
  figcaption { margin: 0 0 6px; font: 500 14px var(--f-display); color: var(--second); }
  figcaption span { margin-left: 8px; font-size: 13px; color: var(--quiet); }
  .views svg { display: block; height: var(--view-h); touch-action: none; cursor: crosshair; }
  .views svg:focus { outline: none; }
  .front svg { width: var(--view-h); }
  .side svg { width: 100%; }
  .surround { fill: var(--sunk); stroke: var(--raised); stroke-width: 2; }
  .cone { fill: var(--surface); stroke: var(--raised); stroke-width: 1; }
  .ring { fill: none; stroke: var(--raised); stroke-width: 1; }
  .cap { fill: var(--deep); stroke: var(--edge); stroke-width: 1; }
  .ray { stroke: var(--accent); stroke-width: 1; stroke-dasharray: 2 3; opacity: 0.8; }
  .mic { fill: var(--accent-bg); stroke: var(--accent); stroke-width: 2; }
  .dot { fill: var(--accent); }
  .spk { stroke: var(--edge); stroke-width: 2.5; stroke-linecap: round; }
  .capside { fill: none; stroke: var(--raised); stroke-width: 2.5; stroke-linejoin: round; }
  .grille { stroke: var(--quiet); stroke-width: 2.5; stroke-dasharray: 3 4; }
  .axis { stroke: var(--surface); stroke-width: 1; }
  .tick { stroke: var(--faint); stroke-width: 1.5; }
  .body { stroke: var(--accent-low); stroke-width: 12; stroke-linecap: round; }
  .body.slim { stroke-width: 9; }
  .head { stroke: var(--second); stroke-width: 12; stroke-linecap: round; }
  .tip { stroke: var(--accent); stroke-width: 14; stroke-linecap: round; }
  .tail { fill: var(--bg); stroke: var(--accent); stroke-width: 2; cursor: grab; }

  /* the three values as cards: name, value, a thin amber track */
  .values { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 12px; margin: 12px 0; }
  .val { display: grid; grid-template-columns: 1fr auto; gap: 2px 10px; padding: 12px 14px 10px; border-radius: 12px; background: var(--surface); }
  .val .n { font-size: 14px; color: var(--second); }
  .val b { font: 600 17px var(--f-display); text-align: right; color: var(--primary); }
  .val em { font: 500 14px var(--f-display); font-style: normal; color: var(--quiet); margin-left: 4px; }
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
    background: var(--thumb); box-shadow: 0 1px 3px rgba(0, 0, 0, 0.5);
  }
  input[type='range']:disabled { cursor: default; }

  .curve svg { display: block; width: 100%; height: var(--curve-h); }
  .grid { stroke: var(--surface); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .zero { stroke: var(--raised); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .change { fill: none; stroke: var(--accent); stroke-width: 2.5; vector-effect: non-scaling-stroke; }
  .change.other, .change.dim { stroke: var(--quiet); stroke-width: 1.5; }

  .seg.ab button.off:not(.on) { color: var(--quiet); }
  .mic.dim { fill: var(--surface); stroke: var(--quiet); }
  .body.other { stroke: var(--surface); stroke-width: 10; }
  .tip.other { stroke: var(--quiet); stroke-width: 11; }
  g.dim .body { stroke: var(--surface); }
  g.dim .tip, g.dim .head { stroke: var(--quiet); }
  g.dim .tail { stroke: var(--quiet); }
  .pair { display: grid; grid-template-columns: minmax(0, 1.3fr) repeat(2, minmax(0, 1fr)) auto; gap: 12px; align-items: stretch; }
  .pair select {
    grid-column: 1 / -1; height: 34px; margin-top: 4px; padding: 0 10px; border: 0; border-radius: 10px;
    background: var(--raised); color: var(--primary); font: 600 15px var(--f-display); cursor: pointer;
  }
  .dimmed { opacity: 0.45; }
  .check {
    display: flex; align-items: center; gap: 8px; padding: 0 14px; border-radius: 12px; background: var(--surface);
    font: 600 15px var(--f-display); white-space: nowrap; cursor: pointer;
  }
  .check input { accent-color: var(--accent); width: 16px; height: 16px; }
  .note { margin: 8px 2px 0; font-size: 14px; color: var(--quiet); }
  .curve { margin-top: 12px; }
  .curve .axis { position: relative; height: 18px; font: 500 12px var(--f-display); color: var(--quiet); stroke: none; }
  .curve .axis span { position: absolute; top: 3px; transform: translateX(-50%); white-space: nowrap; }
  .curve .axis .db { right: 4px; left: auto; transform: none; top: calc(4px - var(--curve-h)); }
  @media (max-height: 680px) {
    .note, figcaption span { display: none; }
  }
  .curve .axis .db.low { top: -18px; }
</style>
