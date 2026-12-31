"""The Studio's routeInsert and viewOf (studio/ui/src/lib/route.ts) against the pedal's route_insert and route_view
(src/model/route.c) on random grids in the three modes: every result, every block's cell, the rows and the places
shown must agree.

    python tools/check_route_insert.py [--cases N] [--seed S]

Needs the host tests (build/host/waveod-tests, --route-apply) and Node 23.6 or newer (it runs the .ts as it is).
"""
import argparse
import json
import os
import random
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TESTS = os.path.join(ROOT, 'build', 'host', 'waveod-tests' + ('.exe' if os.name == 'nt' else ''))
ROUTE_TS = os.path.join(ROOT, 'studio', 'ui', 'src', 'lib', 'route.ts')
SLOTS, CELLS = 12, 12

NODE = r'''
import { readFileSync, writeFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
const { routeInsert, laneOf, viewOf } = await import(pathToFileURL(process.argv[2]).href);
const cases = JSON.parse(readFileSync(process.argv[3], 'utf8'));
const out = cases.map(([mode, split, merge, slot, lane, at, cells]) => {
  const blocks = cells.map((cell, s) => ({ slot: s, cell })).filter((b) => b.cell >= 0);
  const r = routeInsert({ mode, split, merge }, blocks, slot, lane, at);
  // with lanes the pedal names each cell's lane itself (RouteShape.cells): the same answer from those
  const named = { mode, split, merge, cells: cells.map((_, c) => laneOf({ mode, split, merge }, c)) };
  const n = routeInsert(named, blocks, slot, lane, at);
  const same = n.kind === r.kind && (r.kind !== 'ok' || blocks.every((b) => n.cells.get(b.slot) === r.cells.get(b.slot)));
  const kind = same ? { ok: 0, none: 1, full: 2 }[r.kind] : 9;
  const used = blocks.map((b) => b.cell), v = viewOf({ mode, split, merge }, new Set(used), 2, mode === 0);
  return [kind, cells.map((c, s) => (r.kind === 'ok' && c >= 0 ? r.cells.get(s) : c)), v.rows,
          cells.map((_, c) => v.place.get(c) ?? -1)];
});
writeFileSync(process.argv[4], JSON.stringify(out));
'''


def make_case(rng):
    mode = rng.randrange(3)
    split = rng.randrange(6)
    merge = rng.randrange(split + 1, 7)
    n = rng.randrange(1, SLOTS + 1)
    cells = [-1] * SLOTS
    for s, c in zip(rng.sample(range(SLOTS), n), rng.sample(range(CELLS), n)):
        cells[s] = c
    used = [s for s in range(SLOTS) if cells[s] >= 0]
    slot = rng.choice(used) if rng.random() > 0.03 else rng.randrange(SLOTS)
    lane = rng.randrange(4)
    at = rng.randrange(-1, 14) if rng.random() < 0.05 else rng.randrange(0, 13)
    return [mode, split, merge, slot, lane, at, cells]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--cases', type=int, default=20000)
    ap.add_argument('--seed', type=int, default=1)
    a = ap.parse_args()
    rng = random.Random(a.seed)
    cases = [make_case(rng) for _ in range(a.cases)]
    with tempfile.TemporaryDirectory() as tmp:
        cin, cout = os.path.join(tmp, 'cases.bin'), os.path.join(tmp, 'c.bin')
        jin, jout, js = os.path.join(tmp, 'cases.json'), os.path.join(tmp, 'ts.json'), os.path.join(tmp, 'run.mjs')
        with open(cin, 'wb') as f:
            for mode, split, merge, slot, lane, at, cells in cases:
                f.write(struct.pack('<6b12b', mode, split, merge, slot, lane, at, *cells))
        subprocess.run([TESTS, '--route-apply', cin, cout], check=True)
        open(jin, 'w').write(json.dumps(cases))
        open(js, 'w').write(NODE)
        subprocess.run(['node', js, ROUTE_TS, jin, jout], check=True)
        craw = open(cout, 'rb').read()
        ts = json.load(open(jout))
    bad, kinds = 0, [0, 0, 0]
    for i, case in enumerate(cases):
        res, *rest = struct.unpack_from('<26b', craw, 26 * i)
        cells, rows, shown = rest[:12], rest[12], rest[13:]
        kinds[res] += 1
        if [res, cells, rows, shown] != ts[i]:
            bad += 1
            if bad <= 5:
                print('differs:', case, 'C', res, cells, rows, shown, 'TS', ts[i])
    print('%d cases (ok %d, nothing %d, full %d): %d differ' % (len(cases), *kinds, bad))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
