/*
 * Drum machine (DRUM button; footswitch functions BATERIA, RITMO + / -), in the rounded style (ui/theme.h): the
 * styles and the patterns of the style in two lists, a play / stop button with the bar's four beats beside them,
 * and the knobs in the dock (style, tempo, volume). The top bar's switch says whether the tempo follows the effects'.
 *
 * Controls: DRUM or MENU press = start / stop; MENU turns = pattern; knob 1 = style; knob 2 = tempo
 * (when it follows the effects' tempo, that tempo: the preset's or the global one); knob 3 = volume;
 * CTRL = follow the effects' tempo on / off; EFX = the chain tab; EXIT = back. Touch: tap a style or a pattern = choose it, drag a
 * list up / down = scroll it; the button = start / stop; the bar's switch or a tap on the tempo = follow on / off;
 * drag a knob's card sideways = that knob. Pattern, tempo, volume and following are global settings shared with the
 * stock firmware, written when the screen is left.
 *
 * The last style, My rhythms, lists waveod's own patterns (model/drum_user.h: MIDI files imported by waveod
 * Studio, 20 places); choosing one plays it instead of the bank's (a waveod setting: the stock firmware keeps its
 * own choice), and its tempo becomes the drums' while they do not follow the effects'. Empty places are listed
 * but skipped by MENU turns; the lists lose a row to a hint under them.
 * Redraw: while the drums play only the lamp that changes; stopped, nothing.
 */
#include "engine/drums.h"
#include "model/drum_names.h"
#include "model/drum_user.h"
#include "model/globals.h"
#include "platform/time.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define LIST_Y    (UI_TOPBAR_H + 2)
#define ROW_H     30
#define ROWS      5                         /* rows shown in a list; 4 with My rhythms (the hint below) */
#define SIDE_W    118                       /* the play button's column */
#define STYLE_X   UI_GUTTER
#define STYLE_W   148                       /* the lists share what the column leaves 1 : 1.2 */
#define PAT_X     (STYLE_X + STYLE_W + UI_GAP)
#define PAT_W     (UI_W - UI_GUTTER - SIDE_W - UI_GAP - PAT_X)
#define SIDE_X    (UI_W - UI_GUTTER - SIDE_W)
#define BUTTON    64
#define LAMP      12
#define LAMP_GAP  8
#define SIDE_GAP  10                        /* button, state, lamps */
#define LH_12     14
#define SIDE_H    (BUTTON + SIDE_GAP + LH_12 + SIDE_GAP + LAMP)
#define TEXT_X    (9 - LIST_COL_RING)       /* a row's text from its edge (inside the ring) */
#define TAG_GAP   6
#define HINT_X    (UI_GUTTER + 4)
#define DRAG_PX   10
#define C_ON_TEXT theme_rgb(TR_ON_FILL)     /* the icon on the green / amber button */

enum list { L_STYLE, L_PATTERN };
#define G_USER  DRUM_GENRES                 /* My rhythms, after the bank's styles */
#define GENRES  (DRUM_GENRES + 1)

static struct {
    struct list_col list[2];
    int top[2], shown_sel[2];               /* shown_sel: the choice each list last scrolled to */
    lv_obj_t *once[ROWS];                   /* the pattern rows' "Once" */
    uint32_t once_set[ROWS];
    const lv_font_t *font[2];               /* each list's names: 20 px when all of them fit, else 14 */
    uint32_t font_key[2];                   /* the set they were measured for */
    lv_obj_t *button, *icon, *state, *lamps[4], *hint;
    struct dock dock;
    uint32_t dock_set;                      /* what the dock shows (a hash): set again only when it changes */
    int side_y, lamp_lit;
    int drag_start;
    int user_view;                          /* My rhythms shown though none of them plays (none imported) */
    int was_playing;
} s SDRAM_BSS;

static int user_genre(void)
{
    return drum_user_selected() >= 0 || s.user_view;
}

static int cur_genre(const struct ui_ctx *ui)
{
    return user_genre() ? G_USER : ui->globals->drum_genre % DRUM_GENRES;
}

