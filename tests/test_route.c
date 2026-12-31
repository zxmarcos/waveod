/* The routing grid (model/route.c) and where it is stored in the preset record. */
#include "fw/presets.h"
#include "model/route.h"
#include "test.h"
#include <string.h>

/* blocks (menu 1) in the given cells, slot i in cells[i] */
static void grid(struct preset *p, const int8_t *cells, int n, int mode, int split, int merge)
{
    preset_clear(p, "R");
    for (int i = 0; i < n; i++) {
        p->slot[i].menu = 1;
        p->route.cell[i] = cells[i];
    }
    p->route.mode = (uint8_t)mode;
    p->route.split = (uint8_t)split;
    p->route.merge = (uint8_t)merge;
    route_apply_order(p);
}

static int order_is(const struct preset *p, const int8_t *want, int n)
{
    return p->count == n && memcmp(p->order, want, (size_t)n) == 0;
}

void test_route(void)
{
    static struct preset_source src;
    static struct preset p, q;
    static uint8_t rec[PRESET_RECORD_SIZE];

    /* a stored preset without routing: the series of its order, and its record untouched */
    presets_open(&src);
    CHECK(presets_load(&src, 0, &p) == PRESET_FACTORY, "factory preset 01A");
    int n = p.count;
    CHECK(!p.route.stored && p.route.mode == ROUTE_SERIAL && p.route.cell[p.order[0]] == 0 &&
          p.route.cell[p.order[n - 1]] == n - 1, "01A: series, order filling the grid");
    int8_t before[PRESET_SLOTS];
    memcpy(before, p.order, sizeof before);
    route_fit(&p);
    CHECK(order_is(&p, before, n), "route_fit keeps a series preset as it is");
    preset_encode(&p, 0, rec);
    CHECK(memcmp(rec + 0x3d4, p.raw + 0x3d4, 5 * 0x18) == 0, "a series preset keeps the original's CTRL bytes");

    /* parallel: PRE | A over B | POST */
    static const int8_t cells[] = { 0, 2, 3, ROUTE_COLS + 2, 4, 5 };
    grid(&p, cells, 6, ROUTE_PARALLEL, 2, 4);
    static const int8_t par[] = { 0, 1, 2, 3, 4, 5 };
    CHECK(order_is(&p, par, 6), "parallel order: PRE, lane A, lane B, POST");
    uint8_t lanes[ROUTE_LANES];
    route_counts(&p, lanes);
    CHECK(lanes[0] == 1 && lanes[1] == 2 && lanes[2] == 1 && lanes[3] == 2, "parallel lanes %d %d %d %d", lanes[0],
          lanes[1], lanes[2], lanes[3]);
    CHECK(route_lane(&p.route, ROUTE_COLS) == ROUTE_B && route_lane(&p.route, ROUTE_CELLS_V1 - 1) == ROUTE_B,
          "lane B is the whole second row");
    int lo, hi;
    route_split_range(&p, &lo, &hi);
    CHECK(lo == 0 && hi == 3, "the split stays before the merge (%d..%d)", lo, hi);
    route_merge_range(&p, &lo, &hi);
    CHECK(lo == 3 && hi == ROUTE_COLS, "the merge stays after the split (%d..%d)", lo, hi);

    /* dual: the lanes run to the end */
    CHECK(route_set(&p, ROUTE_DUAL, 2, 4), "to dual");
    static const int8_t dual[] = { 0, 1, 2, 4, 5, 3 };
    route_counts(&p, lanes);
    CHECK(order_is(&p, dual, 6) && lanes[0] == 1 && lanes[1] == 4 && lanes[2] == 1 && lanes[3] == 0,
          "dual: row 1 after the split to the left output, row 2 to the right");

    /* series: row 1 then row 2 */
    CHECK(route_set(&p, ROUTE_SERIAL, 0, 0), "to series");
    static const int8_t ser[] = { 0, 1, 2, 4, 5, 3 };
    CHECK(order_is(&p, ser, 6) && p.route.split == 2 && p.route.merge == 4, "series, the joints kept for later");

    /* the merge always after the split */
    route_set(&p, ROUTE_PARALLEL, 5, 3);
    CHECK(p.route.split == 5 && p.route.merge == 6, "split %d merge %d", p.route.split, p.route.merge);

    /* stored in the record and read back */
    grid(&p, cells, 6, ROUTE_PARALLEL, 2, 4);
    p.route.joint[JOINT_PAN_A] = 20;
    preset_encode(&p, 5, rec);
    CHECK(preset_decode(rec, &q) == 0 && q.route.stored && q.route.mode == ROUTE_PARALLEL && q.route.split == 2 &&
              q.route.merge == 4 && q.route.joint[JOINT_PAN_A] == 20 && memcmp(q.route.cell, p.route.cell, 6) == 0,
          "routing stored in the CTRL display bytes");
    rec[0x3d4 + 12] ^= 1;
    CHECK(preset_decode(rec, &q) == 0 && !q.route.stored && q.route.mode == ROUTE_SERIAL,
          "a changed byte (the original rewrote them): series of the order");

    /* changed by position (the PC editor): the blocks keep their lanes, packed in the new order */
    grid(&p, cells, 6, ROUTE_PARALLEL, 2, 4);
    p.order[1] = 2;
    p.order[2] = 1;
    route_fit(&p);
    CHECK(p.route.cell[2] == 2 && p.route.cell[1] == 3 && p.order[1] == 2, "moved inside lane A");

    grid(&p, cells, 6, ROUTE_PARALLEL, 2, 4);
    p.slot[6].menu = 1;
    p.route.cell[6] = -1;
    memmove(p.order + 5, p.order + 4, 2);       /* new block after lane B's */
    p.order[4] = 6;
    p.count = 7;
    route_fit(&p);
    CHECK(p.route.cell[6] == ROUTE_COLS + 1 && route_lane(&p.route, p.route.cell[6]) == ROUTE_B,
          "a block inserted by position joins the lane before it");

    static const int8_t tight[] = { 0, 2, ROUTE_COLS + 2 };
    grid(&p, tight, 3, ROUTE_PARALLEL, 2, 3);
    p.slot[3].menu = 1;
    p.route.cell[3] = -1;
    p.order[3] = p.order[2];                    /* new block after lane A's only one */
    p.order[2] = 3;
    p.count = 4;
    route_fit(&p);
    CHECK(p.route.mode == ROUTE_SERIAL && p.count == 4 && p.route.cell[3] == 2, "a full lane: back to series");

    /* a routing that makes no sense (zeroed) is laid out again */
    grid(&p, cells, 6, ROUTE_PARALLEL, 2, 4);
    memset(&p.route, 0, sizeof p.route);
    route_fit(&p);
    CHECK(p.route.mode == ROUTE_SERIAL && p.route.joint[JOINT_LEVEL_A] == 100 && p.route.cell[p.order[5]] == 5,
          "zeroed routing: series with the default joints");
}


