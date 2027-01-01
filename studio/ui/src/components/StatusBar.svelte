<script lang="ts">
  // The connection along the bottom: where the link stands, and once connected the device, its firmware, the way it
  // is reached and the editor protocol it speaks; then the pedal's IN / PRESET / OUT meters and DSP load, as on its
  // top bar.
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import { reamp } from '../lib/reamp.svelte';
  import { inMobileApp } from '../lib/api';
  import { meters, METERS_PROTOCOL } from '../lib/meters.svelte';
  import Icon from './Icon.svelte';

  const l = $derived(studio.link);
  const PHASES: Record<string, MsgKey> = {
    starting: 'link.starting', searching: 'link.searching', busy: 'link.busy', silent: 'link.silent', boot: 'link.boot', old: 'link.old',
    failed: 'link.failed', updating: 'link.updating',
  };
  /** the transport as the backend names it ('emulador', 'demonstração': identifiers) in the page's words */
  const transportName = (tr: string) =>
    tr === 'usb' ? 'USB' : tr === 'emulador' ? t('link.emulator') : tr === 'demonstração' ? t('link.demo') : tr;
  const connected = $derived(l?.phase === 'connected');
  const state = $derived(
    !l ? t('link.initial') : !connected ? (PHASES[l.phase] ? t(PHASES[l.phase]) : l.phase) :
    l.transport === 'usb' ? l.name : transportName(l.transport));
  const metering = $derived(connected && (l?.protocol ?? 0) >= METERS_PROTOCOL);
  $effect(() => {
    if (!metering) return;
    meters.start();
    return () => meters.stop();
  });
  const SEGS = Array.from({ length: 24 }, (_, k) => k);     // 2 dB each, -48..0 dBFS (top_bar.c)
  // as the pedal's top bar: IN, PRESET (the preset's RMS before MASTER, from a firmware that sends it), OUT
  const LEVELS = [{ name: 'IN', i: 0 }, { name: 'PRESET', i: 1 }, { name: 'OUT', i: 2 }];
  const lit = $derived(meters.level.map((v) => Math.round(v * 24)));
  const pk = $derived(meters.peak.map((v) => Math.min(23, Math.round(v * 24) - 1)));
  const dsp = $derived(Math.round(meters.dsp));
  // the effects' memory: the fullest of the four pools (src/engine/pools.h), each one in the tooltip
  const POOLS: MsgKey[] = ['status.pool_code', 'status.pool_const', 'status.pool_state', 'status.pool_buffer'];
  const size = (n: number) => (n >= 1 << 20 ? `${(n / (1 << 20)).toFixed(1)} MB` : `${Math.round(n / 1024)} KB`);
  const share = (p: { used: number; size: number }) => (p.size ? (100 * p.used) / p.size : 0);
  const mem = $derived(meters.pools ? Math.round(Math.max(...meters.pools.map(share))) : null);
  const memTitle = $derived(meters.pools ? [t('status.mem_title'), ...meters.pools.map((p, i) =>
    `${t(POOLS[i])}: ${size(p.used)} / ${size(p.size)} (${Math.round(share(p))}%)`)].join('\n') : '');
  // the temperature: amber from 75 C, red from 85 C (the overclock's guard turns it off there: settings.c)
  const hot = $derived(meters.temp === null ? 0 : meters.temp >= 85 ? 2 : meters.temp >= 75 ? 1 : 0);
  const tone = $derived(!l || l.phase === 'starting' || l.phase === 'searching' ? 'look' : connected ? 'ok' : 'bad');
</script>

