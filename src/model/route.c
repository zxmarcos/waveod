#include "model/route.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: the main loop's, runs from SDRAM */

int route_lanes_end(const struct preset_route *r)
{
    return r->mode == ROUTE_DUAL ? ROUTE_COLS : r->merge;
}

/* ---------------------------------------------------------------- lanes: the plan */

int route_plain(const struct preset_route *r)
{
    for (int i = 0; i < ROUTE_ROWS; i++) {
        const struct route_in_end *in = &r->in[i];
        const struct route_out_end *out = &r->out[i];
        if (in->kind != RIN_LINK || in->att || out->kind != ROUT_LINK || out->att || out->pan)
            return 0;
    }
    return 1;
}

int route_rows(const struct preset_route *r)
{
    return r->in[2].kind != RIN_LINK ? 3 : 2;
}

static void normalise(struct preset_route *r);

/* what each row really is, the mode's links resolved (route_ends) */
enum { E_OFF = REND_OFF, E_PREV = REND_PREV, E_IN = REND_IN, E_RTN = REND_RTN, E_AUX = REND_AUX, E_SPLIT = REND_SPLIT };
enum { E_NEXT = REND_NEXT, E_OUT = REND_OUT, E_SND = REND_SND, E_MERGE = REND_MERGE };

static int physical(int kind)
{
    return kind == RIN_IN ? E_IN : kind == RIN_RTN ? E_RTN : kind == RIN_AUX ? E_AUX : -1;
}

int route_ends(const struct preset_route *r, struct route_ends e[ROUTE_ROWS])
{
    memset(e, 0, sizeof(struct route_ends) * ROUTE_ROWS);
    if (r->mode >= ROUTE_MODES)
        return 0;
    /* row 2 first: row 1 continues in it when it is the series' second half */
    int p1 = physical(r->in[1].kind);
    if (p1 >= 0) {
        e[1].src = (uint8_t)p1;
    } else if (r->in[1].kind != RIN_LINK) {
        return 0;
    } else if (r->mode == ROUTE_SERIAL) {
        e[1].src = E_PREV;
    } else {
        e[1].src = E_SPLIT;
        e[1].scol = r->split;
    }
    if (r->out[1].kind == ROUT_SND) {
        e[1].dst = E_SND;
    } else if (r->out[1].kind == ROUT_OUT || (r->out[1].kind == ROUT_LINK && r->mode != ROUTE_PARALLEL)) {
        e[1].dst = E_OUT;
    } else if (r->out[1].kind == ROUT_LINK) {
        e[1].dst = E_MERGE;
        e[1].dcol = r->merge;
    } else {
        return 0;
    }

    int p0 = physical(r->in[0].kind);
    if (p0 < 0 && r->in[0].kind != RIN_LINK)
        return 0;
    e[0].src = (uint8_t)(p0 < 0 ? E_IN : p0);
    if (e[1].src == E_PREV)
        e[0].dst = E_NEXT;
    else if (r->out[0].kind == ROUT_SND)
        e[0].dst = E_SND;
    else if (r->out[0].kind == ROUT_OUT || r->out[0].kind == ROUT_LINK)
        e[0].dst = E_OUT;
    else
        return 0;

    const struct route_in_end *in = &r->in[2];
    const struct route_out_end *out = &r->out[2];
    int p2 = physical(in->kind);
    if (in->kind == RIN_LINK) {
        e[2].src = E_OFF;
        return 1;
    }
    if (p2 >= 0) {
        e[2].src = (uint8_t)p2;
    } else if (in->kind == RIN_SPLIT && in->row < 2 && in->col <= ROUTE_COLS) {
        e[2].src = E_SPLIT;
        e[2].srow = in->row;
        e[2].scol = in->col;
    } else {
        return 0;
    }
    if (out->kind == ROUT_SND) {
        e[2].dst = E_SND;
    } else if (out->kind == ROUT_OUT || out->kind == ROUT_LINK) {
        e[2].dst = E_OUT;
    } else if (out->kind == ROUT_MERGE && out->row < 2 && out->col <= ROUTE_COLS) {
        e[2].dst = E_MERGE;
        e[2].drow = out->row;
        e[2].dcol = out->col;
    } else {
        return 0;
    }
    return 1;
}

/* A strand is a run of cells one buffer passes: a row, or rows 1 and 2 in series. A joint is where another
   strand's signal is taken from it (a split) or mixed into it (a merge), before its position `pos`. */
