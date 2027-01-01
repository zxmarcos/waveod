<!--
  The community's effects (wvlib), as the second source of the Efeitos tab: search the site's list, filter by
  menu, read what an effect is, install it on the pedal's flash — or install it and drop it into the edited
  preset, ready to play. Near-black ground, the menu colour and line icon of each effect; amber only for the
  app's own actions.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import ModuleSheet from './ModuleSheet.svelte';
  import { kb } from '../lib/fx.svelte';
  import { MENUS, menuInfo } from '../lib/menus';
  import { decimal, i18n, num, t, tn } from '../lib/i18n.svelte';
  import { wvlib } from '../lib/wvlib.svelte';
  import type { WvlibItem } from '../lib/types';

  $effect(() => { untrack(() => void wvlib.enter()); });

  const picked = $derived(wvlib.item);
  const pickedMenu = $derived(picked ? menuInfo(MENUS.find((m) => m.tag === picked.menu)?.menu ?? -1) : null);
  const groups = $derived.by(() => {
    const by = new Map<number, WvlibItem[]>();
    for (const x of wvlib.items) {
      const menu = MENUS.find((m) => m.tag === x.menu)?.menu ?? -1;
      if (!by.has(menu)) by.set(menu, []);
      by.get(menu)!.push(x);
    }
    return [...by.entries()]
      .sort((a, b) => a[0] - b[0])
      .map(([menu, items]) => ({ mi: menuInfo(menu), items }));
  });

  const rating = (x: WvlibItem) => x.rating.avg === null ? t('wvlib.no_rating') : decimal(x.rating.avg.toFixed(1));
  const date = (iso: string) => {
    const d = new Date(iso);
    return Number.isNaN(d.getTime()) ? iso : d.toLocaleDateString(i18n.lang);
  };
</script>

