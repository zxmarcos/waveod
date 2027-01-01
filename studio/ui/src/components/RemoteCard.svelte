<!--
  Remote control from a phone: off until turned on; a mobile device pairs only while this asks for one, after its six digits
  are compared here; each paired one plays, or also saves.
-->
<script lang="ts">
  import { onMount } from 'svelte';
  import { errorText } from '../lib/api';
  import { i18n, t } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import type { RemoteChanges, RemoteLevel, RemotePairing, RemoteStatus } from '../lib/types';

  let status = $state<RemoteStatus | null>(null);
  let pairing = $state<RemotePairing | null>(null);
  let failed = $state('');
  let asked = false;                                        // one request at a time

  const where = $derived(status?.addresses.length ? status.addresses.join(', ') : '?');
  const day = (s: number) => new Date(s * 1000).toLocaleDateString(i18n.lang);

  async function run<T>(fn: () => Promise<T>): Promise<T | undefined> {
    try {
      const out = await fn();
      failed = '';
      return out;
    } catch (e) {
      failed = errorText(e);
    }
  }

  const refresh = async () => { status = (await run(() => studio.direct((b) => b.remoteStatus()))) ?? status; };

  onMount(() => {
    void refresh();
    let n = 0;
    const timer = setInterval(async () => {
      if (asked || document.hidden) return;
      asked = true;
      if (pairing) {
        const s = await run(() => studio.direct((b) => b.remotePairState()));
        if (s && pairing) {
          pairing = s.open || s.code ? s : null;
          if (!pairing) await refresh();
        }
      } else if (++n % 4 === 0 && status?.enabled) await refresh();   // phones come and go
      asked = false;
    }, 700);
    return () => {
      clearInterval(timer);
      if (pairing) void studio.direct((b) => b.remotePairCancel()).catch(() => {});
    };
  });

  // no read of the status afterwards: it would clear the message of a change that was refused
  async function set(changes: RemoteChanges) {
    if (changes.enabled === false || changes.port !== undefined || changes.secure !== undefined) pairing = null;
    status = (await run(() => studio.direct((b) => b.remoteSet(changes)))) ?? status;
  }

  async function setPort(input: HTMLInputElement) {
    if (input.value) await set({ port: Number(input.value) });
    if (status) input.value = String(status.port);
  }

  async function setSecure(input: HTMLInputElement) {
    if (!input.checked) {
      input.checked = true;                                 // until confirmed
      const yes = await studio.ask({
        title: t('remote.insecure_title'), text: t('remote.insecure_text'),
        actions: [{ id: 'off', label: t('remote.insecure_confirm'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (yes !== 'off') return;
    }
    await set({ secure: !status?.secure });
    if (status) input.checked = status.secure;
  }

  async function startPairing() {
    await run(() => studio.direct((b) => b.remotePairStart()));
    if (!failed) pairing = { open: true, seconds: 120, code: null, device: null };
  }

  async function answer(allow: boolean) {
    const code = pairing?.code;
    if (!code) return;
    pairing = null;
    await run(() => studio.direct((b) => b.remotePairAnswer(allow, code)));
    await refresh();
  }

  async function cancel() {
    pairing = null;
    await run(() => studio.direct((b) => b.remotePairCancel()));
  }

  async function level(id: string, name: string, value: RemoteLevel) {
    if (value === 'full') {
      const yes = await studio.ask({
        title: t('remote.full_title', { name }), text: t('remote.full_text'),
        actions: [{ id: 'full', label: t('remote.full_confirm'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (yes !== 'full') return;
    }
    status = (await run(() => studio.direct((b) => b.remoteDeviceSet(id, value)))) ?? status;
  }

  async function remove(id: string, name: string) {
    const yes = await studio.ask({
      title: t('remote.remove_title', { name }), text: t('remote.remove_text'),
      actions: [{ id: 'remove', label: t('remote.remove'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (yes === 'remove') status = (await run(() => studio.direct((b) => b.remoteDeviceRemove(id)))) ?? status;
  }
</script>

<section class="panel remote" aria-label={t('remote.title')}>
  <h2>{t('remote.title')}</h2>
  <p class="text">{t('remote.text')}</p>
  {#if status}
    <label class="switch">
      <input type="checkbox" role="switch" checked={status.enabled}
             onchange={(e) => set({ enabled: e.currentTarget.checked })} />
      <span>{t('remote.enable')}</span>
    </label>
    <label class="switch">
      <input type="checkbox" role="switch" checked={status.login} onchange={(e) => set({ login: e.currentTarget.checked })} />
      <span>{t('remote.login')}</span>
    </label>
    <label class="switch">
      <input type="checkbox" role="switch" checked={status.secure} onchange={(e) => setSecure(e.currentTarget)} />
      <span>{t('remote.secure')}</span>
    </label>
    {#if !status.secure}
      <p class="small fail-line">{t('remote.insecure_warning')}</p>
    {/if}
    <label class="port">
      <span>{t('remote.port')}</span>
      <input type="number" min="1024" max="65535" value={status.port} onchange={(e) => setPort(e.currentTarget)} />
    </label>
    <p class="small">{t('remote.port_text')}</p>
    {#if status.running}
      <p class="small">{t('remote.where', { name: status.name, addresses: where, port: status.port })}</p>
    {/if}

    {#if pairing?.code}
      <div class="ask" role="alert">
        <p class="text">{t('remote.compare', { device: pairing.device?.name ?? '' })}</p>
        <p class="code">{pairing.code.slice(0, 3)} {pairing.code.slice(3)}</p>
        <div class="row">
          <button class="pill primary" onclick={() => answer(true)}>{t('remote.allow')}</button>
          <button class="pill" onclick={() => answer(false)}>{t('remote.refuse')}</button>
        </div>
      </div>
    {:else if pairing}
      <p class="small">{t('remote.waiting', { seconds: pairing.seconds })}</p>
      <div class="row"><button class="pill" onclick={cancel}>{t('common.cancel')}</button></div>
    {:else if status.enabled}
      <div class="row"><button class="pill primary" onclick={startPairing}>{t('remote.pair')}</button></div>
    {/if}

    {#if status.devices.length}
      <h3>{t('remote.phones')}</h3>
      <ul>
        {#each status.devices as d (d.id)}
          <li>
            <div class="who">
              <b>{d.name}</b>
              <small class={{ on: d.connected }}>{d.connected ? t('remote.connected') : t('remote.seen', { date: day(d.seen) })}</small>
              {#if d.secure !== status.secure}<small>{t('remote.other_mode')}</small>{/if}
            </div>
            <div class="seg" role="radiogroup" aria-label={t('remote.level', { name: d.name })}>
              {#each [['play', t('remote.level_play')], ['edit', t('remote.level_edit')], ['full', t('remote.level_full')]] as [value, label] (value)}
                <button role="radio" aria-checked={d.level === value} class={{ on: d.level === value }}
                        disabled={value === 'full' && !(d.secure && status.secure)}
                        title={value === 'full' && !(d.secure && status.secure) ? t('remote.full_needs_secure') : undefined}
                        onclick={() => level(d.id, d.name, value as RemoteLevel)}>{label}</button>
              {/each}
            </div>
            <button class="pill" onclick={() => remove(d.id, d.name)}>{t('remote.remove')}</button>
          </li>
        {/each}
      </ul>
      <p class="small">{t('remote.levels_text')}</p>
    {/if}
  {/if}
  {#if failed || status?.error}
    <p class="small fail-line">{failed || status?.error}</p>
  {/if}
</section>

<style>
  .panel { padding: 20px 24px 24px; border-radius: 16px; background: var(--sunk); min-height: 250px; }
  h2 { margin: 0 0 8px; font: 600 22px/28px var(--f-display); }
  h3 { margin: 20px 0 8px; font: 600 15px var(--f-display); color: var(--primary); }
  .text { margin: 0; font-size: 15px; line-height: 1.45; color: var(--second); }
  .small { margin: 10px 0 0; font-size: 13px; line-height: 1.5; color: var(--quiet); }
  .fail-line { color: var(--error); }
  .row { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; margin-top: 16px; }
  .pill {
    display: inline-flex; align-items: center; gap: 8px; height: 36px; padding: 0 16px; border-radius: 18px;
    background: var(--surface); font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap;
  }
  .pill:hover { background: var(--raised); }
  .pill.primary { background: var(--accent); color: var(--on-fill); }
  .pill.primary:hover { filter: brightness(1.08); background: var(--accent); }
  .switch { display: flex; align-items: center; gap: 12px; margin-top: 18px; font: 600 15px var(--f-display); cursor: pointer; }
  .switch input {
    -webkit-appearance: none; appearance: none; flex: none; position: relative; width: 36px; height: 22px; margin: 0;
    border-radius: 11px; background: var(--raised); cursor: pointer; transition: background 0.15s;
  }
  .switch input::after {
    content: ''; position: absolute; top: 3px; left: 3px; width: 16px; height: 16px; border-radius: 50%;
    background: var(--second); transition: transform 0.15s, background 0.15s;
  }
  .switch input:checked { background: var(--accent); }
  .switch input:checked::after { transform: translateX(14px); background: var(--on-fill); }
  .switch input:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
  .port { display: flex; align-items: center; gap: 12px; margin-top: 18px; font: 600 15px var(--f-display); }
  .port input {
    width: 96px; height: 36px; padding: 0 12px; border: 0; border-radius: 18px; background: var(--surface);
    font: 600 15px var(--f-display); font-variant-numeric: tabular-nums; color: var(--primary);
  }
  .port input:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
  .ask { margin-top: 16px; padding: 14px 16px 16px; border-radius: 12px; background: var(--surface); }
  .ask .row { margin-top: 8px; }
  .ask .pill:not(.primary) { background: var(--raised); }
  .code { margin: 8px 0; font: 600 40px/1 var(--f-display); font-variant-numeric: tabular-nums; color: var(--primary); }
  ul { list-style: none; margin: 0; padding: 0; }
  li { display: flex; align-items: center; gap: 12px; padding: 6px 0; }
  .who { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .who b { font: 600 15px var(--f-display); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .who small { font-size: 13px; color: var(--quiet); }
  .who small.on { color: var(--ok); }
  .seg { display: flex; gap: 2px; height: 36px; padding: 3px; border-radius: 18px; background: var(--surface); }
  .seg button { padding: 0 12px; border-radius: 15px; font: 600 15px var(--f-display); color: var(--second); white-space: nowrap; }
  .seg button.on { background: var(--raised); color: var(--primary); }
  .seg button:disabled { opacity: 0.4; cursor: default; }
</style>
