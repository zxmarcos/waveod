/*
 * Levels (the Levels pill of the chain screen; docs/levels.md), in the rounded style (ui/theme.h): what each block
 * of the chain does to the level, all of them at once, to see which one to turn. Laid out like the spectrum
 * analyser's panel.
 *
 * Bar: "Levels" and under it the level at the chain's input and the preset's ("In -28.0 · Preset -14.3 dB", the
 * PRESET meter's point and scale); "Held" before it while nothing is played and the last reading stays; "No
 * signal" before anything was played; with a block selected that comes before a drive, an amp or a capture on its
 * path, that its change is more drive than volume. The scene at the right.
 *
 * Panel: one column per step of the chain in the order the signal passes them (model/levels.h): the blocks, MIX
 * where two rows meet, OUT (the outputs: the rows' levels and pans, the preset's volume). A bar from the 0 dB
 * line: up = the step adds level, down = it takes level away; its height is the dB on a scale that holds the
 * largest change (12, 18 or 24 dB; a bar past 24 is cut by a notch). A change under 0.5 dB is a grey dash, a block
 * that is off only its tag, greyed. Under the columns of two paths (or the two outputs, or rows with ends of
 * their own) their name. Top left what the colours mean, top right the selected column's name and change.
 *
 * Dock: knob 1 = the selected block's level knob (the first parameter named Volume, Level, Output or Master; a
 * merge: its Mix), none for a block without one and for OUT; knob 3 = the preset's volume, always, with what it
 * is in dB.
 *
 * Controls: MENU turns = the column, MENU press = edit the block, EFX = the block on / off, knobs 1 and 3 as the
 * dock says, EXIT = back to the chain. Touch: tap a column = select it, drag a card = its knob.
 *
 * The reading is model/levels_live.h's, which the PC editor shows too: the audio engine measures while this
 * screen shows or the editor asks.
 */
#include "model/levels_live.h"
#include "model/route.h"
#include "platform/time.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/top_bar.h"
#include "dsp/fmath.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define PANEL_Y   (UI_TOPBAR_H + 6)
#define PANEL_W   (UI_W - 2 * UI_GUTTER)
#define PANEL_H   158
#define PX0       8                     /* the columns' span inside the panel */
#define PW        412
#define PT        30                    /* the plot's top: under the legend */
#define HALF      52                    /* the plot's half height */
#define HALF_ROWS 45                    /* ... when the columns' groups take a line under the tags */
#define OUT_GAP   6                     /* OUT stands a little apart from the blocks */
#define BAR_MAX   22
#define LH        16                    /* font_label_14's line */
#define MINUS     "\xE2\x88\x92"
#define DASH      "\xE2\x80\x93"

/* the bars' colours by theme: orange adds, blue takes away (a pair that stays apart without red and green) */
#define C_ADDS  (theme_current() == THEME_LIGHT ? 0xC2570A : 0xF08A3C)
#define C_TAKES (theme_current() == THEME_LIGHT ? 0x2468C2 : 0x5B9BF0)

static struct {
    lv_obj_t *panel;
    struct dock dock;
    int sel;                            /* the selected column */
    int knob;                           /* the selected block's level parameter (library order), -1 = none */
    int knob_slot;                      /* ... the slot it was looked up for */
    uint32_t shape;                     /* the chain's shape the selection belongs to */
    uint32_t loads;
    uint32_t rev;                       /* the reading as last drawn (levels_live_rev) */
    int state;                          /* enum levels_state as last drawn */
} s SDRAM_BSS;

#define LV (levels_live())              /* the reading: the main loop keeps it (model/levels_live.c) */

/* ---------------------------------------------------------------- the selection */

static const struct levels_col *col_at(int i)
{
    return i >= 0 && i < LV->cols ? &LV->col[i] : 0;
}

static int sel_slot(void)
{
    const struct levels_col *c = col_at(s.sel);
    return c && c->kind == LCOL_BLOCK ? c->slot : -1;
}

