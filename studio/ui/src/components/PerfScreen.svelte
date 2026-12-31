<!--
  Desempenho: what the pedal's CPU spends, in cycles of its 64-frame block (protocol 11). On top the preset
  playing, as it plays: one bar for the block (each slot in its menu's colour, the firmware around them, the room
  left) and the slots in chain order. Below, an effect measured on its own (a model of the pedal, or a module file
  read from the disk at every run, never written to the flash): runs kept to compare against a reference, the CRC
  saying whether two runs computed the same output.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import { menuInfo, MENUS } from '../lib/menus';
  import { i18n, num, t, tn } from '../lib/i18n.svelte';
  import { blockUse, perf, sameTarget, sectionName, type Run } from '../lib/perf.svelte';
  import { studio } from '../lib/store.svelte';
  import { CHAIN_SECTION } from '../lib/types';

  $effect(() => {
    untrack(() => perf.enter());
    return () => perf.leave();
  });
  $effect(() => { void studio.ensureCatalog(perf.menu); });

  // ---------------------------------------------------------------- numbers
  const comma = (v: number, n = 1) => num(v, n);
  const kc = (v: number) => (v >= 1e6 ? `${comma(v / 1e6, 2)} M` : v >= 1e4 ? `${comma(v / 1e3, 1)} k` : `${Math.round(v)}`);
  const pct = (v: number, n = 1) => `${comma(100 * v, n)}%`;
  const bytes = (n: number) => (n >= 1024 ? `${comma(n / 1024, 1)} KB` : `${n} B`);
  const time = (s: number) => new Date(s * 1000).toLocaleTimeString(i18n.lang);

  // ---------------------------------------------------------------- the preset playing
  const p = $derived(perf.profile);
  const use = $derived(p ? blockUse(p) : null);
  const share = $derived(use ? use.whole / use.budget : 0);
  const tone = $derived(share > 1 ? 'over' : share > 0.85 ? 'near' : 'ok');
  function blockName(slot: number, menu: number, id: number) {
    const b = studio.rig?.blocks.find((x) => x.slot === slot && x.id === id);
    return b?.name ?? studio.catalogs[menu]?.find((i) => i.id === id)?.name ?? `0x${id.toString(16).toUpperCase()}`;
  }
  const rows = $derived(p ? p.slots.map((s) => ({ ...s, name: blockName(s.slot, s.menu, s.id), info: menuInfo(s.menu) })) : []);
  const top = $derived(rows.reduce((a, r) => Math.max(a, r.max), 1));
  let hot = $state<string | null>(null);     // the hovered segment / row: 's<slot>' or 'fw'
  let tip = $state<{ x: number; text: string } | null>(null);
  let showSections = $state(false);

  function segTip(e: PointerEvent, key: string, text: string) {
    const bar = (e.currentTarget as HTMLElement).parentElement!.getBoundingClientRect();
    hot = key;
    tip = { x: e.clientX - bar.left, text };
  }

  // the history: the whole block's share over the last readings
  const spark = $derived.by(() => {
    const h = perf.history;
    if (h.length < 2) return '';
    const hi = Math.max(1, ...h);
    return h.map((v, k) => `${(k / (h.length - 1)) * 160},${30 - (v / hi) * 28}`).join(' ');
  });

  // ---------------------------------------------------------------- the bench
  const menus = MENUS.filter((m) => m.menu <= 15);
  const items = $derived((studio.catalogs[perf.menu] ?? []).filter((i) => i.kind !== 'missing'));
  $effect(() => {
    const list = items;
    if (list.length && !list.some((i) => i.index === perf.index)) untrack(() => (perf.index = list[0].index));
  });
  const ref = $derived(perf.refRun);
  const shown = $derived(perf.runs.find((r) => r.id === perf.shown) ?? null);
  const BLOCKS = [200, 1000, 2000];

  function delta(r: Run) {
    if (!ref || ref.id === r.id || r.result.emu) return '';
    const d = Math.round(1000 * (r.result.median / ref.result.median - 1)) / 10;
    return d === 0 ? `${comma(0, 1)}%` : `${d > 0 ? '+' : ''}${comma(d, 1)}%`;
  }
  function crcMark(r: Run) {
    if (!ref || ref.id === r.id) return 'ref';
    if (r.result.bypass !== ref.result.bypass) return '';
    return r.result.crc === ref.result.crc ? 'same' : 'diff';
  }

  // the chart of the shown run's blocks
  let chartW = $state(800);
  const CH = 150, PAD = { l: 52, r: 112, t: 10, b: 20 };
  const chart = $derived.by(() => {
    const r = shown?.result;
    if (!r || !r.cycles.length) return null;
    const c = r.cycles;
    const lo = Math.min(...c) * 0.97, hi = Math.max(...c) * 1.02;
    const w = Math.max(200, chartW) - PAD.l - PAD.r, h = CH - PAD.t - PAD.b;
    const x = (k: number) => PAD.l + (c.length > 1 ? (k / (c.length - 1)) * w : w / 2);
    const y = (v: number) => PAD.t + h - ((v - lo) / Math.max(1, hi - lo)) * h;
    return { c, x, y, lo, hi, w, h, line: c.map((v, k) => `${x(k).toFixed(1)},${y(v).toFixed(1)}`).join(' '), r };
  });
  let cross = $state<number | null>(null);
  function chartMove(e: PointerEvent) {
    if (!chart) return;
    const r = (e.currentTarget as SVGElement).getBoundingClientRect();
    const k = Math.round(((e.clientX - r.left - PAD.l) / chart.w) * (chart.c.length - 1));
    cross = k >= 0 && k < chart.c.length ? k : null;
  }
