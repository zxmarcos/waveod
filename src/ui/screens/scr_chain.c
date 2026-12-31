/*
 * 05 Chain (tab CHAIN): the chain's blocks, up to 2 rows x 6 slots (model/route.h), each block a tile of the
 * rounded style (ui/widgets/tile.h: its category tag over its effect's name), and one empty place (+) per path for
 * the next block (route_view). In series the blocks stand close together and row 2 only shows once row 1 is full:
 * one row has taller and wider tiles, with the real gear of an amp or a cab, or the block's first parameter, under
 * the name. With paths of their own the other empty places show while a block is carried. The routing drawn as wires:
 *
 *   SÉRIE      row 1 continues in row 2, one output
 *   PARALELO   a split and a merge (diamonds) on row 1: between them lane A, and lane B is the whole row 2 (the
 *              wire leaves the split, runs down the corridor between the rows to the start of row 2, across it
 *              and back up the corridor to the merge)
 *   DUAL L/R   a split and no merge: lane A (row 1 to the end) goes to the left output, row 2 to the right one
 *
 * Lanes (experimental, model/route.h): every row has an end on each side. An end of the row's own is a pill (IN,
 * RTN, AUX on the left; OUT, SND on the right), an end the mode links (row 2 going on from row 1, the split, the
 * merge) a small ring on the wire; tapping either selects it, and its parameters are its source or destination,
 * its level and its pan. Third row in the bar adds a third row beside the two (the rows are then lower and show
 * the tags alone), with a split and a merge of its own that can sit on either of the other rows.
 *
 * Below the grid a bar: for a block On / Off, its effect ›, its place, Levels (what each block does to the
 * volume: scr_levels.c) and Edit; for an empty slot what it is; for
 * a diamond or row 1's input the signal path (one path, two paths, left and right, third row); for another end of
 * a row where it starts from or ends in; for tempo and volume (BPM / Vol in the top bar) Tap tempo; while
 * something is carried what letting go does, and the bin. A selection with more than three parameters has a page
 * button there (1/2 ›). At the bottom the knob dock with three parameters of the selection.
 *
 *   - Tap a block = select it, tap it again = edit; tap an empty slot (+) = choose the effect for it.
 *   - Hold or drag a block = move it: onto an empty slot it goes there, onto a block (its middle) the two swap,
 *     into the gap between two slots it is inserted there and the blocks after the gap move one slot on in its
 *     lane (model/route.h route_insert; the grid shows the result while the finger is there; at a diamond the
 *     side of it picks the lane); the bar below the grid shows a bin at its right (dropping on it deletes the
 *     block), anywhere else cancels.
 *   - Drag a diamond sideways: it snaps between the slots; the merge dragged onto OUT splits the outputs (dual);
 *     the third row's diamonds also go up and down, to the other row.
 *   - Tap a diamond or IN: the bar shows the signal path (a mode links rows 1 and 2 as it says again) and the
 *     third row; another end: its sources or destinations.
 *
 * Controls: MENU turns = select (row by row: its input, its slots with the diamonds where they are, its output),
 * knobs 1-3 = the three parameters shown, MENU press = edit (on release; an empty slot: choose its effect; row 1's
 * input and the diamonds: next mode while the rows follow one; another end: its next source or destination;
 * tempo and volume: tap tempo), MENU hold = remove the block, EFX = on/off, CTRL = on a block: which
 * footswitch switches it (scr_link.c), on an empty cell: models.
 */
#include "model/route.h"
#include "ui/footswitch.h"
#include "ui/gear.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/block_pills.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/segs.h"
#include "ui/widgets/tile.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

/* areas */
#define GRAPH_Y      (UI_TOPBAR_H + 4)
#define GRAPH_H      88
#define BAR_Y        (GRAPH_Y + GRAPH_H + 8)
#define BAR_H        36
#define BAR_X        UI_GUTTER
#define BAR_R        (UI_W - UI_GUTTER)     /* the bar's right edge */
#define PILL_H       32                     /* the bar's pills (R_ROUND) */
#define PILL_Y       (BAR_Y + (BAR_H - PILL_H) / 2)
#define PILL_PAD     11
#define GAP          PILLS_GAP
#define LH_12        14                     /* the labels' line as laid out (font_label_14's own: 16) */
#define LH_14        17                     /* the body text's (font_body_16's own: 18) */
#define TITLE_Y      (BAR_Y + (BAR_H - LH_14) / 2)
#define NOTE_Y       (TITLE_Y + 2)          /* a 14 px text on the 16 px title's baseline */
#define SEGS         4                      /* the segments: the signal path's, or an end's choices */
#define SEG_PAD      11
#define SEG_PAD_MIN  5
#define TITLE_MIN    90                     /* the title keeps this much beside the segments */
#define BIN_PAD      12
#define BIN_REACH    12                     /* a drop this far outside the bin still counts as on it */
#define C_TRACE      C_EDGE                 /* the wires, a linked end's ring */

/* the grid, in the graph */
#define X0           46
#define PITCH        66
#define BW           59
#define CH2          40                     /* two rows: the cells' height, row 2's top, the corridor */
#define R1           48
#define Y_M          44
#define CH3          26                     /* three rows: the cells' height, from one row to the next */
#define R3_PITCH     31
#define X_L          20                     /* the wires' turns left and right of the cells */
#define X_R          460
#define END_W        26                     /* a row's own end: a pill (wider for a longer name) */
#define END_H        20
#define X_IN         UI_GUTTER
#define X_OUT        (UI_W - UI_GUTTER - END_W)
#define PORT         10                     /* a linked end: a ring on the wire */
#define JOINT_W      18                     /* a diamond's touch area */
#define JOINTS       4                      /* the mode's split and merge, the third row's */
#define DIAMOND      9
#define CORNER       8                      /* wire corner radius */
#define LIFT         24                     /* the carried block floats above the finger */
#define MOVE_HOLD_MS 280
#define GAP_HALF     14                     /* a gap's drop zone: this far either side of its middle */
#define WIRE_PTS     64
#define LIST_DRAG_PX 36                     /* a drag this long steps a list parameter (source, position) */
#define PARAM_DRAG_PX 200                   /* a drag this long sweeps a split / merge parameter (ui.c's range) */

/* SEL_END: a row's end, sel.cell = row * 2 + (0 input, 1 output) */
enum { SEL_CELL, SEL_SPLIT, SEL_MERGE, SEL_END, SEL_TEMPO, SEL_SPLIT3, SEL_MERGE3 };
static const uint8_t joint_sel[JOINTS] = { SEL_SPLIT, SEL_MERGE, SEL_SPLIT3, SEL_MERGE3 };
enum { T_NONE, T_TRASH, T_PLACE, T_SWAP, T_INSERT, T_FULL };
/* the bar's forms */
enum { F_BLOCK, F_EMPTY, F_PATH, F_END, F_TEMPO, F_DRAG };
/* what the segments are */
enum { SF_MODES, SF_END };

struct target {
    int kind;
    int cell;
    int lane, at;                   /* T_INSERT / T_FULL: the lane and the gap in it */
    int row, gap;                   /* and the gap on the screen */
};

struct wire {
    lv_obj_t *line;
    int n;                          /* the points set */
    lv_point_precise_t pts[WIRE_PTS];
};

static struct {
    lv_obj_t *graph;
    struct wire w[ROUTE_ROWS];      /* row 1 (with row 2 in series), row 2, row 3 */
    lv_obj_t *ends[2 * ROUTE_ROWS], *end_text[2 * ROUTE_ROWS];
    uint8_t laid;                   /* what the cells are laid for: the rows, or 8 + the places of one row */
    struct tile_named cells[ROUTE_CELLS];       /* by place (route_view) */
    lv_obj_t *info[ROUTE_COLS];     /* one row: the line under a block's name */
    uint32_t info_set[ROUTE_COLS];
    lv_obj_t *joint_hit[JOINTS], *joints[JOINTS];
    struct tile_named fly;          /* the carried block, on the top layer */
    lv_obj_t *gap_bar;              /* a lane with no room: a red bar in the gap */
    /* the bar */
    struct block_pills pills;       /* On / Off, the effect, the page */
    lv_obj_t *place, *edit, *levels;
    lv_obj_t *title, *note;
    struct segs seg;
    int seg_form;
    lv_obj_t *tap;
    lv_obj_t *drag_box, *drag_name, *drag_text, *bin, *bin_icon, *bin_text;
    int bin_lit;
    int16_t edit_x, levels_x, tap_x, bin_x;     /* the fixed pills' left edges, set in create */
    /* the texts last given to the labels that may end in "..." (LVGL puts the dots into the label's own text) */
    uint32_t title_set, note_set, drag_name_set, drag_text_set;
    struct dock dock;
} s SDRAM_BSS;

static struct {
    int kind;                       /* SEL_x */
    int cell;                       /* SEL_CELL */
    int page;                       /* of three parameters */
    uint32_t loads;                 /* the preset the selection belongs to */
} sel = { SEL_END, 0, 0, 0 };

/* the block carried by the finger, or a diamond being dragged */
static struct {
    int active;
    int menu;                       /* its category */
    int from;                       /* its cell */
    struct target over;
    struct preset_route preview;    /* T_INSERT: the cells after the drop */
    int joint;                      /* the diamond being dragged (0 split, 1 merge, 2 / 3 the third row's), -1 = none */
    int out;                        /* the merge is over OUT: dual on release */
} drag = { .joint = -1 };

/* ---------------------------------------------------------------- the grid */

static const struct preset_route *route(const struct ui_ctx *ui)
{
    return &ui->rig->preset.route;
}

static int slot_at(const struct ui_ctx *ui, int cell)
{
    return route_slot_at(&ui->rig->preset, cell);
}

static int pos_of(const struct ui_ctx *ui, int slot)
{
    for (int pos = 0; pos < ui->rig->preset.count; pos++)
        if (ui->rig->preset.order[pos] == slot)
            return pos;
    return -1;
}

/* What is on the screen: the rows shown, each row's ends as the routing resolves them (route_ends), and the four
   diamonds (shown, their row, column and x; two in one gap stand side by side). */