static int pos_of(const struct ui_ctx *ui, int slot)
{
    const struct preset *p = &ui->rig->preset;
    for (int i = 0; i < p->count; i++)
        if (p->order[i] == slot)
            return i;
    return -1;
}

static int same_name(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if ((*a | 0x20) != (*b | 0x20))
            return 0;
    return !*a && !*b;
}

/* the parameter that sets a block's level: the first one with one of these names, in this order */
static int level_knob(const struct rig *r, int slot)
{
    static const char *const names[] = { "Volume", "Level", "Output", "Master" };
    int n = rig_param_count(r, slot);
    for (unsigned k = 0; k < sizeof names / sizeof names[0]; k++)
        for (int i = 0; i < n; i++) {
            struct rig_param p;
            if (rig_param(r, slot, i, &p) == 0 && p.def.name && same_name(p.def.name, names[k]))
                return i;
        }
    return -1;
}

static int knob_of(const struct ui_ctx *ui)
{
    int slot = sel_slot();
    if (slot != s.knob_slot) {
        s.knob_slot = slot;
        s.knob = slot >= 0 ? level_knob(ui->rig, slot) : -1;
    }
    return s.knob;
}

/* a merge's Mix (model/route.h's parameter), -1 when the selection is no merge */
static int sel_mix(void)
{
    const struct levels_col *c = col_at(s.sel);
    return c && c->kind == LCOL_MIX ? (c->joint3 ? RP_JOINT3 : RP_JOINT) + JOINT_MIX : -1;
}

static void select_col(struct ui_ctx *ui, int i)
{
    int n = LV->cols;
    if (n <= 0)
        return;
    s.sel = ((i % n) + n) % n;
    int slot = sel_slot();
    if (slot >= 0 && pos_of(ui, slot) >= 0)
        ui->sel = pos_of(ui, slot);         /* the chain and the edit screen open on it */
    ui->rev++;
}

/* something that sets a level moved (the main loop's next pass takes the reading as old: levels_live_poll) */
static void moved(struct ui_ctx *ui)
{
    (void)ui;
    ui_changed();
}

/* ---------------------------------------------------------------- geometry */

struct geo {
    int n, half, zero, bottom, bw, rows;
    float cw, k;                        /* a column's width; px per dB */
};

static void geo_of(struct geo *g)
{
    g->n = LV->cols > 0 ? LV->cols : 1;
    g->rows = 0;
    for (int i = 0; i < LV->cols; i++)
        g->rows |= LV->col[i].group != LGRP_NONE;
    g->half = g->rows ? HALF_ROWS : HALF;
    g->zero = PT + g->half;
    g->bottom = PT + 2 * g->half;
    g->cw = (float)(PW - OUT_GAP) / (float)g->n;
    int bw = (int)g->cw - 12;
    g->bw = bw > BAR_MAX ? BAR_MAX : bw < 8 ? 8 : bw;
    g->k = (float)g->half / (float)(LV->full ? LV->full : 12);
}

static int col_x(const struct geo *g, int i)
{
    return PX0 + (int)((float)i * g->cw + 0.5f) + (i == g->n - 1 ? OUT_GAP : 0);
}

static int col_from_x(const struct geo *g, int x)
{
    for (int i = g->n - 1; i > 0; i--)
        if (x >= col_x(g, i))
            return i;
    return 0;
}

/* ---------------------------------------------------------------- texts */

/* a level or a change in tenths, with the real minus: "-12.3", "+4.1", "0.0" */
static void db_text(char *out, unsigned size, float db, int sign)
{
    int t = (int)(db < 0 ? db * 10.0f - 0.5f : db * 10.0f + 0.5f), a = t < 0 ? -t : t;
    lv_snprintf(out, size, "%s%d.%d", t < 0 ? MINUS : sign && t > 0 ? "+" : "", a / 10, a % 10);
}

