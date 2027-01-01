<!--
  Two presets side by side (webapp.compare, waveod_studio/compare.py): the one picked on the presets screen (A) and
  another, or the edited preset as it plays now with its unsaved edits (B by default when A is the active preset
  and it is modified: what the edits changed). Read only: nothing is loaded. Blocks are paired by effect in signal
  order; what changed comes first, the blocks alike folded into a count.
-->
<script lang="ts">
  import { fromAction } from 'svelte/attachments';
  import Icon from './Icon.svelte';
  import { menuInfo } from '../lib/menus';
  import { errorText } from '../lib/api';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { t, tn, type MsgKey } from '../lib/i18n.svelte';
  import type { CompareBlock, CompareResult } from '../lib/types';

  const EDITED = -1;
  const a = studio.comparing ?? 0;
  const live = studio.rig?.index === a;
  const others = $derived(studio.presets.filter((p) => p.index !== a && !isVacant(p)));
  // what to compare with first: the edits of the active preset, the active preset, or the next one with something
  let b = $state<number>(
    live && studio.rig?.dirty ? EDITED
      : studio.rig && studio.rig.index !== a && !isVacant(studio.presets[studio.rig.index]) ? studio.rig.index
        : (studio.presets.find((p) => p.index > a && !isVacant(p)) ?? studio.presets.find((p) => p.index !== a && !isVacant(p)))?.index ?? EDITED,
  );
  let result = $state<CompareResult | null>(null);
  let error = $state('');
  let busy = $state(false);
  let showSame = $state(false);

  const FIELDS: Record<CompareResult['fields'][number]['key'], MsgKey> = {
    name: 'cmp.f_name', volume: 'cmp.f_volume', bpm: 'cmp.f_bpm', route: 'cmp.f_route', style: 'cmp.f_style',
  };
  const ROUTES: Record<string, MsgKey> = { 'série': 'preset.route_series', 'paralelo': 'preset.route_parallel', 'dual L/R': 'preset.route_dual' };
  const fieldText = (key: string, v: string | number | null) =>
    v === null || v === '' ? '–' : key === 'route' && ROUTES[String(v)] ? t(ROUTES[String(v)]) : String(v);

  async function run(other: number) {
    busy = true;
    error = '';
    try {
      const r = await studio.call((be) => be.compare(a, other));
      if (b === other) result = r;
    } catch (e) {
      if (b === other) { result = null; error = errorText(e); }
    } finally {
      busy = false;
    }
  }
  $effect(() => { void run(b); });

  const changed = $derived(result?.blocks.filter((x) => x.status !== 'same') ?? []);
  const same = $derived(result?.blocks.filter((x) => x.status === 'same') ?? []);
  const notes = $derived.by(() => {
    if (!result) return [];
    const out: MsgKey[] = [];
    if (result.routing) out.push('cmp.n_routing');
    if (result.scenes) out.push('cmp.n_scenes');
    if (result.controls) out.push('cmp.n_controls');
    if (result.mods) out.push('cmp.n_mods');
    return out;
  });
  const sideName = (index: number) => (index === EDITED ? t('cmp.edited') : presetLabel(index));

  function status(x: CompareBlock): string {
    if (x.status === 'only_a') return t('cmp.only', { side: 'A' });
    if (x.status === 'only_b') return t('cmp.only', { side: 'B' });
    const out: string[] = [];
    if (x.on[0] !== x.on[1]) out.push(x.on[1] ? t('cmp.turned_on') : t('cmp.turned_off'));
    if (x.moved) out.push(t('cmp.moved'));
    if (x.params.length) out.push(tn('cmp.params', x.params.length));
    return out.join(' · ');
  }

  function close() { studio.comparing = null; }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && !studio.dialog) {
      e.stopPropagation();
      close();
    }
  }
  function take(node: HTMLElement) { node.focus(); }
</script>

