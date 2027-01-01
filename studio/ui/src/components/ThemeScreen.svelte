<!-- Author: Matt Lalumiere -->
<!--
  THESIS: make the pedal look like yours and see it before it goes there. Themes are made here; the pedal only keeps
  and shows them.
  FORM: the colours at the left; the pedal's screens drawn in them in the middle, with what is hard to read; files,
  the pedal's eight places and the assistant at the right.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import ThemePreview from './ThemePreview.svelte';
  import AssistantProgress from './AssistantProgress.svelte';
  import { assistant, PROVIDER_NAMES } from '../lib/assistant.svelte';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import { themes, THEME_FIRST, THEME_NAME_MAX } from '../lib/themes.svelte';

  $effect(() => {
    untrack(() => { void themes.enter(); void assistant.load(); });
    return () => untrack(() => void themes.leave());
  });

  const theme = $derived(themes.theme);
  const palettes = $derived(themes.palettes);
  const pedal = $derived(themes.pedal);
  let screen = $state<'preset' | 'chain' | 'settings' | 'pedal'>('preset');
  let canvas = $state<HTMLCanvasElement>();
  const shown = $derived(screen === 'pedal' && !themes.trying ? 'preset' : screen);

  const MAIN = ['bg', 'surface', 'primary', 'accent'];
  const GROUPS: [MsgKey, string[]][] = [
    ['theme.g_ground', ['bg', 'surface', 'sunk', 'raised', 'picked', 'line', 'edge', 'deep']],
    ['theme.g_text', ['primary', 'text', 'second', 'note', 'mid', 'quiet', 'faint', 'off']],
    ['theme.g_accent', ['accent', 'accent_bg', 'accent_dim', 'accent_low', 'on_fill']],
    ['theme.g_signals', ['tuned', 'warn', 'clip', 'problem', 'problem_bg']],
  ];
  // the blocks' families: the menus that share one in the built-in themes are changed together
  const FAMILIES: [string, string[]][] = [
    ['DYN', ['dyn']], ['FX', ['fx']], ['WAH', ['wah']], ['DRV', ['drv']], ['AMP', ['amp']], ['CAB', ['cab', 'ir']],
    ['EQ', ['eq']], ['MOD', ['mod']], ['DLY', ['dly']], ['RVB', ['rvb']], ['NAM', ['clone']],
    ['LOOP', ['loop', 'snd', 'rtn']], ['VOL', ['vol']],
  ];
  const role = (r: string) => palettes!.roles.indexOf(r);
  const roleName = (r: string) => t(`theme.r_${r}` as MsgKey);
  const themeName = (id: string) => t(`theme.base_${id}` as MsgKey);

  /** what a problem is about, in the person's words */
  const problem = (p: { what: string; group: string }) =>
    p.group === 'roles' ? t(`theme.p_${p.what}` as MsgKey)
    : p.group.startsWith('ink') ? t('theme.p_hue', { n: p.group.slice(3) })
    : t('theme.p_family', { name: p.group.toUpperCase() });

  $effect(() => {
    const p = themes.picture;
    if (!p || !canvas) return;
    const bytes = Uint8Array.from(atob(p.data), (ch) => ch.charCodeAt(0));
    const rgba = new Uint8ClampedArray(p.width * p.height * 4);
    for (let i = 0; i < rgba.length; i += 4) {
      rgba[i] = bytes[i + 2]; rgba[i + 1] = bytes[i + 1]; rgba[i + 2] = bytes[i]; rgba[i + 3] = 255;
    }
    canvas.getContext('2d')?.putImageData(new ImageData(rgba, p.width, p.height), 0, 0);
  });
</script>

