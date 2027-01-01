<script lang="ts">
  import { look, THEMES, type Theme } from '../lib/theme.svelte';
  import { setTheme } from './theme';
  import { t } from '../lib/i18n.svelte';
  import { remote } from './store.svelte';
  import Sheet from './Sheet.svelte';
  import Servers from './Servers.svelte';

  let { close }: { close: () => void } = $props();

  // each theme's name, and its ground, surface and accent (app.css) for the swatch
  const SWATCH = {
    dark: ['top.theme_dark', '#0a0a09', '#2c2c2e', '#f2af48'],
    midnight: ['top.theme_midnight', '#070a11', '#232c3e', '#6fb8ff'],
    carbon: ['top.theme_carbon', '#040404', '#2b2b2b', '#ffffff'],
    light: ['top.theme_light', '#e8e6e1', '#ffffff', '#9c4e00'],
    'dark-rainbow': ['top.theme_dark_rainbow', '#0e121a', '#323c4e', '#ffc857'],
    rainbow: ['top.theme_rainbow', '#0d0920', '#30285e', '#ffd23f'],
    warm: ['top.theme_warm', '#120c0a', '#3f2e25', '#ff9f5c'],
  } as const satisfies Record<Theme, readonly string[]>;
</script>

<Sheet title={t('phone.settings')} {close}>
  <h3>{t('top.theme')}</h3>
  <div class="themes">
    {#each THEMES as theme (theme)}
      {@render swatch(theme)}
    {/each}
  </div>
  <h3>{t('phone.controls')}</h3>
  <div class="row">
    <button class={{ on: remote.style === 'knobs' }} onclick={() => remote.useStyle('knobs')}>{t('phone.knobs')}</button>
    <button class={{ on: remote.style === 'sliders' }} onclick={() => remote.useStyle('sliders')}>{t('phone.sliders')}</button>
  </div>
  <label class="advanced">
    <input type="checkbox" checked={remote.advanced} onchange={(e) => remote.useAdvanced(e.currentTarget.checked)} />
    <span><b>{t('phone.advanced')}</b><small>{t('phone.advanced_hint')}</small></span>
  </label>
  <h3>{t('phone.connection')}</h3>
  {#if remote.backend?.demo}<p>{t('phone.conn_demo')}</p>{/if}
  <Servers />
</Sheet>

{#snippet swatch(theme: Theme)}
  <button class={['swatch', { on: look.theme === theme }]} aria-pressed={look.theme === theme}
          onclick={() => setTheme(theme)}>
    <span class="chip" style:background={SWATCH[theme][1]} style:border-color={SWATCH[theme][2]}>
      <i style:background={SWATCH[theme][3]}></i>
    </span>
    {t(SWATCH[theme][0])}
  </button>
{/snippet}

<style>
  .themes { display: grid; grid-template-columns: repeat(auto-fill, minmax(130px, 1fr)); gap: 6px; }
  .swatch { display: flex; align-items: center; gap: 8px; padding: 4px 8px; text-align: left; }
  .swatch.on { border-color: var(--accent); background: var(--picked); }
  .chip { flex: none; width: 30px; height: 30px; border-radius: 8px; border: 3px solid; display: grid; place-items: center; }
  .chip i { width: 12px; height: 12px; border-radius: 50%; }
  h3 { margin: 8px 0; font-size: 16px; color: var(--second); }
  p { margin: 0 0 12px; }
  .row { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
  button {
    font: inherit; color: inherit; background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-md); min-height: 48px; cursor: pointer;
  }
  button.on { background: var(--picked); border-color: var(--accent); }
  .advanced { display: flex; align-items: center; gap: 12px; margin-top: 12px; }
  .advanced input { width: 26px; height: 26px; flex: none; accent-color: var(--accent); }
  .advanced small { display: block; color: var(--second); font-size: 14px; }
</style>