struct joint {
    uint8_t strand, pos, other, row, merge, done;
};

struct strand {
    uint8_t used, first, len;               /* its cells: first .. first + len */
    uint8_t src, dst, row_in, row_out;      /* E_*, and the rows whose `in` / `out` hold its levels */
    uint8_t started, done, fed;             /* fed: a split has given it its signal */
    uint8_t next;                           /* position reached: the cells before it have run */
    uint8_t waiting;                        /* at `next`, its merges and splits still to do */
    uint8_t passed;                         /* the joints at `next` are done: the next segment ends after them */
    uint8_t tail;                           /* the segment after a joint at the very end comes next */
};

static void add_op(struct route_plan *pl, int kind, int a, int b, int row)
{
    if (pl->nop >= ROUTE_OPS)
        return;
    struct route_op *op = &pl->op[pl->nop++];
    op->kind = (uint8_t)kind;
    op->a = (uint8_t)a;
    op->b = (uint8_t)b;
    op->row = (uint8_t)row;
}

int route_plan(const struct preset_route *r, struct route_plan *pl)
{
    struct route_ends e[ROUTE_ROWS];
    memset(pl, 0, sizeof *pl);
    if (!route_ends(r, e) || r->split >= ROUTE_COLS || r->merge <= r->split || r->merge > ROUTE_COLS)
        return 0;

    struct strand st[ROUTE_ROWS];
    struct joint jt[4];
    int njt = 0, series = e[1].src == E_PREV;
    memset(st, 0, sizeof st);
    st[0].used = 1;
    st[0].first = 0;
    st[0].len = (uint8_t)(series ? 2 * ROUTE_COLS : ROUTE_COLS);
    st[0].src = e[0].src;
    st[0].row_in = 0;
    st[0].dst = series ? e[1].dst : e[0].dst;
    st[0].row_out = (uint8_t)(series ? 1 : 0);
    if (!series) {
        st[1].used = 1;
        st[1].first = ROUTE_COLS;
        st[1].len = ROUTE_COLS;
        st[1].src = e[1].src;
        st[1].dst = e[1].dst;
        st[1].row_in = st[1].row_out = 1;
        if (e[1].src == E_SPLIT)
            jt[njt++] = (struct joint){ 0, e[1].scol, 1, 1, 0, 0 };
        if (e[1].dst == E_MERGE)
            jt[njt++] = (struct joint){ 0, e[1].dcol, 1, 1, 1, 0 };
    }
    if (e[2].src != E_OFF) {
        st[2].used = 1;
        st[2].first = 2 * ROUTE_COLS;
        st[2].len = ROUTE_COLS;
        st[2].src = e[2].src;
        st[2].dst = e[2].dst;
        st[2].row_in = st[2].row_out = 2;
        /* a place in row 2 is in strand 0 after row 1's cells when they are in series */
        if (e[2].src == E_SPLIT) {
            int row = e[2].srow, in0 = row == 0 || series;
            jt[njt++] = (struct joint){ (uint8_t)(in0 ? 0 : 1),
                                        (uint8_t)(e[2].scol + (row == 1 && series ? ROUTE_COLS : 0)), 2, 2, 0, 0 };
        }
        if (e[2].dst == E_MERGE) {
            int row = e[2].drow, in0 = row == 0 || series;
            jt[njt++] = (struct joint){ (uint8_t)(in0 ? 0 : 1),
                                        (uint8_t)(e[2].dcol + (row == 1 && series ? ROUTE_COLS : 0)), 2, 2, 1, 0 };
        }
    }

    /* Each strand runs as far as it can: up to a merge whose strand has not ended yet, where the next strand
       takes over; then the first strand that can go on does (rows 1 and 2 before the third). A segment (a lane)
       ends at every position with a joint, also an empty one at either end, so the plain modes number theirs
       PRE, A, B, POST as ever. */
    for (int progress = 1; progress;) {
        progress = 0;
        for (int s = 0; s < ROUTE_ROWS; s++) {
            struct strand *t = &st[s];
            int moved = 0;
            if (!t->used || t->done)
                continue;
            if (!t->started) {
                if (t->src == E_SPLIT && !t->fed)
                    continue;
                if (t->src != E_SPLIT)
                    add_op(pl, ROP_SRC, s, t->src == E_IN ? RSRC_IN : t->src == E_RTN ? RSRC_RTN : RSRC_AUX,
                           t->row_in);
                t->started = 1;
                t->waiting = 0;
                moved = 1;
            }
            for (;;) {
                if (!t->waiting) {                  /* the cells up to the next joint, or the end */
                    int end = t->len, from = t->next + t->passed;
                    for (int j = 0; j < njt; j++)
                        if (jt[j].strand == s && jt[j].pos >= from && jt[j].pos < end)
                            end = jt[j].pos;
                    if (pl->nseg >= ROUTE_SEGS)
                        return 0;
                    struct route_seg *g = &pl->seg[pl->nseg];
                    g->first = (uint8_t)(t->first + t->next);
                    g->end = (uint8_t)(t->first + end);
                    g->strand = (uint8_t)s;
                    add_op(pl, ROP_RUN, s, pl->nseg++, 0);
                    t->next = (uint8_t)end;
                    t->waiting = 1;
                    t->passed = 0;
                    moved = 1;
                }
                int blocked = 0, joints = 0;        /* at a joint: the merges, then the splits */
                for (int j = 0; j < njt; j++)
                    if (jt[j].strand == s && jt[j].pos == t->next) {
                        joints++;
                        if (jt[j].merge && !jt[j].done && !st[jt[j].other].done)
                            blocked = 1;
                    }
                if (blocked)
                    break;
                for (int j = 0; j < njt; j++)
                    if (jt[j].strand == s && jt[j].pos == t->next && jt[j].merge && !jt[j].done) {
                        add_op(pl, ROP_MIX, s, jt[j].other, jt[j].row);
                        jt[j].done = 1;
                    }
                for (int j = 0; j < njt; j++)
                    if (jt[j].strand == s && jt[j].pos == t->next && !jt[j].merge && !jt[j].done) {
                        add_op(pl, ROP_TAP, s, jt[j].other, jt[j].row);
                        st[jt[j].other].fed = 1;
                        jt[j].done = 1;
                    }
                moved = 1;
                /* past the last cell, and past the (empty) segment after a joint at the very end: where it goes */
                if (t->next >= t->len && (!joints || t->tail)) {
                    if (t->dst == E_OUT)
                        add_op(pl, ROP_OUT, s, 0, t->row_out);
                    else if (t->dst == E_SND)
                        add_op(pl, ROP_SND, s, 0, t->row_out);
                    t->done = 1;
                    break;
                }
                if (t->next >= t->len)
                    t->tail = 1;
                t->passed = 1;
                t->waiting = 0;
            }
            if (moved) {
                progress = 1;
                break;
            }
        }
    }
    for (int s = 0; s < ROUTE_ROWS; s++)
        if (st[s].used && !st[s].done) {            /* a loop: a strand waits for one that waits for it */
            memset(pl, 0, sizeof *pl);
            return 0;
        }
    pl->rows = (uint8_t)(st[2].used ? 3 : 2);
    pl->series = (uint8_t)(!st[1].used && !st[2].used && st[0].src == E_IN && st[0].dst == E_OUT &&
                           !r->in[0].att && !r->out[1].att && !r->out[1].pan);
    return 1;
}