/* a pattern of the bank: it plays instead of My rhythms */
static void bank_pattern(struct ui_ctx *ui, int p)
{
    s.user_view = 0;
    drum_user_deselect();
    globals_set_drum_pattern(ui->globals, p);
}

static void play(struct ui_ctx *ui, int on)
{
    if (!drums_available()) {
        ui_toast(T(MSG_DRUM_NO_PATTERNS));
        return;
    }
    drums_play(on);
    ui->rev++;
}

static void pattern(struct ui_ctx *ui, int d)
{
    if (user_genre()) {
        int next = drum_user_step(drum_user_selected(), d);
        if (next >= 0)                      /* none imported: the hint under the lists says so */
            drum_user_select(next);
    } else {
        bank_pattern(ui, globals_drum_pattern(ui->globals) + d);
    }
    ui->rev++;
}

static void genre(struct ui_ctx *ui, int d)
{
    int g = ((cur_genre(ui) + d) % GENRES + GENRES) % GENRES;
    if (g == G_USER) {
        s.user_view = 1;
        int first = drum_user_step(-1, 1);
        if (first >= 0)
            drum_user_select(first);
    } else {
        bank_pattern(ui, drum_genre_first(g));
    }
    ui->rev++;
}

static void tempo(struct ui_ctx *ui, int d)
{
    struct globals *g = ui->globals;
    if (g->drum_sync) {                     /* the tempo the effects follow */
        if (ui->rig->global_bpm) {
            g->bpm = (uint16_t)(g->bpm + d < 40 ? 40 : g->bpm + d > 300 ? 300 : g->bpm + d);
            rig_set_global_tempo(ui->rig, g->bpm);
        } else {
            rig_set_bpm(ui->rig, ui->rig->preset.bpm + d);
        }
    } else {
        int b = g->drum_bpm + d;
        g->drum_bpm = (uint16_t)(b < 40 ? 40 : b > 300 ? 300 : b);
        drums_set_bpm(g->drum_bpm);
    }
    ui->rev++;
}

static void volume(struct ui_ctx *ui, int d)
{
    struct globals *g = ui->globals;
    int v = g->drum_volume + d;
    g->drum_volume = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    drums_set_volume(g->drum_volume);
    ui->rev++;
}

static void follow_toggle(struct ui_ctx *ui)
{
    ui->globals->drum_sync = !ui->globals->drum_sync;
    globals_apply(ui->globals);
    ui->rev++;
}

static void on_follow(void)                 /* the top bar's switch */
{
    follow_toggle(ui_context());
}

static int bpm_of(const struct ui_ctx *ui)
{
    return ui->globals->drum_sync ? rig_tempo(ui->rig) : ui->globals->drum_bpm;
}

/* the lists: how many rows, which is chosen */
static int list_count(const struct ui_ctx *ui, int l)
{
    if (l == L_STYLE)
        return GENRES;
    return user_genre() ? DRUM_USER_SLOTS : drum_genre_count[ui->globals->drum_genre % DRUM_GENRES];
}

static int list_sel(const struct ui_ctx *ui, int l)
{
    if (l == L_STYLE)
        return cur_genre(ui);
    if (user_genre())
        return drum_user_selected();
    return globals_drum_pattern(ui->globals) - drum_genre_first(ui->globals->drum_genre % DRUM_GENRES);
}

/* keep the chosen row in view when the choice changes (a list scrolled by hand stays where it is) */
static void follow(const struct ui_ctx *ui, int l)
{
    int sel = list_sel(ui, l), rows = s.list[l].vis;
    if (sel == s.shown_sel[l])
        return;
    s.shown_sel[l] = sel;
    if (sel < s.top[l] + 1 || sel > s.top[l] + rows - 2) {
        s.top[l] = sel - rows / 2;
        list_col_clamp(&s.top[l], rows, list_count(ui, l));
    }
}

/* ---------------------------------------------------------------- touch */

static void list_touch(struct ui_ctx *ui, int l, const struct gesture *g)
{
    int i = list_col_touch(&s.list[l], g, &s.top[l], list_count(ui, l));
    if (i == -2) {
        ui->rev++;
        return;
    }
    if (i < 0)
        return;
    if (l == L_STYLE)
        genre(ui, i - list_sel(ui, L_STYLE));
    else if (user_genre())
        drum_user_select(i);                /* an empty place: nothing (the hint says they are skipped) */
    else
        bank_pattern(ui, drum_genre_first(ui->globals->drum_genre % DRUM_GENRES) + i);
    ui->rev++;
}

