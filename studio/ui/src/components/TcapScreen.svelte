<!--
  The pedal's 50 tone capture memories (protocol 25): each with its mode, name and what an empty one is; the picked
  one with the record's own details and its 512-tap FIR, and its .tcap written out, its FIR exported as an IR .wav
  and a .tcap written into a slot after saying exactly what the slot loses.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import { tcap } from '../lib/tcap.svelte';
  import { studio } from '../lib/store.svelte';
  import { decimal, num, t } from '../lib/i18n.svelte';

  $effect(() => { untrack(() => void tcap.enter()); });

  const slots = $derived(tcap.slots);
  const s = $derived(tcap.slot);
  const r = $derived(tcap.record);
  const d = $derived(tcap.draft);
  const used = $derived(slots ? slots.filter((x) => x.used).length : 0);
  const total = $derived(slots?.length ?? 50);
  const khz = (hz?: number) => (hz ? `${decimal(String(Math.round(hz / 100) / 10))} kHz` : '–');
  const db = (v: number) => `${v > 0 ? '+' : ''}${num(v, 2)} dB`;
  const level = (v: number) => `${v > 0 ? '+' : ''}${num(v, 1)} dB`;
  /** the library id of the captured model, when it has one (a guitar capture has none) */
  const hex = (id: number) => `0x${id.toString(16).toUpperCase().padStart(8, '0')}`;
  // the backend's mode text starts lower case (it is also a sentence part); a line of its own starts upper case
  const cap = (x: string) => (x ? x.charAt(0).toUpperCase() + x.slice(1) : '');

  /** the FIR as a line: the first 300 taps (6.8 ms), the same as the IRs screen's impulse */
  function wave(x: number[], w: number, h: number) {
    const n = 300, peak = Math.max(...x.slice(0, n).map(Math.abs), 1e-9);
    return x.slice(0, n).map((v, i) => `${i ? 'L' : 'M'}${((i / (n - 1)) * w).toFixed(1)},${(h / 2 - (v / peak) * (h / 2 - 2)).toFixed(1)}`).join('');
  }

  function take(node: HTMLInputElement) { node.focus(); node.select(); }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && d && !d.busy) {
      e.stopPropagation();
      tcap.draft = null;
    }
  }
