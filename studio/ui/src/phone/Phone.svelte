<script lang="ts">
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import { remote } from './store.svelte';
  import { ask } from './host';
  import Surface from './Surface.svelte';
  import Deck from './Deck.svelte';
  import Settings from './Settings.svelte';
  import Studio from './Studio.svelte';
  import Sheet from './Sheet.svelte';
  import Advanced from './Advanced.svelte';
  import Tools from './Tools.svelte';
  import type { Kind } from './types';

  const VIEWS: [Kind, MsgKey][] = [['presets', 'phone.presets'], ['stomp', 'phone.stomp'],
                                   ['scenes', 'phone.scenes']];
  const TITLES = { save: 'phone.save_title', revert: 'phone.revert_title', discard: 'phone.discard_title' } as const;
  const TEXTS = { save: 'phone.save_text', revert: 'phone.revert_text', discard: 'phone.discard_text' } as const;
  const YES = { save: 'phone.save', revert: 'phone.revert', discard: 'phone.discard' } as const;

  // the level is set at the computer and read when connecting: connect again, then start over
  async function recheck() {
    await ask('reconnect');
    location.reload();
  }
  const asked = $derived(remote.ask && remote.ask.kind !== 'unlock' ? remote.ask.kind : 'save');
  const preset = $derived(remote.state?.preset);
  let settings = $state(false);
  // the full view is chosen once and stays until it is left
  let full = $state(localStorage.getItem('phone.full') === 'on');
  function useFull(on: boolean) {
    full = on;
    localStorage.setItem('phone.full', on ? 'on' : 'off');
  }
  const label = (i: number) => String(Math.floor(i / 4) + 1).padStart(2, '0') + 'ABCD'[i % 4];
</script>