static const char *group_text(int group, char *buf, unsigned size)
{
    switch (group) {
    case LGRP_A: return T(MSG_CHAIN_LANE_A);
    case LGRP_B: return T(MSG_CHAIN_LANE_B);
    case LGRP_L: return T(MSG_CHAIN_LANE_L);
    case LGRP_R: return T(MSG_CHAIN_LANE_R);
    default:
        lv_snprintf(buf, size, T(MSG_CHAIN_ROW_WORD), group - LGRP_ROW1 + 1);
        return buf;
    }
}

static const char *col_tag(const struct ui_ctx *ui, const struct levels_col *c)
{
    return c->kind == LCOL_BLOCK ? ui_slot_tag(ui, c->slot) : c->kind == LCOL_MIX ? "MIX" : "OUT";
}

static void col_name(const struct ui_ctx *ui, const struct levels_col *c, char *out, unsigned size)
{
    if (c->kind == LCOL_BLOCK)
        ui_slot_name(ui, c->slot, out, size);
    else
        lv_snprintf(out, size, "%s", T(c->kind == LCOL_MIX ? MSG_CHAIN_MERGE : MSG_CHAIN_OPT_OUTPUT));
}

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

/* ---------------------------------------------------------------- drawing */

static void rect(lv_layer_t *layer, int x, int y, int w, int h, uint32_t fill, int radius, lv_opa_t opa)
{
    if (w <= 0 || h <= 0)
        return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = radius;
    d.bg_color = rgb(fill);
    d.bg_opa = opa;
    lv_area_t a = { x, y, x + w - 1, y + h - 1 };
    lv_draw_rect(layer, &d, &a);
}

static void hline(lv_layer_t *layer, int x, int y, int w, uint32_t colour, int dotted)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 1;
    d.color = rgb(colour);
    if (dotted)
        d.dash_width = 1, d.dash_gap = 2;
    d.p1.x = x, d.p1.y = y, d.p2.x = x + w - 1, d.p2.y = y;
    lv_draw_line(layer, &d);
}

/* `text` in the box x, y, w (one line of the font), aligned; the text is copied: it may be the caller's buffer */
static void text_in(lv_layer_t *layer, const lv_font_t *font, const char *text, int x, int y, int w,
                    lv_text_align_t align, uint32_t colour)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = font;
    d.color = rgb(colour);
    d.text = text;
    d.text_local = 1;
    d.align = align;
    lv_area_t a = { x, y, x + w - 1, y + lv_font_get_line_height(font) - 1 };
    lv_draw_label(layer, &d, &a);
}

