<script lang="ts">
  // What the desktop app does that a performance surface has no room for, a section at a time.
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import { remote } from './store.svelte';
  import Chain from './Chain.svelte';
  import PresetTools from './PresetTools.svelte';
  import PedalSettings from './PedalSettings.svelte';
  import Drums from './Drums.svelte';

  const SECTIONS = [['chain', 'phone.chain', Chain], ['preset', 'phone.preset_tools', PresetTools],
                    ['pedal', 'phone.pedal', PedalSettings], ['drums', 'phone.drums', Drums]] as const;
  let section = $state<(typeof SECTIONS)[number][0]>('chain');
  const Shown = $derived(SECTIONS.find((s) => s[0] === section)![2]);
</script>

<div class="advanced">
  <div class="sections">
    {#each SECTIONS as [id, key] (id)}
      <button class={{ on: section === id }} aria-pressed={section === id} onclick={() => (section = id)}>{t(key as MsgKey)}</button>
    {/each}
  </div>
  <!-- with no pedal the sections can still be picked; what is in them comes from the pedal -->
  <div class="body">
    {#if remote.connected}<Shown />{:else}<p class="away">{remote.state?.pedal.message || t('phone.looking')}</p>{/if}
  </div>
</div>

<style>
  .advanced { flex: 1; min-width: 0; min-height: 0; display: flex; flex-direction: column; gap: 8px; }
  .sections { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 4px; }
  .body { flex: 1; min-height: 0; overflow: auto; }
  .away { margin: 48px 0; color: var(--second); text-align: center; }
  .sections button.on { border-bottom: 3px solid var(--accent); }
  /* shared by the sections */
  .advanced :global(button), .advanced :global(select), .advanced :global(input:not([type='checkbox']):not([type='range'])) {
    font: inherit; font-size: 15px; color: var(--primary); background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-sm); min-height: 44px; padding: 0 10px; min-width: 0; touch-action: manipulation;
  }
  .advanced :global(button:disabled) { color: var(--second); opacity: .55; }
  .advanced :global(button.on) { background: var(--picked); border-color: var(--accent); }
  .advanced :global(h3) { margin: 14px 0 6px; font-size: 16px; color: var(--second); }
  .advanced :global(.line) { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; }
  .advanced :global(.note) { color: var(--second); font-size: 14px; margin: 6px 0; }
</style>
