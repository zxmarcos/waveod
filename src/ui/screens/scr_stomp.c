/*
 * 02 Stomp (tab STOMP): what each footswitch does in stomp mode, as cards laid like the footswitches on the pedal,
 * in one of three views (GLOBAL › DISPLAY › STOMP SCREEN):
 *
 *   CARDS  A-D along the bottom (usually CTRL 1-4, each switching its member blocks: the first one's name and how
 *          many more, whether it is on, what holding the key does), BANK - and BANK + above C and D, the preset's
 *          number and name in the corner over A and B, and between the rows what the pairs A + B, B + C and C + D do.
 *   CARDS + BADGES  the same under the chain's blocks as the PRESET tab's tiles on one line (lit while on), the
 *          cards a little lower.
 *   CHAIN  the chain as the CHAIN tab's grid on top (its rows, the split and merge diamonds, each row's ends, every
 *          block as its tag over its effect's name, lit in its colour while on); A and B below it, C and D cut in
 *          two like the pedal's footswitches: BANK - and BANK + in their top halves; between the grid and the keys
 *          what the pairs do. The grid only shows. Every key says what holding it does (C, D, BANK - / + in two
 *          lines).
 *
 * Controls: footswitches (ui/footswitch.c), MENU press or EFX = chain tab, CTRL = the
 * footswitches and pedals (scr_control_map.c), knobs 1-3 = quick knobs (same as the home screen).
 * Touch: a card is its footswitch: tap = step on it, hold = its detail (a bar fills along its bottom): the block's
 * edit screen, or the key's links (CONTROLES) when it has no block. The pairs only show (no touch: a stray finger on
 * them would start the tuner or the looper). The badges as on the PRESET tab: tap a tile = edit that block, hold it
 * = on/off.
 */
#include "model/control.h"
#include "model/settings.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/chain_map.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/strip.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define PAIRS      3                        /* A + B, B + C, C + D (BANK - + BANK + has no room here) */
#define PAIR_COL   ((UI_W - 2 * UI_GUTTER - 7 * FS_COL_GAP) / 8)
#define PAIR_W     (2 * PAIR_COL + FS_COL_GAP)
#define PAIR_PAD   8
#define PAIR_GAP   5                        /* between "A + B" and what it does */

/* CARDS + BADGES: the tiles under the bar, then the cards' grid in what is left */
#define B_STRIP_Y  (UI_TOPBAR_H + 5)
#define B_STRIP_H  24
#define B_HEAD_Y   (B_STRIP_Y + B_STRIP_H + 5)
#define B_HEAD_H   44
#define B_PAIRS_Y  (B_HEAD_Y + B_HEAD_H + FS_ROW_GAP)
#define B_PAIRS_H  20
#define B_KEYS_Y   (B_PAIRS_Y + B_PAIRS_H + FS_ROW_GAP)
#define B_KEYS_H   (UI_H - 8 - B_KEYS_Y)

/* the chain view: the grid, the pairs' line, then the keys (C / D in halves under BANK - / +), tight for the halves'
   room */
#define P_MAP_Y    (UI_TOPBAR_H + 1)
#define P_PAIRS_Y  (P_MAP_Y + CHAIN_MAP_H)
#define P_PAIRS_H  16
#define P_KEYS_Y   (P_PAIRS_Y + P_PAIRS_H + 3)

enum { V_CARDS, V_BADGES, V_CHAIN };     /* settings.stomp_view */

struct pair {
    lv_obj_t *box, *keys, *name;
};

static struct {
    int view;                               /* the view built: settings.stomp_view */
    lv_obj_t *root;
    struct fs_card cards[STOMP_COUNT];      /* A-D, BANK -, BANK + (the views without BANK leave theirs unmade) */
    /* the cards views */
    struct fs_corner corner;
    struct pair pairs[PAIRS];
    struct strip strip;                     /* CARDS + BADGES: the chain on one line */
    /* the chain view */
    struct chain_map map;
} s SDRAM_BSS;

