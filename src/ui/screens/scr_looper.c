/*
 * Looper (the footswitch function LOOPER; factory presets: C+D), in the rounded style (ui/theme.h). Not in the
 * original's design; its looper screen (screen 0x0A, event table 0x800C0FB4) gives the controls:
 *
 *   FS A (press)     record -> play -> overdub -> play ...; with AUTO REC it waits for the guitar instead
 *   FS B (press)     stop; held: erase the loop
 *   FS C (release)   undo / redo the last overdub (not when D joined it: leaving)
 *   FS D (release)   AUTO REC on / off; held: SYNC on / off (the original's D long)
 *   C + D            leave (also EXIT)
 *   BANK v / BANK ^  reverse / half speed on / off (waveod's; the original's engine has both, its screen not)
 *   knob 1 / knob 3  record / playback level, knob 2  before / after the effects (while the looper is empty)
 *   MENU press       erase the loop (stopped)
 *   EFX              the chain tab (the loop plays on)
 * The samples sheet (the "Samples" pill on the waveform, or a turn of the MENU knob): the player's own
 * recordings (fw/sample_store.h). With the looper empty a
 * card loads it and plays; with a loop, one of the three own cards saves it (twice over a filled one). The
 * footswitches close the sheet and act as always.
 * The screen, top to bottom: the state and the time (with SYNC the loop's length in beats; what the line has no room
 * for goes to the waveform's corner) and the switches Sync, Half speed and Reverse; the loop's waveform with the
 * playback position, in the state's colour (red recording, amber overdubbing, green playing), brighter where this
 * pass has played; the knob dock; a card per footswitch, saying what it does now.
 * Touch: tap a footswitch card = that footswitch (hold B = erase, a bar fills along it), tap a switch = switch it,
 * drag a level sideways = its knob, tap "Records" = before / after the effects.
 * The levels, place, undo and sync are global settings, written when the screen is left.
 * Redraw: the waveform invalidates only the columns that changed and the position mark's old and new place.
 */
#include "dsp/pitch.h"
#include "engine/audio_engine.h"
#include "engine/looper.h"
#include "fw/sample_store.h"
#include "model/globals.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/sheet.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define ROW_Y     (UI_TOPBAR_H + 2)                 /* the state, the time and the switches */
#define ROW_H     28
#define ROW_X     (UI_GUTTER + 2)
#define ROW_R     (UI_W - UI_GUTTER - 2)
#define WAVE_Y    (ROW_Y + ROW_H + UI_GAP)
#define WAVE_W    (UI_W - 2 * UI_GUTTER)
#define KEYS_H    38                                /* the footswitch cards along the bottom */
#define KEYS_Y    (UI_H - 8 - KEYS_H)
#define DOCK_Y    (KEYS_Y - UI_DOCK_H)
#define WAVE_H    (DOCK_Y - 8 - WAVE_Y)
#define INSET     10                                /* the columns from the waveform's sides */
#define COLS      (WAVE_W - 2 * INSET)
#define MARK_PAD  8                                 /* the position mark from the waveform's top and bottom */
#define HALF      (WAVE_H / 2 - MARK_PAD)           /* a column's height either side of the middle */
#define RUN_GAP   6                                 /* changed columns this close are invalidated together */
#define PILL_H    28
#define PILL_PAD  11
#define PILL_GAP  8
#define TEXT_GAP  8                                 /* between the state and the time */
#define LH_12     14
#define REC_SPAN  (8u * 44100u)                     /* while recording the waveform spans at least 8 s, then grows */
#define DRAG_PX   8
#define PICKS     SAMPLE_SLOTS                      /* the sheet's cards: the recordings */
#define PICK_CLOSE PICKS                            /* the cursor on Close, and taps outside */
#define PICK_COLS 3
#define PICK_W    ((UI_W - 2 * SHEET_PAD - (PICK_COLS - 1) * UI_GAP) / PICK_COLS)
#define PICK_H    54
#define PICK_SHEET (SHEET_BODY_Y + PICK_H + SHEET_BOTTOM)
_Static_assert(SAMPLE_SLOTS == PICK_COLS, "one row");
#define C_PICKED_TEXT C_BG                          /* a switch that is on: dark text on amber */

enum { SW_SYNC, SW_HALF, SW_REV, SWITCHES };