/* ---------------------------------------------------------------- the grid */

int route_lane(const struct preset_route *r, int cell)
{
    if (cell < 0 || cell >= ROUTE_CELLS)
        return ROUTE_HIDDEN;
    if (route_plain(r)) {
        if (cell >= ROUTE_CELLS_V1)
            return ROUTE_HIDDEN;
        if (r->mode == ROUTE_SERIAL)
            return ROUTE_PRE;
        int col = cell % ROUTE_COLS;
        if (cell >= ROUTE_COLS)
            return ROUTE_B;
        return col < r->split ? ROUTE_PRE : col < route_lanes_end(r) ? ROUTE_A : ROUTE_POST;
    }
    struct route_plan pl;
    if (!route_plan(r, &pl))
        return ROUTE_HIDDEN;
    for (int i = 0; i < pl.nseg; i++)
        if (cell >= pl.seg[i].first && cell < pl.seg[i].end)
            return i;
    return ROUTE_HIDDEN;
}

int route_path(const struct preset_route *r, int8_t out[ROUTE_CELLS])
{
    int n = 0;
    if (!route_plain(r)) {
        struct route_plan pl;
        if (!route_plan(r, &pl))
            return 0;
        for (int i = 0; i < pl.nseg; i++)
            for (int c = pl.seg[i].first; c < pl.seg[i].end; c++)
                out[n++] = (int8_t)c;
        return n;
    }
    if (r->mode == ROUTE_SERIAL) {
        for (int c = 0; c < ROUTE_CELLS_V1; c++)
            out[n++] = (int8_t)c;
        return n;
    }
    int end = route_lanes_end(r);
    for (int c = 0; c < end; c++)                       /* PRE and lane A */
        out[n++] = (int8_t)c;
    for (int c = 0; c < ROUTE_COLS; c++)                /* lane B: the second row */
        out[n++] = (int8_t)(ROUTE_COLS + c);
    for (int c = end; c < ROUTE_COLS; c++)              /* POST */
        out[n++] = (int8_t)c;
    return n;
}

