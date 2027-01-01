<!--
  Preset volume levelling (lib/level.svelte.ts). First the presets to measure (a bank's four by default), with
  what the run needs: a sound in Reamp, the expression pedal at the toe, the guitar quiet. Then each measured
  preset with its loudness and the volume that brings it to the target; the target is the median by default (no
  louder than the quietest preset can reach) or a reference preset's. "Aplicar" writes the ticked ones.
-->
<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  import Icon from './Icon.svelte';
  import { level, type Proposal } from '../lib/level.svelte';
  import { reamp } from '../lib/reamp.svelte';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { decimal, t, tn } from '../lib/i18n.svelte';

  let picking = $state(!level.rows.length);
  const props = $derived(level.proposals);
  const changes = $derived(level.changes);

  const num = (v: number, d = 1) => `${v < 0 ? '−' : ''}${decimal(Math.abs(v).toFixed(d))}`;
  const signed = (v: number) => `${v > 0.05 ? '+' : ''}${num(v)}`;
  const duration = (s: number) => (s < 90 ? t('level.seconds', { n: Math.round(s) }) : t('level.minutes', { n: Math.round(s / 60) }));

  const banks = $derived.by(() => {
    const out: { b: number; list: number[] }[] = [];
    for (let b = 0; b < 60; b++) {
      const list = [0, 1, 2, 3].map((k) => b * 4 + k).filter((i) => !isVacant(studio.presets[i]));
      if (list.length) out.push({ b, list });
    }
    return out;
  });
  const all = $derived(banks.flatMap((x) => x.list));
  const here = $derived.by(() => {
    const at = studio.picked ?? studio.rig?.index ?? 0, bank = at - (at % 4);
    return [0, 1, 2, 3].map((k) => bank + k);
  });
  function toggleBank(list: number[]) {
    const on = list.every((i) => level.picked.includes(i));
    level.setPicked(on ? level.picked.filter((i) => !list.includes(i)) : [...new Set([...level.picked, ...list])].sort((a, b) => a - b));
  }

  // the time a run takes follows the loop (a sound opened or its loop changed while this is open)
  $effect(() => {
    void reamp.info?.start;
    void reamp.info?.end;
    void level.replan();
  });

  async function measure() {
    reamp.open = false;                     // its panel would cover this one's buttons; the loop is locked anyway
    await level.measure();
    if (level.rows.length) picking = false;
  }

  function status(p: Proposal): { text: string; tone: string } {
    switch (p.status) {
      case 'silent': return { text: t('level.st_silent'), tone: 'muted' };
      case 'zero': return { text: t('level.st_zero'), tone: 'muted' };
      case 'same': return { text: t('level.st_same'), tone: 'ok' };
      case 'limit': return { text: t('level.st_limit', { lufs: num(p.after ?? 0) }), tone: 'warn' };
      default: return { text: '', tone: '' };
    }
  }

  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && !studio.progress && !studio.dialog) {
      e.stopPropagation();
      level.close();
    }
  }
  function take(node: HTMLElement) { node.focus(); }
</script>