<div class="veil" role="presentation" onclick={close}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="cmp-title" tabindex="-1" onkeydown={key} {@attach fromAction(take)}>
  <header>
    <div class="title">
      <span class="kicker">{t('cmp.kicker')}</span>
      <h3 id="cmp-title">
        <span class="side">A</span> {presetLabel(a)} {studio.presets[a]?.name ?? ''}
      </h3>
    </div>
    <label class="pick">
      <span class="side">B</span>
      <select bind:value={b} aria-label={t('cmp.with_aria')}>
        {#if studio.rig}
          <option value={EDITED}>{t('cmp.edited_option', { label: presetLabel(studio.rig.index), name: studio.rig.name })}</option>
        {/if}
        {#each others as p (p.index)}
          <option value={p.index}>{presetLabel(p.index)} {p.name}</option>
        {/each}
      </select>
    </label>
    <button class="close" onclick={close} aria-label={t('cmp.close')}><Icon name="close" size={18} stroke={2.2} /></button>
  </header>

  <div class="body" aria-busy={busy}>
    {#if error}
      <p class="error">{error}</p>
    {:else if !result}
      <p class="note">{t('cmp.reading')}</p>
    {:else if result.same}
      <p class="note same">{t('cmp.same', { a: presetLabel(a), b: sideName(b) })}</p>
    {:else}
      {#if result.fields.length}
        <table class="fields">
          <thead><tr><th></th><th>A · {presetLabel(a)}</th><th>B · {sideName(b)}</th></tr></thead>
          <tbody>
            {#each result.fields as f (f.key)}
              <tr><th>{t(FIELDS[f.key])}</th><td>{fieldText(f.key, f.a)}</td><td>{fieldText(f.key, f.b)}</td></tr>
            {/each}
          </tbody>
        </table>
      {/if}
      {#if notes.length}
        <ul class="notes">
          {#each notes as n (n)}<li>{t(n)}</li>{/each}
        </ul>
      {/if}

      <h4>{t('cmp.blocks')} <span>{tn('cmp.blocks_changed', changed.length)}</span></h4>
      <ol class="blocks">
        {#each changed as x, k (k)}
          {const m = $derived(menuInfo(x.menu))}
          <li style:--c={m.color}>
            <div class="row">
              <Icon name={m.icon} size={17} stroke={2} />
              <span class="bn">{x.name || m.name}</span>
              <span class={['st', { only: x.status !== 'changed' }]}>{status(x)}</span>
            </div>
            {#if x.params.length}
              <table class="params">
                <tbody>
                  {#each x.params as p (p.name)}
                    <tr><th>{p.name}</th><td>{p.a}</td><td class="arrow">→</td><td>{p.b}</td></tr>
                  {/each}
                </tbody>
              </table>
            {/if}
          </li>
        {/each}
      </ol>
      {#if same.length}
        <button class="more" onclick={() => (showSame = !showSame)} aria-expanded={showSame}>
          {tn('cmp.same_blocks', same.length)}
        </button>
        {#if showSame}
          <ol class="blocks quiet">
            {#each same as x, k (k)}
              {const m = $derived(menuInfo(x.menu))}
              <li style:--c={m.color}><div class="row"><Icon name={m.icon} size={17} stroke={2} /><span class="bn">{x.name || m.name}</span></div></li>
            {/each}
          </ol>
        {/if}
      {/if}
      <p class="foot">{t('cmp.values_note')}</p>
    {/if}
  </div>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 51; background: var(--veil); animation: fade 0.18s; }
  .sheet {
    position: fixed; z-index: 52; left: 50%; top: 50%; transform: translate(-50%, -50%);
    width: min(760px, calc(100vw - 48px)); max-height: min(760px, calc(100vh - 48px));
    display: flex; flex-direction: column; padding: 20px 24px 18px; border-radius: 14px;
    background: var(--raised); border: 1px solid var(--border-off); box-shadow: var(--float-shadow);
    animation: rise 0.24s var(--ease-out);
  }
  .sheet:focus { outline: none; }
  header { display: flex; align-items: center; gap: 16px; margin-bottom: 14px; }
  .title { display: flex; flex-direction: column; min-width: 0; flex: 1; }
  .kicker { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--accent); }
  h3 { margin: 2px 0 0; font: 700 22px/1.2 var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .side {
    display: inline-grid; place-items: center; width: 22px; height: 22px; margin-right: 4px; border-radius: 6px;
    font: 700 13px var(--f-display); color: var(--accent-ink); background: var(--accent); vertical-align: 2px;
  }
  .pick { display: flex; align-items: center; gap: 8px; }
  .pick .side { background: var(--text); }
  .pick select {
    height: 36px; max-width: 280px; padding: 0 8px; border-radius: var(--r-sm); background: var(--bg);
    border: 1px solid var(--border-off); font: 600 14px var(--f-display); color: var(--text);
  }
  .close { display: grid; place-items: center; width: 34px; height: 34px; border-radius: var(--r-sm); color: var(--label); }
  .close:hover { background: var(--track); color: var(--text); }
  .body { overflow-y: auto; min-height: 120px; }
  .body[aria-busy='true'] { opacity: 0.6; transition: opacity 0.2s; }
  .note { color: var(--label); font-size: 14px; }
  .note.same { display: flex; align-items: center; gap: 8px; color: var(--ok); }
  .error { color: var(--error); font-size: 14px; }
  table { border-collapse: collapse; }
  .fields { width: 100%; margin-bottom: 12px; }
  .fields th, .fields td { text-align: left; padding: 6px 10px 6px 0; border-bottom: 1px solid var(--line); }
  .fields thead th { font: 600 12px var(--f-display); letter-spacing: 0.06em; text-transform: uppercase; color: var(--label); }
  .fields tbody th { font: 600 14px var(--f-display); color: var(--label); width: 120px; }
  .fields td { font: 500 14px var(--f-value); }
  .notes { margin: 0 0 14px; padding-left: 18px; font-size: 13.5px; line-height: 1.6; color: var(--text); }
  h4 { display: flex; align-items: baseline; gap: 8px; margin: 6px 0 8px; font: 600 12.5px var(--f-display);
       letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  h4 span { font: 500 12px var(--f-value); letter-spacing: 0; text-transform: none; color: var(--dim); }
  .blocks { list-style: none; margin: 0 0 10px; padding: 0; }
  .blocks li { padding: 6px 0; border-bottom: 1px solid var(--line); color: var(--c); }
  .row { display: flex; align-items: center; gap: 10px; min-height: 26px; }
  .bn { flex: 1; min-width: 0; font: 600 15px var(--f-display); color: var(--text); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .st { font: 500 12.5px var(--f-body); color: var(--label); white-space: nowrap; }
  .st.only { color: var(--accent); }
  .params { margin: 4px 0 2px 27px; }
  .params th { text-align: left; font: 500 13px var(--f-body); color: var(--label); padding: 2px 14px 2px 0; }
  .params td { font: 500 13px var(--f-value); color: var(--text); padding: 2px 6px 2px 0; }
  .params .arrow { color: var(--dim); }
  .quiet li .bn { color: var(--label); }
  .more { margin: 2px 0 10px; font: 600 13px var(--f-display); color: var(--accent); }
  .more:hover { text-decoration: underline; }
  .foot { margin: 8px 0 0; font-size: 12px; color: var(--label); }
  @keyframes fade { from { opacity: 0; } }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, -48%); } }
  @media (prefers-reduced-motion: reduce) { .veil, .sheet { animation: none; } }
</style>