static void on_styles(struct ui_ctx *ui, const struct gesture *g)
{
    list_touch(ui, L_STYLE, g);
}

static void on_patterns(struct ui_ctx *ui, const struct gesture *g)
{
    list_touch(ui, L_PATTERN, g);
}

static void on_button(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        play(ui, !drums_playing());
}

static void on_knob(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && g->tag == 1) {
        follow_toggle(ui);
        return;
    }
    if (g->kind != GESTURE_DRAG || g->vertical)
        return;
    if (g->first)
        s.drag_start = 0;
    int steps = g->dx / DRAG_PX;
    if (steps != s.drag_start) {
        int d = steps - s.drag_start;
        if (g->tag == 0)
            genre(ui, d);
        else if (g->tag == 1)
            tempo(ui, d);
        else
            volume(ui, d);
        s.drag_start = steps;
    }
}

/* ---------------------------------------------------------------- screen */

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

static int list_h(int rows)
{
    return 2 * LIST_COL_PAD + rows * ROW_H;
}

/* the button, its state and the lamps, centred beside the lists */
static void side_place(int rows)
{
    int y = LIST_Y + (list_h(rows) - SIDE_H) / 2;
    if (y == s.side_y)
        return;
    s.side_y = y;
    lv_obj_set_y(s.button, y);
    lv_obj_set_y(s.state, y + BUTTON + SIDE_GAP);
    for (int i = 0; i < 4; i++)
        lv_obj_set_y(s.lamps[i], y + BUTTON + SIDE_GAP + LH_12 + SIDE_GAP);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    list_col_create(&s.list[L_STYLE], root, STYLE_X, LIST_Y, STYLE_W, ROW_H, ROWS, on_styles);
    list_col_create(&s.list[L_PATTERN], root, PAT_X, LIST_Y, PAT_W, ROW_H, ROWS, on_patterns);
    for (int r = 0; r < ROWS; r++) {
        s.once[r] = theme_label(s.list[L_PATTERN].rows[r].box, &font_label_14, C_SECOND, 0);
        lv_obj_set_y(s.once[r], (list_col_in_h(&s.list[L_PATTERN]) - LH_12) / 2);
        s.once_set[r] = 0;
    }

    /* play / stop, its state, the bar's beats */
    s.button = theme_box(root, SIDE_X + (SIDE_W - BUTTON) / 2, LIST_Y, BUTTON, BUTTON, C_ACCENT);
    lv_obj_set_style_radius(s.button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_outline_width(s.button, 2, 0);
    lv_obj_set_style_outline_color(s.button, rgb(C_PRIMARY), 0);
    lv_obj_set_style_outline_opa(s.button, LV_OPA_COVER, 0);
    gesture_bind(s.button, on_button, 0);
    s.icon = theme_icon(s.button, &icon_play_28, C_ON_TEXT);
    lv_obj_center(s.icon);
    s.state = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_size(s.state, SIDE_W, LH_12);
    lv_obj_set_x(s.state, SIDE_X);
    lv_label_set_long_mode(s.state, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(s.state, LV_TEXT_ALIGN_CENTER, 0);
    int lx = SIDE_X + (SIDE_W - 4 * LAMP - 3 * LAMP_GAP) / 2;
    for (int i = 0; i < 4; i++) {
        s.lamps[i] = theme_box(root, lx + i * (LAMP + LAMP_GAP), LIST_Y, LAMP, LAMP, C_RAISED);
        lv_obj_set_style_radius(s.lamps[i], LV_RADIUS_CIRCLE, 0);
    }
    s.side_y = -1;
    side_place(ROWS);

    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_width(s.hint, UI_W - 2 * HINT_X);
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s.hint, HINT_X, LIST_Y + list_h(ROWS - 1) + UI_GAP);
    lv_obj_add_flag(s.hint, LV_OBJ_FLAG_HIDDEN);

    dock_create(&s.dock, root);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_knob, i);
}

