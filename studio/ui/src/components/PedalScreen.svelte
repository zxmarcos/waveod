<!--
  The pedal itself: which waveod it runs and what its memory holds, how long the sound takes through it (its own
  latency test, the same as GLOBAL › LATÊNCIA), and where its firmware is updated.
-->
<script lang="ts">
  import { inMobileApp } from '../lib/api';
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import RemoteCard from './RemoteCard.svelte';
  import { num as fmtNum, t, tn } from '../lib/i18n.svelte';
  import { pedal, ROUTE_AUX, ROUTE_PRESET, ROUTES, shownRoutes } from '../lib/pedal.svelte';
  import { presetLabel, studio } from '../lib/store.svelte';
  import { updates } from '../lib/updates.svelte';

  $effect(() => { untrack(() => void pedal.enter()); });

  const i = $derived(pedal.info);
  const l = $derived(pedal.latency);
  const num = (v: number, n = 2) => fmtNum(v, n);
  const usedPct = $derived(i && i.store.sectors ? (100 * (i.store.sectors - i.store.free)) / i.store.sectors : 0);
  const good = $derived(!!l && (l.status === 2 || l.status === 3));
  const routes = $derived(shownRoutes(i?.protocol ?? 0));
  // the LINE input type is the guitar input's: no advice for AUX IN
  const why = $derived(!l ? '' : l.status === 4 ? t(l.route === ROUTE_PRESET ? 'pedal.why_preset' : 'pedal.why_nothing')
                        : l.status === 5 && l.route !== ROUTE_AUX ? t('pedal.why_clip') : '');
  const rest = $derived(l ? l.mean - l.buffers : 0);

  let hover = $state(-1);
  const hex = (v: number) => v.toString(16).toUpperCase().padStart(6, '0');
  const kb = (n: number) => (n >= 1048576 ? `${fmtNum(n / 1048576, 2)} MB` : `${Math.ceil(n / 1024)} KB`);
  const DUMPS = [['all', 'pedal.dump_all'], ['boot', 'pedal.dump_boot']] as const;
</script>