<div class="view">
  {#if wvlib.error}
    <div class="offline">
      <div class="card">
        <h2>{t('wvlib.offline_title')}</h2>
        <p>{t('wvlib.offline_text')}</p>
        <p class="why">{wvlib.error}</p>
        <button class="primary" onclick={() => void wvlib.load()}>
          <Icon name="loop" size={15} stroke={2} /> {t('wvlib.reload')}
        </button>
      </div>
    </div>
  {:else}
    <nav class="filters" aria-label={t('wvlib.filters')}>
      <button class="chip all" aria-current={wvlib.menu === '' ? 'true' : undefined} onclick={() => wvlib.filter('')}>
        <b>{t('wvlib.all')}</b><span class="n">{num(wvlib.all)}</span>
      </button>
      {#each MENUS.filter((m) => (wvlib.menus[m.tag] ?? 0) > 0) as m (m.tag)}
        <button class={['chip', { current: wvlib.menu === m.tag }]} style:--c={m.color}
                aria-current={wvlib.menu === m.tag ? 'true' : undefined} onclick={() => wvlib.filter(m.tag)}>
          <b>{m.tag}</b><span class="n">{num(wvlib.menus[m.tag])}</span>
        </button>
      {/each}
    </nav>

    {#if wvlib.loading && !wvlib.items.length}
      <p class="note">{t('wvlib.loading')}</p>
    {:else if !wvlib.items.length}
      <div class="empty">
        <h2>{t('wvlib.empty_title')}</h2>
        <p>{t('wvlib.empty_text')}</p>
      </div>
    {:else}
      <div class="body2">
        <nav class="list" aria-label={t('wvlib.list')}>
          {#each groups as g (g.mi.tag)}
            <h3 style:--c={g.mi.color}><Icon name={g.mi.icon} size={14} stroke={2} />{g.mi.name} <span class="n">{num(g.items.length)}</span></h3>
            {#each g.items as x (x.slug)}
              <button class={{ picked: x.slug === wvlib.picked }} style:--c={g.mi.color}
                      aria-current={x.slug === wvlib.picked ? 'true' : undefined}
                      onclick={() => (wvlib.picked = x.slug)}>
                <span class="txt">
                  <span class="nm">{x.name}</span>
                  <span class="by"><span class="at">@</span>{x.author.handle}</span>
                </span>
                <span class="meta">
                  <span class={['rating', { none: x.rating.avg === null }]}>
                    {#if x.rating.avg !== null}<Icon name="star" size={11} stroke={1.5} />{/if}{rating(x)}
                  </span>
                  <span class="down"><Icon name="download" size={11} stroke={2.4} />{num(x.downloads)}</span>
                </span>
              </button>
            {/each}
          {/each}
        </nav>

        {#if picked && pickedMenu}
          <section class="detail" style:--c={pickedMenu.color} style:--dark={pickedMenu.dark} aria-label={picked.name}>
            <div class="head">
              <span class="badge"><Icon name={pickedMenu.icon} size={24} stroke={2} /></span>
              <div class="who">
                <div class="menu">{pickedMenu.name}</div>
                <h2>{picked.name}</h2>
                <div class="author">{t('wvlib.by')} <span class="at">@</span>{picked.author.handle}</div>
              </div>
              <div class="actions">
                <button class="ghost" disabled={wvlib.previewing} onclick={() => void wvlib.preview(false)}><Icon name="upload" size={15} stroke={2} /> {t('wvlib.install')}</button>
                <button class="primary" disabled={wvlib.previewing} onclick={() => void wvlib.preview(true)}>
                  <Icon name="download" size={15} stroke={2.2} /> {t('wvlib.install_test')}
                </button>
              </div>
            </div>

            <dl class="facts">
              <div><dt>{t('wvlib.file')}</dt><dd>{picked.fileName}</dd></div>
              <div><dt>{t('wvlib.size')}</dt><dd>{kb(picked.fileSize)}</dd></div>
              <div><dt>{t('wvlib.abi')}</dt><dd>v{num(picked.abi)}</dd></div>
              <div><dt>{t('wvlib.downloads')}</dt><dd>{num(picked.downloads)}</dd></div>
              <div>
                <dt>{t('wvlib.rating')}</dt>
                <dd>{rating(picked)}{#if picked.rating.avg !== null && picked.rating.count > 0}{' '}
                  <span class="notes">· {tn('wvlib.notes', picked.rating.count)}</span>{/if}</dd>
              </div>
              <div><dt>{t('wvlib.published')}</dt><dd class="plain">{date(picked.createdAt)}</dd></div>
            </dl>

            <p class="label">{t('wvlib.about')}</p>
            <p class="about">{picked.description}</p>

            <p class="where">{t('wvlib.where', { menu: pickedMenu.name })}</p>

            <div class="notice">
              <span class="mark"><Icon name="info" size={15} stroke={1.8} /></span>
              <span>{t('wvlib.notice')}</span>
            </div>
          </section>
        {/if}
      </div>
    {/if}
  {/if}
</div>

{#if wvlib.picks}
  <ModuleSheet picks={wvlib.picks} title={t('wvlib.confirm_title')} hint={t('wvlib.confirm_hint')}
               note={t('wvlib.confirm_notice')}
               installLabel={() => (wvlib.test ? t('wvlib.install_test') : t('wvlib.install'))}
               onInstall={() => void wvlib.install()} onCancel={() => (wvlib.picks = null)} />
{/if}

<style>
  .view { flex: 1; min-width: 0; min-height: 0; display: flex; flex-direction: column; }   /* min-height: the list and the detail scroll, not the page */

  /* the menus the community's list holds, as pills; the chosen one raised */
  .filters { display: flex; align-items: center; flex-wrap: wrap; gap: 6px; padding: 0 20px 12px; }
  .chip {
    display: flex; align-items: center; gap: 7px; height: 28px; padding: 0 12px; border-radius: 14px;
    background: var(--surface); color: var(--c, var(--primary)); font: 700 13px var(--f-display);
    transition: background 0.15s;
  }
  .chip:hover { background: var(--deep); }
  .chip.all { font-weight: 600; font-size: 14px; }
  .chip b { font-weight: inherit; }
  .chip .n { font-weight: 500; color: var(--quiet); }
  .chip[aria-current='true'] { background: var(--raised); box-shadow: inset 0 0 0 1.5px var(--c, var(--primary)); }

  .body2 { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }
  .list { flex: none; width: 280px; overflow-y: auto; padding: 0 0 12px; }
  .list h3 {
    display: flex; align-items: center; gap: 8px; margin: 12px 10px 6px;
    font: 600 13px var(--f-display); color: var(--c);
  }
  .list h3:first-child { margin-top: 4px; }
  .list h3 .n { font-weight: 500; color: var(--quiet); }
  .list button {
    display: flex; align-items: center; gap: 10px; width: 100%; min-height: 52px; padding: 7px 10px;
    border-radius: 10px; text-align: left; transition: background 0.15s;
  }
  .list button:hover { background: var(--sunk); }
  .list button.picked { background: var(--surface); }
  .txt { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 2px; }
  .nm { font: 600 16px var(--f-display); color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .by { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .by .at, .author .at { color: var(--quiet); }
  .meta { flex: none; display: flex; flex-direction: column; align-items: flex-end; gap: 3px; }
  .rating { display: flex; align-items: center; gap: 3px; font-size: 13px; color: var(--accent); }
  .rating :global(svg) { fill: currentColor; }
  .meta .none { color: var(--quiet); }
  .down { display: flex; align-items: center; gap: 4px; font-size: 13px; color: var(--quiet); }

  .detail { flex: 1; min-width: 0; overflow-y: auto; padding: 20px 24px 24px; border-radius: 16px; background: var(--sunk); }
  .head { display: flex; align-items: flex-start; gap: 16px; margin-bottom: 20px; }
  .head .badge { width: 56px; height: 56px; display: grid; place-items: center; border-radius: 12px; background: var(--dark); color: var(--c); flex: none; }
  .head .who { flex: 1; min-width: 0; }
  .menu { font: 600 15px var(--f-display); color: var(--c); }
  h2 { margin: 2px 0; font: 600 32px/36px var(--f-display); }
  .author { font-size: 14px; color: var(--second); }
  .actions { display: flex; align-items: center; gap: 8px; flex: none; }
  .ghost, .primary {
    display: flex; align-items: center; gap: 7px; height: 32px; padding: 0 14px; border-radius: 16px;
    font: 600 15px/1 var(--f-display); white-space: nowrap; transition: background 0.15s;
  }
  .ghost { background: var(--surface); color: var(--primary); }
  .ghost :global(svg) { color: var(--second); }
  .ghost:hover:not(:disabled) { background: var(--raised); }
  .primary { background: var(--accent); color: var(--on-fill); }
  .primary:hover:not(:disabled) { background: var(--accent-hover); }

  .facts { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 14px 24px; margin: 0 0 22px; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 17px var(--f-display); color: var(--primary); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .facts dd.plain { font-weight: 500; }
  .facts dd .notes { color: var(--second); font-weight: 500; font-size: 14px; }

  .label { font-size: 13px; color: var(--quiet); margin: 0 0 6px; }
  .about { max-width: 68ch; margin: 0 0 18px; font-size: 15px; line-height: 1.5; color: var(--primary); }
  .where { margin: 0 0 18px; font-size: 15px; color: var(--second); }
  .notice {
    display: flex; gap: 10px; max-width: 78ch; padding: 12px 14px; border-radius: 12px;
    background: var(--surface); font-size: 14px; line-height: 1.45; color: var(--second);
  }
  .notice .mark { flex: none; margin-top: 1px; color: var(--second); }

  .note { margin: 40px auto; color: var(--second); }
  .empty { max-width: 470px; margin: 60px auto; text-align: center; }
  .empty h2 { margin: 0 0 8px; font: 600 26px var(--f-display); }
  .empty p { margin: 0; color: var(--second); line-height: 1.5; }

  .offline { flex: 1; display: grid; place-items: center; padding: 24px; }
  .offline .card { max-width: 470px; text-align: center; }
  .offline h2 { margin: 0 0 8px; font: 600 26px var(--f-display); }
  .offline p { margin: 0 0 18px; color: var(--second); line-height: 1.5; }
  .offline p.why { margin: -8px 0 18px; font-size: 13px; color: var(--quiet); }
  .offline .primary { margin: 0 auto; }
  .actions button:disabled { opacity: 0.5; cursor: default; }

  @media (max-width: 1260px) {
    .list { width: 240px; }
    .facts { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  }
</style>
