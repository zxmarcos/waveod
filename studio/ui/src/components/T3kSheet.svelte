<!--
  TONE3000's catalog as a source of files: while the catalog's window is open, a sheet that waits for it (it can
  bring the window back or give up); once a tone is picked, the tone as TONE3000 shows it (creator, gear, format,
  license, a link back to its page) and its models, one of which is downloaded into the screen's own draft sheet.
-->
<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  import Icon from './Icon.svelte';
  import logo from '../assets/tone3000/tone3000-logo.svg';
  import { SITE, t3k } from '../lib/t3k.svelte';
  import { t, tn } from '../lib/i18n.svelte';
  import type { MsgKey } from '../lib/i18n.svelte';

  const st = $derived(t3k.st);
  const tone = $derived(st?.tone);
  const models = $derived(st?.models ?? []);
  const nam = $derived(t3k.kind === 'nam');

  const GEARS: Record<string, MsgKey> = {
    amp: 't3k.gear_amp', 'amp-cab': 't3k.gear_amp_cab', 'full-rig': 't3k.gear_amp_cab', pedal: 't3k.gear_pedal',
    cab: 't3k.gear_cab', ir: 't3k.gear_cab', outboard: 't3k.gear_outboard', space: 't3k.gear_space',
    experimental: 't3k.gear_experimental',
  };
  const gear = (g: string) => (GEARS[g] ? t(GEARS[g]) : g);
  const arch = (a: number | null) => (a === null || a === undefined ? '' : `A${a}`);

  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && t3k.busy === null) {
      e.stopPropagation();
      t3k.close();
    }
  }
  function focus(node: HTMLElement) { node.focus(); }
</script>

