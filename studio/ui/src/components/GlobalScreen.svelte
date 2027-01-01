<!--
  THESIS: the pedal's GLOBAL screen, one section at a time: the sections in a sidebar (each with what it is set to
  now), the chosen one alone on the right with room for its settings. The global EQ is a section of its own, drawn
  like the pedal draws it. Each change is heard at once; the pedal stores it 2 s after the last one.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import EqPanel from './EqPanel.svelte';
  import { CARDS, knobOnly, type Card, type Row } from '../lib/globalset';
  import type { IconName } from '../lib/menus';
  import { globals } from '../lib/globals.svelte';
  import { i18n, num, t, type MsgKey } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';

  $effect(() => {
    untrack(() => {
      // the demonstration's ?section= (design reviews, screenshots)
      const sec = studio.link?.transport === 'demonstração' ? new URLSearchParams(location.search).get('section') : null;
      if (sec) globals.section = sec;
      void globals.enter();
    });
  });

  /** what each section is for, under its title */
  const ABOUT: Record<string, MsgKey> = {
    eq: 'global.about_eq', io: 'global.about_io', tuner: 'global.about_tuner', usb: 'global.about_usb',
    jack: 'global.about_jack', midi: 'global.about_midi', presets: 'global.about_presets', screen: 'global.about_screen',
    exp: 'global.about_exp', system: 'global.about_system',
  };
  const about = (id: string) => (ABOUT[id] ? t(ABOUT[id]) : '');
  /** a card's rows the pedal has (an optional one only when the pedal reports it) */
  const rowsOf = (c: Card) => c.rows.filter((r) => !r.optional || !!globals.values?.[r.name]);

  // SISTEMA: read every two seconds while open
  $effect(() => {
    if (globals.section === 'system') untrack(() => void globals.watchSystem());
    else untrack(() => globals.stopSystem());
    return () => globals.stopSystem();
  });
  const TEMP_LO = 20, TEMP_HI = 95;           // the bar: room to the part's limit (consumer grade, 95 °C)
  const deg = (c: number | null, n = 1) => (c === null ? '—' : `${num(c, n)} °C`);
  const at = (t: number) => Math.min(100, Math.max(0, ((t - TEMP_LO) / (TEMP_HI - TEMP_LO)) * 100));
  const now = $derived(globals.temp('cpu_temp'));
  const tmax = $derived(globals.temp('cpu_temp_max'));
  const tmin = $derived(globals.temp('cpu_temp_min'));
  const tone = $derived(now === null ? '' : now >= 85 ? 'hot' : now >= 70 ? 'warm' : 'ok');
  // the history since SISTEMA opened: a line on a fixed 20 .. 95 °C scale would flatten it; its own range, padded
  let histW = $state(600);
  const HH = 120, HP = { l: 46, r: 12, t: 10, b: 20 };
  const hist = $derived.by(() => {
    const h = globals.history;
    if (h.length < 2) return null;
    const vs = h.map((p) => p.v);
    const lo = Math.floor(Math.min(...vs) - 1), hi = Math.ceil(Math.max(...vs) + 1);
    const t0 = h[0].t, t1 = h[h.length - 1].t, w = Math.max(100, histW) - HP.l - HP.r, hh = HH - HP.t - HP.b;
    const x = (t: number) => HP.l + ((t - t0) / Math.max(1, t1 - t0)) * w;
    const y = (v: number) => HP.t + hh - ((v - lo) / Math.max(0.1, hi - lo)) * hh;
    return { lo, hi, w, hh, x, y, mins: (t1 - t0) / 60000, line: h.map((p) => `${x(p.t).toFixed(1)},${y(p.v).toFixed(1)}`).join(' ') };
  });
  let hover = $state<number | null>(null);
  function histMove(e: PointerEvent) {
    const h = globals.history, g = hist;
    if (!g) return;
    const r = (e.currentTarget as SVGElement).getBoundingClientRect();
    const px = e.clientX - r.left;
    let best = 0;
    for (let k = 1; k < h.length; k++) if (Math.abs(g.x(h[k].t) - px) < Math.abs(g.x(h[best].t) - px)) best = k;
    hover = best;
  }

  const v = (name: string) => globals.value(name);
  const s = (name: string) => globals.values?.[name];
  let lastBpm = 120;
  function tempo(onOff: boolean) {
    if (onOff) globals.set('tempo', v('tempo') || lastBpm);
    else {
      if (v('tempo')) lastBpm = v('tempo');
      globals.set('tempo', 0);
    }
  }

  /** a setting's value as words (the sidebar's summaries, the ranges' readouts) */
  function valueText(r: Row): string {
    const c = r.control, n = v(r.name);
    switch (c.kind) {
      case 'choice': return c.options[n] ?? '–';
      case 'switch': return n ? c.on : c.off;
      case 'list': return c.options.find(([x]) => x === n)?.[1] ?? '–';
      case 'range': return c.fmt ? c.fmt(n) : `${n}${c.unit ? ` ${c.unit}` : ''}`;
      case 'tempo': return n ? `${n} BPM` : t('global.off');
      case 'exp': return `${v(`exp${c.pedal}_min`)} – ${v(`exp${c.pedal}_max`)}`;
    }
  }
  function summary(id: string): string {
    if (id === 'eq') return v('eq_on') ? t('global.on') : t('global.off');
    if (id === 'system') return globals.hasTemp ? `CPU ${deg(globals.temp('cpu_temp'))}` : `waveod ${studio.hello?.version ?? ''}`;
    const card = CARDS.find((c) => c.id === id)!, rows = rowsOf(card);
    return (id === 'exp' ? rows : rows.slice(0, 2)).map(valueText).join(' · ');
  }

  /** the cards the pedal has settings for (an older waveod: no Volumes) */
  const cards = $derived(CARDS.filter((c) => rowsOf(c).length > 0));
  // getters: the titles follow the language
  const SECTIONS = $derived<{ id: string; title: string; icon: IconName }[]>([
    { id: 'eq', get title() { return t('eq.title'); }, icon: 'sliders' },
    ...cards.map((c) => ({ id: c.id, get title() { return c.title; }, icon: c.icon })),
    { id: 'system', get title() { return t('global.sec_system'); }, icon: 'chip' },
  ]);
  /** the section shown: the one chosen, or the EQ when this pedal has not got it */
  const sec = $derived(SECTIONS.some((x) => x.id === globals.section) ? globals.section : 'eq');
  const card = $derived<Card | undefined>(cards.find((c) => c.id === sec));
  const current = $derived(SECTIONS.find((x) => x.id === sec) ?? SECTIONS[0]);
  /** an output MASTER alone sets: its level shown, not changed from here */
  const locked = (r: Row) => knobOnly(r.name, globals.values?.master_out?.value);

  function navKey(e: KeyboardEvent) {
    const d = e.key === 'ArrowDown' ? 1 : e.key === 'ArrowUp' ? -1 : 0;
    if (!d) return;
    e.preventDefault();
    const i = SECTIONS.findIndex((x) => x.id === sec);
    const next = SECTIONS[(i + d + SECTIONS.length) % SECTIONS.length];
    globals.section = next.id;
    (e.currentTarget as HTMLElement).querySelector<HTMLElement>(`[data-id="${next.id}"]`)?.focus();
  }
