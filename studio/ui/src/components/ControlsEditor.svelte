<!--
  THESIS: the pedal's controls at desk size, in its own words and ideas: the footswitch map, a key's screen
  (ui/screens/scr_controls.c) and an action's destination (scr_target.c), on the pedal's new look. Two views of one
  draft: Footswitches and Modulators. On the preset that plays every change is heard at once (lib/ctl.svelte.ts
  `live`) and Save stores it; on another preset nothing reaches the pedal before Save.
  FORM: header (back, title, the preset, view, live, actions used, Cancel, Save)
        Footswitches: the map (modes, A-D as cards, the other keys by group), or the picked action's destination
                      (Blocks / Scenes / Functions / Modulators / MIDI) | the key's screen: its rows (Press, Hold or
                      Second, a pedal's sides, Moves) with their actions as chips and where they come from (Every
                      preset / This preset / Nothing here), the hint, Second function, Name and colour
        Modulators:   Modulator 1-4 | the picked one: type, shape, drawing, knobs, what starts it, what it moves
  The view is the picked key's (a modulator key = Modulators), so "starts with" crosses views by itself.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import ModWave from './ModWave.svelte';
  import ModKnobs from './ModKnobs.svelte';
  import * as C from '../lib/controls';
  import { rowsOf, rowItems, type Item, type Row, type RowKind, type Source } from '../lib/ctlgroups';
  import { ctl } from '../lib/ctl.svelte';
  import { decimal, num, t, type MsgKey } from '../lib/i18n.svelte';
  import { menuInfo } from '../lib/menus';
  import { presetLabel, studio } from '../lib/store.svelte';
  import type { CtlBlock, CtlLink, CtlParam, ModSettings } from '../lib/types';

  const o = $derived(ctl.open!);
  const key = $derived(ctl.key);
  const l = $derived(ctl.link);
  const used = $derived(ctl.table.links.filter((x) => !C.unset(x)).length);
  const full = $derived(used >= C.CONTROL_MAX);
  const isFs = $derived(key < C.FOOTSWITCH_KEYS);
  const comma = decimal;

  const ROW_LABEL: Record<RowKind, MsgKey> = {
    press: 'ctl.row_press', hold: 'ctl.row_hold', second: 'ctl.row_second', side_a: 'ctl.side_a', side_b: 'ctl.side_b',
    moves: 'ctl.row_moves',
  };
  const modeWords = (mode: number) =>
    t(mode === C.PRESET ? 'ctl.in_preset' : mode === C.STOMP ? 'ctl.in_stomp' : 'ctl.in_scenes');
  /** the mode a key is edited in, in words ("In Stomp mode", "In every mode") */
  const inMode = $derived(C.everyMode(key) ? t('ctl.in_every') : modeWords(ctl.mode));
  /** a key on the map: the pedals by their number, the others by name */
  const mapName = (k: number) => (C.isPedal(k) ? t('ctl.k_exp', { n: k === C.EXP2 ? 2 : 1 }) : C.keyName(k));

  // ---------------------------------------------------------------- the two views
  /** Modulators while a modulator key is picked (the global table has none) */
  const modsView = $derived(C.isMod(key));
  let lastKey = C.A;
  let lastMod = C.MOD1;
  $effect(() => {
    if (C.isMod(key)) lastMod = key;
    else lastKey = key;
  });
  function showMods(on: boolean) {
    if (on === modsView) return;
    ctl.setKey(on ? lastMod : lastKey === C.AGAIN && ctl.mode !== C.PRESET ? C.A : lastKey);
  }

  const BIG = [C.A, C.B, C.C, C.D];
  /** the keys under the cards, by group, as the footswitch map groups them (MIDI: the CCs the tables use) */
  const groups = $derived.by(() => {
    const pairs = [C.COMBO, C.COMBO + 1, C.COMBO + 2, C.COMBO + 3];
    if (ctl.mode === C.PRESET && !ctl.isGlobal) pairs.push(C.AGAIN);
    return [
      { title: t('ctl.group_fs'), keys: [C.BANK_DOWN, C.BANK_UP], midi: false },
      { title: t('ctl.group_pairs'), keys: pairs, midi: false },
      { title: t('ctl.group_exp'), keys: [C.EXP1A, C.TOE, C.EXP2], midi: false },
      { title: t('ctl.group_ext'), keys: [C.EXT1, C.EXT2], midi: false },
      { title: t('ctl.group_midi'), keys: ctl.midiKeys, midi: true },
    ];
  });
  const MODS = [C.MOD1, C.MOD1 + 1, C.MOD1 + 2, C.MOD1 + 3];

  let ccText = $state('');
  function addCc() {
    if (ctl.addCc(Number(ccText.trim()))) ccText = '';
    else studio.say(t('ctl.cc_range'), 'error');
  }

  // ---------------------------------------------------------------- the key's screen
  type Sheet = { kind: 'scope'; row: number } | { kind: 'second' } | { kind: 'name' } | { kind: 'name2' } | null;
  let sheet = $state<Sheet>(null);
  $effect(() => {
    void ctl.key; void ctl.mode; void ctl.open;
    untrack(() => { sheet = null; });
  });
  const toggleSheet = (s: NonNullable<Sheet>) => {
    sheet = sheet && sheet.kind === s.kind && (s.kind !== 'scope' || (sheet.kind === 'scope' && sheet.row === s.row)) ? null : s;
  };

  /** a row's pill: where its actions come from; quiet when every preset has none there (nothing to choose) */
  function pill(w: Row): { text: string; quiet: boolean } {
    const src = ctl.sourceOf(w), quiet = !ctl.globalOf(w).length;
    const k: MsgKey = src === 'nothing' ? 'ctl.src_nothing' : src === 'preset' || quiet ? 'ctl.src_this' : 'ctl.src_every';
    return { text: t(k), quiet };
  }
  /** every preset's actions of a row in a few words: the first, and how many more */
  function globalWords(w: Row): string {
    const g = ctl.globalOf(w);
    if (!g.length) return '';
    return C.brief(g[0], ctl.blocks, ctl.mods) + (g.length > 1 ? ` +${g.length - 1}` : '');
  }
  const SOURCES: Source[] = ['global', 'preset', 'nothing'];

  /** a chip's dot: the colour of the block it acts on */
  function dotOf(x: CtlLink): string {
    if (x.action !== C.BLOCK && x.action !== C.PARAM) return '';
    const b = C.blockOf(ctl.blocks, x.slot);
    return b ? menuInfo(b.menu).color : '';
  }

  /** the toe switch flips expression pedal 1 between its sides (its first function is Pedal side A/B) */
  const toeFlips = $derived.by(() => {
    const w = rowsOf(ctl.table, ctl.isGlobal ? null : ctl.glob, C.TOE, ctl.mode)[0];
    return rowItems(ctl.table, ctl.isGlobal ? null : ctl.glob, w, false, false)
      .some((it) => { const x = ctl.itemLink(it); return x.action === C.FN && x.arg === 20; });
  });

  /** the pairs a footswitch is in (they make its Press act a moment late) */
  const PAIRS: Record<number, number[]> = { [C.A]: [C.COMBO], [C.B]: [C.COMBO, C.COMBO + 1], [C.C]: [C.COMBO + 1, C.COMBO + 2],
                                            [C.D]: [C.COMBO + 2], [C.BANK_DOWN]: [C.COMBO + 3], [C.BANK_UP]: [C.COMBO + 3] };

  /** the hint under the rows (scr_controls.c hint_text): why chips are off, why Press acts late, the toe switch,
   *  the global table */
  const hint = $derived.by(() => {
    const all = ctl.rows.flatMap((w) => ctl.items(w));
    const off = (why: string) => all.some((it) => it.off === why);
    const second = () => (off('second') ? `${t('ctl.second_hint')} ${t('ctl.hold_off')}` : t('ctl.second_hint'));
    if (ctl.isGlobal) return off('second') ? second() : t('ctl.global_hint', { k: C.keyName(key) });
    if (key === C.TOE || key === C.EXP1A) return toeFlips ? t('ctl.toe_hint') : '';
    if (key >= C.FOOTSWITCH_KEYS) return '';
    if (off('gate')) return t('ctl.gate_hint');
    if (ctl.alternate) return second();
    const holdRow = ctl.rows.find((w) => w.hold);
    if (holdRow && ctl.items(holdRow).some((it) => !it.off && !C.unset(ctl.itemLink(it)))) return t('ctl.late_hold');
    if ((PAIRS[key] ?? []).some((k) => !ctl.words(k).nothing)) return t('ctl.late_pair');
    return '';
  });

  /** the second function as it plays here: on / off */
  const secondOn = $derived((ctl.keyMode < 0 ? ctl.globalKeyMode : ctl.keyMode) === 1);
  const onOff = (on: boolean) => t(on ? 'ctl.on' : 'ctl.off');

  // ---------------------------------------------------------------- the picked action's destination (scr_target.c)
  /** the destination the action has ('' none yet) */
  function appliedId(x: CtlLink | null): string {
    if (!x || C.unset(x)) return '';
    if (x.action === C.BLOCK || x.action === C.PARAM) return `b${x.slot}`;
    return x.action === C.SCENE_ACT ? 'scenes' : x.action === C.FN ? 'fn' : x.action === C.MOD_TRIG ? 'mod'
      : x.action === C.MIDI ? 'midi' : '';
  }
  const applied = $derived(appliedId(l));
  /** the destination looked at: the action's own when it has one, else the first */
  let look = $state('');
  $effect(() => {
    void ctl.sel;
    untrack(() => { look = appliedId(ctl.link) || ctl.dests[0]?.id || ''; });
  });
  const dest = $derived(ctl.dests.find((d) => d.id === look) ?? ctl.dests.find((d) => d.id === applied) ?? ctl.dests[0]);
  /** the action acts on the destination looked at */
  const here = $derived(!!dest && dest.id === applied);
  const KIND_NAME: Record<C.DestKind, MsgKey | ''> = { block: 'ctl.dest_blocks', scenes: 'ctl.dest_scenes', fn: 'ctl.dest_fn', mod: 'ctl.dest_mod', midi: '' };
  /** one segment per kind of destination there is */
  const kinds = $derived([...new Set(ctl.dests.map((d) => d.kind))]);
  function lookKind(k: C.DestKind) {
    if (k !== 'block') look = k === 'scenes' ? 'scenes' : k;
    else look = applied.startsWith('b') ? applied : ctl.dests.find((d) => d.kind === 'block')?.id ?? '';
  }
  const blockDests = $derived(ctl.dests.filter((d) => d.kind === 'block'));

  /** the destination's title (scr_target.c refresh_bar): "Press B", "Hold B", "Expression pedal 1 · Side A" */
  const destTitle = $derived.by(() => {
    if (!l) return '';
    const k = l.key;
    if (C.isPedal(k)) return k === C.EXP2 ? t('ctl.k_exp', { n: 2 })
      : `${t('ctl.k_exp', { n: 1 })} · ${t(k === C.EXP1A ? 'ctl.side_a' : 'ctl.side_b')}`;
    if (k === C.TOE || C.isMidi(k) || C.isMod(k)) return C.keyTitle(k);
    if (l.flags & C.CF_ALT) return t('ctl.sh_second', { k: C.keyName(k) });
    return t(l.when === C.HOLD ? 'ctl.t_hold' : 'ctl.t_press', { k: C.keyName(k) });
  });
  const destNote = $derived.by(() => {
    if (!l) return '';
    const parts: string[] = [];
    if (ctl.isGlobal) parts.push(t('ctl.src_every'));
    if (!C.isMod(l.key))
      parts.push(l.key >= C.TOE || l.modes === C.ALL ? t('ctl.in_every')
        : modeWords(l.modes & C.STOMP ? C.STOMP : l.modes & C.SCENE ? C.SCENE : C.PRESET));
    if (!applied) parts.push(t('ctl.hint_tap'));
    return parts.join(' · ');
  });

  /** what can be done with a block (scr_target.c block_acts) */
  type Act = 'toggle' | 'move' | 'group' | 'param';
  function blockActs(x: CtlLink, b: CtlBlock): Act[] {
    const out: Act[] = [];
    if (C.isPedal(x.key)) {
      out.push('move');
      if (x.key !== C.EXP2) out.push('group');
    } else if (!C.isMod(x.key)) {
      out.push('toggle');
    }
    if (knobsOf(b).length) out.push('param');
    return out;
  }
  const ACT_NAME: Record<Act, MsgKey> = { toggle: 'ctl.act_toggle', move: 'ctl.act_move', group: 'ctl.act_group', param: 'ctl.act_param' };
  const knobsOf = (b: CtlBlock) => b.params.filter((p) => p.knob < C.KNOBS);
  function actLit(x: CtlLink, a: Act) {
    if (!here) return false;
    return a === 'toggle' ? x.action === C.BLOCK : a === 'move' ? x.action === C.BLOCK && !!x.arg
      : a === 'group' ? x.action === C.BLOCK && !x.arg : x.action === C.PARAM;
  }
  function takeAct(b: CtlBlock, a: Act) {
    if (a === 'toggle') ctl.takeBlock(b.slot, C.CB_ON, true);
    else if (a === 'move') ctl.takeBlock(b.slot, 1);
    else if (a === 'group') ctl.takeBlock(b.slot, 0);
    else if (!(here && l?.action === C.PARAM)) ctl.takeParam(b, knobsOf(b)[0]);
  }
  const prm = $derived(here && l && l.action === C.PARAM ? C.linkParam(l, ctl.blocks) : undefined);
  const [lo, hi] = $derived(C.ends(l?.key ?? key));
  /** a MIDI CC's action that acts at one value of the CC only */
  const exact = $derived(!!l && C.isExact(l));
  /** the sentences of Toggle and Reversed: what they make a press, or the CC's values, do to the block */
  const flipSub = $derived<MsgKey>(!l || !C.isMidi(l.key) ? 'ctl.flip_sub' : exact ? 'ctl.flip_at' : 'ctl.flip_cc');
  const reverseSub = $derived<MsgKey>(!l || !C.isMidi(l.key) ? 'ctl.reverse_sub'
    : exact ? 'ctl.off_at' : 'ctl.reverse_cc');

  /** a MIDI action's sentence (scr_target.c refresh_midi) */
  const midiText = $derived.by(() => {
    if (!l) return '';
    let how: MsgKey | '' = '';
    if (here) {
      const pc = C.isPc(l);
      how = exact ? 'ctl.midi_at' : pc ? (C.isMidi(l.key) ? 'ctl.midi_pc_cc' : 'ctl.midi_pc_how') : C.isPedal(l.key) ? 'ctl.midi_pedal'
        : C.isMidi(l.key) ? 'ctl.midi_follow' : l.when === C.MOMENT ? 'ctl.midi_held' : 'ctl.midi_flips';
    }
    return how ? `${t('ctl.midi_where')} ${t(how)}` : t('ctl.midi_where');
  });
  /** Sent: when a footswitch's MIDI goes out */
  const sentText = $derived(!l ? '' : t(l.when === C.HOLD ? 'ctl.sent_hold' : l.when !== C.MOMENT ? 'ctl.sent_press'
    : C.holdsDown(l) ? 'ctl.sent_held' : 'ctl.now'));

  /** a number typed in: applied on Enter / leaving the field, the field then shows what was kept */
  function typed(e: Event, apply: (v: number) => void) {
    const el = e.currentTarget as HTMLInputElement;
    const v = Number(el.value.trim().replace(',', '.'));
    if (el.value.trim() !== '' && Number.isFinite(v)) apply(v);
    el.value = el.defaultValue;
  }
  const clamp = (v: number, a: number, b: number) => Math.max(a, Math.min(b, v));
  const setEnd = (which: 'off' | 'on', p: CtlParam) => (v: number) => { if (l) l[which] = C.quantize(p, v); };
  const setByte = (which: 'off' | 'on' | 'arg') => (v: number) => { if (l) l[which] = Math.round(clamp(v, 0, 127)); };

  // ---------------------------------------------------------------- modulators
  /** a modulator in a line (scr_mods.c summaries) */
  function modLine(k: number, m: ModSettings): string {
    const rate = m.sync > 0 ? C.divisions()[m.sync] : `${num(m.rate, m.rate < 10 ? 2 : 1)} Hz`;
    if (m.type === 'lfo') return `${C.MOD_SHAPES.find((s) => s.id === m.shape)?.label ?? ''} · ${rate}`;
    if (m.type === 'seq') return t('ctl.sum_seq', { n: m.steps, rate });
    if (m.type === 'env') return t('ctl.sum_env');
    if (m.type === 'adsr') {
      const tr = ctl.triggersOf(k - C.MOD1)[0];
      if (C.adsrOf(m).trig === 'pick') return t('ctl.sum_adsr', { what: t('ctl.picks') });
      return tr === undefined ? C.MOD_TRIGS.find((x) => x.id === C.adsrOf(m).trig)?.label ?? ''
        : t('ctl.sum_adsr', { what: C.keyName(ctl.table.links[tr].key) });
    }
    return '';
  }
  /** a modulator: the parameter its drawing names on the right (the picked action, else its first), at 0 and 100 % */
  const modEnds = $derived.by(() => {
    if (!C.isMod(key)) return null;
    const pick = l && l.action === C.PARAM && C.linkParam(l, ctl.blocks) ? l : null;
    const x = pick ?? ctl.table.links.find((y) => y.key === key && y.action === C.PARAM && C.linkParam(y, ctl.blocks));
    const p = x ? C.linkParam(x, ctl.blocks) : undefined;
    if (!x || !p) return null;
    return { name: C.brief(x, ctl.blocks), lo: comma(C.paramFmt(p, x.off)), hi: comma(C.paramFmt(p, x.on)) };
  });
  let focusStep = $state<number | null>(null);

  // live (the preset that plays): every change of the draft is heard on the pedal at once
  $effect(() => {
    if (ctl.live && ctl.draft) void ctl.sync();
  });

  function keydown(e: KeyboardEvent) {
    const tag = (e.target as HTMLElement).tagName;
    if (e.key === 'Escape' && !studio.dialog && tag !== 'SELECT') {
      e.preventDefault();
      if (sheet) sheet = null;
      else if (ctl.sel !== null) ctl.deselect();
      else void ctl.close();
    } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 's') {
      e.preventDefault();
      e.stopPropagation();
      if (ctl.dirty) void ctl.write();
    }
  }
