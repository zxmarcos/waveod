<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  // A newer waveod on GitHub: what changed (the release's notes), what here is older (the pedal's firmware, this
  // Studio) and the way to each update. Opened by itself once per version (updates.popUp), by the top bar's
  // notice and from the pedal screen.
  import Icon from './Icon.svelte';
  import { t } from '../lib/i18n.svelte';
  import { updates } from '../lib/updates.svelte';

  const r = $derived(updates.release!);

  /** the changelog's Markdown as paragraphs and bullets (its lines are wrapped: a line indented two spaces goes on
   *  the one before); `code` and **bold** marks dropped */
  type Block = { bullet: boolean; text: string };
  const blocks = $derived.by(() => {
    const out: Block[] = [];
    let cur: Block | null = null;
    for (const raw of (r?.notes ?? '').split(/\r?\n/)) {
      const line = raw.replace(/`([^`]*)`/g, '$1').replace(/\*\*([^*]*)\*\*/g, '$1');
      if (!line.trim()) { cur = null; continue; }
      if (/^\s*[-*] /.test(line)) {
        cur = { bullet: true, text: line.replace(/^\s*[-*] /, '').trim() };
        out.push(cur);
      } else if (cur && (cur.bullet ? /^\s{2,}/.test(line) : true)) {
        cur.text += ' ' + line.trim();
      } else {
        cur = { bullet: false, text: line.trim() };
        out.push(cur);
      }
    }
    return out;
  });

  function take(node: HTMLElement) { node.focus(); }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      updates.open = false;
    }
  }
</script>

<div class="veil" role="presentation" onclick={() => (updates.open = false)}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="upd-title" tabindex="-1" onkeydown={key} {@attach fromAction(take)}>
  <h3 id="upd-title">{t('upd.title', { version: r.tag })}</h3>
  <p class="sub">{updates.any ? t('upd.sub') : t('upd.sub_current')}</p>

  <ul class="parts">
    <li>
      <span class="what"><Icon name="pedal" size={16} stroke={2} /> {t('upd.pedal')}</span>
      {#if updates.pedalNewer}
        <span class="ver"><s>{updates.pedalVersion}</s> → <b>{r.tag}</b></span>
        <button class="primary" onclick={() => updates.updatePedal()}>{t('upd.update_pedal')}</button>
      {:else if updates.pedalOlder}
        <span class="ver dim">{t('upd.pending', { version: r.tag })}</span>
      {:else if updates.pedalOwnBuild}
        <span class="ver dim">{t('upd.own_build', { version: updates.pedalVersion })}</span>
      {:else if updates.pedalVersion}
        <span class="ver ok">{t('upd.current', { version: updates.pedalVersion })}</span>
      {:else}
        <span class="ver dim">{t('upd.no_pedal')}</span>
      {/if}
    </li>
    <li>
      <span class="what"><Icon name="file" size={16} stroke={2} /> waveod Studio</span>
      {#if updates.studioNewer}
        <span class="ver"><s>v{updates.studioVersion}</s> → <b>{r.tag}</b></span>
        <button class="primary" onclick={() => updates.getStudio()}>{t('upd.get_studio')}</button>
      {:else if updates.studioOlder}
        <span class="ver dim">{t('upd.pending', { version: r.tag })}</span>
      {:else}
        <span class="ver ok">{t('upd.current', { version: `v${updates.studioVersion}` })}</span>
      {/if}
    </li>
  </ul>

  {#if blocks.length}
    <h4>{t('upd.changes')}</h4>
    <div class="notes">
      {#each blocks as b, i (i)}
        {#if b.bullet}<p class="bullet">{b.text}</p>{:else}<p>{b.text}</p>{/if}
      {/each}
    </div>
  {/if}

  <footer>
    <button class="link" onclick={() => updates.openPage()}>{t('upd.see_page')}</button>
    <span class="gap"></span>
    {#if updates.any && updates.skipped !== r.version}
      <button onclick={() => updates.skip()}>{t('upd.skip')}</button>
    {/if}
    <button onclick={() => (updates.open = false)}>{t('pedal.close')}</button>
  </footer>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%); width: min(620px, calc(100vw - 48px));
    max-height: calc(100vh - 48px); overflow-y: auto;
    padding: 20px 22px 18px; border-radius: 14px; background: var(--raised); border: 1px solid var(--border-off); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  h3 { margin: 0 0 4px; font: 700 22px var(--f-display); }
  .sub { margin: 0 0 14px; font-size: 14px; color: var(--label); }
  .parts { list-style: none; margin: 0 0 6px; padding: 0; }
  .parts li { display: flex; align-items: center; gap: 14px; min-height: 48px; border-bottom: 1px solid var(--line); }
  .what { display: flex; align-items: center; gap: 8px; width: 170px; flex: none; font: 600 15px var(--f-display); }
  .ver { flex: 1; font: 500 13.5px var(--f-value); color: var(--text); }
  .ver s { color: var(--off); }
  .ver b { color: var(--accent); font-weight: 600; }
  .ver.ok { color: var(--ok); }
  .ver.dim { color: var(--label); font-family: var(--f-body); }
  h4 { margin: 16px 0 6px; font: 600 12.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .notes { max-height: 260px; overflow-y: auto; padding-right: 6px; font-size: 13.5px; line-height: 1.55; color: var(--label); }
  .notes p { margin: 0 0 8px; }
  .notes p:first-child { color: var(--text); }
  .notes .bullet { position: relative; padding-left: 16px; }
  .notes .bullet::before { content: ''; position: absolute; left: 3px; top: 0.62em; width: 5px; height: 5px; border-radius: 50%; background: var(--accent); }
  footer { display: flex; align-items: center; gap: 8px; margin-top: 16px; }
  .gap { flex: 1; }
  button { height: 36px; padding: 0 14px; border-radius: var(--r-sm); border: 1px solid var(--border-off); font: 600 15px var(--f-display); white-space: nowrap; }
  button:hover { background: var(--track); }
  .primary { background: var(--accent); color: var(--accent-ink); border-color: var(--accent); font-weight: 700; }
  .primary:hover { background: var(--accent-hover); }
  .link { border-color: transparent; padding: 0 6px; color: var(--label); text-decoration: underline; text-underline-offset: 3px; }
  .link:hover { background: none; color: var(--text); }
</style>
