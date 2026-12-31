#include "ui/footswitch.h"
#include "engine/drums.h"
#include "engine/modulators.h"
#include "ui/leds.h"
#include "model/control.h"
#include "model/drum_names.h"
#include "model/drum_user.h"
#include "model/eq_profile.h"
#include "model/settings.h"
#include "model/tempo.h"
#include "platform/sdram.h"
#include "platform/time.h"
#include "ui/i18n.h"

#define COMBO_MS   180                      /* second key of a pair within this: the pair (18 ticks) */
#define ALT_HOLD_MS 2000                    /* a key with an alternate function held this long switches to the other */
#define TAP_MS     2000                     /* tap tempo on a long press: this long without a tap ends it (30 BPM) */
#define REPEAT_MS  200                      /* bank / preset steps while held */
#define KEYS       6

/* keys in the original's order (event ids 0x10..0x15): A, B, C, D, BANK-, BANK+ */
static const uint32_t key_button[KEYS] = { BTN_FS_A, BTN_FS_B, BTN_FS_C, BTN_FS_D, BTN_BANK_DOWN, BTN_BANK_UP };

/* the pairs (event ids 0x90, 0x91, 0x92, 0x94) and their entries */
static const struct {
    uint8_t a, b;
} pairs[4] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 4, 5 } };

static struct {
    uint8_t down, held, in_combo;           /* key bit masks */
    uint8_t switched;                       /* keys that switched functions while down (ALT_HOLD_MS) */
    uint8_t fired;                          /* keys whose press already ran when stepped on */
    uint8_t pending;                        /* ... runs COMBO_MS after, unless the pair's other key came */
    uint8_t again;                          /* keys stepped on as the preset key (preset_key), of preset again_index */
    int16_t again_index;
    uint32_t pressed_at[KEYS];
    uint32_t alt_at[KEYS];                  /* when a key was last used (key_used: an ALTERNATE key's auto off) */
    int alt_mode;                           /* the footswitch mode alt_at was last counted in */
    int combo;                              /* pair index while its keys are down, -1 */
    uint8_t combo_held;                     /* the pair's long press ran (its press does not on release) */
    int repeat_fn;                          /* function repeated while a key is held, 0 = none */
    uint32_t repeat_at;
    uint32_t tap_at;                        /* last tap tempo press, 0 = none */
    int tap_key;                            /* the key whose presses are taps (tap_hold) + 1, 0 = none */
    uint32_t tap_until;
} fs = { .combo = -1 };

static int key_of(const struct input_event *ev)
{
    if (ev->type == IN_TURN)
        return -1;
    for (int k = 0; k < KEYS; k++)
        if (key_button[k] == 1u << ev->id)
            return k;
    return -1;
}

/* key k was stepped on, let go, or pressed another way (a touch on its card, CTRL 1-4): its auto off counts from
   now */
static SDRAM_FUNC void key_used(int k)
{
    fs.alt_at[k] = time_ms();
}

int footswitch_mode_bit(const struct ui_ctx *ui)
{
    return ui->scene_mode ? CM_SCENE : ui->stomp_mode ? CM_STOMP : CM_PRESET;
}

static void load(struct ui_ctx *ui, int index)
{
    ui_load_preset((index % PRESET_COUNT + PRESET_COUNT) % PRESET_COUNT);
}

void footswitch_tap(struct ui_ctx *ui)
{
    uint32_t now = time_ms();
    uint32_t dt = now - fs.tap_at;
    int first = fs.tap_at == 0;
    fs.tap_at = now ? now : 1;
    if (first || !dt)
        return;
    uint32_t bpm = 60000u / dt;
    if (bpm < 30)                           /* a pause: this press starts a new count */
        return;
    bpm = bpm < 40 ? 40 : bpm > 300 ? 300 : bpm;
    char text[32];
    if (tempo_set(ui->rig, ui->globals, (int)bpm, TEMPO_TAP))
        lv_snprintf(text, sizeof text, T(MSG_SYS_TEMPO_BPM), (int)bpm);
    else
        lv_snprintf(text, sizeof text, "%s", T(MSG_SYS_TEMPO_MIDI));
    ui_toast(text);
}

/* Tap tempo on a long press: a hold is too slow to tap with (0.7 s each), so after one the key's presses are the
   taps, in place of what they do, until TAP_MS pass without one or another footswitch is stepped on. `group`: the
   key whose long press links ran (key, or the preset key). Called before they run. */