<div class="veil" role="presentation" onclick={() => !studio.progress && level.close()}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="level-title" tabindex="-1" onkeydown={key} {@attach fromAction(take)}>
  <header>
    <h3 id="level-title"><span class="kicker">{t('level.kicker')}</span>{t('level.title')}</h3>
    <div class="sound">
      <Icon name="file" size={15} stroke={2} />
      {#if reamp.loaded}
        <span title={reamp.info?.name}>{reamp.info?.name}</span>
        {#if level.plan}<b>{t('level.loop', { s: decimal(level.plan.loop.toFixed(1)) })}</b>{/if}
      {:else}
        <span class="none">{t('level.no_sound_short')}</span>
      {/if}
      <button class="link" onclick={() => { reamp.open = true; void reamp.start(); }}>{t('level.open_reamp')}</button>
    </div>
    <button class="close" onclick={() => level.close()} aria-label={t('reamp.close')}><Icon name="close" size={18} stroke={2.2} /></button>
  </header>

  {#if picking}
    {#if !reamp.loaded}
      <p class="warn">{t('level.no_sound')}</p>
    {:else if reamp.st && !reamp.st.available}
      <p class="warn">{t('reamp.unavailable')}</p>
    {/if}
    <ul class="hints">
      <li>{t('level.hint_exp')}</li>
      <li>{t('level.hint_quiet')}</li>
      <li>{t('level.hint_where')}</li>
    </ul>

    <div class="quick">
      <span class="n">{t('level.pick')}</span>
      <button class="chip" onclick={() => level.setPicked(here)}>{t('level.pick_bank', { bank: presetLabel(here[0]).slice(0, 2) })}</button>
      <button class="chip" onclick={() => level.setPicked(all)}>{t('level.pick_all', { n: all.length })}</button>
      <button class="chip" onclick={() => level.setPicked([])}>{t('level.pick_none')}</button>
    </div>
    <div class="banks">
      {#each banks as { b, list } (b)}
        {const on = $derived(list.every((i) => level.picked.includes(i)))}
        <div class="bank">
          <button class={['num', { on }]} onclick={() => toggleBank(list)} aria-pressed={on}
                  aria-label={t('level.bank_aria', { bank: String(b + 1).padStart(2, '0') })}>{String(b + 1).padStart(2, '0')}</button>
          {#each [0, 1, 2, 3] as k (k)}
            {const i = $derived(b * 4 + k)}
            {#if list.includes(i)}
              <button class={['pre', { on: level.picked.includes(i) }]} aria-pressed={level.picked.includes(i)} onclick={() => level.toggle(i)}>
                <span class="lab">{presetLabel(i)}</span>
                <span class="nm">{studio.presets[i]?.name || t('ctl.unnamed')}</span>
              </button>
            {:else}
              <span class="pre gap"></span>
            {/if}
          {/each}
        </div>
      {/each}
    </div>

    <footer>
      <p>{level.picked.length ? tn('level.plan', level.picked.length, { time: duration(level.plan?.total ?? 0) }) : t('level.pick_some')}</p>
      {#if level.rows.length}<button class="ghost" onclick={() => (picking = false)}>{t('level.back_results')}</button>{/if}
      <button class="primary" disabled={!level.picked.length || !reamp.loaded || reamp.st?.available === false} onclick={measure}>
        <Icon name="play" size={15} stroke={2.2} /> {tn('level.measure', level.picked.length)}
      </button>
    </footer>
  {:else}
    <div class="target">
      <label>
        <span class="n">{t('level.target')}</span>
        <span class="field">
          <input type="number" step="0.5" min="-60" max="0" value={level.target ?? ''}
                 oninput={(e) => { const v = Number(e.currentTarget.value); if (e.currentTarget.value !== '' && Number.isFinite(v)) level.target = v; }} />
          <i>LUFS</i>
        </span>
      </label>
      <label>
        <span class="n">{t('level.reference')}</span>
        <select value="" onchange={(e) => { level.reference(Number(e.currentTarget.value)); e.currentTarget.value = ''; }}>
          <option value="" disabled>{t('level.reference_pick')}</option>
          {#each level.rows.filter((r) => r.lufs !== null) as r (r.index)}
            <option value={String(r.index)}>{r.label} {r.name} · {num(r.lufs!)} LUFS</option>
          {/each}
        </select>
      </label>
      <p class="why">{t('level.target_hint')}</p>
    </div>

    <div class="table" role="table" aria-label={t('level.title')}>
      <div class="row head" role="row">
        <span role="columnheader"></span>
        <span role="columnheader">{t('level.col_preset')}</span>
        <span role="columnheader" class="r">{t('level.col_measured')}</span>
        <span role="columnheader" class="r">{t('level.col_volume')}</span>
        <span role="columnheader" class="r">{t('level.col_change')}</span>
        <span role="columnheader">{t('level.col_note')}</span>
      </div>
      {#each props as p (p.index)}
        {const s = $derived(status(p))}
        {const can = $derived((p.status === 'ok' || p.status === 'limit') && p.next !== p.volume)}
        <div class={['row', { off: !can || level.keep.includes(p.index) }]} role="row">
          <span role="cell">
            <input type="checkbox" checked={can && !level.keep.includes(p.index)} disabled={!can}
                   aria-label={t('level.apply_row', { label: p.label })} onchange={() => level.toggleRow(p.index)} />
          </span>
          <span role="cell" class="who"><b>{p.label}</b> {p.name || t('ctl.unnamed')}</span>
          <span role="cell" class="r val">{p.lufs === null ? '—' : `${num(p.lufs)} LUFS`}</span>
          <span role="cell" class="r val">{p.volume}{#if p.next !== p.volume}<i> → </i><b>{p.next}</b>{/if}</span>
          <span role="cell" class={['r val', { up: p.change > 0.05, down: p.change < -0.05 }]}>
            {p.status === 'silent' || p.status === 'zero' ? '—' : `${signed(p.change)} dB`}
          </span>
          <span role="cell" class="note {s.tone}">{s.text}</span>
        </div>
      {/each}
    </div>
    {#if level.cancelled}<p class="note-line">{t('level.partial')}</p>{/if}

    <footer>
      {#if level.undo}
        <button class="link" onclick={() => level.revert()} title={level.undo.created.replace('T', ' ')}>
          {tn('level.undo', level.undo.count)}
        </button>
      {/if}
      <p></p>
      <button class="ghost" onclick={() => (picking = true)}>{t('level.again')}</button>
      <button class="primary" disabled={!changes.length} onclick={() => level.apply()}>
        <Icon name="save" size={15} stroke={2.1} /> {tn('level.apply', changes.length)}
      </button>
    </footer>
  {/if}
</div>

<style>
  /* under the Reamp panel (55: a sound can be opened from here), the toasts (58) and the questions (60) */
  .veil { position: fixed; inset: 0; z-index: 51; background: var(--veil); animation: fade 0.18s; }
  .sheet {
    position: fixed; z-index: 52; left: 50%; top: 50%; transform: translate(-50%, -50%);
    width: min(960px, calc(100vw - 48px)); height: min(760px, calc(100vh - 48px));
    display: flex; flex-direction: column; padding: 20px 24px 20px; border-radius: 16px;
    background: var(--deep); box-shadow: var(--float-shadow); animation: rise 0.24s var(--ease-out);
  }
  .sheet:focus { outline: none; }
  header { display: flex; align-items: center; gap: 10px; margin-bottom: 16px; }
  h3 { display: flex; align-items: center; gap: 12px; min-width: 0; margin: 0; font: 600 28px/32px var(--f-display); color: var(--primary); white-space: nowrap; }
  .kicker { flex: none; padding: 4px 10px; border-radius: 12px; background: var(--accent-bg); color: var(--accent); font: 600 13px/16px var(--f-display); }
  /* the Reamp sound as a pill */
  .sound {
    display: flex; align-items: center; gap: 8px; min-width: 0; height: 32px; margin-left: auto; padding: 0 6px 0 12px;
    border-radius: 16px; background: var(--surface); font: 600 15px var(--f-display); color: var(--primary);
  }
  .sound :global(svg) { flex: none; color: var(--second); }
  .sound span { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 240px; }
  .sound b { font-weight: 500; color: var(--quiet); white-space: nowrap; }
  .sound .none { font-weight: 500; color: var(--quiet); }
  .sound .link { height: 24px; padding: 0 10px; border-radius: 12px; background: var(--raised); }
  .sound .link:hover { background: var(--picked); text-decoration: none; }
  .link { font: 600 14px var(--f-display); color: var(--accent); white-space: nowrap; }
  .link:hover { text-decoration: underline; }
  .close { flex: none; display: grid; place-items: center; width: 32px; height: 32px; border-radius: 16px; background: var(--raised); color: var(--second); }
  .close:hover { background: var(--picked); color: var(--primary); }

  .warn { margin: 0 0 12px; padding: 10px 14px; border-radius: 12px; background: var(--problem-bg); font: 500 15px/1.4 var(--f-display); color: var(--problem); }
  .hints { margin: 0 0 16px; padding: 12px 16px 12px 32px; border-radius: 12px; background: var(--sunk);
           font: 500 14px/1.55 var(--f-display); color: var(--second); }
  .quick { display: flex; align-items: center; gap: 8px; margin-bottom: 10px; }
  .n { font: 500 14px var(--f-display); color: var(--second); }
  .quick .n { margin-right: 4px; }
  .chip { height: 32px; padding: 0 14px; border-radius: 16px; background: var(--raised); font: 600 15px var(--f-display); color: var(--primary); }
  .chip:hover { background: var(--picked); }

  /* the presets by bank in a sunk card: the picked ones amber */
  .banks { flex: 1; min-height: 0; overflow-y: auto; padding: 8px; border-radius: 12px; background: var(--sunk); }
  .bank { display: grid; grid-template-columns: 44px repeat(4, minmax(0, 1fr)); gap: 6px; padding: 3px 0; }
  .num { border-radius: 10px; font: 600 15px var(--f-display); color: var(--quiet); }
  .num:hover { background: var(--surface); color: var(--primary); }
  .num.on { color: var(--accent); }
  .pre {
    display: flex; align-items: center; gap: 8px; min-width: 0; height: 36px; padding: 0 12px; border-radius: 10px;
    background: var(--surface); text-align: left;
  }
  .pre:hover { background: var(--raised); }
  .pre.on { background: var(--accent-bg); box-shadow: inset 0 0 0 1.5px var(--accent); }
  .pre.gap { background: none; pointer-events: none; }
  .lab { font: 600 13px var(--f-display); color: var(--quiet); }
  .pre.on .lab { color: var(--accent); }
  .nm { font: 600 15px var(--f-display); color: var(--second); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .pre.on .nm { color: var(--primary); }

  /* the target: a number field, a reference preset, why */
  .target { display: grid; grid-template-columns: auto minmax(220px, 320px) 1fr; gap: 16px; align-items: end; margin-bottom: 14px; }
  .target label { display: flex; flex-direction: column; gap: 6px; }
  .field { display: flex; align-items: center; gap: 8px; }
  .field input {
    width: 96px; height: 36px; padding: 0 12px; border: 0; border-radius: 10px; background: var(--sunk);
    font: 600 17px var(--f-display); color: var(--primary);
  }
  .field input:focus { outline: 2px solid var(--accent); outline-offset: -2px; }
  .field i { font: 500 14px var(--f-display); color: var(--quiet); font-style: normal; }
  .target select {
    height: 36px; padding: 0 12px; border: 0; border-radius: 10px; background: var(--raised);
    font: 600 15px var(--f-display); color: var(--primary); cursor: pointer;
  }
  .why { margin: 0; font: 500 14px/1.45 var(--f-display); color: var(--quiet); }

  /* the measured presets in a sunk card, rules in deep */
  .table { flex: 1; min-height: 0; overflow-y: auto; padding: 0 16px 6px; border-radius: 12px; background: var(--sunk); }
  .table:focus { outline: none; }
  .row { display: grid; grid-template-columns: 24px minmax(160px, 1.4fr) 110px 96px 90px minmax(140px, 1fr); gap: 12px;
         align-items: center; min-height: 42px; border-top: 1px solid var(--deep); }
  .row.head { position: sticky; top: 0; z-index: 1; min-height: 38px; border-top: 0; background: var(--sunk);
              font: 500 13px var(--f-display); color: var(--quiet); }
  .row.off .who, .row.off .val { color: var(--quiet); }
  .row input[type='checkbox'] { accent-color: var(--accent); width: 16px; height: 16px; cursor: pointer; }
  .who { font: 600 15px var(--f-display); color: var(--primary); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .who b { font: 600 13px var(--f-display); color: var(--quiet); margin-right: 8px; }
  .r { text-align: right; }
  .val { font: 600 15px var(--f-display); color: var(--second); white-space: nowrap; }
  .val i { font-style: normal; color: var(--quiet); }
  .val b { color: var(--primary); }
  .val.up { color: var(--ok); }
  .val.down { color: var(--accent); }
  .note { font: 500 14px/1.35 var(--f-display); color: var(--second); }
  .note.ok { color: var(--ok); }
  .note.warn { margin: 0; padding: 0; background: none; color: var(--problem); }
  .note.muted { color: var(--quiet); }
  .note-line { margin: 10px 2px 0; font: 500 14px var(--f-display); color: var(--second); }

  footer { display: flex; align-items: center; gap: 8px; margin-top: 16px; }
  footer p { margin: 0 auto 0 0; font: 500 15px/1.4 var(--f-display); color: var(--second); }
  .ghost, .primary {
    display: flex; align-items: center; gap: 8px; height: 36px; padding: 0 18px; border-radius: 18px;
    font: 600 15px var(--f-display); white-space: nowrap;
  }
  .ghost { background: var(--raised); color: var(--primary); }
  .ghost:hover { background: var(--picked); }
  .primary { background: var(--accent); color: var(--on-fill); }
  .primary:hover:not(:disabled) { background: var(--accent-hover); }
  .primary:disabled { opacity: 0.4; cursor: default; }
  .ghost:focus-visible, .primary:focus-visible, .chip:focus-visible, .pre:focus-visible, .num:focus-visible {
    outline: 2px solid var(--primary); outline-offset: 2px;
  }
  @keyframes fade { from { opacity: 0; } }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, calc(-50% + 8px)); } }
  @media (prefers-reduced-motion: reduce) { .veil, .sheet { animation: none; } }
</style>
