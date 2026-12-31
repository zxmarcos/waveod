// The chain's routing grid, as the pedal's src/model/route.c: 2 rows x 6 cells (3 with lanes), the lanes a cell belongs to and
// the order the signal passes them, and route_insert (a block dropped into the gap between two cells). Kept in
// step with the C: the Studio previews an insert with it and the demonstration applies it.

export const COLS = 6;
export const CELLS = 2 * COLS;
export const LANE = { PRE: 0, A: 1, B: 2, POST: 3 } as const;
export const SERIAL = 0, PARALLEL = 1, DUAL = 2;

/** `cells`: with lanes (protocol 18) the pedal says the lane of each cell itself (Lanes.cells), whatever the rows'
 *  sources and destinations are */
export interface RouteShape { mode: number; split: number; merge: number; cells?: number[] }

// A row's ends (src/fw/preset_format.h enum route_in / route_out, src/model/route.h enum route_end_src / _dst)
export const RIN = { LINK: 0, IN: 1, RTN: 2, AUX: 3, SPLIT: 4 } as const;
export const ROUT = { LINK: 0, OUT: 1, SND: 2, MERGE: 3 } as const;
export const SRC = { OFF: 0, PREV: 1, IN: 2, RTN: 3, AUX: 4, SPLIT: 5 } as const;
export const DST = { NEXT: 0, OUT: 1, SND: 2, MERGE: 3 } as const;
// the routing's parameters by number (enum route_param_id): the joints, the third row's, then per row
export const RP = { JOINT: 0, JOINT3: 6, IN_LEVEL: 12, OUT_LEVEL: 15, OUT_PAN: 18 } as const;

/** what a row starts from and ends in, resolved (route_ends): what the grid draws */
export interface RowEnd { src: number; srow: number; scol: number; dst: number; drow: number; dcol: number; pan: number }

/** the rows' ends of a plain mode (a pedal without lanes, a stored preset, the demonstration) */
export function plainEnds(r: RouteShape): RowEnd[] {
  const none = { srow: 0, scol: 0, drow: 0, dcol: 0, pan: 50 };
  if (r.mode === SERIAL) return [{ ...none, src: SRC.IN, dst: DST.NEXT }, { ...none, src: SRC.PREV, dst: DST.OUT }];
  const split = { ...none, src: SRC.SPLIT, scol: r.split };
  if (r.mode === DUAL) return [{ ...none, src: SRC.IN, dst: DST.OUT, pan: 0 }, { ...split, dst: DST.OUT, pan: 100 }];
  return [{ ...none, src: SRC.IN, dst: DST.OUT }, { ...split, dst: DST.MERGE, dcol: r.merge }];
}

export const lanesEnd = (r: RouteShape) => (r.mode === DUAL ? COLS : r.merge);

/** a cell's lane (PRE for every cell in series) */
export function laneOf(r: RouteShape, cell: number) {
  if (r.cells) return r.cells[cell] ?? -1;
  if (r.mode === SERIAL) return LANE.PRE;
  if (cell >= COLS) return LANE.B;
  const col = cell % COLS;
  return col < r.split ? LANE.PRE : col < lanesEnd(r) ? LANE.A : LANE.POST;
}

/** the cells in the order the signal passes them */
export function path(r: RouteShape) {
  const out: number[] = [];
  if (r.mode === SERIAL) {
    for (let c = 0; c < CELLS; c++) out.push(c);
    return out;
  }
  const end = lanesEnd(r);
  for (let c = 0; c < end; c++) out.push(c);
  for (let c = COLS; c < CELLS; c++) out.push(c);
  for (let c = end; c < COLS; c++) out.push(c);
  return out;
}

/** a lane's cells in signal order (a lane is a run of cells of one row) */
export const laneCells = (r: RouteShape, lane: number) =>
  (r.cells ? r.cells.map((_, c) => c) : path(r)).filter((c) => laneOf(r, c) === lane);

/** What the grid shows (the pedal's route_view): the rows, the place of every cell shown and, in `add`, the empty ones
 *  for the next block, one per lane. In series (`series`: row 2 goes on from row 1) only the order counts, so the
 *  blocks close up: place k is the k-th block, the place after the last block adds one, and row 2 shows once row 1 is
 *  full. Elsewhere a place is its cell. The preset's cells stay as they are. */
