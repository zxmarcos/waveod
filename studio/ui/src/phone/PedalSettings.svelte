<script lang="ts">
  // The pedal's GLOBAL settings, card by card as Studio has them (lib/globalset.ts).
  import type { Setting, SettingsReply } from '../lib/types';
  import { t } from '../lib/i18n.svelte';
  import { errorText } from '../lib/api';
  import { CARDS, knobOnly, type Row } from '../lib/globalset';
  import { remote } from './store.svelte';

  // the computer never lets the USB mode be changed from afar: it can take the connection away for good
  const NEVER = new Set(['usb_mode']);

  let values = $state<SettingsReply | null>(null);
  let error = $state('');
  let open = $state('');

  async function read(call: Promise<SettingsReply>) {
    try {
      values = await call;
      error = '';
    } catch (e) {
      error = errorText(e);
    }
  }
  read(remote.backend!.call<SettingsReply>('settings'));

  const of = (name: string) => values?.[name] as Setting | undefined;
  const set = (name: string, v: number) => read(remote.backend!.call<SettingsReply>('set_settings', { [name]: v }));
  const locked = (r: Row) => !remote.canSave || !!of(r.name)?.ro || knobOnly(r.name, of('master_out')?.value);
  const shown = (rows: Row[]) => rows.filter((r) => of(r.name) && !NEVER.has(r.name) && r.control.kind !== 'exp');
</script>

{#if error}<p class="note" role="alert">{error}</p>{/if}
{#if !remote.canSave}<p class="note">{t('phone.locked')}</p>{/if}

{#each CARDS as card (card.id)}
  {const rows = $derived(shown(card.rows))}
  {#if rows.length}
    <button class="card" aria-expanded={open === card.id} onclick={() => (open = open === card.id ? '' : card.id)}>
      {card.title} <span>{open === card.id ? '▴' : '▾'}</span>
    </button>
    {#if open === card.id}
      {#each rows as r (r.name)}
        {const s = $derived(of(r.name)!)}
        {const c = $derived(r.control)}
        <label class="row">
          <span>{r.title}</span>
          {#if c.kind === 'choice' || c.kind === 'switch' || c.kind === 'list'}
            {const options = $derived(c.kind === 'list' ? c.options
              : (c.kind === 'switch' ? [c.off, c.on] : c.options).map((o, i) => [i, o] as [number, string]))}
            <select value={s.value} disabled={locked(r)} onchange={(e) => set(r.name, Number(e.currentTarget.value))}>
              {#each options as [v, o] (v)}<option value={v}>{o}</option>{/each}
            </select>
          {:else if c.kind === 'tempo'}
            <input type="number" inputmode="numeric" min="0" max="300" value={s.value} disabled={locked(r)}
                   onchange={(e) => { const v = Number(e.currentTarget.value); set(r.name, v < 40 ? 0 : Math.min(300, v)); }} />
          {:else if c.kind === 'range'}
            <span class="range">
              <input type="range" min={s.min} max={s.max} step={s.step || 1} value={s.value} disabled={locked(r)}
                     onchange={(e) => set(r.name, Number(e.currentTarget.value))} />
              <b>{c.fmt ? c.fmt(s.value) : `${s.value}${c.unit ? ` ${c.unit}` : ''}`}</b>
            </span>
          {/if}
        </label>
      {/each}
    {/if}
  {/if}
{/each}

<style>
  .card { display: flex; justify-content: space-between; align-items: center; width: 100%; margin-top: 6px; }
  .row { display: flex; flex-wrap: wrap; gap: 6px 12px; align-items: center; justify-content: space-between; padding: 6px 4px; border-bottom: 1px solid var(--deep); }
  select, input[type='number'] { width: min(100%, 220px); }
  .range { display: flex; align-items: center; gap: 8px; }
  input[type='range'] { width: 160px; accent-color: var(--accent); }
  b { min-width: 4.5em; text-align: right; font-variant-numeric: tabular-nums; }
</style>
