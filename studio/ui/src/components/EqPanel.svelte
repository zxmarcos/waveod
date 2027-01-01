<!--
  The global EQ as the pedal's EQ screen draws it (scr_eq.c): the response over 20 Hz .. 20 kHz and +-18 dB, a
  handle per stage at its frequency and gain (drag it: frequency sideways, gain up and down; a stage that is off
  comes on), the eight stages in a strip, the picked stage's frequency / Q / gain, the level, FLAT / VOLTAR.
  Protocol 25: the ten profiles above it (a click plays one: the pedal glides there; rename, copy the EQ playing into
  another) and the outputs the EQ is on (L, R, Send: at least one; with
  Send a note that it is meant for a Send used as an output).
-->
<script lang="ts">
  import Icon from './Icon.svelte';
  import { EQ_LEVEL, STAGES, hzText, profileName, responseDb } from '../lib/globalset';
  import { globals } from '../lib/globals.svelte';
  import { num, t } from '../lib/i18n.svelte';

  const H = 230, DB = 18, LO = Math.log10(20), HI = Math.log10(20000), PAD = 16;
  let W = $state(1000);                       // the graph's width in pixels: the handles stay round
  const x = (hz: number) => PAD + ((Math.log10(Math.min(Math.max(hz, 20), 20000)) - LO) / (HI - LO)) * (W - 2 * PAD);
  const hzAt = (px: number) => Math.pow(10, LO + ((px - PAD) / (W - 2 * PAD)) * (HI - LO));
  const y = (db: number) => H / 2 - (Math.max(-DB, Math.min(DB, db)) / DB) * (H / 2 - 8);
  const dbAt = (py: number) => ((H / 2 - py) / (H / 2 - 8)) * DB;

  const p = $derived(globals.eq.map((s) => s.value));
  const on = $derived(globals.value('eq_on') === 1);
  const st = $derived(STAGES[globals.stage]);
  const FREQS = Array.from({ length: 160 }, (_, i) => Math.pow(10, LO + (i / 159) * (HI - LO)));

  function curve(stage?: number) {
    return FREQS.map((f, i) => `${i ? 'L' : 'M'}${x(f).toFixed(1)},${y(responseDb(p, f, stage)).toFixed(1)}`).join('');
  }
  const total = $derived(p.length ? curve() : '');
  const area = $derived(total ? `${total}L${x(20000)},${H / 2}L${x(20)},${H / 2}Z` : '');
  const mine = $derived(p.length ? curve(globals.stage) : '');
  const handleY = (i: number) => {
    const s = STAGES[i];
    return y(s.g >= 0 ? p[s.g] : responseDb(p, p[s.f], i));
  };

  // ---------------------------------------------------------------- dragging a handle
  let svg = $state<SVGSVGElement>();
  let drag = -1;
  function point(e: PointerEvent) {
    const r = svg!.getBoundingClientRect();
    return [((e.clientX - r.left) / r.width) * W, ((e.clientY - r.top) / r.height) * H];
  }
  function down(e: PointerEvent, i: number) {
    e.preventDefault();
    globals.stage = i;
    drag = i;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    if (!p[STAGES[i].on]) globals.setEq(STAGES[i].on, 1);
  }
  function move(e: PointerEvent) {
    if (drag < 0) return;
    const [px, py] = point(e), s = STAGES[drag];
    globals.setEq(s.f, Math.round(hzAt(px)));
    if (s.g >= 0) globals.setEq(s.g, Math.round(dbAt(py)));
  }
  function up() { drag = -1; }

  const fmt = (k: number) => {
    const v = p[k];
    if (k === st.f) return hzText(v);
    if (k === st.q) return num(v, 2);
    return `${v > 0 ? '+' : ''}${Math.round(v)} dB`;
  };
  const cells = $derived([
    { k: st.f, label: t('eq.freq') }, { k: st.q, label: t('eq.width') }, ...(st.g >= 0 ? [{ k: st.g, label: t('eq.gain') }] : []),
  ]);
  /** a readout split into the number and its unit (the unit drawn small) */
  const split = (s: string): [string, string] => {
    const m = s.match(/^(.*?)\s*([a-zA-Z]+)$/);
    return m ? [m[1], m[2]] : [s, ''];
  };
  const pct = (k: number, lo: number, hi: number, v: number) =>
    `${((toSlider(k, v) - toSlider(k, lo)) / Math.max(1e-9, toSlider(k, hi) - toSlider(k, lo))) * 100}%`;
  /** frequency sliders move on a log scale */
  const toSlider = (k: number, v: number) => (k === st.f ? Math.log10(v) : v);
  const fromSlider = (k: number, v: number) => (k === st.f ? Math.round(Math.pow(10, v)) : v);

  // ---------------------------------------------------------------- the profiles and the outputs (protocol 25)
  const prof = $derived(globals.profiles);
  const playing = $derived(prof ? globals.value('eq_profile') : -1);
  const outs = $derived(globals.value('eq_outs'));
  const OUTS: [number, string][] = [[1, 'L'], [2, 'R'], [4, 'Send']];        // as the pedal's Volumes and EQ name them
  let naming = $state(false);
  let draft = $state('');
  function startRename() {
    draft = prof?.profiles[playing]?.name ?? '';
    naming = true;
  }
  async function finishRename(keep: boolean) {
    if (!naming) return;                        // the field's blur as it goes, after Enter or Escape
    naming = false;
    if (keep && profileName(draft)) await globals.renameProfile(playing, profileName(draft));
  }