static struct {
    int rows;                       /* 1 .. 3; one: row 2 is not drawn, its output stands at the end of row 1 */
    int pitch;                      /* from one column to the next */
    struct route_view v;            /* the places shown */
    struct route_ends e[ROUTE_ROWS];
    int jshown[JOINTS], jrow[JOINTS], jcol[JOINTS], jx[JOINTS];
} view = { .rows = 2, .pitch = PITCH };

static int cell_x(int place)
{
    return X0 + place % ROUTE_COLS * view.pitch;
}

static int cell_w(void)
{
    return view.pitch - (PITCH - BW);
}

static int cell_h(void)
{
    return view.rows == 3 ? CH3 : view.rows == 1 ? TILE_WIDE_H : CH2;
}

static int row_y(int row)
{
    return view.rows == 3 ? row * R3_PITCH : view.rows == 1 ? (GRAPH_H - TILE_WIDE_H) / 2 : row ? R1 : 0;
}

static int wire_y(int row)                  /* a row's wire: through the middle of its cells */
{
    return row_y(row) + cell_h() / 2;
}

static int mid_y(int row)                   /* the corridor below a row */
{
    return view.rows == 3 ? row_y(row) + CH3 + (R3_PITCH - CH3) / 2 : Y_M;
}

static int cell_y(int place)
{
    return row_y(place / ROUTE_COLS);
}

static int gap_x(int g)                     /* between columns g-1 and g */
{
    return X0 + g * view.pitch - (PITCH - BW + 1) / 2;
}

static void look(const struct ui_ctx *ui)
{
    const struct preset_route *r = route(ui);
    struct route_ends *e = view.e;
    if (!route_ends(r, e))                  /* never: the rig keeps the routing playable */
        memset(e, 0, sizeof view.e);
    route_view(&ui->rig->preset, r, &view.v);
    view.rows = view.v.rows;
    view.pitch = view.rows == 1 ? tile_wide_pitch(view.v.n, PITCH) : PITCH;
    const int shown[JOINTS] = { e[1].src == REND_SPLIT, e[1].dst == REND_MERGE, e[2].src == REND_SPLIT,
                                e[2].dst == REND_MERGE };
    const int row[JOINTS] = { e[1].srow, e[1].drow, e[2].srow, e[2].drow };
    const int col[JOINTS] = { e[1].scol, e[1].dcol, e[2].scol, e[2].dcol };
    for (int j = 0; j < JOINTS; j++) {
        view.jshown[j] = shown[j];
        view.jrow[j] = row[j];
        view.jcol[j] = col[j];
        view.jx[j] = gap_x(col[j]);
    }
    for (int a = 0; a < JOINTS; a++)
        for (int b = a + 1; b < JOINTS; b++)
            if (shown[a] && shown[b] && row[a] == row[b] && col[a] == col[b]) {
                view.jx[a] -= 5;
                view.jx[b] += 5;
            }
}

/* a row's end on the screen: 0 = none (the row is off, or row 2 goes on from it), 1 = a pill, 2 = a ring */
static int end_shown(int row, int out)
{
    const struct route_ends *e = &view.e[row];
    if (row >= view.rows && !(view.rows == 1 && row == 1 && out))
        return 0;
    if (!out)
        return e->src == REND_PREV || e->src == REND_SPLIT ? 2 : 1;
    return e->dst == REND_NEXT ? 0 : e->dst == REND_MERGE ? 2 : 1;
}

static uint32_t slot_color(const struct ui_ctx *ui, int slot)
{
    return theme_menu_color(ui->rig->preset.slot[slot].menu);
}

static int selected_slot(const struct ui_ctx *ui)
{
    return sel.kind == SEL_CELL ? slot_at(ui, sel.cell) : -1;
}

/* select; a block also becomes the chain screens' selection (edit screen) */
static void choose(struct ui_ctx *ui, int kind, int cell)
{
    if (sel.kind != kind || sel.cell != cell)
        sel.page = 0;
    sel.kind = kind;
    sel.cell = cell;
    int slot = selected_slot(ui);
    if (slot >= 0)
        ui->sel = pos_of(ui, slot);
    ui->rev++;
}

#define STOPS (ROUTE_CELLS + 2 * ROUTE_ROWS + JOINTS)

/* the stops of MENU, row by row as the screen shows them: the row's input, its slots with the diamonds where they
   are (a merge before a split in the same gap, as the signal meets them), its output */
static int stops(const struct ui_ctx *ui, int *kind, int *cell)
{
    static const uint8_t order[JOINTS] = { 1, 3, 0, 2 };
    int k = 0;
    look(ui);
    for (int row = 0; row < view.rows; row++) {
        if (end_shown(row, 0))
            kind[k] = SEL_END, cell[k++] = row * 2;
        for (int col = 0; col <= ROUTE_COLS; col++) {
            for (int i = 0; i < JOINTS; i++) {
                int j = order[i];
                if (view.jshown[j] && view.jrow[j] == row && view.jcol[j] == col)
                    kind[k] = joint_sel[j], cell[k++] = 0;
            }
            int c = col < ROUTE_COLS ? view.v.cell[row * ROUTE_COLS + col] : -1;
            if (c >= 0 && view.v.place[c] >= 0)
                kind[k] = SEL_CELL, cell[k++] = c;
        }
        int o = view.rows == 1 ? 1 : row;
        if (end_shown(o, 1))
            kind[k] = SEL_END, cell[k++] = o * 2 + 1;
    }
    return k;
}

static void step(struct ui_ctx *ui, int d)
{
    int kind[STOPS], cell[STOPS], n = stops(ui, kind, cell), cur = 0;
    for (int i = 0; i < n; i++)
        if (kind[i] == sel.kind && ((kind[i] != SEL_CELL && kind[i] != SEL_END) || cell[i] == sel.cell))
            cur = i;
    cur += d;
    cur = cur < 0 ? 0 : cur >= n ? n - 1 : cur;
    choose(ui, kind[cur], cell[cur]);
}

/* ---------------------------------------------------------------- dragging */

static int lane_index(const struct preset_route *r, int lane, int cell)
{
    int8_t cells[ROUTE_CELLS];
    int n = route_lane_cells(r, lane, cells);
    for (int i = 0; i < n; i++)
        if (cells[i] == cell)
            return i;
    return -1;
}

/* gap g of a row (between its columns g-1 and g): the lane and the place in it; where a diamond splits two lanes,
   the side of it the finger is on. Closed up, a gap is after the block before it, whatever cells lie between. */
static void gap_target(const struct ui_ctx *ui, int row, int g, int x, struct target *t)
{
    const struct preset_route *r = route(ui);
    int k = row * ROUTE_COLS + g, packed = view.v.packed;
    if (packed && k > ui->rig->preset.count)
        k = ui->rig->preset.count;
    int cl = g > 0 || (packed && k) ? view.v.cell[k - 1] : -1, cr = g < ROUTE_COLS ? view.v.cell[k] : -1;
    int ll = cl >= 0 ? route_lane(r, cl) : ROUTE_HIDDEN, lr = cr >= 0 ? route_lane(r, cr) : ROUTE_HIDDEN;
    if (ll != ROUTE_HIDDEN && (lr == ROUTE_HIDDEN || ll == lr || x < gap_x(g))) {
        t->lane = ll;
        t->at = lane_index(r, ll, cl) + 1;
    } else {
        t->lane = lr;
        t->at = lane_index(r, lr, cr);
    }
    t->row = row;
    t->gap = g;
    t->cell = -1;
    drag.preview = *r;
    int res = route_insert(&ui->rig->preset, &drag.preview, slot_at(ui, drag.from), t->lane, t->at);
    t->kind = res == ROUTE_INSERT_OK ? T_INSERT : res == ROUTE_INSERT_FULL ? T_FULL : T_NONE;
    if (t->kind == T_INSERT) {
        t->cell = drag.preview.cell[slot_at(ui, drag.from)];
        struct route_view v;
        route_view(&ui->rig->preset, &drag.preview, &v);
        if (packed && v.place[t->cell] == view.v.place[drag.from])     /* the same order: it stays */
            t->kind = T_NONE;
    }
}

static void find_target(const struct ui_ctx *ui, int x, int y, struct target *t)
{
    memset(t, 0, sizeof *t);
    if (x < 0 || x >= UI_W)
        return;
    if (y >= BAR_Y) {                       /* the bin as drawn, a finger's reach round it; the rest of the bar and
                                               the knob cards under it leave the block where it was */
        if (x >= s.bin_x - BIN_REACH && y < BAR_Y + BAR_H + BIN_REACH)
            t->kind = T_TRASH;
        return;
    }
    int gy = y - GRAPH_Y;
    if (gy < 0)
        return;
    /* a row's band: half the corridor either side of its cells (one row: all of the graph) */
    int m = view.rows == 3 ? 2 : view.rows == 1 ? row_y(0) : 4, h = cell_h();
    for (int row = 0; row < view.rows; row++) {     /* the gaps first: they take the blocks' edges */
        int sy = row_y(row);
        if (gy < sy - m || gy > sy + h + m)
            continue;
        for (int g = 0; g <= ROUTE_COLS && gap_x(g) <= X_R; g++)
            if (x >= gap_x(g) - GAP_HALF && x <= gap_x(g) + GAP_HALF) {
                gap_target(ui, row, g, x, t);
                return;
            }
    }
    for (int k = 0; k < view.rows * ROUTE_COLS; k++) {
        int sx = cell_x(k), sy = cell_y(k), c = view.v.cell[k];
        if (c < 0 || x < sx - 4 || x > sx + cell_w() + 4 || gy < sy - m || gy > sy + h + m)
            continue;
        if (c == drag.from)
            return;
        if (view.v.packed && slot_at(ui, c) < 0) {      /* the place to add: after the last block */
            gap_target(ui, k / ROUTE_COLS, k % ROUTE_COLS, x, t);
            return;
        }
        t->cell = c;
        t->kind = slot_at(ui, c) >= 0 ? T_SWAP : T_PLACE;
        return;
    }
}

static void place_fly(int x, int y)
{
    lv_obj_set_pos(s.fly.t.box, x - cell_w() / 2, y - cell_h() / 2 - LIFT);
}

static void drag_move(struct ui_ctx *ui, int x, int y)
{
    place_fly(x, y);
    struct target t;
    find_target(ui, x, y, &t);
    if (memcmp(&t, &drag.over, sizeof t) != 0) {
        drag.over = t;
        ui->rev++;
    }
}

