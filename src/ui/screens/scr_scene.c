/*
 * Scenes (tab CENAS, waveod's; footswitch scene mode), in one of three views (GLOBAL › DISPLAY › SCENE SCREEN):
 *
 *   CARDS  the preset's number and name in the corner over A and B, BANK - and BANK + above C and D (what they do
 *          in scene mode: factory, the previous / next bank, on the BANK screen while BANK SELECT is WAIT), the
 *          chain's blocks as the home screen's strip of tiles on one line (lit while on: the scene playing), and the
 *          four scenes on the footswitches A-D, each with a mark per block of the chain, in its colour when on in
 *          that scene; the scene playing is lit.
 *   CHAIN  the chain as a small map on top, laid like the chain tab's grid (its rows, 2 or 3, the split and merge
 *          diamonds, each row's ends), every block lit in its colour while it is on; the four scenes below, as
 *          big keys. The map only shows: it takes no touch.
 *   CHAIN + BANK  the same, with C and D cut in two like the pedal's footswitches: BANK - and BANK + (as on the
 *          cards) in their top halves, scenes 3 and 4 below. A key with a second function (ALTERNATE) or a long press
 *          says so in a line of its own, and playing its second function shows that one.
 *
 * This tab is for playing: scenes are edited on the chain (and block) screens, with the scene button of the top
 * bar (C1..C4: choose, copy, rename, revert); there switching blocks and turning parameters change the active
 * scene only (KNOBS NA CENA, GLOBAL › PRESETS).
 *
 * Controls: footswitches (ui/footswitch.c), the rest as on the home screen.
 * Touch: tap a scene = recall it, hold it = edit it (the chain tab in that scene); tap BANK -/+ = step on that key;
 * the strip as on the home screen: tap a tile = edit that block, hold it = on/off.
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

#define MARK       6                        /* the cards' marks: a block each */
#define MARK_GAP   2
#define MARK_X     10
#define MARK_Y     (FS_KEYS_H - 9 - MARK)
#define C_MARK_OFF C_PICKED_BG

/* the chain view: the map, then the keys */
#define MAP_Y    (UI_TOPBAR_H + 4)
#define KEYS_Y   (MAP_Y + CHAIN_MAP_H + 8)
#define KEY_H    (UI_H - 8 - KEYS_Y)
#define HALF_H   ((KEY_H - FS_ROW_GAP) / 2)  /* CHAIN + BANK: C / D and BANK - / + above them */

enum { V_CARDS, V_CHAIN, V_CHAIN_BANK };     /* settings.scene_view */

static struct {
    int view;                               /* the view built: settings.scene_view */
    lv_obj_t *root;
    struct fs_card cards[6];                /* scenes 1-4, BANK -, BANK + */
    /* the cards view */
    struct fs_corner corner;
    uint32_t mark[4][PRESET_SLOTS];         /* the marks' colours, drawn by the card (marks_draw) */
    int marks, mark_w;
    struct strip strip;                     /* the chain, as on the home screen but on one line */
    struct chain_map map;                   /* the chain view's */
    uint8_t second;                         /* CHAIN + BANK: the cards built with a line for holding (bit = card) */
} s SDRAM_BSS;

static const char *const keys[4] = { "A", "B", "C", "D" };

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->tag >= 4) {                      /* BANK -/+: step on the key */
        if (g->kind == GESTURE_TAP) {
            footswitch_press(ui, g->tag);
            ui_changed();
        }
        return;
    }
    if (s.view == V_CHAIN_BANK && control_alt(ui->rig, g->tag, CM_SCENE)) {
        if (g->kind == GESTURE_TAP) {       /* the card shows the second function: the key, not a scene */
            footswitch_press(ui, g->tag);
            ui_changed();
        }
        return;
    }
    if (g->kind == GESTURE_TAP)
        footswitch_scene(ui, g->tag);
    else if (g->kind == GESTURE_LONG) {
        ui->rig->scene_chosen = 1;
        footswitch_scene(ui, g->tag);
        ui_tab(SCR_CHAIN);
    }
}

static void bind(struct fs_card *c, int i)
{
    if (i < 4)
        gesture_bind_hold(c->box, on_card, i, c->track);
    else
        gesture_bind(c->box, on_card, i);
}

