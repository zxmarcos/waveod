<!-- Author: Matt Lalumiere -->
<!--
  A drawing of the pedal's screens in a theme's colours (480 x 272, the pedal's layout; "Try on the pedal" shows the
  real picture). Roles and menus by name, in the order themes_builtin.json gives them.
-->
<script lang="ts">
  import type { PedalTheme, ThemePalettes } from '../lib/types';

  let { theme, palettes, screen }: { theme: PedalTheme; palettes: ThemePalettes; screen: 'preset' | 'chain' | 'settings' } = $props();

  const c = $derived(Object.fromEntries(palettes.roles.map((r, i) => [r, theme.roles[i]])));
  const bright = (m: string) => theme.bright[palettes.menus.indexOf(m)];
  const dim = (m: string) => theme.dim[palettes.menus.indexOf(m)];
  /** the hue of position i, or `or` in a theme without them */
  const ink = (i: number, or: string) => (theme.ink[0] === '#000000' ? or : theme.ink[i % 6]);
  const edge = (i: number) => (theme.edge[0] === '#000000' ? 'none' : theme.edge[i % 6]);
  const ringed = $derived(theme.edge[0] !== '#000000');

  const BLOCKS: [string, string, string, boolean][] = [
    ['DYN', 'dyn', 'Gate', true], ['DYN', 'dyn', 'AC Boost', false], ['WAH', 'wah', 'Cry Wah', false],
    ['DRV', 'drv', 'Blues OD', true], ['AMP', 'amp', 'Brit 50', true], ['CAB', 'cab', 'Brit 4x12', true],
    ['EQ', 'eq', 'Guitar EQ', true], ['MOD', 'mod', 'Flanger', false], ['DLY', 'dly', 'Slapback', false],
    ['RVB', 'rvb', 'Room', true], ['VOL', 'vol', 'Volume', true],
  ];
  const PLACES = ['Love of God', 'Heavy Metal', 'Clean Room', 'Lead One'];
  const CARDS = [['Input', 'Guitar · 0 dB'], ['Tuner', '440 Hz'], ['USB audio', '6 in · 4 out'],
                 ['Pedals', '0-200'], ['Output EQ', 'Off'], ['Display', 'Brightness 60%']];
  const KNOBS = [['Gain', '29', 'DYN', 'dyn'], ['Gain', '20', 'DRV', 'drv'], ['Volume', '40', '', '']];
</script>