int route_slot_at(const struct preset *p, int cell)
{
    if (cell < 0)
        return -1;
    for (int s = 0; s < PRESET_SLOTS; s++)
        if (p->route.cell[s] == cell && p->slot[s].menu >= 0)
            return s;
    return -1;
}

void route_view(const struct preset *p, const struct preset_route *r, struct route_view *v)
{
    struct route_ends e[ROUTE_ROWS];
    uint32_t used = 0;
    memset(v, -1, sizeof *v);
    v->rows = (int8_t)route_rows(r);
    v->packed = v->rows == 2 && route_ends(r, e) && e[1].src == REND_PREV;
    v->n = 0;
    for (int s = 0; s < PRESET_SLOTS; s++)
        if (r->cell[s] >= 0 && p->slot[s].menu >= 0)
            used |= 1u << r->cell[s];
    if (v->packed) {
        int add = 0;
        for (int c = 0; c < ROUTE_CELLS_V1; c++)
            if (used & 1u << c) {
                v->place[c] = v->n;
                v->cell[v->n++] = (int8_t)c;
                add = c + 1;
            }
        if (v->n < ROUTE_CELLS_V1) {
            if (add == ROUTE_CELLS_V1)              /* the last cell is taken: the last gap */
                do
                    add--;
                while (used & 1u << add);
            v->place[add] = v->n;
            v->cell[v->n++] = (int8_t)add;
        }
        v->rows = v->n > ROUTE_COLS ? 2 : 1;
        return;
    }
    int8_t add[ROUTE_LANES];
    int done = 0;
    memset(add, -1, sizeof add);
    for (int c = ROUTE_CELLS - 1; c >= 0; c--) {    /* from the end back to the first block before an empty cell */
        int lane = route_lane(r, c);
        v->cell[c] = (int8_t)c;
        if (lane == ROUTE_HIDDEN)
            continue;
        if (used & 1u << c) {
            v->place[c] = (int8_t)c;
            if (add[lane] >= 0)
                done |= 1 << lane;
        } else if (!(done & 1 << lane)) {
            add[lane] = (int8_t)c;
        }
    }
    for (int l = 0; l < ROUTE_LANES; l++)
        if (add[l] >= 0)
            v->place[add[l]] = add[l];
}

void route_counts(const struct preset *p, uint8_t counts[ROUTE_LANES])
{
    memset(counts, 0, ROUTE_LANES);
    for (int pos = 0; pos < p->count; pos++) {
        int slot = p->order[pos];
        int lane = slot >= 0 && slot < PRESET_SLOTS ? route_lane(&p->route, p->route.cell[slot]) : ROUTE_HIDDEN;
        counts[lane < 0 ? ROUTE_PRE : lane]++;
    }
}

void route_apply_order(struct preset *p)
{
    int8_t path[ROUTE_CELLS];
    int n = route_path(&p->route, path), count = 0;
    for (int i = 0; i < n; i++) {
        int slot = route_slot_at(p, path[i]);
        if (slot >= 0)
            p->order[count++] = (int8_t)slot;
    }
    for (int i = count; i < PRESET_SLOTS; i++)
        p->order[i] = -1;
    p->count = (uint8_t)count;
}

void route_lanes_clear(struct preset_route *r)
{
    memset(r->in, 0, sizeof r->in);
    memset(r->out, 0, sizeof r->out);
    memset(r->joint3, 0, sizeof r->joint3);
}

/* the blocks keep their lanes (a block without a usable cell joins the lane of the one before it) and are
   packed from the start of each lane in chain order; when a lane overflows the chain goes back to series */
