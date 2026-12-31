/*
 * The chain's routing grid (fw/preset_format.h, struct preset_route): rows of ROUTE_COLS cells, one cell per slot
 * at most. The signal passes the cells along a path that depends on the mode:
 *
 *   series    row 1 left to right, then row 2 left to right
 *   parallel  row 1 before the split (PRE), then lane A = row 1 from the split to the merge and lane B = the
 *             whole row 2, mixed at the merge, then row 1 after the merge (POST)
 *   dual L/R  PRE as above, then lane A = row 1 from the split to the end (left output) and lane B = row 2
 *             (right output)
 *
 * Lanes (experimental) add to that a source and a destination of its own per row and a third row (struct
 * preset_route's `in` / `out`): a row fed by the FX return or the AUX IN, a row that ends in the FX send, a third
 * row beside the two, or between them (taken from one, mixed into the other). route_plan turns all of it into the
 * steps the audio engine takes; the plain modes are the plans they always were.
 *
 * The chain order (preset.order) is always the blocks in path order; the routing only adds where the lanes
 * start and end, and which cells are empty.
 */
#pragma once

#include "fw/preset_format.h"

/* A lane is a run of cells between two joints (or a row's ends). The plain modes have these four; with lanes of
   their own they are numbered in the order the signal passes them (route_plan's segments). */
#define ROUTE_LANES 8
enum route_lane { ROUTE_PRE, ROUTE_A, ROUTE_B, ROUTE_POST };

#define ROUTE_HIDDEN (-1)

/* Lane of a cell (ROUTE_PRE for every cell in series), ROUTE_HIDDEN for no cell (the third row while it is off). */
int route_lane(const struct preset_route *r, int cell);

/* The cells in the order the signal passes them; returns how many. */
int route_path(const struct preset_route *r, int8_t out[ROUTE_CELLS]);

/* Column after lane A: the merge (ROUTE_COLS in dual mode). */
int route_lanes_end(const struct preset_route *r);

/* Slot in a cell, -1 = empty. */
int route_slot_at(const struct preset *p, int cell);

/* What the chain screens show: the blocks, and per lane one empty cell for the next block. The other empty cells stay
   out of sight. In series only the order counts, so the blocks close up there: place k is the k-th block, the place
   after the last block adds one, and row 2 shows once row 1 is full. Elsewhere a place is its cell, and a lane's
   empty one is the one after its last block, else the start of its last gap. The preset's cells stay as they are. */
struct route_view {
    int8_t rows;                            /* rows drawn: 1 .. 3 */
    int8_t packed;                          /* in series: the blocks closed up */
    int8_t n;                               /* packed: the places shown */
    int8_t cell[ROUTE_CELLS];               /* the cell at a place, -1 = none */
    int8_t place[ROUTE_CELLS];              /* the place of a cell, -1 = not shown */
};
/* r: the preset's route or a changed copy of it. */
void route_view(const struct preset *p, const struct preset_route *r, struct route_view *v);

/* Blocks of each lane in chain order (for the audio engine). */
void route_counts(const struct preset *p, uint8_t counts[ROUTE_LANES]);

/* preset.order / count from the cells. */
void route_apply_order(struct preset *p);

/* Make the routing agree with the preset: a missing or broken one is laid out from `order`; when `order` was
   changed by position (the PC editor) the blocks keep their lanes and are packed in order. */
void route_fit(struct preset *p);

/* A lane's cells in signal order (in series the whole path is ROUTE_PRE); returns how many. */
int route_lane_cells(const struct preset_route *r, int lane, int8_t out[ROUTE_CELLS]);

/* Insert a block at position `at` (0..n) of a lane's n cells, the gap before its cell `at`, into r (the preset's
   route or a copy of it; only r->cell changes, the split and merge stay). The block leaves its cell, then takes
   an empty cell beside the gap, else the run of blocks from the gap on moves one cell on (into the first empty
   cell after it), else the run before the gap one cell back. Every other block keeps its lane and its order; a
   lane without an empty cell takes nothing (FULL). */
enum { ROUTE_INSERT_OK, ROUTE_INSERT_NONE, ROUTE_INSERT_FULL };    /* NONE: nothing would change */
int route_insert(const struct preset *p, struct preset_route *r, int slot, int lane, int at);

/* Where the split / merge may go now. */
void route_split_range(const struct preset *p, int *lo, int *hi);
void route_merge_range(const struct preset *p, int *lo, int *hi);

/* Change mode and joints, kept in range; then the order follows. 1 = something changed. With a third row hung
   on the other two, a joint does not move to where that row could not be played any more, and another mode
   lets the third row go (its source the guitar input, its destination the outputs) when it must. */
int route_set(struct preset *p, int mode, int split, int merge);

/* The mode as a whole: rows 1 and 2 linked as it says again (no source or destination of their own), the split and
   merge where they were. 1 = something changed. */
int route_set_mode(struct preset *p, int mode);

/* ---------------------------------------------------------------- lanes */

/* No row has a source, a destination, a level or a pan of its own: one of the plain modes. */
int route_plain(const struct preset_route *r);

