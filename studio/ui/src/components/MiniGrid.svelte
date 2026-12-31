<script lang="ts">
  // A stored preset's chain in miniature: the same grid and wires as the chain screen (lib/wires.ts), each block
  // a tag on its menu's tint (grey when off).
  import { menuInfo } from '../lib/menus';
  import { lanePaths } from '../lib/wires';
  import { SRC, plainEnds, viewOf } from '../lib/route';
  import { t } from '../lib/i18n.svelte';
  import type { PresetDetail } from '../lib/types';

  let { detail, names }: { detail: PresetDetail; names: (b: PresetDetail['blocks'][number]) => string } = $props();

  const PITCH = 48, BW = 42, BH = 28, X0 = 22, ROW = 46, Y1 = 22;
  const W = X0 + 6 * PITCH + 28;
  const stored = $derived(detail.route.rows === 3 ? 3 : 2);
  const placed = $derived(detail.blocks.filter((b) => b.cell >= 0 && b.cell < stored * 6));
  const ends = $derived(detail.route.ends ?? plainEnds(detail.route));
  // the blocks where the chain screen has them (lib/route.ts viewOf)
  const view = $derived(viewOf(detail.route, new Set(placed.map((b) => b.cell)), stored, ends[1].src === SRC.PREV));
  const rows = $derived(view.rows);
  const H = $derived(Y1 + (rows - 1) * ROW + 22);
  const YS = $derived([...Array(rows).keys()].map((r) => Y1 + r * ROW));
  const wires = $derived(lanePaths({ x0: X0, pitch: PITCH, ys: YS, bus: YS.slice(0, -1).map((y) => y + ROW / 2), inX: 6,
                                     outX: W - 12, pill: 3, ring: 3, r: 7, pad: 4 },
                                   ends, rows === 1));
  const cx = (cell: number) => X0 + ((view.place.get(cell) ?? cell) % 6) * PITCH + PITCH / 2;
  const cy = (cell: number) => YS[Math.floor((view.place.get(cell) ?? cell) / 6)] ?? Y1;
</script>

<div class="mini" style:width="{W}px" style:height="{H}px" role="img"
     aria-label={t('grid.mini_aria', { blocks: placed.map((b) => names(b)).join(', ') || t('grid.mini_empty') })}>
  <svg width={W} height={H} aria-hidden="true">
    {#each wires.paths as d, i (i)}<path {d} />{/each}
    {#each wires.marks.filter((m) => !m.loose) as m (`${m.row}/${m.out}`)}
      <circle cx={m.x} cy={m.y} r="3.5" class={m.pill ? 'end' : 'link'} />
    {/each}
    {#each wires.joints as j (j.which)}
      <rect x={j.x - 3.5} y={j.y - 3.5} width="7" height="7" transform="rotate(45 {j.x} {j.y})" class="joint" />
    {/each}
  </svg>
  {#each placed as b (b.slot)}
    {@const m = menuInfo(b.menu)}
    <span class="cell" class:off={!b.on} style:--c={m.color} style:--dark={m.dark} title="{names(b)}{b.on ? '' : t('grid.off_suffix')}"
          style:left="{cx(b.cell) - BW / 2}px" style:top="{cy(b.cell) - BH / 2}px">
      {m.tag}
    </span>
  {/each}
</div>
<style>
  .mini { position: relative; flex: none; }
  svg { position: absolute; inset: 0; }
  path { fill: none; stroke: var(--raised); stroke-width: 2; }
  .end { fill: var(--raised); }
  .link { fill: var(--sunk); stroke: var(--edge); stroke-width: 1.5; }
  .joint { fill: var(--sunk); stroke: var(--accent); stroke-width: 1.5; }
  .cell {
    position: absolute;
    width: 42px;
    height: 28px;
    display: grid;
    place-items: center;
    border-radius: 7px;
    background: var(--dark);
    color: var(--c);
    font: 700 11px/1 var(--f-display);
  }
  .cell.off { background: var(--surface); color: var(--mid); }
</style>