static SDRAM_FUNC void tap_hold(struct ui_ctx *ui, int key, int group, int mode)
{
    const struct control *l = control_first(ui->rig, group, mode, 1, CA_FN);
    if (ui->learned || !l || l->arg != FSF_TAP)
        return;
    fs.tap_key = key + 1;
    fs.tap_until = time_ms() + TAP_MS;
    fs.tap_at = 0;
    char text[32];
    lv_snprintf(text, sizeof text, T(MSG_SYS_TEMPO_BPM), rig_tempo(ui->rig));
    ui_toast(text);
}

/* key stepped on: 1 = it was a tap (its release and hold are then nobody's: the key is not marked down) */
static SDRAM_FUNC int tap_step(struct ui_ctx *ui, int key)
{
    uint32_t now = time_ms();
    if (ui->learned || fs.tap_key != key + 1 || (int32_t)(fs.tap_until - now) <= 0) {
        fs.tap_key = 0;
        return 0;
    }
    fs.tap_until = now + TAP_MS;
    footswitch_tap(ui);
    return 1;
}

/* key let go: after the long press the time to the first tap counts from here, and that tap starts the count */
static SDRAM_FUNC void tap_release(int key)
{
    if (fs.tap_key != key + 1)
        return;
    fs.tap_until = time_ms() + TAP_MS;
    fs.tap_at = 0;
}

void footswitch_set_mode(struct ui_ctx *ui, int mode)
{
    ui->stomp_mode = mode == FS_MODE_STOMP;
    ui->scene_mode = mode == FS_MODE_SCENE;
    ui->rig->scene_mode = (uint8_t)ui->scene_mode;
    /* the mode the pedal starts in: stomp / preset in the globals like the original (FUN_00033B7C), scene mode
       in waveod's settings (the original knows only the first two) */
    int scene = mode == FS_MODE_SCENE;
    if (ui->settings->scene_mode != scene) {
        ui->settings->scene_mode = (uint8_t)scene;
        settings_touch();
    }
    if (!scene && ui->globals->fs_group != (mode == FS_MODE_STOMP ? FS_STOMP : FS_PRESET)) {
        ui->globals->fs_group = mode == FS_MODE_STOMP ? FS_STOMP : FS_PRESET;
        globals_touch();
    }
}

int footswitch_mode(const struct ui_ctx *ui)
{
    return ui->scene_mode ? FS_MODE_SCENE : ui->stomp_mode ? FS_MODE_STOMP : FS_MODE_PRESET;
}

void footswitch_scene(struct ui_ctx *ui, int n)
{
    if (rig_scene(ui->rig, n) != 0)
        return;
    if (ui->current != SCR_SCENE) {
        char name[SCENE_NAME_LEN + 1];
        rig_scene_name(ui->rig, n, name);
        ui_toast(name);
    }
    ui_changed();
}

/* The preset key (CK_AGAIN): the footswitch of the preset that plays, stepped on again. Its press links run through
   the key's function (FSF_PRESET_A.., run below), from any key or MIDI; its long press and while held links belong to
   the key itself (footswitch_input, A-D and BANK only). The key's own function among its links would come back here
   for ever: once. */
static void preset_key_press(struct ui_ctx *ui, int hold)
{
    static uint8_t busy;
    if (busy)
        return;
    busy = 1;
    int n = control_press(ui->rig, CK_AGAIN, CM_ALL, hold, footswitch_link, ui);
    busy = 0;
    if (n) {
        leds_preset_ctrl(ui->rig->index % 4);
        ui_changed();
    }
}

/* key k's press is the function of the preset that plays: stepping on it is the preset key */
static int preset_key(struct ui_ctx *ui, int k, int mode)
{
    if (k >= KEYS || mode != CM_PRESET)
        return 0;
    const struct control *l = control_first(ui->rig, k, mode, 0, CA_FN);
    return l && l->arg == FSF_PRESET_A + ui->rig->index % 4;
}

/* the preset key has a long press (holding an ADSR's gate it has none, like a footswitch) */
static int preset_key_holds(struct ui_ctx *ui)
{
    return control_count(ui->rig, CK_AGAIN, CM_ALL, 1, CA_NONE) && !control_gates(ui->rig, CK_AGAIN, CM_ALL);
}