static const char *const keys[4] = { "A", "B", "C", "D" };

/* a card is its footswitch: tap = step on it, hold = its detail (the block's edit screen, else the key's links) */
static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    int slot = ui->assign.stomp[g->tag].slot;
    if (g->kind == GESTURE_TAP) {
        footswitch_press(ui, g->tag);
        ui_changed();
    } else if (g->kind == GESTURE_LONG) {
        if (slot >= 0 && rig_slot_used(ui->rig, slot))
            for (int pos = 0; pos < ui->rig->preset.count; pos++)
                if (ui->rig->preset.order[pos] == slot) {
                    ui_edit(pos);
                    return;
                }
        ui_controls(g->tag, CM_STOMP, -1);
    }
}

static void card(int i, int form, int parts, int x, int y, int w, int h)
{
    struct fs_card *c = &s.cards[i];
    fs_card_create(c, s.root, form, parts | FS_TAG | FS_DOT | FS_HOLD, i < 4 ? keys[i] : ui_key_name(i), x, y, w, h);
    gesture_bind_hold(c->box, on_card, i, c->track);
}

/* ---------------------------------------------------------------- the cards */

static void create_pairs(int pairs_y, int pairs_h);

/* the corner, BANK - / + and A-D on the cards' grid from head_y; the pairs between them */
static void create_cards(int head_y, int head_h, int pairs_y, int pairs_h, int keys_y, int keys_h)
{
    fs_corner_create(&s.corner, s.root, UI_GUTTER + 2, head_y, 2 * FS_COL_W + FS_COL_GAP - 2, head_h);
    for (int i = 0; i < STOMP_COUNT; i++) {
        if (i < 4)
            card(i, FS_CARD, FS_SUB | FS_FOOT, FS_COL_X(i), keys_y, FS_COL_W, keys_h);
        else
            card(i, FS_BANK, 0, FS_COL_X(i - 2), head_y, FS_COL_W, head_h);
    }
    create_pairs(pairs_y, pairs_h);
}

/* what A + B, B + C and C + D do, on a line pairs_h high from pairs_y */
static void create_pairs(int pairs_y, int pairs_h)
{
    for (int i = 0; i < PAIRS; i++) {
        struct pair *p = &s.pairs[i];
        /* text on the ground, no pill: it shows, it is not pressed */
        p->box = theme_box(s.root, UI_GUTTER + (1 + 2 * i) * (PAIR_COL + FS_COL_GAP), pairs_y, PAIR_W, pairs_h, C_BG);
        p->keys = theme_label(p->box, &font_label_14, C_SECOND, 0);
        lv_label_set_text_static(p->keys, ui_key_name(CK_COMBO + i));
        p->name = theme_label(p->box, &font_label_14, C_PRIMARY, 0);
        theme_one_line(p->name, 1);
        int y = (pairs_h - lv_font_get_line_height(&font_label_14)) / 2 - 1;
        lv_obj_set_y(p->keys, y);
        lv_obj_set_y(p->name, y);
    }
}

/* what pair i does; one that does nothing: its keys only, quiet */
static void refresh_pair(struct ui_ctx *ui, int i)
{
    struct pair *p = &s.pairs[i];
    char text[40];
    int empty = fs_key_text(ui, CK_COMBO + i, CM_STOMP, 0, text, sizeof text).kind == FSK_NOTHING;
    theme_set_color(p->keys, empty ? C_QUIET : C_SECOND);
    theme_set_text(p->name, empty ? "" : text);
    /* "A + B  Tuner" in the middle of its two columns, the name cut short when it is too long */
    const char *keys = lv_label_get_text(p->keys);
    int kw = lv_text_get_width(keys, (uint32_t)strlen(keys), &font_label_14, 0);
    int nw = empty ? 0 : lv_text_get_width(text, (uint32_t)strlen(text), &font_label_14, 0);
    int room = PAIR_W - 2 * PAIR_PAD - kw - PAIR_GAP;
    nw = nw > room ? room : nw;
    int x = (PAIR_W - kw - (nw ? PAIR_GAP + nw : 0)) / 2;
    lv_obj_set_x(p->keys, x);
    lv_obj_set_x(p->name, x + kw + PAIR_GAP);
    lv_obj_set_width(p->name, nw > 0 ? nw : 1);
}

