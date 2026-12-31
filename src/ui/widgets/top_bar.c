#include "ui/widgets/top_bar.h"
#include "dsp/pitch.h"
#include "model/settings.h"
#include "model/sysmon.h"
#include "platform/audio.h"
#include "platform/platform.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/widgets/segs.h"
#include "ui/widgets/sheet.h"
#include "platform/sdram.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

/*
 * One row of round buttons and pills (32 px drawn, each taking taps over the bar's whole height) and along the
 * bar's bottom edge a 3 px strip with the meters: IN, PRESET (the preset's RMS, before MASTER) and OUT, as wide as
 * each other (green, amber from -16 dB, red from -6 dB, a mark at the peak), then the DSP load and the effects'
 * memory (MEM, darker: it moves only with the preset) on the right (the MENU screen shows them with names and
 * numbers). Main screens: ≡ (the MENU screen), the footswitch mode (a chooser of the three), the preset, BPM / Vol,
 * the scene, SAVE; the other screens: ‹ and the title.
 */
#define BTN_H      32
#define BTN_Y      5
#define METER_H    3
#define METER_Y    (UI_TOPBAR_H - METER_H)
#define PAD        UI_GUTTER
#define GAP        UI_GAP
#define ICON_W     32               /* ≡, SAVE, ‹, the view: circles */
#define BACK_HIT   56               /* ‹ takes taps this far from the left edge */
#define TITLE_X    (PAD + ICON_W + 10)
#define TITLE_Y    (BTN_Y + (BTN_H - LH_14) / 2)
#define NOTE_Y     22               /* top_bar_sub_note's line; the title goes up over it */
#define TITLE_NOTE_Y (NOTE_Y - LH_14 - 1)
#define MODE_X     (PAD + ICON_W + GAP)
#define SAVE_X     (UI_W - PAD - ICON_W)
#define BOLT_PAD   ((ICON_W - 14) / 2)                          /* the CPU boost's bolt in its button */
#define SCENE_W    40
#define METER_GAP  6
#define METERS_W   (UI_W - 2 * PAD - 4 * METER_GAP)
#define DSP_W      55                                           /* DSP and MEM as before, IN / PRESET / OUT the rest */
#define LEVEL_W    ((METERS_W - 2 * DSP_W) / LEVELS)
#define IN_X       PAD
#define PRESET_X   (IN_X + LEVEL_W + METER_GAP)
#define OUT_X      (PRESET_X + LEVEL_W + METER_GAP)
#define DSP_X      (OUT_X + LEVEL_W + METER_GAP)
#define MEM_X      (DSP_X + DSP_W + METER_GAP)
#define MEM_W      (UI_W - PAD - MEM_X)
#define AMBER_X    (LEVEL_W * 2 / 3)                            /* -16 dB */
#define RED_X      (LEVEL_W * 7 / 8)                            /* -6 dB */
#define PEAK_W     2
#define FLOOR_DB   48.0f            /* the meter shows -48..0 dBFS */
#define FALL       0.85f            /* level kept per update (the design's ballistics) */
#define PEAK_FALL  0.012f           /* peak marker drop per update */
#define DSP_FALL   0.9f
#define C_PICKED   C_PICKED_BG      /* the one shown of a row of pills */
#define MODE_PAD   7                /* a pill with an icon: to the icon, then 4 to its name */
#define PILL_PAD   10               /* a pill of text */
#define BPM_X      (PILL_PAD + 6 + 4)   /* after the note: 6 px wide in its 14 */
#define C_MEM      C_FAINT 
#define TAB_W      80               /* a footswitch mode shown (CONTROLES): icon and name */
#define NUM_PAD    12               /* top_bar_numbers: a number's segment, either side of it */
#define NUMS_MAX   4
#define WORDS_Y    (BTN_Y + 1)      /* top_bar_segments: a row of words, 30 px */
#define WORDS_H    30
#define WORD_PAD   11
#define PILL_Y     (BTN_Y + 1)      /* top_bar_pills: 30 px */
#define PILL_H     30
#define PILLS_MAX  3
#define PILL_ICON  14
#define STATUS_DOT 10               /* top_bar_status */

/* the overlays: sheets (widgets/sheet.h) */
#define SH_PAD     SHEET_PAD
#define SH_BODY_Y  SHEET_BODY_Y
#define SH_BOTTOM  SHEET_BOTTOM
#define RING       SHEET_RING
#define LH_12      14               /* the labels' line as laid out (font_label_14's own: 16) */
#define LH_14      17               /* the body text's (font_body_16's own: 18) */
#define POP_CARD_H 84               /* the mode chooser: three cards */
#define POP_GAP    8
#define POP_W      ((UI_W - 2 * SH_PAD - 2 * POP_GAP) / 3)
#define POP_X0     ((UI_W - 3 * POP_W - 2 * POP_GAP) / 2)
#define POP_IN_X   12               /* the cards' text and icon from their edges */
#define POP_IN_Y   10
#define POP_H      (SH_BODY_Y + POP_CARD_H + SH_BOTTOM)
#define CHECK      14               /* the playing mode's check mark */
#define SP_GAP     6                /* the scene menu: four scenes, three actions, a line of help */
#define SP_W       ((UI_W - 2 * SH_PAD - 3 * SP_GAP) / 4)
#define SP_X0      ((UI_W - 4 * SP_W - 3 * SP_GAP) / 2)
#define SP_H       62
#define SP_IN_X    10
#define SP_ACT_Y   (SH_BODY_Y + SP_H + 6)
#define SP_ACT_W   ((UI_W - 2 * SH_PAD - 2 * SP_GAP) / 3)
#define SP_ACT_H   32
#define SP_HINT_Y  (SP_ACT_Y + SP_ACT_H + 8)
#define SP_HINT_COPY_Y (SH_BODY_Y + SP_H + 8)      /* copying: no actions */
#define SP_FULL    (SP_HINT_Y + LH_12 + SH_BOTTOM)
#define SP_SHORT   (SP_HINT_COPY_Y + LH_12 + SH_BOTTOM)
#define SP_ITEMS   (SCENE_COUNT + 3)
#define SP_OUTSIDE 9
#define SP_FADE    115              /* the scene copying cannot pick: 45 % of itself over the sheet */
#define MARK       6                /* a scene's marks, as on the scene cards of the home */
#define MARK_GAP   2
#define MARK_X     10
#define MARK_Y     (SP_H - 8 - MARK)
#define C_MARK_OFF C_PICKED_BG

enum { ACT_COPY = SCENE_COUNT, ACT_NAME, ACT_REVERT };
enum { CLAIM_SCENE = 1, CLAIM_VIEW = 2, CLAIM_MODES = 4, CLAIM_NUMBERS = 8, CLAIM_SWITCH = 16, CLAIM_WORDS = 32,
       CLAIM_PILLS = 64, CLAIM_STATUS = 128 };

static const uint16_t mode_hints[3] = { MSG_TOP_DOES_PRESET, MSG_TOP_DOES_STOMP, MSG_TOP_DOES_SCENES };
static const uint16_t pill_names[3] = { MSG_TOP_PILL_PRESET, MSG_TOP_PILL_STOMP, MSG_TOP_PILL_SCENES };

/* a level meter: the track and over it what is lit, a box per colour zone, and the peak's mark */
enum { LEVELS = 3 };            /* IN, PRESET, OUT */
struct level {
    lv_obj_t *zone[3], *mark;
};

