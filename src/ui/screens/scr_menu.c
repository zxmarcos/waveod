/*
 * MENU (≡ in the top bar): a line of meters with their names (IN, PRESET and OUT as bars, the processor's load and
 * the effects' memory in %), and the places that are not the footswitch modes as eight cards, each with a word on how
 * it is: Chain (its blocks), Tuner (the A reference), Presets (the bank), Controls, Output EQ (on or off), Settings,
 * Volumes (Settings › Input and output › Volumes) and Utilities (the looper, the drums, the capture and the latency
 * test: scr_utils.c; Controls, Settings and Volumes have none). A place chosen replaces the menu (‹ / EXIT there come
 * back to where ≡ was tapped). The top bar shows the firmware's version at its right end.
 *
 * Controls: MENU turns = a card (a white ring), MENU press = open it, EXIT = back. Touch: tap a card = open it.
 */
#include "engine/pools.h"
#include "model/globals.h"
#include "model/settings.h"
#include "ui/images/icons.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#ifndef WAVEOD_VERSION
#define WAVEOD_VERSION "dev"
#endif

#define ROW_Y     (UI_TOPBAR_H + 2)          /* the meters' line */
#define ROW_H     20
#define ROW_X     (UI_GUTTER + 2)
#define ROW_W     (UI_W - 2 * ROW_X)
#define ROW_GAP   14                         /* between the five */
#define NAME_GAP  6                          /* a name to its bar or number */
#define BAR_H     4
#define GRID_Y    (ROW_Y + ROW_H + 8)
#define GRID_GAP  8
#define CARDS     8
#define CARD_W    ((UI_W - 2 * UI_GUTTER - 3 * GRID_GAP) / 4)
#define CARD_H    ((UI_H - 8 - GRID_Y - GRID_GAP) / 2)
#define RING      2                          /* the cards' border: their ground, white under the cursor */
#define IN_X      10                         /* the cards' insides */
#define IN_Y      10
#define LH_12     14
#define LH_14     17
#define FALL      0.85f

enum { P_CHAIN, P_TUNER, P_PRESETS, P_CONTROLS, P_EQ, P_SETTINGS, P_VOLUMES, P_UTILS };
enum { LEVELS = 3 };                        /* IN, PRESET, OUT */

static const struct {
    uint16_t name;                          /* message id */
    const lv_image_dsc_t *icon;
    enum screen_id id;
    int tab;                                /* a main screen: shown as a tab (no way back) */
} items[CARDS] = {
    [P_CHAIN] = { MSG_MENU_CARD_CHAIN, &icon_m_chain, SCR_CHAIN, 1 },
    [P_TUNER] = { MSG_FSKEYS_FN_TUNER, &icon_g_tuner, SCR_TUNER, 1 },
    [P_PRESETS] = { MSG_MENU_CARD_PRESETS, &icon_g_presets, SCR_PRESETS, 0 },
    [P_CONTROLS] = { MSG_MENU_CARD_CONTROLS, &icon_g_controls, SCR_CONTROL_MAP, 0 },
    [P_EQ] = { MSG_MENU_CARD_EQ, &icon_g_eq, SCR_EQ, 0 },
    [P_SETTINGS] = { MSG_MENU_CARD_SETTINGS, &icon_m_global, SCR_SETTINGS, 0 },
    [P_VOLUMES] = { MSG_SETTINGS_VOLUMES, &icon_g_io, SCR_VOLUMES, 0 },
    [P_UTILS] = { MSG_MENU_CARD_UTILS, &icon_m_utils, SCR_UTILS, 0 },
};

static struct {
    lv_obj_t *card[CARDS], *icon[CARDS], *name[CARDS], *sub[CARDS];
    lv_obj_t *meter_name[LEVELS], *track[LEVELS], *fill[LEVELS];
    lv_obj_t *load_name[2], *load[2];        /* the processor, the memory */
    int bar_w[LEVELS];
    float level[LEVELS];
    int sel;
    uint32_t meter_at;
} s SDRAM_BSS;

static void open(struct ui_ctx *ui, int i)
{
    s.sel = i;
    ui_back();                              /* the menu goes; back from the place returns where ≡ was tapped */
    if (items[i].tab)
        ui_tab(items[i].id);
    else if (ui->current != items[i].id)
        ui_go(items[i].id);
}

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        open(ui, g->tag);
}