static struct {
    lv_obj_t *state, *time, *wave, *hint, *corner;
    lv_obj_t *sw[SWITCHES], *sw_text[SWITCHES];
    struct dock dock;
    struct fs_card cards[4];
    uint32_t row_set, cards_set, dock_set;  /* what the row, the cards and the dock show (hashes): set again only
                                               when it changes, so a cut text is not set on every refresh */
    uint8_t held;                           /* footswitches whose hold did something: their release does not */
    uint8_t down;                           /* footswitches held (bit per A..D) */
    int leaving;                            /* C + D pressed together */
    int drag_start;
    lv_obj_t *open;                         /* the "Samples" pill on the waveform */
    lv_obj_t *open_text;
    struct sheet pick;
    lv_obj_t *card[PICKS], *name[PICKS], *note[PICKS];
    uint32_t frames[PICKS];                 /* the loops' lengths (0 = none there), read when the sheet opens */
    int sel, confirm;                       /* the MENU knob's cursor; the filled slot asked about, or -1 */
    /* the waveform as drawn: per column its half height | 0x80 where this pass has played; the position's column */
    uint8_t drawn[COLS], peaks[COLS];
    uint8_t height[256];                    /* a peak's half height in px, on a dB scale */
    uint32_t span;                          /* frames the waveform spans, 0 = no loop */
    uint32_t colour;
    int head, rev, rec;
} s SDRAM_BSS;

static int key(const struct input_event *ev)
{
    static const uint32_t b[4] = { BTN_FS_A, BTN_FS_B, BTN_FS_C, BTN_FS_D };
    if (ev->type == IN_TURN)
        return -1;
    for (int k = 0; k < 4; k++)
        if (b[k] == 1u << ev->id)
            return k;
    return -1;
}

static void press_a(void)                  /* FUN_80009360 */
{
    struct looper_status st;
    looper_status(&st);
    switch (st.state) {
    case LOOP_EMPTY:
        if (looper_auto())
            looper_arm(1);
        else
            looper_command(LOOP_CMD_REC);
        break;
    case LOOP_PLAY:
        if (looper_auto())
            looper_arm(1);
        else
            looper_command(LOOP_CMD_DUB);
        break;
    default:
        looper_command(LOOP_CMD_PLAY);
        break;
    }
}

static void level(struct ui_ctx *ui, int which, int d)
{
    struct globals *g = ui->globals;
    if (which == 1) {
        struct looper_status st;
        looper_status(&st);
        if (st.state != LOOP_EMPTY) {
            ui_toast(T(MSG_LOOPER_ERASE_FIRST));
            return;
        }
        if (d)
            g->loop_post = !g->loop_post;
    } else {
        uint8_t *v = which == 0 ? &g->loop_rec : &g->loop_play;
        int n = *v + d;
        *v = (uint8_t)(n < 0 ? 0 : n > 100 ? 100 : n);
    }
    globals_apply(g);
    ui->rev++;
}

static void toggle(struct ui_ctx *ui, int sw)
{
    struct looper_status st;
    looper_status(&st);
    if (sw == SW_SYNC) {
        struct globals *g = ui->globals;
        g->loop_sync = !g->loop_sync;
        globals_apply(g);
        ui_toast(T(g->loop_sync ? MSG_LOOPER_SYNC_ON : MSG_LOOPER_SYNC_OFF));
    } else if (sw == SW_HALF) {
        looper_half(!st.half);
        ui_toast(T(!st.half ? MSG_LOOPER_HALF_ON : MSG_LOOPER_HALF_OFF));
    } else {
        looper_reverse(!st.rev);
        ui_toast(T(!st.rev ? MSG_LOOPER_REV_ON : MSG_LOOPER_REV_OFF));
    }
    ui->rev++;
}

static void footswitch(struct ui_ctx *ui, int k, int type)
{
    if (type == IN_PRESS) {
        sheet_close(&s.pick);
        s.down |= (uint8_t)(1u << k);
        s.held &= (uint8_t)~(1u << k);
        if ((s.down & 0xc) == 0xc) {
            s.leaving = 1;
            return;
        }
        if (k == 0)
            press_a();
        else if (k == 1)
            looper_command(LOOP_CMD_STOP);
    } else if (type == IN_HOLD && k == 1) {
        looper_command(LOOP_CMD_CLEAR);
    } else if (type == IN_HOLD && k == 3 && !s.leaving) {
        s.held |= 1u << 3;
        toggle(ui, SW_SYNC);
    } else if (type == IN_RELEASE) {
        int pressed_here = s.down & (1u << k);
        s.down &= (uint8_t)~(1u << k);
        if (s.leaving) {
            if (!(s.down & 0xc)) {
                s.leaving = 0;
                ui_back();
            }
            return;
        }
        if (k == 2) {                       /* on release: C with D is leaving, not undo */
            if (pressed_here)
                looper_undo();
        } else if (k == 3 && (s.held & (1u << 3))) {
            s.held &= (uint8_t)~(1u << 3);
        } else if (k == 3) {
            looper_set_auto(!looper_auto());
            if (!looper_auto())
                looper_arm(0);
        }
    }
    ui->rev++;
}