static struct {
    lv_obj_t *box;
    lv_obj_t *menu_hit, *mode_hit, *mode, *mode_icon, *mode_name;
    lv_obj_t *preset_hit, *preset, *number, *name;
    lv_obj_t *tempo_hit, *tempo, *bpm, *bpm_icon, *vol, *vol_icon;
    lv_obj_t *boost_hit, *boost, *boost_icon, *boost_temp;  /* the preset's CPU boost (refresh_preset) */
    int boost_on;                                   /* its temperature is shown */
    uint32_t temp_seen;                             /* sysmon's seq shown */
    int tempo_lit;
    lv_obj_t *scene_hit, *scene, *scene_text;
    int scene_shown;                                      /* on the main screens' bar: the preset ends before it */
    lv_obj_t *save_hit, *save, *save_icon, *save_dot;
    lv_obj_t *back_hit, *title, *note;
    char name_set[48], title_set[64], note_set[96];    /* the texts last set in the labels that may end in "..." */
    lv_obj_t *view_hit, *view, *view_list, *view_cards;   /* a screen's two views (CONTROLES: cards / list) */
    void (*view_fn)(void);
    lv_obj_t *tab_hit[3], *tab[3], *tab_icon[3], *tab_name[3];  /* the footswitch mode a screen shows (CONTROLES) */
    void (*tab_fn)(int mode);
    struct segs nums;                                     /* a screen's numbered items (the modulators' 1-4) */
    void (*nums_fn)(int i);
    int nums_x;                                           /* their left edge */
    lv_obj_t *sw_hit, *sw, *sw_label, *sw_value;          /* a screen's switch at the right end (the drums' tempo) */
    void (*sw_fn)(void);
    int sw_x;                                             /* its left edge */
    struct segs words;                                    /* a screen's row of words (the settings' pages) */
    void (*words_fn)(int i);
    int words_x;
    lv_obj_t *pill_hit[PILLS_MAX], *pill[PILLS_MAX], *pill_icon[PILLS_MAX], *pill_text[PILLS_MAX], *pill_track;
    void (*pill_fn)(int i, int held);                     /* a screen's pills (the output EQ's) */
    int pills_x;
    lv_obj_t *status, *status_dot, *status_text;          /* a screen's state at the right end (a key's links) */
    int status_x;
    int right;                  /* the other screens: where the next of the segments, pills or state ends (its right) */
    int claiming, claimed;      /* the other screens: what the refresh asked for again (CLAIM_*), top_bar_commit */
    struct level meter[LEVELS];
    lv_obj_t *dsp_fill, *mem_fill;
    float level[LEVELS], peak[LEVELS], dsp;
    struct sheet pop;
    lv_obj_t *pop_btn[3], *pop_icon[3], *pop_check[3], *pop_name[3], *pop_hint[3];
    int pop_sel;
    struct sheet sp;
    lv_obj_t *sp_hint, *sp_item[SP_ITEMS], *sp_num[SCENE_COUNT], *sp_name[SP_ITEMS];
    uint32_t sp_mark[SCENE_COUNT][PRESET_SLOTS];          /* the marks' colours, drawn by the card (sp_marks_draw) */
    int sp_marks, sp_mark_w;
    int sp_sel, sp_copy;
} s SDRAM_BSS;

static const lv_image_dsc_t *mode_icon(int mode)
{
    static const lv_image_dsc_t *const icon[3] = { &icon_mode_preset, &icon_mode_stomp, &icon_mode_scene };
    return icon[mode];
}

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* a one-line label's text, set only when it is not the one set last: a label that ends in "..." holds that text,
   not the one given, so comparing with the label's own would set a long text again on every refresh (a text longer
   than the copy kept: compared with the label's, as theme_set_text does) */
static void set_kept(lv_obj_t *l, char *kept, size_t size, const char *text)
{
    if (strcmp(kept, text) == 0)
        return;
    size_t n = strlen(text);
    if (n < size) {
        lv_label_set_text(l, text);
        memcpy(kept, text, n + 1);
    } else {
        theme_set_text(l, text);
        kept[0] = 1, kept[1] = 0;
    }
}

/* ---------------------------------------------------------------- the mode chooser */

/* the playing mode amber (with a check mark), the MENU knob's cursor a white ring */
static void pop_refresh(void)
{
    int cur = footswitch_mode(ui_context());
    for (int m = 0; m < 3; m++) {
        int on = m == cur;
        sheet_card_paint(s.pop_btn[m], on ? C_ACCENT_BG : C_RAISED, m == s.pop_sel);
        theme_set_icon(s.pop_icon[m], mode_icon(m), on ? C_ACCENT : C_PRIMARY);
        show(s.pop_check[m], on);
    }
}

/* a card's name on one line w wide, its baseline at y: 20 px, or 14 when that is too wide (then "...") */
static void name_fit(lv_obj_t *l, const char *text, int w, int y)
{
    const lv_font_t *f = lv_text_get_width(text, strlen(text), &font_value_20, 0) > w ? &font_body_16 :
                         &font_value_20;
    if (lv_obj_get_style_text_font(l, 0) != f)
        lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_size(l, w, lv_font_get_line_height(f));
    lv_obj_set_y(l, y - (lv_font_get_line_height(f) - f->base_line));
    theme_set_text(l, text);
}

/* the texts: the language may have changed since the chooser was made (ui.c builds the screens again, not the bar) */
static void pop_texts(void)
{
    sheet_set(&s.pop, POP_H, T(MSG_TOP_FS_TITLE), T(MSG_TOP_CLOSE), 0);
    for (int m = 0; m < 3; m++) {
        name_fit(s.pop_name[m], T(pill_names[m]), POP_W - 2 * POP_IN_X, POP_CARD_H - RING - POP_IN_Y - LH_12 - 3);
        theme_set_text(s.pop_hint[m], T(mode_hints[m]));
    }
}

static void pop_open(void)
{
    pop_texts();
    s.pop_sel = footswitch_mode(ui_context());
    pop_refresh();
    sheet_open(&s.pop);
}

void top_bar_close(void)
{
    sheet_close(&s.pop);
    sheet_close(&s.sp);
    s.sp_copy = 0;
}

/* a mode chosen: its tab (choosing the tab chooses the mode) */
static void pop_pick(int m)
{
    static const enum screen_id tab[3] = { SCR_PRESET, SCR_STOMP, SCR_SCENE };
    top_bar_close();
    ui_tab(tab[m]);
}

static void on_pop(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag < 3)
        pop_pick(g->tag);
    else
        top_bar_close();                            /* outside the cards, or Close */
}

static void pop_create(void)
{
    static const lv_point_precise_t check[3] = { { 2, 7 }, { 5, 10 }, { 12, 3 } };
    sheet_create(&s.pop, on_pop, 3);
    for (int m = 0; m < 3; m++) {
        lv_obj_t *b = sheet_card(s.pop.box, POP_X0 + m * (POP_W + POP_GAP), SH_BODY_Y, POP_W, POP_CARD_H, R_CARD);
        gesture_bind(b, on_pop, m);
        s.pop_btn[m] = b;
        /* children sit inside the border */
        s.pop_icon[m] = theme_icon(b, mode_icon(m), C_PRIMARY);
        lv_obj_set_pos(s.pop_icon[m], POP_IN_X - RING, POP_IN_Y - RING);
        s.pop_check[m] = lv_line_create(b);
        lv_line_set_points(s.pop_check[m], check, 3);
        lv_obj_set_style_line_width(s.pop_check[m], 2, 0);
        lv_obj_set_style_line_rounded(s.pop_check[m], 1, 0);
        lv_obj_set_style_line_color(s.pop_check[m], rgb(C_ACCENT), 0);
        lv_obj_set_pos(s.pop_check[m], POP_W - RING - POP_IN_X - CHECK, POP_IN_Y - RING + 3);
        lv_obj_clear_flag(s.pop_check[m], LV_OBJ_FLAG_CLICKABLE);
        int hint_y = POP_CARD_H - RING - POP_IN_Y - LH_12;
        s.pop_name[m] = theme_label(b, &font_value_20, C_PRIMARY, 0);   /* name_fit places it */
        lv_label_set_long_mode(s.pop_name[m], LV_LABEL_LONG_DOT);
        lv_obj_set_x(s.pop_name[m], POP_IN_X - RING);
        s.pop_hint[m] = theme_label(b, &font_label_14, C_SECOND, 0);
        theme_one_line(s.pop_hint[m], POP_W - 2 * POP_IN_X);
        lv_obj_set_pos(s.pop_hint[m], POP_IN_X - RING, hint_y);
    }
    pop_texts();
}