/* ---------------------------------------------------------------- the chain view */

/* the chain on top, the pairs' line under it; A and B below, C and D in halves under BANK - / + (like the pedal's
   footswitches) */
static void create_chain(void)
{
    int keys_y = P_KEYS_Y, key_h = UI_H - 8 - keys_y, half_h = (key_h - FS_ROW_GAP) / 2;
    chain_map_create(&s.map, s.root, P_MAP_Y, CHAIN_MAP_NAMED);
    create_pairs(P_PAIRS_Y, P_PAIRS_H);
    for (int i = 0; i < 2; i++)
        card(i, FS_CARD, FS_SUB | FS_FOOT, FS_COL_X(i), keys_y, FS_COL_W, key_h);
    for (int i = 2; i < 4; i++)
        card(i, FS_HALF, FS_FOOT, FS_COL_X(i), keys_y + half_h + FS_ROW_GAP, FS_COL_W, half_h);
    for (int i = 4; i < STOMP_COUNT; i++)
        card(i, FS_BANK, FS_FOOT, FS_COL_X(i - 2), keys_y, FS_COL_W, half_h);
}

/* ---------------------------------------------------------------- the screen */

static void build(struct ui_ctx *ui, lv_obj_t *root)
{
    memset(&s, 0, sizeof s);
    s.root = root;
    s.view = ui->settings->stomp_view < SETTINGS_STOMP_VIEWS ? ui->settings->stomp_view : V_CARDS;
    if (s.view == V_CARDS) {
        create_cards(FS_HEAD_Y, FS_HEAD_H, FS_STRIP_Y, FS_STRIP_H, FS_KEYS_Y, FS_KEYS_H);
    } else if (s.view == V_BADGES) {
        strip_create(&s.strip, root, B_STRIP_Y, B_STRIP_H);
        create_cards(B_HEAD_Y, B_HEAD_H, B_PAIRS_Y, B_PAIRS_H, B_KEYS_Y, B_KEYS_H);
    } else {
        create_chain();
    }
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    build(ui, root);
}

static void refresh(struct ui_ctx *ui)
{
    if (ui->settings->stomp_view != s.view) {   /* the view changed (GLOBAL, the editor): built again */
        lv_obj_clean(s.root);
        build(ui, s.root);
    }
    top_bar_tabs(SCR_STOMP);
    if (s.view == V_BADGES)                 /* one line in chain order: the home's lanes would take the cards' room */
        strip_refresh(&s.strip, ui, B_STRIP_H);
    if (s.view <= V_BADGES)
        fs_corner_set(&s.corner, ui->rig->index, ui->rig->preset.name);
    else
        chain_map_refresh(&s.map, ui);
    if (s.pairs[0].box)                     /* every view has them */
        for (int i = 0; i < PAIRS; i++)
            refresh_pair(ui, i);
    for (int i = 0; i < STOMP_COUNT; i++)           /* footswitch i is key i (A-D, BANK -, BANK +) */
        if (s.cards[i].box)
            fs_card_fill(ui, &s.cards[i], i, CM_STOMP, 0);
}

/* knobs, MENU and EFX behave as on the preset tab; EXIT stays (this is home in stomp mode) */
static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (ui_pressed(ev, BTN_CTRL)) {
        ui_go(SCR_CONTROL_MAP);
        return 1;
    }
    return screen_preset.input(ui, ev);
}

const struct screen screen_stomp = { create, 0, refresh, input };