static void drag_begin(struct ui_ctx *ui, int from, int x, int y)
{
    const struct preset *p = &ui->rig->preset;
    int slot = slot_at(ui, from), on = p->slot[slot].on;
    char name[32];
    drag.active = 1;
    drag.menu = p->slot[slot].menu;
    drag.from = from;
    memset(&drag.over, 0, sizeof drag.over);
    ui_slot_name(ui, slot, name, sizeof name);
    tile_named_place(&s.fly, 0, 0, cell_w(), cell_h());
    tile_named_set(&s.fly, ui_slot_tag(ui, slot), name, drag.menu, on, on ? slot_color(ui, slot) : C_SECOND);
    lv_obj_clear_flag(s.fly.t.box, LV_OBJ_FLAG_HIDDEN);
    drag_move(ui, x, y);
    ui->rev++;
}

static void drag_cancel(void)
{
    drag.active = 0;
    lv_obj_add_flag(s.fly.t.box, LV_OBJ_FLAG_HIDDEN);
}

static void drop(struct ui_ctx *ui)
{
    struct target t = drag.over;
    int moved = slot_at(ui, drag.from);
    drag_cancel();
    struct rig *r = ui->rig;
    if (t.kind == T_TRASH && moved >= 0) {
        if (rig_remove(r, pos_of(ui, moved)) == 0)
            ui_toast(T(MSG_CHAIN_BLOCK_REMOVED));
    } else if ((t.kind == T_PLACE || t.kind == T_SWAP) && rig_move_cell(r, moved, t.cell) == 0) {
        choose(ui, SEL_CELL, t.cell);
    } else if (t.kind == T_INSERT && rig_insert_cell(r, moved, t.lane, t.at) == 0) {
        choose(ui, SEL_CELL, r->preset.route.cell[moved]);
    }
    ui_changed();
}

/* a diamond moved to gap g (or the merge past OUT); the third row's also to the row the finger is on (a place
   where it could not be played is not taken: the diamond stays). Only a new place changes the routing. */
static void joint_move(struct ui_ctx *ui, int j, int x, int y)
{
    const struct preset *p = &ui->rig->preset;
    const struct preset_route *r = &p->route;
    int g = (x - gap_x(0) + PITCH / 2) / PITCH, lo, hi;
    if (x < gap_x(0))
        g = 0;
    if (j >= 2) {
        int row = y - GRAPH_Y > (wire_y(0) + wire_y(1)) / 2;
        g = g > ROUTE_COLS ? ROUTE_COLS : g;
        if (j == 2 && (row != r->in[2].row || g != r->in[2].col) && rig_route_in(ui->rig, 2, RIN_SPLIT, row, g))
            ui_changed();
        else if (j == 3 && (row != r->out[2].row || g != r->out[2].col) &&
                 rig_route_out(ui->rig, 2, ROUT_MERGE, row, g))
            ui_changed();
    } else if (j == 0) {
        route_split_range(p, &lo, &hi);
        g = g < lo ? lo : g > hi ? hi : g;
        if (g != r->split) {
            rig_route(ui->rig, r->mode, g, r->merge);
            ui_changed();
        }
    } else {
        route_merge_range(p, &lo, &hi);
        g = g < lo ? lo : g > hi ? hi : g;
        int out = x > X_OUT + 4;
        if (out != drag.out) {
            drag.out = out;
            ui->rev++;
        }
        if (g != r->merge) {
            rig_route(ui->rig, r->mode, r->split, g);
            ui_changed();
        }
    }
}

/* ---------------------------------------------------------------- touch */

static void browse(struct ui_ctx *ui)
{
    int slot = selected_slot(ui);
    if (sel.kind != SEL_CELL)
        return;
    if (slot < 0 && view.v.packed)          /* the last cell is taken: the blocks after the gap move up to free it */
        for (; sel.cell < ROUTE_CELLS_V1 - 1 && slot_at(ui, sel.cell + 1) >= 0; sel.cell++)
            rig_move_cell(ui->rig, slot_at(ui, sel.cell + 1), sel.cell);
    ui->browse_slot = slot;
    ui->browse_cell = slot < 0 ? sel.cell : -1;
    ui->browse_pos = slot < 0 ? ui->rig->preset.count : pos_of(ui, slot);
    ui_go(SCR_BROWSE);
}

static void on_cell(struct ui_ctx *ui, const struct gesture *g)
{
    int cell = view.v.cell[g->tag], slot = slot_at(ui, cell);
    switch (g->kind) {
    case GESTURE_TAP:
        if (slot < 0) {
            choose(ui, SEL_CELL, cell);
            browse(ui);
        } else if (sel.kind == SEL_CELL && sel.cell == cell) {
            ui_edit(pos_of(ui, slot));
        } else {
            choose(ui, SEL_CELL, cell);
        }
        break;
    case GESTURE_LONG:
        if (slot >= 0)
            drag_begin(ui, cell, g->x, g->y);
        break;
    case GESTURE_DRAG:
        if (drag.active)
            drag_move(ui, g->x, g->y);
        else if (slot >= 0)
            drag_begin(ui, cell, g->x, g->y);
        break;
    case GESTURE_DRAG_END:
        if (drag.active) {
            drag_move(ui, g->x, g->y);              /* where the finger left */
            drop(ui);
        }
        break;
    }
}

static void on_joint(struct ui_ctx *ui, const struct gesture *g)
{
    int j = g->tag;
    switch (g->kind) {
    case GESTURE_TAP:
        choose(ui, joint_sel[j], 0);
        break;
    case GESTURE_DRAG:
        if (g->first) {
            choose(ui, joint_sel[j], 0);
            drag.joint = j;
            drag.out = 0;
        }
        joint_move(ui, j, g->x, g->y);
        break;
    case GESTURE_DRAG_END:
        if (drag.joint == 1 && drag.out) {
            const struct preset_route *r = route(ui);
            rig_route(ui->rig, ROUTE_DUAL, r->split, r->merge);
            choose(ui, SEL_SPLIT, 0);
            ui_changed();
        }
        drag.joint = -1;
        drag.out = 0;
        ui->rev++;
        break;
    default:
        break;
    }
}

static void on_pill(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)             /* a row's end: tag = row * 2 + (0 input, 1 output) */
        choose(ui, SEL_END, g->tag);
}

static void on_power(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        ui_press(BTN_EFX);
}

static void on_model(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        browse(ui);
}

/* Levels: what each block does to the volume (scr_levels.c), open on this block */
static void on_levels(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind == GESTURE_TAP)
        ui_go(SCR_LEVELS);
}

static void on_edit(struct ui_ctx *ui, const struct gesture *g)
{
    int slot = selected_slot(ui);
    if (g->kind == GESTURE_TAP && slot >= 0)
        ui_edit(pos_of(ui, slot));
}

/* a mode, or (ROUTE_MODES) the third row: on, or off while it is empty */
static void mode_tap(struct ui_ctx *ui, int m)
{
    if (m == ROUTE_MODES) {
        int on = route_rows(route(ui)) == 3;
        if (!rig_route_third(ui->rig, !on))
            ui_toast(T(on ? MSG_CHAIN_ROW3_BUSY : MSG_CHAIN_NOT_HERE));
        else if (!on)
            choose(ui, SEL_END, 2 * 2);     /* the new row's input: where it comes from */
        ui_changed();
        return;
    }
    rig_route_mode(ui->rig, m);             /* rows 1 and 2 as the mode says; the selection follows (sync_selection) */
    ui_changed();
}

static void on_tap(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        footswitch_tap(ui);
}

/* from tempo and volume back to the block of the chain screens (or the routing) */
static void tempo_close(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    sel.kind = SEL_END;
    sel.cell = 0;
    sel.page = 0;
    if (ui->sel >= 0 && ui->sel < p->count) {
        sel.kind = SEL_CELL;
        sel.cell = p->route.cell[p->order[ui->sel]];
    }
}

/* ---------------------------------------------------------------- parameters of the selection */

static const uint16_t joint_labels[2][3] = {
    { MSG_CHAIN_P_BALANCE, MSG_CHAIN_P_LEVEL_A, MSG_CHAIN_P_LEVEL_B },
    { MSG_CHAIN_P_MIX, MSG_CHAIN_P_PAN_A, MSG_CHAIN_P_PAN_B },
};

/* The choices of a row's end (enum route_in / enum route_out) in the order the knob goes through them; returns how
   many, *cur = the one it has. Row 1's input is the guitar unless told otherwise, row 2's is what the mode links
   it to, the third row's a split; the outputs likewise. */
static int end_options(const struct ui_ctx *ui, int row, int out, uint8_t kinds[4], int *cur)
{
    const struct preset_route *r = route(ui);
    int n = 0, k;
    if (!out) {
        kinds[n++] = row == 2 ? RIN_SPLIT : RIN_LINK;
        if (row)
            kinds[n++] = RIN_IN;
        kinds[n++] = RIN_RTN;
        kinds[n++] = RIN_AUX;
        k = r->in[row].kind;
        if (row == 0 && k == RIN_IN)
            k = RIN_LINK;
    } else {
        if (row == 2)
            kinds[n++] = ROUT_MERGE;
        kinds[n++] = ROUT_LINK;                     /* the outputs; row 2's merge in parallel */
        if (row == 1 && r->mode == ROUTE_PARALLEL)
            kinds[n++] = ROUT_OUT;
        kinds[n++] = ROUT_SND;
        k = r->out[row].kind;
        if (k == ROUT_OUT && !(row == 1 && r->mode == ROUTE_PARALLEL))
            k = ROUT_LINK;
    }
    *cur = 0;
    for (int i = 0; i < n; i++)
        if (kinds[i] == k)
            *cur = i;
    return n;
}

