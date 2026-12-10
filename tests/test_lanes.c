/* Lanes (model/route.c route_plan, model/route_prog.c, engine/chain_prog.c): the plain modes are the plans and
   the sound they always were; rows with inputs and outputs of their own and the third row. */
#include "engine/chain.h"
#include "fw/wv_preset.h"
#include "model/route.h"
#include "platform/audio.h"
#include "test.h"
#include <string.h>

#define N (2 * AUDIO_FRAMES)

static uint32_t seed = 12345;

static uint32_t rnd(void)
{
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
}

static float noise(void)
{
    return (float)(int)(rnd() % 20001u - 10000u) * 1e-4f;
}

/* blocks (menu 1) in the given cells, slot i in cells[i] */
static void grid(struct preset *p, const int8_t *cells, int n, int mode, int split, int merge)
{
    preset_clear(p, "L");
    for (int i = 0; i < n; i++) {
        p->slot[i].menu = 1;
        p->route.cell[i] = cells[i];
    }
    p->route.mode = (uint8_t)mode;
    p->route.split = (uint8_t)split;
    p->route.merge = (uint8_t)merge;
    route_apply_order(p);
}

/* the plan's steps as letters: S source, R run, T tap, M mix, O out, N send */
static const char *steps(const struct route_plan *pl)
{
    static char s[ROUTE_OPS + 1];
    for (int i = 0; i < pl->nop; i++)
        s[i] = "SRTMON"[pl->op[i].kind];
    s[pl->nop] = 0;
    return s;
}

static int seg_is(const struct route_plan *pl, int i, int first, int end)
{
    return i < pl->nseg && pl->seg[i].first == first && pl->seg[i].end == end;
}

/* ---------------------------------------------------------------- blocks that are not modules */

struct fake {
    int pos;                                /* chain position of the next block */
};

/* position k's block: a gain, a little of the side chain, and the two sides crossed on odd positions */
static void fake_span(void *ctx, int n, float *io, float *aux)
{
    struct fake *f = ctx;
    for (int end = f->pos + n; f->pos < end; f->pos++) {
        float g = 0.5f + 0.07f * (float)f->pos, k = 0.01f * (float)(f->pos + 1);
        for (int i = 0; i < N; i += 2) {
            float l = io[i] * g + aux[i] * k, r = io[i + 1] * g - aux[i + 1] * k;
            io[i] = f->pos & 1 ? r : l;
            io[i + 1] = f->pos & 1 ? l : r;
        }
    }
}