</script>

<div class="screen">
  <header class="tools">
    <h1>{t('tab.perf')}</h1>
    <span class="sub">{t('perf.sub')}</span>
  </header>

  {#if !perf.supported}
    <div class="body"><section class="panel"><p class="note">{t('perf.unsupported', { protocol: studio.hello?.protocol ?? '?' })}</p></section></div>
  {:else}
  <div class="body">
    <div class="main">
      {#if perf.emu}
        <p class="emu"><b>{t('perf.emu_label')}</b> {t('perf.emu_text')}</p>
      {/if}

      <!-- ============================================================ the preset playing -->
      <section class="panel" aria-label={t('perf.playing')}>
        <div class="head">
          <h2>{t('perf.playing')}</h2>
          <div class="liveset">
            {#if !perf.live}
              <button class="pill" disabled={perf.reading} onclick={() => perf.readOnce()}>{perf.reading ? t('perf.reading') : t('perf.read_now')}</button>
            {/if}
            <button class="toggle" class:on={perf.live} role="switch" aria-checked={perf.live} onclick={() => perf.setLive(!perf.live)}
                    title={t('perf.live_title')}>
              <span class="dot"></span>{perf.live ? t('perf.live') : t('perf.stopped')}
            </button>
          </div>
        </div>

        {#if p && use}
          <div class="hero">
            <div class="big {tone}"><b>{pct(share)}</b><span>{t('perf.of_block')}</span></div>
            <dl class="facts">
              <div><dt>{t('perf.effects')}</dt><dd>{kc(use.slots)} <em>{pct(use.slots / use.budget)}</em></dd></div>
              <div><dt>{t('perf.firmware')}</dt><dd>{kc(use.firmware)} <em>{pct(use.firmware / use.budget)}</em></dd></div>
              <div><dt>{t('perf.room')}</dt><dd>{kc(Math.max(0, use.budget - use.whole))} <em>{pct(Math.max(0, 1 - share))}</em></dd></div>
              <div><dt>{t('perf.worst')}</dt><dd>{comma(p.worst_ms, 2)} ms <em>{pct(p.worst_ms / 1.4512)}</em></dd></div>
            </dl>
            {#if spark}
              <figure class="spark" aria-label={t('perf.spark_aria')}>
                <svg width="160" height="32" viewBox="0 0 160 32" aria-hidden="true"><polyline points={spark} /></svg>
                <figcaption>{tn('perf.last_readings', perf.history.length)}</figcaption>
              </figure>
            {/if}
          </div>

          <div class="budget" role="img" aria-label={t('perf.budget_aria', { effects: pct(use.slots / use.budget), firmware: pct(use.firmware / use.budget) })}
               onpointerleave={() => { hot = null; tip = null; }}>
            <div class="fill" style:width="{Math.min(100, 100 * share)}%">
              {#each rows as r (r.slot)}
                <span class="part" class:hot={hot === `s${r.slot}`} style:flex={Math.max(r.mean, 1)} style:background={r.info.color}
                      role="presentation"
                      onpointermove={(e) => segTip(e, `s${r.slot}`, `${r.info.tag} ${r.name} · ${kc(r.mean)} · ${pct(r.mean / use.budget)}`)}></span>
              {/each}
              <span class="part fw" class:hot={hot === 'fw'} style:flex={Math.max(use.firmware, 1)} role="presentation"
                    onpointermove={(e) => segTip(e, 'fw', `${t('perf.firmware')} · ${kc(use.firmware)} · ${pct(use.firmware / use.budget)}`)}></span>
            </div>
            {#if use.worst > 0}<i class="worst" style:left="{Math.min(100, (100 * use.worst) / use.budget)}%" title={t('perf.worst')}></i>{/if}
            <i class="limit" style:left="{(100 * use.limit) / use.budget}%" title={t('perf.limit', { n: pct(use.limit / use.budget, 0) })}></i>
            {#if tip}<span class="tip" style:left="{tip.x}px">{tip.text}</span>{/if}
          </div>
          <p class="cut" style:width="{(100 * use.limit) / use.budget}%">{t('perf.limit', { n: pct(use.limit / use.budget, 0) })}</p>
          <div class="scale" aria-hidden="true"><span>0</span><span>25%</span><span>50%</span><span>75%</span><span>{t('perf.cycles', { n: kc(use.budget) })}</span></div>

          <div class="tcard">
            <table class="slots">
              <thead><tr><th>{t('perf.col_block')}</th><th class="n">{t('perf.col_mean')}</th><th class="n">{t('perf.col_max')}</th><th class="n">{t('perf.col_last')}</th><th class="n">{t('perf.col_use')}</th><th class="barcol"></th></tr></thead>
              <tbody>
                {#each rows as r (r.slot)}
                  <tr class:hot={hot === `s${r.slot}`} onpointerenter={() => (hot = `s${r.slot}`)} onpointerleave={() => (hot = null)}>
                    <td class="name" title={r.info.name}><i class="chip" style:background={r.info.color}></i>{r.name}</td>
                    <td class="n strong">{kc(r.mean)}</td>
                    <td class="n">{kc(r.max)}</td>
                    <td class="n">{kc(r.last)}</td>
                    <td class="n strong">{pct(r.mean / use.budget)}</td>
                    <td class="barcol"><span class="mini"><span style:width="{(100 * r.mean) / top}%" style:background={r.info.color}></span><i style:left="{(100 * r.max) / top}%"></i></span></td>
                  </tr>
                {:else}
                  <tr><td colspan="6" class="none">{t('perf.no_blocks')}</td></tr>
                {/each}
                <tr class="fwrow" class:hot={hot === 'fw'}>
                  <td class="name"><i class="chip fw"></i><button class="link" onclick={() => (showSections = !showSections)} aria-expanded={showSections}>
                    {t('perf.firmware')} <Icon name={showSections ? 'down' : 'next'} size={13} stroke={2.2} /></button></td>
                  <td class="n strong">{kc(use.firmware)}</td><td class="n"></td><td class="n"></td>
                  <td class="n strong">{pct(use.firmware / use.budget)}</td>
                  <td class="barcol"><span class="mini"><span class="fw" style:width="{Math.min(100, (100 * use.firmware) / Math.max(top, use.firmware))}%"></span></span></td>
                </tr>
                {#if showSections}
                  {#each p.sections as c, k (k)}
                    {#if k !== CHAIN_SECTION && c > 0}
                      <tr class="sec"><td>{sectionName(k)}</td><td class="n">{kc(c)}</td><td></td><td></td><td class="n">{pct(c / use.budget)}</td><td></td></tr>
                    {/if}
                  {/each}
                  <tr class="sec"><td>{t('perf.between')}</td><td class="n">{kc(use.between)}</td><td></td><td></td><td class="n">{pct(use.between / use.budget)}</td><td></td></tr>
                {/if}
              </tbody>
            </table>
          </div>
          <p class="small">{tn('perf.profile_note', p.blocks, { mhz: Math.round(p.core_hz / 1e6) })}</p>
        {:else}
          <p class="note">{t('pedal.reading')}</p>
        {/if}
      </section>

      <!-- ============================================================ the runs measured -->
      {#if perf.runs.length}
        <section class="panel" aria-label={t('perf.runs')}>
          <div class="head">
            <h2>{t('perf.runs')}</h2>
            <button class="pill" onclick={() => perf.clear()}><Icon name="trash" size={15} stroke={2} />{t('perf.clear')}</button>
          </div>
          <div class="tcard">
            <table class="runs">
              <thead><tr>
                <th>{t('perf.col_run')}</th><th class="n">{t('perf.col_median')}</th><th class="n wideonly">p99</th><th class="n">{t('perf.col_max')}</th><th class="n">{t('perf.col_use')}</th>
                <th class="n" title={t('perf.delta_title')}>Δ</th><th>CRC</th><th class="n wideonly">{t('perf.col_load')}</th><th class="n">{t('perf.col_memory')}</th><th></th>
              </tr></thead>
              <tbody>
                {#each perf.runs as r (r.id)}
                  {@const m = crcMark(r)}
                  {@const d = delta(r)}
                  <tr class:shown={perf.shown === r.id} onclick={() => (perf.shown = r.id)}>
                    <td>
                      <span class="name"><i class="chip" style:background={menuInfo(r.result.menu).color}></i><b>{r.label}</b>{#if r.result.cold}<span class="flag">{t('perf.flag_cold')}</span>{/if}{#if r.result.bypass}<span class="flag">{t('perf.flag_bypass')}</span>{/if}</span>
                      <small>{r.detail} · {tn('perf.n_blocks', r.result.blocks)}{#if r.result.build_s}{` · ${t('perf.built_in', { s: comma(r.result.build_s, 1) })}`}{/if} · {new Date(r.at).toLocaleTimeString(i18n.lang)}</small>
                    </td>
                    <td class="n strong">{kc(r.result.median)}</td>
                    <td class="n wideonly">{kc(r.result.p99)}</td>
                    <td class="n">{kc(r.result.max)}</td>
                    <td class="n strong">{r.result.emu ? '—' : pct(r.result.median / r.result.budget)}</td>
                    <td class="n delta" class:better={d.startsWith('-')} class:worse={d.startsWith('+')}>{d}</td>
                    <td class="crc">
                      <code>{r.result.crc}</code>
                      {#if m === 'ref'}<span class="mark ref">{t('perf.ref')}</span>
                      {:else if m === 'same'}<span class="mark same">{t('perf.same')}</span>
                      {:else if m === 'diff'}<span class="mark diff" title={t(sameTarget(r, ref!) ? 'perf.diff_out' : 'perf.diff_other')}>{t('perf.diff')}</span>{/if}
                    </td>
                    <td class="n wideonly">{kc(r.result.load)}</td>
                    <td class="n" title={t('perf.pools', { code: bytes(r.result.pools.code), const: bytes(r.result.pools.const), state: bytes(r.result.pools.state), buffer: bytes(r.result.pools.buffer) })}>
                      {bytes(r.result.pools.code + r.result.pools.const + r.result.pools.state + r.result.pools.buffer)}</td>
                    <td class="acts">
                      <button title={t(r.target.kind === 'file' ? 'perf.again_file' : 'perf.again')} aria-label={t('perf.again')}
                              onclick={(e) => { e.stopPropagation(); void perf.measure(r); }}><Icon name="loop" size={14} stroke={2} /></button>
                      {#if perf.ref !== r.id}
                        <button title={t('perf.use_ref')} onclick={(e) => { e.stopPropagation(); perf.ref = r.id; }}>ref</button>
                      {/if}
                      <button title={t('perf.remove')} aria-label={t('perf.remove')} onclick={(e) => { e.stopPropagation(); perf.remove(r.id); }}><Icon name="close" size={14} stroke={2} /></button>
                    </td>
                  </tr>
                {/each}
              </tbody>
            </table>
          </div>

          {#if chart && shown}
            <figure class="chart">
              <figcaption><b>{shown.label}</b> · {t('perf.chart_caption')}{shown.result.emu ? ` (${t('perf.emu_no_value')})` : ''}</figcaption>
              <div class="plot" bind:clientWidth={chartW}>
              <svg width={Math.max(200, chartW)} height={CH} role="img" aria-label={t('perf.chart_aria', { name: shown.label })}
                   onpointermove={chartMove} onpointerleave={() => (cross = null)}>
                {#each [chart.r.median, chart.r.p99] as v, k (k)}
                  <line class="rule" x1={PAD.l} x2={PAD.l + chart.w} y1={chart.y(v)} y2={chart.y(v)} />
                  <text class="rlabel" x={PAD.l + chart.w + 6} y={chart.y(v) + (k ? -2 : 10)}>{k ? 'p99' : t('perf.median')} {kc(v)}</text>
                {/each}
                <text class="axis" x={PAD.l - 6} y={PAD.t + 8} text-anchor="end">{kc(chart.hi)}</text>
                <text class="axis" x={PAD.l - 6} y={PAD.t + chart.h} text-anchor="end">{kc(chart.lo)}</text>
                <text class="axis" x={PAD.l} y={CH - 4}>{t('perf.block_n', { n: 1 })}</text>
                <text class="axis" x={PAD.l + chart.w} y={CH - 4} text-anchor="end">{chart.c.length}</text>
                <polyline class="series" points={chart.line} />
                {#if cross !== null}
                  <line class="cross" x1={chart.x(cross)} x2={chart.x(cross)} y1={PAD.t} y2={PAD.t + chart.h} />
                  <circle class="dotm" cx={chart.x(cross)} cy={chart.y(chart.c[cross])} r="4" />
                {/if}
              </svg>
              {#if cross !== null}
                <span class="ctip" style:left="{Math.min(chart.x(cross), Math.max(200, chartW) - 150)}px">{t('perf.block_n', { n: cross + 1 })} · {t('perf.cycles', { n: chart.c[cross].toLocaleString(i18n.lang) })}</span>
              {/if}
              </div>
            </figure>
          {/if}
          <p class="small">{t('perf.foot')}</p>
        </section>
      {/if}
    </div>

    <!-- ============================================================ one effect on its own -->
    <aside class="panel side" aria-label={t('perf.bench')}>
      <h2>{t('perf.bench')}</h2>
      <p class="text">{t('perf.bench_text')}</p>

      <div class="seg wide" role="radiogroup" aria-label={t('perf.what')}>
        <button role="radio" aria-checked={perf.source === 'catalog'} class:on={perf.source === 'catalog'} onclick={() => (perf.source = 'catalog')}>{t('perf.from_pedal')}</button>
        <button role="radio" aria-checked={perf.source === 'file'} class:on={perf.source === 'file'} onclick={() => (perf.source = 'file')}>{t('perf.from_file')}</button>
      </div>
      {#if perf.source === 'catalog'}
        <select bind:value={perf.menu} aria-label={t('perf.menu')}>
          {#each menus as m (m.menu)}<option value={m.menu}>{m.name}</option>{/each}
        </select>
        <select bind:value={perf.index} aria-label={t('perf.model')} disabled={!items.length}>
          {#each items as it (it.index)}<option value={it.index}>{it.name}{it.kind === 'library' ? '' : ` · ${it.kind}`}</option>{/each}
        </select>
      {:else}
        <!-- the catalog's own text, with <b> around the button's name -->
        <p class="text small">{@html t('perf.bench_file')}</p>
        <button class="pill file-pick" onclick={() => perf.pickModule()}><Icon name="file" size={15} stroke={2} />{t('perf.pick_file')}</button>
        {#if perf.module}
          {@const m = perf.module}
          <div class="file">
            {#if m.name}<b>{m.name}</b>{/if}
            <span>{m.file}{#if m.source}<span class="flag">{t('perf.source_flag')}</span>{/if}</span>
            <span>{#if m.size}{bytes(m.size)} · {/if}{#if m.menu !== undefined}{menuInfo(m.menu).name} · {/if}{t('perf.saved_at', { time: time(m.modified) })}</span>
          </div>
          <button class="toggle" class:on={perf.watching} role="switch" aria-checked={perf.watching}
                  onclick={() => perf.setWatch(!perf.watching)}
                  title={t(m.source ? 'perf.watch_title_src' : 'perf.watch_title')}>
            <span class="dot"></span>{perf.watching ? t('perf.watching') : t('perf.watch')}
          </button>
        {/if}
        {#if perf.build}
          <div class="buildlog" role="alert">
            <p><b>{perf.build.error}</b></p>
            {#if perf.build.log}<pre>{perf.build.log}</pre>{/if}
          </div>
        {/if}
      {/if}

      <div class="opt">
        <span>{t('perf.blocks_label')}</span>
        <div class="seg" role="radiogroup" aria-label={t('perf.blocks_aria')}>
          {#each perf.emu ? [20, 50, 200] : BLOCKS as n (n)}
            <button role="radio" aria-checked={perf.opts.blocks === n} class:on={perf.opts.blocks === n}
                    onclick={() => (perf.opts.blocks = n)}>{n}</button>
          {/each}
        </div>
      </div>
      <label class="check" title={t('perf.cold_title')}>
        <input type="checkbox" bind:checked={perf.opts.cold} /> {t('perf.cold')}</label>
      <label class="check" title={t('perf.bypass_title')}>
        <input type="checkbox" bind:checked={perf.opts.bypass} /> {t('perf.bypass')}</label>
      <button class="primary" disabled={!perf.ready} onclick={() => perf.measure()}>{t('perf.measure')}</button>
    </aside>
  </div>
  {/if}
</div>

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: baseline; gap: 14px; padding: 8px 20px 14px; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); white-space: nowrap; }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  h2 { margin: 0; font: 600 22px/28px var(--f-display); }

  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }
  .main { flex: 1; min-width: 0; overflow-y: auto; display: flex; flex-direction: column; gap: 16px; }
  .panel { padding: 20px 24px 24px; border-radius: 16px; background: var(--sunk); }
  .main .panel { flex: none; }
  .body > .panel:only-child { flex: 1; }
  .emu { margin: 0; padding: 10px 16px; border-radius: 12px; background: var(--accent-bg); font-size: 14px; line-height: 1.45; color: var(--second); }
  .emu b { color: var(--accent); }
  .note { margin: 14px 0 0; color: var(--second); font-size: 15px; }
  .small { margin: 12px 2px 0; font-size: 13px; line-height: 1.5; color: var(--quiet); }
  .head { display: flex; align-items: center; justify-content: space-between; gap: 12px; }
  .liveset { display: flex; gap: 8px; }
  .pill, .toggle {
    display: inline-flex; align-items: center; gap: 8px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--surface); font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap;
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover:not(:disabled), .toggle:hover { background: var(--raised); }
  .pill:disabled { opacity: 0.5; cursor: default; }
  .toggle { color: var(--second); }
  .toggle .dot { width: 8px; height: 8px; border-radius: 50%; background: var(--faint); }
  .toggle.on { color: var(--ok); }
  .toggle.on .dot { background: var(--ok); animation: blink 1.6s ease-in-out infinite; }
  @keyframes blink { 50% { opacity: 0.35; } }
  @media (prefers-reduced-motion: reduce) { .toggle.on .dot { animation: none; } }

  .hero { display: flex; align-items: flex-end; gap: 36px; margin: 14px 0 16px; flex-wrap: wrap; }
  .big { display: flex; align-items: baseline; gap: 10px; }
  .big b { font: 600 60px/1 var(--f-display); color: var(--primary); }
  .big span { font-size: 15px; color: var(--second); }
  .big.near b { color: var(--accent); }
  .big.over b { color: var(--error); }
  .facts { display: grid; grid-template-columns: repeat(4, auto); gap: 4px 28px; margin: 0 0 4px; }
  .facts div { display: flex; flex-direction: column; gap: 2px; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 0; font: 600 17px var(--f-display); white-space: nowrap; }
  .facts em { font-style: normal; font-weight: 500; color: var(--quiet); margin-left: 4px; font-size: 13px; }
  .spark { margin: 0 0 2px auto; display: flex; flex-direction: column; align-items: flex-end; gap: 2px; }
  .spark polyline { fill: none; stroke: var(--second); stroke-width: 1.5; stroke-linejoin: round; }
  .spark figcaption { font-size: 12px; color: var(--quiet); }

  .budget { position: relative; height: 14px; border-radius: 7px; background: var(--raised); }
  .fill { display: flex; gap: 2px; height: 100%; min-width: 4px; }
  .part { min-width: 3px; height: 100%; }
  .part:first-child { border-radius: 7px 0 0 7px; }
  .part:last-child { border-radius: 0 3px 3px 0; }
  .part.fw { background: var(--quiet); }
  .part.hot { box-shadow: inset 0 0 0 2px var(--primary); }
  .worst { position: absolute; top: -4px; bottom: -4px; width: 2px; margin-left: -1px; background: var(--primary); border-radius: 1px; }
  .limit { position: absolute; top: -4px; bottom: -4px; width: 2px; margin-left: -1px; background: var(--error); border-radius: 1px; }
  .cut { margin: 6px 0 0; text-align: right; font-size: 12px; color: var(--error); }
  .tip {
    position: absolute; bottom: calc(100% + 8px); transform: translateX(-50%); white-space: nowrap; pointer-events: none;
    padding: 5px 10px; border-radius: 10px; background: var(--raised); font: 600 13px var(--f-display);
    box-shadow: var(--float-shadow); z-index: 2;
  }
  .scale { display: flex; justify-content: space-between; margin: 6px 0 16px; font-size: 12px; color: var(--quiet); }

  .head + .tcard { margin-top: 14px; }
  .tcard { border-radius: 12px; background: var(--surface); padding: 4px 16px 6px; overflow-x: auto; }
  table { width: 100%; border-collapse: collapse; font-size: 14px; }
  th { text-align: left; padding: 10px 12px 8px 0; font: 500 13px var(--f-display); color: var(--quiet); white-space: nowrap; }
  td { padding: 9px 12px 9px 0; border-top: 1px solid var(--deep); vertical-align: middle; }
  .n { text-align: right; font: 500 15px var(--f-display); color: var(--second); white-space: nowrap; }
  .n.strong { color: var(--primary); font-weight: 600; }
  th.n { font: 500 13px var(--f-display); color: var(--quiet); }
  .name { font: 600 15px var(--f-display); white-space: nowrap; }
  .chip { display: inline-block; width: 8px; height: 8px; border-radius: 50%; margin-right: 10px; vertical-align: 1px; }
  .chip.fw { background: var(--quiet); }
  .slots tbody tr.hot td { background: var(--deep); }
  .barcol { width: 30%; }
  .mini { position: relative; display: block; height: 6px; border-radius: 3px; background: var(--raised); }
  .mini span { display: block; height: 100%; border-radius: 3px; }
  .mini span.fw { background: var(--quiet); }
  .mini i { position: absolute; top: -2px; bottom: -2px; width: 2px; margin-left: -1px; background: var(--second); border-radius: 1px; }
  .link { display: inline-flex; align-items: center; gap: 4px; font: inherit; color: inherit; }
  .link:hover { color: var(--accent); }
  .sec td { padding: 5px 12px 5px 18px; font-size: 14px; color: var(--second); border-top-color: transparent; }
  .sec .n { font-size: 14px; }
  .none { color: var(--second); }

  .runs { margin-top: 0; }
  .runs tbody tr { cursor: pointer; }
  .runs tbody tr:hover td { background: var(--deep); }
  .runs tbody tr.shown td { background: var(--raised); }
  .runs td b { font: 600 15px var(--f-display); }
  .runs td small { display: block; margin: 2px 0 0 18px; font-size: 13px; color: var(--quiet); white-space: nowrap; }
  .flag { margin-left: 6px; padding: 1px 7px; border-radius: 8px; background: var(--raised); font: 600 12px var(--f-display); color: var(--second); }
  .delta.better { color: var(--ok); }
  .delta.worse { color: var(--error); }
  .crc { white-space: nowrap; }
  .crc code { font: 500 13px var(--f-value); color: var(--second); }
  .mark { display: inline-flex; align-items: center; gap: 3px; margin-left: 6px; font: 600 13px var(--f-display); }
  .mark.ref { color: var(--accent); }
  .mark.same { color: var(--ok); }
  .mark.diff { color: var(--error); }
  .acts { white-space: nowrap; text-align: right; padding-right: 0; }
  .acts button {
    height: 28px; min-width: 28px; padding: 0 8px; margin-left: 2px; border-radius: 14px; color: var(--second);
    font: 600 13px var(--f-display); display: inline-flex; align-items: center; justify-content: center;
  }
  .acts button:hover { background: var(--raised); color: var(--primary); }

  .chart { position: relative; margin: 16px 0 0; padding: 12px 16px 10px; border-radius: 12px; background: var(--bg); }
  .chart figcaption { margin-bottom: 6px; font-size: 13px; color: var(--quiet); }
  .chart figcaption b { color: var(--primary); font: 600 14px var(--f-display); }
  .chart svg { display: block; }
  .plot { position: relative; }
  .series { fill: none; stroke: var(--accent); stroke-width: 1.5; stroke-linejoin: round; }
  .rule { stroke: var(--raised); stroke-width: 1; stroke-dasharray: 4 4; }
  .rlabel, .axis { font: 500 12px var(--f-display); fill: var(--quiet); }
  .cross { stroke: var(--second); stroke-width: 1; }
  .dotm { fill: var(--accent); stroke: var(--bg); stroke-width: 2; }
  .ctip {
    position: absolute; top: 0; margin-left: 10px; white-space: nowrap; pointer-events: none; padding: 4px 10px;
    border-radius: 10px; background: var(--raised); font: 600 13px var(--f-display);
  }

  /* the bench: its own column, Measure at the foot */
  .side { flex: none; width: 380px; overflow-y: auto; display: flex; flex-direction: column; gap: 12px; }
  .text { margin: -4px 0 4px; font-size: 15px; line-height: 1.45; color: var(--second); }
  .text.small { margin: 0; font-size: 14px; color: var(--quiet); }
  .text :global(b) { color: var(--primary); font-weight: 600; }
  .seg { display: flex; gap: 2px; height: 34px; padding: 3px; border-radius: 17px; background: var(--surface); }
  .seg button {
    flex: 1; padding: 0 14px; border-radius: 14px; font: 600 15px var(--f-display); color: var(--second); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .seg button:hover:not(.on) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  .seg.wide { width: 100%; }
  select {
    height: 40px; width: 100%; padding: 0 14px; border-radius: 12px; background: var(--surface); border: 0;
    color: var(--primary); font: 600 15px var(--f-display); cursor: pointer;
  }
  select:disabled { color: var(--quiet); cursor: default; }
  .file-pick { align-self: flex-start; }
  .file { display: flex; flex-direction: column; gap: 2px; padding: 10px 14px; border-radius: 12px; background: var(--surface); font-size: 13px; color: var(--second); word-break: break-all; }
  .file b { color: var(--primary); font: 600 16px var(--f-display); word-break: normal; }
  .side .toggle { align-self: flex-start; }
  .buildlog { padding: 10px 14px; border-radius: 12px; background: var(--error-bg); }
  .buildlog p { margin: 0; font-size: 14px; color: var(--error); }
  .buildlog pre {
    margin: 8px 0 0; max-height: 260px; overflow: auto; font: 500 12.5px/1.45 var(--f-value); color: var(--primary);
    white-space: pre-wrap; user-select: text;
  }
  .opt { display: flex; align-items: center; gap: 12px; margin-top: 4px; }
  .opt > span { font-size: 15px; color: var(--second); }
  .opt .seg button { flex: none; }
  .check { display: flex; align-items: center; gap: 8px; font-size: 15px; color: var(--second); cursor: pointer; }
  .check input { width: 16px; height: 16px; accent-color: var(--accent); }
  .primary {
    margin-top: auto; flex: none; height: 44px; border-radius: 22px; background: var(--accent); color: var(--on-fill);
    font: 600 17px var(--f-display);
  }
  .primary:hover:not(:disabled) { filter: brightness(1.08); }
  .primary:disabled { background: var(--surface); color: var(--faint); cursor: default; }
  @media (max-width: 1240px) { .side { width: 320px; } .barcol { width: 22%; } .wideonly { display: none; } }
</style>