static void draw(lv_event_t *e)
{
    struct ui_ctx *ui = ui_context();
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t pa;
    lv_obj_get_coords(s.panel, &pa);
    int ox = pa.x1, oy = pa.y1;
    struct geo g;
    geo_of(&g);
    int state = s.state, held = state == LEVELS_HELD, full = LV->full ? LV->full : 12;
    char buf[48];

    /* what the colours mean */
    int lx = ox + 10;
    static const uint16_t legend[2] = { MSG_LEVELS_ADDS, MSG_LEVELS_TAKES };
    for (int i = 0; i < 2; i++) {
        const char *t = T(legend[i]);
        rect(layer, lx, oy + 10, 8, 8, i ? C_TAKES : C_ADDS, 0, LV_OPA_COVER);
        text_in(layer, &font_label_14, t, lx + 13, oy + 6, 160, LV_TEXT_ALIGN_LEFT, C_SECOND);
        lx += 13 + text_w(t, &font_label_14) + 12;
    }

    /* the selected column: a band behind it (nothing measured: behind its tag alone) */
    const struct levels_col *sc = col_at(s.sel);
    if (sc) {
        int x = ox + col_x(&g, s.sel) + 1, top = state == LEVELS_NONE ? g.bottom + 1 : PT - 4;
        rect(layer, x, oy + top, (int)g.cw - 2, g.bottom + 22 - top, C_RAISED, R_TILE, LV_OPA_COVER);
    }

    /* the scale: 0 in the middle, the full and the half way lines, their numbers at the right */
    static const int8_t marks[5] = { 2, 1, 0, -1, -2 };
    for (int i = 0; i < 5; i++) {
        int y = oy + g.zero - marks[i] * g.half / 2;
        hline(layer, ox + PX0, y, PW, marks[i] ? C_RAISED : C_EDGE, marks[i] != 0);
        if (marks[i] == 1 || marks[i] == -1)
            continue;
        if (marks[i])
            lv_snprintf(buf, sizeof buf, "%s%d", marks[i] > 0 ? "+" : MINUS, full);
        else
            lv_snprintf(buf, sizeof buf, "0");
        text_in(layer, &font_label_14, buf, ox + PX0 + PW + 2, y - LH / 2, 28, LV_TEXT_ALIGN_RIGHT, C_QUIET);
    }

    /* the bars and the columns' tags */
    for (int i = 0; i < LV->cols; i++) {
        const struct levels_col *c = &LV->col[i];
        int cx = ox + col_x(&g, i), x = cx + ((int)g.cw - g.bw) / 2;
        if (state != LEVELS_NONE && c->on && c->known) {
            float a = c->db < 0 ? -c->db : c->db;
            if (a < LEVELS_SMALL_DB - 0.05f) {      /* as the number rounds: "+0.5" has a bar */
                rect(layer, x, oy + g.zero - 1, g.bw, 3, C_MID, 0, held ? LV_OPA_50 : LV_OPA_COVER);
            } else {
                int h = (int)(a * g.k + 0.5f), up = c->db > 0, cut = a > (float)full;
                h = h < 3 ? 3 : h > g.half ? g.half : h;
                int y = up ? g.zero - h : g.zero + 1;
                rect(layer, x, oy + y, g.bw, h, up ? C_ADDS : C_TAKES, 0, held ? LV_OPA_40 : LV_OPA_COVER);
                if (cut)                    /* more than the scale holds: a notch near the bar's end */
                    rect(layer, x, oy + (up ? y + 4 : y + h - 6), g.bw, 2, sc == c ? C_RAISED : C_SUNK, 0,
                         LV_OPA_COVER);
            }
        }
        uint32_t tc = i == s.sel ? C_PRIMARY : c->on ? C_SECOND : C_FAINT;
        text_in(layer, &font_label_14, col_tag(ui, c), cx - 4, oy + g.bottom + 4, (int)g.cw + 8, LV_TEXT_ALIGN_CENTER,
                tc);
    }

    /* the columns two paths (two outputs, a row of its own) hold: their name under them, a rule either side */
    for (int i = 0; i < LV->cols && g.rows;) {
        int grp = LV->col[i].group, j = i + 1;
        while (j < LV->cols && LV->col[j].group == grp)
            j++;
        if (grp != LGRP_NONE) {
            const char *t = group_text(grp, buf, sizeof buf);
            int x0 = ox + col_x(&g, i) + 3, x1 = ox + col_x(&g, j - 1) + (int)g.cw - 3;
            int tw = text_w(t, &font_label_14), side = (x1 - x0 - tw - 12) / 2, y = oy + g.bottom + 21;
            if (side > 2) {
                hline(layer, x0, y + LH / 2, side, C_EDGE, 0);
                hline(layer, x1 - side, y + LH / 2, side, C_EDGE, 0);
            }
            if (tw <= x1 - x0 + 8)
                text_in(layer, &font_label_14, t, x0 - 4, y, x1 - x0 + 8, LV_TEXT_ALIGN_CENTER, C_SECOND);
        }
        i = j;
    }

    /* the selected column's name and change, where the spectrum shows its cursor's */
    if (sc) {
        char name[40], value[24];
        col_name(ui, sc, name, sizeof name);
        if (!sc->on) {
            lv_snprintf(value, sizeof value, "%s", T(MSG_FSKEYS_OFF));
        } else if (state == LEVELS_NONE || !sc->known) {
            lv_snprintf(value, sizeof value, DASH);
        } else {
            db_text(buf, sizeof buf, sc->db, 1);
            lv_snprintf(value, sizeof value, "%s dB", buf);
        }
        int right = ox + PX0 + PW + 30, vw = text_w(value, &font_body_16), nw = text_w(name, &font_body_16);
        int quiet = !sc->on || state != LEVELS_LIVE || !sc->known;
        text_in(layer, &font_body_16, value, right - vw, oy + 5, vw + 2, LV_TEXT_ALIGN_LEFT, quiet ? C_SECOND : C_PRIMARY);
        int nx = right - vw - 8 - nw;
        if (nx < lx + 4)                    /* a long name: what the legend leaves, cut */
            nx = lx + 4;
        text_in(layer, &font_body_16, name, nx, oy + 5, right - vw - 8 - nx, LV_TEXT_ALIGN_LEFT, C_SECOND);
    }

    if (state == LEVELS_NONE)
        text_in(layer, &font_body_16, T(MSG_LEVELS_PLAY), ox + PX0, oy + g.zero - 30, PW, LV_TEXT_ALIGN_CENTER,
                C_SECOND);
}

