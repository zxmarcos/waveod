<script lang="ts">
  // The full view: Studio's own page, the one Windows and macOS show, in a frame. It is at least 1100 px wide, so a
  // narrower screen shows it scaled down.
  import { t } from '../lib/i18n.svelte';
  import { remote } from './store.svelte';
  import { studioApi } from './studio-api';
  import { loadTheme } from './theme';

  let { close }: { close: () => void } = $props();
  // with a computer paired, the frame's page calls it; else it shows its demonstration
  const computer = !remote.backend?.demo;
  if (computer) (window as unknown as { studioApi?: unknown }).studioApi = studioApi();
  // the theme may have been changed in there
  const done = () => { loadTheme(); close(); };

  let width = $state(0);
  let height = $state(0);
  const scale = $derived(width ? Math.min(1, width / 1100) : 1);
</script>

<div class="studio">
  <div class="bar">
    <span>{t(computer ? 'phone.full_title' : 'phone.demo')}</span>
    <button onclick={done}>{t('phone.simple')}</button>
  </div>
  <div class="page" bind:clientWidth={width} bind:clientHeight={height}>
    <iframe title={t('phone.full_title')} src={computer ? './index.html?computer' : './index.html?mobile'} style:width="{width / scale}px"
            style:height="{height / scale}px" style:transform="scale({scale})"></iframe>
  </div>
</div>

<style>
  .studio {
    position: fixed; inset: 0; z-index: 2; display: flex; flex-direction: column; background: var(--bg);
    padding: env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left);
  }
  .bar { display: flex; justify-content: space-between; align-items: center; padding: 4px 12px; }
  button {
    font: inherit; color: var(--on-fill); background: var(--accent); border: none; border-radius: var(--r-md);
    min-height: 44px; padding: 0 20px; cursor: pointer;
  }
  .page { flex: 1; min-height: 0; overflow: hidden; }
  iframe { border: 0; display: block; transform-origin: 0 0; }
</style>
