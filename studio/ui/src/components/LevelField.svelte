<script lang="ts">
  import Icon from './Icon.svelte';
  import type { IconName } from '../lib/menus';

  /*
    A whole number in the preset bar (the preset's BPM and volume): drag up or down, scroll, the arrow keys (Shift:
    ten at a time), or a double click (Enter) to type it. The thin bar under the value is where it sits in its range,
    as the pedal's parameter cells show it. `dim`: shown but not what plays now (the preset's BPM under the global
    tempo), with `tag` next to the icon. The icon is the pedal's top bar's; `label` names it for a screen reader.
  */
  let { icon, label, value, min, max, title, tag = '', dim = false, disabled = false, onchange }: {
    icon: IconName;
    label: string;
    value: number | null;
    min: number;
    max: number;
    title: string;
    tag?: string;
    dim?: boolean;
    disabled?: boolean;
    onchange: (v: number) => void;
  } = $props();

  const PX = 3;                             // pixels a step when dragging (Shift: 4 times finer)
  const frac = $derived(value === null ? 0 : Math.min(1, Math.max(0, (value - min) / (max - min))));
  let held = $state(false);
  let typing = $state(false);
  let typed = $state('');
  let startY = 0, startV = 0;

  function set(v: number) {
    if (!disabled && value !== null) onchange(Math.min(max, Math.max(min, Math.round(v))));
  }
  function down(e: PointerEvent) {
    if (e.button !== 0 || disabled || value === null || typing) return;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    startY = e.clientY;
    startV = value;
    held = true;
  }
  function move(e: PointerEvent) {
    if (held) set(startV + (startY - e.clientY) / (e.shiftKey ? PX * 4 : PX));
  }
  function up(e: PointerEvent) {
    if (!held) return;
    (e.currentTarget as Element).releasePointerCapture(e.pointerId);
    held = false;
  }
  function wheel(e: WheelEvent) {
    if (disabled || value === null) return;
    e.preventDefault();
    set(value + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 10 : 1));
  }
  function key(e: KeyboardEvent) {
    if (value === null) return;
    const d = e.key === 'ArrowUp' || e.key === 'ArrowRight' ? 1 : e.key === 'ArrowDown' || e.key === 'ArrowLeft' ? -1 : 0;
    if (d) {
      e.preventDefault();
      set(value + d * (e.shiftKey ? 10 : 1));
    } else if (e.key === 'PageUp' || e.key === 'PageDown') {
      e.preventDefault();
      set(value + (e.key === 'PageUp' ? 10 : -10));
    } else if (e.key === 'Home' || e.key === 'End') {
      e.preventDefault();
      set(e.key === 'Home' ? min : max);
    } else if (e.key === 'Enter') {
      e.preventDefault();
      edit();
    }
  }
  function edit() {
    if (disabled || value === null) return;
    typed = String(value);
    typing = true;
  }
  function take(node: HTMLInputElement) { node.focus(); node.select(); }
  function commit() {
    if (!typing) return;
    typing = false;
    const v = Number(typed.trim().replace(',', '.'));
    if (typed.trim() && Number.isFinite(v)) set(v);
  }
  function typeKey(e: KeyboardEvent) {
    if (e.key === 'Enter') { e.preventDefault(); commit(); }
    else if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); typing = false; }
  }
</script>

<div class="field" class:held class:dim class:disabled {title}>
  <span class="label"><Icon name={icon} size={16} stroke={2} />{#if tag}<i>{tag}</i>{/if}</span>
  {#if typing}
    <input class="value" inputmode="numeric" bind:value={typed} use:take onkeydown={typeKey} onblur={commit}
           aria-label={label} />
  {:else}
    <div class="value" role="slider" tabindex={disabled ? -1 : 0} aria-label={label} aria-disabled={disabled}
         aria-valuemin={min} aria-valuemax={max} aria-valuenow={value ?? undefined}
         onpointerdown={down} onpointermove={move} onpointerup={up} onpointercancel={up}
         ondblclick={edit} onwheel={wheel} onkeydown={key}>{value ?? '--'}</div>
  {/if}
  <span class="track"><span style:width="{frac * 100}%"></span></span>
</div>

<style>
  /* a pill: the label, then the value; the thin bar along its foot is where the value sits in its range */
  .field {
    position: relative;
    display: flex;
    align-items: center;
    gap: 6px;
    height: 32px;
    padding: 0 14px;
    border-radius: 16px;
    background: var(--surface);
    transition: background 0.15s;
  }
  .field:hover:not(.disabled), .field.held { background: var(--raised); }
  .label { font: 500 15px/1 var(--f-display); color: var(--second); white-space: nowrap; display: flex; align-items: center; }
  .label i { margin-left: 5px; font-style: normal; font-size: 12px; color: var(--quiet); }
  .value {
    min-width: 2ch;
    font: 600 15px/20px var(--f-display);
    color: var(--primary);
    cursor: ns-resize;
    touch-action: none;
    border-radius: 4px;
    outline: none;
  }
  .value:focus-visible { box-shadow: 0 0 0 2px var(--accent); }
  input.value {
    width: 4ch;
    padding: 0 3px;
    background: var(--bg);
    border: 0;
    box-shadow: inset 0 0 0 1.5px var(--accent);
    cursor: text;
    user-select: text;
  }
  .held .value { color: var(--accent); }
  .dim .value { color: var(--quiet); }
  .disabled .value { color: var(--faint); cursor: default; }
  .track {
    position: absolute;
    left: 14px;
    right: 14px;
    bottom: 3px;
    height: 2px;
    border-radius: 1px;
    background: var(--raised);
    overflow: hidden;
  }
  .field:hover .track, .held .track { background: var(--picked); }
  .track span { display: block; height: 100%; background: var(--second); }
  .held .track span { background: var(--accent); }
  .dim .track span, .disabled .track span { background: var(--faint); }
</style>