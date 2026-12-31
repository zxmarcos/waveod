#include "ui/widgets/chain_map.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define DIAMOND  9
#define ICON_X   4                          /* CHAIN_MAP_SMALL: the icon, and the tag beside it (up to 4 letters) */
#define TEXT_X   20
#define C_WIRE   C_EDGE

/* each style's places: the first cell's x, from one column to the next, a cell's width; the cells' height and from
   one row to the next with two rows and with three; the wires' turns left and right of the cells; an end's pill
   (its height, the IN side's x, the OUT side's x and the width up to which it stays there) and a linked end's ring */
static const struct geo {
    int16_t x0, pitch, bw;
    int16_t ch2, row2, ch3, row3;
    int16_t x_l, x_r;
    int16_t pill_h, x_in, x_out, out_w;
    int16_t port;
} geos[2] = {
    [CHAIN_MAP_SMALL] = { 44, 68, 52, 26, 36, 24, 32, 22, 458, 16, 3, 446, 30, 8 },
    /* the CHAIN tab's grid (scr_chain.c), its two rows 4 px lower (still TILE_NAMED_H: the name under the tag) so
       that the map keeps a margin above and below them */
    [CHAIN_MAP_NAMED] = { 46, 66, 59, 36, 44, 26, 31, 20, 460, 20, UI_GUTTER, UI_W - UI_GUTTER - 26, 26, 10 },
};

static const struct geo *geo(const struct chain_map *m)
{
    return &geos[m->style == CHAIN_MAP_NAMED];
}

/* shown or hidden only when that changes: a refresh that changes nothing redraws nothing */
static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int cell_h(const struct chain_map *m)
{
    return m->rows == 3 ? geo(m)->ch3 : m->rows == 1 && m->style == CHAIN_MAP_NAMED ? TILE_WIDE_H : geo(m)->ch2;
}

static int pitch(const struct chain_map *m)
{
    return m->rows == 3 ? geo(m)->row3 : geo(m)->row2;
}

static int row_y(const struct chain_map *m, int row)   /* the rows sit in the middle of the map */
{
    return (CHAIN_MAP_H - cell_h(m) - (m->rows - 1) * pitch(m)) / 2 + (m->rows > 1 ? row * pitch(m) : 0);
}

static int wire_y(const struct chain_map *m, int row)
{
    return row_y(m, row) + cell_h(m) / 2;
}

static int mid_y(const struct chain_map *m, int row)   /* the corridor below a row */
{
    return row_y(m, row) + cell_h(m) + (pitch(m) - cell_h(m)) / 2;
}

static int gap_x(const struct chain_map *m, int g)     /* between columns g-1 and g */
{
    const struct geo *k = geo(m);
    return k->x0 + g * k->pitch - (k->pitch - k->bw) / 2;
}

static lv_obj_t *cell_box(struct chain_map *m, int c)
{
    return m->style == CHAIN_MAP_NAMED ? m->cell[c].named.t.box : m->cell[c].small.box;
}