static lv_obj_t *bar(lv_obj_t *parent, int w, uint32_t col)
{
    lv_obj_t *o = theme_box(parent, 0, 0, w, BAR_H, col);
    lv_obj_set_style_radius(o, R_TILE, 0);
    return o;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    for (int m = 0; m < LEVELS; m++) {
        s.meter_name[m] = theme_label(root, &font_label_14, C_SECOND, 0);
        s.track[m] = bar(root, 0, C_SURFACE);
        s.fill[m] = bar(s.track[m], 0, C_TUNED);
    }
    for (int m = 0; m < 2; m++) {
        s.load_name[m] = theme_label(root, &font_label_14, C_SECOND, 0);
        s.load[m] = theme_label(root, &font_label_14, C_PRIMARY, 0);
    }
    for (int i = 0; i < CARDS; i++) {
        int x = UI_GUTTER + i % 4 * (CARD_W + GRID_GAP), y = GRID_Y + i / 4 * (CARD_H + GRID_GAP);
        lv_obj_t *c = theme_box(root, x, y, CARD_W, CARD_H, C_SURFACE);
        lv_obj_set_style_radius(c, R_CARD, 0);
        lv_obj_set_style_border_width(c, RING, 0);
        lv_obj_set_style_border_color(c, rgb(C_SURFACE), 0);
        gesture_bind(c, on_card, i);
        s.card[i] = c;
        /* children sit inside the border */
        s.icon[i] = theme_icon(c, items[i].icon, C_PRIMARY);
        lv_obj_set_pos(s.icon[i], IN_X - RING - 1, IN_Y - RING - 1);
        int sub_y = CARD_H - RING - IN_Y - LH_12;
        s.name[i] = theme_label(c, &font_value_20, C_PRIMARY, 0);        /* name_set places it */
        lv_label_set_long_mode(s.name[i], LV_LABEL_LONG_DOT);
        lv_obj_set_x(s.name[i], IN_X - RING);
        s.sub[i] = theme_label(c, &font_label_14, C_SECOND, 0);
        theme_one_line(s.sub[i], CARD_W - 2 * IN_X);
        lv_obj_set_pos(s.sub[i], IN_X - RING, sub_y);
    }
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    memset(s.level, 0, sizeof s.level);
}

static int text_w(const char *text, const lv_font_t *f)
{
    return lv_text_get_width(text, strlen(text), f, 0);
}

/* the meters' line, named as the Studio's status bar names them (the same in every language: with the five full
   names the bars are ~24 px in Portuguese, less in German and Italian): IN, PRESET and OUT as bars as wide as each
   other, then DSP and MEM in % (their numbers as wide as "100%", so nothing moves) at the right */
static void layout_meters(void)
{
    static const char *const meter[LEVELS] = { "IN", "PRESET", "OUT" }, *const load[2] = { "DSP", "MEM" };
    int num_w = text_w("100%", &font_label_14), used = (LEVELS + 1) * ROW_GAP;
    for (int m = 0; m < LEVELS; m++)
        used += text_w(meter[m], &font_label_14) + NAME_GAP;
    for (int m = 0; m < 2; m++)
        used += text_w(load[m], &font_label_14) + NAME_GAP + num_w;
    int x = ROW_X, bar_w = (ROW_W - used) / LEVELS, label_y = ROW_Y + (ROW_H - LH_12) / 2;
    for (int m = 0; m < LEVELS; m++) {
        theme_set_text(s.meter_name[m], meter[m]);
        lv_obj_set_pos(s.meter_name[m], x, label_y);
        x += text_w(meter[m], &font_label_14) + NAME_GAP;
        s.bar_w[m] = bar_w;
        lv_obj_set_pos(s.track[m], x, ROW_Y + (ROW_H - BAR_H) / 2);
        lv_obj_set_width(s.track[m], bar_w);
        x += bar_w + ROW_GAP;
    }
    for (int m = 0; m < 2; m++) {
        theme_set_text(s.load_name[m], load[m]);
        lv_obj_set_pos(s.load_name[m], x, label_y);
        x += text_w(load[m], &font_label_14) + NAME_GAP;
        lv_obj_set_pos(s.load[m], x, label_y);
        x += num_w + ROW_GAP;
    }
}

