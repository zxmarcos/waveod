<script lang="ts">
  // The chain as the pedal lays it out: rows of 6 cells (src/model/route.h), 2 of them, or 3 with the third row
  // on. It shows the blocks and one empty place per path (lib/route.ts viewOf): in series the blocks stand close
  // together and row 2 only shows once row 1 is full; one row, and two where the window has the height, have taller
  // tiles that say more; with paths of their own
  // the other empty places show while something is dragged. Series runs row 1 then row 2; parallel splits row 1 at `split` into lane A (up to `merge`) and lane B (the
  // whole row 2); dual L/R sends lane A to the left output and row 2 to the right one. With lanes (protocol 18)
  // each row may also have a source and a destination of its own: the marks at the rows' ends (lib/wires.ts
  // lanePaths) say what they are and take a click to change them.
  import Icon from './Icon.svelte';
  import BlockMenu from './BlockMenu.svelte';
  import { gearOf } from '../lib/gear';
  import { menuInfo } from '../lib/menus';
  import { lanePaths, type EndMark, type JointName } from '../lib/wires';
  import { studio } from '../lib/store.svelte';
  import { sceneDiff } from '../lib/scenes';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import type { Block } from '../lib/types';
  import { DST, RIN, ROUT, SRC, laneCells, laneOf, plainEnds, routeInsert, type RouteShape, type RowEnd } from '../lib/route';

  // a cell is PITCH wide; the block in it a BW x BH tile, its menu, icon and name inside (no label under it)
  const PITCH6 = 152, X0 = 80;
  const XEND = X0 + 6 * PITCH6;
  const IN_X = 36, OUT_X = XEND + 44, PILL_W = 48, PILL_H = 28, RING = 8;
  const W = OUT_X + PILL_W / 2 + 20;            // room for a wire turning round the outputs (lib/wires.ts)
  const ROUTING = 56;                           // the routing row above the stage, and the gap under it
  const MODES: MsgKey[] = ['preset.route_series', 'preset.route_parallel', 'preset.route_dual'];

  let room = $state({ w: 0, h: 0 });            // what the stage has on the screen
  const rig = $derived(studio.rig);
  const diff = $derived(sceneDiff(rig));          // what changes from scene to scene (protocol 24)
  const lanes = $derived(rig?.lanes ?? null);
  const stored = $derived<RouteShape>(studio.shape ?? { mode: 0, split: 1, merge: 4 });
  const rows = $derived(lanes?.rows === 3 ? 3 : 2);
  // three rows stand closer, so that the stage keeps its size on the screen
  const view = $derived(studio.view);
  const one = $derived(view.rows === 1);          // its places share the width of six
  const PITCH = $derived(one ? Math.min(2 * PITCH6, (6 * PITCH6) / view.place.size) : PITCH6);
  // two rows: tall tiles as long as they do not make the stage smaller by more than a tenth
  const TALL2 = 348;
  const tall = $derived(one || (view.rows === 2 && (room.h - ROUTING) / TALL2 >= 0.9 * Math.min((room.w - 24) / W, 1.3)));
  const BW = $derived(PITCH - 24), BH = $derived(one ? 124 : tall ? 108 : 80);
  const YS = $derived(one ? [94, 224] : rows === 3 ? [72, 210, 348] : tall ? [86, 266] : [72, 224]);
  const BUSES = $derived(rows === 3 ? [141, 279] : [tall ? 176 : 148]);
  const H = $derived([188, tall ? TALL2 : 292, 416][view.rows - 1]);

  // ---------------------------------------------------------------- the joints dragged along the rows
  // The mode's split moves between the columns 0 .. merge - 1 (parallel) or 0 .. 5 (dual L/R), its merge between
  // split + 1 .. 6 (src/model/route.c route_split_range / route_merge_range), both on row 1. The third row's hang
  // on row 1 or row 2, before any column; the pedal refuses a place that would make a loop. The wires follow while
  // dragging and the pedal gets the new place on release (the blocks keep their cells, their lanes follow).
  let drag = $state<{ which: JointName; col: number; row: number; x0: number; y0: number; moved: boolean } | null>(null);
  const third = (which: JointName) => which === 'split3' || which === 'merge3';
  const isSplit = (which: JointName) => which === 'split' || which === 'split3';

  const baseEnds = $derived<RowEnd[]>(
    lanes ? lanes.row.slice(0, rows).map((e) => ({ src: e.src, srow: e.srow, scol: e.scol, dst: e.dst, drow: e.drow,
                                                    dcol: e.dcol, pan: e.out.pan }))
          : plainEnds(stored));
  const ends = $derived.by(() => {
    if (!drag) return baseEnds;
    const e = baseEnds.map((x) => ({ ...x }));
    const mine = e[third(drag.which) ? 2 : 1];
    if (isSplit(drag.which)) { mine.srow = drag.row; mine.scol = drag.col; }
    else { mine.drow = drag.row; mine.dcol = drag.col; }
    return e;
  });
  /** where a joint is now (row, column) */
  function placeOf(which: JointName) {
    const e = baseEnds[third(which) ? 2 : 1];
    return isSplit(which) ? { row: e.srow, col: e.scol } : { row: e.drow, col: e.dcol };
  }
  function range(which: JointName): [number, number] {
    const e = baseEnds[1];
    if (which === 'split') return [0, e.dst === DST.MERGE ? e.dcol - 1 : 5];
    if (which === 'merge') return [e.src === SRC.SPLIT ? e.scol + 1 : 1, 6];
    return [0, 6];
  }
  function pointAt(e: PointerEvent, which: JointName) {
    const r = stage!.getBoundingClientRect();
    const [lo, hi] = range(which);
    const col = Math.max(lo, Math.min(hi, Math.round(((e.clientX - r.left) / scale - X0) / PITCH)));
    const y = (e.clientY - r.top) / scale;
    return { col, row: third(which) && y > (YS[0] + YS[1]) / 2 ? 1 : 0 };
  }
  function jointDown(e: PointerEvent, which: JointName) {
    if (e.button !== 0) return;
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    drag = { which, ...placeOf(which), x0: e.clientX, y0: e.clientY, moved: false };
  }
  function jointMove(e: PointerEvent) {
    if (!drag) return;
    if (Math.abs(e.clientX - drag.x0) > 4 || Math.abs(e.clientY - drag.y0) > 4) drag.moved = true;
    if (drag.moved) Object.assign(drag, pointAt(e, drag.which));
  }
  function jointUp() {
    const d = drag;
    drag = null;
    if (d?.moved) void place(d.which, d.col, d.row);
  }
  function place(which: JointName, col: number, row: number) {
    const [lo, hi] = range(which), now = placeOf(which);
    const c = Math.max(lo, Math.min(hi, col)), r = third(which) ? Math.max(0, Math.min(1, row)) : 0;
    if (c === now.col && r === now.row) return;
    if (which === 'split') return studio.route(stored.mode, c, stored.merge);
    if (which === 'merge') return studio.route(stored.mode, stored.split, c);
    return isSplit(which) ? studio.rowEnd(2, false, RIN.SPLIT, r, c) : studio.rowEnd(2, true, ROUT.MERGE, r, c);
  }
  function jointKey(e: KeyboardEvent, which: JointName) {
    const dx = e.key === 'ArrowLeft' ? -1 : e.key === 'ArrowRight' ? 1 : 0;
    const dy = !third(which) ? 0 : e.key === 'ArrowUp' ? -1 : e.key === 'ArrowDown' ? 1 : 0;
    if (!dx && !dy) return;
    e.preventDefault();
    const now = placeOf(which);
    void place(which, now.col + dx, now.row + dy);
  }
  const JOINT_TEXT = {
    split: ['grid.split', 'grid.split_title'], merge: ['grid.merge', 'grid.merge_title'],
    split3: ['grid.split3', 'grid.split3_title'], merge3: ['grid.merge3', 'grid.merge3_title'],
  } as const;
  // ---------------------------------------------------------------- the context menu (BlockMenu.svelte)
  // A right click (or the menu key) on a block or an empty cell selects it and opens the menu there; when it closes
  // the focus goes back to what opened it, unless the user has gone on to another control.
  let ctxMenu = $state<{ x: number; y: number; slot: number; cell: number; from: HTMLElement } | null>(null);
  function openMenu(e: MouseEvent, slot: number, cell: number) {
    e.preventDefault();
    const from = e.currentTarget as HTMLElement;
    let { clientX: x, clientY: y } = e;
    if (!x && !y) {                                 // from the keyboard: at the element
      const r = from.getBoundingClientRect();
      x = r.left + r.width / 2;
      y = r.top + r.height / 2;
    }
    ctxMenu = { x, y, slot, cell, from };
    void studio.select(slot >= 0 ? { kind: 'block', slot } : { kind: 'cell', cell });
  }
  function closeMenu() {
    const from = ctxMenu?.from;
    ctxMenu = null;
    requestAnimationFrame(() => {
      const a = document.activeElement;
      if (from?.isConnected && (!a || a === document.body)) from.focus();
    });
  }
  // ---------------------------------------------------------------- inserting into a gap
  // While a block is dragged, the gaps between the cells (and before / after a row) take it too: it goes there and
  // the blocks of its lane move along (lib/route.ts routeInsert, the pedal's chain screen). The grid shows the
  // result while the pointer is on a gap; at a diamond the side of it picks the lane.
  const GAP_W = 44;
  let dragSlot = $state(-1);
  let gap = $state<{ row: number; g: number; lane: number; at: number } | null>(null);
  const plan = $derived(gap && dragSlot >= 0 && rig ? routeInsert(stored, rig.blocks, dragSlot, gap.lane, gap.at) : null);
  const preview = $derived(plan?.kind === 'ok' ? plan.cells : null);
  /** a tall tile, under the block's name: the real gear of an amp or a cab, else the group the browser has it in,
   *  unless that only says the name again */
  const infoOf = (b: Block) => gearOf(b.id) || [b.type, menuInfo(b.menu).name].find((s) => s.length > 1 && s !== b.name) || '';
  const cellOf = (b: Block) => preview?.get(b.slot) ?? b.cell;

  function gapTarget(row: number, g: number, left: boolean) {
    if (view.packed) {                              // closed up: after the block before the gap, whatever lies between
      const k = Math.min(row * 6 + g, view.place.size - view.add.length);
      return { lane: 0, at: k ? [...view.place.keys()][k - 1] + 1 : 0 };
    }
    const cl = g > 0 ? row * 6 + g - 1 : -1, cr = g < 6 ? row * 6 + g : -1;
    const ll = cl >= 0 ? laneOf(stored, cl) : -1, lr = cr >= 0 ? laneOf(stored, cr) : -1;
    if (cl >= 0 && (cr < 0 || ll === lr || left)) return { lane: ll, at: laneCells(stored, ll).indexOf(cl) + 1 };
    return { lane: lr, at: laneCells(stored, lr).indexOf(cr) };
  }
  function gapOver(e: DragEvent, row: number, g: number) {
    if (dragSlot < 0) return;
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    const tgt = gapTarget(row, g, e.clientX < r.left + r.width / 2);
    if (!gap || gap.row !== row || gap.g !== g || gap.lane !== tgt.lane || gap.at !== tgt.at) gap = { row, g, ...tgt };
    over = -1;
    if (plan?.kind === 'ok') e.preventDefault();
    else if (e.dataTransfer) e.dataTransfer.dropEffect = 'none';
  }
  function gapDrop(e: DragEvent) {
    e.preventDefault();
    const g = gap, s = dragSlot;
    gap = null;
    dragSlot = -1;
    if (g && s >= 0) void studio.insert(s, g.lane, g.at);
  }
  function dragEnd() {
    dragSlot = -1;
    gap = null;
    over = -1;
  }
  /** what the gap's label says: the block's neighbours in its lane after the drop, or that the lane is full */
  const gapText = $derived.by(() => {
    if (!gap || !plan || !rig) return '';
    if (plan.kind === 'full') return t('grid.lane_full');
    if (plan.kind !== 'ok') return '';
    const cells = laneCells(stored, gap.lane), mine = plan.cells.get(dragSlot)!;
    const at = (c: number) => rig.blocks.find((b) => b.slot !== dragSlot && plan.cells.get(b.slot) === c);
    const k = cells.indexOf(mine);
    const before = cells.slice(0, k).reverse().map(at).find(Boolean);
    const after = cells.slice(k + 1).map(at).find(Boolean);
    if (before && after) return t('grid.insert_between', { a: before.name, b: after.name });
    if (after) return t('grid.insert_before', { name: after.name });
    if (before) return t('grid.insert_after', { name: before.name });
    return t('grid.insert_here');
  });

  const byCell = $derived(new Map((rig?.blocks ?? []).filter((b) => b.cell >= 0).map((b) => [cellOf(b), b])));

  // where a cell is drawn: its place in what a drop into the gap would leave, else in what there is
  const shown = $derived(preview && view.packed
    ? new Map([...preview.values()].sort((a, b) => a - b).map((c, k) => [c, k])) : view.place);
  const placeAt = (cell: number) => shown.get(cell) ?? (view.packed ? view.place.size - 1 : cell);
  const cx = (cell: number) => X0 + (placeAt(cell) % 6) * PITCH + PITCH / 2;
  const cy = (cell: number) => YS[Math.floor(placeAt(cell) / 6)] ?? YS[0];
  const gaps = $derived([...Array(view.rows).keys()].flatMap((row) => [0, 1, 2, 3, 4, 5, 6]
    .filter((g) => !view.packed || row * 6 + g < view.place.size).map((g) => ({ row, g }))));

  // one row: straight to the output
  const wires = $derived(lanePaths({ x0: X0, pitch: PITCH6, ys: YS, bus: BUSES, inX: IN_X, outX: OUT_X, pill: PILL_W / 2,
                                     ring: RING, r: 14, pad: 6 }, ends, one));
  const SRC_TEXT: Record<number, string> = { [SRC.IN]: 'IN', [SRC.RTN]: 'RTN', [SRC.AUX]: 'AUX' };
  const markText = (m: EndMark) =>
    !m.pill ? '' : !m.out ? SRC_TEXT[m.kind] ?? '' : m.kind === DST.SND ? 'SND' : m.pan === 0 ? 'L' : m.pan === 100 ? 'R' : 'OUT';
  const markLabel = (m: EndMark) => t(m.out ? 'grid.end_out' : 'grid.end_in', { row: m.row + 1 });

  // ---------------------------------------------------------------- fit the stage to the space it has
  let box = $state<HTMLDivElement>();
  let stage = $state<HTMLDivElement>();
  const scale = $derived(room.w ? Math.max(0.55, Math.min((room.w - 24) / W, (room.h - ROUTING) / H, 1.3)) : 1);
  $effect(() => {
    if (!box) return;
    const ro = new ResizeObserver(([e]) => (room = { w: e.contentRect.width, h: e.contentRect.height }));
    ro.observe(box);
    return () => ro.disconnect();
  });
  // ---------------------------------------------------------------- selection and drag and drop
  const selSlot = $derived(studio.selection?.kind === 'block' ? studio.selection.slot : -1);
  const selCell = $derived(studio.selection?.kind === 'cell' ? studio.selection.cell : -1);
  const selJoint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  const selEnd = $derived(studio.selection?.kind === 'end' ? studio.selection : null);
  let over = $state(-1);

  function dragBlock(e: DragEvent, b: Block) {
    e.dataTransfer?.setData('application/x-waveod-slot', String(b.slot));
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'move';
    dragSlot = b.slot;
  }
  function dragOver(e: DragEvent, cell: number) {
    const types = e.dataTransfer?.types ?? [];
    if (types.includes('application/x-waveod-slot') || types.includes('application/x-waveod-model') ||
        types.includes('application/x-waveod-favorite')) {
      e.preventDefault();
      over = cell;
      gap = null;
    }
  }
  function drop(e: DragEvent, cell: number) {
    e.preventDefault();
    over = -1;
    const slot = e.dataTransfer?.getData('application/x-waveod-slot');
    const model = e.dataTransfer?.getData('application/x-waveod-model');
    const fav = e.dataTransfer?.getData('application/x-waveod-favorite');
    const here = byCell.get(cell);
    if (slot && !here && view.packed) return void studio.insert(Number(slot), 0, gapTarget(0, 12, true).at);
    if (fav) void studio.applyFavorite(Number(fav), here?.slot, here ? undefined : cell);
    else if (slot) void studio.move(Number(slot), cell);
    else if (model) {
      const [menu, index] = model.split(':').map(Number);
      if (here) void studio.replaceAt(here.slot, menu, index);
      else void studio.choose(menu, index, cell);
    }
  }
  // a block, a model or a favorite on its way: every empty place shows
  let carrying = $state(false);
  const carried = ['slot', 'model', 'favorite'].map((k) => `application/x-waveod-${k}`);
  const cells = $derived(view.packed || !carrying ? view.add : [...Array(view.rows * 6).keys()]);