void chain_map_create(struct chain_map *m, lv_obj_t *parent, int y, int style)
{
    memset(m, 0, sizeof *m);
    m->style = style;
    const struct geo *k = geo(m);
    m->box = theme_box(parent, 0, y, UI_W, CHAIN_MAP_H, C_BG);
    for (int i = ROUTE_ROWS - 1; i >= 0; i--) {     /* row 1's wire over the others */
        m->wire[i] = lv_line_create(m->box);
        lv_obj_set_pos(m->wire[i], 0, 0);
        lv_obj_set_style_line_width(m->wire[i], 2, 0);
        lv_obj_set_style_line_color(m->wire[i], rgb(C_WIRE), 0);
        lv_obj_clear_flag(m->wire[i], LV_OBJ_FLAG_CLICKABLE);
    }
    for (int i = 0; i < 2 * ROUTE_ROWS; i++) {      /* a row's end: its name on a pill, or a ring on the wire (the
                                                       same radius makes both: a pill, a small circle) */
        m->end[i] = theme_box(m->box, 0, 0, k->port, k->port, C_BG);
        lv_obj_set_style_radius(m->end[i], R_TILE, 0);
        lv_obj_set_style_border_width(m->end[i], 2, 0);
        lv_obj_set_style_border_color(m->end[i], rgb(C_WIRE), 0);
        m->end_text[i] = theme_label(m->end[i], &font_label_14, C_SECOND, 0);
        lv_obj_center(m->end_text[i]);          /* once: LVGL keeps it there as the text and the pill change */
    }
    for (int c = 0; c < ROUTE_CELLS; c++) {
        int x = k->x0 + c % ROUTE_COLS * k->pitch;
        if (style == CHAIN_MAP_NAMED) {
            struct tile_named *n = &m->cell[c].named;
            tile_named_create(n, m->box);
            tile_named_place(n, x, 0, k->bw, k->ch2);
            lv_obj_clear_flag(n->t.box, LV_OBJ_FLAG_CLICKABLE);
        } else {
            struct chain_map_cell *n = &m->cell[c].small;
            n->box = theme_box(m->box, x, 0, k->bw, k->ch2, C_SUNK);
            lv_obj_set_style_radius(n->box, R_TILE, 0);
            n->icon = theme_icon(n->box, 0, C_QUIET);
            lv_obj_align(n->icon, LV_ALIGN_LEFT_MID, ICON_X, 0);     /* once: kept as the icon and height change */
            n->text = theme_label(n->box, &font_tag_15, C_QUIET, 0);
            lv_obj_set_width(n->text, k->bw - TEXT_X - 1);
            lv_label_set_long_mode(n->text, LV_LABEL_LONG_CLIP);
            lv_obj_align(n->text, LV_ALIGN_LEFT_MID, TEXT_X, 0);
        }
        show(cell_box(m, c), 0);
    }
    for (int j = 0; j < CHAIN_MAP_JOINTS; j++) {
        m->joint[j] = theme_box(m->box, 0, 0, DIAMOND, DIAMOND, C_SECOND);
        lv_obj_set_style_transform_pivot_x(m->joint[j], DIAMOND / 2, 0);
        lv_obj_set_style_transform_pivot_y(m->joint[j], DIAMOND / 2, 0);
        lv_obj_set_style_transform_rotation(m->joint[j], 450, 0);
    }
}

/* a row's end: 0 = none (the row is off, or row 2 goes on from it), 1 = a pill, 2 = a ring */
static int end_shown(const struct chain_map *m, int row, int out)
{
    const struct route_ends *e = &m->e[row];
    if (row >= m->rows && !(m->rows == 1 && row == 1 && out))   /* one row: row 2's output at its end */
        return 0;
    if (!out)
        return e->src == REND_PREV || e->src == REND_SPLIT ? 2 : 1;
    return e->dst == REND_NEXT ? 0 : e->dst == REND_MERGE ? 2 : 1;
}

/* the name on a row's own end (as the chain tab's) */
static const char *end_name(const struct chain_map *m, const struct preset_route *r, int row, int out)
{
    const struct route_ends *e = &m->e[row];
    if (!out)
        return e->src == REND_RTN ? "RTN" : e->src == REND_AUX ? "AUX" : "IN";
    if (e->dst == REND_SND)
        return "SND";
    if (!r->out[row].pan) {
        int pan = route_out_pan(r, row);
        if (pan == 0 || pan == 100)
            return pan ? "OUT R" : "OUT L";
    }
    return "OUT";
}

