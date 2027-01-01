#include "ui/ui.h"
#include "model/settings.h"
#include "usb/usb_audio.h"
#include "input/input.h"
#include "engine/audio_engine.h"
#include "app/capture_job.h"
#include "model/modulation.h"
#include "platform/display.h"
#include "platform/sdram.h"
#include "platform/time.h"
#include "ui/alert.h"
#include "ui/boot.h"
#include "engine/drums.h"
#include "engine/looper.h"
#include "engine/pools.h"
#include "ui/diag_panel.h"
#include "ui/footswitch.h"
#include "ui/leds.h"
#include "model/expression.h"
#include "ui/gesture.h"
#include "ui/i18n.h"
#include "ui/idle_plan.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/update_screen.h"
#include "ui/widgets/top_bar.h"
#include <string.h>

#define TOAST_MS      2500
#define TOAST_PAD_X   14
#define TOAST_PAD_Y   7
#define TOAST_BOTTOM  70            /* its bottom edge this far up: over the knobs' dock */
#define TOAST_TEXT_W  (UI_W - 2 * UI_GUTTER - 2 * TOAST_PAD_X)
#define C_TOAST       C_PICKED_BG
#define METER_MS      50
#define STATS_MS      250
#define PEDAL_DRAW_MS 40
#define DRAG_RANGE_PX 200           /* a drag this long sweeps a whole parameter range */

static struct ui_ctx ctx;
static struct expression pedals;
static lv_obj_t *roots[SCR_COUNT];
static uint32_t seen_rev[SCR_COUNT];
static lv_obj_t *toast_box, *toast_text;
static uint32_t toast_until, meter_at, stats_at;
static uint32_t loads_seen;                 /* rig->loads the UI has caught up with */

static const struct screen *const screens[SCR_COUNT] = {
    [SCR_PRESET] = &screen_preset,
    [SCR_STOMP] = &screen_stomp,
    [SCR_CHAIN] = &screen_chain,
    [SCR_EDIT] = &screen_edit,
    [SCR_BROWSE] = &screen_browse,
    [SCR_SAVE] = &screen_save,
    [SCR_NAME] = &screen_name,
    [SCR_TUNER] = &screen_tuner,
    [SCR_SETTINGS] = &screen_settings,
    [SCR_EQ] = &screen_eq,
    [SCR_ASSIGN] = &screen_assign,
    [SCR_LOOPER] = &screen_looper,
    [SCR_DRUM] = &screen_drum,
    [SCR_SCENE] = &screen_scene,
    [SCR_CONTROLS] = &screen_controls,
    [SCR_LINK] = &screen_link,
    [SCR_CONTROL_MAP] = &screen_control_map,
    [SCR_TARGET] = &screen_target,
    [SCR_LATENCY] = &screen_latency,
    [SCR_BLOCK] = &screen_block,
    [SCR_EXP_CAL] = &screen_exp_cal,
    [SCR_PRESETS] = &screen_presets,
    [SCR_MENU] = &screen_menu,
    [SCR_MODS] = &screen_mods,
    [SCR_BANK] = &screen_bank,
    [SCR_VOLUMES] = &screen_volumes,
    [SCR_UTILS] = &screen_utils,
    [SCR_CAPTURE] = &screen_capture,
    [SCR_LEVELS] = &screen_levels,
};

/* ---------------------------------------------------------------- display driver */

static int front;                   /* the frame buffer on the display */

static void flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px)
{
    (void)area;
    if (lv_display_flush_is_last(disp)) {
        front = px == (uint8_t *)display_fb(1) ? 1 : 0;
        display_show(front);
    }
    lv_display_flush_ready(disp);
}

const uint32_t *ui_screen(void)
{
    return display_fb(front);
}