</script>

<svelte:window onkeydown={keydown} />

<div class="ctl">
  <header class="tools">
    <button class="round" onclick={() => ctl.close()} title={t(o.from === 'grid' ? 'ctl.back_grid' : 'ctl.back_presets')}
            aria-label={t(o.from === 'grid' ? 'ctl.back_grid' : 'ctl.back_presets')}>
      <Icon name="prev" size={18} stroke={2.2} />
    </button>
    {#if o.kind === 'global'}
      <h1>{t('ctl.title_global')}</h1>
      <span class="banner">{t('ctl.banner')}</span>
    {:else}
      <h1>{t('ctl.title')}</h1>
      <span class="who" title={o.own ? undefined : t('ctl.no_table')}>
        <b>{presetLabel(o.index)}</b> {o.name || t('ctl.unnamed')}{o.own ? '' : t('ctl.no_table')}
      </span>
    {/if}
    {#if ctl.mods && !ctl.loading}
      <div class="segs views" role="radiogroup" aria-label={t('ctl.keys')}>
        <button role="radio" aria-checked={!modsView} class={{ on: !modsView }} onclick={() => showMods(false)}>{t('ctl.group_fs')}</button>
        <button role="radio" aria-checked={modsView} class={{ on: modsView }} onclick={() => showMods(true)}>{t('ctl.group_mods')}</button>
      </div>
    {/if}
    <span class="grow"></span>
    {#if ctl.live}
      <span class="live" title={t('ctl.live_hint')}><i></i>{t('ctl.live')}</span>
    {:else if ctl.liveLost}
      <span class="live lost" title={t('ctl.live_lost_hint')}>{t('ctl.live_lost')}</span>
    {/if}
    <span class={['usage', { full }]}>{t('ctl.usage', { used, max: C.CONTROL_MAX })}</span>
    <button class="pill" onclick={() => ctl.close()} disabled={ctl.busy}>{t('common.cancel')}</button>
    <button class="pill save" onclick={() => ctl.write()} disabled={!ctl.dirty || ctl.busy || ctl.loading} title="Ctrl+S">
      <Icon name="save" size={16} stroke={2.1} /> {ctl.busy ? t('common.writing') : ctl.live ? t('ctl.live_save') : t('ctl.write')}
    </button>
  </header>

  {#if ctl.loading}
    <p class="loading">{t('ctl.loading')}</p>
  {:else if modsView && ctl.mod}
    {const m = $derived(ctl.mod)}
    <div class="body">
      <nav class="mods" aria-label={t('ctl.group_mods')}>
        {#each MODS as k (k)}
          {const mk = $derived(ctl.mods![k - C.MOD1])}
          {const w = $derived(ctl.words(k))}
          <button class={['mrow', { on: key === k }]} aria-current={key === k} onclick={() => ctl.setKey(k)}>
            <span class="mtext">
              <span class="mname">{t('ctl.modulator', { n: k - C.MOD1 + 1 })}</span>
              <span class="msub">{C.MOD_TYPES.find((x) => x.id === mk.type)?.label}{#if modLine(k, mk)}{` · ${modLine(k, mk)}`}{/if}</span>
              {#if w.name}<span class="msub moves">{t('ctl.moves_link', { what: w.name })}{#if w.more} +{w.more}{/if}</span>{/if}
            </span>
            {#if mk.type === 'off'}
              <i class="flat"></i>
            {:else}
              <span class="mthumb"><ModWave m={mk} mini /></span>
            {/if}
          </button>
        {/each}
        <p class="mnote">{t('ctl.mods_note')}</p>
      </nav>

      <section class="panel modpanel" aria-label={C.keyTitle(key)}>
        <div class="phead">
          <h2>{C.keyTitle(key)}</h2>
          <div class="segs amber" role="radiogroup" aria-label={t('ctl.mod_type')}>
            {#each C.MOD_TYPES as ty (ty.id)}
              <button role="radio" aria-checked={m.type === ty.id} class={{ on: m.type === ty.id }}
                      onclick={() => ctl.setModType(ty.id)}>{ty.label}</button>
            {/each}
          </div>
        </div>
        {#if m.type === 'lfo'}
          <div class="shapes" role="radiogroup" aria-label={t('ctl.lfo_shape')}>
            {#each C.MOD_SHAPES as s (s.id)}
              <button role="radio" aria-checked={m.shape === s.id} class={{ on: m.shape === s.id }} onclick={() => (m.shape = s.id)}>
                <span class="sthumb"><ModWave {m} mini shape={s.id} /></span>{s.label}
              </button>
            {/each}
          </div>
        {/if}
        <div class="wavebox">
          <ModWave {m} bpm={ctl.bpm} ends={modEnds} selStep={focusStep} onstep={(i) => (focusStep = i)} />
        </div>
        <ModKnobs {m} bpm={ctl.bpm} />
        {#if m.type === 'adsr'}
          {const trigs = $derived(ctl.triggersOf(key - C.MOD1))}
          <div class="trigs">
            <span class="slabel">{t('ctl.starts')}</span>
            {#each trigs as i (i)}
              {const x = $derived(ctl.table.links[i])}
              <button class="tchip" onclick={() => ctl.goTo(i)} title={t('ctl.trigger_go')}>
                {C.keyName(x.key)}{#if !C.everyMode(x.key)}<em>{C.MODES.filter((md) => x.modes & md.mode).map((md) => md.label).join(', ')}</em>{/if}
              </button>
            {/each}
            {#if !trigs.length}<span class="tnone">{t('ctl.no_trigger', { mods: t('ctl.dest_mod') })}</span>{/if}
          </div>
        {/if}
        {#each ctl.rows as w, r (r)}
          {@render keyRow(w, r, false)}
        {/each}
        {#if m.type !== 'off' && !ctl.rows.some((w) => ctl.items(w).length)}<p class="hint">{t('ctl.mod_hint')}</p>{/if}
        {#if l}{@render destination(true)}{/if}
      </section>
    </div>
  {:else}
    <div class="body">
      {#if l}
        <div class="over">{@render destination(false)}</div>
      {:else}
        <div class="over">
          {@render overview()}
        </div>
      {/if}
      {@render keyScreen()}
    </div>
  {/if}
</div>

<!-- ================================================================ the footswitch map -->
{#snippet overview()}
  <div class="segs modes" role="radiogroup" aria-label={t('ctl.fs_mode')}>
    {#each C.MODES as md (md.mode)}
      <button role="radio" aria-checked={ctl.mode === md.mode} class={{ on: ctl.mode === md.mode }}
              onclick={() => ctl.setMode(md.mode)}>{md.label}</button>
    {/each}
  </div>
  <div class="big">
    {#each BIG as k (k)}
      {const w = $derived(ctl.words(k))}
      <button class={['card', { on: key === k }]} aria-current={key === k} onclick={() => ctl.setKey(k)}>
        <span class="ctop">
          <i class={['led', { auto: !ctl.colourOf(k) }]} style:--led={C.COLOUR_CSS[ctl.colourOf(k)]}></i>
          <span class="letter">{C.keyName(k)}</span>
        </span>
        <span class={['cname', { g: w.global, none: w.nothing }]}>{w.nothing ? t('ctl.not_used') : w.name || '–'}</span>
        <span class="csub">
          {#if w.more}{t('ctl.and_more', { n: w.more })}{:else if w.global}{t('ctl.src_every')}{/if}
          {#if w.hold}<span class="chold">{w.hold}</span>{/if}
        </span>
      </button>
    {/each}
  </div>
  {#each groups as g (g.title)}
    {#if g.keys.length || g.midi}
      <div class="group">
        <h3>{g.title}</h3>
        <div class="small">
          {#each g.keys as k (k)}
            {const w = $derived(ctl.words(k))}
            {const picked = $derived(key === k || (k === C.EXP1A && key === C.EXP1B))}
            <button class={['tile', { on: picked }]} aria-current={picked} onclick={() => ctl.setKey(k)}>
              <span class="tname">
                {#if k < C.FOOTSWITCH_KEYS}<i class={['led', { auto: !ctl.colourOf(k) }]} style:--led={C.COLOUR_CSS[ctl.colourOf(k)]}></i>{/if}
                {mapName(k)}
              </span>
              <span class={['does', { g: w.global, none: w.nothing }]}>
                {w.nothing ? t('ctl.not_used') : w.name || '–'}{#if w.more}<b>{t('ctl.and_more', { n: w.more })}</b>{/if}
              </span>
            </button>
          {/each}
          {#if g.midi}
            <form class="tile addcc" onsubmit={(e) => { e.preventDefault(); addCc(); }}>
              <input bind:value={ccText} placeholder="CC 1-127" inputmode="numeric" aria-label={t('ctl.cc_number')} />
              <button type="submit" aria-label={t('ctl.cc_number')}><Icon name="plus" size={14} stroke={2.4} /> CC</button>
            </form>
          {/if}
        </div>
      </div>
    {/if}
  {/each}
{/snippet}

<!-- ================================================================ a key's screen -->
{#snippet keyScreen()}
  <section class="panel side" aria-label={C.keyTitle(key)}>
    <div class="phead">
      <h2>{C.keyTitle(key)}</h2>
      <span class="where">{inMode}</span>
    </div>
    <div class="rows">
      {#each ctl.rows as w, r (r)}
        {@render keyRow(w, r, !ctl.isGlobal)}
      {/each}
    </div>
    {#if C.isMidi(key)}{@render ccValue()}{/if}
    {#if hint}<p class="hint">{hint}</p>{/if}
    {#if isFs || key === C.EXP1A}
      <div class="lines">
        {#if isFs}
          <button class="line" onclick={() => toggleSheet({ kind: 'second' })} aria-expanded={sheet?.kind === 'second'}>
            <span class="lname">{t('ctl.second_fn')}</span>
            <span class="lval">{onOff(secondOn)}</span>
            <Icon name="next" size={14} stroke={2.2} />
          </button>
          {#if sheet?.kind === 'second'}{@render secondSheet()}{/if}
          {#if secondOn}
            <button class="line" onclick={() => { if (!ctl.stepAuto()) studio.say(t('ctl.auto_same')); }}>
              <span class="lname">{t('ctl.auto_fn')}</span>
              <span class="lval">{ctl.autoIndex ? t('ctl.auto_secs', { n: C.ALT_AUTO_SECONDS[ctl.autoIndex] }) : t('ctl.off')}</span>
            </button>
          {/if}
          <button class="line" onclick={() => toggleSheet({ kind: 'name' })} aria-expanded={sheet?.kind === 'name'}>
            <span class="lname">{t('ctl.name_colour')}</span>
            <span class="lval">
              {#if ctl.colourOf(key)}<i class="led" style:--led={C.COLOUR_CSS[ctl.colourOf(key)]}></i>{/if}
              {ctl.table.label[key] || t('ctl.automatic')}
            </span>
            <Icon name="next" size={14} stroke={2.2} />
          </button>
          {#if sheet?.kind === 'name'}{@render nameSheet(false)}{/if}
          {#if secondOn}
            <button class="line" onclick={() => toggleSheet({ kind: 'name2' })} aria-expanded={sheet?.kind === 'name2'}>
              <span class="lname">{t('ctl.name_colour2')}</span>
              <span class="lval">
                {#if ctl.colourOf(key, true)}<i class="led" style:--led={C.COLOUR_CSS[ctl.colourOf(key, true)]}></i>{/if}
                {ctl.labelOf(key, true) || t('ctl.automatic')}
              </span>
              <Icon name="next" size={14} stroke={2.2} />
            </button>
            {#if sheet?.kind === 'name2'}{@render nameSheet(true)}{/if}
          {/if}
        {:else}
          <button class="line" onclick={() => ctl.setKey(C.TOE)}>
            <span class="lname">{t('ctl.k_toe')}</span>
            <span class="lval">{toeFlips ? t('ctl.flips') : ctl.words(C.TOE).name || t('ctl.not_used')}</span>
            <Icon name="next" size={14} stroke={2.2} />
          </button>
        {/if}
      </div>
    {/if}
  </section>
{/snippet}

{#snippet keyRow(w: Row, r: number, withPill: boolean)}
  {const its = $derived(ctl.items(w))}
  {const p = $derived(pill(w))}
  <div class="krow">
    <div class="khead">
      <span class="klabel">{t(ROW_LABEL[w.kind])}</span>
      {#if withPill && !C.isMod(w.key)}
        {#if p.quiet}
          <span class="scope quiet">{p.text}</span>
        {:else}
          <button class="scope" onclick={() => toggleSheet({ kind: 'scope', row: r })}
                  aria-expanded={sheet?.kind === 'scope' && sheet.row === r}>
            {p.text}<Icon name="down" size={12} stroke={2.4} />
          </button>
        {/if}
      {/if}
    </div>
    {#if sheet?.kind === 'scope' && sheet.row === r}{@render scopeSheet(w)}{/if}
    <div class="chips">
      {#each its as it (it.global ? `g${it.idx}` : it.idx)}
        {@render chip(w, it)}
      {/each}
      {#if its.length}
        <button class="addc" onclick={() => ctl.add(w)} disabled={full || (C.isMod(w.key) && !ctl.blocks.length)}
                title={t('ctl.add_action')} aria-label={t('ctl.add_action')}>
          <Icon name="plus" size={15} stroke={2.4} />
        </button>
      {:else}
        <button class="adde" onclick={() => ctl.add(w)} disabled={full || (C.isMod(w.key) && !ctl.blocks.length)}>
          <Icon name="plus" size={14} stroke={2.4} /> {t('ctl.add_action')}
        </button>
      {/if}
    </div>
  </div>
{/snippet}

{#snippet chip(w: Row, it: Item)}
  {const x = $derived(ctl.itemLink(it))}
  {const cw = $derived(C.chipWords(x, ctl.blocks, ctl.scenes, ctl.mods))}
  {const dot = $derived(dotOf(x))}
  {const picked = $derived(!it.global && ctl.sel === it.idx)}
  <span class={['chip', { g: it.global, off: !!it.off, sel: picked, unset: C.unset(x) }]}>
    <button class="cbody" onclick={() => (picked ? ctl.deselect() : ctl.openItem(w, it))} aria-pressed={picked}
            title={it.global ? t('ctl.src_every') : undefined}>
      {#if dot}<i class="cdot" style:--c={dot}></i>{/if}
      <span class="cn">{C.unset(x) ? '…' : cw.name}</span>
      {#if cw.what && !C.unset(x)}<span class="cw">{cw.what}</span>{/if}
    </button>
    <button class="cx" onclick={() => ctl.removeItem(w, it)} title={t('common.remove')} aria-label={t('common.remove')}>
      <Icon name="close" size={13} stroke={2.4} />
    </button>
  </span>
{/snippet}

<!-- ================================================================ the sheets -->
{#snippet scopeSheet(w: Row)}
  {const src = $derived(ctl.sourceOf(w))}
  {const words = $derived(globalWords(w))}
  {const opts = $derived([
    { v: 'global', title: t('ctl.same'), sub: words ? t('ctl.same_sub', { what: words }) : '' },
    { v: 'preset', title: t('ctl.own_p'), sub: t('ctl.own_sub') },
    { v: 'nothing', title: t('ctl.nothing_p'), sub: t('ctl.nothing_sub') },
  ])}
  <div class="sheet" role="radiogroup">
    {#each opts as op (op.v)}
      <button class="opt" role="radio" aria-checked={src === op.v}
              onclick={() => { ctl.setSource(w, op.v as Source); sheet = null; }}>
        <i class={['radio', { on: src === op.v }]}></i>
        <span class="otext"><b>{op.title}</b>{#if op.sub}<small>{op.sub}</small>{/if}</span>
      </button>
    {/each}
  </div>
{/snippet}

{#snippet secondSheet()}
  {const v = $derived(ctl.keyMode)}
  {const opts = $derived(ctl.isGlobal
    ? [{ v: 0, title: t('ctl.off'), sub: t('ctl.second_off_sub') }, { v: 1, title: t('ctl.on'), sub: t('ctl.second_hint') }]
    : [{ v: -1, title: t('ctl.second_same', { v: onOff(ctl.globalKeyMode === 1) }), sub: t('ctl.second_same_sub') },
       { v: 0, title: t('ctl.second_off'), sub: t('ctl.second_off_sub') },
       { v: 1, title: t('ctl.second_on'), sub: t('ctl.second_hint') }])}
  <div class="sheet" role="radiogroup" aria-label={t('ctl.sh_second', { k: C.keyName(key) })}>
    {#each opts as op (op.v)}
      <button class="opt" role="radio" aria-checked={v === op.v} onclick={() => { ctl.setKeyMode(op.v); sheet = null; }}>
        <i class={['radio', { on: v === op.v }]}></i>
        <span class="otext"><b>{op.title}</b><small>{op.sub}</small></span>
      </button>
    {/each}
  </div>
{/snippet}

<!-- alt: the second function's (its first swatch: no colour of its own, the first function's) -->
{#snippet nameSheet(alt: boolean)}
  {const none = $derived(alt ? t('ctl.as_first') : t('ctl.automatic'))}
  <div class="sheet" aria-label={t(alt ? 'ctl.name_title2' : 'ctl.name_title', { k: C.keyName(key) })}>
    <label class="nrow">
      <span>{t('ctl.name_row')}</span>
      <input class="text upper" value={ctl.labelOf(key, alt)} maxlength={C.LABEL_LEN} placeholder={t('ctl.automatic')}
             spellcheck="false" oninput={(e) => ctl.setLabel(e.currentTarget.value, alt)} />
    </label>
    <div class="swatches" role="radiogroup" aria-label={t(alt ? 'ctl.name_colour2' : 'ctl.name_colour')}>
      {#each C.colourNames() as c, n (n)}
        <button role="radio" aria-checked={ctl.colourOf(key, alt) === n} class={['sw', { on: ctl.colourOf(key, alt) === n, auto: !n }]}
 style:--led={C.COLOUR_CSS[n]} title={n ? c : none} aria-label={n ? c : none}
                onclick={() => ctl.setColour(n, alt)}>{#if !n}<span>{none}</span>{/if}</button>
      {/each}
    </div>
    {#if ctl.mode === C.SCENE}<p class="note">{t('ctl.scene_colours')}</p>{/if}
  </div>
{/snippet}

<!-- ================================================================ the picked action's destination -->
{#snippet destination(inPanel: boolean)}
  {#if l}
    <section class={['dest', { inpanel: inPanel }]} aria-label={destTitle}>
      <div class="dhead">
        <button class="round" onclick={() => ctl.deselect()} title={t('ctl.back_key', { k: C.keyTitle(key) })}
                aria-label={t('ctl.back_key', { k: C.keyTitle(key) })}>
          <Icon name="prev" size={18} stroke={2.2} />
        </button>
        <div class="dtitle">
          <h2>{destTitle}</h2>
          {#if destNote}<span>{destNote}</span>{/if}
        </div>
        {#if kinds.length > 1}
          <div class="segs" role="radiogroup">
            {#each kinds as k (k)}
              <button role="radio" aria-checked={dest?.kind === k} class={{ on: dest?.kind === k }} onclick={() => lookKind(k)}>
                {KIND_NAME[k] ? t(KIND_NAME[k] as MsgKey) : 'MIDI'}
              </button>
            {/each}
          </div>
        {/if}
        <button class="pill quietrm" onclick={() => ctl.removePicked()}>{t('ctl.remove_row')}</button>
      </div>

      {#if !dest}
        <p class="hint">{t('ctl.hint_tap')}</p>
      {:else if dest.kind === 'block' && dest.block}
        {const b = $derived(dest.block)}
        {const acts = $derived(blockActs(l, b))}
        <div class="tiles">
          {#each blockDests as d (d.id)}
            {const mi = $derived(menuInfo(d.block!.menu))}
            <button class={['btile', { on: d.id === dest.id }]} style:--c={mi.color} onclick={() => (look = d.id)}>
              <span class="btag">{mi.tag}</span><span class="bname">{d.label}</span>
              {#if d.id === applied}<i class="adot"></i>{/if}
            </button>
          {/each}
        </div>
        <div class="dcard">
          <h3 class="bhead" style:--c={menuInfo(b.menu).color}>{dest.label}</h3>
          {#if !C.isMod(l.key) && acts.length}
            <div class="segs wide" role="radiogroup">
              {#each acts as a (a)}
                <button role="radio" aria-checked={actLit(l, a)} class={{ on: actLit(l, a) }} onclick={() => takeAct(b, a)}>{t(ACT_NAME[a])}</button>
              {/each}
            </div>
          {/if}
          {#if (here && l.action === C.PARAM) || (C.isMod(l.key) && knobsOf(b).length)}
            <label class="srow knob">
              <span class="st"><b>{t('ctl.knob')}</b></span>
              <select value={prm ? `${prm.knob}` : ''} onchange={(e) => {
                const p = knobsOf(b).find((x) => `${x.knob}` === e.currentTarget.value); if (p) ctl.takeParam(b, p); }}>
                {#if !prm}<option value="" disabled>–</option>{/if}
                {#each knobsOf(b) as p (p.knob)}<option value={`${p.knob}`}>{p.name}</option>{/each}
              </select>
            </label>
          {/if}
          {#if prm}
            <div class="cells">
              {#if !exact}
                {@render valueCell(lo, comma(C.paramFmt(prm, l.off)), prm.min, prm.max, prm.step || 1, l.off, setEnd('off', prm))}
              {/if}
              {@render valueCell(exact ? t('ctl.sets') : hi, comma(C.paramFmt(prm, l.on)), prm.min, prm.max, prm.step || 1, l.on, setEnd('on', prm))}
              {#if C.sweeps(l.key) && !exact}{@render curveCell()}{/if}
            </div>
          {/if}
          {#if here && l.action === C.BLOCK && !C.isPedal(l.key) && (studio.canToggle || C.isToggle(l))}
            <button class="srow" role="switch" aria-checked={C.isToggle(l)} onclick={() => ctl.flipToggle()}>
              <span class="st"><b>{t('ctl.act_flip')}</b><small>{t(flipSub)}</small></span>
              <i class={['toggle', { on: C.isToggle(l) }]}></i>
            </button>
          {/if}
          {@render momentRow()}
          {#if here && l.action === C.BLOCK && !C.isPedal(l.key) && !C.isToggle(l)}
            <button class="srow" role="switch" aria-checked={!!l.arg} onclick={() => ctl.flipReverse()}>
              <span class="st"><b>{t('ctl.reverse')}</b><small>{t(reverseSub)}</small></span>
              <i class={['toggle', { on: !!l.arg }]}></i>
            </button>
          {/if}
          {@render exactRow()}
        </div>
      {:else if dest.kind === 'scenes'}
        <div class="dcard">
          <div class="choices">
            {#each [0, 1, 2, 3] as n (n)}
              {const lit = $derived(here && l.arg === n)}
              <button class={['choice', { on: lit }]} onclick={() => ctl.takeScene(n)}>
                <span class="ctopn">{n + 1}</span><span class="cname2">{C.sceneName(n, ctl.scenes) || t('ctl.scene_n', { n: n + 1 })}</span>
              </button>
            {/each}
          </div>
          <div class="segs wide" role="radiogroup">
            <button role="radio" aria-checked={here && l.arg === C.SCENE_NEXT} class={{ on: here && l.arg === C.SCENE_NEXT }}
                    onclick={() => ctl.takeScene(C.SCENE_NEXT)}>{t('ctl.scene_next')}</button>
            <button role="radio" aria-checked={here && l.arg === C.SCENE_PREV} class={{ on: here && l.arg === C.SCENE_PREV }}
                    onclick={() => ctl.takeScene(C.SCENE_PREV)}>{t('ctl.scene_prev')}</button>
          </div>
          {@render momentRow()}
          {@render exactRow()}
        </div>
      {:else if dest.kind === 'fn'}
        <div class="dcard">
          <div class="fns">
            {#each C.functions(studio.canEqProfiles, here ? l.arg : -1) as [fn, name] (fn)}
              <button class={['fn', { on: here && l.arg === fn }]} onclick={() => ctl.takeFn(fn)}>{name}</button>
            {/each}
            <button class="fn rm" onclick={() => ctl.removePicked()}>{t('ctl.remove_row')}</button>
          </div>
          {@render momentRow()}
          {@render exactRow()}
        </div>
      {:else if dest.kind === 'mod'}
        <div class="dcard">
          <div class="choices">
            {#each [0, 1, 2, 3] as n (n)}
              {const lit = $derived(here && (l.arg & 3) === n)}
              <button class={['choice', { on: lit }]} onclick={() => ctl.takeMod(n)}>
                <span class="ctopn">MOD {n + 1}</span>
                <span class="cname2">{C.MOD_TYPES.find((x) => x.id === ctl.mods?.[n]?.type)?.short ?? '–'}</span>
              </button>
            {/each}
          </div>
          {@render momentRow()}
          {@render exactRow()}
        </div>
      {:else if dest.kind === 'midi'}
        {const pc = $derived(here && C.isPc(l))}
        <div class="dcard">
          <div class="segs wide" role="radiogroup">
            <button role="radio" aria-checked={here && !C.isPc(l)} class={{ on: here && !C.isPc(l) }} onclick={() => ctl.takeMidi(false)}>{t('ctl.send_cc')}</button>
            {#if !C.isPedal(l.key)}
              <button role="radio" aria-checked={pc} class={{ on: pc }} onclick={() => ctl.takeMidi(true)}>{t('ctl.send_pc')}</button>
            {/if}
          </div>
          <p class="hint">{midiText}</p>
          {#if here}
            <div class="cells">
              {@render valueCell(t(pc ? 'ctl.program' : 'ctl.controller'), `${l.arg}`, 0, 127, 1, l.arg, setByte('arg'))}
              <label class="cell">
                <span class="clabel">{t('ctl.channel')}</span>
                <select value={l.slot & 15} onchange={(e) => { if (l) l.slot = Number(e.currentTarget.value); }}>
                  {#each Array.from({ length: 16 }, (_, n) => n) as n (n)}<option value={n}>{n + 1}</option>{/each}
                </select>
              </label>
            </div>
            {#if !pc}
              <div class="cells">
                {#if !exact}
                  {@render valueCell(lo, `${Math.round(l.off)}`, 0, 127, 1, l.off, setByte('off'))}
                {/if}
                {@render valueCell(exact ? t('ctl.sends') : hi, `${Math.round(l.on)}`, 0, 127, 1, l.on, setByte('on'))}
                {#if exact}
                  <!-- no curve: it sends one value -->
                {:else if C.sweeps(l.key)}
                  {@render curveCell()}
                {:else}
                  <button class="cell sent" onclick={() => ctl.flipMoment()} disabled={!ctl.momentOk}>
                    <span class="clabel">{t('ctl.sent')}</span><span class="cval">{sentText}</span>
                  </button>
                {/if}
              </div>
            {:else if !C.sweeps(l.key)}
              {@render momentRow()}
            {/if}
            {@render exactRow()}
          {/if}
        </div>
      {/if}
    </section>
  {/if}
{/snippet}

{#snippet momentRow()}
  {#if l && here && ctl.momentOk}
    {const hd = $derived(C.holdsDown(l))}
    <button class="srow" role="switch" aria-checked={l.when === C.MOMENT} onclick={() => ctl.flipMoment()}>
      <span class="st"><b>{t(hd ? 'ctl.moment' : 'ctl.now')}</b><small>{t(hd ? 'ctl.moment_sub' : 'ctl.now_sub')}</small></span>
      <i class={['toggle', { on: l.when === C.MOMENT }]}></i>
    </button>
  {/if}
{/snippet}

<!-- a MIDI CC's screen: the value its picked action (none picked: all of them) acts at -->
{#snippet ccValue()}
  {const v = $derived(ctl.ccValue)}
  {const old = $derived(!studio.canExact && typeof v !== 'number')}
  <div class="ccvalue">
    <span class="klabel">{t('ctl.exact_value')}</span>
    <div class="segs wide" role="radiogroup" aria-label={t('ctl.exact_value')}>
      <button role="radio" aria-checked={v === null} class={{ on: v === null }} disabled={v === 'several'}
              onclick={() => ctl.setCcValue(null)}>{t('ctl.value_all')}</button>
      <button role="radio" aria-checked={typeof v === 'number'} class={{ on: typeof v === 'number' }} disabled={old || v === 'several'}
              onclick={() => { if (typeof v !== 'number') ctl.setCcValue(127); }}>{t('ctl.value_one')}</button>
    </div>
    {#if typeof v === 'number'}
      <div class="cells">{@render valueCell(t('ctl.exact_value'), `${v}`, 0, 127, 1, v, (n) => ctl.setCcValue(n))}</div>
    {:else if v === 'several'}
      <p class="hint">{t('ctl.value_several')}</p>
    {:else if old}
      <p class="hint">{t('ctl.value_old')}</p>
    {/if}
  </div>
{/snippet}

<!-- a MIDI CC's action: at every value of the CC, or only at the one set here -->
{#snippet exactRow()}
  {#if l && here && C.isMidi(l.key) && (studio.canExact || exact)}
    <button class="srow" role="switch" aria-checked={exact} onclick={() => ctl.flipExact()}>
      <span class="st"><b>{t('ctl.exact')}</b><small>{t('ctl.exact_sub')}</small></span>
      <i class={['toggle', { on: exact }]}></i>
    </button>
    {#if exact}
      <div class="cells">
        {@render valueCell(t('ctl.exact_value'), `${l.curve}`, 0, 127, 1, l.curve, (v) => ctl.setExactValue(v))}
      </div>
    {/if}
  {/if}
{/snippet}

{#snippet curveCell()}
  {#if l}
    <div class="cell">
      <span class="clabel">{t('ctl.curve')}</span>
      <div class="segs" role="radiogroup" aria-label={t('ctl.curve')}>
        {#each C.curveNames() as c, n (n)}
          <button role="radio" aria-checked={l.curve % 3 === n} class={{ on: l.curve % 3 === n }} onclick={() => ctl.setCurve(n)}>{c}</button>
        {/each}
      </div>
    </div>
  {/if}
{/snippet}

{#snippet valueCell(label: string, text: string, min: number, max: number, step: number, value: number, apply: (v: number) => void)}
  <div class="cell">
    <span class="clabel">{label}</span>
    {#key text}
      <input class="cval text" value={text} defaultValue={text} aria-label={label} onchange={(e) => typed(e, apply)}
             onkeydown={(e) => { if (e.key === 'Enter') e.currentTarget.blur(); }} />
    {/key}
    <input type="range" {min} {max} {step} {value} aria-label={label} oninput={(e) => apply(Number(e.currentTarget.value))} />
  </div>
{/snippet}

<style>
  .ctl { flex: 1; min-width: 0; min-height: 0; display: flex; flex-direction: column; }

  /* ---------------------------------------------------------------- header */
  .tools { display: flex; align-items: center; gap: 12px; padding: 12px 20px 14px; flex: none; min-width: 0; }
  .round {
    display: grid; place-items: center; flex: none; width: 40px; height: 40px; border-radius: 20px;
    background: var(--surface); color: var(--second); transition: background 0.15s, color 0.15s;
  }
  .round:hover { background: var(--raised); color: var(--primary); }
  h1 { margin: 0; flex: none; font: 600 26px/30px var(--f-display); white-space: nowrap; }
  .who {
    min-width: 0; flex: 0 1 auto; font-size: 15px; color: var(--second);
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .who b { font-weight: 600; color: var(--accent); }
  .banner {
    flex: none; height: 26px; padding: 0 12px; border-radius: 13px; display: inline-flex; align-items: center;
    background: var(--accent-bg); color: var(--accent); font: 600 14px/1 var(--f-display); white-space: nowrap;
  }
  .views { margin-left: 6px; align-self: center; }
  .grow { flex: 1 1 0; min-width: 0; }
  .usage { flex: none; font-size: 13px; color: var(--quiet); white-space: nowrap; }
  .usage.full { color: var(--error); }
  .live { flex: none; display: inline-flex; align-items: center; gap: 6px; font-size: 14px; color: var(--second); white-space: nowrap; }
  .live i { width: 7px; height: 7px; border-radius: 50%; background: var(--ok); }
  .live.lost { color: var(--quiet); }
  .pill {
    display: flex; align-items: center; gap: 7px; flex: none; height: 32px; padding: 0 14px; border-radius: 16px;
    background: var(--surface); color: var(--primary); font: 600 15px/1 var(--f-display); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .pill:hover:not(:disabled) { background: var(--raised); }
  .pill:disabled { color: var(--faint); cursor: default; }
  .save { background: var(--accent); color: var(--on-fill); }
  .save :global(svg) { color: var(--on-fill); }
  .save:hover:not(:disabled) { background: var(--accent-hover); }
  .save:disabled { background: var(--surface); color: var(--faint); }
  .save:disabled :global(svg) { color: var(--faint); }
  .loading { margin: 40px auto; color: var(--second); }

  /* segmented choices: the picked one raised (the app's own amber only on a modulator's type) */
  .segs { display: flex; flex-wrap: wrap; gap: 2px; padding: 3px; border-radius: 16px; background: var(--surface); align-self: flex-start; }
  .segs button {
    height: 26px; padding: 0 12px; border-radius: 13px; font: 600 14px/1 var(--f-display); color: var(--second);
    white-space: nowrap; transition: background 0.15s, color 0.15s;
  }
  .segs button:hover:not(.on) { color: var(--primary); background: var(--raised); }
  .segs button.on { background: var(--picked); color: var(--primary); }
  .segs.amber button.on { background: var(--accent-bg); color: var(--accent); }
  .segs.wide { align-self: stretch; }
  .segs.wide button { flex: 1 1 auto; height: 30px; border-radius: 15px; }

  /* ---------------------------------------------------------------- the two views */
  .body { flex: 1; min-height: 0; display: flex; gap: 16px; padding: 0 20px 16px; }
  .panel {
    min-height: 0; overflow-y: auto; border-radius: 16px; background: var(--sunk); padding: 20px;
    display: flex; flex-direction: column; gap: 16px;
  }
  .phead { display: flex; align-items: baseline; gap: 12px; flex-wrap: wrap; }
  h2 { margin: 0; font: 600 26px/30px var(--f-display); white-space: nowrap; }
  .where { font-size: 14px; color: var(--second); }
  .modpanel .phead { align-items: center; }
  .modpanel h2 { flex: 1; }
  h3 { margin: 0; font: 600 15px/1.3 var(--f-display); color: var(--second); }
  .hint { margin: 0; font-size: 14px; line-height: 19px; color: var(--second); }

  /* the map */
  .over {
    flex: 1 1 0; min-width: 0; overflow-y: auto; display: flex; flex-direction: column; gap: 22px;
    padding: 2px 4px 4px 0;
  }
  .big { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; }
  .card {
    min-width: 0; height: 128px; padding: 14px 16px; border-radius: 14px; background: var(--surface);
    display: flex; flex-direction: column; justify-content: space-between; gap: 4px; text-align: left;
    transition: background 0.15s;
  }
  .card:hover:not(.on), .tile:hover:not(.on):not(.addcc) { background: var(--deep); }
  .card.on, .tile.on { box-shadow: inset 0 0 0 2px var(--primary); }
  .ctop { display: flex; align-items: center; gap: 8px; width: 100%; min-width: 0; }
  .letter { flex: none; font: 700 22px/1 var(--f-display); color: var(--primary); }
  .cname {
    display: block; min-width: 0; font: 600 19px/24px var(--f-display); color: var(--primary);
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .cname.g { color: var(--second); }
  .cname.none { color: var(--quiet); font-weight: 500; }
  .csub {
    display: flex; flex-direction: column; min-width: 0; min-height: 34px; justify-content: flex-end;
    font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .chold { color: var(--quiet); overflow: hidden; text-overflow: ellipsis; }
  .does {
    display: block; min-width: 0; font-size: 13px; color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .does.g { color: var(--second); }
  .does.none { color: var(--quiet); }
  .does b { margin-left: 6px; font-weight: 500; color: var(--quiet); }
  .group { display: flex; flex-direction: column; gap: 8px; }
  .group h3 { font: 500 13px/1 var(--f-display); color: var(--quiet); }
  .small { display: grid; grid-template-columns: repeat(auto-fill, minmax(160px, 1fr)); gap: 8px; }
  .tile {
    min-width: 0; height: 56px; padding: 8px 14px; border-radius: 12px; background: var(--surface);
    display: flex; flex-direction: column; justify-content: center; gap: 2px; text-align: left; transition: background 0.15s;
  }
  .tname {
    display: flex; align-items: center; gap: 7px; min-width: 0; font-size: 15px; font-weight: 600;
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .led { flex: none; width: 10px; height: 10px; border-radius: 50%; background: var(--led); box-shadow: 0 0 6px var(--led); }
  .led.auto { background: conic-gradient(#ff4d4a, #ffd53d, #39d36b, #3de0ff, #3d8bff, #ff4dd2, #ff4d4a); box-shadow: none; opacity: 0.75; }
  .addcc { flex-direction: row; align-items: center; gap: 6px; padding: 0 8px 0 12px; background: transparent; box-shadow: inset 0 0 0 1.5px var(--deep); }
  .addcc input {
    width: 0; flex: 1; height: 32px; padding: 0 4px; background: transparent; border: none; outline: none;
    font: 500 15px var(--f-value); color: var(--primary); user-select: text;
  }
  .addcc input::placeholder { color: var(--quiet); }
  .addcc button {
    display: flex; align-items: center; gap: 4px; flex: none; height: 32px; padding: 0 12px; border-radius: 16px;
    background: var(--surface); font: 600 14px var(--f-display);
  }
  .addcc button:hover { background: var(--raised); }

  /* a key's screen */
  .side { flex: none; width: clamp(360px, 36%, 460px); }
  .rows { display: flex; flex-direction: column; gap: 4px; }
  .krow { display: flex; flex-direction: column; gap: 8px; padding: 12px 0; border-top: 1px solid var(--deep); }
  .krow:first-child { border-top: none; padding-top: 0; }
  .khead { display: flex; align-items: center; gap: 10px; min-height: 28px; }
  .klabel { flex: 1; font: 600 15px/1 var(--f-display); color: var(--second); }
  .scope {
    display: inline-flex; align-items: center; gap: 5px; height: 28px; padding: 0 10px 0 12px; border-radius: 14px;
    background: var(--surface); font: 600 13.5px/1 var(--f-display); color: var(--second); white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  button.scope:hover, button.scope[aria-expanded='true'] { background: var(--raised); color: var(--primary); }
  .scope.quiet { background: transparent; color: var(--quiet); padding: 0 4px; }
  .chips { display: flex; flex-wrap: wrap; gap: 6px; }
  .chip {
    display: inline-flex; align-items: center; max-width: 100%; min-width: 0; height: 34px; border-radius: 17px;
    background: var(--surface); transition: background 0.15s, box-shadow 0.15s;
  }
  .chip:hover { background: var(--raised); }
  .chip.sel { box-shadow: inset 0 0 0 2px var(--primary); }
  .chip.g { background: transparent; box-shadow: inset 0 0 0 1.5px var(--deep); }
  .chip.g:hover { background: var(--surface); }
  .chip.off .cn, .chip.off .cw { color: var(--faint); text-decoration: line-through; }
  .chip.unset .cn { color: var(--quiet); }
  .cbody { display: flex; align-items: center; gap: 7px; min-width: 0; height: 100%; padding: 0 4px 0 13px; }
  .cdot { flex: none; width: 8px; height: 8px; border-radius: 50%; background: var(--c); }
  .cn { min-width: 0; font: 600 14px var(--f-display); color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .chip.g .cn { color: var(--second); }
  .cw { flex: none; font: 500 13px var(--f-value); color: var(--second); white-space: nowrap; }
  .cx { display: grid; place-items: center; flex: none; width: 26px; height: 26px; margin-right: 4px; border-radius: 13px; color: var(--quiet); }
  .cx:hover { background: var(--picked); color: var(--error); }
  .addc {
    display: grid; place-items: center; width: 34px; height: 34px; border-radius: 17px; color: var(--second);
    box-shadow: inset 0 0 0 1.5px var(--edge); transition: background 0.15s, color 0.15s;
  }
  .adde {
    display: inline-flex; align-items: center; gap: 6px; height: 34px; padding: 0 14px; border-radius: 17px;
    border: 1.5px dashed var(--edge); color: var(--second); font: 600 14px var(--f-display); transition: background 0.15s, color 0.15s;
  }
  .addc:hover:not(:disabled), .adde:hover:not(:disabled) { background: var(--surface); color: var(--primary); }
  .addc:disabled, .adde:disabled { opacity: 0.45; cursor: default; }

  .lines { display: flex; flex-direction: column; border-radius: 14px; background: var(--surface); overflow: hidden; }
  .line {
    display: flex; align-items: center; gap: 10px; min-height: 46px; padding: 0 14px; text-align: left; color: var(--second);
    transition: background 0.15s;
  }
  .line + .line, .sheet + .line { border-top: 1px solid var(--deep); }
  .line:hover { background: var(--raised); }
  .lname { flex: 1; font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap; }
  .lval {
    display: inline-flex; align-items: center; gap: 7px; min-width: 0; font: 500 14px var(--f-value); color: var(--second);
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }

  /* the sheets: options under what opened them */
  .sheet {
    display: flex; flex-direction: column; gap: 2px; padding: 6px; border-radius: 14px; background: var(--raised);
  }
  .lines .sheet { border-radius: 0; background: var(--deep); }
  .opt { display: flex; align-items: flex-start; gap: 12px; padding: 10px 10px; border-radius: 10px; text-align: left; }
  .opt:hover { background: var(--picked); }
  .radio {
    flex: none; width: 18px; height: 18px; margin-top: 1px; border-radius: 50%; box-shadow: inset 0 0 0 2px var(--quiet);
  }
  .radio.on { box-shadow: inset 0 0 0 5px var(--accent); }
  .otext { display: flex; flex-direction: column; gap: 3px; min-width: 0; }
  .otext b { font: 600 15px var(--f-display); color: var(--primary); }
  .otext small { font-size: 13px; line-height: 17px; color: var(--second); }
  .nrow { display: flex; align-items: center; gap: 12px; padding: 6px 8px; }
  .nrow span { flex: 1; font: 600 15px var(--f-display); color: var(--primary); }
  .swatches { display: flex; flex-wrap: wrap; align-items: center; gap: 8px; padding: 8px; }
  .sw {
    width: 28px; height: 28px; border-radius: 50%; background: var(--led);
    box-shadow: inset 0 0 0 1px rgb(0 0 0 / 0.25); transition: box-shadow 0.15s;
  }
  .sw.auto {
    width: auto; padding: 0 12px; border-radius: 14px; background: var(--surface);
    font: 600 13px var(--f-display); color: var(--primary);
  }
  .sw:hover:not(.on) { box-shadow: 0 0 0 2px var(--deep), 0 0 0 4px var(--edge); }
  .sw.on { box-shadow: 0 0 0 2px var(--deep), 0 0 0 4px var(--primary); }
  .sw.auto.on { color: var(--accent); }
  .note { margin: 0; padding: 0 8px 6px; font-size: 13px; color: var(--quiet); }

  .text, select {
    height: 36px; padding: 0 14px; border-radius: 18px; background: var(--surface); color: var(--primary);
    border: none; outline: none; font: 500 15px var(--f-body); box-shadow: inset 0 0 0 1.5px transparent; transition: box-shadow 0.15s;
  }
  .text { user-select: text; }
  .text:focus, select:focus-visible { box-shadow: inset 0 0 0 1.5px var(--edge); }
  .text.upper { width: 150px; text-transform: uppercase; font-family: var(--f-value); }
  .text.upper::placeholder { text-transform: none; color: var(--quiet); }
  select {
    appearance: none; -webkit-appearance: none; padding-right: 36px; cursor: pointer;
    background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='8' viewBox='0 0 12 8'%3E%3Cpath d='M1 1.5l5 5 5-5' fill='none' stroke='%23a1a1a6' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
    background-repeat: no-repeat; background-position: right 14px center;
  }
  select:hover { background-color: var(--raised); }
  select option { background: var(--raised); color: var(--primary); }

  /* ---------------------------------------------------------------- the destination */
  .dest { display: flex; flex-direction: column; gap: 14px; min-width: 0; }
  .dest.inpanel { padding-top: 14px; border-top: 1px solid var(--deep); }
  .dhead { display: flex; align-items: center; gap: 12px; flex-wrap: wrap; }
  .dtitle { flex: 1; min-width: 160px; display: flex; flex-direction: column; gap: 2px; }
  .dtitle span { font-size: 14px; color: var(--second); }
  .quietrm { color: var(--second); }
  .quietrm:hover:not(:disabled) { color: var(--error); }
  .tiles { display: grid; grid-template-columns: repeat(auto-fill, minmax(118px, 1fr)); gap: 6px; }
  .btile {
    position: relative; display: flex; flex-direction: column; align-items: flex-start; gap: 2px; min-width: 0;
    height: 52px; padding: 8px 12px; border-radius: 12px; background: var(--surface); text-align: left; transition: background 0.15s;
  }
  .btile:hover:not(.on) { background: var(--deep); }
  .btile.on { box-shadow: inset 0 0 0 2px var(--c); }
  .btag { font: 700 12px/1 var(--f-value); color: var(--c); }
  .bname { max-width: 100%; font: 600 14px var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .adot { position: absolute; top: 8px; right: 8px; width: 7px; height: 7px; border-radius: 50%; background: var(--accent); }
  .dcard { display: flex; flex-direction: column; gap: 12px; padding: 16px; border-radius: 14px; background: var(--sunk); }
  .inpanel .dcard { background: var(--surface); }
  .bhead { color: var(--primary); font-size: 17px; }
  .bhead::before {
    content: ''; display: inline-block; width: 9px; height: 9px; margin-right: 8px; border-radius: 50%; background: var(--c);
  }
  .dcard .segs { background: var(--surface); }
  .inpanel .dcard .segs { background: var(--raised); }
  .srow {
    display: flex; align-items: center; gap: 12px; min-height: 52px; padding: 8px 4px 8px 0; text-align: left;
    border-top: 1px solid var(--deep);
  }
  .srow.knob { border-top: none; }
  .srow.knob select { min-width: 200px; }
  .st { flex: 1; display: flex; flex-direction: column; gap: 3px; min-width: 0; }
  .st b { font: 600 15px var(--f-display); color: var(--primary); }
  .st small { font-size: 13px; line-height: 17px; color: var(--second); }
  .toggle {
    position: relative; flex: none; width: 44px; height: 26px; border-radius: 13px; background: var(--picked);
    transition: background 0.15s;
  }
  .toggle::after {
    content: ''; position: absolute; top: 3px; left: 3px; width: 20px; height: 20px; border-radius: 50%;
    background: var(--second); transition: transform 0.15s, background 0.15s;
  }
  .toggle.on { background: var(--accent-bg); }
  .toggle.on::after { transform: translateX(18px); background: var(--accent); }
  .cells { display: flex; flex-wrap: wrap; gap: 10px; }
  .ccvalue { display: flex; flex-direction: column; gap: 10px; margin-top: 16px; }
  .ccvalue .klabel { flex: none; }
  .ccvalue .segs { background: var(--raised); }
  .ccvalue .segs button:disabled { opacity: 0.5; cursor: default; }
  .cell {
    flex: 1 1 150px; display: flex; flex-direction: column; gap: 6px; min-width: 0; padding: 10px 12px; border-radius: 12px;
    background: var(--surface); text-align: left;
  }
  .inpanel .cell { background: var(--raised); }
  .clabel { font-size: 13px; color: var(--second); }
  .cval { font: 600 18px var(--f-value); color: var(--primary); }
  input.cval { height: 32px; width: 100%; padding: 0 10px; background: var(--raised); }
  .inpanel input.cval { background: var(--picked); }
  .cell select { background-color: var(--raised); }
  .cell input[type='range'] { width: 100%; accent-color: var(--accent); }
  .sent { cursor: pointer; transition: background 0.15s; }
  .sent:hover:not(:disabled) { background: var(--raised); }
  .sent:disabled { cursor: default; }
  .choices { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 8px; }
  .choice {
    display: flex; flex-direction: column; gap: 3px; min-width: 0; height: 60px; padding: 10px 12px; border-radius: 12px;
    background: var(--surface); text-align: left; transition: background 0.15s;
  }
  .choice:hover:not(.on) { background: var(--raised); }
  .choice.on { background: var(--accent-bg); }
  .ctopn { font: 600 13px var(--f-value); color: var(--second); }
  .cname2 { font: 600 15px var(--f-display); color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .choice.on .ctopn, .choice.on .cname2 { color: var(--accent); }
  .fns { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); gap: 6px; }
  .fn {
    height: 38px; padding: 0 12px; border-radius: 10px; background: var(--surface); text-align: left;
    font: 600 14px var(--f-display); color: var(--primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
    transition: background 0.15s;
  }
  .fn:hover:not(.on) { background: var(--raised); }
  .fn.on { background: var(--accent-bg); color: var(--accent); }
  .fn.rm { color: var(--second); }
  .fn.rm:hover { color: var(--error); }

  /* Modulators */
  .mods { flex: none; width: 280px; display: flex; flex-direction: column; gap: 8px; overflow-y: auto; }
  .mrow {
    display: flex; align-items: center; gap: 12px; min-height: 64px; padding: 8px 14px; border-radius: 12px;
    background: var(--surface); text-align: left; transition: background 0.15s;
  }
  .mrow:hover:not(.on) { background: var(--deep); }
  .mrow.on { box-shadow: inset 0 0 0 2px var(--primary); }
  .mtext { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 1px; }
  .mname { font-size: 16px; font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .msub { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .msub.moves { color: var(--quiet); }
  .mnote { margin: 4px 2px 0; font-size: 13px; line-height: 17px; color: var(--quiet); }
  .mthumb { flex: none; display: grid; place-items: center; width: 64px; color: var(--accent); }
  .mthumb :global(svg) { width: 64px; height: 24px; }
  .flat { flex: none; width: 60px; height: 2px; margin: 0 2px; border-radius: 1px; background: var(--faint); }
  .modpanel { flex: 1; min-width: 0; }
  .shapes { display: flex; flex-wrap: wrap; gap: 6px; }
  .shapes button {
    display: flex; align-items: center; gap: 7px; height: 32px; padding: 0 12px 0 10px; border-radius: 16px;
    background: var(--surface); font: 600 14px/1 var(--f-display); color: var(--primary); transition: background 0.15s;
  }
  .shapes button:hover:not(.on) { background: var(--raised); }
  .shapes button.on { background: var(--accent-bg); color: var(--accent); }
  .sthumb { display: grid; place-items: center; color: var(--second); }
  .shapes button.on .sthumb { color: var(--accent); }
  .sthumb :global(svg) { width: 30px; height: 12px; }
  .wavebox { border-radius: 12px; background: var(--bg); padding: 10px 12px 4px; }
  .trigs { display: flex; align-items: center; flex-wrap: wrap; gap: 6px 8px; }
  .slabel { font-size: 13px; color: var(--second); margin-right: 2px; }
  .tchip {
    display: inline-flex; align-items: center; gap: 2px; height: 30px; padding: 0 12px; border-radius: 15px;
    font: 600 14px var(--f-display); color: var(--primary); background: var(--surface); transition: background 0.15s;
  }
  .tchip em { margin-left: 6px; font: 500 12px var(--f-value); font-style: normal; color: var(--quiet); }
  .tchip:hover { background: var(--raised); }
  .tnone { font-size: 13px; color: var(--quiet); }

  @media (max-width: 1260px) {
    .big { gap: 8px; }
    .card { padding: 12px; height: 118px; }
    .cname { font-size: 17px; }
    .mods { width: 230px; }
    .usage:not(.full) { display: none; }
  }
</style>
