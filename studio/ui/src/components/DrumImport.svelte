<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  // A MIDI file on its way into a place: what the pedal will play (the converted score), what the file gave and
  // what it lost, the name on the pedal, the kick and snare kit, loop or once. Nothing is written until "Gravar".
  import Icon from './Icon.svelte';
  import DrumRoll from './DrumRoll.svelte';
  import { drums, pedalName } from '../lib/drums.svelte';
  import { num, t } from '../lib/i18n.svelte';

  const d = $derived(drums.draft!);
  const p = $derived(d.preview);
  const replaced = $derived(drums.state?.slots[d.place] ?? null);

  function setKit(kit: string) { if (kit !== p.kit) void drums.reconvert(kit, p.once); }
  function setOnce(once: boolean) { if (once !== p.once) void drums.reconvert(p.kit, once); }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      if (!d.busy) drums.draft = null;
    }
  }
  function focusName(node: HTMLInputElement) { node.focus(); node.select(); }
  const secs = (s: number) => (s >= 60 ? `${Math.floor(s / 60)} min ${Math.round(s % 60)} s` : `${num(s, 1)} s`);
</script>

<div class="veil" role="presentation" onclick={() => !d.busy && (drums.draft = null)}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="imp-title" tabindex="-1" onkeydown={key}>
  <header>
    <h3 id="imp-title">{replaced ? t('drums.replace_title', { n: d.place + 1 }) : t('drums.import_to_title', { n: d.place + 1 })}</h3>
    <span class="file"><Icon name="file" size={15} stroke={2} /> {p.file}</span>
  </header>

  <dl class="facts">
    <div><dt>{t('drums.tempo')}</dt><dd>{p.bpm ? `${p.bpm} BPM` : t('drums.no_tempo')}</dd></div>
    <div><dt>{t('drums.bars')}</dt><dd>{p.bars} · {secs(p.seconds)}</dd></div>
    <div><dt>{t('drums.notes')}</dt><dd>{p.notes}</dd></div>
    <div><dt>{t('drums.events')}</dt><dd>{t('drums.of', { n: p.events, max: drums.state?.max_events ?? 2000 })}</dd></div>
  </dl>
  {#if p.dropped || p.cut || p.all_channels}
    <ul class="warn">
      {#if p.dropped}<li>{t('drums.dropped', { list: p.dropped })}</li>{/if}
      {#if p.cut}<li>{t('drums.cut', { bars: p.bars, cut: p.cut })}</li>{/if}
      {#if p.all_channels}<li>{t('drums.all_channels')}</li>{/if}
    </ul>
  {/if}

  <div class={['preview', { busy: d.busy }]}>
    <DrumRoll roll={p} bar={p.bar} />
  </div>

  <div class="form">
    <label class="name">
      <span>{t('drums.name_short')}</span>
      <input value={d.name} maxlength="16" spellcheck="false" {@attach fromAction(focusName)}
             oninput={(e) => { d.name = pedalName(e.currentTarget.value); e.currentTarget.value = d.name; }}
             onkeydown={(e) => e.key === 'Enter' && !d.busy && drums.commit()} />
    </label>
    <div class="field">
      <span>{t('drums.kit')}</span>
      <div class="seg" role="radiogroup" aria-label={t('drums.kit')}>
        <button role="radio" aria-checked={p.kit === 'acustico'} class={{ on: p.kit === 'acustico' }} onclick={() => setKit('acustico')}>{t('drums.kit_acoustic')}</button>
        <button role="radio" aria-checked={p.kit === 'eletronico'} class={{ on: p.kit === 'eletronico' }} onclick={() => setKit('eletronico')}>{t('drums.kit_electronic')}</button>
      </div>
    </div>
    <div class="field">
      <span>{t('drums.at_end')}</span>
      <div class="seg" role="radiogroup" aria-label={t('drums.at_end')}>
        <button role="radio" aria-checked={!p.once} class={{ on: !p.once }} onclick={() => setOnce(false)}>
          <Icon name="loop" size={14} stroke={2} /> {t('drums.at_end_loop')}</button>
        <button role="radio" aria-checked={p.once} class={{ on: p.once }} onclick={() => setOnce(true)}>
          <Icon name="once" size={14} stroke={2} /> {t('drums.at_end_once')}</button>
      </div>
    </div>
  </div>

  <footer>
    <p class={{ lost: !!replaced }}>
      {replaced ? t('drums.replaces', { name: replaced.name, n: d.place + 1 }) : t('drums.place_empty', { n: d.place + 1 })}
    </p>
    <button onclick={() => (drums.draft = null)} disabled={d.busy}>{t('common.cancel')}</button>
    <button class={replaced ? 'danger' : 'primary'} onclick={() => drums.commit()} disabled={d.busy || !d.name.trim()}>
      {t('drums.write_to', { n: d.place + 1 })}
    </button>
  </footer>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); animation: fade 0.18s; }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 50%; transform: translate(-50%, -50%);
    width: min(940px, calc(100vw - 48px)); max-height: calc(100vh - 48px); overflow-y: auto;
    padding: 22px 24px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
    animation: rise 0.24s var(--ease-out);
  }
  .sheet:focus { outline: none; }
  header { display: flex; align-items: baseline; gap: 14px; margin-bottom: 14px; }
  h3 { margin: 0; font: 600 24px/1.1 var(--f-display); }
  .file { display: flex; align-items: center; gap: 6px; font-size: 14px; color: var(--second); min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .facts { display: flex; gap: 32px; margin: 0 0 14px; flex-wrap: wrap; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 16px var(--f-display); }
  .warn { margin: 0 0 14px; padding: 10px 14px 10px 30px; border-radius: 12px; background: var(--accent-bg); color: var(--accent); font-size: 14px; line-height: 1.45; }
  .preview { margin-bottom: 16px; transition: opacity 0.15s; }
  .preview.busy { opacity: 0.45; }
  .form { display: flex; gap: 22px; flex-wrap: wrap; align-items: flex-end; margin-bottom: 18px; }
  .name, .field { display: flex; flex-direction: column; gap: 6px; }
  .name span, .field > span { font-size: 13px; color: var(--quiet); }
  .name input {
    width: 250px; height: 34px; padding: 0 12px; border-radius: 10px; background: var(--sunk); border: 0; outline: none;
    font: 600 17px var(--f-display); user-select: text;
  }
  .name input:focus { box-shadow: inset 0 0 0 1.5px var(--accent); }
  .seg { display: flex; gap: 2px; height: 34px; padding: 3px; border-radius: 17px; background: var(--sunk); }
  .seg button {
    display: flex; align-items: center; gap: 6px; padding: 0 14px; border-radius: 14px;
    font: 600 15px var(--f-display); color: var(--second); transition: background 0.15s, color 0.15s;
  }
  .seg button:hover:not(.on) { color: var(--primary); }
  .seg button.on { background: var(--raised); color: var(--primary); }
  footer { display: flex; align-items: center; gap: 8px; }
  footer p { flex: 1; margin: 0; font-size: 14px; color: var(--second); }
  footer p.lost { color: var(--accent); }
  footer button {
    height: 36px; padding: 0 16px; border-radius: 18px; background: var(--raised); font: 600 15px/1 var(--f-display);
    transition: background 0.15s;
  }
  footer button:hover:not(:disabled) { background: var(--picked); }
  footer button:disabled { opacity: 0.5; cursor: default; }
  footer .primary { background: var(--accent); color: var(--on-fill); }
  footer .primary:hover:not(:disabled) { background: var(--accent-hover); }
  footer .danger { background: var(--error); color: var(--on-error); }
  footer .danger:hover:not(:disabled) { background: var(--error-hover); }
  @keyframes fade { from { opacity: 0; } }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, calc(-50% + 8px)); } }
</style>
