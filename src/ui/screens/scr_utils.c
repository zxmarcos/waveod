/*
 * MENU › Utilities: the tools that are not a footswitch mode as four cards, in the menu's style (scr_menu.c), each
 * with a word on how it is: Looper (its state), Drums (playing or not), Capture (the Clone slots in use: scr_capture.c)
 * and Latency test (its last result). A tool opened comes back here (‹ / EXIT).
 *
 * Controls: MENU turns = a card (a white ring), MENU press = open it, EXIT = back. Touch: tap a card = open it.
 */
#include "engine/drums.h"
#include "engine/latency.h"
#include "engine/looper.h"
#include "fw/catalog.h"
#include "fw/ir_store.h"
#include "model/rig.h"
#include "platform/audio.h"
#include "ui/images/icons.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define GRID_Y    (UI_TOPBAR_H + 8)
#define GRID_GAP  8
#define CARDS     4
#define CARD_W    ((UI_W - 2 * UI_GUTTER - GRID_GAP) / 2)
#define CARD_H    ((UI_H - 10 - GRID_Y - GRID_GAP) / 2)
#define RING      2
#define IN_X      12
#define IN_Y      12
#define LH_12     14

enum { U_LOOPER, U_DRUMS, U_CAPTURE, U_LATENCY };

static const struct {
    uint16_t name;
    const lv_image_dsc_t *icon;
    enum screen_id id;
} items[CARDS] = {
    [U_LOOPER] = { MSG_FSKEYS_FN_LOOPER, &icon_m_looper, SCR_LOOPER },
    [U_DRUMS] = { MSG_FSKEYS_FN_DRUM, &icon_m_drum, SCR_DRUM },
    [U_CAPTURE] = { MSG_UTILS_CAPTURE, &icon_m_capture, SCR_CAPTURE },
    [U_LATENCY] = { MSG_LATENCY_SCR_TITLE, &icon_g_latency, SCR_LATENCY },
};

static struct {
    lv_obj_t *card[CARDS], *icon[CARDS], *name[CARDS], *sub[CARDS];
    int sel;
} s SDRAM_BSS;

static void open(struct ui_ctx *ui, int i)
{
    s.sel = i;
    ui->rev++;
    ui_go(items[i].id);
}

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        open(ui, g->tag);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    for (int i = 0; i < CARDS; i++) {
        int x = UI_GUTTER + i % 2 * (CARD_W + GRID_GAP), y = GRID_Y + i / 2 * (CARD_H + GRID_GAP);
        lv_obj_t *c = theme_box(root, x, y, CARD_W, CARD_H, C_SURFACE);
        lv_obj_set_style_radius(c, R_CARD, 0);
        lv_obj_set_style_border_width(c, RING, 0);
        lv_obj_set_style_border_color(c, rgb(C_SURFACE), 0);
        gesture_bind(c, on_card, i);
        s.card[i] = c;
        s.icon[i] = theme_icon(c, items[i].icon, theme_ink(i, C_PRIMARY));
        lv_obj_set_pos(s.icon[i], IN_X - RING - 1, IN_Y - RING - 1);
        s.name[i] = theme_label(c, &font_value_20, C_PRIMARY, 0);
        lv_label_set_long_mode(s.name[i], LV_LABEL_LONG_DOT);
        lv_obj_set_size(s.name[i], CARD_W - 2 * IN_X, lv_font_get_line_height(&font_value_20));
        lv_obj_set_pos(s.name[i], IN_X - RING, CARD_H - RING - IN_Y - LH_12 - 4 - lv_font_get_line_height(&font_value_20));
        s.sub[i] = theme_label(c, &font_label_14, C_SECOND, 0);
        theme_one_line(s.sub[i], CARD_W - 2 * IN_X);
        lv_obj_set_pos(s.sub[i], IN_X - RING, CARD_H - RING - IN_Y - LH_12);
    }
}

static void subs(struct ui_ctx *ui)
{
    char text[48];
    struct looper_status st;
    looper_status(&st);
    uint16_t loop = st.armed && st.state == LOOP_EMPTY ? MSG_MENU_LOOP_ARMED
                    : st.state == LOOP_EMPTY ? MSG_MENU_LOOP_EMPTY
                    : st.state == LOOP_STOPPED ? MSG_MENU_LOOP_STOPPED
                    : st.state == LOOP_PLAY ? MSG_MENU_LOOP_PLAYING
                    : st.state == LOOP_REC ? MSG_MENU_LOOP_RECORDING
                    : st.state == LOOP_DUB ? MSG_MENU_LOOP_OVERDUB : 0;
    theme_set_text(s.sub[U_LOOPER], loop ? T(loop) : "");
    theme_set_text(s.sub[U_DRUMS], !drums_available() ? ""
                                   : T(drums_playing() ? MSG_MENU_DRUM_PLAYING : MSG_MENU_DRUM_STOPPED));
    int used = 0;
    for (int i = 0; i < IR_CLONE_SLOTS; i++)
        used += catalog_data(&ui->rig->cat, MENU_CLONE, i) != 0;
    lv_snprintf(text, sizeof text, T(MSG_UTILS_SLOTS_USED), used, IR_CLONE_SLOTS);
    theme_set_text(s.sub[U_CAPTURE], text);
    struct latency_result r;
    latency_get(&r);
    if (r.status == LAT_OK || r.status == LAT_UNSTABLE) {
        int tenths = (int)(r.mean * (10000.0f / (float)AUDIO_RATE) + 0.5f);
        lv_snprintf(text, sizeof text, "%d.%d ms", tenths / 10, tenths % 10);
    } else {
        text[0] = 0;
    }
    theme_set_text(s.sub[U_LATENCY], text);
}

static void refresh(struct ui_ctx *ui)
{
    top_bar_sub(T(MSG_UTILS_TITLE));
    for (int i = 0; i < CARDS; i++) {
        theme_set_border(s.card[i], i == s.sel ? C_PRIMARY : theme_edge(i, C_SURFACE));
        theme_set_text(s.name[i], T(items[i].name));
    }
    subs(ui);
}

static void tick(struct ui_ctx *ui)
{
    static uint32_t at;
    uint32_t now = lv_tick_get();
    if (now - at < 250)
        return;
    at = now;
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
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_utils = { create, 0, refresh, input, 0, tick };