</script>

<svelte:window ondragstart={(e) => (carrying = carried.some((k) => e.dataTransfer?.types.includes(k)))}
               ondragend={() => (carrying = false)} ondrop={() => (carrying = false)} />
<div class="fit" bind:this={box}>
<!-- the routing above the stage: how rows 1 and 2 are linked, and the third row -->
<div class="routing" style:width="{Math.round(W * scale)}px">
  <span class="rlabel" id="routing-label">{t('preset.routing')}</span>
  <div class="segs" role="radiogroup" aria-labelledby="routing-label">
    <!-- with lanes a mode is lit only while rows 1 and 2 are linked as it says; picking one links them again -->
    {#each MODES as label, mode (mode)}
      {@const on = rig?.route.mode === mode && (rig.lanes?.holds ?? true)}
      <button role="radio" aria-checked={on} class:on disabled={!rig} onclick={() => studio.mode(mode)}>{t(label)}</button>
    {/each}
  </div>
  {#if rig?.lanes}
    <button class="row3" role="switch" aria-checked={rig.lanes.rows === 3} class:on={rig.lanes.rows === 3}
            title={t('preset.row3_title')} onclick={() => studio.row3(rig.lanes?.rows !== 3)}>
      <span class="sw" aria-hidden="true"></span>{t('preset.row3')}
    </button>
  {/if}
</div>
<div class="holder" style:width="{W * scale}px" style:height="{H * scale}px">
  <div class="stage" bind:this={stage} style:width="{W}px" style:height="{H}px" style:transform="scale({scale})">
    <svg class="wires" width={W} height={H} aria-hidden="true">
      {#each wires.paths as d, i (i)}<path {d} />{/each}
    </svg>

    <!-- what each row starts from and ends in: a pill = an input or an output, a ring = a link to another row -->
    {#each wires.marks.filter((m) => !m.loose) as m (`${m.row}/${m.out}`)}
      {@const w = m.pill ? PILL_W : RING * 2}
      {@const h = m.pill ? PILL_H : RING * 2}
      {#if studio.canLanes}
        <button class={m.pill ? 'pill' : 'ring'}
                class:selected={selEnd?.row === m.row && selEnd.out === m.out}
                style:left="{m.x - w / 2}px" style:top="{m.y - h / 2}px"
                aria-label={markLabel(m)} title={markLabel(m)}
                onclick={() => studio.select({ kind: 'end', row: m.row, out: m.out })}>{markText(m)}</button>
      {:else}
        <div class={m.pill ? 'pill' : 'ring'} style:left="{m.x - w / 2}px" style:top="{m.y - h / 2}px">{markText(m)}</div>
      {/if}
    {/each}

    {#each cells as cell (cell)}
      {#if !byCell.has(cell)}
        <button class="empty" class:add={view.add.includes(cell)} class:selected={selCell === cell} class:over={over === cell}
                style:left="{cx(cell) - BW / 2}px" style:top="{cy(cell) - BH / 2}px" style:width="{BW}px" style:height="{BH}px"
                aria-label={t('grid.empty_aria', { row: Math.floor(placeAt(cell) / 6) + 1, col: (placeAt(cell) % 6) + 1 })}
                onclick={() => studio.select({ kind: 'cell', cell })}
                oncontextmenu={(e) => openMenu(e, -1, cell)}
                ondragover={(e) => dragOver(e, cell)} ondragleave={() => (over = -1)} ondrop={(e) => drop(e, cell)}>
          <span class="mark"></span>
          <span class="plus"><Icon name="PLUS" size={22} stroke={1.8} /></span>
        </button>
      {/if}
    {/each}
    {#each rig?.blocks.filter((b) => b.cell >= 0) ?? [] as b (b.slot)}
      {@const m = menuInfo(b.menu)}
      <div class="spot" class:off={!b.on} class:ghost={preview && b.slot === dragSlot} style:--c={m.color}
           style:--dark={m.dark}
           style:left="{cx(cellOf(b)) - BW / 2}px" style:top="{cy(cellOf(b)) - BH / 2}px" style:width="{BW}px" style:height="{BH}px">
        <!-- the tile: on = its menu's tint with the bright tag; off = the sunk grey; chosen = a ring in the menu colour -->
        <button class="block" class:off={!b.on} class:selected={selSlot === b.slot} class:over={over === b.cell}
                class:missing={b.kind === 'missing'}
                draggable="true" ondragstart={(e) => dragBlock(e, b)} ondragend={dragEnd}
                ondragover={(e) => dragOver(e, b.cell)} ondragleave={() => (over = -1)} ondrop={(e) => drop(e, b.cell)}
                onclick={() => studio.select({ kind: 'block', slot: b.slot })}
                oncontextmenu={(e) => openMenu(e, b.slot, b.cell)}
                ondblclick={() => studio.toggle(b.slot)}
                aria-label="{m.name}: {b.name}{b.on ? '' : t('grid.off_suffix')}" aria-pressed={selSlot === b.slot}>
          <span class="head"><Icon name={m.icon} size={18} stroke={1.9} /><span class="tag">{m.tag}</span></span>
          <span class="label" class:said={tall} class:two={one} title={b.name}>{b.name}</span>
          {#if tall && infoOf(b)}<span class="info" title={infoOf(b)}>{infoOf(b)}</span>{/if}
        </button>
        {#if diff.slots.has(b.slot) && rig?.scenes}
          <!-- it changes from scene to scene: on or off in C1..C4 (the playing one ringed) -->
          <span class="scn" title={t(diff.blocks.has(b.slot) ? 'grid.scene_mark_switch' : 'grid.scene_mark_values')}>
            {#each rig.scenes.on as mask, n (n)}
              <i class:lit={((mask >> b.slot) & 1) === 1} class:cur={n === rig.scene.active}></i>
            {/each}
          </span>
        {/if}
        <!-- on pointing at the block (or reaching it by keyboard): turn it on or off, take it out -->
        <div class="badges">
          <button class="badge power" class:on={b.on} onclick={() => studio.toggle(b.slot)}
                  title={b.on ? t('grid.turn_off') : t('grid.turn_on')}
                  aria-label="{b.on ? t('grid.turn_off') : t('grid.turn_on')}: {b.name}" aria-pressed={!b.on}>
            <Icon name="power" size={14} stroke={2.6} />
          </button>
          {#if studio.canFavorites}
            <button class="badge fav" onclick={() => studio.saveFavorite(b.slot)}
                    title={t('fav.save_block_title')} aria-label="{t('fav.save_block_title')}: {b.name}">
              <Icon name="star" size={14} stroke={2.2} />
            </button>
          {/if}
          <button class="badge remove" onclick={() => studio.remove(b.slot)}
                  title={t('params.remove_title')} aria-label="{t('common.remove')}: {b.name}">
            <Icon name="trash" size={14} stroke={2.2} />
          </button>
        </div>
      </div>
    {/each}

    {#if dragSlot >= 0}
      {@const gy = (row: number) => YS[row] - BH / 2}
      <!-- the gaps a dragged block can be inserted into, over the blocks' edges -->
      {#each gaps as { row, g } (row * 7 + g)}
          <div class="gap" style:left="{X0 + g * PITCH - GAP_W / 2}px" style:top="{gy(row) - 8}px"
               style:width="{GAP_W}px" style:height="{BH + 16}px" role="presentation"
               ondragover={(e) => gapOver(e, row, g)} ondragleave={() => (gap = null)} ondrop={gapDrop}></div>
      {/each}
      {#if gap && gapText}
        <span class="gap-bar" class:full={plan?.kind === 'full'}
              style:left="{X0 + gap.g * PITCH - 2}px" style:top="{gy(gap.row)}px"
              style:height="{BH}px"></span>
        <span class="gap-text" class:full={plan?.kind === 'full'}
              style:left="{X0 + gap.g * PITCH}px" style:top="{gy(gap.row) - 34}px">{gapText}</span>
      {/if}
    {/if}

    {#each wires.joints as j (j.which)}
      <button class="joint" class:third={third(j.which)} class:selected={selJoint === j.which}
              class:dragging={drag?.which === j.which}
              style:left="{j.x - 9}px" style:top="{j.y - 9}px"
              aria-label={t(JOINT_TEXT[j.which][0])} title={t(JOINT_TEXT[j.which][1])}
              onpointerdown={(e) => jointDown(e, j.which)} onpointermove={jointMove} onpointerup={jointUp}
              onpointercancel={() => (drag = null)} onkeydown={(e) => jointKey(e, j.which)}
              onclick={() => studio.select({ kind: 'joint', which: j.which })}></button>
    {/each}
    {#if stored.mode !== 0 && (lanes?.holds ?? true)}
      {@const split = wires.joints.find((j) => j.which === 'split')}
      <span class="lane" style:left="{(split?.x ?? X0) + 14}px" style:top="{YS[0] - BH / 2 - 20}px">{t('grid.path_a')}</span>
      <span class="lane" style:left="{X0 + 14}px" style:top="{YS[1] - BH / 2 - 20}px">{t('grid.path_b')}</span>
    {/if}
  </div>
</div>
</div>
{#if ctxMenu}
  <BlockMenu x={ctxMenu.x} y={ctxMenu.y} slot={ctxMenu.slot} cell={ctxMenu.cell} onclose={closeMenu} />
{/if}
<style>
  /* the routing: a label, the three modes as segments, the third row as a switch */
  .routing { display: flex; align-items: center; gap: 10px; min-width: 520px; flex: none; }
  .rlabel { font-size: 13px; color: var(--quiet); }
  .segs { display: flex; gap: 2px; height: 30px; padding: 3px; border-radius: 15px; background: var(--surface); }
  .segs button {
    height: 24px;
    padding: 0 12px;
    border-radius: 12px;
    font: 600 14px/1 var(--f-display);
    color: var(--second);
    white-space: nowrap;
    transition: background 0.15s, color 0.15s;
  }
  .segs button:hover:not(.on):not(:disabled) { color: var(--primary); background: var(--raised); }
  .segs button.on { background: var(--picked); color: var(--primary); }
  .row3 {
    display: flex;
    align-items: center;
    gap: 8px;
    height: 30px;
    padding: 0 12px 0 8px;
    border-radius: 15px;
    background: var(--surface);
    font: 600 14px/1 var(--f-display);
    color: var(--second);
  }
  .row3:hover { color: var(--primary); }
  .sw { position: relative; width: 26px; height: 16px; border-radius: 8px; background: var(--edge); transition: background 0.15s; }
  .sw::after {
    content: '';
    position: absolute;
    top: 2px;
    left: 2px;
    width: 12px;
    height: 12px;
    border-radius: 6px;
    background: var(--primary);
    transition: transform 0.15s var(--ease-out);
  }
  .row3.on { color: var(--primary); }
  .row3.on .sw { background: var(--ok); }
  .row3.on .sw::after { transform: translateX(10px); background: var(--on-fill); }

  /* the routing row and the stage, centred together; the stage scaled to fit what is left */
  .fit {
    position: relative;
    flex: 1;
    min-height: 0;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 26px;
    overflow: hidden;
  }
  .holder { position: relative; flex: none; }
  .stage {
    position: absolute;
    left: 0;
    top: 0;
    transform-origin: 0 0;
  }
  .wires { position: absolute; inset: 0; pointer-events: none; }
  .wires path {
    fill: none;
    stroke: var(--edge);
    stroke-width: 2;
    transition: d 0.45s var(--ease-out);
  }
  /* a row's real input or output (IN, RTN, AUX; OUT, SND, L, R) */
  .pill {
    position: absolute;
    width: 48px;
    height: 28px;
    display: grid;
    place-items: center;
    border-radius: 14px;
    background: var(--surface);
    font: 600 13px/1 var(--f-display);
    color: var(--second);
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), background 0.15s, color 0.15s, box-shadow 0.15s;
  }
  /* a row linked to another one: it goes on from the row above, starts at a split, ends in a merge */
  .ring {
    position: absolute;
    width: 16px;
    height: 16px;
    border-radius: 50%;
    background: var(--bg);
    border: 2px solid var(--edge);
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), border-color 0.15s;
  }
  button.ring::before { content: ''; position: absolute; inset: -10px; }     /* easier to hit */
  button.pill:hover { background: var(--raised); color: var(--primary); }
  button.ring:hover { border-color: var(--mid); }
  button.pill.selected { background: var(--accent-bg); color: var(--accent); box-shadow: inset 0 0 0 2px var(--accent); }
  button.ring.selected { border-color: var(--accent); background: var(--accent); }
  .spot, .empty {
    position: absolute;
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), width 0.4s var(--ease-out), height 0.4s var(--ease-out);
  }
  /* a block that changes between scenes: four small bars in its top right corner, lit where it is on */
  .scn { position: absolute; top: 13px; right: 12px; display: flex; gap: 3px; z-index: 1; pointer-events: none; }
  .scn i { width: 7px; height: 4px; border-radius: 2px; background: var(--edge); }
  .scn i.lit { background: var(--c); }
  .spot.off .scn i.lit { background: var(--mid); }
  .scn i.cur { outline: 1px solid var(--primary); outline-offset: 1px; }

  /* the block's quick actions: round badges over its top right corner, shown while it is pointed at */
  .badges {
    position: absolute;
    top: -13px;
    right: -10px;
    display: flex;
    gap: 4px;
    z-index: 2;
    opacity: 0;
    transform: translateY(3px);
    pointer-events: none;
    transition: opacity 0.15s, transform 0.15s var(--ease-out);
  }
  .spot:hover .badges, .spot:focus-within .badges { opacity: 1; transform: none; pointer-events: auto; }
  .badge {
    display: grid;
    place-items: center;
    width: 26px;
    height: 26px;
    border-radius: 50%;
    background: var(--raised);
    color: var(--second);
    box-shadow: 0 3px 8px rgba(0, 0, 0, 0.5);
    transition: color 0.15s, background 0.15s;
  }
  .badge:hover { background: var(--picked); color: var(--primary); }
  .badge.power.on { color: var(--c); }
  .badge.remove:hover { color: var(--error); }
  .badge.fav:hover { color: var(--accent); }
  /* an empty place: a dot on the wire at rest, a dashed tile with a plus when pointed at, chosen or dropped on */
  .empty {
    display: grid;
    place-items: center;
    border-radius: 12px;
    border: 1.5px dashed transparent;
    color: var(--second);
    transition: border-color 0.15s, background 0.15s;
  }
  .empty > * { grid-area: 1 / 1; }
  .mark { width: 7px; height: 7px; border-radius: 50%; background: var(--edge); transition: opacity 0.15s; }
  .plus { display: grid; opacity: 0; transition: opacity 0.15s; }
  .empty:hover, .empty.add, .empty.selected, .empty.over { border-color: var(--edge); background: var(--bg); }
  .empty:hover .plus, .empty.add .plus, .empty.selected .plus, .empty.over .plus { opacity: 1; }
  .empty:hover .mark, .empty.add .mark, .empty.selected .mark, .empty.over .mark { opacity: 0; }
  .empty.selected { border-color: var(--accent); color: var(--accent); }
  .empty.over { border-color: var(--primary); color: var(--primary); }

  .block {
    position: absolute;
    inset: 0;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    padding: 10px 12px;
    border-radius: 12px;
    background: var(--dark);
    color: var(--primary);
    text-align: left;
    transition: background 0.2s, box-shadow 0.2s, filter 0.15s, transform 0.15s var(--ease-out);
  }
  .block:hover { filter: brightness(1.18); }
  .block:active { transform: scale(0.98); }
  .block.selected { box-shadow: inset 0 0 0 2px var(--c); }
  .block.off { background: var(--sunk); color: var(--quiet); }
  .block.off.selected { box-shadow: inset 0 0 0 2px var(--mid); }
  .block.missing { background: var(--sunk); box-shadow: inset 0 0 0 1.5px var(--error); color: var(--error); }
  .block.over { outline: 2px dashed var(--primary); outline-offset: 3px; }
  .head { display: flex; align-items: center; gap: 6px; color: var(--c); }
  .block.off .head { color: var(--mid); }
  .block.missing .head { color: var(--error); }
  .tag { font: 700 13px/1 var(--f-display); }
  .label {
    font: 600 17px/20px var(--f-display);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  /* a tall tile: the name (one row: all of it), and the real gear of an amp or a cab (else the effect's type) under it */
  .label.said { margin: 10px 0 auto; }
  .label.two { white-space: normal; display: -webkit-box; -webkit-box-orient: vertical; -webkit-line-clamp: 2; line-clamp: 2; }
  .info { font-size: 13px; line-height: 16px; color: var(--second); display: -webkit-box; -webkit-box-orient: vertical; -webkit-line-clamp: 2; line-clamp: 2; overflow: hidden; }
  .block.off .info { color: inherit; }

  .joint {
    position: absolute;
    width: 18px;
    height: 18px;
    transform: rotate(45deg);
    border-radius: 3px;
    background: var(--bg);
    border: 2px solid var(--accent);
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), background 0.15s;
    cursor: ew-resize;
    touch-action: none;
  }
  .joint.dragging { transition: background 0.15s; }
  .joint:hover { background: var(--accent-bg); }
  .joint.selected { background: var(--accent); }
  .joint.third { cursor: move; }
  /* inserting: the gaps (drop zones), the bar in the chosen one (red: no room in the lane), what happens */
  .gap { position: absolute; z-index: 3; }
  .spot.ghost .block { box-shadow: inset 0 0 0 1.5px var(--edge); opacity: 0.6; }
  .gap-bar {
    position: absolute;
    z-index: 2;
    width: 4px;
    border-radius: 2px;
    background: var(--accent);
    opacity: 0;
    pointer-events: none;
  }
  .gap-bar.full { opacity: 1; background: var(--error); }
  .gap-text {
    position: absolute;
    z-index: 4;
    transform: translateX(-50%);
    height: 26px;
    display: flex;
    align-items: center;
    padding: 0 10px;
    border-radius: 13px;
    background: var(--accent-bg);
    font: 600 13px/1 var(--f-display);
    color: var(--accent);
    white-space: nowrap;
    pointer-events: none;
  }
  .gap-text.full { background: var(--problem-bg); color: var(--error); }
  .lane {
    position: absolute;
    font: 500 13px/1 var(--f-display);
    color: var(--quiet);
  }
</style>