<div class="screen">
  <header class="tools">
    <h1>{t('tab.pedal')}</h1>
    <span class="sub">{t('pedal.sub')}</span>
  </header>
  <div class="cards">
    <section class="panel about" aria-label={t('pedal.this')}>
      <h2>{t('pedal.this')}</h2>
      {#if i}
        <p class="model"><Icon name="pedal" size={16} stroke={2} />{i.name}</p>
        <dl class="facts">
          <div><dt>{t('pedal.firmware')}</dt><dd>waveod {i.version}</dd></div>
          <div><dt>{t('pedal.protocol')}</dt><dd>{i.protocol}</dd></div>
          <div><dt>{t('pedal.active')}</dt><dd>{presetLabel(studio.rig?.index ?? i.active)}{#if studio.rig?.dirty}<em>{t('pedal.edited')}</em>{/if}</dd></div>
          <div><dt>{t('tab.presets')}</dt><dd>{t('pedal.preset_counts', { own: i.own, original: i.original, vacant: i.vacant })}</dd></div>
        </dl>
        <div class="memhead"><span>{t('pedal.memory')}</span><b>{Math.round(usedPct)}%</b></div>
        <div class="meter" role="meter" aria-valuemin="0" aria-valuemax="100" aria-valuenow={Math.round(usedPct)}
             aria-label={t('pedal.sectors_used')}>
          <span style:width="{Math.max(usedPct, 1)}%"></span>
        </div>
        <p class="small">{t('pedal.store', { kb: Math.round(i.store.live / 1024), free: i.store.free, sectors: i.store.sectors })}</p>
      {:else}
        <p class="small">{t('pedal.reading')}</p>
      {/if}
    </section>

    <section class="panel fw" aria-label={t('pedal.firmware')}>
      <h2>{t('pedal.fw_title')}</h2>
      <p class="text">{t('pedal.fw_text')}</p>
      <div class="row">
        <button class="pill primary" onclick={() => pedal.pickFirmware()}><Icon name="upload" size={16} stroke={2} />{t('pedal.pick_fw')}</button>
        <button class="pill" onclick={() => studio.show('presets')}><Icon name="download" size={16} stroke={2} />{t('pedal.go_backup')}</button>
      </div>

      <label class="switch">
        <input type="checkbox" role="switch" checked={updates.auto} onchange={(e) => updates.setAuto(e.currentTarget.checked)} />
        <span>{t('upd.auto')}</span>
      </label>
      <div class="row tight">
        <button class="pill" onclick={() => updates.check(true)} disabled={updates.checking}>
          <Icon name="globe" size={16} stroke={2} />{updates.checking ? t('upd.checking') : t('upd.check_now')}</button>
        {#if updates.release && updates.any}
          <button class="pill warn" onclick={() => (updates.open = true)}>{t('upd.see', { version: updates.release.tag })}</button>
        {/if}
      </div>
      {#if updates.error}
        <p class="small fail-line">{updates.error}</p>
      {:else if updates.release && updates.pending}
        <p class="small">{t('upd.pending', { version: updates.release.tag })}</p>
      {:else if updates.release && !updates.any && updates.checked}
        <p class="small ok-line">{t('upd.latest', { version: updates.release.tag })}</p>
      {/if}
      <p class="small">{t('upd.privacy')}</p>
    </section>

    <section class="panel lat" aria-label={t('pedal.latency')}>
      <h2>{t('pedal.latency')}</h2>
      <p class="text">{t('pedal.lat_text')}</p>
      <div class="row">
        <div class="seg" role="radiogroup" aria-label={t('pedal.route')}>
          {#each routes as r (r.route)}
            <button role="radio" aria-checked={pedal.route === r.route} class={{ on: pedal.route === r.route }}
                    onclick={() => (pedal.route = r.route)}>{r.label}</button>
          {/each}
        </div>
        <button class="pill primary" onclick={() => pedal.measure()}>{t('pedal.measure')}</button>
      </div>

      {#if l && good}
        <div class={['result', { unstable: l.status === 3 }]}>
          <div class="big"><b>{num(l.ms, 2)}</b><span>ms</span></div>
          <div class="what">
            <p>{ROUTES[l.route]?.label} · {t('pedal.lat_line', { samples: num(l.mean), khz: num(l.rate / 1000, 1) })}{l.status === 3 ? ` · ${t('pedal.unstable')}` : ''}</p>
            {#if l.route !== ROUTE_PRESET}
              <div class="split" aria-hidden="true">
                <span class="buf" style:flex={l.buffers}></span>
                <span class="conv" style:flex={Math.max(rest, 2)}></span>
              </div>
              <p class="small"><i class="key buf"></i>{t('pedal.buffers', { n: l.buffers, ms: num((l.buffers * 1000) / l.rate, 3) })}
                + <i class="key conv"></i>{t('pedal.converters', { n: num(rest, 1), ms: num((rest * 1000) / l.rate, 3) })}</p>
            {:else}
              <p class="small">{t('pedal.preset_adds')}</p>
            {/if}
            <p class="small">{tn('pedal.runs', l.runs, { min: num(l.min), max: num(l.max) })}{l.route !== ROUTE_PRESET ? ` · ${l.level_db} dBFS` : ''} ·
              {t('pedal.match', { pct: Math.round(l.match * 100) })}</p>
          </div>
        </div>
      {:else if l}
        <p class="fail">{ROUTES[l.route]?.label}: {l.status_text}{why ? ` · ${why}` : ''}</p>
      {:else}
        <p class="small none">{t('pedal.no_measure')}</p>
      {/if}
    </section>

    {#if !inMobileApp}<RemoteCard />{/if}<!-- the computer's, never a phone's -->

    <section class={['panel flash', { wide: !!pedal.dump?.summary }]} aria-label={t('pedal.dump_title')}>
      <h2>{t('pedal.dump_title')}</h2>
      <p class="text">{t('pedal.dump_text')}</p>
      <div class="row">
        <div class="seg" role="radiogroup" aria-label={t('pedal.dump_what')}>
          {#each DUMPS as [k, label] (k)}
            <button role="radio" aria-checked={pedal.dumpKind === k} class={{ on: pedal.dumpKind === k }}
                    onclick={() => (pedal.dumpKind = k)}>{t(label)}</button>
          {/each}
        </div>
        <button class="pill primary" onclick={() => pedal.makeDump()}><Icon name="download" size={16} stroke={2} />{t('pedal.dump_make')}</button>
        <button class="pill" onclick={() => pedal.openDump()} title={t('pedal.dump_open_title')}>
          <Icon name="upload" size={16} stroke={2} />{t('pedal.dump_open')}</button>
      </div>

      {#if pedal.dump?.summary}
        {const areas = $derived(pedal.dump.summary)}
        <h3>{pedal.dump.file}</h3>
        <div class="map" role="img" aria-label={t('pedal.map_aria')}>
          {#each areas as a, n (a.name)}
            <span class={['area', { hot: hover === n }]} style:flex={a.end - a.start} title={t('pedal.area_title', { name: a.name, used: kb(a.used), size: kb(a.end - a.start) })}
                  onpointerenter={() => (hover = n)} onpointerleave={() => (hover = -1)} role="presentation">
              <i style:width="{Math.max(a.used ? 2 : 0, (100 * a.used) / (a.end - a.start))}%"></i>
            </span>
          {/each}
        </div>
        <div class="ticks" aria-hidden="true"><span>0</span><span>2 MB</span><span>4 MB</span><span>6 MB</span><span>8 MB</span></div>
        <div class="tcard">
          <table class="areas">
            <thead><tr><th>{t('pedal.col_area')}</th><th>{t('pedal.col_range')}</th><th>{t('pedal.col_used')}</th><th>{t('pedal.col_last')}</th></tr></thead>
            <tbody>
              {#each areas as a, n (a.name)}
                <tr class={{ empty: !a.used, hot: hover === n }} onpointerenter={() => (hover = n)} onpointerleave={() => (hover = -1)}>
                  <td><b>{a.name}</b><small>{a.detail || a.note}</small></td>
                  <td class="mono">{hex(a.start)}–{hex(a.end)}</td>
                  <td class="mono">{kb(a.used)} <em>{Math.round((100 * a.used) / (a.end - a.start))}%</em></td>
                  <td class="mono">{a.last === null ? '—' : hex(a.last)}</td>
                </tr>
              {/each}
            </tbody>
          </table>
        </div>
      {/if}
    </section>
  </div>
</div>

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; overflow-y: auto; }
  .tools { display: flex; align-items: baseline; gap: 14px; padding: 8px 20px 14px; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .cards { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 16px; padding: 0 20px 16px; align-items: start; }
  .panel { padding: 20px 24px 24px; border-radius: 16px; background: var(--sunk); min-height: 250px; }
  .panel.wide { grid-column: 1 / -1; }
  h2 { margin: 0 0 8px; font: 600 22px/28px var(--f-display); }
  h3 { margin: 20px 0 8px; font: 600 15px var(--f-display); color: var(--primary); }
  .text { margin: 0; font-size: 15px; line-height: 1.45; color: var(--second); }
  .small { margin: 10px 0 0; font-size: 13px; line-height: 1.5; color: var(--quiet); }

  .model { display: flex; align-items: center; gap: 8px; margin: -2px 0 16px; font: 600 15px var(--f-display); color: var(--second); }
  .model :global(svg) { color: var(--quiet); }
  .facts { display: grid; grid-template-columns: repeat(4, auto); justify-content: start; gap: 4px 36px; margin: 0 0 20px; }
  .facts div { display: flex; flex-direction: column; gap: 2px; min-width: 0; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 0; font: 600 17px var(--f-display); }
  .facts em { margin-left: 6px; font-style: normal; font: 600 13px var(--f-display); color: var(--accent); }
  .memhead { display: flex; justify-content: space-between; margin-bottom: 8px; font-size: 15px; color: var(--second); }
  .memhead b { font: 600 15px var(--f-display); color: var(--primary); }
  .meter { height: 6px; border-radius: 3px; background: var(--raised); overflow: hidden; }
  .meter span { display: block; height: 100%; border-radius: 3px; background: var(--accent); }

  .row { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; margin-top: 16px; }
  .row.tight { margin-top: 10px; }
  .pill {
    display: inline-flex; align-items: center; gap: 8px; height: 36px; padding: 0 16px; border-radius: 18px;
    background: var(--surface); font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap;
  }
  .pill :global(svg) { color: var(--second); }
  .pill:hover:not(:disabled) { background: var(--raised); }
  .pill:disabled { opacity: 0.55; cursor: default; }
  .pill.primary { background: var(--accent); color: var(--on-fill); }
  .pill.primary :global(svg) { color: var(--on-fill); }
  .pill.primary:hover { filter: brightness(1.08); background: var(--accent); }
  .pill.warn { background: var(--accent-bg); color: var(--accent); }

  /* the update check: a switch, amber when on */
  .switch { display: flex; align-items: center; gap: 12px; margin-top: 18px; font: 600 15px var(--f-display); cursor: pointer; }
  .switch input {
    -webkit-appearance: none; appearance: none; flex: none; position: relative; width: 36px; height: 22px; margin: 0;
    border-radius: 11px; background: var(--raised); cursor: pointer; transition: background 0.15s;
  }
  .switch input::after {
    content: ''; position: absolute; top: 3px; left: 3px; width: 16px; height: 16px; border-radius: 50%;
    background: var(--second); transition: transform 0.15s, background 0.15s;
  }
  .switch input:checked { background: var(--accent); }
  .switch input:checked::after { transform: translateX(14px); background: var(--on-fill); }
  .switch input:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
  .ok-line { color: var(--ok); }
  .fail-line { color: var(--error); }

  .seg { display: flex; gap: 2px; height: 36px; padding: 3px; border-radius: 18px; background: var(--surface); }
  .seg button {
    padding: 0 12px; border-radius: 15px; font: 600 15px var(--f-display); color: var(--second); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .seg button:hover:not(.on) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }

  .result { display: flex; gap: 24px; align-items: flex-start; margin-top: 20px; }
  .big { display: flex; align-items: baseline; gap: 6px; white-space: nowrap; }
  .big b { font: 600 52px/1 var(--f-display); color: var(--primary); }
  .big span { font: 600 26px var(--f-display); color: var(--primary); }
  .unstable .big b, .unstable .big span { color: var(--accent); }
  .what { flex: 1; min-width: 0; }
  .what > p:first-child { margin: 2px 0 10px; font-size: 15px; color: var(--second); }
  .split { display: flex; gap: 3px; height: 6px; max-width: 520px; }
  .split span { border-radius: 3px; }
  .buf { background: var(--ok); }
  .conv { background: var(--quiet); }
  .key { display: inline-block; width: 8px; height: 8px; border-radius: 50%; margin-right: 6px; }
  .fail { margin: 18px 0 0; color: var(--error); font-size: 15px; }
  .none { margin-top: 16px; }

  .map { display: flex; gap: 2px; height: 20px; margin-top: 4px; }
  .area { position: relative; min-width: 6px; border-radius: 4px; background: var(--raised); overflow: hidden; cursor: default; }
  .area i { position: absolute; left: 0; top: 0; bottom: 0; background: var(--accent); opacity: 0.8; }
  .area.hot { box-shadow: inset 0 0 0 1px var(--primary); }
  .area.hot i { opacity: 1; }
  .ticks { display: flex; justify-content: space-between; margin: 6px 0 14px; font-size: 12px; color: var(--quiet); }
  .tcard { border-radius: 12px; background: var(--surface); padding: 4px 16px 6px; overflow-x: auto; }
  .areas { width: 100%; border-collapse: collapse; font-size: 14px; }
  .areas th { text-align: left; padding: 10px 12px 8px 0; font: 500 13px var(--f-display); color: var(--quiet); }
  .areas td { padding: 8px 12px 8px 0; border-top: 1px solid var(--deep); vertical-align: top; }
  .areas td b { display: block; font: 600 15px var(--f-display); }
  .areas td small { display: block; margin-top: 1px; font-size: 13px; color: var(--quiet); }
  .areas .mono { font: 500 13px var(--f-value); color: var(--second); white-space: nowrap; }
  .areas em { font-style: normal; color: var(--quiet); margin-left: 4px; }
  .areas tr.empty td b, .areas tr.empty .mono { color: var(--quiet); }
  .areas tr.hot td { background: var(--deep); }
  @media (max-width: 1240px) {
    .cards { grid-template-columns: minmax(0, 1fr); }
    .panel { min-height: 0; }
    .facts { grid-template-columns: repeat(2, auto); gap: 12px 36px; }
  }
</style>