static void repack(struct preset *p, const uint8_t valid[PRESET_SLOTS])
{
    struct preset_route *r = &p->route;
    int8_t path[ROUTE_CELLS], lane_cells[ROUTE_LANES][ROUTE_CELLS];
    int n = route_path(r, path), lane_n[ROUTE_LANES] = { 0 }, used[ROUTE_LANES] = { 0 };
    for (int i = 0; i < n; i++) {
        int l = route_lane(r, path[i]);
        lane_cells[l][lane_n[l]++] = path[i];
    }
    int8_t lane_of[PRESET_SLOTS];
    int prev = 0;                                       /* the first lane with cells */
    while (prev < ROUTE_LANES - 1 && !lane_n[prev])
        prev++;
    for (int pos = 0; pos < p->count; pos++) {
        int slot = p->order[pos];
        int l = valid[slot] ? route_lane(r, r->cell[slot]) : prev;
        if (l < prev)
            l = prev;
        lane_of[pos] = (int8_t)l;
        prev = l;
    }
    for (int pos = 0; pos < p->count; pos++) {
        int l = lane_of[pos];
        if (used[l] >= lane_n[l]) {                     /* does not fit: series, in order */
            struct preset_route keep = *r;
            preset_route_default(p, r);
            r->stored = keep.stored;
            r->split = keep.split;
            r->merge = keep.merge;
            memcpy(r->joint, keep.joint, sizeof r->joint);
            return;
        }
        r->cell[p->order[pos]] = lane_cells[l][used[l]++];
    }
}

void route_fit(struct preset *p)
{
    struct preset_route *r = &p->route;
    if (r->mode >= ROUTE_MODES || r->split >= ROUTE_COLS || r->merge <= r->split || r->merge > ROUTE_COLS) {
        preset_route_default(p, r);
        return;
    }
    struct route_plan pl;
    if (!route_plain(r) && !route_plan(r, &pl))         /* lanes that cannot be played: the plain mode */
        route_lanes_clear(r);
    normalise(r);
    uint8_t in_chain[PRESET_SLOTS] = { 0 }, valid[PRESET_SLOTS] = { 0 };
    for (int pos = 0; pos < p->count; pos++)
        if (p->order[pos] >= 0 && p->order[pos] < PRESET_SLOTS)
            in_chain[p->order[pos]] = 1;
    uint32_t seen = 0;
    int ok = 1;
    for (int s = 0; s < PRESET_SLOTS; s++) {
        if (!in_chain[s]) {
            r->cell[s] = -1;
            continue;
        }
        int c = r->cell[s];
        if (route_lane(r, c) == ROUTE_HIDDEN || (seen & (1u << c))) {
            ok = 0;
            continue;
        }
        seen |= 1u << c;
        valid[s] = 1;
    }
    if (ok) {
        int8_t order[PRESET_SLOTS];
        int count = p->count;
        memcpy(order, p->order, sizeof order);
        route_apply_order(p);
        if (p->count == count && memcmp(order, p->order, (size_t)count) == 0)
            return;
        memcpy(p->order, order, sizeof order);          /* changed by position: keep that order */
        p->count = (uint8_t)count;
    }
    repack(p, valid);
}

int route_lane_cells(const struct preset_route *r, int lane, int8_t out[ROUTE_CELLS])
{
    int8_t path[ROUTE_CELLS];
    int n = route_path(r, path), k = 0;
    for (int i = 0; i < n; i++)
        if (route_lane(r, path[i]) == lane)
            out[k++] = path[i];
    return k;
}

int route_insert(const struct preset *p, struct preset_route *r, int slot, int lane, int at)
{
    if (slot < 0 || slot >= PRESET_SLOTS || p->slot[slot].menu < 0 || r->cell[slot] < 0)
        return ROUTE_INSERT_NONE;
    int8_t cells[ROUTE_CELLS], occ[ROUTE_CELLS];
    int n = route_lane_cells(r, lane, cells), o = -1;
    if (!n || at < 0 || at > n)
        return ROUTE_INSERT_NONE;
    for (int i = 0; i < n; i++) {
        occ[i] = -1;
        for (int s = 0; s < PRESET_SLOTS; s++)
            if (r->cell[s] == cells[i] && p->slot[s].menu >= 0)
                occ[i] = (int8_t)s;
        if (occ[i] == slot)
            o = i;
    }
    if (o >= 0 && (at == o || at == o + 1))  /* the gaps either side of it */
        return ROUTE_INSERT_NONE;
    int8_t was[ROUTE_CELLS];
    memcpy(was, occ, sizeof was);
    if (o >= 0)                             /* it leaves its cell first */
        occ[o] = -1;
    if (at > 0 && occ[at - 1] < 0) {        /* an empty cell beside the gap */
        occ[at - 1] = (int8_t)slot;
    } else if (at < n && occ[at] < 0) {
        occ[at] = (int8_t)slot;
    } else {
        int h = at;
        while (h < n && occ[h] >= 0)
            h++;
        if (h < n) {                        /* the blocks from `at` on move one cell on */
            for (int i = h; i > at; i--)
                occ[i] = occ[i - 1];
            occ[at] = (int8_t)slot;
        } else {
            h = at - 1;
            while (h >= 0 && occ[h] >= 0)
                h--;
            if (h < 0)
                return ROUTE_INSERT_FULL;
            for (int i = h; i < at - 1; i++)    /* else the ones before move one cell back */
                occ[i] = occ[i + 1];
            occ[at - 1] = (int8_t)slot;
        }
    }
    if (memcmp(was, occ, (size_t)n) == 0)
        return ROUTE_INSERT_NONE;
    for (int i = 0; i < n; i++)
        if (occ[i] >= 0)
            r->cell[occ[i]] = cells[i];
    return ROUTE_INSERT_OK;
}