/* ---------------------------------------------------------------- the scene menu */

static uint32_t fade(uint32_t col)
{
    return lv_color_to_u32(lv_color_mix(rgb(col), rgb(C_SURFACE), SP_FADE)) & 0xFFFFFF;
}

/* scene n's marks along its card's bottom (drawn, not objects: 48 of them) */
static void sp_marks_draw(lv_event_t *e)
{
    int n = (int)(intptr_t)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a, m;
    lv_obj_get_coords(s.sp_item[n], &a);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 1;
    for (int i = 0; i < s.sp_marks; i++) {
        m.x1 = a.x1 + MARK_X + i * (s.sp_mark_w + MARK_GAP);
        m.x2 = m.x1 + s.sp_mark_w - 1;
        m.y1 = a.y1 + MARK_Y;
        m.y2 = m.y1 + MARK - 1;
        d.bg_color = rgb(s.sp_mark[n][i]);
        lv_draw_rect(layer, &d, &m);
    }
}

/* the marks: a block of the chain each (not the split and merge), its colour when on in that scene; the scene
   copying cannot pick faded */
static void sp_marks(const struct ui_ctx *ui, int faded)
{
    const struct rig *r = ui->rig;
    int slots[PRESET_SLOTS], count = 0;
    for (int i = 0; i < ui->topo.count; i++)
        if (ui->topo.node[i].kind == NODE_EFFECT)
            slots[count++] = ui->topo.node[i].slot;
    int room = SP_W - 2 * MARK_X;
    int w = count ? (room - (count - 1) * MARK_GAP) / count : 0;
    w = w > MARK ? MARK : w;
    int changed = count != s.sp_marks || w != s.sp_mark_w;
    s.sp_marks = count;
    s.sp_mark_w = w;
    for (int n = 0; n < SCENE_COUNT; n++) {
        int redraw = changed;
        for (int m = 0; m < count; m++) {
            int slot = slots[m], on = r->preset.scenes.on[n] >> slot & 1u;
            uint32_t col = on ? theme_menu_color(r->preset.slot[slot].menu) : C_MARK_OFF;
            col = n == faded ? fade(col) : col;
            redraw |= s.sp_mark[n][m] != col;
            s.sp_mark[n][m] = col;
        }
        if (redraw)
            lv_obj_invalidate(s.sp_item[n]);
    }
}

/* a scene's name: its own, else "Scene 2" (as the scene cards); a size smaller when it is too wide, then "..." */
static void sp_name(const struct rig *r, int n, uint32_t col)
{
    char name[24];
    if (r->preset.scenes.name[n][0])
        lv_snprintf(name, sizeof name, "%s", r->preset.scenes.name[n]);
    else
        lv_snprintf(name, sizeof name, T(MSG_FSKEYS_SCENE), n + 1);
    lv_obj_t *l = s.sp_name[n];
    const lv_font_t *f = lv_text_get_width(name, strlen(name), &font_body_16, 0) > SP_W - 2 * SP_IN_X ?
                         &font_label_14 : &font_body_16;
    if (lv_obj_get_style_text_font(l, 0) != f)
        lv_obj_set_style_text_font(l, f, 0);
    theme_set_text(l, name);
    theme_set_color(l, col);
}

/* what copying can pick: the other scenes, and Cancel */
static int sp_pickable(int i)
{
    if (!s.sp_copy)
        return 1;
    return i == ACT_COPY || (i < SCENE_COUNT && i != rig_scene_active(ui_context()->rig));
}

static void sp_refresh(void)
{
    const struct ui_ctx *ui = ui_context();
    const struct rig *r = ui->rig;
    int act = rig_scene_active(r), playing = rig_scene_editing(r), copy = s.sp_copy;
    char title[48], hint[160];
    if (copy)
        lv_snprintf(title, sizeof title, T(MSG_TOP_SCENE_COPY_TITLE), act + 1);
    else
        lv_snprintf(title, sizeof title, "%s", T(MSG_TOP_PILL_SCENES));
    sheet_set(&s.sp, copy ? SP_SHORT : SP_FULL, title, T(copy ? MSG_TOP_SCENE_CANCEL : MSG_TOP_CLOSE),
              copy && s.sp_sel == ACT_COPY);
    if (copy || !playing)
        lv_snprintf(hint, sizeof hint, "%s", T(copy ? MSG_TOP_SCENE_HINT_COPY : MSG_TOP_SCENE_HINT_CHOOSE));
    else
        lv_snprintf(hint, sizeof hint, T(r->scene_auto ? MSG_TOP_SCENE_HINT_AUTO : MSG_TOP_SCENE_HINT_MANUAL),
                    act + 1);
    theme_set_text(s.sp_hint, hint);
    lv_obj_set_y(s.sp_hint, copy ? SP_HINT_COPY_Y : SP_HINT_Y);
    /* the scenes: the one edits go to amber while the scenes are in play; copying fades the scene copied */
    for (int n = 0; n < SCENE_COUNT; n++) {
        int on = n == act && playing, src = copy && n == act;
        uint32_t bg = src ? fade(C_RAISED) : on ? C_ACCENT_BG : C_RAISED;
        sheet_card_paint(s.sp_item[n], bg, n == s.sp_sel);
        theme_set_color(s.sp_num[n], src ? fade(C_PRIMARY) : on ? C_ACCENT : C_PRIMARY);
        sp_name(r, n, src ? fade(C_PRIMARY) : C_PRIMARY);
    }
    sp_marks(ui, copy ? act : -1);
    /* the actions, while not copying (Cancel is then at the top) */
    static const uint16_t names[3] = { MSG_TOP_SCENE_COPY_TO, MSG_TOP_SCENE_RENAME, MSG_TOP_SCENE_REVERT };
    for (int a = ACT_COPY; a < SP_ITEMS; a++) {
        show(s.sp_item[a], !copy);
        sheet_card_paint(s.sp_item[a], C_RAISED, !copy && a == s.sp_sel);
        theme_set_text(s.sp_name[a], T(names[a - ACT_COPY]));
        lv_obj_center(s.sp_name[a]);
    }
}

static void sp_open(void)
{
    s.sp_copy = 0;
    s.sp_sel = rig_scene_active(ui_context()->rig);
    sp_refresh();
    sheet_open(&s.sp);
}

static void sp_pick(int i)
{
    struct ui_ctx *ui = ui_context();
    struct rig *r = ui->rig;
    int act = rig_scene_active(r);
    char text[48];
    if (s.sp_copy) {
        if (i < SCENE_COUNT && i != act) {
            top_bar_close();
            rig_scene_copy(r, act, i);
            lv_snprintf(text, sizeof text, T(MSG_TOP_COPIED), act + 1, i + 1);
            ui_changed();
            ui_toast(text);
        } else if (i == ACT_COPY || i == act) {
            s.sp_copy = 0;                          /* cancelled */
            sp_refresh();
        }
        return;
    }
    switch (i) {
    case ACT_COPY:
        s.sp_copy = 1;
        s.sp_sel = (act + 1) % SCENE_COUNT;
        sp_refresh();
        break;
    case ACT_NAME:
        top_bar_close();
        ui_name_scene(act);
        break;
    case ACT_REVERT:
        top_bar_close();
        if (rig_scene_revert(r, act) == 0)
            lv_snprintf(text, sizeof text, T(MSG_TOP_REVERTED), act + 1);
        else
            lv_snprintf(text, sizeof text, "%s", T(MSG_TOP_NOT_SAVED));
        ui_changed();
        ui_toast(text);
        break;
    default:                                        /* a scene: it plays, and edits go to it */
        top_bar_close();
        r->scene_chosen = 1;
        footswitch_scene(ui, i);
        break;
    }
}

static void on_sp(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag < SP_ITEMS)
        sp_pick(g->tag);
    else if (s.sp_copy) {                           /* outside the cards, or Cancel */
        s.sp_copy = 0;
        sp_refresh();
    } else {
        top_bar_close();                            /* outside the cards, or Close */
    }
}

