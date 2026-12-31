<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import { BROWSABLE, menuInfo } from '../lib/menus';
  import { gearOf } from '../lib/gear';
  import { studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { CatalogItem, Favorite } from '../lib/types';

  let query = $state('');
  let showFav = $state(false);              // ★: the pedal's favorites instead of a menu's models
  let picking = $state(true);               // the list of categories, before a category's models
  // a block chosen: straight to its category's models; an empty place: the categories, to pick what goes there
  $effect(() => {
    const kind = studio.selection?.kind;
    const slot = studio.selection?.kind === 'block' ? studio.selection.slot : -1;
    untrack(() => {
      if (kind === 'block' && slot >= 0) { picking = false; showFav = false; }
      else if (kind === 'cell') picking = true;
    });
  });
  const menu = $derived(menuInfo(studio.browseMenu));
  const target = $derived(studio.selectedBlock);
  const special = (m: number) => m === 5 || m === 6 || m === 11;
  // FX Loop / Send / Return run on waveod's code in place of the original's (WVFX_REPLACE), but they are the
  // original's own entries: no "waveod" tag
  const replaced = (m: number) => m === 12 || m === 13 || m === 14;
  const items = (m: number) => studio.catalogs[m] ?? [];

  /** the menu's items by type, or the search's matches by menu */
  const groups = $derived.by(() => {
    const q = query.trim().toLowerCase();
    const out: { title: string; menu: number; items: CatalogItem[] }[] = [];
    if (q) {
      for (const m of BROWSABLE) {
        const found = items(m.menu).filter((i) => i.name.toLowerCase().includes(q) || gearOf(i.id).toLowerCase().includes(q));
        if (found.length) out.push({ title: m.name, menu: m.menu, items: found });
      }
      return out;
    }
    for (const item of items(studio.browseMenu)) {
      const title = item.type && item.type !== '-' && item.type !== '/' ? item.type : menu.name;
      let g = out.find((x) => x.title === title);
      if (!g) out.push((g = { title, menu: studio.browseMenu, items: [] }));
      g.items.push(item);
    }
    return out;
  });

  /** the favorites by category (the pedal's order), or the search's matches */
  const favGroups = $derived.by(() => {
    const q = query.trim().toLowerCase();
    const out: { menu: number; items: Favorite[] }[] = [];
    if (!showFav && !q) return out;
    for (const f of studio.favorites) {
      if (q && !f.name.toLowerCase().includes(q) && !studio.favoriteModel(f).toLowerCase().includes(q)) continue;
      let g = out.find((x) => x.menu === f.menu);
      if (!g) out.push((g = { menu: f.menu, items: [] }));
      g.items.push(f);
    }
    return out;
  });

  function dragFav(e: DragEvent, f: Favorite) {
    e.dataTransfer?.setData('application/x-waveod-favorite', String(f.key));
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'copy';
  }

  const hint = $derived(
    showFav && !query ? t('fav.hint') :
    target ? t('browser.hint_replace', { name: target.name }) :
    studio.selection?.kind === 'cell' ? t('browser.hint_cell') :
    t('browser.hint'));

  function drag(e: DragEvent, m: number, item: CatalogItem) {
    e.dataTransfer?.setData('application/x-waveod-model', `${m}:${item.index}`);
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'copy';
  }
</script>

<aside class="browser">
  <div class="list">
    <label class="search">
      <Icon name="search" size={16} stroke={2} />
      <input type="search" placeholder={t('browser.search')} bind:value={query} spellcheck="false" />
    </label>
    {#if picking && !query}
    <!-- first the categories, as the pedal goes: menu, then model; each in its menu's colour, with its count -->
    <nav class="cats" aria-label={t('browser.categories')}>
      {#if studio.canFavorites}
        <button class="cat" style:--c="var(--accent)" style:--t="var(--accent-bg)" class:here={showFav}
                onclick={() => { showFav = true; picking = false; }}>
          <span class="ico"><Icon name="star" size={16} stroke={1.9} /></span>
          <span class="cname">{t('fav.title')}</span>
          <span class="ccount">{studio.favorites.length}</span>
          <Icon name="next" size={14} stroke={2} />
        </button>
      {/if}
      {#each BROWSABLE as m (m.menu)}
        <button class="cat" style:--c={m.color} style:--t={m.dark} class:here={!showFav && studio.browseMenu === m.menu}
                aria-current={!showFav && studio.browseMenu === m.menu}
                onclick={() => { studio.browseMenu = m.menu; showFav = false; picking = false; }}>
          <span class="ico"><Icon name={m.icon} size={16} stroke={1.9} /></span>
          <span class="cname">{m.name}</span>
          <span class="ccount">{studio.catalogs[m.menu]?.length ?? ''}</span>
          <Icon name="next" size={14} stroke={2} />
        </button>
      {/each}
    </nav>
    {:else}
    {#if !query}
      <button class="back" onclick={() => (picking = true)}>
        <Icon name="prev" size={14} stroke={2.2} /> {t('browser.all')}
      </button>
    {/if}
    <header style:--c={showFav && !query ? 'var(--accent)' : menu.color} style:--t={showFav && !query ? 'var(--accent-bg)' : menu.dark}>
      {#if !query}
        <span class="ico"><Icon name={showFav ? 'star' : menu.icon} size={16} stroke={1.9} /></span>
      {/if}
      {#if query}
        <h2>{t('browser.results')}</h2>
      {:else if showFav}
        <h2>{t('fav.title')}</h2>
        <span class="count">{studio.favorites.length}</span>
        <span class="tools">
          <button title={t('fav.import_title')} aria-label={t('fav.import_title')} onclick={() => studio.importFavorites()}>
            <Icon name="download" size={16} stroke={2} />
          </button>
          <button title={t('fav.export_all_title')} aria-label={t('fav.export_all_title')} disabled={!studio.favorites.length}
                  onclick={() => studio.exportFavorites(studio.favorites.map((f) => f.key))}>
            <Icon name="upload" size={16} stroke={2} />
          </button>
        </span>
      {:else}
        <h2>{menu.name}</h2>
        <span class="count">{items(studio.browseMenu).length}</span>
      {/if}
    </header>
    <p class="hint">{hint}</p>

    <div class="scroll">
      {#each favGroups as g (g.menu)}
        <section class="favs">
          <h3>{query ? t('fav.title') + ' · ' : ''}{menuInfo(g.menu).name}</h3>
          <ul>
            {#each g.items as f (f.key)}
              <li class="fav">
                <button class="item" class:missing={f.missing} style:--c={menuInfo(f.menu).color} draggable={!f.missing}
                        ondragstart={(e) => dragFav(e, f)} onclick={() => studio.applyFavorite(f.key)}
                        title={f.missing ? t('fav.missing_title') : t('fav.apply_title')}>
                  <span class="name">{f.name}</span>
                  <span class="model">{f.missing ? t('fav.missing') : studio.favoriteModel(f)}</span>
                  {#if f.default}<span class="star" title={t('fav.default_title')}><Icon name="star" size={13} stroke={2.2} /></span>{/if}
                </button>
                <span class="acts">
                  <button class:on={f.default} title={f.default ? t('fav.default_off_title') : t('fav.default_on_title')}
                          aria-label={t('fav.default_on_title')} aria-pressed={f.default}
                          onclick={() => studio.toggleFavoriteDefault(f.key)}><Icon name="star" size={14} stroke={2.2} /></button>
                  <button title={t('fav.rename_title')} aria-label={t('fav.rename_title')}
                          onclick={() => studio.renameFavorite(f.key)}><Icon name="pencil" size={14} stroke={2.2} /></button>
                  <button title={t('fav.export_title')} aria-label={t('fav.export_title')}
                          onclick={() => studio.exportFavorites([f.key])}><Icon name="upload" size={14} stroke={2.2} /></button>
                  <button class="del" title={t('common.remove')} aria-label={t('common.remove')}
                          onclick={() => studio.deleteFavorite(f.key)}><Icon name="trash" size={14} stroke={2.2} /></button>
                </span>
              </li>
            {/each}
          </ul>
        </section>
      {:else}
        {#if showFav && !query}<p class="empty">{t('fav.none')}</p>{/if}
      {/each}
      {#if !showFav || query}
      {#each groups as g (g.title + g.menu)}
        <section>
          <h3>{g.title}</h3>
          <ul>
            {#each g.items as item (item.index)}
              {@const here = target?.menu === g.menu && target?.id === item.id}
              {@const gear = gearOf(item.id)}
              <li>
                <button class="item" class:here class:two={gear} style:--c={menuInfo(g.menu).color} draggable="true"
                        title={gear ? t('browser.gear', { gear }) : undefined}
                        ondragstart={(e) => drag(e, g.menu, item)}
                        onclick={() => studio.choose(g.menu, item.index)}>
                  <span class="name">{item.name}{#if gear}<small>{gear}</small>{/if}</span>
                  {#if !special(g.menu) && !replaced(g.menu) && (item.kind === 'builtin' || item.kind === 'module')}
                    <span class="tag">waveod</span>
                  {/if}
                </button>
              </li>
            {/each}
          </ul>
        </section>
      {:else}
        {#if !favGroups.length}<p class="empty">{query ? t('browser.none') : t('browser.reading')}</p>{/if}
      {/each}
      {/if}
    </div>
    {/if}
  </div>
</aside>

<style>
  .browser {
    display: flex;
    width: 300px;
    flex: none;
    padding: 4px 8px 0 20px;
    background: var(--bg);
    min-height: 0;
  }
  .list { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 12px; }
  .search {
    display: flex;
    align-items: center;
    gap: 8px;
    flex: none;
    margin-right: 4px;
    padding: 0 14px;
    height: 36px;
    border-radius: 18px;
    background: var(--surface);
    color: var(--second);
    transition: background 0.15s;
  }
  .search:focus-within { background: var(--raised); color: var(--primary); }
  .search input {
    flex: 1;
    min-width: 0;
    background: none;
    border: 0;
    outline: none;
    font: 500 15px var(--f-display);
  }
  .search input:focus-visible { outline: none; }
  .search input::placeholder { color: var(--quiet); }
  /* the categories: a row each, its icon on its menu's tint, the name, how many models */
  .cats { flex: 1; min-height: 0; overflow-y: auto; display: flex; flex-direction: column; gap: 2px; padding-right: 4px; margin-top: 2px; }
  .cat {
    display: flex;
    align-items: center;
    gap: 10px;
    flex: none;
    height: 40px;
    padding: 0 10px 0 6px;
    border-radius: 12px;
    color: var(--quiet);
    text-align: left;
    transition: background 0.15s;
  }
  .cat:hover { background: var(--deep); color: var(--second); }
  .cat.here { background: var(--surface); }
  .ico {
    flex: none;
    width: 28px;
    height: 28px;
    display: grid;
    place-items: center;
    border-radius: 8px;
    background: var(--t);
    color: var(--c);
  }
  .cname { flex: 1; min-width: 0; font: 600 15px/1 var(--f-display); color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .ccount { font-size: 13px; color: var(--quiet); }
  .back {
    display: flex;
    align-items: center;
    gap: 6px;
    flex: none;
    align-self: flex-start;
    height: 28px;
    padding: 0 12px 0 8px;
    border-radius: 14px;
    background: var(--surface);
    font: 600 13px/1 var(--f-display);
    color: var(--second);
    transition: background 0.15s, color 0.15s;
  }
  .back:hover { background: var(--raised); color: var(--primary); }  header {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 0 10px 0 6px;
  }
  h2 {
    margin: 0;
    font: 600 20px/1.1 var(--f-display);
    color: var(--c, var(--primary));
  }
  .count { font-size: 13px; color: var(--quiet); }
  .hint { margin: -6px 10px 0; font-size: 13px; color: var(--second); line-height: 17px; }
  .scroll { flex: 1; overflow-y: auto; padding: 0 4px 16px 0; margin-top: -6px; }
  h3 {
    position: sticky;
    top: 0;
    z-index: 1;
    margin: 0;
    padding: 12px 10px 4px;
    background: var(--bg);
    font: 500 13px/1.2 var(--f-display);
    color: var(--quiet);
  }
  ul { list-style: none; margin: 0; padding: 0; }
  .item {
    display: flex;
    align-items: center;
    gap: 8px;
    width: 100%;
    height: 34px;
    padding: 0 10px 0 26px;
    border-radius: 10px;
    text-align: left;
    font: 500 15px/1.2 var(--f-display);
    color: var(--primary);
    cursor: grab;
    position: relative;
  }
  .item:hover { background: var(--deep); }
  /* the model the selected block plays: a step up, and its menu's dot */
  .item.here { background: var(--surface); font-weight: 600; }
  .item.here::before {
    content: '';
    position: absolute;
    left: 10px;
    top: 13px;
    width: 8px;
    height: 8px;
    border-radius: 4px;
    background: var(--c);
  }
  .name { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  /* an amp or a cab with the real gear it is based on under its name */
  .item.two { height: 46px; }
  .item.two.here::before { top: 12px; }
  .name small { display: block; overflow: hidden; text-overflow: ellipsis; font: 500 12px/1.3 var(--f-display); color: var(--second); }
  .tag {
    flex: none;
    height: 20px;
    padding: 0 7px;
    border-radius: 10px;
    display: flex;
    align-items: center;
    font: 600 12px/1 var(--f-display);
    color: var(--accent);
    background: var(--accent-bg);
  }
  .empty { margin: 12px 10px; color: var(--second); font-size: 14px; line-height: 1.45; }
  .tools { margin-left: auto; display: flex; gap: 2px; }
  .tools button { width: 28px; height: 28px; display: grid; place-items: center; border-radius: 14px; color: var(--second); }
  .tools button:hover:not(:disabled) { color: var(--primary); background: var(--surface); }
  .tools button:disabled { opacity: 0.35; }
  .fav { position: relative; }
  .fav .item { padding-right: 8px; }
  .model {
    flex: none;
    max-width: 42%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font: 500 12px var(--f-display);
    color: var(--label);
  }
  .item.missing { cursor: not-allowed; color: var(--off); }
  .item.missing .model { color: var(--error); }
  .star { flex: none; display: grid; color: var(--accent); }
  /* a favorite's actions: over its row's right end while it is pointed at */
  .acts {
    position: absolute;
    right: 4px;
    top: 50%;
    transform: translateY(-50%);
    display: flex;
    gap: 2px;
    padding-left: 18px;
    background: linear-gradient(90deg, transparent, var(--deep) 16px);
    border-radius: 0 10px 10px 0;
    opacity: 0;
    pointer-events: none;
    transition: opacity 0.12s;
  }
  .fav:hover .acts, .fav:focus-within .acts { opacity: 1; pointer-events: auto; }
  .acts button { width: 26px; height: 26px; display: grid; place-items: center; border-radius: 13px; color: var(--second); }
  .acts button:hover { color: var(--primary); background: var(--raised); }
  .acts button.on { color: var(--accent); }
  .acts button.del:hover { color: var(--error); }
</style>