/* ---------------------------------------------------------------- inserting between blocks */

/* the blocks of a lane in order, `skip` left out */
static int lane_blocks(const struct preset *p, int lane, int skip, int8_t *out)
{
    int8_t cells[ROUTE_CELLS];
    int n = route_lane_cells(&p->route, lane, cells), k = 0;
    for (int i = 0; i < n; i++) {
        int s = route_slot_at(p, cells[i]);
        if (s >= 0 && s != skip)
            out[k++] = (int8_t)s;
    }
    return k;
}

/* route_insert on p (applied when it says OK) and what must hold after it: one block a cell, every other block in
   its lane and order, the order the path's, the moved one in `lane` after `before` blocks of it, route_fit at rest */
static int insert_ok(struct preset *p, int slot, int lane, int at, int want, int before)
{
    static struct preset q;
    q = *p;
    int8_t was[ROUTE_LANES][ROUTE_CELLS], now[ROUTE_CELLS];
    int was_n[ROUTE_LANES];
    for (int l = 0; l < ROUTE_LANES; l++)
        was_n[l] = lane_blocks(p, l, slot, was[l]);
    int got = route_insert(p, &q.route, slot, lane, at);
    if (got != want)
        return 0;
    if (got != ROUTE_INSERT_OK)
        return memcmp(&q.route, &p->route, sizeof q.route) == 0;
    route_apply_order(&q);
    uint32_t seen = 0;
    for (int s = 0; s < PRESET_SLOTS; s++) {
        if (q.slot[s].menu < 0)
            continue;
        int c = q.route.cell[s];
        if (c < 0 || c >= ROUTE_CELLS || (seen & (1u << c)))
            return 0;
        seen |= 1u << c;
    }
    for (int l = 0; l < ROUTE_LANES; l++)
        if (lane_blocks(&q, l, slot, now) != was_n[l] || memcmp(now, was[l], (size_t)was_n[l]) != 0)
            return 0;
    int n = lane_blocks(&q, lane, -1, now), k = 0;
    while (k < n && now[k] != slot)
        k++;
    if (k != before)
        return 0;
    static struct preset fit;
    fit = q;
    route_fit(&fit);
    if (memcmp(&fit.route, &q.route, sizeof fit.route) != 0 || memcmp(fit.order, q.order, sizeof fit.order) != 0)
        return 0;
    *p = q;
    return 1;
}