{#if st}
  <div class="veil" role="presentation" onclick={() => t3k.busy === null && st.state !== 'waiting' && st.state !== 'loading' && t3k.close()}></div>
  <div class="sheet" role="dialog" aria-modal="true" aria-labelledby="t3k-title" tabindex="-1" onkeydown={key} {@attach fromAction(focus)}>
    <!-- the full logo first, at every entry to the flow (TONE3000's logo rules: the full logo before the T3K mark) -->
    <img class={['brand', { big: st.state === 'intro' }]} src={logo} alt="TONE3000" />
    {#if st.state === 'intro'}
      <span class="label">{t('t3k.intro_kicker')}</span>
      <h3 id="t3k-title">{t('t3k.intro_title')}</h3>
      <p class="text">{t('t3k.intro_text')}</p>
      <p class="hint">{t('t3k.intro_hint')}</p>
      <footer>
        <button class="powered" onclick={() => t3k.open(SITE)} title={t('t3k.powered')}>Powered by <img src={logo} alt="TONE3000" /></button>
        <button onclick={() => t3k.close()}>{t('common.cancel')}</button>
        <button class="primary" onclick={() => t3k.proceed()}>{t('t3k.continue')}</button>
      </footer>
    {:else if st.state === 'tone' && tone}
      <div class="tone">
        {#if tone.image}<img class="cover" src={tone.image} alt="" referrerpolicy="no-referrer" />{:else}<div class="cover none"><Icon name={nam ? 'nam' : 'CAB'} size={26} stroke={1.8} /></div>{/if}
        <div class="who">
          <h3 id="t3k-title">{tone.title}</h3>
          <p class="by">
            {#if tone.avatar}<img class="avatar" src={tone.avatar} alt="" referrerpolicy="no-referrer" />{/if}
            <button class="linky" onclick={() => t3k.open(tone.creator_url)}>{tone.username || tone.creator}</button>
            {#if tone.verified}<span class="ok" title={t('t3k.verified')}>✓</span>{/if}
          </p>
          <p class="chips">
            {#if tone.gear}<span>{gear(tone.gear)}</span>{/if}
            {#if tone.format}<span>{tone.format.toUpperCase()}</span>{/if}
            {#if tone.license}<span title={t('t3k.license')}>{tone.license.toUpperCase()}</span>{/if}
            {#each tone.makes.slice(0, 2) as m (m)}<span class="make">{m}</span>{/each}
          </p>
        </div>
        <button class="open" onclick={() => t3k.open(tone.url)} title={t('t3k.open_page')}><Icon name="link" size={15} stroke={2} /> {t('t3k.open_page')}</button>
      </div>
      {#if tone.description}<p class="desc">{tone.description}</p>{/if}

      <span class="label">{tn('t3k.models', models.length)}</span>
      {#if models.length}
        <div class="models" role="listbox" aria-label={t('t3k.models_aria')}>
          {#each models as m (m.id)}
            <button role="option" aria-selected={t3k.busy === m.id} class={['model', { busy: t3k.busy === m.id }]}
                    disabled={t3k.busy !== null} onclick={() => t3k.pick(m.id)}>
              <span class="nm">{m.name}</span>
              {#if m.size}<span class="tag">{m.size}</span>{/if}
              {#if arch(m.arch)}<span class="tag">{arch(m.arch)}</span>{/if}
              <span class="act">{#if t3k.busy === m.id}{t('t3k.downloading')}{:else}<Icon name="download" size={15} stroke={2} />{/if}</span>
            </button>
          {/each}
        </div>
        <p class="hint">{nam ? t('t3k.pick_hint_nam') : t('t3k.pick_hint_ir')}</p>
      {:else}
        <p class="hint">{nam ? t('t3k.no_models_nam') : t('t3k.no_models_ir')}</p>
      {/if}
      <footer>
        <button class="powered" onclick={() => t3k.open(SITE)} title={t('t3k.powered')}>Powered by <img src={logo} alt="TONE3000" /></button>
        <button onclick={() => t3k.again()} disabled={t3k.busy !== null}>{t('t3k.again')}</button>
        <button onclick={() => t3k.close()} disabled={t3k.busy !== null}>{t('common.cancel')}</button>
      </footer>
    {:else if st.state === 'error'}
      <h3 id="t3k-title">{t('t3k.error_title')}</h3>
      <p class="text">{st.error}</p>
      <footer>
        <button class="powered" onclick={() => t3k.open(SITE)} title={t('t3k.powered')}>Powered by <img src={logo} alt="TONE3000" /></button>
        <button onclick={() => t3k.again()}>{t('t3k.retry')}</button>
        <button class="primary" onclick={() => t3k.close()}>{t('t3k.close')}</button>
      </footer>
    {:else}
      <h3 id="t3k-title">{nam ? t('t3k.title_nam') : t('t3k.title_ir')}</h3>
      {#if st.state === 'loading'}
        <p class="text wait"><span class="spin" aria-hidden="true"></span> {t('t3k.loading')}</p>
      {:else}
        <p class="text">{t3k.inWindow ? t('t3k.waiting_window') : t('t3k.waiting_browser')}</p>
        <p class="hint">{nam ? t('t3k.scope_nam') : t('t3k.scope_ir')}</p>
      {/if}
      <footer>
        <button class="powered" onclick={() => t3k.open(SITE)} title={t('t3k.powered')}>Powered by <img src={logo} alt="TONE3000" /></button>
        {#if t3k.inWindow && st.state === 'waiting'}<button onclick={() => t3k.show()}>{t('t3k.show')}</button>{/if}
        <button onclick={() => t3k.close()}>{t('common.cancel')}</button>
      </footer>
    {/if}
  </div>
{/if}

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%); width: min(620px, calc(100vw - 48px));
    max-height: calc(100vh - 80px); display: flex; flex-direction: column;
    padding: 22px 22px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  h3 { margin: 0 0 6px; font: 600 22px/1.2 var(--f-display); }
  .brand { align-self: flex-start; height: 18px; width: auto; margin: 0 0 14px; }
  .brand.big { height: 34px; margin-bottom: 18px; }
  .text { margin: 4px 0 10px; font-size: 15px; line-height: 1.45; }
  .hint { margin: 0 0 14px; font-size: 14px; line-height: 1.45; color: var(--second); }
  .wait { display: flex; align-items: center; gap: 10px; color: var(--second); }
  .spin { width: 16px; height: 16px; border-radius: 50%; border: 2px solid var(--raised); border-top-color: var(--accent); animation: spin 0.8s linear infinite; }
  @keyframes spin { to { transform: rotate(360deg); } }

  .tone { display: grid; grid-template-columns: 72px 1fr auto; gap: 14px; align-items: start; margin-bottom: 16px; }
  .cover { width: 72px; height: 72px; border-radius: 12px; object-fit: cover; background: var(--surface); }
  .cover.none { display: grid; place-items: center; color: var(--second); }
  .who { min-width: 0; }
  .who h3 { overflow: hidden; display: -webkit-box; -webkit-line-clamp: 2; line-clamp: 2; -webkit-box-orient: vertical; }
  .by { display: flex; align-items: center; gap: 7px; margin: 0 0 8px; font-size: 14px; color: var(--second); }
  .avatar { width: 20px; height: 20px; border-radius: 50%; object-fit: cover; }
  .ok { color: var(--accent); font-weight: 700; }
  .linky { padding: 0; font: 600 14px var(--f-display); color: var(--primary); }
  .linky:hover { text-decoration: underline; }
  .chips { display: flex; flex-wrap: wrap; gap: 6px; margin: 0; }
  .chips span { padding: 3px 9px; border-radius: 10px; background: var(--surface); font: 600 13px var(--f-display); color: var(--second); }
  .open {
    display: flex; align-items: center; gap: 6px; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--surface); font: 600 15px/1 var(--f-display); white-space: nowrap; transition: background 0.15s;
  }
  .open :global(svg) { color: var(--second); }
  .open:hover { background: var(--raised); }

  .desc {
    margin: -4px 0 14px; font-size: 14px; line-height: 1.45; color: var(--second); white-space: pre-line;
    overflow: hidden; display: -webkit-box; -webkit-line-clamp: 3; line-clamp: 3; -webkit-box-orient: vertical;
  }
  .label { font-size: 13px; color: var(--quiet); margin-bottom: 8px; }
  .models { flex: 1 1 auto; min-height: 60px; max-height: 340px; overflow-y: auto; display: flex; flex-direction: column; gap: 6px; margin-bottom: 10px; }
  .model {
    display: flex; align-items: center; gap: 10px; min-height: 44px; padding: 0 14px; border-radius: 12px;
    background: var(--surface); text-align: left; transition: background 0.15s, box-shadow 0.15s;
  }
  .model:hover:not(:disabled) { background: var(--raised); }
  .model:disabled { cursor: default; }
  .model:disabled:not(.busy) { opacity: 0.5; }
  .model.busy { box-shadow: inset 0 0 0 1.5px var(--accent); }
  .model .nm { flex: 1; min-width: 0; font: 600 16px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .tag { font-size: 13px; color: var(--second); }
  .act { display: flex; align-items: center; min-width: 18px; justify-content: flex-end; font-size: 13px; color: var(--accent); }
  .model:not(.busy) .act { color: var(--second); }

  footer { display: flex; justify-content: flex-end; align-items: center; gap: 8px; }
  footer button {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 16px; border-radius: 18px;
    background: var(--raised); font: 600 15px/1 var(--f-display); transition: background 0.15s;
  }
  footer button:hover:not(:disabled) { background: var(--picked); }
  footer button:disabled { opacity: 0.5; cursor: default; }
  footer .powered {
    margin-right: auto; padding: 0; height: auto; background: none !important;
    font: 600 13px var(--f-display); color: var(--quiet);
  }
  footer .powered:hover { color: var(--primary); }
  footer .powered img { height: 12px; width: auto; }
  footer .primary { background: var(--accent); color: var(--on-fill); }
  footer .primary:hover:not(:disabled) { background: var(--accent-hover); }
</style>