</script>

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>{t('tab.global')}</h1>
      <span class="sub">{t('global.sub')}</span>
    </div>
    {#if globals.sending}<span class="busy">{t('global.sending')}</span>{/if}
  </header>

  {#if globals.error}
    <div class="old">
      <p>{globals.error}</p>
      <button class="primary" onclick={() => studio.show('pedal')}>{t('global.go_pedal')}</button>
    </div>
  {:else if !globals.values}
    <p class="loading">{t('global.loading')}</p>
  {:else}
    <div class="body">
      <div class="sections" role="tablist" aria-label={t('global.sections')} aria-orientation="vertical" tabindex="-1" onkeydown={navKey}>
        {#each SECTIONS as x (x.id)}
          <button class={['sec', { on: sec === x.id }]} data-id={x.id} role="tab" aria-selected={sec === x.id}
                  tabindex={sec === x.id ? 0 : -1}
                  onclick={() => (globals.section = x.id)}>
            <span class="ic"><Icon name={x.icon} size={18} stroke={2} /></span>
            <span class="tx"><b>{x.title}</b><small>{summary(x.id)}</small></span>
          </button>
        {/each}
      </div>

      <div class="page" role="tabpanel" aria-label={current.title}>
        {#if sec === 'eq'}
          <EqPanel />
        {:else if sec === 'system'}
          <header class="head">
            <h2>{t('global.sec_system')}</h2>
            <p>{about('system')}</p>
          </header>
          {#if !globals.hasTemp}
            <p class="note">{t('global.no_temp', { version: studio.hello?.version ?? '?' })}</p>
          {:else}
            <div class="temp {tone}">
              <div class="big"><b>{deg(now)}</b><span>{t('global.cpu_now')}</span></div>
              <dl>
                <div><dt>{t('global.temp_max')}</dt><dd>{deg(tmax)}</dd></div>
                <div><dt>{t('global.temp_min')}</dt><dd>{deg(tmin)}</dd></div>
              </dl>
            </div>
            <div class="tbar {tone}" role="meter" aria-label={t('global.cpu_temp')} aria-valuemin={TEMP_LO} aria-valuemax={TEMP_HI}
                 aria-valuenow={now ?? undefined}>
              {#if tmin !== null && tmax !== null}<span class="span" style:left="{at(tmin)}%" style:width="{Math.max(0.5, at(tmax) - at(tmin))}%" title={t('global.span_title')}></span>{/if}
              {#if now !== null}<span class="fill" style:width="{at(now)}%"></span>{/if}
              <i class="limit" style:left="{at(85)}%" title={t('global.limit_title')}></i>
            </div>
            <div class="tscale" aria-hidden="true"><span>{TEMP_LO} °C</span><span class="mark" style:left="{at(85)}%">85</span><span>{TEMP_HI} °C</span></div>
            <p class="hint">{t('global.temp_hint')}</p>

            <figure class="hist">
              <figcaption>{t('global.since_open')}{hist ? ` · ${Math.max(1, Math.round(hist.mins))} min` : ''}</figcaption>
              <div class="plot" bind:clientWidth={histW}>
              {#if hist}
                <svg width={Math.max(100, histW)} height={HH} role="img" aria-label={t('global.hist_aria')}
                     onpointermove={histMove} onpointerleave={() => (hover = null)}>
                  <line class="grid" x1={HP.l} x2={HP.l + hist.w} y1={hist.y(hist.hi)} y2={hist.y(hist.hi)} />
                  <line class="grid" x1={HP.l} x2={HP.l + hist.w} y1={hist.y(hist.lo)} y2={hist.y(hist.lo)} />
                  <text class="ax" x={HP.l - 6} y={hist.y(hist.hi) + 4} text-anchor="end">{hist.hi} °C</text>
                  <text class="ax" x={HP.l - 6} y={hist.y(hist.lo) + 4} text-anchor="end">{hist.lo} °C</text>
                  <polyline class="line" points={hist.line} />
                  {#if hover !== null && globals.history[hover]}
                    {const p = $derived(globals.history[hover])}
                    <line class="cross" x1={hist.x(p.t)} x2={hist.x(p.t)} y1={HP.t} y2={HP.t + hist.hh} />
                    <circle class="dot" cx={hist.x(p.t)} cy={hist.y(p.v)} r="4" />
                  {/if}
                </svg>
                {#if hover !== null && globals.history[hover]}
                  {const p = $derived(globals.history[hover])}
                  <span class="htip" style:left="{Math.min(hist.x(p.t), Math.max(100, histW) - 160)}px">{new Date(p.t).toLocaleTimeString(i18n.lang)} · {deg(p.v)}</span>
                {/if}
              {:else}
                <p class="hint">{t('global.reading')}</p>
              {/if}
              </div>
            </figure>
          {/if}
        {:else if card}
          <header class="head">
            <h2>{card.title}</h2>
            <p>{about(card.id)}</p>
          </header>
          <div class="rows">
            {#each rowsOf(card) as r (r.name)}
              {const c = $derived(r.control)}
              <div class="row">
                <div class="what">
                  <span class="t">{r.title}</span>
                  {#if locked(r)}<span class="h">{t('global.vol_on_master')}</span>
                  {:else if r.hint}<span class="h">{r.hint}</span>{/if}
                </div>
                <div class="ctl">
                  {#if c.kind === 'choice' && c.options.length <= 4}
                    <div class="seg" role="radiogroup" aria-label={r.title}>
                      {#each c.options as o, n (n)}
                        <button role="radio" aria-checked={v(r.name) === n} class={{ on: v(r.name) === n }}
                                onclick={() => globals.set(r.name, n)}>{o}</button>
                      {/each}
                    </div>
                  {:else if c.kind === 'choice'}
                    <select value={v(r.name)} aria-label={r.title} onchange={(e) => globals.set(r.name, Number(e.currentTarget.value))}>
                      {#each c.options as o, n (n)}<option value={n}>{o}</option>{/each}
                    </select>
                  {:else if c.kind === 'switch'}
                    <div class="seg" role="radiogroup" aria-label={r.title}>
                      <button role="radio" aria-checked={!v(r.name)} class={{ on: !v(r.name) }} onclick={() => globals.set(r.name, 0)}>{c.off}</button>
                      <button role="radio" aria-checked={!!v(r.name)} class={{ on: !!v(r.name) }} onclick={() => globals.set(r.name, 1)}>{c.on}</button>
                    </div>
                  {:else if c.kind === 'list'}
                    <select value={v(r.name)} aria-label={r.title} onchange={(e) => globals.set(r.name, Number(e.currentTarget.value))}>
                      {#each c.options as [val, label] (val)}<option value={val}>{label}</option>{/each}
                    </select>
                  {:else if c.kind === 'range' && s(r.name)}
                    {const x = $derived(s(r.name)!)}
                    <div class={['range', { locked: locked(r) }]}>
                      <input type="range" min={x.min} max={x.max} step={x.step} value={x.value} aria-label={r.title} style:--p="{((x.value - x.min) / Math.max(1e-9, x.max - x.min)) * 100}%"
                             disabled={locked(r)}
                             oninput={(e) => globals.set(r.name, Number(e.currentTarget.value))} />
                      <b>{valueText(r)}</b>
                    </div>
                  {:else if c.kind === 'tempo'}
                    <div class="range">
                      <div class="seg" role="radiogroup" aria-label={r.title}>
                        <button role="radio" aria-checked={!v('tempo')} class={{ on: !v('tempo') }} onclick={() => tempo(false)}>{t('global.off')}</button>
                        <button role="radio" aria-checked={!!v('tempo')} class={{ on: !!v('tempo') }} onclick={() => tempo(true)}>{t('global.on')}</button>
                      </div>
                      {#if v('tempo')}
                        <input type="range" min="40" max="300" step="1" value={v('tempo')} aria-label="BPM" style:--p="{((v('tempo') - 40) / 260) * 100}%"
                               oninput={(e) => globals.set('tempo', Number(e.currentTarget.value))} />
                        <b>{v('tempo')} BPM</b>
                      {/if}
                    </div>
                  {:else if c.kind === 'exp'}
                    {const lo = $derived(v(`exp${c.pedal}_min`))}
                    {const hi = $derived(v(`exp${c.pedal}_max`))}
                    <div class="range">
                      <span class="cal" aria-hidden="true"><i style:left="{(lo / 255) * 100}%" style:width="{Math.max(2, ((hi - lo) / 255) * 100)}%"></i></span>
                      <b>{lo} – {hi}</b>
                    </div>
                  {/if}
                </div>
              </div>
            {/each}
          </div>
          {#if card.note}<p class="note">{card.note}</p>{/if}
        {/if}
        {#if sec !== 'system'}<p class="keeps">{t('global.keeps')}</p>{/if}
      </div>
    </div>
  {/if}
</div>

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 12px; padding: 8px 20px 14px; }
  .title { display: flex; align-items: baseline; gap: 14px; margin-right: auto; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .busy { font-size: 14px; color: var(--accent); }
  .loading { margin: 40px auto; color: var(--second); }
  .old { margin: 40px auto; max-width: 560px; text-align: center; color: var(--second); line-height: 1.5; }
  .old .primary {
    height: 36px; padding: 0 18px; border-radius: 18px; background: var(--accent); color: var(--on-fill);
    font: 600 15px/1 var(--f-display);
  }

  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }
  /* the sections: on the ground, the chosen one raised to the surface grey */
  .sections { flex: none; width: 280px; overflow-y: auto; display: flex; flex-direction: column; gap: 2px; }
  .sec {
    display: flex; align-items: center; gap: 12px; width: 100%; min-height: 54px; padding: 8px 12px; border-radius: 12px;
    text-align: left; color: var(--primary); transition: background 0.15s;
  }
  .sec:hover:not(.on) { background: var(--sunk); }
  .sec.on { background: var(--surface); }
  .ic { flex: none; width: 22px; display: grid; place-items: center; color: var(--second); }
  .sec.on .ic { color: var(--accent); }
  .tx { display: flex; flex-direction: column; min-width: 0; }
  .tx b { font: 600 16px var(--f-display); }
  .tx small { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }

  .page { flex: 1; min-width: 0; overflow-y: auto; padding: 20px 24px 28px; border-radius: 16px; background: var(--sunk); }
  .head { margin-bottom: 16px; max-width: 760px; }
  h2 { margin: 0; font: 600 26px/30px var(--f-display); }
  .head p { margin: 4px 0 0; font-size: 15px; line-height: 1.45; color: var(--second); }
  .rows { max-width: 760px; border-radius: 12px; background: var(--surface); padding: 4px 20px; }
  .row { display: flex; align-items: center; justify-content: space-between; gap: 20px; min-height: 60px; padding: 10px 0; border-top: 1px solid var(--deep); }
  .row:first-child { border-top: 0; }
  .what { display: flex; flex-direction: column; gap: 2px; min-width: 0; }
  .t { font: 600 16px var(--f-display); }
  .h { font-size: 13px; color: var(--second); }
  .ctl { flex: none; }
  .seg { display: flex; gap: 2px; height: 32px; padding: 3px; border-radius: 16px; background: var(--sunk); }
  .seg button {
    padding: 0 12px; border-radius: 13px; font: 600 15px var(--f-display); color: var(--second); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .seg button:hover:not(.on) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  select {
    height: 32px; min-width: 180px; padding: 0 10px; border-radius: 10px; background: var(--sunk); color: var(--primary);
    border: 0; font: 600 15px var(--f-display); cursor: pointer;
  }
  .range { display: flex; align-items: center; gap: 12px; }
  .range b { min-width: 70px; text-align: right; font: 600 16px var(--f-display); }
  /* a thin track filled in amber up to the value */
  input[type='range'] {
    -webkit-appearance: none; appearance: none; width: 200px; height: 18px; background: transparent; cursor: pointer;
  }
  input[type='range']::-webkit-slider-runnable-track {
    height: 4px; border-radius: 2px;
    background: linear-gradient(to right, var(--accent) var(--p, 0%), var(--raised) var(--p, 0%));
  }
  input[type='range']::-webkit-slider-thumb {
    -webkit-appearance: none; appearance: none; width: 14px; height: 14px; margin-top: -5px; border-radius: 50%;
    background: var(--thumb); box-shadow: 0 1px 3px rgba(0, 0, 0, 0.5);
  }
  /* an output MASTER alone sets: grey, as the pedal's card */
  .range.locked b { color: var(--second); }
  .range.locked input[type='range'] { cursor: default; }
  .range.locked input[type='range']::-webkit-slider-runnable-track {
    background: linear-gradient(to right, var(--second) var(--p, 0%), var(--raised) var(--p, 0%));
  }
  .range.locked input[type='range']::-webkit-slider-thumb { visibility: hidden; }
  .cal { position: relative; width: 200px; height: 4px; border-radius: 2px; background: var(--raised); }
  .cal i { position: absolute; top: 0; bottom: 0; border-radius: 2px; background: var(--accent); }
  .note { max-width: 760px; margin: 12px 2px 0; font-size: 15px; color: var(--second); }
  .keeps { margin: 20px 2px 0; font-size: 14px; color: var(--quiet); }

  /* System */
  .temp { display: flex; align-items: flex-end; gap: 40px; max-width: 760px; margin: 8px 0 16px; }
  .temp .big { display: flex; flex-direction: column; gap: 4px; }
  .temp .big b { font: 600 56px/1 var(--f-display); color: var(--primary); }
  .temp .big span { font-size: 14px; color: var(--second); }
  .temp.warm .big b { color: var(--accent); }
  .temp.hot .big b { color: var(--error); }
  .temp dl { display: flex; gap: 32px; margin: 0 0 6px; }
  .temp dl div { display: flex; flex-direction: column; gap: 2px; }
  .temp dt { font-size: 13px; color: var(--quiet); }
  .temp dd { margin: 0; font: 600 18px var(--f-display); }
  .tbar { position: relative; max-width: 760px; height: 12px; border-radius: 6px; background: var(--surface); }
  .tbar .span { position: absolute; top: 0; bottom: 0; border-radius: 6px; background: var(--raised); }
  .tbar .fill { position: absolute; left: 0; top: 4px; bottom: 4px; border-radius: 2px; background: var(--ok); }
  .tbar.warm .fill { background: var(--accent); }
  .tbar.hot .fill { background: var(--error); }
  .tbar .limit { position: absolute; top: -4px; bottom: -4px; width: 2px; margin-left: -1px; background: var(--error); border-radius: 1px; opacity: 0.7; }
  .tscale { position: relative; display: flex; justify-content: space-between; max-width: 760px; margin: 5px 0 0; font-size: 13px; color: var(--quiet); }
  .tscale .mark { position: absolute; transform: translateX(-50%); color: var(--error); opacity: 0.8; }
  .hint { max-width: 760px; margin: 12px 2px 0; font-size: 14px; line-height: 1.45; color: var(--second); }
  .hist { position: relative; max-width: 760px; margin: 22px 0 0; padding: 14px 16px 10px; border-radius: 12px; background: var(--bg); }
  .hist figcaption { font-size: 13px; color: var(--quiet); margin-bottom: 6px; }
  .hist .plot { position: relative; }
  .hist svg { display: block; }
  .hist .grid { stroke: var(--surface); stroke-width: 1; }
  .hist .ax { font: 500 12px var(--f-display); fill: var(--quiet); }
  .hist .line { fill: none; stroke: var(--accent); stroke-width: 2; stroke-linejoin: round; }
  .hist .cross { stroke: var(--second); stroke-width: 1; }
  .hist .dot { fill: var(--accent); stroke: var(--bg); stroke-width: 2; }
  .htip {
    position: absolute; top: 4px; margin-left: 10px; white-space: nowrap; pointer-events: none; padding: 4px 10px;
    border-radius: 10px; background: var(--raised); font: 600 13px var(--f-display);
  }
  @media (max-width: 1240px) { .sections { width: 230px; } input[type='range'], .cal { width: 150px; } }
</style>