static float clamp1(float v)
{
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

/* the engine's lanes as they were before the steps (engine/chain.c process_lanes and chain_set_route) */
static void old_lanes(int mode, const uint8_t lane_n[4], const uint8_t joint[JOINT_PARAMS], float *io, float *aux)
{
    static float split[N], lane_a[N];
    float bal = joint[JOINT_BALANCE], mix = joint[JOINT_MIX] * 0.01f;
    float pa = joint[JOINT_PAN_A], pb = joint[JOINT_PAN_B];
    float in_a = clamp1((100.0f - bal) / 50.0f) * joint[JOINT_LEVEL_A] * 0.01f;
    float in_b = clamp1(bal / 50.0f) * joint[JOINT_LEVEL_B] * 0.01f;
    float a_l = (1.0f - mix) * clamp1((100.0f - pa) / 50.0f), a_r = (1.0f - mix) * clamp1(pa / 50.0f);
    float b_l = mix * clamp1((100.0f - pb) / 50.0f), b_r = mix * clamp1(pb / 50.0f);
    struct fake f = { 0 };
    fake_span(&f, lane_n[0], io, aux);
    for (int i = 0; i < N; i++) {
        split[i] = io[i];
        io[i] = split[i] * in_a;
    }
    fake_span(&f, lane_n[1], io, aux);
    for (int i = 0; i < N; i++) {
        lane_a[i] = io[i];
        io[i] = split[i] * in_b;
    }
    fake_span(&f, lane_n[2], io, aux);
    if (mode == ROUTE_DUAL) {
        for (int i = 0; i < N; i += 2)
            io[i] = lane_a[i];
    } else {
        for (int i = 0; i < N; i += 2) {
            float al = lane_a[i], ar = lane_a[i + 1], bl = io[i], br = io[i + 1];
            io[i] = al * a_l + bl * b_l;
            io[i + 1] = ar * a_r + br * b_r;
        }
        fake_span(&f, lane_n[3], io, aux);
    }
}

static float in_[N], aux_[N], ret_[N], auxin_[N], send_[N], io_[N], ref_[N];
static float *extra_[CHAIN_EXTRA] = { send_, ret_, auxin_, 0, 0 };

static void fill(void)
{
    for (int i = 0; i < N; i++) {
        in_[i] = noise();
        ret_[i] = noise();
        auxin_[i] = noise();
        aux_[i] = in_[i] + ret_[i];
        send_[i] = 0.0f;
    }
    memcpy(io_, in_, sizeof io_);
}

static void play(const struct preset *p)
{
    struct chain_prog prog;
    struct fake f = { 0 };
    route_program(p, &prog);
    chain_prog_run(&prog, io_, aux_, extra_, AUDIO_FRAMES, fake_span, &f);
}

/* ---------------------------------------------------------------- the plain modes */

static void test_plain(void)
{
    static struct preset p;
    struct route_plan pl;
    static const int8_t cells[] = { 0, 2, 3, ROUTE_COLS + 2, 4, 5 };

    grid(&p, cells, 6, ROUTE_SERIAL, 2, 4);
    CHECK(route_plan(&p.route, &pl) && pl.series && pl.rows == 2 && pl.nseg == 1 && seg_is(&pl, 0, 0, 12),
          "series: one lane of both rows, played as ever (%s)", steps(&pl));
    struct chain_prog prog;
    route_program(&p, &prog);
    CHECK(prog.n == 0, "series: no steps for the engine");

    grid(&p, cells, 6, ROUTE_PARALLEL, 2, 4);
    CHECK(route_plan(&p.route, &pl) && !pl.series && strcmp(steps(&pl), "SRTRRMRO") == 0, "parallel steps (%s)",
          steps(&pl));
    CHECK(pl.nseg == 4 && seg_is(&pl, ROUTE_PRE, 0, 2) && seg_is(&pl, ROUTE_A, 2, 4) && seg_is(&pl, ROUTE_B, 6, 12) &&
          seg_is(&pl, ROUTE_POST, 4, 6), "parallel lanes: PRE, A, B, POST");
    route_program(&p, &prog);
    CHECK(prog.n == 8 && prog.op[1].n == 1 && prog.op[3].n == 2 && prog.op[4].n == 1 && prog.op[6].n == 2 &&
          prog.sources == 1u << CSRC_IN, "parallel: the blocks of each lane");

    grid(&p, cells, 6, ROUTE_PARALLEL, 0, 6);
    CHECK(route_plan(&p.route, &pl) && pl.nseg == 4 && seg_is(&pl, ROUTE_PRE, 0, 0) && seg_is(&pl, ROUTE_A, 0, 6) &&
          seg_is(&pl, ROUTE_B, 6, 12) && seg_is(&pl, ROUTE_POST, 6, 6), "split at the start, merge at the end");

    grid(&p, cells, 6, ROUTE_DUAL, 3, 5);
    CHECK(route_plan(&p.route, &pl) && strcmp(steps(&pl), "SRTRORO") == 0 && pl.nseg == 3 && seg_is(&pl, 0, 0, 3) &&
          seg_is(&pl, 1, 3, 6) && seg_is(&pl, 2, 6, 12), "dual steps and lanes (%s)", steps(&pl));
    CHECK(route_out_pan(&p.route, 0) == 0 && route_out_pan(&p.route, 1) == 100, "dual: row 1 left, row 2 right");

    /* every plain routing: the plan's lanes are the ones the grid has always had */
    int bad = 0;
    for (int mode = 0; mode < ROUTE_MODES; mode++)
        for (int split = 0; split < ROUTE_COLS; split++)
            for (int merge = split + 1; merge <= ROUTE_COLS; merge++) {
                grid(&p, cells, 6, mode, split, merge);
                if (!route_plan(&p.route, &pl)) {
                    bad++;
                    continue;
                }
                for (int c = 0; c < ROUTE_CELLS; c++) {
                    int lane = ROUTE_HIDDEN;
                    for (int i = 0; i < pl.nseg; i++)
                        if (c >= pl.seg[i].first && c < pl.seg[i].end)
                            lane = i;
                    bad += lane != route_lane(&p.route, c);
                }
            }
    CHECK(bad == 0, "the plans' lanes = the grid's in every mode, split and merge (%d differ)", bad);

    /* the sound: bit for bit what the engine's lanes gave, for random chains and joints */
    int differ = 0, runs = 0;
    for (int t = 0; t < 400; t++) {
        int mode = 1 + (int)(rnd() % 2), split = (int)(rnd() % ROUTE_COLS);
        int merge = split + 1 + (int)(rnd() % (unsigned)(ROUTE_COLS - split));
        int8_t at[PRESET_SLOTS], n = 0;
        for (int c = 0; c < ROUTE_CELLS_V1 && n < PRESET_SLOTS; c++)
            if (rnd() % 3)
                at[n++] = (int8_t)c;
        grid(&p, at, n, mode, split, merge);
        for (int k = 0; k < JOINT_PARAMS; k++)
            p.route.joint[k] = (uint8_t)(t < 20 ? (k == 0 || k > 2 ? 50 : 100) : rnd() % 101u);
        uint8_t lanes[ROUTE_LANES];
        route_counts(&p, lanes);
        fill();
        memcpy(ref_, in_, sizeof ref_);
        old_lanes(mode, lanes, p.route.joint, ref_, aux_);
        play(&p);
        differ += memcmp(ref_, io_, sizeof ref_) != 0;
        runs++;
    }
    CHECK(differ == 0, "parallel and dual: the same samples as before on %d random chains (%d differ)", runs, differ);
}

/* ---------------------------------------------------------------- rows of their own */

static void test_rows(void)
{
    static struct preset p;
    struct route_plan pl;
    static const int8_t none[1] = { 0 };

    /* two inputs, each row to the outputs: no blocks, so the sums are plain */
    grid(&p, none, 0, ROUTE_PARALLEL, 2, 4);
    CHECK(route_plain(&p.route) && route_rows(&p.route) == 2, "a new preset: plain, two rows");
    CHECK(route_set_in(&p, 1, RIN_RTN, 0, 0) && route_set_out(&p, 1, ROUT_OUT, 0, 0) && !route_plain(&p.route),
          "row 2 from the FX return to the outputs");
    CHECK(route_plan(&p.route, &pl) && strcmp(steps(&pl), "SROSRO") == 0 && pl.nseg == 2 && seg_is(&pl, 0, 0, 6) &&
          seg_is(&pl, 1, 6, 12), "two rows side by side (%s)", steps(&pl));
    fill();
    play(&p);
    int ok = 1;
    for (int i = 0; i < N; i++)
        ok &= io_[i] == in_[i] + ret_[i];
    CHECK(ok, "guitar + FX return at the outputs");

    /* row 1 to the FX send at half level, row 2 (the AUX IN) alone at the outputs, panned left */
    CHECK(route_set_out(&p, 0, ROUT_SND, 0, 0) && route_set_in(&p, 1, RIN_AUX, 0, 0), "row 1 to the send, row 2 the AUX");
    route_param_set(&p.route, RP_OUT_LEVEL + 0, 50);
    route_param_set(&p.route, RP_OUT_PAN + 1, 0);
    CHECK(route_param(&p.route, RP_OUT_LEVEL + 0) == 50 && route_param(&p.route, RP_OUT_PAN + 1) == 0 &&
          route_param(&p.route, RP_OUT_PAN + 0) == 50, "levels and pans read back");
    fill();
    play(&p);
    ok = 1;
    for (int i = 0; i < N; i += 2) {
        float m = (in_[i] + in_[i + 1]) * 0.5f * 0.5f;
        ok &= send_[i] == m && send_[i + 1] == m && io_[i] == auxin_[i] && io_[i + 1] == 0.0f;
    }
    CHECK(ok, "the guitar's mean in the send, the AUX's left at the left output, nothing right");
    struct chain_prog prog;
    route_program(&p, &prog);
    CHECK(prog.sources == ((1u << CSRC_IN) | (1u << CSRC_AUX)), "the engine knows the AUX IN is in a row");

    /* series with the whole chain to the send */
    grid(&p, none, 0, ROUTE_SERIAL, 2, 4);
    CHECK(route_set_out(&p, 1, ROUT_SND, 0, 0) && route_plan(&p.route, &pl) && !pl.series &&
          strcmp(steps(&pl), "SRN") == 0, "series into the send (%s)", steps(&pl));
    CHECK(route_set_out(&p, 1, ROUT_LINK, 0, 0) && route_plain(&p.route) && route_plan(&p.route, &pl) && pl.series,
          "and back to the plain series");

    /* in series a row of its own needs the mode's link gone: row 2 from the return leaves row 1 its own output */
    CHECK(route_set_in(&p, 1, RIN_RTN, 0, 0) && route_plan(&p.route, &pl) && strcmp(steps(&pl), "SROSRO") == 0,
          "series, row 2 from the return: two rows (%s)", steps(&pl));

    /* the keys: a row from the return keys on it, and the guitar's rows on the guitar alone then */
    static const int8_t two[] = { 0, ROUTE_COLS };
    grid(&p, two, 2, ROUTE_DUAL, 0, 6);
    route_set_in(&p, 1, RIN_RTN, 0, 0);
    fill();
    play(&p);
    ok = 1;
    for (int i = 0; i < N; i += 2) {
        /* position 0 on the guitar (key = guitar), position 1 on the return (key = return; sides crossed) */
        float l0 = in_[i] * 0.5f + in_[i] * 0.01f;
        float r1 = ret_[i] * (0.5f + 0.07f * 1.0f) + ret_[i] * (0.01f * 2.0f);
        ok &= io_[i] == l0 && io_[i + 1] == r1;
    }
    CHECK(ok, "each row's blocks key on the input the row started from");
}

/* ---------------------------------------------------------------- the third row */

static void test_third(void)
{
    static struct preset p;
    struct route_plan pl;
    static const int8_t cells[] = { 0, 2, 3, ROUTE_COLS + 2, 4, 5 };

    grid(&p, cells, 6, ROUTE_PARALLEL, 1, 5);
    CHECK(route_lane(&p.route, 2 * ROUTE_COLS) == ROUTE_HIDDEN, "the third row is off: its cells are no lane");
    CHECK(route_set_in(&p, 2, RIN_AUX, 0, 0) && route_rows(&p.route) == 3 && p.route.joint3[JOINT_LEVEL_B] == 100,
          "the third row from the AUX IN");
    CHECK(route_plan(&p.route, &pl) && pl.rows == 3 && strcmp(steps(&pl), "SRTRRMROSRO") == 0 &&
          route_lane(&p.route, 2 * ROUTE_COLS + 3) == 4, "beside the parallel chain (%s)", steps(&pl));
    static const int8_t order[] = { 0, 1, 2, 4, 3, 5 };
    CHECK(p.count == 6 && memcmp(p.order, order, 6) == 0, "the parallel order is kept: PRE, A, B, POST");

    /* between the rows: taken from row 1 before column 2, mixed into row 2 before column 3 */
    CHECK(route_set_in(&p, 2, RIN_SPLIT, 0, 2) && route_set_out(&p, 2, ROUT_MERGE, 1, 3), "a bridge from row 1 to row 2");
    CHECK(route_plan(&p.route, &pl) && pl.nseg == 7 && strcmp(steps(&pl), "SRTRTRRRMRMRO") == 0,
          "bridge steps (%s, %d lanes)", steps(&pl), pl.nseg);
    CHECK(seg_is(&pl, 0, 0, 1) && seg_is(&pl, 1, 1, 2) && seg_is(&pl, 2, 2, 5) && seg_is(&pl, 3, 6, 9) &&
          seg_is(&pl, 4, 12, 18) && seg_is(&pl, 5, 9, 12) && seg_is(&pl, 6, 5, 6), "bridge lanes in signal order");

    /* a loop is refused: mixed into row 1 before the place it is taken from */
    struct preset_route keep = p.route;
    CHECK(!route_set_in(&p, 2, RIN_SPLIT, 0, 4) || !route_set_out(&p, 2, ROUT_MERGE, 0, 2) ||
          !route_plan(&p.route, &pl), "no loop: taken at 4, mixed in at 2");
    p.route = keep;
    CHECK(route_set_out(&p, 2, ROUT_MERGE, 0, 3) && !route_set_out(&p, 2, ROUT_MERGE, 0, 2) &&
          p.route.out[2].col == 3, "the merge does not go back to the split");
    /* nor through row 2: row 3 from row 2, into row 1 before row 2's split */
    CHECK(route_set_in(&p, 2, RIN_SPLIT, 1, 2) && !route_set_out(&p, 2, ROUT_MERGE, 0, 1) &&
          route_set_out(&p, 2, ROUT_MERGE, 0, 2), "row 3 from row 2 reaches row 1 only after row 2's split");

    /* a joint of the plain mode does not move to where the third row could not be played */
    CHECK(!route_set(&p, ROUTE_PARALLEL, 3, 5) && p.route.split == 1, "row 2's split stays before row 3's merge");
    /* another mode lets the third row go rather than refuse */
    p.route = keep;
    route_apply_order(&p);
    CHECK(route_set(&p, ROUTE_SERIAL, 1, 5) && route_plan(&p.route, &pl), "series with the bridge: still playable");

    /* a block in the third row keeps it on */
    grid(&p, cells, 6, ROUTE_SERIAL, 2, 4);
    route_set_in(&p, 2, RIN_RTN, 0, 0);
    p.slot[6].menu = 1;
    p.route.cell[6] = 2 * ROUTE_COLS + 1;
    route_apply_order(&p);
    CHECK(p.count == 7 && p.order[6] == 6, "a block in the third row plays after the series");
    CHECK(!route_set_in(&p, 2, RIN_LINK, 0, 0) && route_rows(&p.route) == 3, "the row is not switched off with a block");
    p.slot[6].menu = -1;
    p.route.cell[6] = -1;
    route_apply_order(&p);
    CHECK(route_set_in(&p, 2, RIN_LINK, 0, 0) && route_plain(&p.route), "empty, it goes, and the routing is plain again");

    /* route_fit: lanes that cannot be played fall back to the mode; a block in a hidden cell is packed */
    grid(&p, cells, 6, ROUTE_PARALLEL, 1, 5);
    p.route.in[2] = (struct route_in_end){ RIN_SPLIT, 0, 4, 0 };
    p.route.out[2] = (struct route_out_end){ ROUT_MERGE, 0, 2, 0, 0 };
    route_fit(&p);
    CHECK(route_plain(&p.route) && p.count == 6, "route_fit: a loop read from a preset = the plain mode");

    /* sound: a send between the rows. Row 1 guitar -> outputs; row 2 return -> outputs; row 3 a copy of row 1
       mixed into row 2 */
    static const int8_t none[1] = { 0 };
    grid(&p, none, 0, ROUTE_DUAL, 0, 6);
    route_set_in(&p, 1, RIN_RTN, 0, 0);
    route_param_set(&p.route, RP_OUT_PAN + 0, 50);
    route_param_set(&p.route, RP_OUT_PAN + 1, 50);
    CHECK(route_set_in(&p, 2, RIN_SPLIT, 0, 6) && route_set_out(&p, 2, ROUT_MERGE, 1, 6), "row 3 from row 1's end to row 2's");
    fill();
    play(&p);
    int ok = 1;
    for (int i = 0; i < N; i++)
        ok &= io_[i] == in_[i] + (ret_[i] * 0.5f + in_[i] * 0.5f);
    CHECK(ok, "the guitar, and the return and the guitar half each from row 2");
}

/* ---------------------------------------------------------------- spillover and storage */

static void test_tail(void)
{
    /* rows: guitar -> [amp] -> outputs; return -> [delay, eq] -> outputs; row 3 from row 1 -> [reverb] -> send */
    static struct chain c, t;
    static struct preset p;
    static const int8_t cells[] = { 0, ROUTE_COLS, ROUTE_COLS + 1, 2 * ROUTE_COLS };
    static const int8_t menus[] = { MENU_AMP, MENU_DLY, MENU_EQ, MENU_RVB };
    grid(&p, cells, 4, ROUTE_DUAL, 0, 6);
    route_set_in(&p, 1, RIN_RTN, 0, 0);
    route_set_in(&p, 2, RIN_SPLIT, 0, 6);
    route_set_out(&p, 2, ROUT_SND, 0, 0);
    memset(&c, 0, sizeof c);
    for (int i = 0; i < PRESET_SLOTS; i++)
        c.slot[i].menu = -1;
    for (int i = 0; i < 4; i++) {
        c.slot[i].menu = menus[i];
        c.slot[i].enabled = 1;
        c.slot[i].status = MODULE_OK;
    }
    memcpy(c.order, p.order, sizeof c.order);
    c.count = p.count;
    struct chain_prog prog;
    route_program(&p, &prog);
    chain_set_prog(&c, &prog);
    CHECK(chain_tail(&c, &t) == 1 && t.skip == (uint16_t)~0x0e, "tails: the return row from its delay, row 3's reverb, "
          "not the amp (kept %x)", (unsigned)(uint16_t)~t.skip);
}

static void test_stored(void)
{
    static struct preset p, q;
    static uint8_t buf[4096], rec[PRESET_RECORD_SIZE];
    static const int8_t cells[] = { 0, 2, ROUTE_COLS + 2, 2 * ROUTE_COLS + 1 };
    grid(&p, cells, 3, ROUTE_PARALLEL, 1, 5);
    int plain = wvp_encode(&p, buf, sizeof buf);
    CHECK(plain > 0 && wvp_decode(buf, (unsigned)plain, &q) == 0 && memcmp(&p.route, &q.route, sizeof p.route) == 0 &&
          route_plain(&q.route), "a plain routing as it was");

    route_set_in(&p, 0, RIN_AUX, 0, 0);
    route_set_out(&p, 1, ROUT_SND, 0, 0);
    route_set_in(&p, 2, RIN_SPLIT, 1, 3);
    route_set_out(&p, 2, ROUT_MERGE, 0, 6);
    route_param_set(&p.route, RP_IN_LEVEL + 0, 80);
    route_param_set(&p.route, RP_OUT_LEVEL + 1, 35);
    route_param_set(&p.route, RP_OUT_PAN + 0, 20);
    route_param_set(&p.route, RP_JOINT3 + JOINT_MIX, 30);
    p.slot[3].menu = 1;                         /* a block in the third row */
    p.route.cell[3] = cells[3];
    route_apply_order(&p);
    int n = wvp_encode(&p, buf, sizeof buf);
    struct preset_route lanes = p.route;
    route_lanes_clear(&p.route);
    int without = wvp_encode(&p, buf, sizeof buf);
    p.route = lanes;
    CHECK(n == without + 34, "lanes add 34 bytes to the routing chunk (%d)", n - without);
    n = wvp_encode(&p, buf, sizeof buf);
    CHECK(wvp_decode(buf, (unsigned)n, &q) == 0 && memcmp(&p.route, &q.route, sizeof p.route) == 0,
          "sources, destinations, levels, pans and the third row's joints come back");
    route_fit(&q);
    CHECK(q.count == p.count && memcmp(q.order, p.order, sizeof p.order) == 0 && q.route.cell[3] == cells[3],
          "and the chain is the same after route_fit");

    /* the original's record has no room for them: it keeps the mode, and the third row's block is packed in */
    preset_encode(&p, 0, rec);
    CHECK(preset_decode(rec, &q) == 0 && q.route.mode == ROUTE_PARALLEL && q.route.split == 1 && route_plain(&q.route) &&
          q.route.cell[3] == -1, "the stock record: the plain mode, the third row's cell unknown");
    route_fit(&q);
    CHECK(q.count == p.count && route_lane(&q.route, q.route.cell[3]) != ROUTE_HIDDEN, "route_fit finds it a lane");
}

/* ---------------------------------------------------------------- what the screens ask */

static void test_ends(void)
{
    static struct preset p;
    struct route_ends e[ROUTE_ROWS];
    struct route_plan pl;
    static const int8_t cells[] = { 0, 1, ROUTE_COLS + 2 };

    grid(&p, cells, 3, ROUTE_SERIAL, 2, 4);
    CHECK(route_ends(&p.route, e) && e[0].src == REND_IN && e[0].dst == REND_NEXT && e[1].src == REND_PREV &&
          e[1].dst == REND_OUT && e[2].src == REND_OFF && route_mode_holds(&p.route), "series: row 2 goes on from row 1");
    /* row 1 has no end of its own while row 2 goes on from it: nothing to set, nothing kept */
    CHECK(!route_set_out(&p, 0, ROUT_SND, 0, 0) && route_plain(&p.route), "row 1's destination in series is refused");
    CHECK(!route_param_live(&p.route, RP_OUT_LEVEL + 0) && route_param_live(&p.route, RP_OUT_LEVEL + 1) &&
          route_param_live(&p.route, RP_IN_LEVEL + 0) && !route_param_live(&p.route, RP_IN_LEVEL + 1) &&
          !route_param_live(&p.route, RP_OUT_PAN + 2), "the levels that do something in series");
    CHECK(!route_param_set(&p.route, RP_IN_LEVEL + 1, 40) && route_plain(&p.route), "a level on a link is not kept");

    /* the four cable method: guitar -> row 1 -> send, return -> row 2 -> outputs */
    CHECK(route_set_in(&p, 1, RIN_RTN, 0, 0) && route_set_out(&p, 0, ROUT_SND, 0, 0) && !route_mode_holds(&p.route),
          "row 2 from the return, then row 1 to the send");
    CHECK(route_ends(&p.route, e) && e[0].dst == REND_SND && e[1].src == REND_RTN && e[1].dst == REND_OUT &&
          route_plan(&p.route, &pl) && strcmp(steps(&pl), "SRNSRO") == 0, "four cables (%s)", steps(&pl));
    CHECK(route_param_set(&p.route, RP_OUT_LEVEL + 0, 70) && !route_param_set(&p.route, RP_OUT_PAN + 0, 30),
          "the send has a level and no pan");
    CHECK(route_set_in(&p, 1, RIN_LINK, 0, 0) && route_plain(&p.route), "row 2 linked again: row 1's send and level go");

    /* parallel: row 2's ends are the mode's split and merge */
    route_set(&p, ROUTE_PARALLEL, 1, 4);
    CHECK(route_ends(&p.route, e) && e[1].src == REND_SPLIT && e[1].scol == 1 && e[1].dst == REND_MERGE &&
          e[1].dcol == 4 && e[0].dst == REND_OUT, "parallel: split and merge are row 2's ends");
    CHECK(route_param_live(&p.route, RP_JOINT + JOINT_MIX) && !route_param_live(&p.route, RP_JOINT3 + JOINT_MIX),
          "the merge's parameters are live, the third row's are not");

    /* the third row in one step: beside the chain */
    CHECK(route_third(&p, 1) && route_rows(&p.route) == 3 && route_ends(&p.route, e) && e[2].src == REND_SPLIT &&
          e[2].srow == 0 && e[2].scol == 0 && e[2].dst == REND_MERGE && e[2].drow == 0 && e[2].dcol == ROUTE_COLS &&
          route_plan(&p.route, &pl), "the third row on: from row 1's start to its end");
    CHECK(!route_third(&p, 1) && route_param_live(&p.route, RP_JOINT3 + JOINT_MIX), "on twice changes nothing");
    CHECK(route_third(&p, 0) && route_plain(&p.route), "and off");
    route_set(&p, ROUTE_SERIAL, 1, 4);
    CHECK(route_third(&p, 1) && route_ends(&p.route, e) && e[2].drow == 1 && e[2].dcol == ROUTE_COLS &&
          route_plan(&p.route, &pl) && strcmp(steps(&pl), "SRTRRMROR") != 0 && pl.rows == 3,
          "in series it is mixed in at row 2's end (%s)", steps(&pl));
    route_third(&p, 0);
    route_set(&p, ROUTE_DUAL, 1, 4);
    CHECK(route_third(&p, 1) && route_ends(&p.route, e) && e[2].dst == REND_OUT && route_out_pan(&p.route, 2) == 50,
          "in dual mode it goes to both outputs");

    /* still where route_third put it, it stays beside the others when the mode changes */
    CHECK(route_set_mode(&p, ROUTE_PARALLEL) && route_ends(&p.route, e) && e[2].dst == REND_MERGE && e[2].drow == 0 &&
          e[2].dcol == ROUTE_COLS && route_plan(&p.route, &pl), "dual -> parallel: mixed in at row 1's end");
    CHECK(route_set_mode(&p, ROUTE_SERIAL) && route_ends(&p.route, e) && e[2].dst == REND_MERGE && e[2].drow == 1 &&
          e[2].dcol == ROUTE_COLS && route_plan(&p.route, &pl), "-> series: at row 2's end");
    CHECK(route_set_mode(&p, ROUTE_DUAL) && route_ends(&p.route, e) && e[2].dst == REND_OUT && route_plan(&p.route, &pl),
          "-> dual: both outputs again");
    route_set_mode(&p, ROUTE_PARALLEL);
    CHECK(route_set_in(&p, 2, RIN_SPLIT, 0, 2) && route_set_mode(&p, ROUTE_SERIAL) && route_ends(&p.route, e) &&
          e[2].scol == 2 && e[2].dst == REND_MERGE && e[2].drow == 0 && e[2].dcol == ROUTE_COLS,
          "a third row that was moved keeps its place");
}

void test_lanes(void)
{
    test_stored();
    test_ends();
    test_plain();
    test_rows();
    test_third();
    test_tail();
}