{#snippet text(x: number, y: number, s: string, fill: string, size = 13, weight = 600, anchor: 'start' | 'middle' | 'end' = 'start')}
  <text {x} {y} {fill} font-size={size} font-weight={weight} text-anchor={anchor}>{s}</text>
{/snippet}

{#snippet pill(x: number, y: number, w: number, h: number, fill: string, stroke = 'none')}
  <rect {x} {y} width={w} height={h} rx={Math.min(h / 2, 12)} {fill} {stroke} stroke-width="2" />
{/snippet}

{#snippet knobs(y: number)}
  {#each KNOBS as k, i (i)}
    {const x = $derived(12 + i * 154)}
    {@render pill(x, y, 148, 52, c.surface, edge(i))}
    {@render text(x + 10, y + 17, k[0], ink(i, c.second), 12)}
    {#if k[2]}{@render text(x + 138, y + 17, k[2], bright(k[3]), 12, 700, 'end')}{/if}
    {@render text(x + 10, y + 37, k[1], c.primary, 19)}
    <rect x={x + 10} y={y + 43} width="128" height="3" rx="1.5" fill={c.raised} />
    <rect x={x + 10} y={y + 43} width={40 + i * 14} height="3" rx="1.5" fill={k[3] ? bright(k[3]) : ink(i, c.accent)} />
  {/each}
{/snippet}

<svg viewBox="0 0 480 272" role="img" aria-label={screen}>
  <rect width="480" height="272" fill={c.bg} />

  {#if screen !== 'settings'}
    <circle cx="28" cy="21" r="16" fill={c.surface} />
    <path d="M21 16h14M21 21h14M21 26h14" stroke={c.primary} stroke-width="2" />
    {@render pill(50, 5, 84, 32, c.surface)}
    <circle cx="66" cy="21" r="6" fill="none" stroke={c.accent} stroke-width="2" />
    {@render text(80, 26, 'Presets', c.primary, 13)}
    {@render text(143, 26, '01A', c.accent, 14, 700)}
    {@render text(172, 26, 'Matribox II PRO', c.primary, 14)}
    {@render pill(322, 5, 106, 32, c.surface)}
    {@render text(334, 26, '120', c.primary, 13, 700)}
    {@render text(358, 26, 'BPM', c.second, 12)}
    {@render text(388, 26, 'Vol 40', c.primary, 12)}
    <circle cx="452" cy="21" r="16" fill={c.surface} />
    <rect x="445" y="14" width="14" height="14" rx="2" fill="none" stroke={c.primary} stroke-width="2" />
    <!-- meters -->
    <rect x="12" y="41" width="456" height="3" fill={c.surface} />
    <rect x="12" y="41" width="96" height="3" fill={c.tuned} />
    <rect x="108" y="41" width="26" height="3" fill={c.warn} />
    <rect x="134" y="41" width="9" height="3" fill={c.clip} />
  {/if}

  {#if screen === 'preset'}
    {#each BLOCKS as b, i (i)}
      {const x = $derived(12 + i * 41.6)}
      {@render pill(x, 50, 37, 25, b[3] ? dim(b[1]) : c.sunk)}
      {@render text(x + 18.5, 67, b[0], b[3] ? bright(b[1]) : c.quiet, 12, 700, 'middle')}
    {/each}
    {@render text(14, 150, '01A', c.accent, 74, 700)}
    {@render text(132, 130, 'Matribox II PRO', c.primary, 32, 700)}
    {@render text(134, 150, 'Brit 50 · Brit 4x12', c.second, 12)}
    {#each PLACES as p, i (i)}
      {const x = $derived(12 + i * 115)}
      {@render pill(x, 175, 110, 31, i === 0 ? c.accent_bg : c.surface, ringed ? (i === 0 ? ink(0, c.accent) : edge(i)) : 'none')}
      {@render text(x + 9, 195, 'ABCD'[i], ink(i, i === 0 ? c.accent : c.second), 15, 700)}
      {@render text(x + 25, 195, p, i === 0 ? c.primary : c.second, 11)}
    {/each}
    {@render knobs(212)}
  {:else if screen === 'chain'}
    {@render pill(12, 58, 27, 20, c.surface)}
    {@render text(25.5, 72, 'IN', c.second, 11, 700, 'middle')}
    <path d="M39 68H460V92H20V116H442" fill="none" stroke={c.edge} stroke-width="2" />
    {@render pill(440, 106, 36, 20, c.surface)}
    {@render text(458, 120, 'OUT', c.second, 11, 700, 'middle')}
    {#each BLOCKS as b, i (i)}
      {const x = $derived(46 + (i % 6) * 66)}
      {const y = $derived(i < 6 ? 48 : 96)}
      {@render pill(x, y, 58, 40, b[3] ? dim(b[1]) : c.sunk, i === 0 ? bright(b[1]) : 'none')}
      {@render text(x + 6, y + 17, b[0], b[3] ? bright(b[1]) : c.quiet, 13, 700)}
      {@render text(x + 6, y + 32, b[2].slice(0, 8), b[3] ? c.primary : c.quiet, 11)}
    {/each}
    <rect x="376" y="96" width="58" height="40" rx="10" fill="none" stroke={c.edge} stroke-dasharray="4 3" />
    {@render text(405, 122, '+', c.second, 16, 600, 'middle')}
    {@render pill(12, 146, 60, 32, bright('dyn'))}
    {@render text(42, 167, 'On', c.on_fill, 14, 700, 'middle')}
    {@render pill(80, 146, 88, 32, c.surface)}
    <circle cx="96" cy="162" r="4" fill={bright('dyn')} />
    {@render text(106, 167, 'Gate 1  ›', c.primary, 13)}
    {@render text(314, 167, '1 of 11', c.second, 12)}
    {@render pill(352, 146, 62, 32, c.picked)}
    {@render text(383, 167, 'Levels', c.primary, 13, 600, 'middle')}
    {@render pill(420, 146, 48, 32, c.accent)}
    {@render text(444, 167, 'Edit', c.bg, 13, 700, 'middle')}
    {@render knobs(212)}
  {:else}
    <circle cx="28" cy="22" r="16" fill={c.surface} />
    <path d="M32 15l-7 7 7 7" fill="none" stroke={c.primary} stroke-width="2" />
    {@render text(54, 19, 'Settings', c.primary, 16, 700)}
    {@render text(54, 34, '1 of 2 · push MENU for more', c.second, 12)}
    {@render pill(347, 6, 121, 30, c.surface)}
    {@render pill(350, 9, 58, 24, c.picked)}
    {@render text(379, 26, 'Page 1', c.primary, 12, 700, 'middle')}
    {@render text(438, 26, 'Page 2', c.second, 12, 600, 'middle')}
    {#each CARDS as k, i (i)}
      {const x = $derived(12 + (i % 3) * 154)}
      {const y = $derived(46 + Math.floor(i / 3) * 82)}
      {@render pill(x, y, 148, 76, c.surface, edge(i))}
      <rect x={x + 10} y={y + 30} width="16" height="14" rx="3" fill="none" stroke={ink(i, c.accent)} stroke-width="2" />
      {@render text(x + 36, y + 36, k[0], c.primary, 15, 700)}
      {@render text(x + 36, y + 56, k[1], c.second, 11)}
    {/each}
    {@render knobs(212)}
  {/if}
</svg>

<style>
  svg { width: 100%; height: auto; display: block; border-radius: 10px; font-family: var(--f-display); }
</style>