/* ---------------------------------------------------------------- samples */

static void pick_open(struct ui_ctx *ui)
{
    struct looper_status st;
    looper_status(&st);
    if (st.state == LOOP_REC || st.state == LOOP_DUB || st.wait || st.armed)
        return;
    for (int i = 0; i < PICKS; i++)
        s.frames[i] = sample_frames(i);
    s.sel = 0;
    s.confirm = -1;
    sheet_open(&s.pick);
    ui->rev++;
}

static void seconds(uint32_t frames, char *out, unsigned size)
{
    uint32_t tenths = frames / 4410;
    lv_snprintf(out, size, "%u.%u s", (unsigned)(tenths / 10), (unsigned)(tenths % 10));
}

/* a recording into the empty looper */
static void load(int n)
{
    if (!s.frames[n]) {
        ui_toast(T(MSG_LOOPER_SAMPLE_NONE));
        return;
    }
    uint32_t max, frames;
    int16_t *to = looper_load_begin(&max);
    if (!to)
        return;
    frames = sample_load(n, to, max);
    looper_load_end(frames);
    sheet_close(&s.pick);
}

/* the loop into slot n: its first four seconds */
static void keep(int n, const struct looper_status *st)
{
    if (st->place == LOOP_POST) {
        ui_toast(T(MSG_LOOPER_SAMPLE_PRE_ONLY));
        return;
    }
    int16_t probe;
    if (looper_read(&probe, 0, 1))              /* before anything is erased */
        return;
    if (s.frames[n] && s.confirm != n) {
        s.confirm = n;
        return;
    }
    uint32_t frames = st->len < SAMPLE_FRAMES_MAX ? st->len : SAMPLE_FRAMES_MAX;
    looper_arm(0);
    int flash = engine_flash_begin();           /* the audio plays on: nothing in it reads the flash */
    int err = sample_save(n, looper_read, frames);
    engine_flash_end(flash);
    if (err) {
        ui_toast(T(MSG_LOOPER_SAMPLE_FAILED));
    } else if (frames < st->len) {
        char t[64];
        char len[16];
        seconds(frames, len, sizeof len);
        lv_snprintf(t, sizeof t, T(MSG_LOOPER_SAMPLE_CUT), len);
        ui_toast(t);
    } else {
        ui_toast(T(MSG_LOOPER_SAMPLE_SAVED));
    }
    sheet_close(&s.pick);
}

static void pick(struct ui_ctx *ui, int n)
{
    struct looper_status st;
    looper_status(&st);
    if (n == PICK_CLOSE)
        sheet_close(&s.pick);
    else if (st.state == LOOP_EMPTY)
        load(n);
    else if (st.state == LOOP_PLAY || st.state == LOOP_STOPPED)
        keep(n, &st);
    ui->rev++;
}

static void on_pick(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        s.sel = g->tag;
        pick(ui, g->tag);
    }
}

static void on_open(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        pick_open(ui);
}

static void pick_refresh(const struct looper_status *st)
{
    if (!sheet_shown(&s.pick))
        return;
    int empty = st->state == LOOP_EMPTY;
    sheet_set(&s.pick, PICK_SHEET, T(empty ? MSG_LOOPER_SAMPLE_LOAD : MSG_LOOPER_SAMPLE_SAVE), T(MSG_TOP_CLOSE),
              s.sel == PICK_CLOSE);
    for (int i = 0; i < PICKS; i++) {
        int filled = s.frames[i] != 0;
        char name[48], note[48];
        lv_snprintf(name, sizeof name, T(MSG_LOOPER_SAMPLE_MINE), i + 1);
        if (s.confirm == i)
            lv_snprintf(note, sizeof note, "%s", T(MSG_LOOPER_SAMPLE_REPLACE));
        else if (filled)
            seconds(s.frames[i], note, sizeof note);
        else
            lv_snprintf(note, sizeof note, "%s", T(MSG_LOOPER_SAMPLE_EMPTY));
        int usable = !empty || filled;
        theme_set_text(s.name[i], name);
        theme_set_text(s.note[i], note);
        theme_set_color(s.name[i], usable ? C_PRIMARY : C_QUIET);
        theme_set_color(s.note[i], s.confirm == i ? C_ACCENT : C_SECOND);
        sheet_card_paint(s.card[i], C_RAISED, i == s.sel);
    }
}