</script>

<section class={['eq', { off: !on }]} aria-label={t('eq.title')}>
  <header>
    <div class="ttl">
      <h2>{t('eq.title')}</h2>
      <span class="sub">{t('eq.sub')}</span>
    </div>
    {#if globals.canUndoFlat}
      <button class="pill" onclick={() => globals.undoFlat()}><Icon name="prev" size={16} stroke={2} />{t('eq.undo')}</button>
    {:else}
      <button class="pill" onclick={() => globals.flatten()} title={t('eq.flat_title')}><Icon name="loop" size={16} stroke={2} />{t('eq.flat')}</button>
    {/if}
    <div class="seg" role="radiogroup" aria-label={t('eq.on_aria')}>
      <button role="radio" aria-checked={!on} class={{ on: !on }} onclick={() => globals.set('eq_on', 0)}>{t('global.off')}</button>
      <button role="radio" aria-checked={on} class={['lit', { on }]} onclick={() => globals.set('eq_on', 1)}>{t('global.on')}</button>
    </div>
  </header>

  {#if prof}
    <div class="profiles" role="radiogroup" aria-label={t('eq.profiles')}>
      {#each prof.profiles as pr, i (i)}
        <button role="radio" aria-checked={i === playing} class={{ on: i === playing, dim: !pr.on }}
                onclick={() => globals.playProfile(i)} ondblclick={() => { if (i === playing) startRename(); }}
                title={t('eq.profile_title', { n: i + 1 })}>
          <small>{i + 1}</small>{pr.name}
        </button>
      {/each}
    </div>
    <div class="profline">
      {#if naming}
        <!-- svelte-ignore a11y_autofocus -->
        <input class="name" maxlength="12" bind:value={draft} autofocus aria-label={t('eq.rename')}
               onkeydown={(e) => { if (e.key === 'Enter') finishRename(true); if (e.key === 'Escape') finishRename(false); }}
               onblur={() => finishRename(true)} />
      {:else}
        <button class="pill" onclick={startRename}>{t('eq.rename')}</button>
      {/if}
      <select class="pill" aria-label={t('eq.copy_to')} value=""
              onchange={(e) => { const v = Number(e.currentTarget.value); e.currentTarget.value = ''; if (v >= 0) globals.copyProfile(v); }}>
        <option value="" disabled>{t('eq.copy_to')}</option>
        {#each prof.profiles as pr, i (i)}
          {#if i !== playing}<option value={i}>{i + 1} · {pr.name}</option>{/if}
        {/each}
      </select>
      <span class="grow"></span>
      <span class="stname">{t('eq.outputs')}</span>
      <div class="seg small" role="group" aria-label={t('eq.outputs')}>
        {#each OUTS as [bit, name] (bit)}
          <button aria-pressed={!!(outs & bit)} class={{ on: !!(outs & bit) }} onclick={() => globals.toggleOut(bit)}>{name}</button>
        {/each}
      </div>
    </div>
    {#if outs & 4}<p class="warn">{t('eq.send_note')}</p>{/if}
  {/if}

  <div class="card">
    <svg bind:this={svg} bind:clientWidth={W} viewBox="0 0 {W} {H}" class="graph" role="img"
         aria-label={t('eq.graph_aria')} onpointermove={move} onpointerup={up} onpointercancel={up}>
      {#each [50, 100, 200, 500, 1000, 2000, 5000, 10000] as f (f)}
        <line class="grid" x1={x(f)} x2={x(f)} y1="0" y2={H} />
      {/each}
      {#each [-12, -6, 6, 12] as d (d)}<line class="grid" x1="0" x2={W} y1={y(d)} y2={y(d)} />{/each}
      <line class="zero" x1="0" x2={W} y1={y(0)} y2={y(0)} />
      {#if p.length}
        <path class="area" d={area} />
        <path class="mine" d={mine} />
        <path class="total" d={total} />
        {#each STAGES as s, i (s.short)}
          <g class={['handle', { sel: globals.stage === i, dim: !p[s.on] }]} role="slider" tabindex="-1"
             aria-label={s.name} aria-valuenow={p[s.f]} onpointerdown={(e) => down(e, i)}>
            <circle cx={x(p[s.f])} cy={handleY(i)} r="12" />
            <text x={x(p[s.f])} y={handleY(i) + 4}>{i < 2 ? ['L', 'LS'][i] : i < 6 ? i - 1 : ['HS', 'H'][i - 6]}</text>
          </g>
        {/each}
      {/if}
    </svg>
    <div class="axis" aria-hidden="true">
      {#each [[100, '100'], [1000, '1k'], [10000, '10k']] as [f, t] (f)}<span style:left="{x(Number(f))}px">{t}</span>{/each}
    </div>
  </div>

  <div class="stripline">
    <div class="strip" role="tablist" aria-label={t('eq.stages_aria')}>
      {#each STAGES as s, i (s.short)}
        <button role="tab" aria-selected={globals.stage === i} class={{ sel: globals.stage === i, lit: !!p[s.on] }}
                onclick={() => (globals.stage = i)} ondblclick={() => globals.setEq(s.on, p[s.on] ? 0 : 1)}
                title={t('eq.toggle_title')}>
          <i></i>{s.name}
        </button>
      {/each}
    </div>
    {#if p.length}
      <span class="stname">{st.name}</span>
      <div class="seg small" role="radiogroup" aria-label={st.name}>
        <button role="radio" aria-checked={!p[st.on]} class={{ on: !p[st.on] }} onclick={() => globals.setEq(st.on, 0)}>{t('global.off')}</button>
        <button role="radio" aria-checked={!!p[st.on]} class={{ on: !!p[st.on] }} onclick={() => globals.setEq(st.on, 1)}>{t('global.on')}</button>
      </div>
    {/if}
  </div>

  {#if p.length}
    <div class={['params', { dimmed: !p[st.on] }]}>
      {#each cells as c (c.k)}
        {const r = $derived(globals.eq[c.k])}
        {const [val, unit] = $derived(split(fmt(c.k)))}
        <label class="cell">
          <span>{c.label}</span>
          <b>{val}{#if unit}<small>{unit}</small>{/if}</b>
          <input type="range" min={toSlider(c.k, r.min)} max={toSlider(c.k, r.max)}
                 step={c.k === st.f ? 0.002 : r.step} value={toSlider(c.k, r.value)} style:--p={pct(c.k, r.min, r.max, r.value)}
                 oninput={(e) => globals.setEq(c.k, fromSlider(c.k, Number(e.currentTarget.value)))} />
        </label>
      {/each}
      <label class="cell level">
        <span>{t('eq.level')}</span>
        <b>{Math.round(p[EQ_LEVEL])}</b>
        <input type="range" min="0" max="100" step="1" value={p[EQ_LEVEL]} style:--p="{p[EQ_LEVEL]}%"
               oninput={(e) => globals.setEq(EQ_LEVEL, Number(e.currentTarget.value))} />
      </label>
    </div>
  {/if}
</section>

<style>
  .eq { display: flex; flex-direction: column; }
  header { display: flex; align-items: center; gap: 10px; margin-bottom: 16px; flex-wrap: wrap; }
  .ttl { display: flex; flex-direction: column; margin-right: auto; min-width: 0; }
  h2 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 15px; color: var(--second); }
  .pill {
    display: inline-flex; align-items: center; gap: 8px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--surface); font: 600 15px var(--f-display); color: var(--primary);
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover { background: var(--raised); }
  .seg { display: flex; gap: 2px; height: 32px; padding: 3px; border-radius: 16px; background: var(--surface); }
  .seg button {
    padding: 0 12px; border-radius: 13px; font: 600 15px var(--f-display); color: var(--second);
    transition: background 0.15s, color 0.15s;
  }
  .seg button:hover:not(.on) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  /* the EQ's own switch: on is amber, as on the pedal */
  .seg button.lit.on { background: var(--accent); color: var(--on-fill); }
  .stname { font-size: 14px; color: var(--second); white-space: nowrap; }
  .seg.small { height: 30px; }
  .seg.small button { font-size: 14px; padding: 0 10px; }

  .profiles { display: grid; grid-template-columns: repeat(5, minmax(0, 1fr)); gap: 6px; margin-bottom: 10px; }
  .profiles button {
    display: flex; align-items: center; gap: 8px; height: 34px; padding: 0 12px; border-radius: 10px; min-width: 0;
    background: var(--surface); font: 600 14px var(--f-display); color: var(--primary); white-space: nowrap;
    overflow: hidden; text-overflow: ellipsis;
  }
  .profiles button small { font: 500 12px var(--f-display); color: var(--quiet); }
  .profiles button:hover:not(.on) { background: var(--raised); }
  .profiles button.on { background: var(--accent-bg); color: var(--accent); }
  .profiles button.dim:not(.on) { color: var(--second); }
  .profline { display: flex; align-items: center; gap: 10px; margin-bottom: 12px; flex-wrap: wrap; }
  .profline .grow { flex: 1; }
  .profline select.pill { appearance: none; cursor: pointer; }
  .pill:disabled { opacity: 0.5; cursor: default; }
  .name { height: 32px; width: 160px; padding: 0 12px; border-radius: 16px; background: var(--surface); color: var(--primary);
          font: 600 15px var(--f-display); border: 1px solid var(--accent); }
  .warn { margin: -4px 0 12px; font-size: 14px; color: var(--warn, var(--accent)); }
  .card { border-radius: 12px; background: var(--bg); padding: 12px 12px 4px; }
  .graph { display: block; width: 100%; height: 230px; touch-action: none; }
  .grid { stroke: var(--surface); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .zero { stroke: var(--raised); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .area { fill: var(--accent); opacity: 0.14; }
  .mine { fill: none; stroke: var(--second); stroke-width: 1.5; stroke-dasharray: 4 4; vector-effect: non-scaling-stroke; opacity: 0.6; }
  .total { fill: none; stroke: var(--accent); stroke-width: 2.5; vector-effect: non-scaling-stroke; }
  .off .area { opacity: 0.04; }
  .off .total { stroke: var(--quiet); }
  .handle { cursor: grab; }
  .handle circle { fill: var(--bg); stroke: var(--accent); stroke-width: 2; vector-effect: non-scaling-stroke; }
  .handle text { font: 700 12px var(--f-display); fill: var(--primary); text-anchor: middle; pointer-events: none; }
  .handle.dim circle { stroke: var(--quiet); fill: var(--deep); }
  .handle.dim text { fill: var(--quiet); }
  .handle.sel circle { fill: var(--accent); stroke: var(--accent); }
  .handle.sel text { fill: var(--on-fill); }
  .off .handle:not(.sel) circle { stroke: var(--quiet); }
  .axis { position: relative; height: 22px; font: 500 12px var(--f-display); color: var(--quiet); }
  .axis span { position: absolute; top: 3px; transform: translateX(-50%); }

  .stripline { display: flex; align-items: center; gap: 10px; margin-top: 14px; }
  .strip { display: flex; flex-wrap: wrap; gap: 6px; margin-right: auto; }
  .strip button {
    display: inline-flex; align-items: center; gap: 7px; height: 32px; padding: 0 12px; border-radius: 16px;
    background: var(--surface); font: 600 15px var(--f-display); color: var(--quiet); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .strip button.lit { color: var(--primary); }
  .strip button:hover:not(.sel) { background: var(--raised); }
  .strip button.sel { background: var(--accent-bg); color: var(--accent); }
  .strip i { width: 6px; height: 6px; border-radius: 50%; background: var(--faint); }
  .strip .lit i { background: var(--accent); }

  .params { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; margin-top: 14px; }
  .cell { display: flex; flex-direction: column; gap: 2px; padding: 14px 16px 12px; border-radius: 12px; background: var(--surface); cursor: pointer; }
  .cell span { font-size: 14px; color: var(--second); }
  .cell b { font: 600 26px/32px var(--f-display); color: var(--primary); }
  .cell b small { margin-left: 4px; font: 500 14px var(--f-display); color: var(--quiet); }
  .dimmed .cell:not(.level) b { color: var(--quiet); }
  /* a thin track filled in amber up to the value */
  input[type='range'] {
    -webkit-appearance: none; appearance: none; width: 100%; height: 16px; margin: 4px 0 0; background: transparent; cursor: pointer;
  }
  input[type='range']::-webkit-slider-runnable-track {
    height: 4px; border-radius: 2px;
    background: linear-gradient(to right, var(--accent) var(--p, 0%), var(--raised) var(--p, 0%));
  }
  input[type='range']::-webkit-slider-thumb {
    -webkit-appearance: none; appearance: none; width: 14px; height: 14px; margin-top: -5px; border-radius: 50%;
    background: var(--thumb); box-shadow: 0 1px 3px rgba(0, 0, 0, 0.5); opacity: 0; transition: opacity 0.15s;
  }
  .cell:hover input[type='range']::-webkit-slider-thumb, input[type='range']:focus-visible::-webkit-slider-thumb { opacity: 1; }
  @media (max-width: 960px) { .params { grid-template-columns: repeat(2, minmax(0, 1fr)); } }
</style>