/* ---------------------------------------------------------------- touch */

static void on_panel(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    lv_area_t pa;
    struct geo geo;
    lv_obj_get_coords(s.panel, &pa);
    geo_of(&geo);
    select_col(ui, col_from_x(&geo, g->x - pa.x1));
}

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    static int start;
    if (g->kind != GESTURE_DRAG)
        return;
    if (g->tag == 2) {
        ui_volume_drag(ui, g);
        return;
    }
    if (g->tag != 0)
        return;
    int slot = sel_slot(), mix = sel_mix();
    if (slot >= 0 && knob_of(ui) >= 0) {
        ui_param_drag(ui, slot, knob_of(ui), g);
    } else if (mix >= 0) {
        if (g->first)
            start = route_param(&ui->rig->preset.route, mix);
        int v = start + (g->vertical ? -g->dy : g->dx) / 2;
        rig_joint(ui->rig, mix, v < 0 ? 0 : v > 100 ? 100 : v);
        moved(ui);
    }
}

/* ---------------------------------------------------------------- the screen */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.panel = theme_box(root, UI_GUTTER, PANEL_Y, PANEL_W, PANEL_H, C_SUNK);
    lv_obj_set_style_radius(s.panel, R_CARD, 0);
    lv_obj_add_event_cb(s.panel, draw, LV_EVENT_DRAW_MAIN_END, 0);
    gesture_bind(s.panel, on_panel, 0);
    dock_create(&s.dock, root);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_card, i);
    s.sel = 0;
    s.knob = s.knob_slot = -1;
}

static void enter(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    levels_live_hold(ui->rig, time_ms());   /* the engine measures; the columns are laid out */
    s.shape = levels_shape(p);
    s.loads = ui->rig->loads;
    s.rev = levels_live_rev();
    s.state = levels_state(LV, time_ms());  /* the editor may have been looking: a reading is there */
    s.knob_slot = -2;                       /* looked up again */
    s.sel = 0;
    if (ui->sel >= 0 && ui->sel < p->count)     /* the block the chain screen had selected */
        for (int i = 0; i < LV->cols; i++)
            if (LV->col[i].kind == LCOL_BLOCK && LV->col[i].slot == p->order[ui->sel])
                s.sel = i;
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    levels_live_release();                  /* no cost in the audio while no one looks */
}