static void pick_create(void)
{
    sheet_create(&s.pick, on_pick, PICK_CLOSE);
    for (int i = 0; i < PICKS; i++) {
        int x = SHEET_PAD + i % PICK_COLS * (PICK_W + UI_GAP), y = SHEET_BODY_Y + i / PICK_COLS * (PICK_H + UI_GAP);
        s.card[i] = sheet_card(s.pick.box, x, y, PICK_W, PICK_H, R_CARD);
        s.name[i] = theme_label(s.card[i], &font_body_16, C_PRIMARY, 0);
        theme_one_line(s.name[i], PICK_W - 16);
        lv_obj_set_pos(s.name[i], 6, 6);
        s.note[i] = theme_label(s.card[i], &font_label_14, C_SECOND, 0);
        theme_one_line(s.note[i], PICK_W - 16);
        lv_obj_set_pos(s.note[i], 6, 27);
        gesture_bind(s.card[i], on_pick, i);
    }
}

/* ---------------------------------------------------------------- touch */

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        footswitch(ui, g->tag, IN_PRESS);
        footswitch(ui, g->tag, IN_RELEASE);
    } else if (g->kind == GESTURE_LONG && g->tag == 1) {
        looper_command(LOOP_CMD_CLEAR);
        ui->rev++;
    }
}

static void on_switch(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        toggle(ui, g->tag);
}

static void on_level(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && g->tag == 1) {
        level(ui, 1, 1);
        return;
    }
    if (g->kind != GESTURE_DRAG || g->vertical || g->tag == 1)
        return;
    if (g->first)
        s.drag_start = 0;
    int steps = g->dx / DRAG_PX;
    if (steps != s.drag_start) {
        level(ui, g->tag, steps - s.drag_start);
        s.drag_start = steps;
    }
}

/* ---------------------------------------------------------------- the waveform */

/* a column's colour: the state's where this pass has played, a dim mix of it elsewhere */
static uint32_t dim(uint32_t col)
{
    return lv_color_to_u32(lv_color_mix(rgb(col), rgb(C_SUNK), 90)) & 0xFFFFFF;
}

/* the columns inside the clip only: an invalidated run redraws its own columns, not all of them */
static void wave_draw(lv_event_t *e)
{
    if (!s.span)
        return;
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.wave, &a);
    int x0 = a.x1 + INSET, mid = a.y1 + WAVE_H / 2;
    int c0 = layer->_clip_area.x1 - x0, c1 = layer->_clip_area.x2 - x0;
    c0 = c0 < 0 ? 0 : c0;
    c1 = c1 > COLS - 1 ? COLS - 1 : c1;
    if (c0 > c1)
        return;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 1;
    d.color = rgb(C_RAISED);                        /* the middle line under the columns */
    d.p1.x = x0 + c0;
    d.p2.x = x0 + c1 + 1;
    d.p1.y = d.p2.y = mid;
    lv_draw_line(layer, &d);
    lv_color_t bright = rgb(s.colour), faint = rgb(dim(s.colour));
    for (int x = c0; x <= c1; x++) {
        int h = s.drawn[x] & 0x3F;
        if (!h)
            continue;
        d.color = s.drawn[x] & 0x80 ? bright : faint;
        d.p1.x = d.p2.x = x0 + x;
        d.p1.y = mid - h;
        d.p2.y = mid + h + 1;
        lv_draw_line(layer, &d);
    }
    if (s.head >= 0) {
        lv_draw_rect_dsc_t r;
        lv_draw_rect_dsc_init(&r);
        r.bg_color = rgb(C_PRIMARY);
        lv_area_t m = { x0 + s.head, a.y1 + MARK_PAD, x0 + s.head + 1, a.y2 - MARK_PAD };
        lv_draw_rect(layer, &r, &m);
    }
}

/* columns c0..c1 to be drawn again (the position mark's two pixels included) */
static void wave_dirty(int c0, int c1)
{
    lv_area_t a;
    lv_obj_get_coords(s.wave, &a);
    lv_area_t d = { a.x1 + INSET + c0, a.y1 + MARK_PAD, a.x1 + INSET + c1 + 1, a.y2 - MARK_PAD };
    lv_obj_invalidate_area(s.wave, &d);
}