/* its while held links, as key `bit` (stepped on as the preset key: fs.again) goes down or up; on another preset by
   now it is that no more, and going up only the gates it holds end */
static void preset_key_moment(struct ui_ctx *ui, uint8_t bit, int down)
{
    struct rig *r = ui->rig;
    if (!(fs.again & bit))
        return;
    if (!down || r->index != fs.again_index)
        fs.again &= (uint8_t)~bit;
    if (r->index != fs.again_index) {
        if (!down)
            mods_key_up(CK_AGAIN);
        return;
    }
    if (control_moment(r, CK_AGAIN, CM_ALL, down, footswitch_link, ui))
        ui_changed();
}

/* one footswitch function (FUN_0002693C) */
static void run(struct ui_ctx *ui, int fn)
{
    struct rig *r = ui->rig;
    int index = r->index;
    switch (fn) {
    case FSF_NONE:
        return;
    case FSF_TUNER:
        if (ui->current != SCR_TUNER)
            ui_open_tuner();
        return;
    case FSF_TAP:
        footswitch_tap(ui);
        return;
    case FSF_BANK_UP:
    case FSF_BANK_DOWN: {
        int d = fn == FSF_BANK_UP ? 1 : -1;
        /* WAIT (FUN_0001BBD0): the bank screen; while it is shown (also the repeats of a held key) its bank moves */
        if (ui->current == SCR_BANK || ui->globals->bank_select == BANK_WAIT)
            ui_bank(d);
        else
            load(ui, index + 4 * d);
        return;
    }
    case FSF_PRESET_UP:
        load(ui, index + 1);
        return;
    case FSF_PRESET_DOWN:
        load(ui, index - 1);
        return;
    case FSF_EXP_AB:
        rig_exp_group(r, !r->preset.exp_group);
        ui_toast(r->preset.exp_group ? "EXP 1: B" : "EXP 1: A");
        ui_changed();
        return;
    case FSF_MODE:                          /* preset -> stomp -> scenes -> preset */
        ui_set_mode((footswitch_mode(ui) + 1) % 3);
        return;
    case FSF_LOOPER:
        ui_go(SCR_LOOPER);
        return;
    case FSF_BANK_MENU:                     /* the original's bank screen (function 0x11), on the bank playing */
        if (ui->current == SCR_BANK)
            ui_back();
        else
            ui_bank(0);
        return;
    case FSF_DRUM:
        if (!drums_available()) {
            ui_toast(T(MSG_SYS_DRUMS_MISSING));
            return;
        }
        drums_play(!drums_playing());
        ui_toast(T(drums_playing() ? MSG_SYS_DRUMS_ON : MSG_SYS_DRUMS_STOPPED));
        ui_changed();
        return;
    case FSF_DRUM_NEXT:
    case FSF_DRUM_PREV: {
        int d = fn == FSF_DRUM_NEXT ? 1 : -1, user = drum_user_selected();
        if (user >= 0) {                    /* MEUS RITMOS: the next imported one */
            struct drum_user_info info;
            int next = drum_user_step(user, d);
            if (next >= 0 && drum_user_select(next) == 0 && drum_user_info(next, &info) == 0)
                ui_toast(info.name);
        } else {
            globals_set_drum_pattern(ui->globals, globals_drum_pattern(ui->globals) + d);
            ui_toast(drum_pattern_names[globals_drum_pattern(ui->globals)]);
        }
        ui_changed();
        return;
    }
    default:
        break;
    }
    if (fn >= FSF_CTRL1 && fn <= FSF_CTRL4) {   /* the external footswitches, MIDI CC 71-74: stomp key A-D */
        key_used(fn - FSF_CTRL1);
        if (control_press(r, fn - FSF_CTRL1, CM_STOMP, 0, footswitch_link, ui))
            ui_changed();
    } else if (fn >= FSF_PRESET_A && fn <= FSF_PRESET_D) {
        int target = index / 4 * 4 + fn - FSF_PRESET_A;
        if (target != index)
            load(ui, target);
        else
            preset_key_press(ui, 0);        /* the active preset again */
    } else if (fn >= FSF_SLOT1 && fn <= FSF_SLOT12) {
        rig_toggle(r, fn - FSF_SLOT1);
        ui_changed();
    } else if (fn == FSF_EQ_NEXT || fn == FSF_EQ_PREV || (fn >= FSF_EQ_1 && fn <= FSF_EQ_10)) {
        int ok = fn >= FSF_EQ_1 ? eq_profile_select(fn - FSF_EQ_1) : eq_profile_step(fn == FSF_EQ_NEXT ? 1 : -1);
        if (ok < 0) {                       /* the playing one could not be written: it stays, and says so */
            ui_toast(T(MSG_EQ_SAVE_FAILED));
            return;
        }
        char name[EQ_PROFILE_NAME + 1], text[48];
        eq_profile_name(eq_profile_active(), name);
        lv_snprintf(text, sizeof text, T(MSG_FSKEYS_EQ_TOAST), eq_profile_active() + 1, name);
        ui_toast(text);
        ui_changed();
    }
}