static void enter(struct ui_ctx *ui)
{
    s.user_view = 0;
    s.dock_set = ~0u;                       /* (no hash: set on the first refresh) */
    s.font_key[0] = s.font_key[1] = ~0u;
    s.lamp_lit = -2;
    for (int l = 0; l < 2; l++) {
        s.top[l] = 0;
        s.shown_sel[l] = -1;
    }
    follow(ui, L_STYLE);
    follow(ui, L_PATTERN);
}

static void leave(struct ui_ctx *ui)
{
    if (globals_save(ui->globals, &ui->rig->src))
        ui_toast(T(MSG_DRUM_SAVE_FAILED));
}

/* row i of the patterns list: its text, its "Once" ("" = none); 1 = an empty place of My rhythms */
static int pattern_text(const struct ui_ctx *ui, int i, char *text, int size, const char **once)
{
    *once = "";
    if (!user_genre()) {
        lv_snprintf(text, size, "%s", drum_pattern_names[drum_genre_first(ui->globals->drum_genre % DRUM_GENRES) + i]);
        return 0;
    }
    struct drum_user_info info;
    int empty = drum_user_info(i, &info) != 0;
    lv_snprintf(text, size, "%d \xC2\xB7 %s", i + 1, empty ? T(MSG_SCREENS_EMPTY) : info.name);
    if (!empty && (info.flags & DRUM_USER_ONCE))
        *once = T(MSG_DRUM_ONCE);
    return empty;
}

static int name_room(const struct list_col *c)     /* a row's name, inside the ring and the text's insets */
{
    int w = c == &s.list[L_STYLE] ? STYLE_W : PAT_W;        /* (the card's: the objects' sizes wait for a layout) */
    return w - LIST_COL_PAD - LIST_COL_END - 2 * LIST_COL_RING - 2 * TEXT_X;
}

/* each list's size, from all of its names (one size per list): measured when its set changes (the language, the
   style shown, My rhythms' names), not on every refresh */
static void fonts(const struct ui_ctx *ui)
{
    uint32_t key = (uint32_t)i18n_lang;
    if (key != s.font_key[L_STYLE]) {
        s.font_key[L_STYLE] = key;
        int w = name_room(&s.list[L_STYLE]), ok = list_col_fits(T(MSG_DRUM_MY_RHYTHMS), w);
        for (int i = 0; i < DRUM_GENRES && ok; i++)
            ok = list_col_fits(drum_genre_names[i], w);
        s.font[L_STYLE] = list_col_font(ok);
    }
    int n = list_count(ui, L_PATTERN), user = user_genre();
    key = (uint32_t)i18n_lang * 2654435761u ^ (user ? 0x8000u : (uint32_t)(ui->globals->drum_genre % DRUM_GENRES));
    for (int i = 0; user && i < n; i++) {           /* My rhythms: what each place holds */
        struct drum_user_info info;
        key = key * 31u ^ (drum_user_info(i, &info) ? (uint32_t)i : list_col_hash(info.name) ^ info.flags);
    }
    if (key == s.font_key[L_PATTERN])
        return;
    s.font_key[L_PATTERN] = key;
    int w = name_room(&s.list[L_PATTERN]), ok = 1;
    for (int i = 0; i < n && ok; i++) {
        char text[DRUM_USER_NAME + 40];
        const char *once;
        pattern_text(ui, i, text, sizeof text, &once);
        ok = list_col_fits(text, w - (once[0] ? lv_text_get_width(once, (uint32_t)strlen(once), &font_label_14, 0) +
                                                   TAG_GAP : 0));
    }
    s.font[L_PATTERN] = list_col_font(ok);
}