/* the waveform as the looper is now: what changed since it was drawn is invalidated, nothing else */
static void wave_update(const struct looper_status *st, uint32_t colour)
{
    uint32_t span = 0;
    if (st->state == LOOP_REC) {                    /* grows in steps ahead of the recording: rarely all redrawn */
        span = s.rec && s.span ? s.span : REC_SPAN;
        while (st->pos > span - span / 8 && span < st->max)
            span = span * 2 > st->max ? st->max : span * 2;
    } else if (st->state != LOOP_EMPTY) {
        span = st->len;
    }
    int rev = st->rev && st->state != LOOP_REC;
    int all = span != s.span || colour != s.colour || rev != s.rev;
    s.span = span, s.colour = colour, s.rev = rev, s.rec = st->state == LOOP_REC;
    int head = -1;
    if (span) {
        looper_wave(s.peaks, COLS, span);
        head = (int)((uint64_t)st->pos * COLS / span);
        head = head > COLS - 2 ? COLS - 2 : head;
    }
    int from = -1, to = -1;                         /* the run of changed columns being gathered */
    for (int x = 0; x <= COLS; x++) {
        int changed = 0;
        if (x < COLS) {
            int lit = rev ? x >= head : x <= head;
            uint8_t sig = span ? (uint8_t)(s.height[s.peaks[x]] | (lit ? 0x80 : 0)) : 0;
            if (sig != s.drawn[x]) {
                s.drawn[x] = sig;
                changed = 1;
            }
            changed |= head != s.head && (x == head || x == head + 1 || x == s.head || x == s.head + 1);
        }
        if (changed) {
            if (from >= 0 && x - to > RUN_GAP) {
                if (!all)
                    wave_dirty(from, to);
                from = -1;
            }
            if (from < 0)
                from = x;
            to = x;
        }
    }
    if (from >= 0 && !all)
        wave_dirty(from, to);
    s.head = head;
    if (all)
        lv_obj_invalidate(s.wave);
}

/* ---------------------------------------------------------------- screen */

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.state = theme_label(root, &font_value_20, C_PRIMARY, 0);
    theme_one_line(s.state, 100);
    lv_obj_set_pos(s.state, ROW_X, ROW_Y + (ROW_H - lv_font_get_line_height(&font_value_20)) / 2);
    s.time = theme_label(root, &font_label_14, C_SECOND, 0);
    theme_one_line(s.time, 100);
    lv_obj_set_y(s.time, ROW_Y + (ROW_H - LH_12) / 2);
    for (int i = 0; i < SWITCHES; i++) {
        s.sw[i] = theme_box(root, ROW_R, ROW_Y, PILL_H, PILL_H, C_SURFACE);
        lv_obj_set_style_radius(s.sw[i], R_ROUND, 0);
        s.sw_text[i] = theme_label(s.sw[i], &font_label_14, C_SECOND, 0);
        lv_obj_align(s.sw_text[i], LV_ALIGN_LEFT_MID, PILL_PAD, 0);
        gesture_bind(s.sw[i], on_switch, i);
    }

    s.wave = theme_box(root, UI_GUTTER, WAVE_Y, WAVE_W, WAVE_H, C_SUNK);
    lv_obj_set_style_radius(s.wave, R_CARD, 0);
    lv_obj_add_event_cb(s.wave, wave_draw, LV_EVENT_DRAW_MAIN, 0);
    for (int v = 0; v < 256; v++) {         /* -42..0 dB of the loop's full scale */
        float db = v ? 6.0206f * pitch_log2((float)v / 255.0f) : -99.0f, h = (db + 42.0f) / 42.0f;
        s.height[v] = (uint8_t)(h <= 0 ? 0 : h >= 1 ? HALF : (int)(h * HALF + 0.5f));
    }
    s.hint = theme_label(s.wave, &font_body_16, C_SECOND, 0);
    lv_obj_align(s.hint, LV_ALIGN_CENTER, 0, 0);
    s.corner = theme_label(s.wave, &font_label_14, C_SECOND, 0);  /* on a patch of the ground: over the columns and
                                                                        the position mark, as wide as its text */
    lv_obj_set_style_bg_color(s.corner, rgb(C_SUNK), 0);
    lv_obj_set_style_bg_opa(s.corner, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_right(s.corner, 4, 0);
    lv_obj_set_pos(s.corner, INSET, 6);
    s.open = theme_box(s.wave, 0, 0, 80, PILL_H, C_SURFACE);
    lv_obj_set_style_radius(s.open, R_ROUND, 0);
    s.open_text = theme_label(s.open, &font_label_14, C_SECOND, 0);
    lv_obj_align(s.open_text, LV_ALIGN_CENTER, 0, 0);
    gesture_bind(s.open, on_open, 0);
    pick_create();
    memset(s.drawn, 0, sizeof s.drawn);
    s.span = 0;
    s.head = -1;

    dock_create_at(&s.dock, root, DOCK_Y);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_level, i);

    static const char *const letters[4] = { "A", "B", "C", "D" };
    for (int k = 0; k < 4; k++) {           /* the leftover pixels spread among them */
        int x0 = k * (WAVE_W + UI_GAP) / 4, x1 = (k + 1) * (WAVE_W + UI_GAP) / 4 - UI_GAP;
        struct fs_card *c = &s.cards[k];
        fs_card_create(c, root, FS_SIDE, k == 1 ? FS_HOLD : 0, letters[k], UI_GUTTER + x0, KEYS_Y, x1 - x0, KEYS_H);
        if (k == 1)
            gesture_bind_hold(c->box, on_card, k, c->track);
        else
            gesture_bind(c->box, on_card, k);
    }
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    s.down = 0;
    s.held = 0;
    s.leaving = 0;
    sheet_close(&s.pick);
    s.row_set = s.cards_set = s.dock_set = ~0u;     /* (no hash: set everything on the first refresh) */
}

