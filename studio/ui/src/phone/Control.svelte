<script lang="ts">
  // One value, turned as a knob or dragged as a slider (the player's choice, in Settings).
  import { t } from '../lib/i18n.svelte';
  import { remote } from './store.svelte';
  import { grab, type Drag } from './grab';

  let { label, value, min, max, step = 1, text, change, changed = false, saved, revert }:
    { label: string; value: number; min: number; max: number; step?: number; text: string; change: (v: number) => void;
      /** not as the stored preset has it; `saved` is what that has, and `revert` puts it back */
      changed?: boolean; saved?: string; revert?: () => void } = $props();

  const fraction = $derived(text !== '–' && max > min ? (value - min) / (max - min) : 0);   // – = not known
  const snap = (v: number) => Math.min(max, Math.max(min, Math.round((v - min) / step) * step + min));
  function to(v: number) {
    const next = Number(snap(v).toFixed(4));
    if (next !== value) change(next);
  }

  // taken hold of (grab.ts), it moves from where it is: a knob's whole range is 220 px of travel, up or right for more;
  // a slider follows the finger along its own width
  let from = 0;
  const drag: Drag = {
    start: () => (from = value),
    move: (right, up, node) => {
      const travel = remote.style === 'knobs' ? (right + up) / 220 : right / node.clientWidth;
      to(from + travel * (max - min));
    },
  };
  function key(e: KeyboardEvent) {
    const by = e.key === 'ArrowUp' || e.key === 'ArrowRight' ? 1 : e.key === 'ArrowDown' || e.key === 'ArrowLeft' ? -1 : 0;
    if (by) { e.preventDefault(); to(value + by * step); }
  }

  // the arc: 270 degrees, open at the bottom
  const arc = (f: number) => {
    const point = (a: number) => `${32 + 26 * Math.cos(a)} ${32 + 26 * Math.sin(a)}`;
    const start = 0.75 * Math.PI, sweep = 1.5 * Math.PI * f;
    return `M ${point(start)} A 26 26 0 ${sweep > Math.PI ? 1 : 0} 1 ${point(start + sweep)}`;
  };
</script>

<div class={['control', remote.style, { changed }]}>
  <div class="grip" role="slider" tabindex="0" aria-label={label} aria-valuemin={min} aria-valuemax={max}
       aria-valuenow={value} aria-valuetext={text} onkeydown={key} {@attach grab(() => drag)}>
    {#if remote.style === 'knobs'}
      <svg viewBox="0 0 64 64" aria-hidden="true">
        <path class="track" d={arc(1)} />
        {#if fraction > 0}<path class="fill" d={arc(fraction)} />{/if}
      </svg>
      <output class={{ long: text.length > 4 }}>{text}</output>
      <span>{label}</span>
    {:else}
      <span>{label}</span><output>{text}</output>
      <div class="bar"><div class="level" style:width="{fraction * 100}%"></div></div>
    {/if}
  </div>
  {#if changed && saved !== undefined}
    {#if revert}
      <button onclick={revert}>↺ {saved}</button>
    {:else}
      <small>{t('phone.saved_value', { value: saved })}</small>
    {/if}
  {/if}
</div>

<style>
  .control { display: flex; flex-direction: column; align-items: center; border-radius: var(--r-md); border: 1px solid transparent; }
  .control.changed { border-color: var(--accent); background: var(--picked); }
  .control.sliders { width: 100%; min-width: 180px; flex: 1 1 200px; align-items: stretch; }
  .grip {
    touch-action: pan-y; cursor: ns-resize; border-radius: var(--r-md);
    -webkit-user-select: none; user-select: none; -webkit-touch-callout: none;
  }
  .grip:global(.held) { background: var(--raised); outline: 2px solid var(--accent); }
  .knobs .grip { position: relative; width: 76px; display: flex; flex-direction: column; align-items: center; }
  svg { width: 68px; height: 68px; }
  path { fill: none; stroke-width: 6; stroke-linecap: round; }
  .track { stroke: var(--raised); }
  .fill { stroke: var(--knob, var(--accent)); }
  .knobs output { position: absolute; top: 24px; max-width: 46px; overflow: hidden; white-space: nowrap; font-size: 15px; }
  .knobs output.long { top: 26px; font-size: 11px; }
  .knobs .grip > span {
    max-width: 100%; overflow: hidden; white-space: nowrap; text-overflow: ellipsis; color: var(--second); font-size: 14px;
  }
  .sliders .grip { display: grid; grid-template-columns: 1fr auto; padding: 4px 8px; cursor: ew-resize; }
  .sliders output { color: var(--knob, var(--accent)); }
  .bar { grid-column: 1 / -1; height: 10px; margin: 10px 0; border-radius: 5px; background: var(--raised); overflow: hidden; }
  .level { height: 100%; background: var(--knob, var(--accent)); }
  output { font-variant-numeric: tabular-nums; }
  button {
    font: inherit; font-size: 14px; min-height: 32px; margin: 2px; color: var(--primary); background: var(--surface);
    border: 1px solid var(--accent); border-radius: var(--r-sm); cursor: pointer; touch-action: manipulation;
  }
  small { color: var(--second); font-size: 12px; }
</style>