static void style_rows(const struct ui_ctx *ui)
{
    struct list_col *c = &s.list[L_STYLE];
    int sel = list_sel(ui, L_STYLE), w = name_room(c);
    list_col_clamp(&s.top[L_STYLE], c->vis, GENRES);
    for (int r = 0; r < c->vis; r++) {
        int i = s.top[L_STYLE] + r, cur = i == sel;
        if (lv_obj_has_flag(c->rows[r].box, LV_OBJ_FLAG_HIDDEN))     /* (back from My rhythms' four rows) */
            lv_obj_clear_flag(c->rows[r].box, LV_OBJ_FLAG_HIDDEN);
        list_col_paint(c, r, cur ? C_ACCENT_BG : 0, 0);
        list_col_name(c, r, s.font[L_STYLE], TEXT_X, w, i < DRUM_GENRES ? drum_genre_names[i] : T(MSG_DRUM_MY_RHYTHMS));
        theme_set_color(c->rows[r].name, cur ? C_ACCENT : C_PRIMARY);
    }
    list_col_thumb(c, s.top[L_STYLE], GENRES);
}

static void pattern_rows(const struct ui_ctx *ui, int playing)
{
    struct list_col *c = &s.list[L_PATTERN];
    int n = list_count(ui, L_PATTERN), sel = list_sel(ui, L_PATTERN), w = name_room(c);
    list_col_clamp(&s.top[L_PATTERN], c->vis, n);
    for (int r = 0; r < ROWS; r++) {
        int i = s.top[L_PATTERN] + r, cur = i == sel;
        if (r >= c->vis || i >= n) {
            if (!lv_obj_has_flag(c->rows[r].box, LV_OBJ_FLAG_HIDDEN))
                lv_obj_add_flag(c->rows[r].box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        if (lv_obj_has_flag(c->rows[r].box, LV_OBJ_FLAG_HIDDEN))
            lv_obj_clear_flag(c->rows[r].box, LV_OBJ_FLAG_HIDDEN);
        char text[DRUM_USER_NAME + 40];
        const char *once;
        int empty = pattern_text(ui, i, text, sizeof text, &once);
        int tw = once[0] ? text_w(once, &font_label_14) : 0;
        uint32_t h = list_col_hash(once) ^ (uint32_t)w;
        if (h != s.once_set[r]) {           /* "Once" at the row's right end */
            s.once_set[r] = h;
            lv_label_set_text(s.once[r], once);
            lv_obj_set_x(s.once[r], TEXT_X + w - tw);
        }
        uint32_t bg = !cur ? 0 : playing ? fs_dim(C_TUNED) : C_ACCENT_BG;
        list_col_paint(c, r, bg, 0);
        list_col_name(c, r, s.font[L_PATTERN], TEXT_X, w - (tw ? tw + TAG_GAP : 0), text);
        theme_set_color(c->rows[r].name, cur ? (playing ? C_TUNED : C_ACCENT) : empty ? C_QUIET : C_PRIMARY);
        theme_set_color(s.once[r], cur ? (playing ? C_TUNED : C_ACCENT) : C_SECOND);
    }
    list_col_thumb(c, s.top[L_PATTERN], n);
}

/* the beat lamps: the one of the bar's beat lit (the first green), the others dark */
static void lamps(int lit)
{
    if (lit == s.lamp_lit)
        return;
    s.lamp_lit = lit;
    for (int i = 0; i < 4; i++)
        theme_set_bg(s.lamps[i], lit == i ? (i ? C_ACCENT : C_TUNED) : C_RAISED);
}

static void knobs(const struct ui_ctx *ui, int bpm)
{
    const struct globals *g = ui->globals;
    int user = drum_user_selected(), p = globals_drum_pattern(g), sync = g->drum_sync, global = ui->rig->global_bpm;
    uint32_t h = (uint32_t)(user + 1) | (uint32_t)p << 5 | (uint32_t)s.user_view << 12 | (uint32_t)bpm << 13 |
                 (uint32_t)g->drum_volume << 22;
    h ^= (uint32_t)(sync | global << 1) << 29 ^ (uint32_t)(i18n_lang | theme_stamp() << 4) * 2654435761u ^ (uint32_t)g->drum_genre * 40503u;
    if (h == s.dock_set)
        return;
    s.dock_set = h;
    char tag[24], v[16];
    if (user >= 0)
        lv_snprintf(tag, sizeof tag, "M%d", user + 1);
    else if (s.user_view)
        tag[0] = 0;
    else
        lv_snprintf(tag, sizeof tag, T(MSG_DRUM_TAG_RHYTHM), p + 1);
    dock_set_source(&s.dock, 0, T(MSG_DRUM_STYLE), tag, C_SECOND,
                    user_genre() ? T(MSG_DRUM_MY_RHYTHMS) : drum_genre_names[g->drum_genre % DRUM_GENRES], -1,
                    C_ACCENT, 0);
    lv_snprintf(v, sizeof v, "%d BPM", bpm);
    dock_set_tag(&s.dock, 1, T(MSG_DRUM_TEMPO), sync ? T(global ? MSG_PRESET_GLOBAL : MSG_DRUM_TAG_PRESET) : "",
                 C_ACCENT, v, (float)(bpm - 40) / 260.0f, C_ACCENT, 0);
    lv_snprintf(v, sizeof v, "%d", g->drum_volume);
    dock_set(&s.dock, 2, T(MSG_DRUM_VOLUME), "", v, g->drum_volume / 100.0f, C_ACCENT, 0);
}

static void refresh(struct ui_ctx *ui)
{
    int on = drums_playing(), bpm = bpm_of(ui), avail = drums_available(), user = user_genre();
    top_bar_sub_note(T(MSG_FSKEYS_FN_DRUM), T(user ? MSG_DRUM_NOTE_USER : MSG_DRUM_NOTE));
    top_bar_switch(T(ui->rig->global_bpm ? MSG_DRUM_FOLLOW_GLOBAL : MSG_DRUM_FOLLOW_PRESET),
                   T(ui->globals->drum_sync ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF), ui->globals->drum_sync, on_follow);

    int rows = user ? ROWS - 1 : ROWS;
    for (int l = 0; l < 2; l++)
        list_col_rows(&s.list[l], rows);
    side_place(rows);
    theme_set_text(s.hint, user ? T(MSG_DRUM_HINT_USER) : "");
    if (user == lv_obj_has_flag(s.hint, LV_OBJ_FLAG_HIDDEN)) {
        if (user)
            lv_obj_clear_flag(s.hint, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s.hint, LV_OBJ_FLAG_HIDDEN);
    }
    follow(ui, L_STYLE);
    follow(ui, L_PATTERN);
    fonts(ui);
    style_rows(ui);
    pattern_rows(ui, on);

    theme_set_bg(s.button, !avail ? C_SURFACE : on ? C_TUNED : C_ACCENT);
    theme_set_icon(s.icon, on ? &icon_stop_28 : &icon_play_28, avail ? C_ON_TEXT : C_QUIET);
    theme_set_text(s.state, T(!avail ? MSG_DRUM_NO_RHYTHMS : on ? MSG_DRUM_PLAYING : MSG_DRUM_STOPPED));
    theme_set_color(s.state, !avail ? C_QUIET : on ? C_TUNED : C_SECOND);
    lamps(on ? (int)(time_ms() * (uint32_t)bpm / 60000u % 4) : -1);
    knobs(ui, bpm);
}

static void tick(struct ui_ctx *ui)
{
    static uint32_t shown;
    int playing = drums_playing();
    if (playing != s.was_playing) {             /* started, stopped, or a pattern that plays once ended */
        s.was_playing = playing;
        ui->rev++;
    }
    if (!playing)
        return;
    uint32_t beat = time_ms() * (uint32_t)bpm_of(ui) / 60000u;
    if (beat != shown) {
        shown = beat;
        ui->rev++;
    }
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        pattern(ui, d);
        return 1;
    }
    if ((d = ui_turned(ev, ENC_KNOB1))) {
        genre(ui, d);
        return 1;
    }
    if (ev->type == IN_TURN && ev->id == ENC_KNOB2) {
        tempo(ui, ev->fast);
        return 1;
    }
    if (ev->type == IN_TURN && ev->id == ENC_KNOB3) {
        volume(ui, ev->delta);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU) || ui_pressed(ev, BTN_DRUM)) {
        play(ui, !drums_playing());
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        ui_tab(SCR_CHAIN);
        return 1;
    }
    if (ui_pressed(ev, BTN_CTRL)) {
        follow_toggle(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_drum = { create, enter, refresh, input, leave, tick };