/* a function or a scene of a pressed key */
void footswitch_link(void *ctx, const struct control *link)
{
    struct ui_ctx *ui = ctx;
    if (link->action == CA_FN) {
        run(ui, link->arg);
    } else if (link->action == CA_SCENE) {
        int n = rig_scene_active(ui->rig);
        n = link->arg == SCENE_NEXT ? n + 1 : link->arg == SCENE_PREV ? n - 1 : link->arg;
        footswitch_scene(ui, (n % SCENE_COUNT + SCENE_COUNT) % SCENE_COUNT);
    }
}

/* key's press (or long press) group in the current mode; while learning (ui_learn) the key is only told */
static void press(struct ui_ctx *ui, int key, int hold)
{
    if (ui->learned) {
        ui_learn_fn fn = ui->learned;
        ui->learned = 0;
        fn(ui, key, hold);
        return;
    }
    if (control_press(ui->rig, key, footswitch_mode_bit(ui), hold, footswitch_link, ui))
        ui_changed();
}

static void moment(struct ui_ctx *ui, int key, int down)
{
    if (ui->learned)
        return;
    if (control_moment(ui->rig, key, footswitch_mode_bit(ui), down, footswitch_link, ui))
        ui_changed();
}

void footswitch_run(struct ui_ctx *ui, int fn)
{
    run(ui, fn);
}

static int repeats(int fn)
{
    return fn == FSF_BANK_UP || fn == FSF_BANK_DOWN || fn == FSF_PRESET_UP || fn == FSF_PRESET_DOWN;
}

/* A press runs when the key is let go: until then it may still become a long press, a pair or (an ALTERNATE key)
   the switch to its other function. A key that can be none of these (FREE, no long press links, in no pair with
   links) acts when stepped on; one in a pair with links COMBO_MS later, unless the pair's other key came. */
static int in_live_pair(struct ui_ctx *ui, int k, int mode)
{
    for (int c = 0; c < 4; c++)
        if ((pairs[c].a == k || pairs[c].b == k) && control_count(ui->rig, CK_COMBO + c, mode, 0, CA_NONE))
            return 1;
    return 0;
}

/* a key holding an ADSR's gate has no long press (control_gates); the preset key's long press is the key's too */
static int no_long_press(struct ui_ctx *ui, int k, int mode)
{
    if (control_gates(ui->rig, k, mode))
        return 1;
    return !control_count(ui->rig, k, mode, 1, CA_NONE) && !(preset_key(ui, k, mode) && preset_key_holds(ui));
}

static int acts_when_down(struct ui_ctx *ui, int k, int mode)
{
    return !ui->learned && !control_alternate(ui->rig, k, mode) && no_long_press(ui, k, mode);
}

SDRAM_FUNC int footswitch_acts_late(struct ui_ctx *ui, int k, int mode)
{
    if (k < 0 || k >= KEYS)
        return FS_LATE_NONE;
    if (control_alternate(ui->rig, k, mode))
        return FS_LATE_SECOND;
    if (!no_long_press(ui, k, mode))
        return FS_LATE_HOLD;
    return in_live_pair(ui, k, mode) ? FS_LATE_PAIR : FS_LATE_NONE;
}

static struct {
    uint8_t down, held, fired;              /* bit n: external footswitch n */
} ext;

/* an external footswitch's press group is in a table (the preset's, CA_NOTHING too, or the global one) */
static int ext_linked(struct ui_ctx *ui, int key, int mode)
{
    const struct preset_controls *c = control_table(ui->rig, key, mode, 0);
    for (int i = 0; i < c->count; i++)
        if (c->c[i].key == key && (c->c[i].modes & mode) && c->c[i].when != CW_HOLD)
            return 1;
    return 0;
}