void test_route_insert(void)
{
    static struct preset p;

    /* series: one lane of 12 cells, row 1 going on in row 2 */
    const int8_t row[] = { 0, 1, 2, 3, 4 };
    grid(&p, row, 5, ROUTE_SERIAL, 2, 4);
    CHECK(insert_ok(&p, 0, ROUTE_PRE, 3, ROUTE_INSERT_OK, 2) && p.route.cell[0] == 3 && p.route.cell[1] == 1 &&
          p.route.cell[3] == 4 && p.route.cell[4] == 5, "series, to the right: the blocks after the gap move on");
    const int8_t back[] = { 1, 2, 0, 3, 4 };
    CHECK(order_is(&p, back, 5), "series: the order follows");
    grid(&p, row, 5, ROUTE_SERIAL, 2, 4);
    CHECK(insert_ok(&p, 4, ROUTE_PRE, 1, ROUTE_INSERT_OK, 1) && p.route.cell[4] == 1 && p.route.cell[3] == 4,
          "series, to the left: the blocks from the gap on move one cell on");
    grid(&p, row, 5, ROUTE_SERIAL, 2, 4);
    CHECK(insert_ok(&p, 2, ROUTE_PRE, 2, ROUTE_INSERT_NONE, 0) && insert_ok(&p, 2, ROUTE_PRE, 3, ROUTE_INSERT_NONE, 0),
          "series: the gaps either side of the block change nothing");
    const int8_t full[] = { 0, 1, 2, 3, 4, 5, 6 };
    grid(&p, full, 7, ROUTE_SERIAL, 2, 4);
    CHECK(insert_ok(&p, 6, ROUTE_PRE, 0, ROUTE_INSERT_OK, 0) && p.route.cell[6] == 0 && p.route.cell[5] == 6,
          "series: the first row's last block goes on to the second row");
    const int8_t holes[] = { 0, 2, 7 };
    grid(&p, holes, 3, ROUTE_SERIAL, 2, 4);
    CHECK(insert_ok(&p, 2, ROUTE_PRE, 1, ROUTE_INSERT_OK, 1) && p.route.cell[2] == 1 && p.route.cell[1] == 2,
          "series with gaps: the empty cell at the gap taken, the rest stays");

    /* parallel, split 2, merge 4: PRE 0-1, A 2-3, POST 4-5, B the second row */
    const int8_t par[] = { 0, 1, 2, 3, 6, 7, 4 };
    grid(&p, par, 7, ROUTE_PARALLEL, 2, 4);
    CHECK(insert_ok(&p, 5, ROUTE_A, 1, ROUTE_INSERT_FULL, 0) && insert_ok(&p, 5, ROUTE_PRE, 2, ROUTE_INSERT_FULL, 0),
          "parallel: a full lane takes nothing from another one (the split stays)");
    CHECK(insert_ok(&p, 4, ROUTE_POST, 0, ROUTE_INSERT_OK, 0) && p.route.cell[4] == 4 && p.route.cell[6] == 5 &&
          p.route.split == 2 && p.route.merge == 4, "parallel: into POST, its block moves one cell on");
    CHECK(insert_ok(&p, 0, ROUTE_PRE, 2, ROUTE_INSERT_OK, 1) && p.route.cell[0] == 1 && p.route.cell[1] == 0,
          "parallel: PRE's first block to the end of PRE (the left side of the split)");
    CHECK(insert_ok(&p, 5, ROUTE_B, 1, ROUTE_INSERT_NONE, 0) && insert_ok(&p, 5, ROUTE_B, 2, ROUTE_INSERT_NONE, 0),
          "parallel: lane B, the gaps either side of its block change nothing");
    const int8_t ab[] = { 2, 6, 7, 8 };
    grid(&p, ab, 4, ROUTE_PARALLEL, 0, 6);
    CHECK(insert_ok(&p, 3, ROUTE_PRE, 0, ROUTE_INSERT_NONE, 0) && insert_ok(&p, 3, ROUTE_POST, 0, ROUTE_INSERT_NONE, 0),
          "parallel with split 0 and merge 6: no PRE, no POST");
    CHECK(insert_ok(&p, 3, ROUTE_A, 0, ROUTE_INSERT_OK, 0) && p.route.cell[3] == 0 && p.route.cell[0] == 2,
          "parallel: from lane B to the start of lane A (the right side of the split)");

    /* dual L/R, split 1: PRE 0, A (left) 1-5, B (right) the second row */
    const int8_t dual[] = { 0, 1, 2, 3, 4, 5, 6 };
    grid(&p, dual, 7, ROUTE_DUAL, 1, 3);
    CHECK(insert_ok(&p, 6, ROUTE_A, 2, ROUTE_INSERT_FULL, 0), "dual: lane A full");
    CHECK(insert_ok(&p, 5, ROUTE_B, 1, ROUTE_INSERT_OK, 1) && p.route.cell[5] == 7,
          "dual: from the left output to the right one, after its block");
    CHECK(insert_ok(&p, 1, ROUTE_A, 4, ROUTE_INSERT_OK, 3) && p.route.cell[1] == 5 && p.route.cell[2] == 2,
          "dual: along lane A to the right, into the empty cell there");
    CHECK(insert_ok(&p, 6, ROUTE_A, 1, ROUTE_INSERT_OK, 0) && p.route.cell[6] == 1 && p.route.cell[2] == 2,
          "dual: from lane B to the start of lane A, into its empty first cell");
    CHECK(insert_ok(&p, 0, ROUTE_A, 2, ROUTE_INSERT_FULL, 0) && insert_ok(&p, 3, ROUTE_A, 1, ROUTE_INSERT_OK, 1) &&
          p.route.cell[3] == 2 && p.route.cell[2] == 3 && p.route.cell[4] == 4,
          "dual: lane A full from PRE; inside it a block goes left, the ones after the gap move on");
}