void route_split_range(const struct preset *p, int *lo, int *hi)
{
    *lo = 0;
    *hi = p->route.mode == ROUTE_DUAL || p->route.out[1].kind != ROUT_LINK ? ROUTE_COLS - 1 : p->route.merge - 1;
}

void route_merge_range(const struct preset *p, int *lo, int *hi)
{
    *lo = p->route.in[1].kind != RIN_LINK ? 1 : p->route.split + 1;
    *hi = ROUTE_COLS;
}

int route_mode_holds(const struct preset_route *r)
{
    return r->in[1].kind == RIN_LINK && r->out[0].kind == ROUT_LINK && r->out[1].kind == ROUT_LINK;
}

/* nothing is kept where it does nothing: row 1's destination while row 2 goes on from it, a level on an end that
   is a link, a pan away from the outputs */
static void normalise(struct preset_route *r)
{
    struct route_ends e[ROUTE_ROWS];
    if (!route_ends(r, e))
        return;
    if (e[0].dst == E_NEXT)
        memset(&r->out[0], 0, sizeof r->out[0]);
    for (int row = 0; row < ROUTE_ROWS; row++) {
        if (e[row].src != E_IN && e[row].src != E_RTN && e[row].src != E_AUX)
            r->in[row].att = 0;
        if (e[row].dst != E_OUT)
            r->out[row].pan = 0;
        if (e[row].dst != E_OUT && e[row].dst != E_SND)
            r->out[row].att = 0;
    }
}

/* a change that leaves blocks in cells no lane has, or that cannot be played, is not made */
static int settle(struct preset *p, const struct preset_route *was)
{
    struct route_plan pl;
    normalise(&p->route);
    int ok = route_plain(&p->route) || route_plan(&p->route, &pl);
    for (int s = 0; ok && s < PRESET_SLOTS; s++)
        if (p->slot[s].menu >= 0 && p->route.cell[s] >= 0 && route_lane(&p->route, p->route.cell[s]) == ROUTE_HIDDEN)
            ok = 0;
    if (!ok) {
        p->route = *was;
        return 0;
    }
    if (memcmp(&p->route, was, sizeof *was) == 0)
        return 0;
    route_apply_order(p);
    return 1;
}

int route_set(struct preset *p, int mode, int split, int merge)
{
    struct preset_route *r = &p->route, was = *r;
    if (mode < 0 || mode >= ROUTE_MODES)
        return 0;
    if (mode == ROUTE_SERIAL) {
        split = r->split;
        merge = r->merge;
    } else {
        if (mode == ROUTE_PARALLEL) {
            if (merge > ROUTE_COLS)
                merge = ROUTE_COLS;
            if (merge < split + 1)
                merge = split + 1;
            if (merge > ROUTE_COLS)
                merge = ROUTE_COLS;
            if (split >= merge)
                split = merge - 1;
        } else if (merge <= split) {
            merge = split + 1;                          /* not drawn in dual mode, kept for going back */
        }
        if (split > ROUTE_COLS - 1)
            split = ROUTE_COLS - 1;
        if (split < 0)
            split = 0;
    }
    if (r->mode == mode && r->split == split && r->merge == merge)
        return 0;
    r->mode = (uint8_t)mode;
    r->split = (uint8_t)split;
    r->merge = (uint8_t)merge;
    if (route_plain(r)) {
        route_apply_order(p);
        return 1;
    }
    if (settle(p, &was))
        return 1;
    if (was.mode == mode)                               /* a joint moved to where the third row cannot follow */
        return 0;
    /* another mode: the third row lets go of the rows it hung on rather than refuse the mode */
    r->mode = (uint8_t)mode;
    r->split = (uint8_t)split;
    r->merge = (uint8_t)merge;
    if (r->in[2].kind == RIN_SPLIT)
        r->in[2].kind = RIN_IN;
    if (r->out[2].kind == ROUT_MERGE)
        r->out[2].kind = ROUT_OUT;
    return settle(p, &was);
}