/* external footswitch n's input: 1 when it is one (CK_EXT1 + n is its key), else -1 */
static int ext_of(const struct input_event *ev)
{
    if (ev->type == IN_TURN || (1u << ev->id != BTN_EXT1 && 1u << ev->id != BTN_EXT2))
        return -1;
    return 1u << ev->id == BTN_EXT2;
}

/* The EXP 2 jack's footswitches, when the jack is set for them (FS 2: two footswitches). Keys of the control table
   in every mode (CK_EXT1 / CK_EXT2), pressed like A-D: the press group when stepped on if the key has no long
   press, else on release short of one; the long press group when held; the while held links while down. A key
   without press links runs its global function (GLOBAL › EXT. FS 1 / 2) on release, as the original does. */
static int external(struct ui_ctx *ui, const struct input_event *ev)
{
    int n = ext_of(ev);
    if (n < 0)
        return 0;
    const struct globals *g = ui->globals;
    if (g->exp2_jack == EXP2_PEDAL || (n == 1 && g->exp2_jack != EXP2_TWO_SWITCHES))
        return 1;                           /* the jack takes a pedal, or one footswitch only */
    int key = CK_EXT1 + n, mode = footswitch_mode_bit(ui);
    uint8_t bit = (uint8_t)(1u << n);
    if (ev->type == IN_PRESS) {
        if (ui->learned) {                  /* learning: the key, nothing else */
            press(ui, key, 0);
            return 1;
        }
        if (tap_step(ui, key))
            return 1;
        ext.down |= bit;
        ext.held &= (uint8_t)~bit;
        ext.fired &= (uint8_t)~bit;
        moment(ui, key, 1);
        if (control_count(ui->rig, key, mode, 0, CA_NONE) && no_long_press(ui, key, mode)) {
            ext.fired |= bit;
            press(ui, key, 0);
        }
        return 1;
    }
    if (!(ext.down & bit))
        return 1;                           /* pressed on a screen that took it, or while learning */
    if (ev->type == IN_HOLD) {
        ext.held |= bit;
        if (!no_long_press(ui, key, mode)) {
            tap_hold(ui, key, key, mode);
            press(ui, key, 1);
        }
        return 1;
    }
    if (ev->type == IN_RELEASE) {
        ext.down &= (uint8_t)~bit;
        tap_release(key);
        moment(ui, key, 0);
        if ((ext.fired & bit) || ((ext.held & bit) && !no_long_press(ui, key, mode)))
            ;                               /* ran when stepped on, or its long press ran */
        else if (ext_linked(ui, key, mode))
            press(ui, key, 0);
        else
            run(ui, g->ext_fn[n]);          /* no links: the global function */
    }
    return 1;
}