static void leave(struct ui_ctx *ui)
{
    sheet_close(&s.pick);
    if (globals_save(ui->globals, &ui->rig->src))
        ui_toast(T(MSG_LOOPER_SAVE_FAILED));
}

/* the switches right-aligned on the row; returns the left edge of the first */
static int switches(const struct looper_status *st)
{
    static const uint16_t words[SWITCHES] = { MSG_LOOPER_SYNC, MSG_LOOPER_HALF, MSG_LOOPER_REVERSE };
    const uint8_t on[SWITCHES] = { st->sync, st->half, st->rev };
    int x = ROW_R;
    for (int i = SWITCHES - 1; i >= 0; i--) {
        const char *w = T(words[i]);
        int pw = 2 * PILL_PAD + text_w(w, &font_label_14);
        x -= pw;
        lv_obj_set_x(s.sw[i], x);                   /* (LVGL leaves a value that is the same alone) */
        lv_obj_set_width(s.sw[i], pw);
        theme_set_text(s.sw_text[i], w);
        theme_set_bg(s.sw[i], on[i] ? C_ACCENT : C_SURFACE);
        theme_set_color(s.sw_text[i], on[i] ? C_PICKED_TEXT : C_SECOND);
        x -= PILL_GAP;
    }
    return x + PILL_GAP;
}

/* the state and the time before the switches; a time with no room there goes to the waveform's corner */
static void row(const char *state, uint32_t col, const char *time, int right)
{
    int room = right - TEXT_GAP - ROW_X, sw = text_w(state, &font_value_20), tw = text_w(time, &font_label_14);
    sw = sw > room ? room : sw;
    theme_set_color(s.state, col);
    uint32_t h = list_col_hash(state) ^ (uint32_t)sw * 7919u;
    if (h != s.row_set) {                   /* the state word: set only when it changes, not with the time */
        s.row_set = h;
        lv_obj_set_width(s.state, sw);
        lv_label_set_text(s.state, state);
    }
    int inline_time = time[0] && sw + TEXT_GAP + tw <= room;
    lv_obj_set_x(s.time, ROW_X + sw + TEXT_GAP);    /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_width(s.time, inline_time ? tw : 1);
    theme_set_text(s.time, inline_time ? time : "");
    theme_set_text(s.corner, inline_time ? "" : time);
}

