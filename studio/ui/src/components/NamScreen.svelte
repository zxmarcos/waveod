<!--
  The Clone slots (33; 20 or 10 on earlier firmware): what each holds (empty, the original's capture, a NAM capture and the rate it runs at), and a
  .nam going into one after saying exactly what the slot loses. A slot is the player's own capture: never a click away
  from being overwritten.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import T3kSheet from './T3kSheet.svelte';
  import t3kMark from '../assets/tone3000/t3k-mark.svg';
  import { KIND, nam } from '../lib/nam.svelte';
  import { studio } from '../lib/store.svelte';
  import { t3k } from '../lib/t3k.svelte';
  import { decimal, num, t } from '../lib/i18n.svelte';
  import type { NamFile } from '../lib/types';

  $effect(() => { untrack(() => void nam.enter()); });

  const slots = $derived(nam.slots);
  const s = $derived(nam.slot);
  const d = $derived(nam.draft);
  const n = $derived(slots ? slots.filter((x) => x.kind === KIND.NAM || x.kind === KIND.NAM48).length : 0);
  const total = $derived(slots?.length ?? 20);
  // a Clone capture (the original's, or a long IR 2 one from a file) in grey, NAM in amber
  const tone = (k: number) =>
    (k === KIND.EMPTY ? 'empty' : k === KIND.ORIGINAL || k === KIND.LONG ? 'orig' : k === KIND.BROKEN ? 'bad' : 'nam');
  const khz = (hz?: number) => (hz ? `${decimal(String(Math.round(hz / 100) / 10))} kHz` : '–');
  const db = (v?: number | null) => (v === undefined || v === null ? '–' : `${num(v, 1)} dB`);
  // the backend's kind text starts lower case (it is also a sentence part); a line of its own starts upper case
  const cap = (s: string) => s.charAt(0).toUpperCase() + s.slice(1);
  let draftName = $state('');
  function startRename() {
    if (!s) return;
    draftName = s.name;
    nam.renaming = true;
  }
  function renameKey(e: KeyboardEvent) {
    if (e.key === 'Enter') void nam.rename(draftName);
    else if (e.key === 'Escape') { e.stopPropagation(); nam.renaming = false; }
  }
  function f2(e: KeyboardEvent) {
    if (e.key === 'F2' && !d && s && s.kind !== KIND.EMPTY) { e.preventDefault(); startRename(); }
  }
  function take(node: HTMLInputElement) { node.focus(); node.select(); }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && d && !d.busy) {
      e.stopPropagation();
      nam.draft = null;
    }
  }
</script>