/* what holding key i does in scene mode: the other function of an ALTERNATE key, else its long press; "" = nothing,
   or what a press does already (from the factory, BANK - / +) */
static void hold_text(struct ui_ctx *ui, int i, char *out, unsigned size)
{
    char what[40], press[40];
    out[0] = 0;
    if (control_alternate(ui->rig, i, CM_SCENE))
        lv_snprintf(out, size, T(MSG_FSKEYS_HOLD), control_alt(ui->rig, i, CM_SCENE) ? "F1" : "F2");
    else if (!control_gates(ui->rig, i, CM_SCENE) && control_count(ui->rig, i, CM_SCENE, 1, CA_NONE) &&
             fs_key_text(ui, i, CM_SCENE, 1, what, sizeof what).kind != FSK_NOTHING) {
        fs_key_text(ui, i, CM_SCENE, 0, press, sizeof press);
        if (strcmp(what, press))
            lv_snprintf(out, size, T(MSG_FSKEYS_HOLD), what);
    }
}

/* the foot of card i: hold_text, on a half key playing its second function after "F2" (its top line is the name's) */
static void foot_line(struct ui_ctx *ui, int i, char *out, unsigned size)
{
    char hold[48];
    hold_text(ui, i, hold, sizeof hold);
    if (s.cards[i].form == FS_HALF && control_alt(ui->rig, i, CM_SCENE))
        lv_snprintf(out, size, "F2 \xC2\xB7 %s", hold);
    else
        lv_snprintf(out, size, "%s", hold);
}

/* CHAIN + BANK: the cards that need a line for holding (the others stay as they are without one) */
static uint8_t second_lines(struct ui_ctx *ui)
{
    char text[48];
    uint8_t mask = 0;
    for (int i = 0; s.view == V_CHAIN_BANK && i < 6; i++) {
        hold_text(ui, i, text, sizeof text);
        mask |= (uint8_t)((text[0] != 0) << i);
    }
    return mask;
}

/* key i playing its second function: what it does, lit while it is on (a scene: while that one plays) */
static void alt_card(struct ui_ctx *ui, int i, int act)
{
    const struct rig *r = ui->rig;
    struct fs_card *c = &s.cards[i];
    char name[40], foot[64];
    struct fs_what w = fs_key_text(ui, i, CM_SCENE, 0, name, sizeof name);
    const char *label = control_label(r, i, CM_SCENE);
    int own = control_colour(r, i, CM_SCENE, 1);
    int menu = w.slot >= 0 ? r->preset.slot[w.slot].menu : -1;
    uint32_t tint = own ? theme_led_colour(own) : menu >= 0 ? theme_menu_color(menu) : C_ACCENT;
    int on = control_state(r, i, CM_SCENE, 0) == 1 || (w.kind == FSK_SCENE && w.arg == act);
    if (label[0])
        lv_snprintf(name, sizeof name, "%s", label);
    fs_card_paint(c, !on ? C_SURFACE : own ? fs_dim(tint) : menu >= 0 ? theme_menu_dim(menu) : C_ACCENT_BG,
                  on ? tint : 0, on ? tint : C_SECOND);
    foot_line(ui, i, foot, sizeof foot);
    fs_card_text(c, c->form == FS_HALF ? "" : "F2", tint, name, w.kind == FSK_NOTHING && !label[0] ? C_QUIET : C_PRIMARY,
                 0, 0, foot);
}

