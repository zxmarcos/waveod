<script lang="ts">
  // The pedal's tuner and looper. Neither reports back: the tuner's reading and the loop's state show on the pedal.
  import { t } from '../lib/i18n.svelte';
  import { remote } from './store.svelte';
  import type { Action } from './types';
  import Sheet from './Sheet.svelte';

  type Command = Extract<Action, { type: 'looper' }>['cmd'];
  const COMMANDS = [['record', '●', 'phone.loop_record'], ['play', '▶', 'phone.loop_play'], ['stop', '■', 'phone.loop_stop'],
                    ['undo', '↺', 'phone.loop_undo']] as const;

  let tuning = $state(false);
  let looping = $state(false);
  let erasing = $state(false);

  function tune(on: boolean) {
    tuning = on;
    remote.run({ type: 'tuner', set: on ? 'on' : 'off' });
  }
  const loop = (cmd: Command) => remote.run({ type: 'looper', cmd });
</script>

<div class="tools">
  <button onclick={() => tune(true)}>{t('phone.tuner')}</button>
  <button class={{ on: looping }} aria-expanded={looping} onclick={() => (looping = !looping)}>{t('phone.looper')}</button>
</div>

{#if looping}
  <div class="looper">
    {#each COMMANDS as [cmd, sign, key] (cmd)}
      <button class={cmd} onclick={() => loop(cmd)}><span aria-hidden="true">{sign}</span>{t(key)}</button>
    {/each}
    <button onclick={() => (erasing = true)}><span aria-hidden="true">✕</span>{t('phone.loop_erase')}</button>
  </div>
{/if}

{#if tuning}
  <Sheet title={t('phone.tuner')} close={() => tune(false)}>
    <p>{t('phone.tuner_text')}</p>
    <button class="done" onclick={() => tune(false)}>{t('phone.tuner_off')}</button>
  </Sheet>
{/if}

{#if erasing}
  <Sheet title={t('phone.loop_erase')} close={() => (erasing = false)}>
    <p>{t('phone.loop_erase_text')}</p>
    <div class="answers">
      <button onclick={() => (erasing = false)}>{t('phone.cancel')}</button>
      <button onclick={() => { erasing = false; loop('erase'); }}>{t('phone.loop_erase')}</button>
    </div>
  </Sheet>
{/if}

<style>
  button {
    font: inherit; color: var(--primary); background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-md); min-height: 44px; min-width: 0; touch-action: manipulation; cursor: pointer;
  }
  .tools { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; }
  .tools button.on { background: var(--picked); border-color: var(--accent); }
  .looper { display: grid; grid-template-columns: repeat(5, minmax(0, 1fr)); gap: 6px; }
  .looper button { display: flex; flex-direction: column; align-items: center; justify-content: center; min-height: 64px; padding: 4px 2px; font-size: 14px; }
  .looper span { font-size: 22px; line-height: 1.1; }
  .looper .record span { color: var(--error); }
  p { margin: 0 0 16px; }
  .done { width: 100%; }
  .answers { display: flex; justify-content: flex-end; gap: 10px; }
  .answers button { min-width: 110px; }
</style>