<footer class={['status', { mobile: inMobileApp }]} aria-label={t('status.aria')}>
  <span class={['item main', { ok: tone === 'ok', bad: tone === 'bad', look: tone === 'look' }]}>
    <span class="dot"></span>{state}
  </span>
  {#if connected && l}
    <span class="item">{t('status.firmware', { version: l.version })}</span>
    {#if l.transport === 'usb'}<span class="item">USB</span>{/if}
    <span class="item">{t('status.protocol', { n: l.protocol })}</span>
  {/if}
  {#if metering}
    <span class="item meters" title={t('status.meters_title')}>
      {#each LEVELS.filter((m) => meters.preset || m.name !== 'PRESET') as { name, i } (name)}
        <span class="meter" title={name === 'PRESET' ? t('status.preset_meter_title') : undefined}><span class="lbl">{name}</span><span class="segs">
          {#each SEGS as k (k)}<i class={{ on: k < lit[i] || k === pk[i], amber: k >= 16 && k < 21, red: k >= 21 }}></i>{/each}
        </span></span>
      {/each}
      <span class="meter"><span class="lbl">DSP</span>
        <span class="dsp"><span style:width="{dsp}%" class={{ amber: dsp >= 75 && dsp < 90, red: dsp >= 90 }}></span></span>
        <span class="pct">{meters.live ? `${dsp}%` : '–'}</span>
      </span>
      {#if mem !== null}
        <span class="meter" title={memTitle}><span class="lbl">MEM</span>
          <span class="dsp"><span style:width="{mem}%" class={{ amber: mem >= 75 && mem < 90, red: mem >= 90 }}></span></span>
          <span class="pct">{mem}%</span>
        </span>
      {/if}
      {#if meters.live}
        <span class="meter" title={t('status.cpu_title')}><span class="lbl">CPU</span>
          <span class={['val', { amber: hot === 1, red: hot === 2 }]}>{meters.temp === null ? '–' : `${meters.temp.toFixed(1)} °C`}</span>
          <span class="sep">·</span><span class="val">{meters.mhz} MHz</span>
        </span>
      {/if}
    </span>
  {/if}
  <button class={['reamp', { on: reamp.playing, open: reamp.open }]} onclick={() => reamp.toggle()}
          aria-expanded={reamp.open} title={t('reamp.button_title')}>
    <Icon name={reamp.playing ? 'play' : 'loop'} size={13} stroke={2.2} />
    {t('reamp.button')}
    {#if reamp.playing && reamp.info?.name}<span class="what">{reamp.info.name}</span>{/if}
  </button>
</footer>

<style>
  .status {
    display: flex;
    align-items: center;
    gap: 22px;
    height: 32px;
    flex: none;
    padding: 0 20px;
    background: var(--bg);
    font: 500 13px/1 var(--f-display);
    color: var(--second);
    white-space: nowrap;
    overflow: hidden;
  }
  /* inside the mobile app: a second line rather than a cut off end */
  .status.mobile { flex-wrap: wrap; height: auto; min-height: 32px; padding: 6px 20px; row-gap: 8px; }
  .item { display: flex; align-items: center; gap: 7px; }
  .main { color: var(--second); }
  .dot { flex: none; width: 8px; height: 8px; border-radius: 50%; background: var(--edge); }
  .ok .dot { background: var(--ok); }
  .bad .dot { background: var(--error); }
  .look .dot { background: var(--accent); animation: blink 1.2s ease-in-out infinite; }
  @keyframes blink { 50% { opacity: 0.25; } }
  @media (prefers-reduced-motion: reduce) { .look .dot { animation: none; } }
  .meters { gap: 22px; }
  .meter { display: flex; align-items: center; gap: 6px; }
  .lbl { color: var(--quiet); }
  .segs { display: flex; gap: 1px; }
  .segs i { width: 2px; height: 6px; border-radius: 1px; background: var(--raised); }
  .segs i.on { background: var(--ok); }
  .segs i.on.amber { background: var(--accent); }
  .segs i.on.red { background: var(--error); }
  .dsp { width: 48px; height: 4px; border-radius: 2px; background: var(--raised); overflow: hidden; }
  .dsp span { display: block; height: 100%; border-radius: 2px; background: var(--second); }
  .dsp span.amber { background: var(--accent); }
  .dsp span.red { background: var(--error); }
  .pct { min-width: 3ch; text-align: right; color: var(--second); }
  .val { color: var(--second); }
  .sep { color: var(--faint); }
  .val.amber { color: var(--accent); }
  .val.red { color: var(--error); }
  .reamp {
    display: flex; align-items: center; gap: 6px; height: 24px; margin-left: auto; padding: 0 10px; border-radius: 12px;
    font: 500 13px/1 var(--f-display); color: var(--second);
  }
  .reamp:hover, .reamp.open { background: var(--surface); color: var(--primary); }
  .reamp.on { color: var(--accent); }
  .what { max-width: 220px; overflow: hidden; text-overflow: ellipsis; color: var(--quiet); }
</style>