/* scene i's card or key: lit while it plays, in the key's scene mode colour (else amber) */
static void scene_card(struct ui_ctx *ui, int i, int act)
{
    const struct rig *r = ui->rig;
    struct fs_card *c = &s.cards[i];
    if (s.view == V_CHAIN_BANK && control_alt(r, i, CM_SCENE)) {
        alt_card(ui, i, act);
        return;
    }
    char tag[24], name[24], foot[64];
    int on = i == act, own = control_colour(r, i, CM_SCENE, 0), named = r->preset.scenes.name[i][0] != 0;
    uint32_t tint = own ? theme_led_colour(own) : C_ACCENT;
    fs_card_paint(c, on ? (own ? fs_dim(tint) : C_ACCENT_BG) : C_SURFACE, on ? tint : 0, on ? tint : C_SECOND);
    /* a scene without a name of its own is called by its number, which then leaves the tag */
    if (named)
        lv_snprintf(name, sizeof name, "%s", r->preset.scenes.name[i]);
    else
        lv_snprintf(name, sizeof name, T(MSG_FSKEYS_SCENE), i + 1);
    if (on && named)
        lv_snprintf(tag, sizeof tag, T(MSG_FSKEYS_PLAYING_N), i + 1);
    else if (on)
        lv_snprintf(tag, sizeof tag, "%s", T(MSG_FSKEYS_PLAYING));
    else if (named)
        lv_snprintf(tag, sizeof tag, T(MSG_FSKEYS_SCENE), i + 1);
    else
        tag[0] = 0;
    foot_line(ui, i, foot, sizeof foot);
    if (c->form == FS_HALF && c->foot)      /* two lines: the name has the top one */
        tag[0] = 0;
    fs_card_text(c, tag, on ? tint : C_SECOND, name, C_PRIMARY, 0, 0, foot);
}

/* BANK - / + (card 4 / 5): what the key does in scene mode, the bank, a preset or another function */
static void bank_card(struct ui_ctx *ui, int i)
{
    char text[40], foot[64];
    const char *own = control_label(ui->rig, i, CM_SCENE);
    struct fs_what w = fs_key_text(ui, i, CM_SCENE, 0, text, sizeof text);
    if (own[0])
        lv_snprintf(text, sizeof text, "%s", own);
    fs_card_paint(&s.cards[i], C_SURFACE, 0, C_SECOND);
    foot_line(ui, i, foot, sizeof foot);
    fs_card_text(&s.cards[i], "", C_SECOND, text, w.kind == FSK_NOTHING && !own[0] ? C_QUIET : C_PRIMARY, 0, 0, foot);
}

/* ---------------------------------------------------------------- the cards */

/* scene n's marks along its card's bottom (drawn, not objects: 48 of them) */
static void marks_draw(lv_event_t *e)
{
    int n = (int)(intptr_t)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a, m;
    lv_obj_get_coords(s.cards[n].box, &a);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 1;
    for (int i = 0; i < s.marks; i++) {
        m.x1 = a.x1 + MARK_X + i * (s.mark_w + MARK_GAP);
        m.x2 = m.x1 + s.mark_w - 1;
        m.y1 = a.y1 + MARK_Y;
        m.y2 = m.y1 + MARK - 1;
        d.bg_color = rgb(s.mark[n][i]);
        lv_draw_rect(layer, &d, &m);
    }
}

static void create_cards(lv_obj_t *root)
{
    fs_corner_create(&s.corner, root, UI_GUTTER + 2, FS_HEAD_Y, 2 * FS_COL_W + FS_COL_GAP - 2, FS_HEAD_H);
    for (int i = 4; i < 6; i++) {
        fs_card_create(&s.cards[i], root, FS_BANK, 0, ui_key_name(i), FS_COL_X(i - 2), FS_HEAD_Y, FS_COL_W,
                       FS_HEAD_H);
        bind(&s.cards[i], i);
    }
    strip_create(&s.strip, root, FS_STRIP_Y, FS_STRIP_H);
    for (int i = 0; i < 4; i++) {
        struct fs_card *c = &s.cards[i];
        fs_card_create(c, root, FS_CARD, FS_TAG | FS_HOLD, keys[i], FS_COL_X(i), FS_KEYS_Y, FS_COL_W, FS_KEYS_H);
        bind(c, i);
        lv_obj_add_event_cb(c->box, marks_draw, LV_EVENT_DRAW_MAIN_END, (void *)(intptr_t)i);
    }
}

/* the chain's blocks (not the split and merge), in its order */
static int chain_slots(struct ui_ctx *ui, int *slots)
{
    int count = 0;
    for (int i = 0; i < ui->topo.count; i++)
        if (ui->topo.node[i].kind == NODE_EFFECT)
            slots[count++] = ui->topo.node[i].slot;
    return count;
}