int footswitch_input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (external(ui, ev))
        return 1;
    int k = key_of(ev);
    if (k < 0)
        return 0;
    uint8_t bit = (uint8_t)(1u << k);
    uint32_t now = time_ms();

    if (ev->type == IN_PRESS) {
        if (tap_step(ui, k))
            return 1;
        fs.down |= bit;
        fs.held &= (uint8_t)~bit;
        fs.switched &= (uint8_t)~bit;
        fs.fired &= (uint8_t)~bit;
        fs.pending &= (uint8_t)~bit;
        fs.pressed_at[k] = now;
        key_used(k);
        fs.again &= (uint8_t)~bit;
        /* (told before anything of this press runs: a preset this very step loads is not stepped on again) */
        if (!ui->learned && preset_key(ui, k, footswitch_mode_bit(ui))) {
            fs.again |= bit;
            fs.again_index = (int16_t)ui->rig->index;
        }
        moment(ui, k, 1);
        preset_key_moment(ui, bit, 1);
        for (int c = 0; c < 4 && fs.combo < 0; c++) {
            int other = pairs[c].a == k ? pairs[c].b : pairs[c].b == k ? pairs[c].a : -1;
            if (other >= 0 && (fs.down & (1u << other)) && !(fs.held & (1u << other)) &&
                now - fs.pressed_at[other] < COMBO_MS) {
                fs.combo = c;
                fs.combo_held = 0;
                fs.in_combo = (uint8_t)(1u << pairs[c].a | 1u << pairs[c].b);
                moment(ui, CK_COMBO + c, 1);
            }
        }
        int mode = footswitch_mode_bit(ui);
        if (!(fs.in_combo & bit) && acts_when_down(ui, k, mode)) {
            if (in_live_pair(ui, k, mode)) {
                fs.pending |= bit;
            } else {
                fs.fired |= bit;
                press(ui, k, 0);
            }
        }
        return 1;
    }
    if (!(fs.down & bit))
        return 1;                           /* pressed on a screen that took it (footswitch_skip): not ours */
    if (ev->type == IN_HOLD) {
        fs.held |= bit;
        if (fs.in_combo & bit) {            /* a held pair: its long press links, once (none: its press on release) */
            int c = fs.combo, mode = footswitch_mode_bit(ui);
            if (c >= 0 && !fs.combo_held && !ui->learned && control_count(ui->rig, CK_COMBO + c, mode, 1, CA_NONE)) {
                fs.combo_held = 1;
                press(ui, CK_COMBO + c, 1);
            }
            return 1;
        }
        if (!ui->learned && control_alternate(ui->rig, k, footswitch_mode_bit(ui)))
            return 1;                       /* ALTERNATE: holding it switches functions (ALT_HOLD_MS), no long press */
        if (!ui->learned && control_gates(ui->rig, k, footswitch_mode_bit(ui)))
            return 1;                       /* held for an ADSR's gate: no long press */
        if ((fs.again & bit) && !ui->learned && ui->rig->index == fs.again_index && preset_key_holds(ui)) {
            tap_hold(ui, k, CK_AGAIN, CM_ALL);
            preset_key_press(ui, 1);        /* the preset key's long press, in place of the footswitch's own (without
                                               one the footswitch's runs, from the factory the preset's function:
                                               the preset key's press) */
            return 1;
        }
        const struct control *l = control_first(ui->rig, k, footswitch_mode_bit(ui), 1, CA_FN);
        int fn = l && !ui->learned ? l->arg : FSF_NONE;
        tap_hold(ui, k, k, footswitch_mode_bit(ui));
        press(ui, k, 1);
        if (repeats(fn)) {
            fs.repeat_fn = fn;
            fs.repeat_at = now + REPEAT_MS;
        }
        return 1;
    }
    if (ev->type == IN_RELEASE) {
        int mode = footswitch_mode_bit(ui);
        fs.down &= (uint8_t)~bit;
        key_used(k);
        tap_release(k);
        fs.repeat_fn = 0;
        if (!(fs.switched & bit))           /* (switched: an ALTERNATE key, without momentary links) */
            moment(ui, k, 0);
        preset_key_moment(ui, bit, 0);
        uint8_t fired = fs.fired & bit;
        fs.fired &= (uint8_t)~bit;
        fs.pending &= (uint8_t)~bit;
        if (fs.in_combo & bit) {
            fs.in_combo &= (uint8_t)~bit;
            if (!fs.in_combo && fs.combo >= 0) {
                int c = fs.combo;
                uint8_t pair = (uint8_t)(1u << pairs[c].a | 1u << pairs[c].b);
                fs.combo = -1;
                moment(ui, CK_COMBO + c, 0);
                if (!fs.combo_held)         /* also held longer than a long press, when the pair has none (the
                                               original: up to 1.5 s, its long press) */
                    press(ui, CK_COMBO + c, 0);
                fs.combo_held = 0;
                fs.held &= (uint8_t)~pair;
            }
            return 1;
        }
        if ((fs.switched & bit) || fired)
            ;                               /* switched functions, or the press ran when stepped on */
        else if (!(fs.held & bit) || (!ui->learned && control_alternate(ui->rig, k, mode)))
            press(ui, k, 0);                /* ALTERNATE: let go short of ALT_HOLD_MS, a press however long */
        fs.held &= (uint8_t)~bit;
        fs.switched &= (uint8_t)~bit;
        return 1;
    }
    return 0;
}