/* Where the third row ends while it stands beside the others: mixed into the end of the chain (row 2's in
   series); in dual mode, where each row has an output of its own, in both outputs. 0 = r is out of range. */
static int third_beside(const struct preset_route *r, struct route_out_end *out)
{
    struct route_ends e[ROUTE_ROWS];
    memset(out, 0, sizeof *out);
    if (!route_ends(r, e))
        return 0;
    if (r->mode != ROUTE_DUAL || e[1].src == E_PREV) {
        out->kind = ROUT_MERGE;
        out->row = (uint8_t)(e[1].src == E_PREV);
        out->col = ROUTE_COLS;
    }
    return 1;
}

int route_set_mode(struct preset *p, int mode)
{
    struct preset_route *r = &p->route, was = *r, next;
    struct route_out_end beside;
    if (mode < 0 || mode >= ROUTE_MODES)
        return 0;
    /* a third row still where route_third put it stays beside the others in the new mode too */
    int follows = r->in[2].kind == RIN_SPLIT && !r->in[2].row && !r->in[2].col && third_beside(r, &beside) &&
                  beside.kind == r->out[2].kind && beside.row == r->out[2].row && beside.col == r->out[2].col;
    r->in[1].kind = RIN_LINK;
    r->out[0].kind = ROUT_LINK;
    r->out[1].kind = ROUT_LINK;
    next = *r;
    next.mode = (uint8_t)mode;
    if (follows && third_beside(&next, &beside)) {
        r->out[2].kind = beside.kind;
        r->out[2].row = beside.row;
        r->out[2].col = beside.col;
    }
    int linked = memcmp(&was, r, sizeof was) != 0;
    if (route_set(p, mode, r->split, r->merge)) {
        normalise(r);
        return 1;
    }
    return linked ? settle(p, &was) : 0;         /* the mode it had: the links alone */
}

int route_set_in(struct preset *p, int row, int kind, int from, int col)
{
    struct preset_route *r = &p->route, was = *r;
    if (row < 0 || row >= ROUTE_ROWS || kind < 0 || kind >= RIN_KINDS || (kind == RIN_SPLIT && row != 2))
        return 0;
    struct route_in_end *in = &r->in[row];
    if (row == 2 && in->kind == RIN_LINK && kind != RIN_LINK) {     /* the row comes into use: as a new one */
        static const uint8_t joints[JOINT_PARAMS] = { 50, 100, 100, 50, 50, 50 };
        memcpy(r->joint3, joints, sizeof joints);
        memset(&r->out[2], 0, sizeof r->out[2]);
        in->att = 0;
    }
    in->kind = (uint8_t)kind;
    in->row = in->col = 0;
    if (kind == RIN_SPLIT) {
        in->row = (uint8_t)(from == 1 ? 1 : 0);
        in->col = (uint8_t)(col < 0 ? 0 : col > ROUTE_COLS ? ROUTE_COLS : col);
    }
    if (row == 2 && kind == RIN_LINK) {                 /* off: nothing of it is kept */
        memset(in, 0, sizeof *in);
        memset(&r->out[2], 0, sizeof r->out[2]);
        memset(r->joint3, 0, sizeof r->joint3);
    }
    return settle(p, &was);
}

int route_set_out(struct preset *p, int row, int kind, int to, int col)
{
    struct preset_route *r = &p->route, was = *r;
    if (row < 0 || row >= ROUTE_ROWS || kind < 0 || kind >= ROUT_KINDS || (kind == ROUT_MERGE && row != 2) ||
        (row == 2 && r->in[2].kind == RIN_LINK))
        return 0;
    struct route_out_end *out = &r->out[row];
    out->kind = (uint8_t)kind;
    out->row = out->col = 0;
    if (kind == ROUT_MERGE) {
        out->row = (uint8_t)(to == 1 ? 1 : 0);
        out->col = (uint8_t)(col < 0 ? 0 : col > ROUTE_COLS ? ROUTE_COLS : col);
    }
    return settle(p, &was);
}