/* the marks: a block of the chain each, its colour when on in that scene; the cards drawn again when they change */
static void marks(struct ui_ctx *ui, const int *slots, int count)
{
    const struct rig *r = ui->rig;
    int room = FS_COL_W - 2 * MARK_X;
    int w = count ? (room - (count - 1) * MARK_GAP) / count : 0;
    w = w > MARK ? MARK : w;
    int changed = count != s.marks || w != s.mark_w;
    s.marks = count;
    s.mark_w = w;
    for (int n = 0; n < 4; n++) {
        int redraw = changed;
        for (int m = 0; m < count; m++) {
            int slot = slots[m], on = r->preset.scenes.on[n] >> slot & 1u;
            uint32_t col = on ? theme_menu_color(r->preset.slot[slot].menu) : C_MARK_OFF;
            redraw |= s.mark[n][m] != col;
            s.mark[n][m] = col;
        }
        if (redraw)
            lv_obj_invalidate(s.cards[n].box);
    }
}

static void refresh_cards(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    int slots[PRESET_SLOTS], count = chain_slots(ui, slots);
    fs_corner_set(&s.corner, r->index, r->preset.name);
    /* one line in chain order: the home's lanes and rows would take height from the cards */
    strip_refresh(&s.strip, ui, FS_STRIP_H);
    int act = rig_scene_active(r);
    for (int i = 0; i < 4; i++)
        scene_card(ui, i, act);
    marks(ui, slots, count);
    for (int i = 4; i < 6; i++)
        bank_card(ui, i);
}

/* ---------------------------------------------------------------- the chain view */

/* CHAIN + BANK: scenes 3 and 4 have half a key, under BANK - / + */
static int half(int i)
{
    return s.view == V_CHAIN_BANK && i >= 2 && i < 4;
}

static void create_chain(struct ui_ctx *ui, lv_obj_t *root)
{
    s.second = second_lines(ui);
    chain_map_create(&s.map, root, MAP_Y, CHAIN_MAP_SMALL);
    /* the keys: A-D, and with BANK the BANK - / + halves above C / D (cards 4 and 5) */
    int n = s.view == V_CHAIN_BANK ? 6 : 4;
    for (int i = 0; i < n; i++) {
        struct fs_card *c = &s.cards[i];
        int x = FS_COL_X(i < 4 ? i : i - 2), foot = s.second >> i & 1 ? FS_FOOT : 0;
        if (i >= 4)
            fs_card_create(c, root, FS_BANK, foot, ui_key_name(i), x, KEYS_Y, FS_COL_W, HALF_H);
        else if (half(i))
            fs_card_create(c, root, FS_HALF, FS_TAG | FS_HOLD | foot, keys[i], x, KEYS_Y + HALF_H + FS_ROW_GAP, FS_COL_W,
                           HALF_H);
        else
            fs_card_create(c, root, FS_KEY, FS_TAG | FS_HOLD | foot, keys[i], x, KEYS_Y, FS_COL_W, KEY_H);
        bind(c, i);
    }
}

static void refresh_chain(struct ui_ctx *ui)
{
    chain_map_refresh(&s.map, ui);
    int act = rig_scene_active(ui->rig);
    for (int i = 0; i < 4; i++)
        scene_card(ui, i, act);
    if (s.view == V_CHAIN_BANK)
        for (int i = 4; i < 6; i++)
            bank_card(ui, i);
}

/* ---------------------------------------------------------------- the screen */

static void build(struct ui_ctx *ui, lv_obj_t *root)
{
    memset(&s, 0, sizeof s);
    s.root = root;
    s.view = ui->settings->scene_view;
    if (s.view)
        create_chain(ui, root);
    else
        create_cards(root);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    build(ui, root);
}

static void refresh(struct ui_ctx *ui)
{
    /* the view changed (GLOBAL, the editor), or the keys that need a line for holding: built again */
    if (ui->settings->scene_view != s.view || second_lines(ui) != s.second) {
        lv_obj_clean(s.root);
        build(ui, s.root);
    }
    top_bar_tabs(SCR_SCENE);
    if (s.view)
        refresh_chain(ui);
    else
        refresh_cards(ui);
}

/* knobs, MENU and EFX behave as on the preset tab; EXIT stays (this is home in scene mode) */
static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (ui_pressed(ev, BTN_CTRL)) {                 /* the footswitches and pedals */
        ui_go(SCR_CONTROL_MAP);
        return 1;
    }
    return screen_preset.input(ui, ev);
}

const struct screen screen_scene = { create, 0, refresh, input };