void footswitch_skip(struct ui_ctx *ui, const struct input_event *ev)
{
    int n = ext_of(ev);
    if (n >= 0 && ev->type != IN_HOLD) {    /* an external footswitch: a while held link it started still ends */
        uint8_t bit = (uint8_t)(1u << n);
        if (ev->type == IN_RELEASE && (ext.down & bit))
            moment(ui, CK_EXT1 + n, 0);
        ext.down &= (uint8_t)~bit;
        return;
    }
    int k = key_of(ev);
    if (k < 0 || ev->type == IN_HOLD)
        return;
    uint8_t bit = (uint8_t)(1u << k);
    if (ev->type == IN_RELEASE && (fs.down & bit) && !(fs.switched & bit))
        moment(ui, k, 0);                   /* a momentary link its press started still ends */
    if (ev->type == IN_RELEASE)
        preset_key_moment(ui, bit, 0);
    fs.again &= (uint8_t)~bit;
    if (fs.down & bit)
        fs.repeat_fn = 0;
    fs.down &= (uint8_t)~bit;
    fs.held &= (uint8_t)~bit;
    fs.switched &= (uint8_t)~bit;
    fs.fired &= (uint8_t)~bit;
    fs.pending &= (uint8_t)~bit;
    if ((fs.in_combo & bit) && fs.combo >= 0)
        moment(ui, CK_COMBO + fs.combo, 0);     /* a screen took one of the pair's keys: the pair ends */
    fs.in_combo &= (uint8_t)~bit;
    if (!fs.in_combo) {
        fs.combo = -1;
        fs.combo_held = 0;
    }
}

/* an ALTERNATE key held ALT_HOLD_MS: it plays its other function from now on, across presets */
static SDRAM_FUNC void alt_tick(struct ui_ctx *ui, uint32_t now)
{
    int mode = footswitch_mode_bit(ui);
    if (mode != fs.alt_mode) {              /* another footswitch mode: the keys' auto off counts from now */
        fs.alt_mode = mode;
        for (int k = 0; k < KEYS; k++)
            fs.alt_at[k] = now;
    }
    for (int k = 0; k < KEYS; k++) {
        uint8_t bit = (uint8_t)(1u << k);
        if (fs.down & bit)
            fs.alt_at[k] = now;             /* a key held is a key in use */
        else if (!ui->learned && control_alt_auto_due(ui->rig, k, mode, now - fs.alt_at[k])) {
            /* auto off: switched to the second function, not stepped on for the key's seconds: the first again */
            control_alt_flip(ui->rig, k);
            char text[48];
            lv_snprintf(text, sizeof text, T(MSG_FS_ALT_OFF), ui_key_name(k));
            ui_toast(text);
            ui_changed();
            continue;
        }
        if (!(fs.down & bit) || (fs.switched & bit) || (fs.in_combo & bit) || ui->learned ||
            now - fs.pressed_at[k] < ALT_HOLD_MS || !control_alternate(ui->rig, k, mode))
            continue;
        if (!control_alt_ready(ui->rig, k, mode))
            continue;                       /* the other function is empty: not switched to (a press when let go) */
        fs.switched |= bit;
        control_alt_flip(ui->rig, k);
        char text[48];
        lv_snprintf(text, sizeof text, T(control_alt(ui->rig, k, mode) ? MSG_FS_ALT_ON : MSG_FS_ALT_OFF),
                    ui_key_name(k));
        ui_toast(text);
        ui_changed();
    }
}

SDRAM_FUNC void footswitch_press(struct ui_ctx *ui, int key)
{
    if (key < 0 || key >= KEYS)
        return;
    key_used(key);
    press(ui, key, 0);
}

/* the keys in a pair with links: their press COMBO_MS after they were stepped on, unless the pair formed */
static void pending_tick(struct ui_ctx *ui, uint32_t now)
{
    for (int k = 0; k < KEYS; k++) {
        uint8_t bit = (uint8_t)(1u << k);
        if (!(fs.pending & bit))
            continue;
        if (!(fs.down & bit) || (fs.in_combo & bit)) {
            fs.pending &= (uint8_t)~bit;
        } else if (now - fs.pressed_at[k] >= COMBO_MS) {
            fs.pending &= (uint8_t)~bit;
            fs.fired |= bit;
            press(ui, k, 0);
        }
    }
}

void footswitch_tick(struct ui_ctx *ui)
{
    pending_tick(ui, time_ms());
    alt_tick(ui, time_ms());
    if (fs.repeat_fn && (int32_t)(time_ms() - fs.repeat_at) >= 0) {
        fs.repeat_at += REPEAT_MS;
        run(ui, fs.repeat_fn);
    }
}