static void display_init(void)
{
    lv_display_t *disp = lv_display_create(DISPLAY_W, DISPLAY_H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(disp, display_fb(0), display_fb(1), DISPLAY_W * DISPLAY_H * 4,
                           LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush);
}

/* ---------------------------------------------------------------- screen timeout and sleep */

/* GLOBAL › POWER › SCREEN TIMEOUT (globals.standby, the original's Display Time): with no control touched for
   that long the backlight goes off. REST (settings.sleep_min) turns the footswitch LEDs off with it
   (ui/idle_plan.h). The next control lights them again; a footswitch also does what it does (the song goes on), the
   other controls only wake the pedal (the knob turn or touch that wakes it changes nothing). STANDBY
   (settings.standby_min, or a footswitch action) also mutes and breathes the LEDs red: there every control,
   footswitches too, only wakes. */
static struct {
    uint32_t at;                    /* the last control */
    uint8_t dark;
    uint8_t asleep;                 /* dark, and the footswitch LEDs off too (leds.c) */
    uint8_t standby;
    uint8_t want_standby;           /* asked for by a footswitch action */
    uint8_t muted;                  /* standby muted the engine */
    uint8_t locked;                 /* stage lock */
    uint32_t busy_at;               /* when the pedal was last seen in use (standby_busy) */
    uint32_t checked_at;
    uint32_t eaten;                 /* buttons whose press woke the screen: their release / hold go nowhere */
    float master;                   /* MASTER where it was last seen */
    int16_t exp[2];                 /* the expression pedals' values (12 bit) where they were last seen */
} idle;

#define FOOTSWITCHES (BTN_FS_A | BTN_FS_B | BTN_FS_C | BTN_FS_D | BTN_BANK_UP | BTN_BANK_DOWN | BTN_EXT1 | BTN_EXT2)
#define MASTER_MOVE  0.02f          /* of the range: more than the reading's noise */
/* A resting pedal's value still moves (its noise), so not every value sent is a touch: idle_pedal_moved. */
#define BUSY_MS      100            /* how often standby_busy looks */

int ui_asleep(void)
{
    return idle.asleep;
}

SDRAM_FUNC int ui_standby(void)
{
    return idle.standby;
}

SDRAM_FUNC void ui_standby_request(void)
{
    idle.want_standby = 1;
}

SDRAM_FUNC void ui_stage_lock(void)
{
    idle.locked = 1;
    lv_indev_enable(0, false);
    ui_tab(ui_mode_tab());
    ui_toast(T(MSG_UI_STAGE_LOCKED));
}

/* quieter than this is the input's noise, not playing: -34 dB of full scale */
#define PLAYING_PEAK 0.02f

/* something STANDBY would cut short: the tuner and the measurements, a loop running, the drums, USB audio, or (unless
   set otherwise) playing */
SDRAM_FUNC static int standby_busy(void)
{
    if (ctx.current == SCR_TUNER || ctx.current == SCR_LATENCY || ctx.current == SCR_CAPTURE || drums_playing())
        return 1;
    struct looper_status ls;
    looper_status(&ls);
    if (ls.armed || (ls.state != LOOP_EMPTY && ls.state != LOOP_STOPPED))
        return 1;
    struct usb_audio_stats usb;
    usb_audio_stats(&usb);
    if (usb.rec_alt || usb.play_alt)
        return 1;
    return engine_heard() > PLAYING_PEAK && !ctx.settings->playing_off;
}

SDRAM_FUNC static void standby_enter(void)
{
    idle.standby = 1;
    idle.asleep = 1;
    for (int n = 0; n < 2; n++)             /* a pedal wakes it by moving from where it is now */
        if (pedals.value[n] >= 0)
            idle.exp[n] = pedals.value[n];
    if (!idle.dark) {
        idle.dark = 1;
        display_backlight(0);
    }
    if (!ctx.settings->standby_sound) {
        engine_set_mute(1);
        idle.muted = 1;
    }
}

SDRAM_FUNC int ui_wake(void)
{
    idle.at = time_ms();
    idle.asleep = 0;
    idle.standby = 0;
    if (idle.muted) {                       /* the tuner's own mute stays */
        idle.muted = 0;
        engine_set_mute(ctx.current == SCR_TUNER && ctx.settings->tuner_mute);
    }
    if (!idle.dark)
        return 0;
    idle.dark = 0;
    display_backlight(ctx.settings->brightness);
    return 1;
}

/* An event that only wakes the screen (or belongs to a press that did): the screens never see it. */
SDRAM_FUNC static int idle_input(const struct input_event *ev)
{
    uint32_t b = ev->type == IN_TURN ? 0 : 1u << ev->id;
    if (b & idle.eaten) {
        if (ev->type == IN_RELEASE)
            idle.eaten &= ~b;
        return 1;
    }
    if (idle.standby) {                     /* only a press or a turn wakes it, and does nothing else: the switch
                                               that put it there may still be down */
        if (ev->type != IN_PRESS && ev->type != IN_TURN)
            return 0;
        idle.eaten |= b;
        ui_wake();
        return 1;
    }
    if (!ui_wake() || (b & FOOTSWITCHES))
        return 0;
    if (ev->type == IN_PRESS)
        idle.eaten |= b;
    return 1;
}

/* 1 = the stage lock takes it: all but the footswitches. MENU held takes the lock off. */
SDRAM_FUNC static int locked_input(const struct input_event *ev)
{
    uint32_t b = ev->type == IN_TURN ? 0 : 1u << ev->id;
    if (b & FOOTSWITCHES)
        return 0;
    if (ev->type == IN_HOLD && b == BTN_MENU) {
        idle.locked = 0;
        idle.eaten |= b;                    /* its release */
        lv_indev_enable(0, true);
        ui_toast(T(MSG_UI_STAGE_UNLOCKED));
    } else if (ev->type == IN_PRESS || ev->type == IN_TURN) {
        if (b != BTN_MENU)
            ui_toast(T(MSG_UI_STAGE_LOCKED));
    }
    return 1;
}

SDRAM_FUNC static void idle_tick(uint32_t now)
{
    float master = input_pot(POT_MASTER);
    if (master - idle.master > MASTER_MOVE || idle.master - master > MASTER_MOVE) {
        idle.master = master;
        ui_wake();
    }
    for (int n = 0; n < 2; n++) {
        int v = pedals.value[n], d = v - idle.exp[n];
        if (v < 0 || (n == 1 && ctx.globals->exp2_jack != EXP2_PEDAL))
            continue;
        float travel = expression_position(ctx.globals, n, v) - expression_position(ctx.globals, n, idle.exp[n]);
        if (idle_pedal_moved(idle.standby, d, travel)) {
            idle.exp[n] = (int16_t)v;
            ui_wake();
        }
    }
    /* ui_wake above (or the pedal read before this, in the same tick) stamps idle.at after `now` was read: the time
       is signed (idle_off), else it came out as ~49 days and every pedal move that woke the screen put it out again */
    unsigned after = ctx.settings->standby_min;
    if (after && !idle.standby && now - idle.checked_at >= BUSY_MS) {
        idle.checked_at = now;
        if (standby_busy())
            idle.busy_at = now;
    }
    int32_t quiet = (int32_t)(now - idle.at), used = (int32_t)(now - idle.busy_at);
    if (idle.want_standby || (!idle.standby && idle_standby(used < quiet ? used : quiet, after))) {
        idle.want_standby = 0;
        standby_enter();
    }
    if (idle.standby)
        return;
    unsigned off = idle_off((int32_t)(now - idle.at), ctx.globals->standby, ctx.settings->sleep_min);
    if ((off & IDLE_LEDS) && !idle.asleep)
        idle.asleep = 1;
    if ((off & IDLE_SCREEN) && !idle.dark) {
        idle.dark = 1;
        display_backlight(0);
    }
}

/* ---------------------------------------------------------------- helpers for the screens */

const char *ui_slot_tag(const struct ui_ctx *ui, int slot)
{
    const struct rig *r = ui->rig;
    if (!rig_slot_used(r, slot))
        return "+";
    return lib_menu_tag(r->preset.slot[slot].menu);
}

void ui_slot_name(const struct ui_ctx *ui, int slot, char *out, unsigned size)
{
    struct catalog_item item;
    if (rig_slot_item(ui->rig, slot, &item) == 0)
        lv_snprintf(out, size, "%s", item.name);
    else
        lv_snprintf(out, size, "%s", T(MSG_UI_EMPTY_SLOT));
}

/* the design's icon of each library menu (FX = filter, IR = cabinet, Clone = amp, loop / send / return) */
static const uint8_t menu_icon[LIB_MAX_MENUS] = {
    [MENU_DYN] = ICON_DYN, [MENU_FX] = ICON_FLT,  [MENU_WAH] = ICON_WAH,   [MENU_DRV] = ICON_DRV,
    [MENU_AMP] = ICON_AMP, [MENU_CAB] = ICON_CAB, [MENU_IR] = ICON_CAB,    [MENU_EQ] = ICON_EQ,
    [MENU_MOD] = ICON_MOD, [MENU_DLY] = ICON_DLY, [MENU_RVB] = ICON_RVB,   [MENU_CLONE] = ICON_AMP,
    [MENU_LOOP] = ICON_SR, [MENU_SND] = ICON_SR,  [MENU_RTN] = ICON_SR,    [MENU_VOL] = ICON_VOL,
};

const lv_image_dsc_t *ui_menu_icon(int menu, int size)
{
    int i = menu >= 0 && menu < LIB_MAX_MENUS ? menu_icon[menu] : ICON_PLUS;
    return size <= 15 ? icons_15[i] : icons_20[i];
}

const char *ui_menu_name(int menu)
{
    static const uint16_t names[LIB_MAX_MENUS] = {
        MSG_UI_MENU_DYN, MSG_UI_MENU_FX, MSG_UI_MENU_WAH, MSG_UI_MENU_DRV, MSG_UI_MENU_AMP, MSG_UI_MENU_CAB,
        MSG_UI_MENU_IR, MSG_UI_MENU_EQ, MSG_UI_MENU_MOD, MSG_UI_MENU_DLY, MSG_UI_MENU_RVB, MSG_UI_MENU_CLONE,
        MSG_UI_MENU_LOOP, MSG_UI_MENU_SND, MSG_UI_MENU_RTN, MSG_UI_MENU_VOL,
    };
    return menu >= 0 && menu < LIB_MAX_MENUS ? T(names[menu]) : "?";
}

int ui_menus(const struct ui_ctx *ui, int *out)
{
    int n = 0;
    for (int m = 0; m < ui->rig->cat.lib.menus && m < LIB_MAX_MENUS; m++)
        if (catalog_count(&ui->rig->cat, m) > 0)
            out[n++] = m;
    return n;
}

SDRAM_FUNC void ui_place_text(const struct ui_ctx *ui, int cell, char *out, unsigned size)
{
    const struct preset_route *r = &ui->rig->preset.route;
    int lane = route_lane(r, cell), col = cell % ROUTE_COLS, end = route_lanes_end(r);
    out[0] = 0;
    if (lane == ROUTE_HIDDEN)
        return;
    if (!route_plain(r)) {                          /* rows with ends of their own: the row and the column */
        lv_snprintf(out, size, T(MSG_CHAIN_PLACE_ROW), cell / ROUTE_COLS + 1, col + 1);
        return;
    }
    if (r->mode == ROUTE_SERIAL)
        return;
    static const uint16_t names[2][4] = {
        { MSG_CHAIN_LANE_PRE, MSG_CHAIN_LANE_A, MSG_CHAIN_LANE_B, MSG_CHAIN_LANE_POST },
        { MSG_CHAIN_LANE_PRE, MSG_CHAIN_LANE_L, MSG_CHAIN_LANE_R, MSG_CHAIN_LANE_POST },
    };
    int n = lane == ROUTE_PRE || lane == ROUTE_B ? col + 1 : lane == ROUTE_POST ? col - end + 1 : col - r->split + 1;
    lv_snprintf(out, size, "%s \xC2\xB7 %d", T(names[r->mode == ROUTE_DUAL][lane]), n);
}

int ui_turned(const struct input_event *ev, int enc)
{
    return ev->type == IN_TURN && ev->id == enc ? ev->delta : 0;
}

int ui_pressed(const struct input_event *ev, uint32_t button)
{
    return ev->type == IN_PRESS && (1u << ev->id) == button;
}

static int menu_from = -1;                  /* the screen whose MENU press waits for its release (-1: none) */
static int menu_held;

void ui_menu_down(void)
{
    menu_from = (int)ctx.current;
    menu_held = 0;
}

static int menu_event(const struct input_event *ev, int type)
{
    return ev->type == type && (1u << ev->id) == BTN_MENU && menu_from == (int)ctx.current;
}

int ui_menu_click(const struct input_event *ev)
{
    return menu_event(ev, IN_RELEASE) && !menu_held;
}

int ui_menu_held(const struct input_event *ev)
{
    return menu_event(ev, IN_HOLD) && !menu_held;
}

void ui_param_label(const struct rig_param *p, char *out, unsigned size)
{
    lv_snprintf(out, size, "%s", p->def.name);
    for (char *c = out; *c; c++)
        if (*c >= 'a' && *c <= 'z')
            *c = (char)(*c - 32);
}

float ui_param_frac(const struct rig_param *p)
{
    float span = p->def.max - p->def.min;
    return span > 0 ? (p->value - p->def.min) / span : 0.0f;
}

/* ---------------------------------------------------------------- touch helpers for the screens */

/* press and let go: keys with a long press (BANK with a hold link...) act on release */
void ui_press(uint32_t button)
{
    struct input_event ev = { IN_PRESS, input_button_id(button), 0, 0 };
    ui_input(&ev);
    ev.type = IN_RELEASE;
    ui_input(&ev);
}


static int round_div(float v)
{
    return (int)(v >= 0 ? v + 0.5f : v - 0.5f);
}

/* right or up = more */
static int drag_delta(const struct gesture *g)
{
    return g->vertical ? -g->dy : g->dx;
}

void ui_param_drag(struct ui_ctx *ui, int slot, int k, const struct gesture *g)
{
    static float start;
    struct rig_param p;
    if (g->kind != GESTURE_DRAG || slot < 0 || rig_param(ui->rig, slot, k, &p) != 0)
        return;
    if (g->first)
        start = p.value;
    float step = p.def.step > 0 ? p.def.step : 1.0f;
    float target = start + (p.def.max - p.def.min) * (float)drag_delta(g) / DRAG_RANGE_PX;
    int steps = round_div((target - p.value) / step);
    if (steps) {
        rig_param_nudge(ui->rig, slot, k, steps);
        ui_changed();
    }
}

void ui_volume_drag(struct ui_ctx *ui, const struct gesture *g)
{
    static int start;
    if (g->kind != GESTURE_DRAG)
        return;
    if (g->first)
        start = ui->rig->preset.volume;
    int v = start + round_div(100.0f * (float)drag_delta(g) / DRAG_RANGE_PX);
    if (v != ui->rig->preset.volume) {
        rig_set_volume(ui->rig, v);
        ui_changed();
    }
}

void ui_bpm_drag(struct ui_ctx *ui, const struct gesture *g)
{
    static int start;
    if (g->kind != GESTURE_DRAG)
        return;
    if (g->first)
        start = ui->rig->preset.bpm;
    int v = start + round_div(260.0f * (float)drag_delta(g) / DRAG_RANGE_PX);
    if (v != ui->rig->preset.bpm) {
        rig_set_bpm(ui->rig, v);
        ui_changed();
    }
}

/* ---------------------------------------------------------------- screen manager */

void ui_changed(void)
{
    assign_build(ctx.rig, &ctx.assign);
    topology_build(ctx.rig, &ctx.topo);
    if (ctx.sel > ctx.rig->preset.count)
        ctx.sel = ctx.rig->preset.count;
    ctx.rev++;
}

/* the global table edited: stored when it changed */
static void global_store(void)
{
    if (ctx.global_dirty) {
        ctx.global_dirty = 0;
        if (rig_store_global(ctx.rig) != 0)
            ui_toast(T(MSG_UI_GLOBAL_SAVE_FAILED));
    }
}

/* the control screens on the global table: left for another screen, the table is stored when it changed (the
   calibration opened from a pedal's links comes back to them) */
static void global_leave(enum screen_id id)
{
    if (!ctx.ctl_global || id == SCR_CONTROL_MAP || id == SCR_CONTROLS || id == SCR_TARGET || id == SCR_NAME ||
        id == SCR_EXP_CAL)
        return;
    ctx.ctl_global = 0;
    global_store();
}

SDRAM_FUNC void ui_ctl_global_set(int on)
{
    if (!on && ctx.ctl_global)
        global_store();
    ctx.ctl_global = on != 0;
    ctx.rev++;
}

static void show(enum screen_id id)
{
    if (ctx.current != id && screens[ctx.current]->leave)
        screens[ctx.current]->leave(&ctx);
    global_leave(id);
    top_bar_close();                                /* the mode chooser belongs to the screen it was opened on */
    ctx.current = id;
    ctx.tabs += !ctx.depth;                         /* screens below lose what they were doing (their links' mode) */
    ctx.learned = 0;                               /* learning belongs to the screen that started it */
    ctx.learned_cc = 0;
    if (id == SCR_PRESET || id == SCR_STOMP || id == SCR_SCENE)       /* the footswitches follow the tab */
        footswitch_set_mode(&ctx, id == SCR_SCENE ? FS_MODE_SCENE : id == SCR_STOMP ? FS_MODE_STOMP : FS_MODE_PRESET);
    if (screens[id]->enter)
        screens[id]->enter(&ctx);
    screens[id]->refresh(&ctx);
    seen_rev[id] = ctx.rev;
    lv_screen_load(roots[id]);
}

void ui_go(enum screen_id id)
{
    if (id == ctx.current)
        return;
    if (ctx.depth == UI_STACK) {                    /* forget the oldest step */
        memmove(ctx.stack, ctx.stack + 1, (UI_STACK - 1) * sizeof ctx.stack[0]);
        ctx.depth--;
    }
    ctx.stack[ctx.depth++] = ctx.current;
    show(id);
}

void ui_back(void)
{
    if (ctx.depth) {
        show(ctx.stack[--ctx.depth]);
        return;
    }
    /* a tab: up to the tab of the footswitch mode (home), which stays: going back never changes the mode */
    if (ctx.current != ui_mode_tab())
        show(ui_mode_tab());
}

void ui_tab(enum screen_id id)
{
    ctx.depth = 0;
    show(id);
}

void ui_edit(int pos)
{
    if (pos >= ctx.topo.count) {                    /* "+": choose the effect of a new block */
        ctx.browse_slot = -1;
        ctx.browse_cell = -1;
        ctx.browse_pos = ctx.rig->preset.count;
        ui_go(SCR_BROWSE);
        return;
    }
    ctx.sel = pos;
    ctx.edit_row = 0;
    ctx.edit_knob = 0;
    if (ctx.current == SCR_EDIT)
        ctx.rev++;
    else
        ui_go(SCR_EDIT);
}

enum screen_id ui_mode_tab(void)
{
    return ctx.scene_mode ? SCR_SCENE : ctx.stomp_mode ? SCR_STOMP : SCR_PRESET;
}

void ui_set_mode(int mode)
{
    static const enum screen_id tab[3] = { [FS_MODE_PRESET] = SCR_PRESET, [FS_MODE_STOMP] = SCR_STOMP,
                                           [FS_MODE_SCENE] = SCR_SCENE };
    static const uint16_t name[3] = { [FS_MODE_PRESET] = MSG_COMMON_MODE_PRESET,
                                      [FS_MODE_STOMP] = MSG_COMMON_MODE_STOMP,
                                      [FS_MODE_SCENE] = MSG_COMMON_MODE_SCENES };
    if (mode < 0 || mode > 2)
        return;
    if (ctx.current == SCR_PRESET || ctx.current == SCR_STOMP || ctx.current == SCR_SCENE) {
        ui_tab(tab[mode]);
        return;
    }
    if (mode == footswitch_mode(&ctx))
        return;
    footswitch_set_mode(&ctx, mode);            /* another screen (chain, edit...): it stays */
    ui_toast(T(name[mode]));
    ctx.rev++;
}

void ui_name_scene(int n)
{
    ctx.name_scene = n;
    ctx.name_key = -1;
    ctx.name_fav_slot = ctx.name_fav = -1;
    ctx.name_eq = -1;
    ctx.name_clone = -1;
    ui_go(SCR_NAME);
}

void ui_name_key(int key, int alt)
{
    ctx.name_scene = -1;
    ctx.name_key = key;
    ctx.name_alt = alt;
    ctx.name_fav_slot = ctx.name_fav = -1;
    ctx.name_eq = -1;
    ctx.name_clone = -1;
    ui_go(SCR_NAME);
}

void ui_name_clone(int slot)
{
    ctx.name_scene = -1;
    ctx.name_key = -1;
    ctx.name_fav_slot = ctx.name_fav = -1;
    ctx.name_eq = -1;
    ctx.name_clone = slot;
    ui_go(SCR_NAME);
}

void ui_name_eq(int profile)
{
    ctx.name_scene = -1;
    ctx.name_key = -1;
    ctx.name_fav_slot = ctx.name_fav = -1;
    ctx.name_eq = profile;
    ctx.name_clone = -1;
    ui_go(SCR_NAME);
}

void ui_name_turbo(int choice)
{
    ctx.name_scene = -1;
    ctx.name_key = -1;
    ctx.name_fav_slot = ctx.name_fav = -1;
    ctx.name_eq = -1;
    ctx.name_clone = -1;
    ctx.name_turbo = choice;
    ui_go(SCR_NAME);
}

void ui_name_favorite(int slot, int fav)
{
    ctx.name_scene = -1;
    ctx.name_key = -1;
    ctx.name_fav_slot = slot;
    ctx.name_fav = fav;
    ctx.name_eq = -1;
    ctx.name_clone = -1;
    ui_go(SCR_NAME);
}

/* one line as wide as it needs; a text wider than the screen allows takes two lines, centred, then "..." */
SDRAM_FUNC void ui_toast(const char *text)
{
    lv_point_t sz;
    lv_text_get_size(&sz, text, &font_label_14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (sz.x <= TOAST_TEXT_W) {
        lv_label_set_long_mode(toast_text, LV_LABEL_LONG_WRAP);
        lv_obj_set_size(toast_text, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    } else {
        lv_label_set_long_mode(toast_text, LV_LABEL_LONG_DOT);
        lv_obj_set_size(toast_text, TOAST_TEXT_W, 2 * lv_font_get_line_height(&font_label_14));
    }
    theme_set_text(toast_text, text);
    lv_obj_clear_flag(toast_box, LV_OBJ_FLAG_HIDDEN);
    toast_until = time_ms() + TOAST_MS;
    alert_keep_on_top();
}

static char pending_notice[64];             /* a notice given during the start-up animation */

void ui_notice(const char *text)
{
    if (boot_running())
        lv_snprintf(pending_notice, sizeof pending_notice, "%s", text);
    else
        ui_toast(text);
}

void ui_alert(const char *title, const char *text)
{
    alert_show(ALERT_NOTE, title, text);    /* the top layer stays hidden while the animation runs */
}

void ui_problem(const char *title, const char *text)
{
    alert_show(ALERT_PROBLEM, title, text);
}

/* a grey pill above the knobs' dock, a 14 px line */
SDRAM_FUNC static void toast_create(void)
{
    toast_box = theme_box(lv_layer_top(), 0, 0, 10, 10, C_TOAST);
    lv_obj_set_size(toast_box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(toast_box, R_ROUND, 0);
    lv_obj_set_style_pad_hor(toast_box, TOAST_PAD_X, 0);
    lv_obj_set_style_pad_ver(toast_box, TOAST_PAD_Y, 0);
    lv_obj_align(toast_box, LV_ALIGN_BOTTOM_MID, 0, -TOAST_BOTTOM);
    toast_text = theme_label(toast_box, &font_label_14, C_PRIMARY, 0);
    lv_obj_set_style_text_align(toast_text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_flag(toast_box, LV_OBJ_FLAG_HIDDEN);
}

void ui_open_tuner(void)
{
    ui_go(SCR_TUNER);
}

void ui_open_save(void)
{
    ctx.save_target = ctx.rig->index;
    ui_go(SCR_SAVE);
}

struct ui_ctx *ui_context(void)
{
    return &ctx;
}

void ui_learn(ui_learn_fn fn)
{
    ctx.learned = fn;
    if (fn)
        expression_learn_start(&pedals);
    ctx.rev++;
}

SDRAM_FUNC void ui_learn_cc(ui_learn_fn fn)
{
    ctx.learned_cc = fn;
    ctx.rev++;
}

void ui_link_param(int slot, int k)
{
    if (!rig_slot_used(ctx.rig, slot) || k < 0 ||
        k >= rig_param_count(ctx.rig, slot))
        return;
    ctx.link_slot = slot;
    ctx.link_param = k;
    if (ctx.current == SCR_LINK)
        ctx.rev++;
    else
        ui_go(SCR_LINK);
}

void ui_link_block(int slot)
{
    if (!rig_slot_used(ctx.rig, slot))
        return;
    ctx.link_slot = slot;
    ctx.link_param = -1;
    if (ctx.current == SCR_LINK)
        ctx.rev++;
    else
        ui_go(SCR_LINK);
}

void ui_controls(int key, int mode, int link)
{
    if (CK_IS_MOD(key)) {                          /* a modulator: its own screen (settings, drawing, links) */
        ui_mods(key - CK_MOD1, link);
        return;
    }
    ctx.controls_key = key;
    ctx.controls_mode = mode;
    ctx.controls_link = link;
    if (ctx.current == SCR_CONTROLS)
        screen_controls.enter(&ctx);
    else
        ui_go(SCR_CONTROLS);
    ctx.rev++;
}

void ui_mods(int mod, int link)
{
    ctx.mods_mod = mod < 0 ? MOD_COUNT : mod & 3;  /* MOD_COUNT: their overview */
    ctx.mods_link = link;
    if (ctx.current == SCR_MODS)
        screen_mods.enter(&ctx);
    else
        ui_go(SCR_MODS);
    ctx.rev++;
}

void ui_target(int link, int is_new)
{
    if (link < 0 || link >= ui_ctl_table(&ctx)->count)
        return;
    ctx.target_link = link;
    ctx.target_new = is_new;
    ui_go(SCR_TARGET);
}

void ui_global_controls(void)
{
    ctx.ctl_global = 1;                             /* kept while the control screens are shown */
    ui_go(SCR_CONTROL_MAP);
}

struct preset_controls *ui_ctl_table(struct ui_ctx *ui)
{
    return ui->ctl_global ? &ui->rig->global : &ui->rig->preset.controls;
}

void ui_ctl_edited(struct ui_ctx *ui)
{
    if (ui->ctl_global)
        ui->global_dirty = 1;
    else
        rig_set_dirty(ui->rig, 1);
    modulation_update(ui->rig, 0);           /* a modulator's links or settings may have changed */
    ui_changed();
}

/* a peek (ui_internal.h): the preset's links before the change and right after it, of which preset load */
static struct {
    struct preset_controls before, after;
    uint32_t loads;
    int have, on, told;
} peek SDRAM_BSS;

SDRAM_FUNC static int same_links(const struct preset_controls *a, const struct preset_controls *b)
{
    return a->count == b->count && memcmp(a->c, b->c, a->count * sizeof a->c[0]) == 0;
}

SDRAM_FUNC void ui_ctl_peek(struct ui_ctx *ui)
{
    peek.have = peek.on = 0;
    if (ui->ctl_global)
        return;
    peek.before = ui->rig->preset.controls;
    peek.loads = ui->rig->loads;
    peek.have = 1;
}

SDRAM_FUNC void ui_ctl_peek_arm(struct ui_ctx *ui, int told)
{
    if (!peek.have || peek.loads != ui->rig->loads || same_links(&peek.before, &ui->rig->preset.controls))
        return;
    peek.after = ui->rig->preset.controls;
    peek.told = told;
    peek.on = 1;
}

void ui_ctl_peek_done(struct ui_ctx *ui)
{
    (void)ui;
    peek.have = peek.on = 0;
}

SDRAM_FUNC int ui_ctl_peek_end(struct ui_ctx *ui, int back)
{
    struct preset_controls *c = &ui->rig->preset.controls;
    int have = peek.have, on = peek.on;
    peek.have = peek.on = 0;
    if (!have || ui->ctl_global || peek.loads != ui->rig->loads)   /* another preset since: not its table */
        return 0;
    if (!back && !(on && same_links(c, &peek.after))) {
        if (on && peek.told)
            ui_toast(T(MSG_CTL_COPIED));
        return 0;
    }
    if (same_links(c, &peek.before))
        return 0;
    c->count = peek.before.count;
    memcpy(c->c, peek.before.c, sizeof c->c);
    modulation_update(ui->rig, 0);
    ui_changed();
    return 1;
}

/* the original's list without the CTRL groups and the slots (blocks are links now) */
const uint8_t ui_functions[] = {
    FSF_TAP, FSF_TUNER, FSF_LOOPER, FSF_DRUM, FSF_DRUM_PREV, FSF_DRUM_NEXT, FSF_EXP_AB, FSF_PRESET_DOWN,
    FSF_PRESET_UP, FSF_BANK_DOWN, FSF_BANK_UP, FSF_BANK_MENU, FSF_PRESET_A, FSF_PRESET_A + 1, FSF_PRESET_A + 2,
    FSF_PRESET_D, FSF_MODE, FSF_EQ_PREV, FSF_EQ_NEXT, FSF_EQ_1, FSF_EQ_1 + 1, FSF_EQ_1 + 2, FSF_EQ_1 + 3, FSF_EQ_1 + 4,
    FSF_EQ_1 + 5, FSF_EQ_1 + 6, FSF_EQ_1 + 7, FSF_EQ_1 + 8, FSF_EQ_10, FSF_STANDBY,
};
const int ui_function_count = (int)(sizeof ui_functions / sizeof ui_functions[0]);

const char *ui_key_name(int key)
{
    static const char *const names[CK_COUNT] = {      /* 0: from the catalog (below) */
        "A", "B", "C", "D", "BANK \xE2\x88\x92", "BANK +", "A + B", "B + C", "C + D", 0,
        0, 0, "EXP 1A", "EXP 1B", "EXP 2", "MOD 1", "MOD 2", "MOD 3", "MOD 4", 0, 0,
    };
    _Static_assert(CK_COUNT == 21, "a name for every key");
    if (key == CK_COMBO + 3)                    /* BANK as printed on the pedal (the Studio's text) */
        return T(MSG_SHARED_KEY_BANKS);
    if (CK_IS_EXT(key))
        return T(key == CK_EXT1 ? MSG_CTLMAP_EXT1 : MSG_CTLMAP_EXT2);
    if (key == CK_AGAIN)
        return T(MSG_CTLMAP_PRESET_KEY);
    if (key == CK_TOE)
        return T(MSG_CTLMAP_TOE);
    if (key >= 0 && CK_IS_MIDI(key)) {          /* two at a time ("CC 1 · CC 2") */
        static char midi[2][12];
        static int turn;
        char *out = midi[turn++ & 1];
        lv_snprintf(out, sizeof midi[0], "MIDI CC %d", key - CK_MIDI);
        return out;
    }
    return key >= 0 && key < CK_COUNT ? names[key] : "?";
}

/* a capture booked from the editor: its screen, which shows it as it goes */
static void capture_started(void)
{
    ui_go(SCR_CAPTURE);
}

void ui_init(struct rig *rig, struct settings *settings, struct globals *globals)
{
    lv_init();
    lv_tick_set_cb(time_ms);
    display_init();
    memset(&ctx, 0, sizeof ctx);
    gesture_init(&ctx);
    ctx.rig = rig;
    ctx.settings = settings;
    ctx.globals = globals;
    ctx.pedals = &pedals;
    ctx.browse_slot = -1;
    ctx.browse_cell = -1;
    ctx.name_scene = -1;
    ctx.name_key = -1;
    ctx.name_fav_slot = ctx.name_fav = -1;
    ctx.name_eq = -1;
    ctx.name_clone = -1;
    ctx.controls_key = -1;
    ctx.mods_mod = -1;
    ctx.mods_link = -1;
    ctx.assign_row = -1;
    loads_seen = rig->loads;
    rig->scene_auto = !settings->scene_manual;
    i18n_set(settings->language);
    theme_set(settings->theme);
    top_bar_init();
    gesture_cursor_set(settings->touch_cursor);
    ui_changed();
    for (int i = 0; i < SCR_COUNT; i++) {
        roots[i] = lv_obj_create(NULL);
        lv_obj_remove_style_all(roots[i]);
        lv_obj_set_style_bg_color(roots[i], rgb(C_BG), 0);
        lv_obj_set_style_bg_opa(roots[i], LV_OPA_COVER, 0);
        lv_obj_clear_flag(roots[i], LV_OBJ_FLAG_SCROLLABLE);
        screens[i]->create(&ctx, roots[i]);
    }
    toast_create();
    expression_init(&pedals);
    expression_apply(&pedals, rig);
    ui_changed();
    /* the mode the pedal was left in */
    show(settings->scene_mode ? SCR_SCENE : globals->fs_group == FS_STOMP ? SCR_STOMP : SCR_PRESET);
    idle.at = time_ms();
    idle.master = input_pot(POT_MASTER);
    capture_job_on_start(capture_started);
    if (!settings->boot_anim_off)                   /* else the home screen at once, the controls with it */
        boot_start();
}

/* Every screen built again (its texts and colours set once at creation follow the language and the theme), the one
   shown entered again where it was. Called from ui_tick, never while a screen handles an event. */
static void rebuild(void)
{
    top_bar_close();
    for (int i = 0; i < SCR_COUNT; i++) {
        lv_obj_clean(roots[i]);
        lv_obj_set_style_bg_color(roots[i], rgb(C_BG), 0);
        screens[i]->create(&ctx, roots[i]);
    }
    if (screens[ctx.current]->enter)
        screens[ctx.current]->enter(&ctx);
    ui_changed();
}

static void relang(void)
{
    i18n_set(ctx.settings->language);
    rebuild();
}

/* The theme changed. What lives on the top layer is made once (the bar, the sheets, the toast, the notices): its
   colours are turned into the new theme's where they stand. */
_Static_assert(THEME_COUNT == SETTINGS_THEMES, "settings.theme holds an enum theme_id or a custom place");
static void retheme(void)
{
    theme_set(ctx.settings->theme);
    theme_recolour(lv_layer_top());
    top_bar_retheme();
    rebuild();
}

/* ---------------------------------------------------------------- input */

/* a screen about one block or link of the preset (its slot, cell or link index would point into the next one) */
static int block_screen(enum screen_id id)
{
    return id == SCR_EDIT || id == SCR_BROWSE || id == SCR_BLOCK || id == SCR_LINK ||
           (id == SCR_TARGET && !ctx.ctl_global);
}

/* another preset loaded: those screens close, down to the first one that is not (the chain, a tab...) */
static void close_block_screens(void)
{
    if (!block_screen(ctx.current))
        return;
    while (ctx.depth && block_screen(ctx.stack[ctx.depth - 1]))
        ctx.depth--;
    ctx.target_new = 0;                     /* a link just added stays (it belongs to the old preset, saved or not) */
    ui_back();
}

void ui_load_preset(int index)
{
    rig_load(ctx.rig, index);
    loads_seen = ctx.rig->loads;
    expression_apply(&pedals, ctx.rig);
    ctx.sel = 0;
    ctx.edit_row = 0;
    ui_changed();
    close_block_screens();
}

/* controls that act the same on every screen */
static int global_input(const struct input_event *ev)
{
    if (ctx.current == SCR_SAVE || ctx.current == SCR_NAME || ctx.current == SCR_TUNER || ctx.current == SCR_LOOPER) {
        footswitch_skip(&ctx, ev);
        return 0;                                   /* these use every control themselves */
    }
    uint32_t b = 1u << ev->id;
    if (ev->type == IN_HOLD && b == BTN_EXIT) {     /* the press went one level up already; home keeps the mode */
        ui_tab(ui_mode_tab());
        return 1;
    }
    if (ctx.current == SCR_PRESETS || ctx.current == SCR_BANK)  /* they take A-D and BANK themselves */
        footswitch_skip(&ctx, ev);
    else if (footswitch_input(&ctx, ev))
        return 1;
    if (ev->type != IN_PRESS)
        return 0;
    if (b == BTN_GLOBAL && ctx.current != SCR_SETTINGS && ctx.current != SCR_EQ && ctx.current != SCR_EXP_CAL &&
        ctx.current != SCR_LATENCY && ctx.current != SCR_VOLUMES) {    /* the global screens close with GLOBAL */
        ui_go(SCR_SETTINGS);
        return 1;
    }
    if (b == BTN_DRUM && ctx.current != SCR_DRUM) {
        ui_go(SCR_DRUM);
        return 1;
    }
    if (b == BTN_SAVE && ctx.current != SCR_EQ) {     /* the output EQ's SAVE opens its profiles */
        ui_open_save();
        return 1;
    }
    /* EXP: what controls the edited parameter (the edit screen and a block's editor do that themselves), elsewhere
       EXP 1's links */
    if (b == BTN_EXP && ctx.current != SCR_EDIT && ctx.current != SCR_BLOCK && ctx.current != SCR_CONTROLS &&
        ctx.current != SCR_LINK && ctx.current != SCR_CONTROL_MAP) {
        ui_controls(ctx.rig->preset.exp_group ? CK_EXP1B : CK_EXP1A, 0, -1);
        return 1;
    }
    return 0;
}

/* EFX left alone by the screen: the chain tab, as MENU on the home screen, from these screens only (the name
   keyboard, the calibration, the latency test, the bank selection and the menu keep it out) */
SDRAM_FUNC static int efx_chain(const struct input_event *ev)
{
    const uint32_t from = 1u << SCR_ASSIGN | 1u << SCR_TARGET | 1u << SCR_BROWSE | 1u << SCR_PRESETS |
                          1u << SCR_SETTINGS | 1u << SCR_TUNER | 1u << SCR_LOOPER;
    if (!ui_pressed(ev, BTN_EFX) || !(from >> ctx.current & 1))
        return 0;
    ui_tab(SCR_CHAIN);
    return 1;
}

void ui_input(const struct input_event *ev)
{
    if (idle_input(ev))
        return;
    if (boot_running()) {
        boot_skip();
        return;
    }
    if (idle.locked && locked_input(ev))
        return;
    int used = alert_input(ev) || top_bar_input(ev) || global_input(ev) || screens[ctx.current]->input(&ctx, ev) ||
               efx_chain(ev);
    if (ev->type != IN_TURN && (1u << ev->id) == BTN_MENU) {    /* ui_menu_down: held once, released once */
        if (ev->type == IN_HOLD)
            menu_held = 1;
        else if (ev->type == IN_RELEASE)
            menu_from = -1;
    }
    if (!used && ui_pressed(ev, BTN_EXIT))          /* not used by the screen: one level up */
        ui_back();
}

SDRAM_FUNC void ui_update(int phase, int percent)          /* main loop: SDRAM (the ITCM is the audio path's) */
{
    static int on;
    if (phase < 0) {
        if (on) {
            on = 0;
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_HIDDEN);
            lv_screen_load(roots[ctx.current]);
            update_screen_close();
            ui_changed();
        }
        return;
    }
    if (!on) {
        on = 1;
        ui_wake();                              /* a dark screen (SCREEN TIMEOUT) would hide it */
        lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_HIDDEN);
    }
    update_screen_show(phase, percent);
}

SDRAM_FUNC void ui_tick(void)                               /* main loop: SDRAM (the ITCM is the audio path's) */
{
    uint32_t now = time_ms();
    if (boot_done()) {
        lv_screen_load_anim(roots[ctx.current], LV_SCR_LOAD_ANIM_FADE_IN, 400, 0, true);
        if (pending_notice[0]) {
            ui_toast(pending_notice);
            pending_notice[0] = 0;
        }
    }
    if (engine_overload_take()) {
        rig_overload_bypass(ctx.rig);
        ui_changed();
        ui_wake();                              /* a dark screen (SCREEN TIMEOUT) would hide why the sound went dry */
        alert_show(ALERT_NOTE, T(MSG_UI_OVERLOAD_HEAD), T(MSG_UI_OVERLOAD_BODY));
    }
    static uint32_t runaway_at;
    if (engine_runaway() && (!runaway_at || time_ms() - runaway_at > 2000)) {   /* a block of the preset ran away: from its
                                                   start again, as it is being played (unsaved edits too) */
        runaway_at = time_ms();
        rig_rebuild(ctx.rig);
    }
    if (ctx.rig->loads != loads_seen) {        /* a preset loaded elsewhere (the editor): as ui_load_preset */
        loads_seen = ctx.rig->loads;
        ui_wake();
        expression_apply(&pedals, ctx.rig);
        ctx.sel = 0;
        ctx.edit_row = 0;
        ui_changed();
        close_block_screens();
    }
    static uint32_t rig_gen, globals_gen, settings_gen;
    if (settings_generation() != settings_gen) {      /* waveod's settings changed by the editor: what the UI owns */
        settings_gen = settings_generation();
        ui_wake();                              /* the brightness set there is on the screen */
        gesture_cursor_set(ctx.settings->touch_cursor);
        if (ctx.settings->language != i18n_lang)
            relang();
        ui_changed();
    }
    if (theme_changed(ctx.settings->theme))     /* the setting, or a theme from waveod Studio */
        retheme();
    if (ctx.rig->gen != rig_gen || globals_generation() != globals_gen) {      /* changed elsewhere (the editor) */
        rig_gen = ctx.rig->gen;
        globals_gen = globals_generation();
        ui_changed();                           /* the chain's layout and the assignments too */
    }
    if (ctx.rig->notice[0]) {
        ui_toast(ctx.rig->notice);
        ctx.rig->notice[0] = 0;
    }
    if (toast_until && (int32_t)(now - toast_until) >= 0) {
        lv_obj_add_flag(toast_box, LV_OBJ_FLAG_HIDDEN);
        toast_until = 0;
    }
    if (now - meter_at >= METER_MS) {
        meter_at = now;
        engine_stats(&ctx.stats);
        top_bar_meters(ctx.stats.in_peak, ctx.stats.preset_rms, ctx.stats.out_peak, ctx.stats.worst_ms, pools_percent());
    }
    if (now - stats_at >= STATS_MS) {
        stats_at = now;
        ctx.rev++;                          /* the DSP load is on screen */
    }
    const int raw[2] = { input_pot_raw(POT_EXP1, 0), input_pot_raw(POT_EXP2, 0) };
    static uint32_t pedal_drawn;
    static uint8_t pedal_moved;
    if (ctx.learned || ctx.current == SCR_EXP_CAL) {    /* told (learning) or only read (calibrating), nothing acts */
        int key = expression_learn(&pedals, ctx.rig, ctx.globals, raw);
        if (key >= 0 && ctx.learned) {
            ui_learn_fn fn = ctx.learned;
            ctx.learned = 0;
            fn(&ctx, key, 0);
        }
    } else if (expression_poll(&pedals, ctx.rig, ctx.globals, raw, footswitch_link, &ctx)) {
        pedal_moved = 1;                        /* the screen wakes only on a real move (idle_tick) */
    }
    idle_tick(now);
    input_set_fs_hold(settings_hold_ms(ctx.settings->fs_hold));
    /* a moving pedal changes its parameters every 5 ms; the screen follows at most every PEDAL_DRAW_MS so that
       drawing does not slow the loop that reads the pedal */
    if (pedal_moved && now - pedal_drawn >= PEDAL_DRAW_MS) {
        pedal_moved = 0;
        pedal_drawn = now;
        ui_changed();
    }
    footswitch_tick(&ctx);
    leds_tick(&ctx);
    if (ctx.globals->drum_sync)                 /* the drums follow the effects' tempo */
        drums_set_bpm(rig_tempo(ctx.rig));
    looper_set_tempo(rig_tempo(ctx.rig));       /* a synced loop's beat while the drums do not play */
    gesture_tick();
    diag_tick();
    if (screens[ctx.current]->tick)
        screens[ctx.current]->tick(&ctx);
    if (seen_rev[ctx.current] != ctx.rev) {
        seen_rev[ctx.current] = ctx.rev;
        screens[ctx.current]->refresh(&ctx);
    }
    top_bar_commit();
    lv_timer_handler();
}