/* what each footswitch does now; set when it changes */
static void cards(const struct looper_status *st)
{
    int a = st->state == LOOP_EMPTY ? 0 : st->state == LOOP_PLAY ? 1 : 2;      /* A records, overdubs, plays */
    int on = looper_auto(), layer = st->layer;
    uint32_t h = (uint32_t)(a | layer << 2 | on << 4 | st->state << 5) ^ (uint32_t)i18n_lang << 12 ^ (uint32_t)theme_stamp() << 16;
    if (h == s.cards_set)
        return;
    s.cards_set = h;
    static const uint16_t a_names[3] = { MSG_LOOPER_REC, MSG_LOOPER_DUB, MSG_LOOPER_PLAY };
    const uint32_t a_cols[3] = { C_CLIP, C_ACCENT, C_TUNED };
    int rec = st->state == LOOP_REC, dub = st->state == LOOP_DUB;
    fs_card_paint(&s.cards[0], rec ? fs_dim(C_CLIP) : dub ? C_ACCENT_BG : C_SURFACE, 0, a_cols[a]);
    fs_card_text(&s.cards[0], 0, 0, T(a_names[a]), C_PRIMARY, "", C_SECOND, 0);
    fs_card_paint(&s.cards[1], C_SURFACE, 0, C_SECOND);
    fs_card_text(&s.cards[1], 0, 0, T(MSG_LOOPER_STOP), C_PRIMARY, T(MSG_LOOPER_HOLD_ERASE), C_SECOND, 0);
    fs_card_paint(&s.cards[2], C_SURFACE, 0, C_SECOND);
    fs_card_text(&s.cards[2], 0, 0, T(layer == 2 ? MSG_LOOPER_REDO : MSG_LOOPER_UNDO), layer ? C_PRIMARY : C_QUIET, "",
                 C_SECOND, 0);
    fs_card_paint(&s.cards[3], on ? C_ACCENT_BG : C_SURFACE, 0, on ? C_ACCENT : C_SECOND);
    fs_card_text(&s.cards[3], 0, 0, T(on ? MSG_LOOPER_AUTO_ON : MSG_LOOPER_AUTO_OFF), C_PRIMARY, T(MSG_LOOPER_HOLD_SYNC),
                 C_SECOND, 0);
}

/* the knobs: the levels, and where it records (only while empty) */
static void knobs(const struct globals *g, int post, int fixed)
{
    uint32_t h = (uint32_t)(g->loop_rec | g->loop_play << 8 | post << 16 | fixed << 17) ^ (uint32_t)i18n_lang << 20 ^ (uint32_t)theme_stamp() << 24;
    if (h == s.dock_set)
        return;
    s.dock_set = h;
    char v[8];
    lv_snprintf(v, sizeof v, "%d", g->loop_rec);
    dock_set(&s.dock, 0, T(MSG_LOOPER_CELL_REC), "", v, g->loop_rec / 100.0f, C_ACCENT, 0);
    dock_set(&s.dock, 1, T(MSG_LOOPER_CELL_PLACE), "", T(post ? MSG_LOOPER_POST : MSG_LOOPER_PRE), -1, C_ACCENT, fixed);
    lv_snprintf(v, sizeof v, "%d", g->loop_play);
    dock_set(&s.dock, 2, T(MSG_LOOPER_CELL_PLAY), "", v, g->loop_play / 100.0f, C_ACCENT, 0);
}