static void refresh_dock(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    const struct levels_col *c = col_at(s.sel);
    int slot = sel_slot(), k = knob_of(ui), mix = sel_mix();
    struct rig_param p;
    char v[32], tag[24];
    if (slot >= 0 && k >= 0 && rig_param(r, slot, k, &p) == 0) {
        uint32_t col = theme_menu_color(r->preset.slot[slot].menu);
        char name[32];
        ui_slot_name(ui, slot, name, sizeof name);
        dock_set_source(&s.dock, 0, p.def.name, name, col, p.text, ui_param_frac(&p), col, !c->on);
    } else if (mix >= 0) {
        int m = route_param(&r->preset.route, mix);
        lv_snprintf(v, sizeof v, "%d", m);
        dock_set(&s.dock, 0, T(MSG_CHAIN_P_MIX), "", v, m / 100.0f, C_ACCENT, 0);
    } else {
        dock_empty(&s.dock, 0);
    }
    dock_empty(&s.dock, 1);
    /* the preset's volume: 50 = as it is (engine_set_preset_level) */
    int vol = r->preset.volume;
    lv_snprintf(v, sizeof v, "%d", vol);
    if (vol > 0) {
        char d[12];
        db_text(d, sizeof d, logf((float)vol / 50.0f) * 8.6858896f, 1);
        lv_snprintf(tag, sizeof tag, "%s dB", d);
    } else {
        lv_snprintf(tag, sizeof tag, "%s", T(MSG_FSKEYS_OFF));
    }
    dock_set_source(&s.dock, 2, T(MSG_LEVELS_PRESET_VOL), tag, C_ACCENT, v, vol / 100.0f, C_ACCENT, 0);
}

static void refresh(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    uint32_t shape = levels_shape(p);
    levels_live_poll(ui->rig, time_ms());   /* the columns are this preset's before they are drawn */
    if (ui->rig->loads != s.loads || shape != s.shape) {        /* another preset, or another chain */
        int reload = ui->rig->loads != s.loads;
        s.loads = ui->rig->loads;
        s.shape = shape;
        s.knob_slot = -2;
        if (reload)
            s.sel = 0;
    }
    if (s.sel >= LV->cols)
        s.sel = LV->cols - 1;
    s.rev = levels_live_rev();
    s.state = levels_state(LV, time_ms());

    char note[96], in[12], out[12], name[32];
    const struct levels_col *sc = col_at(s.sel);
    int drive = sc && sc->on ? levels_drive_after(LV, p, s.sel) : -1;    /* a block that is off changes nothing */
    if (s.state == LEVELS_NONE) {
        lv_snprintf(note, sizeof note, "%s", T(MSG_LATENCY_SCR_NO_SIGNAL));
    } else if (drive >= 0) {
        ui_slot_name(ui, drive, name, sizeof name);
        lv_snprintf(note, sizeof note, T(MSG_LEVELS_BEFORE), name);
    } else {
        db_text(in, sizeof in, LV->in_db, 0);
        db_text(out, sizeof out, LV->preset_db, 0);
        lv_snprintf(note, sizeof note, T(s.state == LEVELS_HELD ? MSG_LEVELS_TOTAL_HELD : MSG_LEVELS_TOTAL), in, out);
    }
    top_bar_sub_note(T(MSG_LEVELS_TITLE), note);
    top_bar_scene();
    refresh_dock(ui);
    lv_obj_invalidate(s.panel);
}

/* the reading as the main loop takes it (ten frames a second while the chain plays), and live turning held */
static void tick(struct ui_ctx *ui)
{
    if (levels_live_rev() != s.rev)
        ui->rev++;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        select_col(ui, s.sel + d);
        return 1;
    }
    int slot = sel_slot(), mix = sel_mix();
    if (ev->type == IN_TURN && ev->id == ENC_KNOB1) {
        if (slot >= 0 && knob_of(ui) >= 0) {
            rig_param_nudge(ui->rig, slot, knob_of(ui), ev->fast);
            moved(ui);
        } else if (mix >= 0) {
            int v = route_param(&ui->rig->preset.route, mix) + ev->delta;
            rig_joint(ui->rig, mix, v < 0 ? 0 : v > 100 ? 100 : v);
            moved(ui);
        }
        return 1;
    }
    if (ev->type == IN_TURN && ev->id == ENC_KNOB2)
        return 1;
    if (ev->type == IN_TURN && ev->id == ENC_KNOB3) {
        rig_set_volume(ui->rig, ui->rig->preset.volume + ev->delta);
        moved(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (slot >= 0 && pos_of(ui, slot) >= 0)
            ui_edit(pos_of(ui, slot));
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        if (slot >= 0) {
            rig_toggle(ui->rig, slot);
            moved(ui);
        }
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_levels = { create, enter, refresh, input, leave, tick };
