<!--
  Which pedal and which model, in the status bar. The model is a suggestion (the firmware's report, else the USB
  port's name: waveod_studio/models.py) the user can correct; with several pedals plugged in, the one to use.
-->
<script lang="ts">
  import { floating, moveFocus } from '../lib/floating';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';

  const l = $derived(studio.link);
  const devices = $derived(l?.devices ?? []);
  const models = $derived(l?.models ?? []);
  const nameOf = (id: string | null | undefined) => models.find((m) => m.id === id)?.name ?? '';
  const SOURCES: Record<string, MsgKey> = {
    port: 'model.from_port', firmware: 'model.from_firmware', user: 'model.from_user',
  };
  let open = $state(false);
  let button: HTMLButtonElement | undefined = $state();
  let list: HTMLElement | undefined = $state();

  async function pickDevice(name: string) {
    open = false;
    if (name !== l?.device) await studio.selectDevice(name);
  }
  async function pickModel(model: string | null) {
    open = false;
    if (l?.device) await studio.setModel(l.device, model);
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      open = false;
      button?.focus();
    } else if (list) moveFocus(list, e);
  }
</script>

{#if devices.length}
  <button class="item model" bind:this={button} onclick={() => (open = !open)} aria-haspopup="menu" aria-expanded={open}
          title={t('model.hint')}>
    <span class="id" class:unknown={!l?.model}>{l?.model || t('model.unknown')}</span>
    {#if l?.model}<span class="src">{t(SOURCES[l.model_source || 'port'])}</span>{/if}
    {#if devices.length > 1}<span class="count">{t('model.count', { n: devices.length })}</span>{/if}
    <span class="caret" aria-hidden="true">▾</span>
  </button>
{/if}

{#if open && button}
  <div class="menu" role="menu" tabindex="-1" bind:this={list} onkeydown={key}
       use:floating={{ anchor: button, onclose: () => (open = false) }}>
    {#if devices.length > 1}
      <p class="head">{t('model.devices')}</p>
      {#each devices as d (d.name)}
        <button role="menuitemradio" aria-checked={d.name === l?.device} class:on={d.name === l?.device}
                onclick={() => pickDevice(d.name)}>
          <span class="dot"></span>
          <span class="port">{d.name}</span>
          <span class="tag">{d.model ?? t('model.unknown')}</span>
        </button>
      {/each}
    {/if}
    <p class="head">{t('model.title', { port: l?.device ?? '' })}</p>
    <button role="menuitemradio" aria-checked={l?.model_source !== 'user'} class:on={l?.model_source !== 'user'}
            onclick={() => pickModel(null)}>
      <span class="dot"></span>
      <span class="port">{t('model.auto')}</span>
      <span class="tag">{l?.model_suggested || t('model.unknown')}</span>
    </button>
    {#each models as m (m.id)}
      <button role="menuitemradio" aria-checked={l?.model_source === 'user' && l?.model === m.id}
              class:on={l?.model_source === 'user' && l?.model === m.id} onclick={() => pickModel(m.id)}>
        <span class="dot"></span>
        <span class="port">{m.id}</span>
        <span class="tag">{m.name}</span>
      </button>
    {/each}
    <p class="note">{t('model.note', { name: nameOf(l?.model) || t('model.unknown') })}</p>
  </div>
{/if}

<style>
  .model { cursor: pointer; color: var(--text); background: none; border: 0; font: inherit; height: 100%; }
  .model:hover { color: var(--accent); }
  .id { font-weight: 600; }
  .id.unknown { color: var(--error); }
  .src, .count { color: var(--label); }
  .caret { font-size: 10px; color: var(--dim); }
  .menu {
    z-index: 70; min-width: 300px; padding: 6px; border-radius: var(--r-md); overflow-y: auto;
    background: var(--raised); border: 1px solid var(--border-off); box-shadow: var(--float-shadow);
    font: 400 13.5px var(--f-body);
  }
  .head { margin: 6px 8px 4px; font: 600 11.5px var(--f-display); letter-spacing: 0.06em; text-transform: uppercase; color: var(--label); }
  .menu button {
    display: flex; align-items: center; gap: 10px; width: 100%; padding: 7px 8px; border-radius: var(--r-sm);
    text-align: left; color: var(--text);
  }
  .menu button:hover, .menu button:focus-visible { background: var(--track); }
  .dot { flex: none; width: 9px; height: 9px; border-radius: 50%; border: 1.5px solid var(--dim); }
  .on .dot { border-color: var(--accent); background: var(--accent); }
  .port { flex: 1; }
  .tag { font: 500 12px var(--f-value); color: var(--label); }
  .note { margin: 6px 8px 4px; max-width: 300px; font-size: 12.5px; line-height: 1.45; color: var(--label); }
</style>
