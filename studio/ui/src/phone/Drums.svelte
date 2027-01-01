<script lang="ts">
  // The drum machine: the bank's pattern or one of the player's own.
  import type { DrumState } from '../lib/types';
  import { t } from '../lib/i18n.svelte';
  import { errorText } from '../lib/api';
  import { remote } from './store.svelte';

  let drums = $state<DrumState | null>(null);
  let error = $state('');

  async function read(call: Promise<DrumState>) {
    try {
      drums = await call;
      error = '';
    } catch (e) {
      error = errorText(e);
    }
  }
  read(remote.backend!.call<DrumState>('drums'));

  const play = (place: number | null, on: boolean) => read(remote.backend!.call<DrumState>('drum_play', place, on));
  const playing = (place: number | null) => !!drums?.playing && drums.playing_place === place;
</script>

{#if error}<p class="note" role="alert">{error}</p>{/if}
{#if drums}
  <div class="list">
    <button class={{ on: playing(null) }} onclick={() => play(null, !playing(null))}>
      {playing(null) ? '■' : '▶'} {t('phone.bank_pattern')}
    </button>
    {#each drums.slots as slot, i (i)}
      {#if slot}
        <button class={{ on: playing(i) }} onclick={() => play(i, !playing(i))}>
          {playing(i) ? '■' : '▶'} {slot.name} <small>{slot.bpm} BPM</small>
        </button>
      {/if}
    {/each}
  </div>
{/if}

<style>
  .list { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); gap: 6px; }
  .list button { text-align: left; min-height: 56px; }
  small { color: var(--second); }
</style>
