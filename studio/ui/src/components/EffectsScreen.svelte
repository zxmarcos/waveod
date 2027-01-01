<!--
  Efeitos, with two sources: the modules installed in the pedal's library (what it asks of the pedal: memory,
  the knobs it brings; module files coming in after a look at what they are), and the community's library (wvlib):
  search, read, install, and drop an effect into the edited preset. One tab, one header; the source switch is
  where the app's own state lives.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import ModuleSheet from './ModuleSheet.svelte';
  import WvlibView from './WvlibView.svelte';
  import { menuInfo } from '../lib/menus';
  import { effects, fxValue, kb } from '../lib/fx.svelte';
  import { t, tn } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import type { FxModule } from '../lib/types';
  import { wvlib } from '../lib/wvlib.svelte';

  $effect(() => { untrack(() => void effects.enter()); });

  const lib = $derived(effects.lib);
  const m = $derived(effects.module);
  const groups = $derived.by(() => {
    const by = new Map<number, typeof lib extends null ? never : NonNullable<typeof lib>['modules']>();
    for (const x of [...(lib?.modules ?? [])].sort((a, b) => a.menu - b.menu || a.name.localeCompare(b.name))) {
      if (!by.has(x.menu)) by.set(x.menu, []);
      by.get(x.menu)!.push(x);
    }
    return [...by.entries()];
  });
  const usedPct = $derived(lib && lib.capacity ? (100 * lib.used) / lib.capacity : 0);
  /** why a module on the pedal cannot be read here: made for another version of the interface, or broken */
  const problemOf = (x: FxModule) =>
    typeof x.abi === 'number' ? t('fx.other_abi', { abi: x.abi }) : t('fx.unreadable', { error: x.problem ?? '' });
  const range = (unit: string, a: number, b: number) => `${fxValue(unit, a)} … ${fxValue(unit, b)}`;
