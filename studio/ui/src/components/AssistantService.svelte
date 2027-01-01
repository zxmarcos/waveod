<!-- Author: Matt Lalumiere -->
<!--
  The service the person's own assistant app connects to: one button, its state in a line, and the details behind it
  (which apps know about Studio, what was last asked for, the command for any other app).
-->
<script lang="ts">
  import { assistant, APP_NAMES } from '../lib/assistant.svelte';
  import { t } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';

  let open = $state(false);
  const s = $derived(assistant.service);
  const dot = $derived(!s?.on ? 'off' : s.clients.length ? 'connected' : 'ready');
  const line = $derived(dot === 'off' ? t('ai.svc_off') : dot === 'ready' ? t('ai.svc_ready')
    : t('ai.svc_connected', { name: s!.clients.filter(Boolean).join(', ') || t('ai.svc_an_app') }));
  const ACTIONS = { catalog: 'ai.svc_did_catalog', preset: 'ai.svc_did_preset', propose: 'ai.svc_did_propose' } as const;
  const last = $derived(s?.last
    ? t(ACTIONS[s.last.action as keyof typeof ACTIONS] ?? 'ai.svc_did_catalog',
        { name: s.last.client || t('ai.svc_an_app'), time: new Date(s.last.at * 1000).toLocaleTimeString() })
    : t('ai.svc_nothing'));

  async function copy() {
    await navigator.clipboard.writeText(s!.command);
    studio.say(t('ai.svc_copied'));
  }
</script>

<div class="service">
  <h3>{t('ai.svc_title')}</h3>
  <button class="status" aria-expanded={open} onclick={() => { open = !open; void assistant.readService(); }}>
    <i class={dot}></i><span role="status">{line}</span><small>{open ? t('ai.svc_hide') : t('ai.svc_details')}</small>
  </button>
  <button class={s?.on ? 'quiet' : 'primary'} disabled={!s} onclick={() => assistant.setApp(!s?.on)}>
    {s?.on ? t('ai.svc_stop') : t('ai.svc_enable')}
  </button>

  {#if open && s}
    <div class="details">
      <p>{t('ai.svc_about')}</p>
      <ul>
        {#each s.apps as a (a.id)}
          <li>
            <b>{APP_NAMES[a.id]}</b>
            <span>{!a.found && !a.added ? t('ai.svc_not_found') : !a.added ? t('ai.svc_not_added') : a.current ? t('ai.svc_added') : t('ai.svc_outdated')}</span>
            <div class="row">
              {#if a.found && (!a.added || !a.current)}
                <button class="link" disabled={assistant.connecting} onclick={() => assistant.connect(a.id, true)}>{a.added ? t('ai.svc_update') : t('ai.app_add')}</button>
              {/if}
              {#if a.added}
                <button class="link" disabled={assistant.connecting} onclick={() => assistant.connect(a.id, false)}>{t('ai.app_remove')}</button>
              {/if}
            </div>
          </li>
        {/each}
      </ul>
      <p>{t('ai.svc_restart')}</p>
      <p><b>{t('ai.svc_last')}</b> {last}</p>
      <p>{t('ai.svc_other')}</p>
      <code>{s.command}</code>
      <button class="link" onclick={copy}>{t('ai.svc_copy')}</button>
    </div>
  {/if}
</div>

<style>
  .service { display: flex; flex-direction: column; gap: 8px; }
  h3 { margin: 0; font: 600 15px var(--f-display); }
  p { margin: 0; font-size: 13px; color: var(--quiet); }
  .status { display: flex; align-items: center; gap: 8px; padding: 8px 10px; border-radius: 10px; background: var(--surface); text-align: left; }
  .status span { flex: 1; font-size: 13px; }
  .status small { font-size: 12px; color: var(--quiet); text-decoration: underline; }
  i { flex: none; width: 9px; height: 9px; border-radius: 50%; background: var(--faint); }
  i.ready { background: var(--accent); }
  i.connected { background: #3ecf6e; }
  .quiet, .primary { align-self: flex-start; min-height: 32px; padding: 0 14px; border-radius: 16px; font: 600 14px/1 var(--f-display); }
  .quiet { background: var(--surface); }
  .primary { background: var(--accent); color: var(--on-fill); }
  .details { display: flex; flex-direction: column; gap: 8px; }
  ul { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: 8px; }
  li { display: flex; flex-direction: column; gap: 2px; font-size: 13px; }
  li span { color: var(--quiet); }
  .row { display: flex; gap: 12px; }
  .link { align-self: flex-start; padding: 0; font-size: 13px; text-decoration: underline; color: var(--second); }
  code { font-size: 12px; overflow-wrap: anywhere; user-select: all; color: var(--second); }
</style>