/* a row's end: its pill or its ring; returns the x its wire runs to */
static int end_place(struct chain_map *m, const struct preset_route *r, int row, int out)
{
    const struct geo *k = geo(m);
    int i = row * 2 + out, kind = end_shown(m, row, out), y = wire_y(m, row);
    lv_obj_t *o = m->end[i];
    show(o, kind != 0);
    if (!kind)
        return out ? k->x_r : k->x_l;
    theme_set_bg(o, kind == 2 ? C_BG : C_SURFACE);
    theme_set_border(o, kind == 2 ? C_WIRE : C_SURFACE);
    if (kind == 2) {
        int x = out ? k->x_r : k->x_l;
        lv_obj_set_pos(o, x - k->port / 2, y - k->port / 2);
        lv_obj_set_size(o, k->port, k->port);
        theme_set_text(m->end_text[i], "");
        return x;
    }
    const char *text = end_name(m, r, row, out);
    int w, x;
    if (m->style == CHAIN_MAP_NAMED) {          /* as the chain tab: as wide as its name, a wider OUT L / R in the
                                                   gutter */
        w = lv_text_get_width(text, (uint32_t)strlen(text), &font_label_14, 0) + 2 * (2 + 4);
        w = w < k->out_w ? k->out_w : w;
        x = out ? (w > k->out_w ? UI_W - 4 - w : k->x_out) : k->x_in;
    } else {
        int wide = strlen(text) > 3;            /* "OUT L" / "OUT R" */
        w = wide ? UI_W - 2 - (k->x_out - 6) : text[1] == 'N' && !out ? 24 : k->out_w;
        x = out ? (wide ? k->x_out - 6 : k->x_out) : k->x_in;
    }
    lv_obj_set_pos(o, x, y - k->pill_h / 2);
    lv_obj_set_size(o, w, k->pill_h);
    theme_set_text(m->end_text[i], text);
    return out ? x : x + w;
}

static void wire_set(struct chain_map *m, int i, const int (*pts)[2], int n)
{
    int same = m->npts[i] == n;                 /* setting the points redraws the line: only when they change */
    for (int k = 0; k < n; k++) {
        same &= m->pts[i][k].x == pts[k][0] && m->pts[i][k].y == pts[k][1];
        m->pts[i][k] = (lv_point_precise_t){ pts[k][0], pts[k][1] };
    }
    if (!same) {
        m->npts[i] = (uint8_t)n;
        lv_line_set_points(m->wire[i], m->pts[i], (uint32_t)n);
    }
    show(m->wire[i], 1);
}

/* the wires as the chain tab draws them: row 1 (on into row 2 in series), each other row from its input or its
   split, round the left, to its output or round the right to its merge */
static void refresh_wires(struct chain_map *m, const struct preset_route *r)
{
    const struct geo *k = geo(m);
    const struct route_ends *e = m->e;
    int series = m->rows > 1 && e[1].src == REND_PREV, x_in[ROUTE_ROWS], x_out[ROUTE_ROWS];
    int pts[CHAIN_MAP_PTS][2], n = 0;
#define P(x, y) (pts[n][0] = (x), pts[n][1] = (y), n++)
    for (int row = 0; row < ROUTE_ROWS; row++) {
        x_in[row] = end_place(m, r, row, 0);
        x_out[row] = end_place(m, r, row, 1);
    }
    P(x_in[0], wire_y(m, 0));
    if (series) {
        P(k->x_r, wire_y(m, 0));
        P(k->x_r, mid_y(m, 0));
        P(k->x_l, mid_y(m, 0));
        P(k->x_l, wire_y(m, 1));
        P(x_out[1], wire_y(m, 1));
    } else {
        P(x_out[m->rows == 1], wire_y(m, 0));
    }
    wire_set(m, 0, (const int (*)[2])pts, n);
    for (int row = 1; row < ROUTE_ROWS; row++) {
        if (row >= m->rows || (row == 1 && series)) {
            show(m->wire[row], 0);
            continue;
        }
        int js = row == 1 ? 0 : 2, jm = js + 1, y = wire_y(m, row), up = mid_y(m, row - 1), down = up;
        if (e[row].src == REND_SPLIT && e[row].dst == REND_MERGE && m->jx[jm] < m->jx[js])
            up -= 2, down += 2;
        n = 0;
        if (e[row].src == REND_SPLIT) {
            P(m->jx[js], wire_y(m, e[row].srow));
            P(m->jx[js], up);
            P(k->x_l, up);
            P(k->x_l, y);
        } else {
            P(x_in[row], y);
        }
        if (e[row].dst == REND_MERGE) {
            P(k->x_r, y);
            P(k->x_r, down);
            P(m->jx[jm], down);
            P(m->jx[jm], wire_y(m, e[row].drow));
        } else {
            P(x_out[row], y);
        }
        wire_set(m, row, (const int (*)[2])pts, n);
    }
#undef P
}