int route_third(struct preset *p, int on)
{
    struct preset_route *r = &p->route, was = *r;
    if (!on)
        return route_set_in(p, 2, RIN_LINK, 0, 0);
    if (r->in[2].kind != RIN_LINK)
        return 0;
    static const uint8_t joints[JOINT_PARAMS] = { 50, 100, 100, 50, 50, 50 };
    struct route_out_end beside;
    if (!third_beside(r, &beside))
        return 0;
    memcpy(r->joint3, joints, sizeof joints);
    r->in[2] = (struct route_in_end){ RIN_SPLIT, 0, 0, 0 };
    r->out[2] = beside;
    return settle(p, &was);
}

int route_out_pan(const struct preset_route *r, int row)
{
    if (row < 0 || row >= ROUTE_ROWS)
        return 50;
    if (r->out[row].pan)
        return r->out[row].pan - 1 > 100 ? 100 : r->out[row].pan - 1;
    /* the mode's: dual L / R while both rows go to the outputs, each on its side */
    if (r->mode == ROUTE_DUAL && row < 2 && r->out[0].kind != ROUT_SND && r->out[1].kind != ROUT_SND)
        return row ? 100 : 0;
    return 50;
}

int route_param(const struct preset_route *r, int id)
{
    if (id >= RP_JOINT && id < RP_JOINT + JOINT_PARAMS)
        return r->joint[id - RP_JOINT];
    if (id >= RP_JOINT3 && id < RP_JOINT3 + JOINT_PARAMS)
        return r->joint3[id - RP_JOINT3];
    if (id >= RP_IN_LEVEL && id < RP_IN_LEVEL + ROUTE_ROWS)
        return 100 - (r->in[id - RP_IN_LEVEL].att > 100 ? 100 : r->in[id - RP_IN_LEVEL].att);
    if (id >= RP_OUT_LEVEL && id < RP_OUT_LEVEL + ROUTE_ROWS)
        return 100 - (r->out[id - RP_OUT_LEVEL].att > 100 ? 100 : r->out[id - RP_OUT_LEVEL].att);
    if (id >= RP_OUT_PAN && id < RP_OUT_PAN + ROUTE_ROWS)
        return route_out_pan(r, id - RP_OUT_PAN);
    return 0;
}

int route_param_set(struct preset_route *r, int id, int value)
{
    if (id < 0 || id >= ROUTE_PARAMS)
        return 0;
    value = value < 0 ? 0 : value > 100 ? 100 : value;
    if (route_param(r, id) == value || (id >= RP_IN_LEVEL && !route_param_live(r, id)))
        return 0;                                       /* a level or a pan that would do nothing is not kept */
    if (id < RP_JOINT3)
        r->joint[id - RP_JOINT] = (uint8_t)value;
    else if (id < RP_IN_LEVEL)
        r->joint3[id - RP_JOINT3] = (uint8_t)value;
    else if (id < RP_OUT_LEVEL)
        r->in[id - RP_IN_LEVEL].att = (uint8_t)(100 - value);
    else if (id < RP_OUT_PAN)
        r->out[id - RP_OUT_LEVEL].att = (uint8_t)(100 - value);
    else
        r->out[id - RP_OUT_PAN].pan = (uint8_t)(value + 1);
    return 1;
}

int route_param_live(const struct preset_route *r, int id)
{
    struct route_ends e[ROUTE_ROWS];
    if (id < 0 || id >= ROUTE_PARAMS || !route_ends(r, e))
        return 0;
    if (id < RP_JOINT3) {                               /* the mode's split (three) and merge (three) */
        int merge = id - RP_JOINT >= JOINT_MIX;
        return merge ? e[1].dst == E_MERGE : e[1].src == E_SPLIT;
    }
    if (id < RP_IN_LEVEL)
        return id - RP_JOINT3 >= JOINT_MIX ? e[2].dst == E_MERGE : e[2].src == E_SPLIT;
    if (id < RP_OUT_LEVEL) {
        int src = e[id - RP_IN_LEVEL].src;
        return src == E_IN || src == E_RTN || src == E_AUX;
    }
    /* in series the chain's end is row 2's */
    int row = id < RP_OUT_PAN ? id - RP_OUT_LEVEL : id - RP_OUT_PAN, dst = e[row].dst;
    if (row == 2 && e[2].src == E_OFF)
        return 0;
    return id < RP_OUT_PAN ? dst == E_OUT || dst == E_SND : dst == E_OUT;
}
