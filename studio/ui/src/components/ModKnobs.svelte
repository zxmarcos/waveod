<!--
  A modulator's settings as the grid's knobs (Knob.svelte), the ones its type uses, in the pedal's order:
    LFO        Sincronia (LIVRE or a division: a list), Velocidade, Fase inicial
    ENVELOPE   Sensibilidade, Ataque, Retorno
    SEQUÊNCIA  Sincronia, Velocidade, Passos, Deslize
    ADSR       Modo (a list), Ataque, its Curva, Decaimento, its Curva, Sustentação, Duração (ONE SHOT), Retorno, its
               Curva, Redisparo (a list), Nível da palhetada (PALHETADA mode: picks over it play it)
  Velocidade, Ataque and Retorno turn on a log scale (0,05..20 Hz, 1..2000 / 10..5000 ms, an ADSR's times 0..10 s: a
  linear one would spend the knob on the slow end). While synced, Velocidade shows the rate the division gives at the preset's tempo, dimmed;
  turning it frees the rate from there. Double click = the pedal's starting value (modDefault); on the value, one typed
  in (Hz, ms, or seconds with an "s"), not the log knob's position.
-->
<script lang="ts">
  import Knob from './Knob.svelte';
  import * as C from '../lib/controls';
  import * as W from '../lib/modwave';
  import { num, t } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import type { ModSettings, Param } from '../lib/types';

  let { m, bpm }: { m: ModSettings; bpm: number } = $props();

  const D = C.modDefault('lfo');
  const A = C.modDefault('adsr');
  const LOG = 1000;                   // a log knob's positions
  const clamp = (v: number, a: number, b: number) => Math.max(a, Math.min(b, v));
  /** an ADSR time 0..10 s on a log knob (the position of ms + 1 in 1..10001, so 0 ms is its left end) */
  const tpos = (v: number) => pos(v + 1, 1, C.ADSR_MS + 1);
  const tval = (u: number) => clamp(val(u, 1, C.ADSR_MS + 1) - 1, 0, C.ADSR_MS);

  function param(name: string, value: number, min: number, max: number, step: number, def: number, text: string,
                 options: string[] = []): Param {
    return { k: 0, knob: 0, synced: false, scene: false, min, max, step, default: def, value, name, text, options };
  }
  /** a log knob: the position of v in lo..hi, and back */
  const pos = (v: number, lo: number, hi: number) => (LOG * Math.log(clamp(v, lo, hi) / lo)) / Math.log(hi / lo);
  const val = (u: number, lo: number, hi: number) => lo * Math.pow(hi / lo, clamp(u, 0, LOG) / LOG);

  const hz = (v: number) => `${num(v, v < 10 ? 2 : 1)} Hz`;
  const ms = (v: number) => (v >= 1000 ? `${num(v / 1000, 2)} s` : `${Math.round(v)} ms`);
  /** a rate in Hz as the pedal keeps it: hundredths */
  const rate = (v: number) => Math.round(clamp(v, 0.05, 20) * 100) / 100;
  const synced = $derived(m.sync > 0);
  /** a time typed in: ms, or seconds with an "s" after it */
  const msTyped = (n: number, unit: string) => (unit === 's' ? n * 1000 : n);

  const knobs = $derived.by(() => {
    const out: { p: Param; set: (v: number) => void; reset: () => void; dim?: boolean;
                 typed?: { text: string; set: (n: number, unit: string) => void } }[] = [];
    const sync = () => out.push({
      p: param(t('mod.knob_sync'), m.sync, 0, C.DIVISION_COUNT - 1, 1, 0, C.divisions()[m.sync] ?? '?', C.divisions()),
      set: (v) => (m.sync = Math.round(clamp(v, 0, C.DIVISION_COUNT - 1))), reset: () => (m.sync = 0),
    });
    const speed = () => {
      const now = synced ? 1 / W.period(m, bpm) : m.rate;
      out.push({
        p: param(t('mod.knob_rate'), pos(now, 0.05, 20), 0, LOG, 1, pos(D.rate, 0.05, 20), hz(now)),
        set: (u) => { m.rate = rate(val(u, 0.05, 20)); m.sync = 0; },
        reset: () => { m.rate = D.rate; m.sync = 0; },
        typed: { text: String(rate(now)), set: (n) => { m.rate = rate(n); m.sync = 0; } },
        dim: synced,
      });
    };
    if (m.type === 'lfo') {
      sync();
      speed();
      out.push({ p: param(t('mod.knob_phase'), m.phase, 0, 95, 1, 0, `${m.phase}%`),
                 set: (v) => (m.phase = Math.round(clamp(v, 0, 95))), reset: () => (m.phase = 0) });
    } else if (m.type === 'env') {
      out.push(
        { p: param(t('mod.knob_sens'), m.sens, -20, 40, 1, D.sens, `${m.sens > 0 ? '+' : ''}${m.sens} dB`),
          set: (v) => (m.sens = Math.round(clamp(v, -20, 40))), reset: () => (m.sens = D.sens) },
        { p: param(t('mod.knob_attack'), pos(m.attack, 1, 2000), 0, LOG, 1, pos(D.attack, 1, 2000), ms(m.attack)),
          set: (u) => (m.attack = Math.round(val(u, 1, 2000))), reset: () => (m.attack = D.attack),
          typed: { text: String(m.attack), set: (n, unit) => (m.attack = Math.round(clamp(msTyped(n, unit), 1, 2000))) } },
        { p: param(t('mod.knob_release'), pos(m.release, 10, 5000), 0, LOG, 1, pos(D.release, 10, 5000), ms(m.release)),
          set: (u) => (m.release = Math.round(val(u, 10, 5000))), reset: () => (m.release = D.release),
          typed: { text: String(m.release), set: (n, unit) => (m.release = Math.round(clamp(msTyped(n, unit), 10, 5000))) } },
      );
    } else if (m.type === 'seq') {
      sync();
      speed();
      out.push(
        { p: param(t('mod.knob_steps'), m.steps, 1, C.MOD_STEPS, 1, D.steps, `${m.steps}`),
          set: (v) => (m.steps = Math.round(clamp(v, 1, C.MOD_STEPS))), reset: () => (m.steps = D.steps) },
        { p: param(t('mod.knob_glide'), m.glide, 0, 100, 1, 0, `${m.glide}%`),
          set: (v) => (m.glide = Math.round(clamp(v, 0, 100))), reset: () => (m.glide = 0) },
      );
    } else if (m.type === 'adsr') {
      // Pick (protocol 25) only for a pedal that plays it, or when it is already set
      const modes = C.MOD_TRIGS.filter((x) => x.id !== 'pick' || studio.canPick || C.adsrOf(m).trig === 'pick');
      const a = C.adsrOf(m), trigs = modes.map((x) => x.label);
      const time = (name: string, key: 'attack' | 'decay' | 'hold' | 'release', v: number) => out.push({
        p: param(name, tpos(v), 0, LOG, 1, tpos(A[key] ?? 0), ms(v)),
        set: (u) => (m[key] = Math.round(tval(u))), reset: () => (m[key] = A[key] ?? 0),
        typed: { text: String(Math.round(v)), set: (n, unit) => (m[key] = Math.round(clamp(msTyped(n, unit), 0, C.ADSR_MS))) },
      });
      const curve = (name: string, i: number) => out.push({
        p: param(name, a.curve[i], -100, 100, 5, 0, a.curve[i] ? `${a.curve[i] > 0 ? '+' : ''}${a.curve[i]}` : t('mod.curve_straight')),
        set: (v) => { const c = C.adsrOf(m).curve; c[i] = Math.round(clamp(v, -100, 100) / 5) * 5; m.curve = c; },
        reset: () => { const c = C.adsrOf(m).curve; c[i] = 0; m.curve = c; },
      });
      out.push({
        p: param(t('mod.knob_trig'), Math.max(0, modes.findIndex((x) => x.id === a.trig)), 0, modes.length - 1, 1, 0,
                 modes.find((x) => x.id === a.trig)?.label ?? '?', trigs),
        set: (v) => (m.trig = modes[Math.round(clamp(v, 0, modes.length - 1))].id), reset: () => (m.trig = 'hold'),
      });
      time(t('mod.knob_attack'), 'attack', a.attack);
      curve(t('mod.knob_curve_a'), 0);
      time(t('mod.knob_decay'), 'decay', a.decay);
      curve(t('mod.knob_curve_d'), 1);
      out.push({ p: param(t('mod.knob_sustain'), a.sustain, 0, 100, 1, A.sustain ?? 60, `${a.sustain}%`),
                 set: (v) => (m.sustain = Math.round(clamp(v, 0, 100))), reset: () => (m.sustain = A.sustain ?? 60) });
      if (a.trig === 'pick') {
        const th = C.pickOf(m).thresh;
        out.push({ p: param(t('mod.knob_pick'), th, C.MOD_DB_MIN, 0, 1, -40, `${th} dB`),
                   set: (v) => (m.thresh = Math.round(clamp(v, C.MOD_DB_MIN, 0))), reset: () => (m.thresh = -40) });
      }
      if (a.trig === 'shot' || a.trig === 'pick') time(t('mod.knob_hold'), 'hold', a.hold);
      time(t('mod.knob_release'), 'release', a.release);
      curve(t('mod.knob_curve_r'), 2);
      const retrigs = [t('mod.retrig_here'), t('mod.retrig_zero')];
      out.push({ p: param(t('mod.knob_retrig'), a.retrig ? 1 : 0, 0, 1, 1, 0, retrigs[a.retrig ? 1 : 0], retrigs),
                 set: (v) => (m.retrig = v >= 0.5 ? 1 : 0), reset: () => (m.retrig = 0) });
    }
    return out;
  });
</script>

{#if knobs.length}
  <div class="knobs">
    {#each knobs as k, i (i)}
      <div class={['slot', { dim: k.dim }]} title={k.dim ? t('mod.synced_title') : undefined}>
        <Knob param={k.p} color={k.dim ? 'var(--dim)' : 'var(--accent)'} onchange={k.set} onreset={k.reset} onhold={() => {}}
              typed={k.typed} />
      </div>
    {/each}
  </div>
{/if}

<style>
  .knobs { display: flex; flex-wrap: wrap; gap: 10px; }
  .slot { display: flex; flex: 1 1 0; min-width: 106px; max-width: 190px; }
  .slot :global(.knob) { flex: 1; max-width: none; }
  /* nine cards in a row are narrow: a list's value ("While held") smaller so it is not cut */
  .slot :global(.listed) { font-size: 14px; padding: 0 8px; }
  .slot.dim :global(.text) { color: var(--quiet); }
</style>