static void sp_create(void)
{
    sheet_create(&s.sp, on_sp, SP_OUTSIDE);
    for (int n = 0; n < SCENE_COUNT; n++) {
        lv_obj_t *b = sheet_card(s.sp.box, SP_X0 + n * (SP_W + SP_GAP), SH_BODY_Y, SP_W, SP_H, R_CARD);
        gesture_bind(b, on_sp, n);
        lv_obj_add_event_cb(b, sp_marks_draw, LV_EVENT_DRAW_MAIN_END, (void *)(intptr_t)n);
        s.sp_item[n] = b;
        s.sp_num[n] = theme_label(b, &font_value_20, C_PRIMARY, 0);
        lv_obj_set_pos(s.sp_num[n], SP_IN_X - RING, 0);
        char num[2] = { (char)('1' + n), 0 };
        lv_label_set_text(s.sp_num[n], num);
        s.sp_name[n] = theme_label(b, &font_body_16, C_PRIMARY, 0);
        theme_one_line(s.sp_name[n], SP_W - 2 * SP_IN_X);
        lv_obj_set_pos(s.sp_name[n], SP_IN_X - RING, 24);
    }
    for (int a = 0; a < 3; a++) {
        lv_obj_t *b = sheet_card(s.sp.box, SP_X0 + a * (SP_ACT_W + SP_GAP), SP_ACT_Y, SP_ACT_W, SP_ACT_H, R_ROUND);
        gesture_bind(b, on_sp, ACT_COPY + a);
        s.sp_item[ACT_COPY + a] = b;
        s.sp_name[ACT_COPY + a] = theme_label(b, &font_body_16, C_PRIMARY, 0);
    }
    s.sp_hint = theme_label(s.sp.box, &font_label_14, C_SECOND, 0);
    theme_one_line(s.sp_hint, UI_W - 2 * SH_PAD - 4);
    lv_obj_set_pos(s.sp_hint, SH_PAD + 2, SP_HINT_Y);
}

static int sp_input(const struct input_event *ev)
{
    if (ev->type == IN_TURN && ev->id == ENC_MENU) {
        /* a step at a time, over what can be picked */
        int step = ev->delta > 0 ? 1 : -1;
        for (int k = ev->delta > 0 ? ev->delta : -ev->delta; k > 0; k--)
            do
                s.sp_sel = ((s.sp_sel + step) % SP_ITEMS + SP_ITEMS) % SP_ITEMS;
            while (!sp_pickable(s.sp_sel));
        sp_refresh();
        return 1;
    }
    if (ev->type != IN_PRESS)
        return 0;
    uint32_t b = 1u << ev->id;
    if (b == BTN_MENU) {
        sp_pick(s.sp_sel);
        return 1;
    }
    if (b == BTN_EXIT) {
        if (s.sp_copy) {
            s.sp_copy = 0;
            sp_refresh();
        } else {
            top_bar_close();
        }
        return 1;
    }
    /* EFX: nothing under the sheet; the footswitches (scenes in scene mode) act as always */
    return b == BTN_EFX;
}

int top_bar_input(const struct input_event *ev)
{
    if (sheet_shown(&s.sp))
        return sp_input(ev);
    if (!sheet_shown(&s.pop))
        return 0;
    if (ev->type == IN_TURN && ev->id == ENC_MENU) {
        s.pop_sel = ((s.pop_sel + ev->delta) % 3 + 3) % 3;
        pop_refresh();
        return 1;
    }
    if (ev->type != IN_PRESS)
        return 0;
    uint32_t b = 1u << ev->id;
    if (b == BTN_MENU) {
        pop_pick(s.pop_sel);
        return 1;
    }
    if (b == BTN_EXIT) {
        top_bar_close();
        return 1;
    }
    return b == BTN_EFX;                            /* EFX: nothing under the sheet; the rest acts as always */
}

/* ---------------------------------------------------------------- touch */

static void on_menu(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && ui->current != SCR_MENU)
        ui_go(SCR_MENU);
}

static void on_mode(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind == GESTURE_TAP)
        pop_open();
}

static void on_back(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind == GESTURE_TAP)
        ui_press(BTN_EXIT);
}

static void on_save(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind == GESTURE_TAP)
        ui_open_save();                     /* from the tuner too, which keeps the SAVE button for itself */
}

/* BPM / VOL: tempo and volume on the chain screen (from the other tabs too); again = back to the block */
static void on_boost(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    rig_set_boost(ui->rig, !ui->rig->preset.boost);
    ui_toast(T(ui->rig->preset.boost ? MSG_PRESET_BOOST_ON : MSG_PRESET_BOOST_OFF));
    ui_changed();
}

static void on_tempo(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (ui->current != SCR_CHAIN) {
        ui->tempo_request = 2;                      /* open */
        ui_tab(SCR_CHAIN);
    } else {
        ui->tempo_request = 1;                      /* toggle */
    }
    ui->rev++;
}

/* swipe the preset sideways = next / previous preset, tap = the presets list */
static void on_preset(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        ui_go(SCR_PRESETS);
        return;
    }
    int d = gesture_swipe_x(g);
    if (d)
        ui_load_preset(ui->rig->index - d);         /* finger to the left = next */
}

/* the scene: tap = the scene menu, swipe sideways = next / previous scene (edits go to it) */
static void on_scene(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        sp_open();
        return;
    }
    int d = gesture_swipe_x(g);
    if (d) {
        ui->rig->scene_chosen = 1;
        footswitch_scene(ui, ((rig_scene_active(ui->rig) - d) % SCENE_COUNT + SCENE_COUNT) % SCENE_COUNT);
    }
}

static void on_view(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && s.view_fn) {
        s.view_fn();
        ui->rev++;
    }
}

static void on_tab(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && s.tab_fn) {
        s.tab_fn(g->tag);
        ui->rev++;
    }
}

static void on_switch(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && s.sw_fn) {
        s.sw_fn();
        ui->rev++;
    }
}

static void on_number(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && s.nums_fn) {
        s.nums_fn(g->tag);
        ui->rev++;
    }
}

static void on_word(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && s.words_fn) {
        s.words_fn(g->tag);
        ui->rev++;
    }
}

static void on_pill(struct ui_ctx *ui, const struct gesture *g)
{
    if ((g->kind == GESTURE_TAP || g->kind == GESTURE_LONG) && s.pill_fn) {
        s.pill_fn(g->tag, g->kind == GESTURE_LONG);
        ui->rev++;
    }
}

/* ---------------------------------------------------------------- creating */

/* the view button's two drawings, 18 x 14: a list (a mark and a line, three times) and cards (two rows of three) */
static lv_obj_t *view_icon(lv_obj_t *parent, int list)
{
    lv_obj_t *o = theme_box(parent, 0, 0, 18, 14, C_BG);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_center(o);
    for (int r = 0; r < (list ? 3 : 2); r++) {
        if (list) {
            theme_box(o, 0, r * 6, 3, 2, C_TEXT);
            theme_box(o, 5, r * 6, 13, 2, C_TEXT);
        } else {
            for (int c = 0; c < 3; c++)
                theme_box(o, c * 7, r * 8, 5, 6, C_TEXT);
        }
    }
    return o;
}

/* a button drawn w wide at x: its hit box takes the gaps around it too, and the screen's edge when it is the first
   or the last of the row */
static void place(lv_obj_t *hit, lv_obj_t *btn, int x, int w)
{
    int left = x <= PAD ? 0 : x - GAP / 2;
    int right = x + w >= UI_W - PAD ? UI_W : x + w + GAP / 2;
    lv_obj_set_x(hit, left);                        /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_width(hit, right - left);
    lv_obj_set_x(btn, x - left);
    lv_obj_set_width(btn, w);
}

/* a drawn button of w x BTN_H at x (a circle when w is BTN_H, else a pill), inside a hit box over the whole height
   of the bar */