<svelte:window onkeydown={f2} />

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>NAM</h1>
      <span class="sub">{t('nam.sub', { total })}</span>
    </div>
    {#if slots}<span class="count">{t('nam.count', { n, total })}</span>{/if}
  </header>

  {#if !slots}
    <p class="note">{t('nam.loading')}</p>
  {:else}
    <div class="body">
      <div class="slots" role="listbox" aria-label={t('nam.slots_aria')}>
        {#each slots as x (x.slot)}
          <button role="option" aria-selected={x.slot === nam.picked} class="slot {tone(x.kind)}"
                  class:picked={x.slot === nam.picked} onclick={() => { nam.picked = x.slot; nam.renaming = false; }}
                  ondblclick={() => { nam.picked = x.slot; void nam.choose(); }}>
            <span class="num">{x.slot + 1}</span>
            <span class="nm">{x.kind === KIND.EMPTY ? t('nam.empty') : x.name}</span>
            <span class="kd">{x.kind === KIND.EMPTY ? '' : cap(x.kind_text)}</span>
          </button>
        {/each}
      </div>

      {#if s}
        <section class="detail {tone(s.kind)}" aria-label={t('nam.slot', { n: s.slot + 1 })}>
          <div class="headrow">
            <div class="who">
              <span class="label">{t('nam.slot', { n: s.slot + 1 })}</span>
              {#if nam.renaming}
                <input class="rename" bind:value={draftName} maxlength="16" spellcheck="false" use:take onkeydown={renameKey}
                       onblur={() => (nam.renaming = false)} aria-label={t('nam.name_aria')} />
                <p class="hint">{t('irs.rename_hint')}</p>
              {:else}
                <h2>{s.kind === KIND.EMPTY ? t('nam.empty_title') : s.name}</h2>
              {/if}
            </div>
            {#if s.kind !== KIND.EMPTY && !nam.renaming}<button class="pill" onclick={startRename} title="F2"><Icon name="pencil" size={15} stroke={2} /> {t('irs.rename')}</button>{/if}
          </div>
          {#if s.kind !== KIND.EMPTY}<p class="kind"><Icon name="nam" size={17} stroke={2} /> {cap(s.kind_text)}</p>{/if}
          {#if s.sample_rate !== undefined}
            <dl class="facts">
              <div><dt>{t('nam.trained')}</dt><dd>{khz(s.sample_rate)}</dd></div>
              <div><dt>{t('nam.runs')}</dt><dd>{s.kind === KIND.NAM48 ? t('nam.runs_48') : t('nam.runs_44')}</dd></div>
              <div><dt>{t('nam.loudness')}</dt><dd>{db(s.loudness)}</dd></div>
              <div><dt>{t('nam.crc')}</dt><dd>{(s.crc ?? 0).toString(16).toUpperCase().padStart(8, '0')}</dd></div>
            </dl>
          {/if}
          <p class="hint">
            {#if s.kind === KIND.EMPTY}{t('nam.hint_empty')}
            {:else if s.kind === KIND.ORIGINAL}{t('nam.hint_original')}
            {:else if s.kind === KIND.LONG}{t('nam.hint_long')}
            {:else if s.kind === KIND.BROKEN}{t('nam.hint_broken')}
            {:else}{t('nam.hint_nam')}{/if}
          </p>
          <div class="acts">
            <button class={s.kind === KIND.EMPTY ? 'primary' : 'warn'} onclick={() => nam.choose()}>
              <Icon name="upload" size={16} stroke={2.1} /> {s.kind === KIND.EMPTY ? t('nam.write_capture') : t('nam.replace_capture')}
            </button>
            <button onclick={() => t3k.begin('nam', (f) => nam.offer(f as NamFile))}>
              <img class="t3k" src={t3kMark} alt="" /> {t('t3k.browse')}
            </button>
            {#if s.kind !== KIND.EMPTY && studio.canDeleteSlots}
              <button class="del" onclick={() => nam.remove()}><Icon name="trash" size={16} stroke={2} /> {t('store.erase_go')}</button>
            {/if}
          </div>
        </section>
      {/if}
    </div>
  {/if}
</div>

{#if d}
  {@const old = slots?.[d.slot]}
  <div class="veil" role="presentation" onclick={() => !d.busy && (nam.draft = null)}></div>
  <div class="sheet" role="dialog" aria-modal="true" aria-labelledby="nam-title" tabindex="-1" onkeydown={key}>
    <h3 id="nam-title">{t('nam.confirm_title', { n: d.slot + 1 })}</h3>
    <p class="file"><Icon name="file" size={15} stroke={2} /> {d.file.file}</p>
    {#if d.file.source}
      {@const src = d.file.source}
      <p class="source"><img src={t3kMark} alt="TONE3000" />
        <button onclick={() => t3k.open(src.url)}>{t('t3k.source', { title: src.title, creator: src.creator })}</button>
        {#if src.license}<span>· {src.license.toUpperCase()}</span>{/if}</p>
    {/if}
    {#if d.engine === 'capture'}
      <dl class="facts">
        <div><dt>{t('nam.network')}</dt><dd>{d.file.arch}</dd></div>
        <div><dt>{t('nam.filters')}</dt><dd>{t('nam.filters_taps', { a: d.file.ir1 ?? 0, b: d.file.ir2 ?? 0 })}</dd></div>
      </dl>
    {:else}
      <dl class="facts">
        <div><dt>{t('nam.network')}</dt><dd>{d.engine === 'nam' ? t('nam.weights', { n: d.file.weights }) : d.file.arch}</dd></div>
        <div><dt>{t('nam.trained')}</dt><dd>{khz(d.file.sample_rate)}</dd></div>
        <div><dt>{t('nam.loudness')}</dt><dd>{d.file.loudness === null ? t('nam.loudness_none') : db(d.file.loudness)}</dd></div>
      </dl>
    {/if}
    <label class="name"><span>{t('nam.name_label')}</span>
      <input bind:value={d.name} maxlength="16" spellcheck="false" use:take />
    </label>
    {#if d.file.lite && d.file.convert}
      <div class="seg" role="radiogroup" aria-label={t('nam.engine_aria')}>
        <button role="radio" aria-checked={d.engine === 'nam'} class:on={d.engine === 'nam'} disabled={d.busy}
                onclick={() => (d.engine = 'nam')}>{t('nam.engine_nam')}</button>
        <button role="radio" aria-checked={d.engine === 'clone'} class:on={d.engine === 'clone'} disabled={d.busy}
                onclick={() => (d.engine = 'clone')}>{t('nam.engine_clone')}</button>
      </div>
    {/if}
    {#if d.engine === 'capture'}
      <p class="hint">{t('nam.capture_hint', { kept: d.file.kept ?? 0, ir2: d.file.ir2 ?? 0 })}
        {#if d.file.levels}{t('nam.capture_levels')}{/if}</p>
    {/if}
    {#if d.engine === 'clone'}
      <p class="hint">{t('nam.convert_hint',{ arch: d.file.arch, di: d.file.di === 'editor' ? t('nam.di_editor') : t('nam.di_waveod') })}</p>
    {/if}
    {#if d.engine === 'nam' && d.file.rate48}
      <div class="seg" role="radiogroup" aria-label={t('nam.rate_aria')}>
        <button role="radio" aria-checked={!d.native} class:on={!d.native} onclick={() => (d.native = false)}>{t('nam.rate_48')}</button>
        <button role="radio" aria-checked={d.native} class:on={d.native} onclick={() => (d.native = true)}>{t('nam.rate_44')}</button>
      </div>
      <p class="hint">{d.native ? t('nam.native_hint') : t('nam.resampled_hint')}</p>
    {/if}
    <p class="lost" class:safe={!old || old.kind === KIND.EMPTY}>
      {#if !old || old.kind === KIND.EMPTY}{t('nam.slot_empty')}
      {:else}{t('nam.replaces_before', { n: d.slot + 1 })} <b>{old.name}</b> {t('nam.replaces_after', { kind: old.kind_text })}{/if}
    </p>
    <footer>
      <button onclick={() => (nam.draft = null)} disabled={d.busy}>{t('common.cancel')}</button>
      <button class={!old || old.kind === KIND.EMPTY ? 'primary' : 'danger'} disabled={d.busy || !d.name.trim()}
              onclick={() => nam.write()}>{!old || old.kind === KIND.EMPTY ? t('nam.write_to', { n: d.slot + 1 }) : t('nam.replace_in', { n: d.slot + 1 })}</button>
    </footer>
  </div>
{/if}

{#if t3k.st && t3k.kind === 'nam'}<T3kSheet />{/if}

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 12px; padding: 8px 20px 14px; }
  .title { display: flex; align-items: baseline; gap: 14px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .count { font-size: 14px; color: var(--second); white-space: nowrap; }
  .note { margin: 24px; color: var(--second); }
  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }

  /* the places: two columns; a capture's number in amber, the original's grey, a broken one red; empty ones sunk */
  .slots {
    flex: none; width: 400px; display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px;
    align-content: start; overflow-y: auto;
  }
  .slot {
    display: grid; grid-template-columns: 28px minmax(0, 1fr); grid-template-rows: auto auto; column-gap: 8px;
    align-content: center; align-items: center; height: 56px; padding: 0 14px; border-radius: 12px;
    background: var(--surface); text-align: left; transition: background 0.15s, box-shadow 0.15s;
    --c: var(--accent);
  }
  .slot:hover { background: var(--deep); }
  .slot.picked { box-shadow: inset 0 0 0 2px var(--primary); }
  .slot.empty { background: var(--sunk); }
  .slot.empty:hover { background: var(--surface); }
  .slot.empty.picked { box-shadow: inset 0 0 0 2px var(--mid); }
  .slot.orig { --c: var(--second); }
  .slot.bad { --c: var(--error); }
  .num { grid-row: 1 / 3; font: 700 17px var(--f-display); color: var(--c); }
  .empty .num { grid-row: 1; color: var(--faint); font-size: 15px; }
  .nm { font: 600 16px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .empty .nm { color: var(--faint); font-weight: 500; font-size: 15px; }
  .kd { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .bad .kd { color: var(--error); }
  .empty .kd { display: none; }

  .detail {
    flex: 1; min-width: 0; overflow-y: auto; display: flex; flex-direction: column; padding: 20px 24px 24px;
    border-radius: 16px; background: var(--sunk); --c: var(--accent);
  }
  .detail.orig { --c: var(--second); }
  .detail.bad { --c: var(--error); }
  .detail.empty { --c: var(--quiet); }
  .label { font: 700 15px var(--f-display); color: var(--accent); }
  h2 { margin: 2px 0 6px; font: 600 32px/36px var(--f-display); }
  .headrow { display: flex; align-items: flex-start; gap: 12px; }
  .who { flex: 1; min-width: 0; }
  .detail .pill { height: 32px; padding: 0 14px; flex: none; }
  .rename {
    display: block; width: min(420px, 100%); height: 40px; margin: 4px 0 4px; padding: 0 12px; border-radius: 10px;
    background: var(--deep); border: 0; box-shadow: inset 0 0 0 1.5px var(--accent); outline: none;
    font: 600 24px var(--f-display); user-select: text;
  }
  .detail.empty h2 { margin-bottom: 14px; color: var(--faint); }
  .kind { display: flex; align-items: center; gap: 7px; margin: 0 0 18px; font: 600 15px var(--f-display); color: var(--c); }
  .detail .facts { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; margin: 0 0 18px; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 17px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .hint { margin: 0 0 16px; max-width: 640px; font-size: 15px; line-height: 1.45; color: var(--second); }
  .acts { display: flex; gap: 8px; flex-wrap: wrap; margin-top: auto; padding-top: 12px; }
  .detail button, .sheet footer button {
    display: flex; align-items: center; gap: 7px; height: 40px; padding: 0 18px; border-radius: 20px;
    background: var(--surface); font: 600 15px/1 var(--f-display); white-space: nowrap; transition: background 0.15s;
  }
  .detail button :global(svg) { color: var(--second); }
  .detail button:hover:not(:disabled) { background: var(--raised); }
  .detail button .t3k { height: 13px; width: auto; }
  .detail .primary, .sheet .primary { background: var(--accent); color: var(--on-fill); }
  .detail .primary :global(svg) { color: var(--on-fill); }
  .detail .primary:hover:not(:disabled), .sheet .primary:hover:not(:disabled) { background: var(--accent-hover); }
  /* replacing a capture: still the app's own action, but not the loud fill */
  .detail .warn { background: var(--accent-bg); color: var(--accent); }
  .detail .warn :global(svg) { color: var(--accent); }
  .detail .warn:hover { background: var(--accent-low); }
  .detail .del, .detail .del :global(svg) { color: var(--error); }
  .detail .del { margin-left: auto; }

  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%); width: min(560px, calc(100vw - 48px));
    padding: 22px 22px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  .sheet h3 { margin: 0 0 6px; font: 600 22px var(--f-display); }
  .file { display: flex; align-items: center; gap: 6px; margin: 0 0 14px; font-size: 14px; color: var(--second); }
  .source { display: flex; align-items: center; gap: 6px; margin: -8px 0 14px; font-size: 14px; color: var(--second); }
  .source img { height: 11px; width: auto; }
  .source button { padding: 0; font: 600 14px var(--f-display); color: var(--primary); text-align: left; }
  .source button:hover { text-decoration: underline; }
  .sheet .facts { display: flex; gap: 28px; flex-wrap: wrap; margin: 0 0 16px; }
  .name { display: flex; flex-direction: column; gap: 6px; margin-bottom: 14px; }
  .name span { font-size: 13px; color: var(--quiet); }
  .name input {
    height: 38px; padding: 0 12px; border-radius: 10px; background: var(--sunk); border: 0; outline: none;
    font: 600 17px var(--f-display); user-select: text;
  }
  .name input:focus { box-shadow: inset 0 0 0 1.5px var(--accent); }
  .seg { display: flex; gap: 2px; height: 34px; padding: 3px; border-radius: 17px; background: var(--sunk); margin-bottom: 8px; }
  .seg button { flex: 1; border-radius: 14px; font: 600 15px var(--f-display); color: var(--second); transition: background 0.15s, color 0.15s; }
  .seg button:hover:not(:disabled) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  .seg button:disabled { opacity: 0.6; cursor: default; }
  .sheet .hint { font-size: 14px; }
  .lost { margin: 10px 0 18px; font-size: 15px; line-height: 1.45; color: var(--accent); }
  .lost.safe { color: var(--second); }
  .lost b { font-weight: 600; color: var(--primary); }
  .sheet footer { display: flex; justify-content: flex-end; gap: 8px; }
  .sheet footer button { height: 36px; padding: 0 16px; background: var(--raised); }
  .sheet footer button:not(.primary):not(.danger):hover:not(:disabled) { background: var(--picked); }
  .sheet footer button:disabled { opacity: 0.5; cursor: default; }
  .danger { background: var(--error) !important; color: var(--on-error); }
  .danger:hover:not(:disabled) { background: var(--error-hover) !important; }
  @media (max-width: 1240px) {
    .slots { width: 300px; grid-template-columns: 1fr; }
    .detail .facts { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  }
</style>