static void refresh(struct ui_ctx *ui)
{
    const struct globals *g = ui->globals;
    struct looper_status st;
    looper_status(&st);
    top_bar_sub_note(T(MSG_FSKEYS_FN_LOOPER), T(MSG_LOOPER_NOTE));

    static const uint16_t names[] = { [LOOP_EMPTY] = MSG_LOOPER_EMPTY, [LOOP_STOPPED] = MSG_LOOPER_STOPPED,
                                      [2] = MSG_LOOPER_STOPPED, [LOOP_PLAY] = MSG_LOOPER_PLAYING,
                                      [LOOP_REC] = MSG_LOOPER_RECORDING, [LOOP_DUB] = MSG_LOOPER_OVERDUBBING };
    const char *name = T(st.wait ? MSG_LOOPER_WAIT_BEAT : st.armed ? MSG_LOOPER_ARMED : names[st.state]);
    uint32_t col = st.state == LOOP_REC ? C_CLIP : st.state == LOOP_DUB ? C_ACCENT : st.state == LOOP_PLAY ? C_TUNED
                                                                                                         : C_PRIMARY;

    /* the time as heard: twice as long at half speed, counting from the end backwards */
    char a[16], b[16], line[96];
    uint32_t slow = st.half && st.state != LOOP_REC ? 2 : 1;
    if (st.state == LOOP_EMPTY) {
        lv_snprintf(line, sizeof line, "%s", T(MSG_LOOPER_NO_LOOP));
    } else if (st.state == LOOP_REC) {
        seconds(st.pos, line, sizeof line);
    } else {
        uint32_t heard = st.rev && st.pos < st.len ? st.len - 1 - st.pos : st.pos;
        seconds(heard * slow, a, sizeof a);
        seconds(st.len * slow, b, sizeof b);
        lv_snprintf(line, sizeof line, T(MSG_LOOPER_TIME_OF), a, b);
    }
    if (st.beats && st.state != LOOP_EMPTY && st.state != LOOP_REC) {
        char time[64];
        lv_snprintf(time, sizeof time, "%s", line);
        lv_snprintf(line, sizeof line, T(MSG_LOOPER_BEATS), time, (unsigned)(st.beats * slow));
    }
    row(name, st.armed || st.wait ? C_ACCENT : col, line, switches(&st));

    /* the waveform, and what to do while there is none */
    wave_update(&st, col == C_PRIMARY ? C_SECOND : col);
    char hint[96] = "";
    if (st.state == LOOP_EMPTY && st.armed)
        lv_snprintf(hint, sizeof hint, "%s", T(MSG_LOOPER_START_PLAYING));
    else if (st.state == LOOP_EMPTY && !st.wait)
        lv_snprintf(hint, sizeof hint, T(MSG_LOOPER_PRESS_A), (int)((st.max + 22050) / 44100));
    theme_set_text(s.hint, hint);           /* (centred once, in create) */
    {                                       /* the samples pill, top right of the waveform */
        const char *w = T(MSG_LOOPER_SAMPLES);
        int pw = 2 * PILL_PAD + text_w(w, &font_label_14);
        lv_obj_set_width(s.open, pw);
        lv_obj_set_pos(s.open, WAVE_W - pw - 6, 6);
        theme_set_text(s.open_text, w);
        if (st.state == LOOP_REC || st.state == LOOP_DUB)
            lv_obj_add_flag(s.open, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_clear_flag(s.open, LV_OBJ_FLAG_HIDDEN);
    }
    pick_refresh(&st);

    int post = st.state == LOOP_EMPTY ? g->loop_post : st.place == LOOP_POST;
    knobs(g, post, st.state != LOOP_EMPTY);
    cards(&st);
}

static void tick(struct ui_ctx *ui)
{
    static uint32_t shown;
    struct looper_status st;
    looper_status(&st);
    uint32_t sig = st.pos / 2205 ^ (uint32_t)st.state << 24 ^ (uint32_t)st.armed << 28 ^ (uint32_t)st.wait << 29 ^
                   (uint32_t)(st.rev | st.half << 1 | st.sync << 2) << 20 ^ (uint32_t)st.beats << 12 ^
                   (uint32_t)st.layer << 30;
    if (sig != shown) {                     /* the time and the position move every 50 ms */
        shown = sig;
        ui->rev++;
    }
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int k = key(ev);
    if (k >= 0) {
        footswitch(ui, k, ev->type);
        return 1;
    }
    int turn = ui_turned(ev, ENC_MENU);
    if (turn) {
        if (!sheet_shown(&s.pick)) {
            pick_open(ui);
        } else {
            int n = s.sel + turn;
            s.sel = n < 0 ? 0 : n > PICK_CLOSE ? PICK_CLOSE : n;
            s.confirm = -1;
            ui->rev++;
        }
        return 1;
    }
    if (sheet_shown(&s.pick)) {
        if (ui_pressed(ev, BTN_MENU)) {
            pick(ui, s.sel);
            return 1;
        }
        if (ui_pressed(ev, BTN_EXIT)) {
            sheet_close(&s.pick);
            ui->rev++;
            return 1;
        }
    }
    for (int i = 0; i < 3; i++) {
        int d = ui_turned(ev, ENC_KNOB1 + i);
        if (d) {
            level(ui, i, i == 1 ? d : ev->fast);
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_MENU)) {
        struct looper_status st;
        looper_status(&st);
        if (st.state == LOOP_STOPPED)
            looper_command(LOOP_CMD_CLEAR);
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    if (ui_pressed(ev, BTN_BANK_DOWN) || ui_pressed(ev, BTN_BANK_UP)) {
        toggle(ui, ui_pressed(ev, BTN_BANK_DOWN) ? SW_REV : SW_HALF);
        return 1;
    }
    return ev->type == IN_PRESS && (1u << ev->id == BTN_BANK_UP || 1u << ev->id == BTN_BANK_DOWN);
}

const struct screen screen_looper = { create, enter, refresh, input, leave, tick };
