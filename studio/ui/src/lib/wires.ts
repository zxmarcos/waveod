// The wires of the pedal's grid (src/model/route.h) as SVG paths, for any size of drawing: the chain screen's
// stage and the presets screen's miniature. Every routing is drawn from what each row starts from and ends in
// (lib/route.ts RowEnd, the pedal's route_ends): a row is a wire from a mark in the sources' column to a mark in
// the destinations' column. A pill is a real input or output (IN, RTN, AUX; OUT, SND), a ring a link to another
// row: it goes on from the row above (series), is a copy taken at a split (a diamond on that row), or is mixed in
// at a merge. The plain modes are the same thing (plainEnds): parallel is row 2 from a split to a merge of row 1,
// dual L/R row 2 from a split to an output of its own.

import { DST, SRC, type RowEnd } from './route';
export interface LaneGeometry {
  x0: number;       // left edge of column 0
  pitch: number;    // column width
  ys: number[];     // the rows' centres
  bus: number[];    // where the wires cross below each row but the last
  inX: number;      // centre of the sources' column
  outX: number;     // centre of the destinations' column
  pill: number;     // half a pill
  ring: number;     // a ring's radius
  r: number;        // corner radius
  pad: number;      // how far the U-turns stand off the grid
}

export type JointName = 'split' | 'merge' | 'split3' | 'merge3';
export interface EndMark { row: number; out: boolean; pill: boolean; kind: number; pan: number; x: number; y: number; loose: boolean }
export interface JointMark { which: JointName; row: number; col: number; x: number; y: number }

/** `fold`: series that needs row 1 only is drawn as one row straight to the output (row 2's ring is `loose`: not drawn) */
export function lanePaths(g: LaneGeometry, ends: RowEnd[], fold: boolean) {
  const { x0, pitch, ys, bus, inX, outX, pill, ring, r, pad } = g;
  const xend = x0 + 6 * pitch;
  const paths: string[] = [], marks: EndMark[] = [], joints: JointMark[] = [];

  // the diamonds first: two at the same place stand side by side, and the wires go to where they stand
  ends.forEach((e, row) => {
    if (row && e.src === SRC.SPLIT) joints.push({ which: row === 1 ? 'split' : 'split3', row: e.srow, col: e.scol, x: 0, y: 0 });
    if (row && e.dst === DST.MERGE) joints.push({ which: row === 1 ? 'merge' : 'merge3', row: e.drow, col: e.dcol, x: 0, y: 0 });
  });
  for (const j of joints) {
    const same = joints.filter((o) => o.row === j.row && o.col === j.col);
    j.x = x0 + j.col * pitch + (same.indexOf(j) - (same.length - 1) / 2) * 18;
    j.y = ys[j.row] ?? ys[0];
  }
  const at = (which: JointName) => joints.find((j) => j.which === which)!;

  ends.forEach((e, row) => {
    const y = ys[row], third = row === 2;
    if (e.src === SRC.OFF) return;
    const linked = e.src === SRC.PREV || e.src === SRC.SPLIT;
    const folded = fold && row === 1;
    marks.push({ row, out: false, pill: !linked, kind: e.src, pan: 50, x: inX, y, loose: folded });
    if (e.src === SRC.SPLIT) {
      // down from the diamond, back under the rows to the sources' column, into the row
      const j = at(third ? 'split3' : 'split'), by = bus[row - 1] - (third ? 8 : 0);
      paths.push(`M${j.x} ${j.y}V${by - r}a${r} ${r} 0 0 1 ${-r} ${r}H${inX + r}a${r} ${r} 0 0 0 ${-r} ${r}V${y - ring}`);
    }
    if (folded) return;
    let d = `M${inX + (linked ? ring : pill)} ${y}`;
    if (e.dst === DST.NEXT && fold) {
      const o = ends[row + 1];              // the chain's output, drawn at the end of this row
      d += `H${outX - pill}`;
      marks.push({ row: row + 1, out: true, pill: true, kind: o.dst, pan: o.pan, x: outX, y, loose: false });
    } else if (e.dst === DST.NEXT) {
      const ny = ys[row + 1], by = bus[row];
      d += `H${xend + pad - r}a${r} ${r} 0 0 1 ${r} ${r}V${by - r}a${r} ${r} 0 0 1 ${-r} ${r}H${inX + r}` +
           `a${r} ${r} 0 0 0 ${-r} ${r}V${ny - ring}`;
    } else if (e.dst === DST.MERGE) {
      const j = at(third ? 'merge3' : 'merge');
      d += `H${outX - ring}`;
      marks.push({ row, out: true, pill: false, kind: e.dst, pan: 50, x: outX, y, loose: false });
      if (third && e.drow === 0) {
        // past row 2's end, on the outside of the destinations' column
        const xr = outX + pill + 2 * pad, by = bus[0] + 10;
        paths.push(`M${outX + ring} ${y}H${xr - r}a${r} ${r} 0 0 0 ${r} ${-r}V${by + r}a${r} ${r} 0 0 0 ${-r} ${-r}` +
                   `H${j.x + r}a${r} ${r} 0 0 1 ${-r} ${-r}V${j.y}`);
      } else {
        const by = bus[row - 1] + (third ? 8 : 0);
        paths.push(`M${outX} ${y - ring}V${by + r}a${r} ${r} 0 0 0 ${-r} ${-r}H${j.x + r}a${r} ${r} 0 0 1 ${-r} ${-r}V${j.y}`);
      }
    } else {
      d += `H${outX - pill}`;
      marks.push({ row, out: true, pill: true, kind: e.dst, pan: e.pan, x: outX, y, loose: false });
    }
    paths.push(d);
  });
  return { paths, marks, joints };
}