</script>

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>Tone Capture</h1>
      <span class="sub">{t('tcap.sub')}</span>
    </div>
    {#if slots}<span class="count">{t('tcap.count', { n: used, total })}</span>{/if}
    {#if slots}
      <button class="refresh" onclick={() => tcap.refresh()} disabled={tcap.reading}>
        <Icon name="loop" size={15} stroke={2} /> {t('tcap.refresh')}
      </button>
    {/if}
  </header>

  {#if tcap.old}
    <div class="body"><section class="panel"><p class="note">
      {t('tcap.old', { protocol: studio.hello?.protocol ?? '?' })}</p></section></div>
  {:else if !slots}
    <p class="note">{t('tcap.loading')}</p>
  {:else}
    <div class="body">
      <div class="slots" role="listbox" aria-label={t('tcap.slots_aria')}>
        {#each slots as x (x.slot)}
          <button role="option" aria-selected={x.slot === tcap.picked} class="slot" class:empty={!x.used}
                  class:picked={x.slot === tcap.picked} onclick={() => tcap.pick(x.slot)}
                  ondblclick={() => { void tcap.pick(x.slot); void tcap.pickFile(); }}>
            <span class="num">{x.slot + 1}</span>
            <span class="nm">{x.used ? x.name : t('tcap.empty')}</span>
            <span class="kd">{x.used ? cap(x.mode_text) : ''}</span>
          </button>
        {/each}
      </div>

      {#if s}
        <section class="detail" class:empty={!s.used} aria-label={t('tcap.slot', { n: s.slot + 1 })}>
          <div class="headrow">
            <div class="who">
              <span class="label">{t('tcap.slot', { n: s.slot + 1 })}</span>
              <h2>{s.used ? s.name : t('tcap.empty_title')}</h2>
            </div>
          </div>
          {#if !s.used}
            <p class="hint">{t('tcap.hint_empty')}</p>
          {:else if tcap.reading}
            <p class="hint">{t('tcap.reading', { n: s.slot + 1 })}</p>
          {:else if tcap.failed || !r}
            <p class="lost">{t('tcap.damaged')}</p>
          {:else}
            <p class="kind"><Icon name="tcap" size={17} stroke={2} /> {cap(r.mode_text)}</p>
            {#if r.samples.length}
              <div class="imp">
                <span>{t('tcap.taps', { n: r.taps, ms: num(r.ms, 1) })}</span>
                <svg viewBox="0 0 600 60" preserveAspectRatio="none" role="img" aria-label={t('tcap.fir_aria')}>
                  <path d={wave(r.samples, 600, 60)} />
                </svg>
              </div>
            {/if}
            <dl class="facts">
              <div><dt>{t('tcap.source')}</dt><dd>{r.source_name || t('tcap.no_source')}{#if r.source_id}
                <span class="id">{hex(r.source_id)}</span>{/if}</dd></div>
              <div><dt>{t('tcap.level')}</dt><dd>{level(r.level_db)}</dd></div>
              <div><dt>{t('tcap.boost')}</dt><dd>{db(r.max_boost)}</dd></div>
              <div><dt>{t('tcap.cut')}</dt><dd>{db(r.max_cut)}</dd></div>
              <div><dt>{t('tcap.rate')}</dt><dd>{khz(r.sample_rate)}</dd></div>
              <div><dt>{t('tcap.source_on')}</dt><dd>{r.source_on ? t('tcap.on') : t('tcap.off')}</dd></div>
            </dl>
            <p class="hint">
              {#if r.mode === 0}{t('tcap.guit_note')} {/if}
              {t('tcap.hint_used')} {t('tcap.level_note')}
            </p>
            {#if r.mode === 0}<p class="hint">{t('tcap.hint_guit')}</p>{/if}
            <p class="hint small">{t('tcap.wav_note')}</p>
          {/if}
          <div class="acts">
            <button class={s.used ? 'warn' : 'primary'} onclick={() => tcap.pickFile()}>
              <Icon name="upload" size={16} stroke={2.1} /> {t('tcap.import')}
            </button>
            {#if r}
              <button onclick={() => tcap.exportTcap()}>
                <Icon name="file" size={15} stroke={2} /> {t('tcap.export_tcap')}
              </button>
              <button onclick={() => tcap.exportWav()}>
                <Icon name="download" size={15} stroke={2} /> {t('tcap.export_wav')}
              </button>
            {/if}
            {#if s.used}
              <button class="del" onclick={() => tcap.remove()} disabled={tcap.reading}>
                <Icon name="trash" size={15} stroke={2} /> {t('tcap.delete')}
              </button>
            {/if}
          </div>
        </section>
      {/if}
    </div>
  {/if}
</div>

{#if d}
  {@const old = slots?.[d.slot]}
  <div class="veil" role="presentation" onclick={() => !d.busy && (tcap.draft = null)}></div>
  <div class="sheet" role="dialog" aria-modal="true" aria-labelledby="tcap-title" tabindex="-1" onkeydown={key}>
    <h3 id="tcap-title">{t('tcap.confirm_title', { n: d.slot + 1 })}</h3>
    <p class="file"><Icon name="file" size={15} stroke={2} /> {d.file.file} · {cap(d.file.mode_text)} ·
      {t('tcap.taps', { n: d.file.taps, ms: num(d.file.ms, 1) })}</p>
    <dl class="facts">
      <div><dt>{t('tcap.source')}</dt><dd>{d.file.source_name || t('tcap.no_source')}{#if d.file.source_id}
        <span class="id">{hex(d.file.source_id)}</span>{/if}</dd></div>
      <div><dt>{t('tcap.level')}</dt><dd>{level(d.file.level_db)}</dd></div>
      <div><dt>{t('tcap.peak')}</dt><dd>{num(d.file.peak, 2)}</dd></div>
    </dl>
    <label class="name"><span>{t('tcap.name_label')}</span>
      <input bind:value={d.name} maxlength="17" spellcheck="false" use:take />
    </label>
    <p class="lost" class:safe={!old?.used}>
      {#if !old?.used}{t('tcap.slot_empty')}
      {:else}{t('tcap.replaces_before', { n: d.slot + 1 })} <b>{old.name}</b> {t('tcap.replaces_after', { mode: cap(old.mode_text) })}{/if}
    </p>
    <footer>
      <button onclick={() => (tcap.draft = null)} disabled={d.busy}>{t('common.cancel')}</button>
      <button class={old?.used ? 'danger' : 'primary'} disabled={d.busy || !d.name.trim()} onclick={() => tcap.write()}>
        {d.busy ? t('common.writing') : old?.used ? t('tcap.replace_in', { n: d.slot + 1 }) : t('tcap.write_to', { n: d.slot + 1 })}
      </button>
    </footer>
  </div>
{/if}

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 12px; padding: 8px 20px 14px; }
  .title { display: flex; align-items: baseline; gap: 14px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .count { font-size: 14px; color: var(--second); white-space: nowrap; }
  .refresh {
    display: flex; align-items: center; gap: 6px; flex: none; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--surface); color: var(--second); font: 600 14px/1 var(--f-display);
  }
  .refresh:hover:not(:disabled) { background: var(--raised); color: var(--primary); }
  .refresh:disabled { opacity: 0.5; cursor: default; }
  .note { margin: 24px; color: var(--second); }
  .panel { flex: 1; min-width: 0; padding: 20px 24px; border-radius: 16px; background: var(--sunk); }
  .panel .note { margin: 0; max-width: 680px; font-size: 15px; line-height: 1.45; }
  .id { margin-left: 6px; font: 600 14px var(--f-body); color: var(--quiet); }
  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }

  /* the places: two columns of 25; a capture's number in amber, a mode under its name, empty ones sunk */
  .slots {
    flex: none; width: 400px; display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px;
    align-content: start; overflow-y: auto;
  }
  .slot {
    display: grid; grid-template-columns: 28px minmax(0, 1fr); grid-template-rows: auto auto; column-gap: 8px;
    align-content: center; align-items: center; height: 56px; padding: 0 14px; border-radius: 12px;
    background: var(--surface); text-align: left; transition: background 0.15s, box-shadow 0.15s;
  }
  .slot:hover { background: var(--deep); }
  .slot.picked { box-shadow: inset 0 0 0 2px var(--primary); }
  .slot.empty { background: var(--sunk); }
  .slot.empty:hover { background: var(--surface); }
  .slot.empty.picked { box-shadow: inset 0 0 0 2px var(--mid); }
  .num { grid-row: 1 / 3; font: 700 17px var(--f-display); color: var(--accent); }
  .empty .num { grid-row: 1; color: var(--faint); font-size: 15px; }
  .nm { font: 600 16px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .empty .nm { color: var(--faint); font-weight: 500; font-size: 15px; }
  .kd { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .empty .kd { display: none; }

  .detail {
    flex: 1; min-width: 0; overflow-y: auto; display: flex; flex-direction: column; padding: 20px 24px 24px;
    border-radius: 16px; background: var(--sunk); --c: var(--accent);
  }
  .detail.empty { --c: var(--quiet); }
  .headrow { display: flex; align-items: flex-start; gap: 12px; }
  .who { flex: 1; min-width: 0; }
  .label { font: 700 15px var(--f-display); color: var(--accent); }
  h2 { margin: 2px 0 6px; font: 600 32px/36px var(--f-display); overflow-wrap: anywhere; }
  .detail.empty h2 { margin-bottom: 14px; color: var(--faint); }
  .kind { display: flex; align-items: center; gap: 7px; margin: 0 0 14px; font: 600 15px var(--f-display); color: var(--c); }
  .imp { display: flex; align-items: center; gap: 12px; margin: 0 0 16px; }
  .imp span { flex: none; font-size: 13px; color: var(--quiet); }
  .imp svg { flex: 1; height: 56px; border-radius: 10px; background: var(--bg); }
  .imp path { fill: none; stroke: var(--accent); stroke-width: 1.4; vector-effect: non-scaling-stroke; }
  .detail .facts { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 12px; margin: 0 0 16px; }
  .facts dt { font-size: 13px; color: var(--quiet); }
  .facts dd { margin: 2px 0 0; font: 600 17px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .hint { margin: 0 0 12px; max-width: 680px; font-size: 15px; line-height: 1.45; color: var(--second); }
  .hint.small { font-size: 13px; color: var(--quiet); }
  .acts { display: flex; gap: 8px; flex-wrap: wrap; margin-top: auto; padding-top: 12px; }
  .acts button, .sheet footer button {
    display: flex; align-items: center; gap: 7px; height: 40px; padding: 0 18px; border-radius: 20px;
    background: var(--surface); font: 600 15px/1 var(--f-display); white-space: nowrap; transition: background 0.15s;
  }
  .acts button :global(svg) { color: var(--second); }
  .acts button:hover:not(:disabled) { background: var(--raised); }
  .acts .primary, .sheet .primary { background: var(--accent); color: var(--on-fill); }
  .acts .primary :global(svg) { color: var(--on-fill); }
  .acts .primary:hover:not(:disabled), .sheet .primary:hover:not(:disabled) { background: var(--accent-hover); }
  /* writing into a slot: the app's own action, but not the loud fill */
  .acts .warn { background: var(--accent-bg); color: var(--accent); }
  .acts .warn :global(svg) { color: var(--accent); }
  .acts .warn:hover:not(:disabled) { background: var(--accent-low); }
  /* deleting one: quiet here, the sheet that asks is where the weight is */
  .acts .del { margin-left: auto; color: var(--error); }
  .acts .del :global(svg) { color: var(--error); }
  .acts .del:hover:not(:disabled) { background: var(--raised); }

  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%); width: min(560px, calc(100vw - 48px));
    padding: 22px 22px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  .sheet h3 { margin: 0 0 6px; font: 600 22px var(--f-display); }
  .file { display: flex; align-items: center; gap: 6px; margin: 0 0 14px; font-size: 14px; color: var(--second); }
  .sheet .facts { display: flex; gap: 28px; flex-wrap: wrap; margin: 0 0 16px; }
  .name { display: flex; flex-direction: column; gap: 6px; margin-bottom: 14px; }
  .name span { font-size: 13px; color: var(--quiet); }
  .name input {
    height: 38px; padding: 0 12px; border-radius: 10px; background: var(--sunk); border: 0; outline: none;
    font: 600 17px var(--f-display); user-select: text;
  }
  .name input:focus { box-shadow: inset 0 0 0 1.5px var(--accent); }
  .lost { margin: 6px 0 16px; font-size: 15px; line-height: 1.45; color: var(--accent); }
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