/* a block, lit in its colour while on */
static void cell_set(struct chain_map *m, struct ui_ctx *ui, int c, int slot)
{
    const struct preset *p = &ui->rig->preset;
    int on = p->slot[slot].on, menu = p->slot[slot].menu;
    if (m->style == CHAIN_MAP_NAMED) {
        char name[32];
        ui_slot_name(ui, slot, name, sizeof name);
        tile_named_set(&m->cell[c].named, ui_slot_tag(ui, slot), name, menu, on, 0);
        return;
    }
    struct chain_map_cell *n = &m->cell[c].small;
    uint32_t fg = on ? theme_menu_color(menu) : C_QUIET;
    theme_set_bg(n->box, on ? theme_menu_dim(menu) : C_SUNK);
    theme_set_icon(n->icon, ui_menu_icon(menu, 15), fg);
    theme_set_text(n->text, ui_slot_tag(ui, slot));
    theme_set_color(n->text, fg);
}

void chain_map_refresh(struct chain_map *m, struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    const struct preset_route *r = &p->route;
    struct route_ends *e = m->e;
    if (!route_ends(r, e))                  /* never: the rig keeps the routing playable */
        memset(e, 0, sizeof m->e);
    struct route_view v;
    route_view(p, r, &v);
    int laid = v.rows == 1 ? 8 + v.n : v.rows;
    m->rows = v.rows;
    if (laid != m->laid) {                  /* the cells' places and size */
        m->laid = laid;
        const struct geo *k = geo(m);
        int w = v.rows == 1 ? tile_wide_pitch(v.n, k->pitch) : k->pitch;
        for (int c = 0; c < ROUTE_CELLS; c++) {
            if (m->style == CHAIN_MAP_NAMED) {
                tile_named_place(&m->cell[c].named, k->x0 + c % ROUTE_COLS * w, row_y(m, c / ROUTE_COLS),
                                 k->bw + w - k->pitch, cell_h(m));
            } else {
                lv_obj_set_y(m->cell[c].small.box, row_y(m, c / ROUTE_COLS));
                lv_obj_set_height(m->cell[c].small.box, cell_h(m));
            }
        }
    }

    /* the diamonds; two in one gap stand side by side */
    const int jshown[CHAIN_MAP_JOINTS] = { e[1].src == REND_SPLIT, e[1].dst == REND_MERGE, e[2].src == REND_SPLIT,
                                           e[2].dst == REND_MERGE };
    const int jrow[CHAIN_MAP_JOINTS] = { e[1].srow, e[1].drow, e[2].srow, e[2].drow };
    const int jcol[CHAIN_MAP_JOINTS] = { e[1].scol, e[1].dcol, e[2].scol, e[2].dcol };
    for (int j = 0; j < CHAIN_MAP_JOINTS; j++)
        m->jx[j] = gap_x(m, jcol[j]);
    for (int a = 0; a < CHAIN_MAP_JOINTS; a++)
        for (int b = a + 1; b < CHAIN_MAP_JOINTS; b++)
            if (jshown[a] && jshown[b] && jrow[a] == jrow[b] && jcol[a] == jcol[b]) {
                m->jx[a] -= 5;
                m->jx[b] += 5;
            }
    refresh_wires(m, r);
    for (int j = 0; j < CHAIN_MAP_JOINTS; j++) {
        show(m->joint[j], jshown[j] && jrow[j] < m->rows);
        lv_obj_set_pos(m->joint[j], m->jx[j] - DIAMOND / 2, wire_y(m, jrow[j]) - DIAMOND / 2);
    }

    /* the blocks; the empty cells are not drawn (the wire runs through) */
    for (int c = 0; c < ROUTE_CELLS; c++) {
        int slot = c < m->rows * ROUTE_COLS ? route_slot_at(p, v.cell[c]) : -1;
        show(cell_box(m, c), slot >= 0);
        if (slot >= 0)
            cell_set(m, ui, c, slot);
    }
}