{#snippet swatch(label: string, value: string, set: (v: string) => void)}
  <label class="swatch">
    <input type="color" {value} oninput={(e) => set(e.currentTarget.value)} />
    <span>{label}</span>
  </label>
{/snippet}

<div class="screen">
  {#if theme && palettes}
    <aside class="colours">
      <label class="field">{t('theme.name')}
        <input type="text" maxlength={THEME_NAME_MAX} bind:value={theme.name} />
      </label>
      <label class="field">{t('theme.author')}
        <input type="text" maxlength="40" bind:value={theme.author} />
      </label>
      <label class="field">{t('theme.start')}
        <select value={theme.base} onchange={async (e) => { const s = e.currentTarget; await themes.startFrom(Number(s.value)); s.value = String(theme.base); }}>
          {#each palettes.themes as b, i (b.id)}<option value={i}>{themeName(b.id)}</option>{/each}
        </select>
      </label>

      <h2>{t('theme.main')}</h2>
      <div class="swatches">
        {#each MAIN as r (r)}{@render swatch(roleName(r), theme.roles[role(r)], (v) => themes.colour('roles', role(r), v))}{/each}
      </div>
      <button class="quiet" onclick={() => themes.derive()}>{t('theme.derive')}</button>
      <p>{t('theme.derive_note')}</p>

      {#each GROUPS as [title, roles] (title)}
        <details>
          <summary>{t(title)}</summary>
          <div class="swatches">
            {#each roles as r (r)}{@render swatch(roleName(r), theme.roles[role(r)], (v) => themes.colour('roles', role(r), v))}{/each}
          </div>
        </details>
      {/each}
      <details>
        <summary>{t('theme.g_blocks')}</summary>
        {#each FAMILIES as [tag, menus] (tag)}
          {const idx = $derived(menus.map((m) => palettes.menus.indexOf(m)))}
          <div class="family">
            <b style:color={theme.bright[idx[0]]} style:background={theme.dim[idx[0]]}>{tag}</b>
            {@render swatch(t('theme.lit'), theme.bright[idx[0]], (v) => themes.family(idx, 'bright', v))}
            {@render swatch(t('theme.card'), theme.dim[idx[0]], (v) => themes.family(idx, 'dim', v))}
          </div>
        {/each}
      </details>
      <details>
        <summary>{t('theme.g_hues')}</summary>
        {#each ['ink', 'edge'] as const as group (group)}
          <label class="check">
            <input type="checkbox" checked={theme[group][0] !== '#000000'} onchange={(e) => themes.hues(group, e.currentTarget.checked)} />
            {t(group === 'ink' ? 'theme.hue_text' : 'theme.hue_lines')}
          </label>
          {#if theme[group][0] !== '#000000'}
            <div class="six">
              {#each theme[group] as v, i (i)}
                <input type="color" value={v} aria-label="{t(group === 'ink' ? 'theme.hue_text' : 'theme.hue_lines')} {i + 1}"
                       oninput={(e) => themes.colour(group, i, e.currentTarget.value)} />
              {/each}
            </div>
          {/if}
        {/each}
      </details>
    </aside>

    <main>
      <div class="tabs" role="tablist">
        {#each ['preset', 'chain', 'settings'] as const as s (s)}
          <button role="tab" aria-selected={shown === s} class={{ on: shown === s }} onclick={() => screen = s}>{t(`theme.s_${s}`)}</button>
        {/each}
        {#if themes.trying}
          <button role="tab" aria-selected={shown === 'pedal'} class={{ on: shown === 'pedal' }} onclick={() => screen = 'pedal'}>{t('theme.s_pedal')}</button>
        {/if}
      </div>
      <div class="view">
        {#if shown === 'pedal'}
          <canvas bind:this={canvas} width="480" height="272"></canvas>
        {:else}
          <ThemePreview {theme} {palettes} screen={shown} />
        {/if}
      </div>
      <p>{shown === 'pedal' ? t('theme.pedal_picture') : t('theme.drawing')}</p>
      {#if themes.problems.length}
        <div class="problems">
          <h3>{t('theme.hard')}</h3>
          <ul>{#each themes.problems as p (p.what + p.group)}<li>{problem(p)} <span>{p.ratio} : 1</span></li>{/each}</ul>
        </div>
      {:else}
        <p class="ok">{t('theme.readable')}</p>
      {/if}
    </main>

    <aside class="side">
      <div class="row">
        <button class="quiet" onclick={() => themes.open()}>{t('theme.open')}</button>
        <button class="quiet" disabled={!theme.name.trim()} onclick={() => themes.save()}>{t('theme.save')}</button>
      </div>

      <h2>{t('theme.on_pedal')}</h2>
      {#if pedal && !pedal.supported}
        <p>{t('theme.needs_firmware')}</p>
      {:else if pedal}
        <button class={themes.trying ? 'quiet' : 'primary'} onclick={() => (themes.trying ? themes.stopTrying() : themes.tryOnPedal().then(() => { if (themes.trying) screen = 'pedal'; }))}>
          {themes.trying ? t('theme.stop') : t('theme.try')}
        </button>
        <ul class="places">
          {#each Array.from({ length: pedal.places }, (_, i) => i) as i (i)}
            {const held = $derived(pedal.themes.find((x) => x.place === i))}
            <li>
              <span class="n">{i + 1}</span>
              <b class={{ none: !held }}>{held?.name ?? t('theme.free')}</b>
              {#if held}
                {#if pedal.chosen === THEME_FIRST + i}<span class="used">{t('theme.in_use')}</span>
                {:else}<button class="link" onclick={() => themes.use(THEME_FIRST + i)}>{t('theme.use')}</button>{/if}
                <button class="link" onclick={() => themes.edit(i)}>{t('theme.edit')}</button>
                <button class="del" onclick={() => themes.remove(i, held.name)} aria-label={t('mem.delete')} title={t('mem.delete')}><Icon name="trash" size={15} /></button>
              {/if}
              <button class="link" disabled={themes.busy || !theme.name.trim()} onclick={() => themes.install(i)}>{t('theme.put')}</button>
            </li>
          {/each}
        </ul>
      {/if}

      <h2>{t('theme.describe')}</h2>
      {#if assistant.way !== 'app' && assistant.account?.signed_in}
        <textarea rows="3" placeholder={t('theme.describe_hint')} bind:value={themes.request}></textarea>
        <button class="quiet" disabled={assistant.busy || !themes.request.trim() || !assistant.model} onclick={() => themes.describe()}>
          {t('theme.ask', { name: PROVIDER_NAMES[assistant.provider] || t('ai.local_name') })}
        </button>
        <AssistantProgress kind="themes" />
        {#if themes.looks?.note}<p>{themes.looks.note}</p>{/if}
        {#each themes.looks?.options ?? [] as o (o.theme.name)}
          <button class="look" onclick={() => themes.take(o.theme)}>
            <span class="chips">
              {#each MAIN as r (r)}<i style:background={o.theme.roles[role(r)]}></i>{/each}
            </span>
            <b>{o.theme.name}</b>
            <span class="why">{o.why}</span>
          </button>
        {/each}
      {:else}
        <p>{t('theme.connect_ai')}</p>
        <button class="quiet" onclick={() => studio.show('assistant')}>{t('tab.assistant')}</button>
      {/if}
    </aside>
  {/if}
</div>

<style>
  .screen { flex: 1; min-width: 0; min-height: 0; display: flex; gap: 14px; padding: 10px 16px 16px; }
  aside { display: flex; flex-direction: column; gap: 9px; overflow-y: auto; min-height: 0; padding: 12px; border-radius: 14px; background: var(--sunk); }
  .colours { width: 252px; flex: none; }
  .side { width: 282px; flex: none; }
  aside > * { flex: none; }
  main { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 10px; overflow-y: auto; }
  h2 { margin: 6px 0 0; font: 600 16px/20px var(--f-display); }
  h3 { margin: 0; font: 600 14px/18px var(--f-display); }
  p { margin: 0; font-size: 13px; color: var(--quiet); }
  .field { display: flex; flex-direction: column; gap: 3px; font-size: 12px; color: var(--quiet); }
  input[type='text'], select, textarea {
    padding: 6px 8px; border: 0; border-radius: 8px; background: var(--surface); color: var(--primary); font: inherit; font-size: 14px;
  }
  textarea { resize: vertical; }
  input[type='color'] { width: 28px; height: 24px; padding: 0; border: 0; border-radius: 6px; background: none; cursor: pointer; flex: none; }
  .swatches { display: grid; grid-template-columns: 1fr 1fr; gap: 5px 8px; padding: 4px 0; }
  .swatch { display: flex; align-items: center; gap: 6px; min-width: 0; font-size: 12px; color: var(--second); }
  .swatch span { line-height: 14px; }
  summary { cursor: pointer; font: 600 14px/22px var(--f-display); }
  .family { display: flex; align-items: center; gap: 10px; padding: 3px 0; }
  .family b { width: 46px; text-align: center; border-radius: 7px; font: 700 12px/22px var(--f-display); }
  .check { display: flex; align-items: center; gap: 7px; font-size: 13px; padding: 4px 0; }
  .six { display: flex; gap: 5px; }
  .tabs { display: flex; gap: 6px; }
  .tabs button { height: 30px; padding: 0 14px; border-radius: 15px; background: var(--sunk); font: 600 14px/1 var(--f-display); }
  .tabs button.on { background: var(--surface); color: var(--primary); }
  .view { width: 100%; max-width: 720px; }
  canvas { width: 100%; height: auto; display: block; border-radius: 10px; background: #000; }
  .problems { padding: 10px 12px; border-radius: 10px; background: var(--sunk); }
  .problems ul { margin: 6px 0 0; padding-left: 18px; font-size: 13px; }
  .problems span { color: var(--quiet); font-variant-numeric: tabular-nums; }
  .ok { color: var(--faint); }
  .row { display: flex; gap: 8px; }
  .quiet, .primary { align-self: flex-start; height: 30px; padding: 0 14px; border-radius: 15px; font: 600 14px/1 var(--f-display); }
  .quiet { background: var(--surface); }
  .primary { background: var(--accent); color: var(--bg); }
  button:disabled { color: var(--faint); cursor: default; }
  .link { padding: 0; font-size: 12px; color: var(--accent); white-space: nowrap; }
  .link:disabled { color: var(--faint); }
  .places { list-style: none; margin: 0; padding: 0; }
  .places li { display: flex; align-items: center; gap: 7px; min-height: 30px; }
  .places b { flex: 1; min-width: 0; font: 600 14px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .places b.none { color: var(--faint); font-weight: 500; }
  .n { width: 12px; font-size: 12px; color: var(--quiet); }
  .used { font-size: 12px; color: var(--second); }
  .del { display: grid; place-items: center; width: 22px; height: 22px; color: var(--quiet); }
  .look { display: flex; flex-direction: column; gap: 4px; align-items: flex-start; padding: 8px 10px; border-radius: 10px; background: var(--surface); text-align: left; }
  .look b { font: 600 14px var(--f-display); }
  .chips { display: flex; gap: 4px; }
  .chips i { width: 22px; height: 14px; border-radius: 4px; border: 1px solid var(--quiet); }
  .why { font-size: 12px; color: var(--quiet); }
</style>