/* the places the chain screens show of blocks in `cells`: `want` = the cell at each, -1 = none, up to 12 */
static int view_is(const int8_t *cells, int n, int mode, int split, int merge, int rows, const int8_t *want, int nw)
{
    static struct preset p;
    struct route_view v;
    int shown = 0;
    grid(&p, cells, n, mode, split, merge);
    route_view(&p, &p.route, &v);
    for (int c = 0; c < ROUTE_CELLS; c++)
        shown += v.place[c] >= 0;
    for (int i = 0; i < nw; i++)
        if (v.place[want[i]] != (v.packed ? i : want[i]) || v.cell[v.place[want[i]]] != want[i])
            return 0;
    return v.rows == rows && shown == nw;
}

void test_route_view(void)
{
    static const int8_t run[ROUTE_CELLS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    CHECK(view_is(run, 0, ROUTE_SERIAL, 1, 4, 1, run, 1), "view: no block, one place to add one");
    CHECK(view_is(run, 5, ROUTE_SERIAL, 1, 4, 1, run, 6), "view: five blocks and the place after them, one row");
    CHECK(view_is(run, 6, ROUTE_SERIAL, 1, 4, 2, run, 7), "view: row 1 full, row 2 opens with its first place");
    CHECK(view_is(run, 12, ROUTE_SERIAL, 1, 4, 2, run, 12), "view: every place taken, none to add");
    static const int8_t far[] = { 0, 7, 9 }, far_v[] = { 0, 7, 9, 10 };
    CHECK(view_is(far, 3, ROUTE_SERIAL, 1, 4, 1, far_v, 4), "view: series closes the gaps up, one row");
    static const int8_t end[] = { 0, 3, 10, 11 }, end_v[] = { 0, 3, 10, 11, 9 };
    CHECK(view_is(end, 4, ROUTE_SERIAL, 1, 4, 1, end_v, 5), "view: the last cell taken: the last gap adds");
    static const int8_t par_v[] = { 0, 1, 2, 4, 6 }, dual_v[] = { 0, 2, 6 };
    CHECK(view_is(run, 2, ROUTE_PARALLEL, 1, 4, 2, par_v, 5), "view: two paths, a place in each lane with room");
    CHECK(view_is(run, 0, ROUTE_DUAL, 2, 4, 2, dual_v, 3), "view: left and right, a place before the split and per path");

    static struct preset p;
    struct route_view v;
    grid(&p, run, 2, ROUTE_SERIAL, 1, 4);
    CHECK(route_third(&p, 1), "view: the third row on");
    route_view(&p, &p.route, &v);
    CHECK(v.rows == 3 && !v.packed && v.place[0] == 0 && v.place[1] == 1 && v.place[12] == 12 && v.place[13] < 0,
          "view: the third row shows with a place of its own");
}

/* --route-apply IN OUT (tools/check_route_insert.py): IN holds cases {u8 mode, split, merge, slot, lane, at,
   i8 cell[12]} (-1 = no block in that slot); OUT gets {i8 result, i8 cell[12],
   i8 rows, i8 place[12] (route_view of the grid as it was)} for each */
int route_apply(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb"), *out = fopen(out_path, "wb");
    if (!in || !out)
        return 1;
    static struct preset p;
    int8_t c[6 + PRESET_SLOTS];
    while (fread(c, sizeof c, 1, in) == 1) {
        preset_clear(&p, "R");
        for (int s = 0; s < PRESET_SLOTS; s++) {
            p.slot[s].menu = c[6 + s] >= 0 ? 1 : -1;
            p.route.cell[s] = c[6 + s];
        }
        p.route.mode = (uint8_t)c[0];
        p.route.split = (uint8_t)c[1];
        p.route.merge = (uint8_t)c[2];
        struct preset_route r = p.route;
        int8_t res = (int8_t)route_insert(&p, &r, c[3], c[4], c[5]);
        fwrite(&res, 1, 1, out);
        fwrite(r.cell, 1, PRESET_SLOTS, out);
        struct route_view v;
        route_view(&p, &p.route, &v);
        fwrite(&v.rows, 1, 1, out);
        fwrite(v.place, 1, 12, out);
    }
    fclose(in);
    fclose(out);
    return 0;
}
