<script lang="ts">
  import mark from '../assets/mark.png';
  import Icon from './Icon.svelte';
  import { i18n, LANGUAGES, systemLang, t, type Choice, type MsgKey } from '../lib/i18n.svelte';
  import { studio, type Screen } from '../lib/store.svelte';
  import { updates } from '../lib/updates.svelte';
  import { inMobileApp } from '../lib/api';
  import { look, THEMES, type Theme } from '../lib/theme.svelte';

  const THEME_NAMES: Record<Theme, MsgKey> = {
    dark: 'top.theme_dark', midnight: 'top.theme_midnight', carbon: 'top.theme_carbon', light: 'top.theme_light',
    'dark-rainbow': 'top.theme_dark_rainbow', rainbow: 'top.theme_rainbow', warm: 'top.theme_warm',
  };

  // the screens still in the classic app (python -m waveod_studio) while this one grows
  const TABS: { id: Screen; label: MsgKey; ready: boolean }[] = [
    { id: 'grid', label: 'tab.grid', ready: true },
    { id: 'presets', label: 'tab.presets', ready: true },
    { id: 'effects', label: 'tab.effects', ready: true },
    { id: 'nam', label: 'tab.nam', ready: true },
    { id: 'irs', label: 'tab.irs', ready: true },
    { id: 'drums', label: 'tab.drums', ready: true },
    { id: 'global', label: 'tab.global', ready: true },
    { id: 'perf', label: 'tab.perf', ready: true },
    { id: 'themes', label: 'tab.themes', ready: true },
    { id: 'assistant', label: 'tab.assistant', ready: true },
    { id: 'memory', label: 'tab.memory', ready: true },
    { id: 'pedal', label: 'tab.pedal', ready: true },
  ];
  const sysName = $derived(LANGUAGES.find((x) => x.code === systemLang())?.name ?? '');
  /** the language in two letters (pt-BR -> PT) */
  const short = $derived(i18n.lang.split('-')[0].toUpperCase());
  const langName = $derived(LANGUAGES.find((x) => x.code === i18n.lang)?.name ?? '');
</script>

<header class={['top', { mobile: inMobileApp }]}>
  <div class="brand">
    <img src={mark} alt="" width="52" height="20" />
    <span class="word">waveod <b>Studio</b></span>
  </div>
  <nav aria-label={t('top.screens')}>
    {#each TABS as tab (tab.id)}
      <button class={{ current: tab.id === studio.screen }} disabled={!tab.ready || !studio.everConnected}
              aria-current={tab.id === studio.screen ? 'page' : undefined}
              onclick={() => tab.ready && studio.show(tab.id as Screen)}
              title={tab.ready ? '' : t('top.classic')}>{t(tab.label)}</button>
    {/each}
  </nav>
  {#if updates.any && updates.release}
    <!-- a newer waveod on GitHub: its sheet (what changed, what here is older) -->
    <button class="upd" onclick={() => (updates.open = true)} title={t('upd.pill_title')}>
      <Icon name="download" size={15} stroke={2} />
      <span>{t('upd.pill', { version: updates.release.tag })}</span>
    </button>
  {/if}
  <!-- the theme, the pedal's four: a sun or a moon; the native list laid over it names them -->
  <label class="lang theme" title="{t('top.theme')}: {t(THEME_NAMES[look.theme])}">
    <Icon name={look.light ? 'sun' : 'moon'} size={16} stroke={2} />
    <select value={look.theme} aria-label={t('top.theme')} onchange={(e) => look.set(e.currentTarget.value as Theme)}>
      {#each THEMES as x (x)}<option value={x}>{t(THEME_NAMES[x])}</option>{/each}
    </select>
  </label>
  <!-- the language: the globe and two letters; the native list (a select laid over them) names them in full -->
  <label class="lang" title="{t('lang.label')}: {langName}">
    <Icon name="globe" size={16} stroke={2} />
    <span class="code">{short}</span>
    <select value={i18n.choice} aria-label={t('lang.label')} onchange={(e) => i18n.set(e.currentTarget.value as Choice)}>
      <option value="system">{t('lang.system', { name: sysName })}</option>
      {#each LANGUAGES as x (x.code)}<option value={x.code}>{x.name}</option>{/each}
    </select>
  </label>
</header>

<style>
  .top {
    display: flex;
    align-items: center;
    gap: 18px;
    height: 52px;
    flex: none;
    padding: 0 16px 0 20px;
    background: var(--bg);
  }
  .brand { display: flex; align-items: center; gap: 10px; flex: none; }
  .word { font: 600 18px/1 var(--f-display); color: var(--primary); }
  .word b { font-weight: 600; color: var(--second); }
  nav { display: flex; gap: 2px; flex: 1; min-width: 0; }
  /* the screens as pills: the one shown on a lighter step, the others quiet text */
  nav button {
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    font: 600 15px/1 var(--f-display);
    color: var(--second);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  nav button:hover:not(:disabled) { color: var(--primary); background: var(--surface); }
  nav button:disabled { color: var(--faint); cursor: default; }
  nav button.current, nav button.current:hover { color: var(--primary); background: var(--picked); }
  .upd {
    display: flex;
    align-items: center;
    gap: 7px;
    flex: none;
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--accent-bg);
    color: var(--accent);
    font: 600 15px/1 var(--f-display);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .upd:hover { background: var(--accent); color: var(--on-fill); }
  .lang {
    position: relative;
    display: flex;
    align-items: center;
    gap: 7px;
    flex: none;
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--surface);
    color: var(--second);
    cursor: pointer;
    transition: color 0.15s, background 0.15s;
  }
  .lang:hover, .lang:focus-within { color: var(--primary); background: var(--raised); }
  .code { font: 600 14px/1 var(--f-display); color: var(--primary); }
  .theme { width: 32px; padding: 0; justify-content: center; margin-right: -10px; }
  .lang select {
    position: absolute;
    inset: 0;
    width: 100%;
    opacity: 0;
    cursor: pointer;
    font: 500 12.5px var(--f-body);
    background: var(--bg);
    color: var(--text);
  }
  /* the nine screens fit the window's minimum width with a little less padding */
  @media (max-width: 1260px) {
    .top { gap: 12px; }
    nav button { padding: 0 10px; }
  }
  /* inside the mobile app the screens are shown scaled down: the tabs take two rows of six, big enough to touch,
     and nothing runs off the side */
  .top.mobile { height: auto; padding: 6px 12px; gap: 14px; }
  .mobile .brand { display: none; }
  .mobile nav { display: grid; grid-template-columns: repeat(6, minmax(0, 1fr)); gap: 6px; }
  .mobile nav button {
    height: 46px; padding: 0 4px; border-radius: 12px; font-size: 18px; background: var(--surface);
    overflow: hidden; text-overflow: ellipsis;
  }
  .mobile nav button.current { background: var(--picked); box-shadow: inset 0 0 0 2px var(--accent); }
  .mobile .lang { height: 46px; }
  .mobile .theme { width: 46px; margin-right: -6px; }
</style>