/* the cards' words: what each place holds now (also on tick) */
static void subs(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char text[32];
    int blocks = 0;
    for (int i = 0; i < ui->topo.count; i++)
        blocks += ui->topo.node[i].kind == NODE_EFFECT;
    if (blocks == 1)
        lv_snprintf(text, sizeof text, "%s", T(MSG_MENU_BLOCK_ONE));
    else if (blocks)
        lv_snprintf(text, sizeof text, T(MSG_MENU_BLOCKS), blocks);
    else
        text[0] = 0;
    theme_set_text(s.sub[P_CHAIN], text);
    lv_snprintf(text, sizeof text, T(MSG_MENU_A4), ui->settings->a4);
    theme_set_text(s.sub[P_TUNER], text);
    lv_snprintf(text, sizeof text, T(MSG_MENU_BANK_OF), r->index / 4 + 1, PRESET_COUNT / 4);
    theme_set_text(s.sub[P_PRESETS], text);
    theme_set_text(s.sub[P_EQ], T(ui->globals->eq_on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
    theme_set_text(s.sub[P_UTILS], T(MSG_MENU_UTILS_SUB));
}

/* a card's name on one line in f, its baseline over the words */
static void name_set(lv_obj_t *l, const char *text, const lv_font_t *f)
{
    int w = CARD_W - 2 * IN_X, y = CARD_H - RING - IN_Y - LH_12 - 3;
    if (lv_obj_get_style_text_font(l, 0) != f)
        lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_size(l, w, lv_font_get_line_height(f));
    lv_obj_set_y(l, y - (lv_font_get_line_height(f) - f->base_line));
    theme_set_text(l, text);
}

static void refresh(struct ui_ctx *ui)
{
    top_bar_sub(T(MSG_MENU_TITLE));
    char version[48];
    lv_snprintf(version, sizeof version, T(MSG_MENU_FIRMWARE), WAVEOD_VERSION);
    top_bar_status(version, 0);
    layout_meters();
    /* the names in one size: 20 px when all of them fit their cards, else 14 for all (then "...") */
    const lv_font_t *f = &font_value_20;
    for (int i = 0; i < CARDS; i++)
        if (text_w(T(items[i].name), &font_value_20) > CARD_W - 2 * IN_X)
            f = &font_body_16;
    for (int i = 0; i < CARDS; i++) {
        theme_set_border(s.card[i], i == s.sel ? C_PRIMARY : C_SURFACE);   /* the cursor: the ring only */
        name_set(s.name[i], T(items[i].name), f);
    }
    subs(ui);
}

/* the meters, every 50 ms like the top bar's */
static void tick(struct ui_ctx *ui)
{
    uint32_t now = lv_tick_get();
    if (now - s.meter_at < 50)
        return;
    s.meter_at = now;
    float v[LEVELS] = { top_bar_meter_pos(ui->stats.in_peak), top_bar_meter_pos(ui->stats.preset_rms),
                        top_bar_meter_pos(ui->stats.out_peak) };
    for (int m = 0; m < LEVELS; m++) {
        s.level[m] = v[m] > s.level[m] * FALL ? v[m] : s.level[m] * FALL;
        int w = (int)(s.level[m] * s.bar_w[m] + 0.5f);
        if (lv_obj_get_width(s.fill[m]) != w)
            lv_obj_set_width(s.fill[m], w);
        theme_set_bg(s.fill[m], s.level[m] >= 21.0f / 24 ? C_CLIP : s.level[m] >= 16.0f / 24 ? C_ACCENT : C_TUNED);
    }
    /* the processor's load and the memory in %: amber from 75, red from DSP_RED and MEM_RED */
    int p[2] = { top_bar_dsp_percent(ui->stats.worst_ms), pools_percent() };
    for (int i = 0; i < 2; i++) {
        char text[8];
        lv_snprintf(text, sizeof text, "%d%%", p[i]);
        theme_set_text(s.load[i], text);
        theme_set_color(s.load[i], p[i] >= (i ? MEM_RED : DSP_RED) ? C_CLIP : p[i] >= 75 ? C_ACCENT : C_PRIMARY);
    }
    subs(ui);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.sel = ((s.sel + d) % CARDS + CARDS) % CARDS;
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        open(ui, s.sel);
        return 1;
    }
    return 0;
}

const struct screen screen_menu = { create, enter, refresh, input, 0, tick };