static lv_obj_t *button(int x, int w, lv_obj_t **hit, gesture_handler fn, int tag)
{
    *hit = theme_box(s.box, 0, 0, w, UI_TOPBAR_H, C_BG);
    lv_obj_set_style_bg_opa(*hit, LV_OPA_TRANSP, 0);
    gesture_bind(*hit, fn, tag);
    lv_obj_t *b = theme_box(*hit, 0, BTN_Y, w, BTN_H, C_SURFACE);
    lv_obj_set_style_radius(b, R_ROUND, 0);
    place(*hit, b, x, w);
    return b;
}

static void meter_create(int m, int x)
{
    const uint32_t colour[3] = { C_TUNED, C_WARN, C_CLIP };
    static const int16_t from[3] = { 0, AMBER_X, RED_X };
    lv_obj_t *track = theme_box(s.box, x, METER_Y, LEVEL_W, METER_H, C_SURFACE);
    for (int z = 0; z < 3; z++)
        s.meter[m].zone[z] = theme_box(track, from[z], 0, 0, METER_H, colour[z]);
    s.meter[m].mark = theme_box(track, 0, 0, PEAK_W, METER_H, C_TUNED);
    show(s.meter[m].mark, 0);
}

/* A theme taken while the bar stands: theme_recolour goes by value, and Dark's amber is also its accent, so the
   meters' zones (coloured once) are given theirs by name. */
void top_bar_retheme(void)
{
    const uint32_t colour[3] = { C_TUNED, C_WARN, C_CLIP };
    for (int m = 0; m < LEVELS; m++)
        for (int z = 0; z < 3; z++)
            theme_set_bg(s.meter[m].zone[z], colour[z]);
}