/* a choice of a row's end in words: "Input", "FX return", "Row 1", "Split", "Output", "Merge"... */
static const char *end_text(const struct ui_ctx *ui, int row, int out, int kind, char *buf, unsigned size)
{
    const struct preset_route *r = route(ui);
    if (!out && kind == RIN_LINK && row == 1 && r->mode == ROUTE_SERIAL) {
        lv_snprintf(buf, size, T(MSG_CHAIN_ROW_WORD), 1);           /* goes on from row 1 */
        return buf;
    }
    if (!out && (kind == RIN_SPLIT || (kind == RIN_LINK && row == 1)))
        return T(MSG_CHAIN_SPLIT);
    if (!out)
        return T(kind == RIN_RTN ? MSG_CHAIN_OPT_RETURN : kind == RIN_AUX ? MSG_CHAIN_OPT_AUX : MSG_CHAIN_OPT_INPUT);
    if (kind == ROUT_MERGE || (kind == ROUT_LINK && row == 1 && r->mode == ROUTE_PARALLEL))
        return T(MSG_CHAIN_MERGE);
    return T(kind == ROUT_SND ? MSG_CHAIN_OPT_SEND : MSG_CHAIN_OPT_OUTPUT);
}

/* 1 = the end has it now */
static int end_apply(struct ui_ctx *ui, int row, int out, int kind)
{
    if (!out)
        return rig_route_in(ui->rig, row, kind, 0, 0);
    if (kind == ROUT_MERGE)                         /* into the end of the chain */
        return rig_route_out(ui->rig, row, kind, view.e[1].src == REND_PREV, ROUTE_COLS);
    return rig_route_out(ui->rig, row, kind, 0, 0);
}

/* The parameters of a diamond or of a row's end: a routing parameter 0..100 (model/route.h), the end's source or
   destination (a list), the third row's diamonds' position and row; RK_NONE = a place left empty (a level that
   would do nothing). */
enum { RK_NONE, RK_PARAM, RK_LIST, RK_POS, RK_ROW };

struct rparam {
    uint8_t kind, id;
    uint16_t label;
};

static int rparams(const struct ui_ctx *ui, struct rparam out[6])
{
    const struct preset_route *r = route(ui);
    int n = 0;
    if (sel.kind == SEL_END) {
        int row = sel.cell >> 1, o = sel.cell & 1, level = (o ? RP_OUT_LEVEL : RP_IN_LEVEL) + row;
        out[n++] = (struct rparam){ RK_LIST, 0, o ? MSG_CHAIN_P_DEST : MSG_CHAIN_P_SOURCE };
        out[n++] = (struct rparam){ route_param_live(r, level) ? RK_PARAM : RK_NONE, (uint8_t)level, MSG_CHAIN_P_LEVEL };
        if (o)
            out[n++] = (struct rparam){ route_param_live(r, RP_OUT_PAN + row) ? RK_PARAM : RK_NONE,
                                        (uint8_t)(RP_OUT_PAN + row), MSG_CHAIN_P_PAN };
    } else if (sel.kind == SEL_SPLIT || sel.kind == SEL_MERGE || sel.kind == SEL_SPLIT3 || sel.kind == SEL_MERGE3) {
        int merge = sel.kind == SEL_MERGE || sel.kind == SEL_MERGE3, third = sel.kind >= SEL_SPLIT3;
        for (int i = 0; i < 3; i++)
            out[n++] = (struct rparam){ RK_PARAM, (uint8_t)((third ? RP_JOINT3 : RP_JOINT) +
                                                            (merge ? JOINT_MIX : JOINT_BALANCE) + i),
                                        joint_labels[merge][i] };
        if (third) {
            out[n++] = (struct rparam){ RK_POS, 0, MSG_CHAIN_P_POSITION };
            out[n++] = (struct rparam){ RK_ROW, 0, MSG_CHAIN_P_ROW };
        }
    }
    return n;
}

/* its value and the largest it takes */
static int rp_get(const struct ui_ctx *ui, const struct rparam *rp, int *max)
{
    const struct preset_route *r = route(ui);
    int split = sel.kind == SEL_SPLIT3, cur = 0;
    uint8_t kinds[4];
    switch (rp->kind) {
    case RK_PARAM:
        *max = 100;
        return route_param(r, rp->id);
    case RK_LIST:
        *max = end_options(ui, sel.cell >> 1, sel.cell & 1, kinds, &cur) - 1;
        return cur;
    case RK_POS:
        *max = ROUTE_COLS;
        return split ? r->in[2].col : r->out[2].col;
    case RK_ROW:
        *max = 1;
        return split ? r->in[2].row : r->out[2].row;
    default:
        *max = 0;
        return 0;
    }
}

/* `tell`: a toast when the routing cannot take it (a loop, a row with blocks) */
static void rp_put(struct ui_ctx *ui, const struct rparam *rp, int v, int tell)
{
    const struct preset_route *r = route(ui);
    int max, cur = rp_get(ui, rp, &max), ok = 1, split = sel.kind == SEL_SPLIT3;
    v = v < 0 ? 0 : v > max ? max : v;
    if (v == cur || rp->kind == RK_NONE)
        return;
    if (rp->kind == RK_PARAM) {
        rig_joint(ui->rig, rp->id, v);
    } else if (rp->kind == RK_LIST) {
        uint8_t kinds[4];
        end_options(ui, sel.cell >> 1, sel.cell & 1, kinds, &cur);
        ok = end_apply(ui, sel.cell >> 1, sel.cell & 1, kinds[v]);
    } else {
        int row = rp->kind == RK_ROW ? v : split ? r->in[2].row : r->out[2].row;
        int col = rp->kind == RK_POS ? v : split ? r->in[2].col : r->out[2].col;
        ok = split ? rig_route_in(ui->rig, 2, RIN_SPLIT, row, col) : rig_route_out(ui->rig, 2, ROUT_MERGE, row, col);
    }
    if (!ok && tell)
        ui_toast(T(MSG_CHAIN_NOT_HERE));
    ui_changed();
}

/* how many parameters the selection has */
static int param_total(const struct ui_ctx *ui)
{
    struct rparam rp[6];
    if (sel.kind == SEL_TEMPO)
        return 2;
    if (sel.kind != SEL_CELL)
        return rparams(ui, rp);
    int slot = selected_slot(ui);
    return slot >= 0 ? rig_param_count(ui->rig, slot) : 0;
}

static int pages(const struct ui_ctx *ui)
{
    int n = param_total(ui);
    return n > 3 ? (n + 2) / 3 : 1;
}

static void param_turn(struct ui_ctx *ui, int i, int d, int fast)
{
    int k = sel.page * 3 + i;
    if (k >= param_total(ui))
        return;
    if (sel.kind == SEL_TEMPO && i == 0) {
        rig_set_bpm(ui->rig, ui->rig->preset.bpm + fast);   /* like the preset screen */
    } else if (sel.kind == SEL_TEMPO) {
        rig_set_volume(ui->rig, ui->rig->preset.volume + d);
    } else if (sel.kind != SEL_CELL) {
        struct rparam rp[6];
        int max;
        rparams(ui, rp);
        rp_put(ui, &rp[k], rp_get(ui, &rp[k], &max) + d, 1);
        return;
    } else {
        rig_param_nudge(ui->rig, selected_slot(ui), k, fast);
    }
    ui_changed();
}

static void on_param(struct ui_ctx *ui, const struct gesture *g)
{
    static int start;
    int i = g->tag, k = sel.page * 3 + i;
    if (k >= param_total(ui))
        return;
    if (sel.kind != SEL_CELL && sel.kind != SEL_TEMPO) {
        struct rparam rp[6];
        int max, cur;
        rparams(ui, rp);
        cur = rp_get(ui, &rp[k], &max);
        if (g->kind == GESTURE_TAP && rp[k].kind == RK_LIST) {  /* a tap: the next one, around */
            rp_put(ui, &rp[k], cur >= max ? 0 : cur + 1, 1);
        } else if (g->kind == GESTURE_DRAG) {
            if (g->first)
                start = cur;
            int dv = g->vertical ? -g->dy : g->dx;
            rp_put(ui, &rp[k], start + (max >= 100 ? dv * 100 / PARAM_DRAG_PX : dv / LIST_DRAG_PX), 0);
        }
        return;
    }
    if (g->kind != GESTURE_DRAG)
        return;
    if (sel.kind == SEL_CELL) {
        ui_param_drag(ui, selected_slot(ui), k, g);
        return;
    }
    if (i == 0)
        ui_bpm_drag(ui, g);
    else
        ui_volume_drag(ui, g);
}

/* the page button: the next three parameters, round to the first */
static void on_page(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    int n = pages(ui);
    sel.page = sel.page + 1 >= n ? 0 : sel.page + 1;
    ui->rev++;
}

/* a segment: a mode or the third row, or one of an end's choices */
static void on_seg(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (s.seg_form == SF_MODES) {
        mode_tap(ui, g->tag);
        return;
    }
    struct rparam rp[6];
    if (sel.kind == SEL_END && rparams(ui, rp) > 0)
        rp_put(ui, &rp[0], g->tag, 1);
}

/* ---------------------------------------------------------------- drawing helpers */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

/* a label that may end in "...": set when the text differs from the one last given (a hash of it) */
static void set_cut(lv_obj_t *label, uint32_t *last, const char *text)
{
    uint32_t h = 2166136261u;
    for (const char *t = text; *t; t++)
        h = (h ^ (uint8_t)*t) * 16777619u;
    if (h != *last) {
        *last = h;
        lv_label_set_text(label, text);
    }
}

static void set_outline(lv_obj_t *o, int w)
{
    if (lv_obj_get_style_outline_width(o, 0) != w)
        lv_obj_set_style_outline_width(o, w, 0);
}

/* the wire through the given corners, each corner rounded (a quadratic curve, like the design's roundPath); set
   only when it moved */