<div class="phone">
  <header>
    <button class="title" disabled={!preset} onclick={() => (remote.listing = true)}>
      <span class="place">{preset?.label ?? '--'}</span>
      <span class="name">{preset?.name ?? t('phone.no_pedal')}</span>
      {#if preset?.modified}<span class="dot" title={t('phone.modified')}></span>{/if}
    </button>
    {#if remote.backend?.demo}
      <span class="hint">{t('phone.demo')}</span>
    {:else if remote.backend?.name}
      <span class="hint">{remote.backend.name}</span>
    {/if}
    <button class="full" onclick={() => useFull(true)}>{t('phone.full')}</button>
    <button class="gear" aria-label={t('phone.settings')} onclick={() => (settings = true)}>⚙︎</button>
  </header>

  {#if preset?.modified}
    <div class="changes">
      <span class="hint">{t('phone.modified')}</span>
      <button onclick={() => (remote.ask = { kind: 'revert' })}>{t('phone.revert')}</button>
      {#if remote.canSave}
        <button class="save" onclick={() => (remote.ask = { kind: 'save' })}>{t('phone.save')}</button>
      {:else}
        <button onclick={() => (remote.ask = { kind: 'unlock' })}>{t('phone.unlock')}</button>
      {/if}
    </div>
  {/if}

  <nav>
    {#each VIEWS as [kind, key] (kind)}
      <button class={{ on: !remote.advancedOpen && remote.view === kind }} onclick={() => remote.show(kind)}>{t(key)}</button>
    {/each}
    {#if remote.advanced}
      <button class={{ on: remote.advancedOpen }} onclick={() => (remote.advancedOpen = true)}>{t('phone.advanced')}</button>
    {/if}
  </nav>

  {#if remote.connected && !remote.advancedOpen}<Tools />{/if}

  {#if remote.error}<p class="error" role="alert">{remote.error}</p>{/if}

  <main>
    {#if remote.advancedOpen}
      <Advanced />
    {:else if remote.connected}
      <Surface />
      <Deck />
    {:else}
      <p class="away">{remote.state?.pedal.message || t('phone.looking')}</p>
    {/if}
  </main>
</div>

{#if settings}
  <Settings close={() => (settings = false)} />
{/if}
{#if full && remote.state}
  <Studio close={() => useFull(false)} />
{/if}

{#if remote.listing}
  <Sheet title={t('phone.all_presets')} close={() => (remote.listing = false)}>
    <ul>
      {#each remote.presets as p (p.index)}
        <li>
          <button class={{ on: p.active }} onclick={() => remote.run({ type: 'preset', index: p.index })}>
            <span class="place">{label(p.index)}</span> {p.name}
          </button>
        </li>
      {/each}
    </ul>
  </Sheet>
{/if}

{#if remote.ask?.kind === 'unlock'}
  <Sheet title={t('phone.unlock_title')} close={() => (remote.ask = null)}>
    <p>{t('phone.unlock_text')}</p>
    <div class="answers">
      <button onclick={() => (remote.ask = null)}>{t('phone.cancel')}</button>
      <button class="yes" onclick={recheck}>{t('phone.check_again')}</button>
    </div>
  </Sheet>
{:else if remote.ask}
  <Sheet title={t(TITLES[asked])} close={() => (remote.ask = null)}>
    <p>{t(TEXTS[asked], { place: preset?.label ?? '', name: preset?.name ?? '' })}</p>
    <div class="answers">
      <button onclick={() => (remote.ask = null)}>{t('phone.cancel')}</button>
      <button class="yes" onclick={() => remote.confirm()}>{t(YES[asked])}</button>
    </div>
  </Sheet>
{/if}

<style>
  :global(html), :global(body), :global(#app) { height: 100%; margin: 0; overflow: hidden; }
  :global(body) {
    background: var(--bg); color: var(--primary); font: 500 17px var(--f-body);
    -webkit-user-select: none; user-select: none; -webkit-touch-callout: none;
  }
  .phone {
    height: 100%; box-sizing: border-box; display: flex; flex-direction: column; gap: 10px;
    padding: calc(env(safe-area-inset-top) + 8px) calc(env(safe-area-inset-right) + 12px)
             calc(env(safe-area-inset-bottom) + 8px) calc(env(safe-area-inset-left) + 12px);
  }
  button {
    font: inherit; color: inherit; background: var(--surface); border: 1px solid var(--deep);
    border-radius: var(--r-md); min-height: 44px; touch-action: manipulation; cursor: pointer;
  }
  button:disabled { cursor: default; }
  header { display: flex; align-items: center; gap: 10px; }
  .title { flex: 1; min-width: 0; display: flex; align-items: baseline; gap: 10px; padding: 8px 12px; text-align: left; }
  .place { color: var(--accent); font-weight: 700; font-variant-numeric: tabular-nums; }
  .name { font-size: 24px; font-weight: 700; overflow: hidden; white-space: nowrap; text-overflow: ellipsis; }
  .dot { flex: none; width: 10px; height: 10px; border-radius: 50%; background: var(--accent); align-self: center; }
  .save, .answers .yes { background: var(--accent); color: var(--on-fill); border-color: transparent; font-weight: 700; padding: 0 18px; }
  .changes { display: flex; align-items: center; justify-content: flex-end; gap: 8px; }
  .changes .hint { margin-right: auto; max-width: none; text-align: left; }
  .changes button { padding: 0 16px; }
  .hint { color: var(--second); font-size: 14px; max-width: 9em; text-align: right; }
  .full { flex: none; padding: 0 14px; border-color: var(--accent); }
  .gear { flex: none; width: 44px; font-size: 22px; }
  nav { display: grid; grid-auto-flow: column; grid-auto-columns: 1fr; gap: 6px; }
  nav button { min-width: 0; padding: 0 4px; font-size: 15px; }
  nav button.on { background: var(--picked); border-color: var(--accent); }
  .error { margin: 0; color: var(--error); background: var(--error-bg); border-radius: var(--r-sm); padding: 6px 10px; }
  main { flex: 1; min-height: 0; display: flex; flex-direction: column; gap: 10px; }
  .away { margin: auto; color: var(--second); text-align: center; }
  ul { list-style: none; margin: 0; padding: 0; display: grid; gap: 6px; }
  li button { width: 100%; text-align: left; padding: 8px 12px; }
  li button.on { border-color: var(--accent); }
  p { margin: 0 0 16px; }
  .answers { display: flex; justify-content: flex-end; gap: 10px; }
  .answers button { min-width: 110px; }

  /* a wide screen (iPad, or a phone on its side): the adjustments beside the surface */
  @media (orientation: landscape) and (min-width: 640px) {
    main { flex-direction: row; }
  }
</style>