void top_bar_init(void)
{
    s.box = theme_box(lv_layer_top(), 0, 0, UI_W, UI_TOPBAR_H, C_BG);
    s.name_set[0] = s.title_set[0] = s.note_set[0] = 1;     /* nothing set yet */

    /* meters: IN, PRESET, OUT, the DSP load and the effects' memory along the bottom */
    meter_create(0, IN_X);
    meter_create(1, PRESET_X);
    meter_create(2, OUT_X);
    lv_obj_t *track = theme_box(s.box, DSP_X, METER_Y, DSP_W, METER_H, C_SURFACE);
    s.dsp_fill = theme_box(track, 0, 0, 0, METER_H, C_SECOND);
    track = theme_box(s.box, MEM_X, METER_Y, MEM_W, METER_H, C_SURFACE);
    s.mem_fill = theme_box(track, 0, 0, 0, METER_H, C_MEM);

    /* main screens: ≡, the mode (its icon and name), the preset (no shape of its own), BPM / Vol, the scene, SAVE */
    lv_obj_t *menu = button(PAD, ICON_W, &s.menu_hit, on_menu, 0);
    lv_obj_center(theme_icon(menu, &icon_menu, C_PRIMARY));
    s.mode = button(MODE_X, 80, &s.mode_hit, on_mode, 0);
    s.mode_icon = theme_icon(s.mode, &icon_mode_preset, C_ACCENT);
    lv_obj_align(s.mode_icon, LV_ALIGN_LEFT_MID, MODE_PAD, 0);
    s.mode_name = theme_label(s.mode, &font_label_14, C_PRIMARY, 0);
    lv_obj_align(s.mode_name, LV_ALIGN_LEFT_MID, MODE_PAD + 20 + 4, 0);
    s.preset = button(MODE_X + 80 + GAP, 100, &s.preset_hit, on_preset, 0);
    lv_obj_set_style_bg_opa(s.preset, LV_OPA_TRANSP, 0);
    s.number = theme_label(s.preset, &font_body_16, C_ACCENT, 0);
    lv_obj_align(s.number, LV_ALIGN_LEFT_MID, 4, 0);
    s.name = theme_label(s.preset, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.name, LV_SIZE_CONTENT);        /* refresh_preset: its own width, or the room there is */
    s.tempo = button(SAVE_X - GAP - 100, 100, &s.tempo_hit, on_tempo, 0);
    s.bpm = theme_label(s.tempo, &font_label_14, C_PRIMARY, 0);
    lv_obj_align(s.bpm, LV_ALIGN_LEFT_MID, BPM_X, 0);
    s.vol = theme_label(s.tempo, &font_label_14, C_PRIMARY, 0);
    s.bpm_icon = theme_icon(s.tempo, &icon_note, C_SECOND);
    lv_obj_align(s.bpm_icon, LV_ALIGN_LEFT_MID, PILL_PAD, 0);
    s.vol_icon = theme_icon(s.tempo, icons_15[ICON_VOL], C_SECOND);
    lv_obj_align(s.vol_icon, LV_ALIGN_LEFT_MID, 0, 0);          /* their x: refresh_preset */
    lv_obj_align(s.vol, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_align(s.name, LV_ALIGN_LEFT_MID, 0, 0);
    s.boost = button(SAVE_X, ICON_W, &s.boost_hit, on_boost, 0);
    s.boost_icon = theme_icon(s.boost, &icon_bolt, C_SECOND);
    lv_obj_align(s.boost_icon, LV_ALIGN_LEFT_MID, BOLT_PAD, 0);
    s.boost_temp = theme_label(s.boost, &font_label_14, C_ACCENT, 0);
    lv_obj_align(s.boost_temp, LV_ALIGN_LEFT_MID, BOLT_PAD + 14 + 3, 0);
    s.scene = button(SAVE_X, SCENE_W, &s.scene_hit, on_scene, 0);
    s.scene_text = theme_label(s.scene, &font_body_16, C_SECOND, 0);
    lv_obj_center(s.scene_text);
    s.save = button(SAVE_X, ICON_W, &s.save_hit, on_save, 0);
    s.save_icon = theme_icon(s.save, &icon_save_20, C_SECOND);
    lv_obj_center(s.save_icon);
    s.save_dot = theme_box(s.save, ICON_W - 9, 2, 7, 7, C_ACCENT);     /* unsaved changes */
    lv_obj_set_style_radius(s.save_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s.save_dot, 1, 0);
    lv_obj_set_style_border_color(s.save_dot, rgb(C_BG), 0);

    /* other screens: ‹ and the title */
    lv_obj_t *back = button(PAD, ICON_W, &s.back_hit, on_back, 0);
    lv_obj_set_width(s.back_hit, BACK_HIT);
    lv_obj_center(theme_icon(back, &icon_back_18, C_PRIMARY));
    s.title = theme_label(s.box, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.title, UI_W - PAD - TITLE_X);  /* title_fit: up to what stands at its right */
    lv_obj_set_pos(s.title, TITLE_X, TITLE_Y);
    s.note = theme_label(s.box, &font_label_14, C_SECOND, 0);  /* top_bar_sub_note: a line under the title */
    theme_one_line(s.note, UI_W - PAD - TITLE_X);
    lv_obj_set_pos(s.note, TITLE_X, NOTE_Y);
    show(s.note, 0);
    s.view = button(SAVE_X, ICON_W, &s.view_hit, on_view, 0);
    s.view_list = view_icon(s.view, 1);
    s.view_cards = view_icon(s.view, 0);
    show(s.view_hit, 0);
    /* a screen's footswitch modes, right of the title (before the view button) */
    for (int m = 0; m < 3; m++) {
        int x = SAVE_X - (3 - m) * (TAB_W + GAP);
        s.tab[m] = button(x, TAB_W, &s.tab_hit[m], on_tab, m);
        s.tab_icon[m] = theme_icon(s.tab[m], mode_icon(m), C_SECOND);
        lv_obj_align(s.tab_icon[m], LV_ALIGN_LEFT_MID, MODE_PAD, 0);
        s.tab_name[m] = theme_label(s.tab[m], &font_label_14, C_SECOND, 0);
        lv_obj_align(s.tab_name[m], LV_ALIGN_LEFT_MID, MODE_PAD + 20 + 4, 0);   /* its text: top_bar_modes */
        show(s.tab_hit[m], 0);
    }
    /* a screen's numbered items, at the right end */
    segs_create(&s.nums, s.box, BTN_Y, BTN_H, &font_body_16, on_number);
    /* a screen's switch, at the right end: its name, then On / Off */
    s.sw = button(SAVE_X, ICON_W, &s.sw_hit, on_switch, 0);
    s.sw_label = theme_label(s.sw, &font_label_14, C_SECOND, 0);
    lv_obj_align(s.sw_label, LV_ALIGN_LEFT_MID, PILL_PAD, 0);
    s.sw_value = theme_label(s.sw, &font_label_14, C_PRIMARY, 0);
    lv_obj_align(s.sw_value, LV_ALIGN_LEFT_MID, 0, 0);          /* its x: top_bar_switch */
    show(s.sw_hit, 0);
    /* a screen's row of words and its pills, at the right end; the first pill takes a hold (its bar inside it) */
    segs_create(&s.words, s.box, WORDS_Y, WORDS_H, &font_label_14, on_word);
    for (int i = 0; i < PILLS_MAX; i++) {
        s.pill_hit[i] = theme_box(s.box, 0, 0, ICON_W, UI_TOPBAR_H, C_BG);
        lv_obj_set_style_bg_opa(s.pill_hit[i], LV_OPA_TRANSP, 0);
        s.pill[i] = theme_box(s.pill_hit[i], 0, PILL_Y, ICON_W, PILL_H, C_SURFACE);
        lv_obj_set_style_radius(s.pill[i], R_ROUND, 0);
        s.pill_icon[i] = theme_icon(s.pill[i], &icon_power, C_SECOND);
        lv_obj_align(s.pill_icon[i], LV_ALIGN_LEFT_MID, PILL_PAD + 1, 0);
        s.pill_text[i] = theme_label(s.pill[i], &font_label_14, C_SECOND, 0);
        lv_obj_align(s.pill_text[i], LV_ALIGN_LEFT_MID, PILL_PAD + 1, 0);   /* its x: top_bar_pills */
        if (i == 0) {
            s.pill_track = theme_box(s.pill[i], R_ROUND, PILL_H - 3, 0, 2, C_BG);
            lv_obj_set_style_bg_opa(s.pill_track, LV_OPA_TRANSP, 0);
            gesture_bind_hold(s.pill_hit[i], on_pill, i, s.pill_track);
        } else {
            gesture_bind(s.pill_hit[i], on_pill, i);
        }
        show(s.pill_hit[i], 0);
    }

    /* a screen's state at the right end: a dot and a few words, no button */
    s.status = theme_box(s.box, 0, BTN_Y, 1, BTN_H, C_BG);
    lv_obj_set_style_bg_opa(s.status, LV_OPA_TRANSP, 0);
    s.status_dot = theme_box(s.status, 0, (BTN_H - STATUS_DOT) / 2, STATUS_DOT, STATUS_DOT, C_SECOND);
    lv_obj_set_style_radius(s.status_dot, LV_RADIUS_CIRCLE, 0);
    s.status_text = theme_label(s.status, &font_label_14, C_SECOND, 0);
    lv_obj_align(s.status_text, LV_ALIGN_LEFT_MID, STATUS_DOT + 6, 0);
    show(s.status, 0);

    pop_create();
    sp_create();
}

/* ---------------------------------------------------------------- refreshing */

/* a text's width on one line (a label's own width, without laying it out) */
static int text_w(const char *text, const lv_font_t *font)
{
    return lv_text_get_width(text, (uint32_t)strlen(text), font, 0);
}

static void scene_place(int x);

__attribute__((minsize)) static void refresh_preset(void)
{
    const struct ui_ctx *ui = ui_context();
    const struct rig *r = ui->rig;
    char label[8], bpm[16], vol[16];
    preset_label(r->index, label);
    theme_set_text(s.number, label);
    lv_snprintf(bpm, sizeof bpm, "%d", rig_tempo(r));
    theme_set_text(s.bpm, bpm);
    lv_snprintf(vol, sizeof vol, "%d", r->preset.volume);
    theme_set_text(s.vol, vol);
    const char *name = r->preset.name[0] ? r->preset.name : T(MSG_SCREENS_EMPTY);
    set_kept(s.name, s.name_set, sizeof s.name_set, name);
    /* Positions and widths from the texts' widths; the setters leave a value that is the same alone, so a refresh
       that changes nothing redraws nothing (the alignments are set once, in top_bar_init). */
    const char *mode = T(pill_names[footswitch_mode(ui)]);
    theme_set_text(s.mode_name, mode);
    int mw = MODE_PAD + 20 + 4 + text_w(mode, &font_label_14) + PILL_PAD;     /* the mode: as wide as its name */
    place(s.mode_hit, s.mode, MODE_X, mw);
    /* the tempo and the volume, a note and a speaker before their numbers, before the scene or SAVE; amber while the
       chain screen shows them */
    int vx = BPM_X + text_w(bpm, &font_label_14) + 8;
    lv_obj_set_x(s.vol_icon, vx);
    lv_obj_set_x(s.vol, vx + 15 + 3);
    int tw = vx + 15 + 3 + text_w(vol, &font_label_14) + PILL_PAD;
    /* the CPU boost, before SAVE while its setting is on: a bolt, amber with the die's temperature while the preset
       has it; a tap turns it on / off */
    int right = SAVE_X;
    s.boost_on = ui->settings->boost && r->preset.boost;
    show(s.boost_hit, ui->settings->boost);
    show(s.boost_temp, s.boost_on);
    if (ui->settings->boost) {
        int w = ICON_W;
        if (s.boost_on) {
            char deg[16];
            s.temp_seen = sysmon_get()->seq;
            if (sysmon_get()->temp == PLAT_TEMP_NONE)
                deg[0] = 0;
            else
                lv_snprintf(deg, sizeof deg, "%d°", (sysmon_get()->temp + 5) / 10);
            theme_set_text(s.boost_temp, deg);
            w = deg[0] ? BOLT_PAD + 14 + 3 + text_w(deg, &font_label_14) + BOLT_PAD : w;
        }
        right -= GAP + w;
        place(s.boost_hit, s.boost, right, w);
        theme_set_icon(s.boost_icon, &icon_bolt, s.boost_on ? C_ACCENT : C_SECOND);
        theme_set_bg(s.boost, s.boost_on ? C_ACCENT_BG : C_SURFACE);
    }
    if (s.scene_shown) {
        right -= GAP + SCENE_W;
        scene_place(right);
    }
    int tx = right - GAP - tw;
    place(s.tempo_hit, s.tempo, tx, tw);
    theme_set_bg(s.tempo, s.tempo_lit ? C_ACCENT_BG : C_SURFACE);
    theme_set_color(s.bpm, s.tempo_lit ? C_ACCENT : C_PRIMARY);
    theme_set_color(s.vol, s.tempo_lit ? C_ACCENT : C_PRIMARY);
    /* the preset: what is left between them */
    int px = MODE_X + mw + GAP, pw = tx - GAP - px;
    place(s.preset_hit, s.preset, px, pw);
    int x = 4 + text_w(label, &font_body_16) + 6;
    int room = pw - x - 2;
    lv_obj_set_width(s.name, text_w(name, &font_body_16) <= room ? LV_SIZE_CONTENT : room > 0 ? room : 0);
    lv_obj_set_x(s.name, x);
    /* SAVE lights up while the preset has unsaved changes */
    theme_set_icon(s.save_icon, &icon_save_20, r->dirty ? C_ACCENT : C_SECOND);
    show(s.save_dot, r->dirty);
}

/* the scene button at x (its drawn left edge), "C2": amber framed while the scenes are in play (edits go there) */
static void scene_place(int x)
{
    const struct rig *r = ui_context()->rig;
    int playing = rig_scene_editing(r);
    char text[4] = { 'C', (char)('1' + rig_scene_active(r) % SCENE_COUNT), 0 };
    place(s.scene_hit, s.scene, x, SCENE_W);
    theme_set_text(s.scene_text, text);             /* (centred once, in top_bar_init) */
    theme_set_color(s.scene_text, playing ? C_ACCENT : C_SECOND);
    theme_set_bg(s.scene, playing ? C_ACCENT_BG : C_SURFACE);
    show(s.scene_hit, 1);
    if (sheet_shown(&s.sp))
        sp_refresh();
}

/* the title of the other screens: as wide as the bar leaves it, before the scene, the modes or the view button
   (the ones the screen's refresh asked for: top_bar_commit) */
static void title_fit(void)
{
    int right = UI_W - PAD;
    if (s.claimed & CLAIM_VIEW)
        right = SAVE_X;
    if (s.claimed & CLAIM_MODES)
        right = SAVE_X - 3 * (TAB_W + GAP);         /* the first mode pill's left edge */
    if ((s.claimed & CLAIM_SCENE) && right > UI_W - PAD - SCENE_W)
        right = UI_W - PAD - SCENE_W;
    if ((s.claimed & CLAIM_NUMBERS) && right > s.nums_x)
        right = s.nums_x;
    if ((s.claimed & CLAIM_SWITCH) && right > s.sw_x)
        right = s.sw_x;
    if ((s.claimed & CLAIM_WORDS) && right > s.words_x)
        right = s.words_x;
    if ((s.claimed & CLAIM_PILLS) && right > s.pills_x)
        right = s.pills_x;
    if ((s.claimed & CLAIM_STATUS) && right > s.status_x)
        right = s.status_x;
    lv_obj_set_width(s.title, right - GAP - TITLE_X);
    lv_obj_set_width(s.note, right - GAP - TITLE_X);
}

void top_bar_scene(void)
{
    scene_place(UI_W - PAD - SCENE_W);
    s.claimed |= CLAIM_SCENE;
}

/* After the screen's refresh, before drawing. The other screens' bar: top_bar_sub_note forgets the scene, the view
   button, the modes and the numbers, and the refresh asks again for the ones it shows (top_bar_scene, _view, _modes,
   _numbers); only here do the others go and the title take its width, so a refresh that asks for the same ones
   redraws nothing. Kept out of the main loop's ITCM code (not inlined there). */
SDRAM_FUNC void top_bar_commit(void)
{
    if (!s.claiming)
        return;
    show(s.scene_hit, (s.claimed & CLAIM_SCENE) != 0);
    show(s.view_hit, (s.claimed & CLAIM_VIEW) != 0);
    for (int m = 0; m < 3; m++)
        show(s.tab_hit[m], (s.claimed & CLAIM_MODES) != 0);
    segs_show(&s.nums, (s.claimed & CLAIM_NUMBERS) != 0);
    show(s.sw_hit, (s.claimed & CLAIM_SWITCH) != 0);
    segs_show(&s.words, (s.claimed & CLAIM_WORDS) != 0);
    if (!(s.claimed & CLAIM_PILLS))
        for (int i = 0; i < PILLS_MAX; i++)
            show(s.pill_hit[i], 0);
    show(s.status, (s.claimed & CLAIM_STATUS) != 0);
    title_fit();
}

void top_bar_tabs(enum screen_id active)
{
    s.claiming = 0;                                 /* the main screens' bar: set here, as it is */
    show(s.back_hit, 0);
    show(s.title, 0);
    show(s.note, 0);
    show(s.view_hit, 0);
    for (int m = 0; m < 3; m++)
        show(s.tab_hit[m], 0);
    segs_show(&s.nums, 0);
    show(s.sw_hit, 0);
    segs_show(&s.words, 0);
    for (int i = 0; i < PILLS_MAX; i++)
        show(s.pill_hit[i], 0);
    show(s.status, 0);
    show(s.menu_hit, 1);
    show(s.mode_hit, 1);
    show(s.preset_hit, 1);
    show(s.tempo_hit, 1);
    show(s.save_hit, 1);
    if (active != SCR_CHAIN)
        s.tempo_lit = 0;                            /* the chain screen sets it after this (top_bar_tempo) */
    /* the scene: always on the chain tab (where scenes are edited), on the others while they are in play; not on
       CENAS, which is the scenes */
    s.scene_shown = active == SCR_CHAIN || (active != SCR_SCENE && rig_scene_editing(ui_context()->rig));
    if (!s.scene_shown)                             /* shown: refresh_preset places it */
        show(s.scene_hit, 0);
    /* the footswitch mode: its icon, and its name in refresh_preset (the language may have changed) */
    theme_set_icon(s.mode_icon, mode_icon(footswitch_mode(ui_context())), C_ACCENT);
    refresh_preset();
    if (sheet_shown(&s.pop))
        pop_refresh();
}

void top_bar_tempo(int lit)
{
    if (s.tempo_lit != lit) {
        s.tempo_lit = lit;
        refresh_preset();
    }
}

void top_bar_sub(const char *title)
{
    top_bar_sub_note(title, 0);
}

void top_bar_sub_note(const char *title, const char *note)
{
    top_bar_sub_note_col(title, note, C_SECOND);
}

void top_bar_sub_note_col(const char *title, const char *note, uint32_t col)
{
    int has_note = note && note[0];
    theme_set_color(s.note, col);
    show(s.menu_hit, 0);
    show(s.mode_hit, 0);
    show(s.preset_hit, 0);
    show(s.tempo_hit, 0);
    show(s.save_hit, 0);
    s.boost_on = 0;
    show(s.boost_hit, 0);
    s.claiming = 1;                                 /* the scene, the view button, the modes: top_bar_commit */
    s.claimed = 0;
    s.right = UI_W - PAD;
    show(s.back_hit, 1);
    show(s.title, 1);
    set_kept(s.title, s.title_set, sizeof s.title_set, title);
    /* the second line, and the title up over it: changed only when they differ (no redraw on a plain refresh) */
    if (has_note)
        set_kept(s.note, s.note_set, sizeof s.note_set, note);
    show(s.note, has_note);
    int y = has_note ? TITLE_NOTE_Y : TITLE_Y;
    if (lv_obj_get_style_y(s.title, 0) != y)
        lv_obj_set_y(s.title, y);
}

void top_bar_view(int list, void (*fn)(void))
{
    s.view_fn = fn;
    show(s.view_list, !list);                       /* the button shows the other view */
    show(s.view_cards, list);
    show(s.view_hit, 1);
    s.claimed |= CLAIM_VIEW;
}

void top_bar_modes(int shown, void (*fn)(int mode))
{
    int live = footswitch_mode(ui_context());
    s.tab_fn = fn;
    for (int m = 0; m < 3; m++) {
        int on = m == shown;
        theme_set_text(s.tab_name[m], T(pill_names[m]));
        theme_set_icon(s.tab_icon[m], mode_icon(m), m == live ? C_ACCENT : on ? C_PRIMARY : C_QUIET);
        theme_set_color(s.tab_name[m], on ? C_PRIMARY : C_SECOND);
        theme_set_bg(s.tab[m], on ? C_PICKED : C_SURFACE);
        show(s.tab_hit[m], 1);
    }
    s.claimed |= CLAIM_MODES;
}

void top_bar_numbers(int n, int shown, unsigned quiet, void (*fn)(int i))
{
    static const char *const digits[NUMS_MAX] = { "1", "2", "3", "4" };
    n = n > NUMS_MAX ? NUMS_MAX : n;
    s.nums_fn = fn;
    s.nums_x = segs_lay(&s.nums, digits, n, 1u << shown, quiet, UI_W - PAD, NUM_PAD);
    segs_show(&s.nums, 1);
    s.claimed |= CLAIM_NUMBERS;
}

void top_bar_switch(const char *label, const char *value, int on, void (*fn)(void))
{
    int lw = text_w(label, &font_label_14), w = PILL_PAD + lw + 6 + text_w(value, &font_label_14) + PILL_PAD;
    s.sw_fn = fn;
    s.sw_x = UI_W - PAD - w;
    place(s.sw_hit, s.sw, s.sw_x, w);
    theme_set_text(s.sw_label, label);
    theme_set_text(s.sw_value, value);
    lv_obj_set_x(s.sw_value, PILL_PAD + lw + 6);    /* (LVGL leaves a value that is the same alone) */
    theme_set_color(s.sw_value, on ? C_ACCENT : C_PRIMARY);
    theme_set_bg(s.sw, on ? C_ACCENT_BG : C_SURFACE);
    show(s.sw_hit, 1);
    s.claimed |= CLAIM_SWITCH;
}

void top_bar_segments(const char *const *texts, int n, int shown, void (*fn)(int i))
{
    n = n > SEGS_MAX ? SEGS_MAX : n;
    s.words_fn = fn;
    s.words_x = segs_lay(&s.words, texts, n, 1u << shown, 0, s.right, WORD_PAD);
    s.right = s.words_x - GAP;
    segs_show(&s.words, 1);
    s.claimed |= CLAIM_WORDS;
}

int top_bar_segments_width(const char *const *texts, int n)
{
    return segs_width(&s.words, texts, n > SEGS_MAX ? SEGS_MAX : n, WORD_PAD);
}

void top_bar_pills(const struct top_pill *p, int n, void (*fn)(int i, int held))
{
    const uint32_t bg[3] = { C_SURFACE, C_SURFACE, C_ACCENT }, fg[3] = { C_SECOND, C_PRIMARY, C_BG };
    n = n > PILLS_MAX ? PILLS_MAX : n;
    s.pill_fn = fn;
    int x = s.right;
    for (int i = n - 1; i >= 0; i--) {
        /* a pill with an icon has its name in 16 px, a pill of words in 14 */
        const lv_font_t *f = p[i].icon ? &font_body_16 : &font_label_14;
        int look = p[i].look < 0 ? 0 : p[i].look > 2 ? 2 : p[i].look, in = p[i].icon ? PILL_ICON + 6 : 0;
        int w = PILL_PAD + 1 + in + text_w(p[i].text, f) + PILL_PAD + 1;
        x -= w;
        place(s.pill_hit[i], s.pill[i], x, w);
        x -= GAP;
        if (lv_obj_get_style_text_font(s.pill_text[i], 0) != f)
            lv_obj_set_style_text_font(s.pill_text[i], f, 0);
        theme_set_text(s.pill_text[i], p[i].text);
        lv_obj_set_x(s.pill_text[i], PILL_PAD + 1 + in);
        theme_set_color(s.pill_text[i], fg[look]);
        theme_set_bg(s.pill[i], bg[look]);
        show(s.pill_icon[i], p[i].icon != 0);
        if (p[i].icon)
            theme_set_icon(s.pill_icon[i], p[i].icon, fg[look]);
        if (i == 0)
            lv_obj_set_width(s.pill_track, w - 2 * R_ROUND);
        show(s.pill_hit[i], 1);
    }
    for (int i = n; i < PILLS_MAX; i++)
        show(s.pill_hit[i], 0);
    s.pills_x = x + GAP;
    s.right = x;
    s.claimed |= CLAIM_PILLS;
}

static int status_w(const char *text, uint32_t dot)
{
    return (dot ? STATUS_DOT + 6 : 0) + text_w(text, &font_label_14);
}

/* the width of a kept text (set_kept): a text too long for the copy counts as the whole bar */
static int kept_w(const char *kept, const lv_font_t *f)
{
    return kept[0] == 1 && !kept[1] ? UI_W : text_w(kept, f);
}

void top_bar_status_or(const char *text, const char *shorter, uint32_t dot, int keep)
{
    int left = TITLE_X + kept_w(s.title_set, &font_body_16);
    if (!lv_obj_has_flag(s.note, LV_OBJ_FLAG_HIDDEN)) {
        int n = TITLE_X + kept_w(s.note_set, &font_label_14);
        left = n > left ? n : left;
    }
    if (shorter && status_w(text, dot) > s.right - keep - GAP - left)
        text = shorter;
    top_bar_status(text, dot);
}

void top_bar_status(const char *text, uint32_t dot)
{
    int w = status_w(text, dot);
    s.status_x = s.right - w;
    s.right = s.status_x - GAP;
    lv_obj_set_x(s.status, s.status_x);                /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_width(s.status, w);
    show(s.status_dot, dot != 0);
    if (dot)
        theme_set_bg(s.status_dot, dot);
    lv_obj_set_x(s.status_text, dot ? STATUS_DOT + 6 : 0);
    theme_set_text(s.status_text, text);
    show(s.status, 1);
    s.claimed |= CLAIM_STATUS;
}

/* 0..1 on the meter's dB scale */
float top_bar_meter_pos(float peak)
{
    if (peak <= 0)
        return 0;
    float db = 6.0206f * pitch_log2(peak);
    float p = (db + FLOOR_DB) / FLOOR_DB;
    return p < 0 ? 0 : p > 1 ? 1 : p;
}

/* the DSP load in %: the slowest block against the block period */
int top_bar_dsp_percent(float block_ms)
{
    int p = (int)(block_ms * 100.0f * 44100.0f / (1000.0f * AUDIO_FRAMES) + 0.5f);
    return p > 100 ? 100 : p;
}

/* a bar's fill: `p` % of `full` px, amber from 75 %, red from 90 % (the design's) */
static void bar_set(lv_obj_t *fill, int full, int p, uint32_t base)
{
    p = p < 0 ? 0 : p > 100 ? 100 : p;
    int w = full * p / 100;
    if (lv_obj_get_width(fill) != w)
        lv_obj_set_width(fill, w);
    theme_set_bg(fill, p >= 90 ? C_CLIP : p >= 75 ? C_ACCENT : base);
}

void top_bar_meters(float in, float preset, float out, float block_ms, int mem_percent)
{
    if (s.boost_on && sysmon_get()->seq != s.temp_seen)
        refresh_preset();                           /* the temperature moved */
    float v[LEVELS] = { top_bar_meter_pos(in), top_bar_meter_pos(preset), top_bar_meter_pos(out) };
    for (int m = 0; m < LEVELS; m++) {
        float fall = s.level[m] * FALL;
        s.level[m] = v[m] > fall ? v[m] : fall;
        s.peak[m] = s.level[m] > s.peak[m] - PEAK_FALL ? s.level[m] : s.peak[m] - PEAK_FALL;
        /* what is lit, cut at the colour zones' ends; the peak's mark in its zone's colour while it is ahead */
        static const int16_t end[3] = { AMBER_X, RED_X, LEVEL_W };
        const uint32_t colour[3] = { C_TUNED, C_WARN, C_CLIP };
        const struct level *l = &s.meter[m];
        int lit = (int)(s.level[m] * LEVEL_W + 0.5f), pk = (int)(s.peak[m] * LEVEL_W + 0.5f) - PEAK_W;
        for (int z = 0, from = 0; z < 3; from = end[z++]) {
            int w = lit > end[z] ? end[z] - from : lit > from ? lit - from : 0;
            lv_obj_set_width(l->zone[z], w);        /* (LVGL leaves a value that is the same alone) */
        }
        int ahead = pk > lit;
        if (ahead != !lv_obj_has_flag(l->mark, LV_OBJ_FLAG_HIDDEN))
            show(l->mark, ahead);
        if (ahead) {
            lv_obj_set_x(l->mark, pk);
            theme_set_bg(l->mark, colour[pk + PEAK_W > RED_X ? 2 : pk + PEAK_W > AMBER_X ? 1 : 0]);
        }
    }

    /* DSP falls back slowly; MEM as it is (it changes with the preset only) */
    float pct = (float)top_bar_dsp_percent(block_ms);
    float fall = s.dsp * DSP_FALL;
    s.dsp = pct > fall ? pct : fall;
    bar_set(s.dsp_fill, DSP_W, (int)(s.dsp + 0.5f), C_SECOND);
    bar_set(s.mem_fill, MEM_W, mem_percent, C_MEM);
}