static void wire_set(struct wire *w, const int (*pts)[2], int n, uint32_t color)
{
    lv_point_precise_t p[WIRE_PTS];
    int k = 0;
    p[k++] = (lv_point_precise_t){ pts[0][0], pts[0][1] };
    for (int i = 1; i < n - 1 && k + 6 < WIRE_PTS; i++) {
        float px = (float)pts[i - 1][0], py = (float)pts[i - 1][1], x = (float)pts[i][0], y = (float)pts[i][1];
        float nx = (float)pts[i + 1][0], ny = (float)pts[i + 1][1];
        /* the wires are horizontal and vertical: a segment's length is |dx| + |dy| */
        float l1 = (x > px ? x - px : px - x) + (y > py ? y - py : py - y);
        float l2 = (nx > x ? nx - x : x - nx) + (ny > y ? ny - y : y - ny);
        float r = CORNER;
        if (r > l1 / 2)
            r = l1 / 2;
        if (r > l2 / 2)
            r = l2 / 2;
        if (r < 0.5f) {
            p[k++] = (lv_point_precise_t){ (int32_t)x, (int32_t)y };
            continue;
        }
        float ax = x - (x - px) / l1 * r, ay = y - (y - py) / l1 * r;
        float bx = x + (nx - x) / l2 * r, by = y + (ny - y) / l2 * r;
        for (int j = 0; j <= 4; j++) {
            float t = (float)j / 4, u = 1 - t;
            float qx = u * u * ax + 2 * u * t * x + t * t * bx, qy = u * u * ay + 2 * u * t * y + t * t * by;
            p[k++] = (lv_point_precise_t){ (int32_t)(qx + 0.5f), (int32_t)(qy + 0.5f) };
        }
    }
    p[k++] = (lv_point_precise_t){ pts[n - 1][0], pts[n - 1][1] };
    if (k != w->n || memcmp(p, w->pts, (size_t)k * sizeof p[0]) != 0) {
        memcpy(w->pts, p, (size_t)k * sizeof p[0]);
        w->n = k;
        lv_line_set_points(w->line, w->pts, (uint32_t)k);
    }
    if (lv_color_to_u32(lv_obj_get_style_line_color(w->line, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_line_color(w->line, rgb(color), 0);
    show(w->line, 1);
}

static void wire_create(struct wire *w)
{
    w->line = lv_line_create(s.graph);
    lv_obj_set_pos(w->line, 0, 0);
    lv_obj_set_style_line_width(w->line, 2, 0);
    lv_obj_set_style_line_rounded(w->line, 1, 0);
    lv_obj_set_style_line_color(w->line, rgb(C_TRACE), 0);
    lv_obj_clear_flag(w->line, LV_OBJ_FLAG_CLICKABLE);
    w->n = 0;
}

/* a pill of the bar */
static lv_obj_t *pill(lv_obj_t *root, uint32_t bg)
{
    lv_obj_t *o = theme_box(root, BAR_X, PILL_Y, PILL_H, PILL_H, bg);
    lv_obj_set_style_radius(o, R_ROUND, 0);
    return o;
}

/* MENU's white ring round a pill: what a push does */
static void ringed(lv_obj_t *o)
{
    lv_obj_set_style_outline_color(o, rgb(C_PRIMARY), 0);
    lv_obj_set_style_outline_width(o, 2, 0);
}

/* ---------------------------------------------------------------- creating */

static void create_graph(lv_obj_t *root)
{
    s.graph = theme_box(root, 0, GRAPH_Y, UI_W, GRAPH_H, C_BG);
    for (int i = ROUTE_ROWS - 1; i >= 0; i--)       /* row 1's wire over the others */
        wire_create(&s.w[i]);
    for (int i = 0; i < 2 * ROUTE_ROWS; i++) {      /* a pill END_H high or a small ring: the same radius */
        s.ends[i] = theme_box(s.graph, 0, 0, END_W, END_H, C_SURFACE);
        lv_obj_set_style_radius(s.ends[i], R_TILE, 0);
        lv_obj_set_style_border_width(s.ends[i], 2, 0);
        lv_obj_set_style_border_color(s.ends[i], rgb(C_SURFACE), 0);
        lv_obj_set_ext_click_area(s.ends[i], 8);
        s.end_text[i] = theme_label(s.ends[i], &font_label_14, C_SECOND, 0);
        lv_obj_center(s.end_text[i]);
        gesture_bind(s.ends[i], on_pill, i);
    }
    s.laid = 0;
    for (int c = 0; c < ROUTE_CELLS; c++) {
        tile_named_create(&s.cells[c], s.graph);
        gesture_bind_drag(s.cells[c].t.box, on_cell, c, MOVE_HOLD_MS);
    }
    for (int c = 0; c < ROUTE_COLS; c++) {
        s.info[c] = theme_label(s.cells[c].t.box, &font_label_14, C_SECOND, 0);
        lv_label_set_long_mode(s.info[c], LV_LABEL_LONG_DOT);
        lv_obj_add_flag(s.info[c], LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i < JOINTS; i++) {
        s.joint_hit[i] = theme_box(s.graph, 0, 0, JOINT_W, CH2 + 8, C_BG);
        lv_obj_set_style_bg_opa(s.joint_hit[i], LV_OPA_TRANSP, 0);
        gesture_bind(s.joint_hit[i], on_joint, i);
        s.joints[i] = theme_box(s.joint_hit[i], (JOINT_W - DIAMOND) / 2, 0, DIAMOND, DIAMOND, C_SECOND);
        lv_obj_set_style_outline_color(s.joints[i], rgb(C_PRIMARY), 0);
        lv_obj_set_style_outline_pad(s.joints[i], 2, 0);
        lv_obj_set_style_transform_pivot_x(s.joints[i], DIAMOND / 2, 0);
        lv_obj_set_style_transform_pivot_y(s.joints[i], DIAMOND / 2, 0);
        lv_obj_set_style_transform_rotation(s.joints[i], 450, 0);
    }
    s.gap_bar = theme_box(s.graph, 0, 0, 3, CH2, C_CLIP);
    lv_obj_add_flag(s.gap_bar, LV_OBJ_FLAG_HIDDEN);

    if (s.fly.t.box)                        /* on the top layer: a new language builds the screens again */
        lv_obj_delete(s.fly.t.box);
    tile_named_create(&s.fly, lv_layer_top());
    lv_obj_add_flag(s.fly.t.box, LV_OBJ_FLAG_HIDDEN);
}

static void bin_draw(lv_event_t *e)
{
    lv_area_t a;
    if (s.bin_lit)
        return;
    lv_obj_get_coords(s.bin, &a);
    tile_dashes(lv_event_get_layer(e), &a, R_CARD, C_CLIP);
}

static void create_bar(lv_obj_t *root)
{
    /* a block: On / Off, its effect, its place, the page, Edit */
    block_pills_create(&s.pills, root, PILL_Y);
    gesture_bind(s.pills.power, on_power, 0);
    gesture_bind(s.pills.model, on_model, 0);
    gesture_bind(s.pills.page, on_page, 0);
    s.place = theme_label(root, &font_label_14, C_SECOND, 0);
    const char *edit = T(MSG_CHAIN_EDIT);
    int ew = 2 * PILL_PAD + text_w(edit, &font_body_16);
    s.edit = pill(root, C_ACCENT);
    s.edit_x = (int16_t)(BAR_R - ew);
    lv_obj_set_pos(s.edit, BAR_R - ew, PILL_Y);
    lv_obj_set_width(s.edit, ew);
    ringed(s.edit);
    gesture_bind(s.edit, on_edit, 0);
    lv_obj_t *et = theme_label(s.edit, &font_body_16, C_BG, 0);
    lv_label_set_text(et, edit);
    lv_obj_center(et);
    const char *levels = T(MSG_LEVELS_TITLE);
    int lw = 2 * PILL_PAD + text_w(levels, &font_body_16);
    s.levels = pill(root, C_SURFACE);
    s.levels_x = (int16_t)(s.edit_x - GAP - lw);
    lv_obj_set_pos(s.levels, s.levels_x, PILL_Y);
    lv_obj_set_width(s.levels, lw);
    gesture_bind(s.levels, on_levels, 0);
    lv_obj_t *lt = theme_label(s.levels, &font_body_16, C_PRIMARY, 0);
    lv_label_set_text(lt, levels);
    lv_obj_center(lt);

    /* the other forms: a title (and a note), the segments, Tap tempo */
    s.title = theme_label(root, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.title, 100);
    lv_obj_set_pos(s.title, BAR_X, TITLE_Y);
    s.note = theme_label(root, &font_label_14, C_SECOND, 0);
    theme_one_line(s.note, 100);
    segs_create(&s.seg, root, PILL_Y, PILL_H, &font_label_14, on_seg);
    const char *tap = T(MSG_FSKEYS_FN_TAP);
    int tw = 2 * PILL_PAD + text_w(tap, &font_body_16);
    s.tap = pill(root, C_ACCENT);
    s.tap_x = (int16_t)(BAR_R - tw);
    lv_obj_set_pos(s.tap, BAR_R - tw, PILL_Y);
    lv_obj_set_width(s.tap, tw);
    ringed(s.tap);
    gesture_bind(s.tap, on_tap, 0);
    lv_obj_t *tt = theme_label(s.tap, &font_body_16, C_BG, 0);
    lv_label_set_text(tt, tap);
    lv_obj_center(tt);

    /* carrying: what letting go does, and the bin */
    s.drag_box = theme_box(root, BAR_X, BAR_Y, 100, BAR_H, C_SURFACE);
    lv_obj_set_style_radius(s.drag_box, R_CARD, 0);
    s.drag_name = theme_label(s.drag_box, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.drag_name, 60);
    lv_obj_set_pos(s.drag_name, 12, (BAR_H - LH_14) / 2);
    s.drag_text = theme_label(s.drag_box, &font_label_14, C_SECOND, 0);
    theme_one_line(s.drag_text, 60);
    const char *bin = T(MSG_CHAIN_BIN);
    int bw = 2 * BIN_PAD + 15 + 6 + text_w(bin, &font_label_14);
    s.bin_x = (int16_t)(BAR_R - bw);
    s.bin = theme_box(root, BAR_R - bw, BAR_Y, bw, BAR_H, C_BG);
    lv_obj_set_style_radius(s.bin, R_CARD, 0);
    lv_obj_add_event_cb(s.bin, bin_draw, LV_EVENT_DRAW_MAIN_END, 0);
    s.bin_icon = theme_icon(s.bin, &icon_trash, C_CLIP);
    lv_obj_set_pos(s.bin_icon, BIN_PAD, (BAR_H - 15) / 2);
    s.bin_text = theme_label(s.bin, &font_label_14, C_CLIP, 0);
    lv_label_set_text(s.bin_text, bin);
    lv_obj_set_pos(s.bin_text, BIN_PAD + 15 + 6, (BAR_H - LH_12) / 2);
    s.bin_lit = 0;

    lv_obj_t *all[] = { s.place, s.edit, s.levels, s.title, s.note, s.seg.box, s.tap, s.drag_box, s.bin };
    for (unsigned i = 0; i < sizeof all / sizeof all[0]; i++)
        lv_obj_add_flag(all[i], LV_OBJ_FLAG_HIDDEN);
    s.title_set = s.note_set = s.drag_name_set = s.drag_text_set = 0;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    create_graph(root);
    create_bar(root);
    dock_create(&s.dock, root);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_param, i);
}

/* ---------------------------------------------------------------- refreshing */

/* the name on a row's own end */
static const char *end_name(const struct ui_ctx *ui, int row, int out)
{
    const struct preset_route *r = route(ui);
    const struct route_ends *e = &view.e[row];
    if (!out)
        return e->src == REND_RTN ? "RTN" : e->src == REND_AUX ? "AUX" : "IN";
    if (e->dst == REND_SND)
        return "SND";
    if (!r->out[row].pan) {                         /* the mode's pan: dual, a side each */
        int pan = route_out_pan(r, row);
        if (pan == 0 || pan == 100)
            return pan ? "OUT R" : "OUT L";
    }
    return "OUT";
}

/* a row's end: its pill or its ring (white while selected: MENU's cursor); returns the x its wire runs to */
static int end_place(const struct ui_ctx *ui, int row, int out)
{
    int i = row * 2 + out, kind = end_shown(row, out), y = wire_y(row);
    int lit = !drag.active && drag.joint < 0 && sel.kind == SEL_END && sel.cell == i;
    lv_obj_t *o = s.ends[i];
    show(o, kind != 0);
    if (!kind)
        return out ? X_R : X_L;
    if (kind == 2) {                                /* a link: a ring on the wire's corner */
        int x = out ? X_R : X_L;
        lv_obj_set_pos(o, x - PORT / 2, y - PORT / 2);
        lv_obj_set_size(o, PORT, PORT);
        theme_set_bg(o, C_BG);
        theme_set_border(o, lit ? C_PRIMARY : C_TRACE);
        theme_set_text(s.end_text[i], "");
        return x;
    }
    const char *text = end_name(ui, row, out);
    int w = text_w(text, &font_label_14) + 2 * (2 + 4);
    w = w < END_W ? END_W : w;
    int x = out ? (w > END_W ? UI_W - 4 - w : X_OUT) : X_IN;     /* a wider OUT L / OUT R takes the gutter */
    lv_obj_set_pos(o, x, y - END_H / 2);
    lv_obj_set_size(o, w, END_H);
    theme_set_bg(o, C_SURFACE);
    theme_set_border(o, lit ? C_PRIMARY : C_SURFACE);
    theme_set_text(s.end_text[i], text);
    theme_set_color(s.end_text[i], lit ? C_PRIMARY : C_SECOND);
    return out ? x : x + w;
}

/* One wire per strand: row 1 (and on into row 2 in series), and each other row from its own input, or from its
   split's diamond down to the corridor above it and round the left, to its own output, or round the right and
   along that corridor to its merge's diamond. */
static void refresh_wires(struct ui_ctx *ui)
{
    const struct route_ends *e = view.e;
    int rows = view.rows, series = rows > 1 && e[1].src == REND_PREV, x_in[ROUTE_ROWS], x_out[ROUTE_ROWS];
    int pts[10][2], n = 0;
#define P(x, y) (pts[n][0] = (x), pts[n][1] = (y), n++)
    if (drag.joint == 1 && drag.out)
        view.jx[1] = X_OUT + END_W / 2;             /* the merge carried onto OUT */
    for (int row = 0; row < ROUTE_ROWS; row++) {
        x_in[row] = end_place(ui, row, 0);
        x_out[row] = end_place(ui, row, 1);
    }

    P(x_in[0], wire_y(0));
    if (series) {
        P(X_R, wire_y(0));
        P(X_R, mid_y(0));
        P(X_L, mid_y(0));
        P(X_L, wire_y(1));
        P(x_out[1], wire_y(1));
    } else {
        P(x_out[rows == 1], wire_y(0));
    }
    wire_set(&s.w[0], (const int (*)[2])pts, n, C_TRACE);

    for (int row = 1; row < ROUTE_ROWS; row++) {
        if (row >= rows || (row == 1 && series)) {
            show(s.w[row].line, 0);
            continue;
        }
        int js = row == 1 ? 0 : 2, jm = js + 1, y = wire_y(row), up = mid_y(row - 1), down = up;
        if (e[row].src == REND_SPLIT && e[row].dst == REND_MERGE && view.jx[jm] < view.jx[js])
            up -= 1, down += 1;                     /* the two would run over each other in the corridor */
        n = 0;
        if (e[row].src == REND_SPLIT) {
            P(view.jx[js], wire_y(e[row].srow));
            P(view.jx[js], up);
            P(X_L, up);
            P(X_L, y);
        } else {
            P(x_in[row], y);
        }
        if (e[row].dst == REND_MERGE) {
            P(X_R, y);
            P(X_R, down);
            P(view.jx[jm], down);
            P(view.jx[jm], wire_y(e[row].drow));
        } else {
            P(x_out[row], y);
        }
        int lit = !drag.active && (sel.kind == joint_sel[js] || sel.kind == joint_sel[jm] || drag.joint == js ||
                                   drag.joint == jm || (row == 1 && drag.joint >= 0 && drag.joint < 2));
        wire_set(&s.w[row], (const int (*)[2])pts, n, lit ? C_SECOND : C_TRACE);
    }
#undef P

    int h = cell_h() + 8;
    for (int j = 0; j < JOINTS; j++) {
        show(s.joint_hit[j], view.jshown[j]);
        if (!view.jshown[j])
            continue;
        int lit = !drag.active && (sel.kind == joint_sel[j] || drag.joint == j);
        lv_obj_set_pos(s.joint_hit[j], view.jx[j] - JOINT_W / 2, wire_y(view.jrow[j]) - h / 2);
        lv_obj_set_height(s.joint_hit[j], h);
        lv_obj_set_y(s.joints[j], (h - DIAMOND) / 2);
        theme_set_bg(s.joints[j], lit ? C_PRIMARY : C_SECOND);
        set_outline(s.joints[j], lit ? 2 : 0);
    }
}

/* where a carried block would land: itself, in a dashed frame */
static void ghost(struct ui_ctx *ui, struct tile_named *n, uint32_t dash)
{
    int moved = slot_at(ui, drag.from);
    char name[32];
    ui_slot_name(ui, moved, name, sizeof name);
    tile_named_ghost(n, ui_slot_tag(ui, moved), name, drag.menu, dash);
}

/* one row: under a block's name the real gear of an amp or a cab, else the first parameter (its value alone where
   both do not fit); on two lines under a name on one */
__attribute__((noinline, minsize)) static void refresh_info(const struct ui_ctx *ui, int k, int slot, int on)
{
    const char *gear = gear_of(ui->rig->preset.slot[slot].id);
    struct rig_param rp;
    char text[64] = "";
    int two = s.cells[k].lines != 2;
    if (gear) {
        lv_snprintf(text, sizeof text, "%s", gear);
    } else if (rig_param(ui->rig, slot, 0, &rp) == 0) {
        lv_snprintf(text, sizeof text, "%s %s", rp.def.name, rp.text);
        if (text_w(text, &font_label_14) > cell_w() - 9)
            lv_snprintf(text, sizeof text,
                        two && text_w(rp.def.name, &font_label_14) <= cell_w() - 9 ? "%s\n%s" : "%.0s%s", rp.def.name,
                        rp.text);
    }
    lv_obj_set_pos(s.info[k], 4, two ? TILE_INFO_Y : TILE_INFO_Y + 16);
    lv_obj_set_height(s.info[k], two ? 32 : 16);
    set_cut(s.info[k], &s.info_set[k], text);
    theme_set_color(s.info[k], on ? C_SECOND : C_QUIET);
}

static void refresh_cells(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    struct route_view after;
    const struct route_view *v = &view.v;
    const struct target *o = drag.active ? &drag.over : 0;
    int insert = o && o->kind == T_INSERT, moved = drag.active ? slot_at(ui, drag.from) : -1;
    show(s.gap_bar, o && o->kind == T_FULL);
    if (o && o->kind == T_FULL) {
        lv_obj_set_pos(s.gap_bar, gap_x(o->gap) - 1, cell_y(o->row * ROUTE_COLS));
        lv_obj_set_height(s.gap_bar, cell_h());
    }
    int laid = view.rows == 1 ? 8 + view.v.n : view.rows;
    if (s.laid != laid) {                           /* the rows changed: the cells' places and size */
        s.laid = (uint8_t)laid;
        for (int k = 0; k < ROUTE_CELLS; k++)
            tile_named_place(&s.cells[k], cell_x(k), cell_y(k), cell_w(), cell_h());
        for (int k = 0; k < ROUTE_COLS; k++) {
            lv_obj_set_width(s.info[k], cell_w() - 9);
            s.info_set[k] = 0;
        }
    }
    if (insert) {
        route_view(p, &drag.preview, &after);
        v = &after;
    }
    for (int k = 0; k < ROUTE_CELLS; k++) {
        struct tile_named *n = &s.cells[k];
        int c = v->cell[k], shown = k < view.rows * ROUTE_COLS && c >= 0 && (drag.active || v->place[c] >= 0);
        show(n->t.box, shown);
        if (k < ROUTE_COLS)
            show(s.info[k], 0);
        if (!shown)
            continue;
        int slot = slot_at(ui, c), ring = !drag.active && drag.joint < 0 && sel.kind == SEL_CELL && sel.cell == c;
        if (insert) {                       /* the grid as the drop would leave it */
            slot = -1;
            for (int i = 0; i < PRESET_SLOTS; i++)
                if (drag.preview.cell[i] == c && p->slot[i].menu >= 0)
                    slot = i;
            if (slot == moved) {
                ghost(ui, n, theme_menu_color(drag.menu));
                continue;
            }
        } else if (o && o->cell == c && (o->kind == T_PLACE || o->kind == T_SWAP)) {
            ghost(ui, n, o->kind == T_SWAP ? C_PRIMARY : theme_menu_color(drag.menu));
            continue;
        }
        if (drag.active && drag.from == c && !insert) {     /* the place it leaves */
            tile_named_empty(n, 0);
            continue;
        }
        if (slot < 0) {
            tile_named_empty(n, ring ? C_PRIMARY : 0);
            continue;
        }
        int on = p->slot[slot].on;
        char name[32];
        ui_slot_name(ui, slot, name, sizeof name);
        tile_named_set(n, ui_slot_tag(ui, slot), name, p->slot[slot].menu, on,
                       ring ? (on ? slot_color(ui, slot) : C_SECOND) : 0);
        if (view.rows == 1) {
            refresh_info(ui, k, slot, on);
            show(s.info[k], 1);
        }
    }
}

/* where a cell is, apart from the series' order: "Path A · 2", "Row 2 · 3"; "" in series */
static void lane_text(const struct ui_ctx *ui, int cell, char *out, unsigned size)
{
    ui_place_text(ui, cell, out, size);
}

/* "goes to Path B · 6" (closed up in series a block goes before, after or between others instead) */
static void goes_to(const struct ui_ctx *ui, int cell, char *out, unsigned size)
{
    char lane[32];
    lane_text(ui, cell, lane, sizeof lane);
    lv_snprintf(out, size, T(MSG_CHAIN_GOES_TO), lane);
}

/* the bar while something is carried: the name and what letting go does; 1 = over the bin */
static int drag_texts(struct ui_ctx *ui, char *name, unsigned nsize, char *out, unsigned size, uint32_t *color)
{
    const struct preset_route *rt = route(ui);
    char a[32] = "", b[32] = "";
    *color = C_SECOND;
    if (drag.joint >= 0) {
        static const uint16_t names[JOINTS] = { MSG_CHAIN_SPLIT, MSG_CHAIN_MERGE, MSG_CHAIN_SPLIT3, MSG_CHAIN_MERGE3 };
        lv_snprintf(name, nsize, "%s", T(names[drag.joint]));
        if (drag.joint == 2)
            lv_snprintf(out, size, T(MSG_CHAIN_SPLIT3_FROM), rt->in[2].row + 1, rt->in[2].col + 1);
        else if (drag.joint == 3)
            lv_snprintf(out, size, T(MSG_CHAIN_MERGE3_INTO), rt->out[2].row + 1, rt->out[2].col);
        else if (drag.joint == 1 && drag.out)
            lv_snprintf(out, size, "%s", T(MSG_CHAIN_TO_LR));
        else if (drag.joint == 0)
            lv_snprintf(out, size, T(MSG_CHAIN_SPLIT_BEFORE), rt->split + 1);
        else
            lv_snprintf(out, size, T(MSG_CHAIN_MERGE_AFTER), rt->merge);
        return 0;
    }
    const struct target *o = &drag.over;
    int moved = slot_at(ui, drag.from);
    ui_slot_name(ui, moved, name, nsize);
    switch (o->kind) {
    case T_TRASH:
        lv_snprintf(out, size, "%s", T(MSG_CHAIN_GOES_AWAY));
        return 1;
    case T_SWAP:
        ui_slot_name(ui, slot_at(ui, o->cell), a, sizeof a);
        lv_snprintf(out, size, T(MSG_CHAIN_SWAPS_WITH), a);
        break;
    case T_INSERT: {                        /* its neighbours in its lane after the drop */
        int8_t cells[ROUTE_CELLS];
        int n = route_lane_cells(&drag.preview, o->lane, cells), k = 0, before = -1, after = -1;
        while (k < n && cells[k] != o->cell)
            k++;
        for (int i = k - 1; i >= 0 && before < 0; i--)
            for (int sl = 0; sl < PRESET_SLOTS; sl++)
                if (drag.preview.cell[sl] == cells[i] && ui->rig->preset.slot[sl].menu >= 0 && sl != moved)
                    before = sl;
        for (int i = k + 1; i < n && after < 0; i++)
            for (int sl = 0; sl < PRESET_SLOTS; sl++)
                if (drag.preview.cell[sl] == cells[i] && ui->rig->preset.slot[sl].menu >= 0 && sl != moved)
                    after = sl;
        if (before >= 0)
            ui_slot_name(ui, before, a, sizeof a);
        if (after >= 0)
            ui_slot_name(ui, after, b, sizeof b);
        if (before >= 0 && after >= 0) {
            lv_snprintf(out, size, T(MSG_CHAIN_GOES_BETWEEN), a, b);
            break;
        }
        if (after >= 0) {
            lv_snprintf(out, size, T(MSG_CHAIN_GOES_BEFORE), b);
            break;
        }
        if (before >= 0)
            lv_snprintf(out, size, T(MSG_CHAIN_GOES_AFTER), a);
        else                                /* alone in its lane: said as a place */
            goes_to(ui, o->cell, out, size);
        break;
    }
    case T_PLACE:
        goes_to(ui, o->cell, out, size);
        break;
    case T_FULL:
        lv_snprintf(out, size, "%s", T(MSG_CHAIN_NO_ROOM));
        *color = C_CLIP;
        break;
    default:
        lv_snprintf(out, size, "%s", T(MSG_CHAIN_STAYS));
        break;
    }
    return 0;
}

/* the segments, right-aligned at `right`, n of them, those in `lit` picked, padded as the title beside them leaves
   room; returns their left edge */
static int bar_segs(const char *const *texts, int n, unsigned lit, int right)
{
    int pad = (right - BAR_X - TITLE_MIN - GAP - segs_width(&s.seg, texts, n, 0)) / (2 * n);
    pad = pad > SEG_PAD ? SEG_PAD : pad < SEG_PAD_MIN ? SEG_PAD_MIN : pad;
    return segs_lay(&s.seg, texts, n, lit, 0, right, pad);
}

/* the page button left of `right` when there is more than one page; returns what it leaves */
static int page_lay(struct ui_ctx *ui, int right)
{
    return block_pills_page(&s.pills, sel.page, pages(ui), right);
}

static void title_lay(const char *text, int right)
{
    int fits = text_w(text, &font_body_16) <= right - BAR_X;
    show(s.title, fits);                    /* cut short it says less than the segments beside it: left out */
    if (!fits)
        return;
    set_cut(s.title, &s.title_set, text);
    lv_obj_set_width(s.title, right - BAR_X);
}

static void bar_block(struct ui_ctx *ui, int slot)
{
    const struct rig *r = ui->rig;
    char name[32], place[32];
    int on = r->preset.slot[slot].on;
    uint32_t c = slot_color(ui, slot);
    int pw = block_pills_power(&s.pills, r, slot, c, BAR_X);

    /* from the right: Edit (placed in create), the page, the place */
    int right = page_lay(ui, s.levels_x - GAP);
    if (r->preset.route.mode == ROUTE_SERIAL && route_plain(&r->preset.route))
        lv_snprintf(place, sizeof place, T(MSG_CHAIN_PLACE_OF), pos_of(ui, slot) + 1, r->preset.count);
    else
        lane_text(ui, sel.cell, place, sizeof place);
    theme_set_text(s.place, place);
    int plw = text_w(place, &font_label_14);
    lv_obj_set_pos(s.place, right - plw, BAR_Y + (BAR_H - LH_12) / 2);

    /* the effect: its colour, its name (cut to what is left), › */
    int mx = BAR_X + pw + GAP;
    ui_slot_name(ui, slot, name, sizeof name);
    block_pills_model(&s.pills, name, on, c, mx, right - plw - GAP - mx - PILLS_MODEL_FIXED);
}

static void refresh_bar(struct ui_ctx *ui)
{
    char text[128], name[48], opt[SEGS][24];
    int slot = selected_slot(ui), form;
    if (drag.active || drag.joint >= 0)
        form = F_DRAG;
    else if (sel.kind == SEL_TEMPO)
        form = F_TEMPO;
    else if (sel.kind == SEL_CELL)
        form = slot >= 0 ? F_BLOCK : F_EMPTY;
    else
        form = sel.kind == SEL_END && sel.cell ? F_END : F_PATH;
    block_pills_show(&s.pills, form == F_BLOCK, form == F_BLOCK);
    show(s.place, form == F_BLOCK);
    show(s.edit, form == F_BLOCK);
    show(s.levels, form == F_BLOCK);
    if (form == F_BLOCK || form == F_DRAG)
        show(s.title, 0);                   /* the others: title_lay */
    show(s.note, form == F_EMPTY);
    segs_show(&s.seg, form == F_PATH || form == F_END);
    show(s.tap, form == F_TEMPO);
    show(s.drag_box, form == F_DRAG);
    show(s.bin, form == F_DRAG && drag.active);
    if (form != F_BLOCK && form != F_PATH && form != F_END)
        show(s.pills.page, 0);

    switch (form) {
    case F_BLOCK:
        bar_block(ui, slot);
        break;
    case F_EMPTY: {
        char place[32];
        lane_text(ui, sel.cell, place, sizeof place);
        if (!place[0])
            lv_snprintf(place, sizeof place, T(MSG_CHAIN_SLOT_N), view.v.place[sel.cell] + 1);
        const char *title = T(MSG_CHAIN_EMPTY_TITLE);
        int tw = text_w(title, &font_body_16);
        title_lay(title, BAR_X + tw);
        lv_snprintf(text, sizeof text, T(MSG_CHAIN_EMPTY_HINT), place);
        set_cut(s.note, &s.note_set, text);
        lv_obj_set_pos(s.note, BAR_X + tw + GAP, NOTE_Y);
        lv_obj_set_width(s.note, BAR_R - BAR_X - tw - GAP);
        break;
    }
    case F_PATH: {                          /* the signal path: the modes (lit while rows 1 and 2 follow one), row 3 */
        static const uint16_t names[SEGS] = { MSG_CHAIN_SEG_ONE, MSG_CHAIN_SEG_TWO, MSG_CHAIN_SEG_LR,
                                              MSG_CHAIN_SEG_ROW3 };
        const struct preset_route *rt = route(ui);
        const char *t[SEGS];
        unsigned lit = view.rows == 3 ? 1u << ROUTE_MODES : 0;
        if (route_mode_holds(rt))
            lit |= 1u << rt->mode;
        for (int i = 0; i < SEGS; i++)
            t[i] = T(names[i]);
        s.seg_form = SF_MODES;
        int x = page_lay(ui, bar_segs(t, SEGS, lit, BAR_R) - GAP);
        title_lay(T(MSG_CHAIN_SIGNAL_PATH), x);
        break;
    }
    case F_END: {                           /* where the row starts from / ends in: its choices */
        int row = sel.cell >> 1, out = sel.cell & 1, cur, n;
        uint8_t kinds[4];
        const char *t[SEGS];
        n = end_options(ui, row, out, kinds, &cur);
        for (int i = 0; i < n; i++)
            t[i] = end_text(ui, row, out, kinds[i], opt[i], sizeof opt[i]);
        s.seg_form = SF_END;
        int x = page_lay(ui, bar_segs(t, n, 1u << cur, BAR_R) - GAP);
        lv_snprintf(text, sizeof text, T(out ? MSG_CHAIN_ENDS_IN : MSG_CHAIN_STARTS_FROM),
                    view.rows == 1 ? 1 : row + 1);
        title_lay(text, x);
        break;
    }
    case F_TEMPO:
        title_lay(T(MSG_CHAIN_TEMPO_TITLE), s.tap_x - GAP);
        break;
    default: {                              /* carrying */
        uint32_t color;
        int over = drag_texts(ui, name, sizeof name, text, sizeof text, &color);
        int bx = drag.active ? s.bin_x - GAP : BAR_R, w = bx - BAR_X;
        lv_obj_set_width(s.drag_box, w);
        int nw = text_w(name, &font_body_16);
        nw = nw > w / 2 ? w / 2 : nw;
        set_cut(s.drag_name, &s.drag_name_set, name);
        lv_obj_set_width(s.drag_name, nw);
        set_cut(s.drag_text, &s.drag_text_set, text);
        theme_set_color(s.drag_text, color);
        lv_obj_set_pos(s.drag_text, 12 + nw + GAP, (BAR_H - LH_12) / 2 + 1);
        lv_obj_set_width(s.drag_text, w - 12 - nw - GAP - 12);
        if (over != s.bin_lit) {            /* over the bin: it fills red */
            s.bin_lit = over;
            lv_obj_invalidate(s.bin);
        }
        theme_set_bg(s.bin, over ? C_CLIP : C_BG);
        theme_set_icon(s.bin_icon, &icon_trash, over ? C_BG : C_CLIP);
        theme_set_color(s.bin_text, over ? C_BG : C_CLIP);
        break;
    }
    }
}

static void refresh_params(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    int total = param_total(ui), n = pages(ui);
    if (sel.page >= n)
        sel.page = n - 1;
    int slot = selected_slot(ui);
    for (int i = 0; i < DOCK_CELLS; i++) {
        int k = sel.page * 3 + i;
        char v[32];
        if (k >= total) {
            dock_empty(&s.dock, i);
            continue;
        }
        if (sel.kind == SEL_TEMPO) {                /* as the home's quick knobs show them */
            if (i) {
                lv_snprintf(v, sizeof v, "%d", r->preset.volume);
                dock_set(&s.dock, i, T(MSG_CHAIN_VOLUME), "", v, r->preset.volume / 100.0f, C_ACCENT, 0);
            } else {
                /* what knob 1 moves: the preset's tempo (rig_set_bpm), the one playing unless the global tempo
                   is on, which "Global" then says, as on the home */
                int global = r->global_bpm != 0, bpm = global ? r->preset.bpm : rig_tempo(r);
                lv_snprintf(v, sizeof v, T(MSG_CHAIN_BPM), bpm);
                dock_set(&s.dock, i, T(MSG_CHAIN_TEMPO), global ? T(MSG_PRESET_GLOBAL) : "", v, (bpm - 40) / 260.0f,
                         C_ACCENT, global);
            }
            continue;
        }
        if (sel.kind != SEL_CELL) {                 /* a diamond or a row's end */
            struct rparam rp[6];
            int max, cur;
            const char *value = v;
            rparams(ui, rp);
            cur = rp_get(ui, &rp[k], &max);
            if (rp[k].kind == RK_NONE) {
                dock_empty(&s.dock, i);
                continue;
            }
            if (rp[k].kind == RK_LIST) {
                uint8_t kinds[4];
                end_options(ui, sel.cell >> 1, sel.cell & 1, kinds, &cur);
                value = end_text(ui, sel.cell >> 1, sel.cell & 1, kinds[cur], v, sizeof v);
            } else {                                /* a split is before slot n, a merge after it; the row from 1 */
                int shown = rp[k].kind == RK_ROW || (rp[k].kind == RK_POS && sel.kind == SEL_SPLIT3) ? cur + 1 : cur;
                lv_snprintf(v, sizeof v, "%d", shown);
            }
            dock_set(&s.dock, i, T(rp[k].label), "", value, rp[k].kind == RK_PARAM ? cur / 100.0f : -1, C_ACCENT, 0);
            continue;
        }
        struct rig_param p;
        if (rig_param(r, slot, k, &p) != 0) {
            dock_empty(&s.dock, i);
            continue;
        }
        /* the block's tag on the first card; a parameter with a value per scene says so */
        int scene = rig_scene_param(r, slot, k);
        uint32_t c = slot_color(ui, slot);
        const char *tag = scene ? T(MSG_CHAIN_P_SCENE) : i == 0 ? ui_slot_tag(ui, slot) : "";
        dock_set_tag(&s.dock, i, p.def.name, tag, scene ? C_ACCENT : c, p.text, ui_param_frac(&p), c, 0);
    }
}

/* the selection starts over on another preset, and leaves what the routing does not have (any more) */
static void sync_selection(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    if (sel.loads != ui->rig->loads) {
        sel.loads = ui->rig->loads;
        if (sel.kind == SEL_TEMPO)                  /* swiping presets with tempo and volume open keeps them */
            return;
        sel.page = 0;
        sel.kind = SEL_END;
        sel.cell = 0;
        if (p->count) {
            sel.kind = SEL_CELL;
            sel.cell = p->route.cell[p->order[0]];
        }
    }
    int gone = 0;
    if (sel.kind == SEL_MERGE && !view.jshown[1] && view.jshown[0])
        sel.kind = SEL_SPLIT;                       /* dual: the merge went, the split is there */
    for (int j = 0; j < JOINTS; j++)
        gone |= sel.kind == joint_sel[j] && !view.jshown[j];
    gone |= sel.kind == SEL_END && !end_shown(sel.cell >> 1, sel.cell & 1);
    gone |= sel.kind == SEL_CELL && route_lane(&p->route, sel.cell) == ROUTE_HIDDEN;
    if (sel.kind == SEL_CELL && !gone) {            /* its block went: the next place shown, else the one before */
        int c = sel.cell;
        while (c < ROUTE_CELLS && view.v.place[c] < 0)
            c++;
        if (c == ROUTE_CELLS)
            for (c = sel.cell; c > 0 && view.v.place[c] < 0; c--)
                ;
        sel.cell = c;
    }
    if (gone) {
        sel.kind = SEL_END;
        sel.cell = 0;
        sel.page = 0;
    }
    if (sel.kind == SEL_CELL && slot_at(ui, sel.cell) >= 0)
        ui->sel = pos_of(ui, slot_at(ui, sel.cell));
}

static void enter(struct ui_ctx *ui)
{
    sel.loads = ui->rig->loads;
    if (ui->sel >= 0 && ui->sel < ui->rig->preset.count) {      /* the block of the edit screen */
        int c = ui->rig->preset.route.cell[ui->rig->preset.order[ui->sel]];
        if (c >= 0 && !(sel.kind == SEL_CELL && sel.cell == c)) {
            sel.kind = SEL_CELL;
            sel.cell = c;
            sel.page = 0;
        }
    }
}

static void refresh(struct ui_ctx *ui)
{
    if (ui->tempo_request) {                        /* BPM / VOL in the top bar: open, or (again) close */
        int show_it = ui->tempo_request == 2 || sel.kind != SEL_TEMPO;
        ui->tempo_request = 0;
        if (show_it) {
            sel.kind = SEL_TEMPO;
            sel.page = 0;
        } else {
            tempo_close(ui);
        }
    }
    top_bar_tabs(SCR_CHAIN);
    look(ui);
    sync_selection(ui);
    top_bar_tempo(sel.kind == SEL_TEMPO);
    refresh_wires(ui);
    refresh_cells(ui);
    refresh_params(ui);                             /* (the page is kept in range here; the bar shows it) */
    refresh_bar(ui);
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    drag_cancel();
    drag.joint = -1;
}

/* ---------------------------------------------------------------- controls */

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        step(ui, d);
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++)
        if (ev->type == IN_TURN && ev->id == k) {
            param_turn(ui, k - ENC_KNOB1, ev->delta, ev->fast);
            return 1;
        }
    int slot = selected_slot(ui);
    /* on a block MENU acts on release: a hold removes it instead */
    int block = sel.kind == SEL_CELL && slot >= 0;
    if (ui_menu_click(ev) && block) {
        ui_edit(pos_of(ui, slot));
        return 1;
    }
    if (ui_menu_held(ev) && block) {
        if (rig_remove(ui->rig, pos_of(ui, slot)) == 0)
            ui_toast(T(MSG_CHAIN_BLOCK_REMOVED));
        ui_changed();
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (sel.kind == SEL_TEMPO) {
            footswitch_tap(ui);
        } else if (block) {
            ui_menu_down();
        } else if (sel.kind == SEL_CELL) {
            browse(ui);
        } else if (sel.kind == SEL_END && (sel.cell || !route_mode_holds(route(ui)))) {
            struct rparam rp[6];                    /* an end's next source or destination, around */
            int max, cur;
            rparams(ui, rp);
            cur = rp_get(ui, &rp[0], &max);
            rp_put(ui, &rp[0], cur >= max ? 0 : cur + 1, 1);
        } else if (route_mode_holds(route(ui)) && sel.kind < SEL_SPLIT3) {
            rig_route_mode(ui->rig, (route(ui)->mode + 1) % ROUTE_MODES);
            ui_changed();
        }
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX) && slot >= 0) {
        rig_toggle(ui->rig, slot);
        ui_changed();
        return 1;
    }
    if (ui_pressed(ev, BTN_CTRL)) {                 /* a block: which footswitch switches it; else a new block */
        if (block)
            ui_link_block(slot);
        else
            browse(ui);
        return 1;
    }
    return 0;
}

const struct screen screen_chain = { create, enter, refresh, input, leave, 0 };