export function viewOf(r: RouteShape, used: Set<number>, rows: number, series: boolean) {
  const place = new Map<number, number>();
  if (rows === 2 && series) {
    const cells = [...used].filter((c) => c < CELLS).sort((a, b) => a - b), add: number[] = [];
    if (cells.length < CELLS) {
      let c = cells.length ? cells[cells.length - 1] + 1 : 0;
      if (c === CELLS) do c--; while (used.has(c));
      add.push(c);
    }
    [...cells, ...add].forEach((c, k) => place.set(c, k));
    return { rows: place.size > COLS ? 2 : 1, packed: true, place, add };
  }
  const add = new Map<number, number>(), done = new Set<number>();
  for (let c = rows * COLS - 1; c >= 0; c--) {
    const lane = laneOf(r, c);
    if (lane < 0) continue;
    if (used.has(c)) {
      place.set(c, c);
      if (add.has(lane)) done.add(lane);
    } else if (!done.has(lane)) add.set(lane, c);
  }
  for (const c of add.values()) place.set(c, c);
  return { rows, packed: false, place, add: [...add.values()].sort((a, b) => a - b) };
}

export type Insert = { kind: 'ok'; cells: Map<number, number> } | { kind: 'none' } | { kind: 'full' };

/** route_insert: `slot` into position `at` (0..n) of a lane's n cells. It leaves its cell, takes an empty cell
 *  beside the gap, else the blocks from the gap on move one cell on (into the first empty cell after it), else the
 *  ones before the gap one cell back. `cells` = every block's cell after it (slot -> cell). */
export function routeInsert(r: RouteShape, blocks: { slot: number; cell: number }[], slot: number, lane: number,
                            at: number): Insert {
  const me = blocks.find((b) => b.slot === slot);
  const cells = laneCells(r, lane), n = cells.length;
  if (!me || me.cell < 0 || !n || at < 0 || at > n) return { kind: 'none' };
  const occ = cells.map((c) => blocks.find((b) => b.cell === c)?.slot ?? -1);
  const o = occ.indexOf(slot);
  if (o >= 0 && (at === o || at === o + 1)) return { kind: 'none' };
  const was = occ.slice();
  if (o >= 0) occ[o] = -1;
  if (at > 0 && occ[at - 1] < 0) {
    occ[at - 1] = slot;
  } else if (at < n && occ[at] < 0) {
    occ[at] = slot;
  } else {
    let h = at;
    while (h < n && occ[h] >= 0) h++;
    if (h < n) {
      for (let i = h; i > at; i--) occ[i] = occ[i - 1];
      occ[at] = slot;
    } else {
      h = at - 1;
      while (h >= 0 && occ[h] >= 0) h--;
      if (h < 0) return { kind: 'full' };
      for (let i = h; i < at - 1; i++) occ[i] = occ[i + 1];
      occ[at - 1] = slot;
    }
  }
  if (occ.every((s, i) => s === was[i])) return { kind: 'none' };
  const out = new Map(blocks.filter((b) => b.cell >= 0).map((b) => [b.slot, b.cell]));
  occ.forEach((s, i) => { if (s >= 0) out.set(s, cells[i]); });
  return { kind: 'ok', cells: out };
}

/** the moves into empty cells (the pedal's EDIT_MOVE without a swap) that take the blocks to `cells`, for a
 *  pedal without EDIT_INSERT: an insert only shifts runs into an empty cell, so one of them always has its cell
 *  free */
export function movesTo(blocks: { slot: number; cell: number }[], cells: Map<number, number>) {
  const at = new Map(blocks.filter((b) => b.cell >= 0).map((b) => [b.slot, b.cell]));
  const moves: [number, number][] = [];
  for (let guard = 0; guard < CELLS * CELLS; guard++) {
    const todo = [...cells].filter(([s, c]) => at.get(s) !== c);
    if (!todo.length) return moves;
    const taken = new Set(at.values());
    const next = todo.find(([, c]) => !taken.has(c));
    if (!next) return null;
    moves.push(next);
    at.set(next[0], next[1]);
  }
  return null;
}