/* Rows in use: 3 with the third row on. */
int route_rows(const struct preset_route *r);

/* What each row really starts from and ends in, the mode's links resolved (what the screens draw):
     REND_PREV   row 2 goes on from row 1 (series), whose end is REND_NEXT
     REND_SPLIT  a copy of row `srow` taken before its column `scol` (row 2: the mode's split; the third row's own)
     REND_MERGE  mixed into row `drow` before its column `dcol`
   0 = the routing is out of range. */
enum route_end_src { REND_OFF, REND_PREV, REND_IN, REND_RTN, REND_AUX, REND_SPLIT };
enum route_end_dst { REND_NEXT, REND_OUT, REND_SND, REND_MERGE };
struct route_ends {
    uint8_t src, srow, scol;
    uint8_t dst, drow, dcol;
};
int route_ends(const struct preset_route *r, struct route_ends e[ROUTE_ROWS]);

/* Rows 1 and 2 are linked as the mode says (the third row and the levels apart). */
int route_mode_holds(const struct preset_route *r);

/* A row's source (enum route_in; `from` / `col` for RIN_SPLIT, the third row's) or destination (enum route_out;
   `to` / `col` for ROUT_MERGE). RIN_LINK switches the third row off, which only an empty one does. 1 = changed;
   0 also when it cannot be played (a loop: the third row mixed into a row before the place it is taken from),
   would leave blocks without a lane, or would change nothing (row 1's destination while row 2 goes on from it). */
int route_set_in(struct preset *p, int row, int kind, int from, int col);
int route_set_out(struct preset *p, int row, int kind, int to, int col);

/* The third row on (beside the others: a copy of row 1's input, mixed in at the end of the chain; in dual mode it
   goes to both outputs) or off, in one step. 1 = changed; off only while it has no blocks. */
int route_third(struct preset *p, int on);

/* A row's pan at the outputs, 0 (left) .. 100 (right): its own, or the mode's (dual: row 1 left, row 2 right). */
int route_out_pan(const struct preset_route *r, int row);

/* The routing's parameters by number, all 0..100: the joints, the third row's joints, then per row its input
   level, its output level and its pan. */
enum route_param_id {
    RP_JOINT = 0,                           /* + enum route_joint */
    RP_JOINT3 = RP_JOINT + JOINT_PARAMS,
    RP_IN_LEVEL = RP_JOINT3 + JOINT_PARAMS, /* + row */
    RP_OUT_LEVEL = RP_IN_LEVEL + ROUTE_ROWS,
    RP_OUT_PAN = RP_OUT_LEVEL + ROUTE_ROWS,
    ROUTE_PARAMS = RP_OUT_PAN + ROUTE_ROWS
};
int route_param(const struct preset_route *r, int id);
int route_param_set(struct preset_route *r, int id, int value);     /* 1 = changed */
/* Whether the parameter does anything now (a level needs an end of the row's own, a pan the outputs, a joint its
   split or merge). */
int route_param_live(const struct preset_route *r, int id);

/* Back to the plain mode: every row's source, destination, level and pan as the mode says, the third row off. */
void route_lanes_clear(struct preset_route *r);

/*
 * The steps the signal takes, in order. A strand is one buffer: a row, or rows 1 and 2 as one in series.
 *   ROP_SRC  strand a starts as source b (enum route_source), at row `row`'s input level
 *   ROP_RUN  strand a through the blocks of segment b (seg[b]: its cells first .. end)
 *   ROP_TAP  strand b starts as a copy of strand a here (a split; its parameters are row `row`'s: 1 = joint,
 *            2 = joint3)
 *   ROP_MIX  strand b, which has ended, is mixed into strand a here (a merge; row as above)
 *   ROP_OUT  strand a ends in the L / R outputs, at row `row`'s level and pan
 *   ROP_SND  strand a ends in the FX send, at row `row`'s level
 * The segments are the lanes, numbered as the signal passes them: route_lane is a cell's segment.
 */
#define ROUTE_SEGS ROUTE_LANES
#define ROUTE_OPS  24
enum route_op_kind { ROP_SRC, ROP_RUN, ROP_TAP, ROP_MIX, ROP_OUT, ROP_SND };
enum route_source { RSRC_IN, RSRC_RTN, RSRC_AUX };

struct route_seg {
    uint8_t first, end;                     /* cells first .. end - 1 */
    uint8_t strand;
};

struct route_op {
    uint8_t kind, a, b, row;
};

struct route_plan {
    uint8_t nseg, nop;
    uint8_t rows;                           /* 2 or 3 */
    uint8_t series;                         /* one strand from the guitar input to the outputs at full level: the
                                               chain as the original plays it */
    struct route_seg seg[ROUTE_SEGS];
    struct route_op op[ROUTE_OPS];
};

/* 0 = this routing cannot be played (out of range, or a loop). */
int route_plan(const struct preset_route *r, struct route_plan *pl);

/* The plan of a preset as the audio engine runs it (engine/chain.h): its blocks counted, its parameters as gains.
   No steps for the chain in series (model/route_prog.c). */
struct chain_prog;
void route_program(const struct preset *p, struct chain_prog *out);
