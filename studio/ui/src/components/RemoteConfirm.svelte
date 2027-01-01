<!--
  A mobile device asks to write firmware: nothing is written without a yes here. Read all the time, whatever the
  screen: the service refuses such a call when no window is reading (remote/approval.py).
-->
<script lang="ts">
  import { onMount } from 'svelte';
  import { fromAction } from 'svelte/attachments';
  import { t } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import type { RemoteConfirm } from '../lib/types';

  let ask = $state<RemoteConfirm | null>(null);

  onMount(() => {
    let busy = false;
    const timer = setInterval(async () => {
      if (busy) return;
      busy = true;
      try {
        ask = await studio.direct((b) => b.remoteConfirmState());
      } catch {
        ask = null;                                         // no backend yet
      }
      busy = false;
    }, 1000);
    return () => clearInterval(timer);
  });

  async function answer(allow: boolean) {
    const id = ask?.id;
    if (!id) return;
    ask = null;
    await studio.direct((b) => b.remoteConfirmAnswer(id, allow)).catch(() => {});
  }

  // the focus starts on Refuse: a key pressed for something else must not write firmware
  const focusRefuse = (node: HTMLElement) => node.querySelector<HTMLElement>('button.refuse')?.focus();
</script>

{#if ask}
  <div class="veil" role="presentation"></div>
  <div class="box" role="alertdialog" aria-modal="true" aria-labelledby="rc-title" aria-describedby="rc-text"
       tabindex="-1" onkeydown={(e) => { if (e.key === 'Escape') { e.stopPropagation(); void answer(false); } }}
       {@attach fromAction(focusRefuse)}>
    <h3 id="rc-title">{t('remote.confirm_title', { device: ask.device })}</h3>
    <p id="rc-text">{t('remote.confirm_text', { file: ask.file, version: ask.version, kb: Math.round(ask.size / 1024) })}</p>
    <p class="small">SHA-256 {ask.sha256}… · {t('remote.confirm_seconds', { seconds: ask.seconds })}</p>
    <div class="actions">
      <button class="danger" onclick={() => answer(true)}>{t('remote.confirm_write')}</button>
      <button class="refuse" onclick={() => answer(false)}>{t('remote.refuse')}</button>
    </div>
  </div>
{/if}

<style>
  .veil { position: fixed; inset: 0; z-index: 70; background: var(--veil); }
  .box {
    position: fixed; z-index: 71; left: 50%; top: 40%; transform: translate(-50%, -50%);
    width: min(460px, calc(100vw - 32px)); padding: 24px 24px 22px; border-radius: 16px;
    background: var(--deep); box-shadow: var(--float-shadow);
  }
  .box:focus { outline: none; }
  h3 { margin: 0 0 10px; font: 600 26px/30px var(--f-display); color: var(--primary); }
  p { margin: 0 0 12px; font-size: 15px; line-height: 1.5; color: var(--second); overflow-wrap: anywhere; }
  .small { margin-bottom: 22px; font-size: 13px; color: var(--quiet); font-variant-numeric: tabular-nums; }
  .actions { display: flex; flex-direction: row-reverse; flex-wrap: wrap; gap: 8px; }
  button {
    height: 36px; padding: 0 16px; border-radius: 18px; background: var(--raised); color: var(--primary);
    font: 600 15px var(--f-display); white-space: nowrap;
  }
  button.danger { background: var(--error); color: var(--on-error); }
  button:focus-visible { outline: 2px solid var(--primary); outline-offset: 2px; }
</style>