</script>

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>{t('tab.effects')}</h1>
      <span class="sub">{studio.fxSource === 'wvlib' ? t('wvlib.sub') : t('fx.sub')}</span>
    </div>
    <div class="source" role="group" aria-label={t('fx.source_aria')}>
      <button class={{ on: studio.fxSource === 'pedal' }} aria-pressed={studio.fxSource === 'pedal'}
              onclick={() => (studio.fxSource = 'pedal')}>{t('fx.source_pedal')}</button>
      <button class={{ on: studio.fxSource === 'wvlib' }} aria-pressed={studio.fxSource === 'wvlib'}
              onclick={() => (studio.fxSource = 'wvlib')}>{t('tab.wvlib')}</button>
    </div>
    {#if studio.fxSource === 'wvlib'}
      <label class="search">
        <Icon name="search" size={16} stroke={2} />
        <input type="search" value={wvlib.q} placeholder={t('wvlib.search')} aria-label={t('wvlib.search')}
               spellcheck="false" oninput={(e) => wvlib.search(e.currentTarget.value)} />
      </label>
      <button class="reload" onclick={() => void wvlib.load()} title={t('wvlib.reload')}>
        <Icon name="loop" size={15} stroke={2} /> {t('wvlib.reload')}
      </button>
    {:else}
      {#if lib}
        {const usage = $derived(t('fx.usage', { used: kb(lib.used), total: kb(lib.capacity) }))}
        <div class="usage" title={usage}>
          <div class="meter"><span style:width="{Math.max(usedPct, lib.used ? 1 : 0)}%"></span></div>
          <span>{usage}</span>
        </div>
      {/if}
      <button class="primary" onclick={() => effects.pick()}><Icon name="upload" size={16} stroke={2.1} /> {t('fx.install')}</button>
    {/if}
  </header>

  {#if studio.fxSource === 'wvlib'}
    <WvlibView />
  {:else if !lib}
    <p class="note">{t('fx.loading')}</p>
  {:else if !lib.modules.length}
    <div class="empty">
      <h2>{t('fx.empty_title')}</h2>
      <p>{t('fx.empty_text')}</p>
      <button class="primary" onclick={() => effects.pick()}><Icon name="upload" size={16} stroke={2.1} /> {t('fx.install')}</button>
    </div>
  {:else}
    <div class="body">
      <nav class="list" aria-label={t('fx.list_aria')}>
        {#each groups as [menu, mods] (menu)}
          {const mi = $derived(menuInfo(menu))}
          <h3 style:--c={mi.color}><Icon name={mi.icon} size={14} stroke={2} />{mi.name}</h3>
          {#each mods as x (x.id)}
            <button class={{ picked: x.id === effects.picked }} style:--c={mi.color} onclick={() => (effects.picked = x.id)}
                    aria-current={x.id === effects.picked ? 'true' : undefined}>
              <span class="nm">{x.name}</span>
              {#if x.problem}<span class="warn" title={problemOf(x)}><Icon name="info" size={15} stroke={2} /></span>{/if}
              <span class="sz">{kb(x.size)}</span>
            </button>
          {/each}
        {/each}
      </nav>

      {#if m}
        {const mi = $derived(menuInfo(m.menu))}
        <section class="detail" style:--c={mi.color} style:--dark={mi.dark} aria-label={m.name}>
          <div class="head">
            <span class="badge"><Icon name={mi.icon} size={24} stroke={2} /></span>
            <div>
              <span class="menu">{mi.name}{m.category ? ` · ${m.category}` : ''}</span>
              <h2>{m.name}</h2>
              {#if m.uid}<span class="origin">{t('fx.origin', { uid: m.uid, release: m.release ?? '' })}</span>{/if}
            </div>
            <button class="danger" onclick={() => effects.remove(m)}><Icon name="trash" size={16} stroke={2} /> {t('common.remove')}</button>
          </div>
          {#if m.problem}<p class="problem">{problemOf(m)}</p>{/if}
          {#if effects.hidesScreen(m)}<p class="old">{t('fx.screen_old')}</p>{/if}
          <dl class="facts">
            <div><dt>{t('fx.fact_id')}</dt><dd>{m.hex}</dd></div>
            <div><dt>{t('fx.fact_module')}</dt><dd>{kb(m.size)}</dd></div>
            <div><dt>{t('fx.fact_memory')}</dt><dd>{m.problem ? '–' : m.buffer ? t('fx.memory_buffer', { state: kb(m.state), buffer: kb(m.buffer) }) : kb(m.state)}</dd></div>
            <div><dt>{t('fx.fact_knobs')}</dt><dd>{m.params.length}</dd></div>
          </dl>
          {#if !m.problem}<p class="where">{t('fx.where', { menu: mi.name })}</p>{/if}
          {#if m.params.length}
            <div class="table"><table>
              <thead><tr><th>{t('fx.col_param')}</th><th>{t('fx.col_range')}</th><th>{t('fx.col_default')}</th><th>{t('fx.col_values')}</th></tr></thead>
              <tbody>
                {#each m.params as q, k (k)}
                  <tr>
                    <td class="pn">{q.name}{#if q.sync}<span class="tag">sync</span>{/if}</td>
                    {#if q.options.length}
                      <td class="mono">{tn('fx.options', q.options.length)}</td>
                      <td class="mono">{q.options[Math.round(q.default)] ?? fxValue('', q.default)}</td>
                      <td class="opts">{#each q.options.filter(Boolean) as o (o)}<span>{o}</span>{/each}</td>
                    {:else}
                      <td class="mono">{range(q.unit, q.min, q.max)}</td>
                      <td class="mono">{fxValue(q.unit, q.default)}</td>
                      <td class="mono dim">{t('fx.step', { v: fxValue(q.unit.replace(/^[^%]*/, ''), q.step) })}</td>
                    {/if}
                  </tr>
                {/each}
              </tbody>
            </table></div>
          {/if}
        </section>
      {/if}
    </div>
  {/if}
</div>

{#if effects.picks}
  <ModuleSheet picks={effects.picks} title={t('fx.confirm_title')} hint={t('fx.hint')}
               hintError={t('fx.hint_errors')} installLabel={(n) => tn('fx.install_n', n)}
               onInstall={(good) => effects.install(good)} onCancel={() => (effects.picks = null)} />
{/if}

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 12px; padding: 8px 20px 14px; }
  .title { display: flex; align-items: baseline; gap: 14px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }

  /* the tab's source: the pedal's own library or the community's, as segments */
  .source { display: flex; gap: 2px; height: 32px; padding: 3px; border-radius: 16px; background: var(--surface); flex: none; }
  .source button {
    height: 26px; padding: 0 12px; border-radius: 13px; font: 600 15px/26px var(--f-display); color: var(--second);
    white-space: nowrap; transition: background 0.15s, color 0.15s;
  }
  .source button:hover { color: var(--primary); }
  .source button.on { background: var(--raised); color: var(--primary); }

  .search {
    display: flex; align-items: center; gap: 8px; width: 260px; height: 32px; padding: 0 12px;
    border-radius: 16px; background: var(--surface); color: var(--second);
  }
  .search:focus-within { box-shadow: inset 0 0 0 1.5px var(--edge); }
  .search input { flex: 1; min-width: 0; background: none; border: 0; outline: none; font-size: 14px; }
  .search input::placeholder { color: var(--quiet); }
  .reload {
    display: flex; align-items: center; gap: 7px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--surface); font: 600 15px/1 var(--f-display); color: var(--primary); white-space: nowrap;
  }
  .reload :global(svg) { color: var(--second); }
  .reload:hover { background: var(--raised); }

  .usage { display: flex; align-items: center; gap: 10px; font-size: 13px; color: var(--second); white-space: nowrap; }
  .meter { width: 120px; height: 4px; border-radius: 2px; background: var(--raised); overflow: hidden; }
  .meter span { display: block; height: 100%; background: var(--accent); }
  .primary {
    display: flex; align-items: center; gap: 7px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--accent); color: var(--on-fill); font: 600 15px/1 var(--f-display); white-space: nowrap;
  }
  .primary:hover:not(:disabled) { background: var(--accent-hover); }
  .primary:disabled { opacity: 0.5; cursor: default; }
  .note { margin: 24px; color: var(--second); }
  .empty { max-width: 560px; margin: 60px auto; text-align: center; }
  .empty h2 { margin: 0 0 10px; font: 600 26px var(--f-display); }
  .empty p { color: var(--second); line-height: 1.5; margin: 0 0 20px; }
  .empty .primary { margin: 0 auto; }

  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }
  .list { flex: none; width: 280px; overflow-y: auto; padding: 0 0 12px; }
  .list h3 {
    display: flex; align-items: center; gap: 8px; margin: 12px 10px 6px;
    font: 600 13px var(--f-display); color: var(--c);
  }
  .list h3:first-child { margin-top: 4px; }
  .list button {
    display: flex; align-items: center; gap: 10px; width: 100%; height: 36px; padding: 0 10px;
    border-radius: 10px; text-align: left; transition: background 0.15s;
  }
  .list button:hover { background: var(--sunk); }
  .list button.picked { background: var(--surface); }
  .nm { flex: 1; min-width: 0; font: 600 16px var(--f-display); color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .sz { font-size: 13px; color: var(--quiet); }

  .detail { flex: 1; min-width: 0; overflow-y: auto; padding: 20px 24px 24px; border-radius: 16px; background: var(--sunk); }
  .head { display: flex; align-items: center; gap: 16px; margin-bottom: 20px; }
  .head > div { flex: 1; min-width: 0; }
  .badge { width: 56px; height: 56px; display: grid; place-items: center; border-radius: 12px; background: var(--dark); color: var(--c); flex: none; }
  .menu { font: 600 15px var(--f-display); color: var(--c); }
  h2 { margin: 2px 0 0; font: 600 32px/36px var(--f-display); }
  .origin { font-size: 14px; color: var(--second); }
  .danger {
    display: flex; align-items: center; gap: 7px; height: 32px; padding: 0 14px; border-radius: 16px;
    font: 600 15px/1 var(--f-display); color: var(--error); align-self: flex-start;
  }
  .danger:hover { background: var(--error-bg); }
  .facts { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; margin: 0 0 12px; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 17px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .warn { display: grid; flex: none; color: var(--error); }
  .problem { margin: 0 0 18px; padding: 12px 16px; border-radius: 12px; background: var(--error-bg); font-size: 15px; line-height: 1.45; }
  .old { margin: 0 0 18px; padding: 12px 16px; border-radius: 12px; background: var(--problem-bg); font-size: 15px; line-height: 1.45; }
  .where { margin: 0 0 18px; font-size: 15px; color: var(--second); }
  .table { padding: 4px 20px 8px; border-radius: 12px; background: var(--surface); }
  table { width: 100%; border-collapse: collapse; }
  th { text-align: left; font: 500 13px var(--f-display); color: var(--quiet); padding: 12px 12px 8px 0; }
  td { padding: 10px 12px 10px 0; border-top: 1px solid var(--deep); vertical-align: top; font-size: 15px; }
  .pn { font-weight: 600; white-space: nowrap; }
  .tag { margin-left: 8px; padding: 2px 7px; border-radius: 8px; background: var(--raised); font: 600 12px var(--f-display); color: var(--second); }
  .mono { white-space: nowrap; }
  .dim { color: var(--second); }
  .opts { display: flex; flex-wrap: wrap; gap: 4px; }
  .opts span { padding: 2px 8px; border-radius: 10px; background: var(--deep); font: 600 13px var(--f-display); }

  @media (max-width: 1260px) {
    .sub { display: none; }
    .search { width: 210px; }
    .list { width: 240px; }
    .facts { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  }
</style>
