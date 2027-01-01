/*
 * Settings (GLOBAL), in the rounded style (ui/theme.h), as two columns: the eight groups at the left, the selected one
 * in the accent's colour, and its settings at the right, one per row with the name and the value in full, six in view
 * (the others scroll). The white ring is on the row the knobs change; its value is in the accent's colour, with a bar
 * for its place in the range (a pedal's row always has the bar: where the pedal is now). A row with > opens a screen
 * of its own: the jacks' volumes (scr_volumes.c), the output EQ, the latency test, the tuner, the pedals' calibration,
 * the global links. The bar's second line says what the knobs do there, or on such a row "EQ curve · push MENU to
 * open".
 *
 * Two kinds of settings: the original's global settings (input, AUX IN, cabinets on the outputs, global EQ, MIDI,
 * USB; record 0, shared with the stock firmware) and waveod's own (tuner, display, touch, the processor's clock).
 * About, the last group: the version, the processor (temperature, the highest since start-up, clock), the faster clock
 * (a warning and TURBO typed first), the bootloader's protection, the diagnostics panel, the clocks of the processor,
 * the memory and the flash, and the crash test.
 *
 * Controls: MENU turns = row, on into the next group past a group's end; MENU press = step the value, open the row's
 * screen or run the crash test chosen; knob 1 = group, knobs 2 and 3 = the row's value; EXIT or GLOBAL = back (the
 * diagnostics panel first), EFX = the chain tab (not while the diagnostics panel is shown). Touch: tap a group = its
 * settings; tap a row = MENU press on it; drag it sideways = its value, up / down = scroll; hold it 2 s = its saved
 * value again (model/setting_restore.h).
 * Changes apply at once and are written to the flash when the screen is left.
 */
#include "engine/latency.h"
#include "model/globals.h"
#include "model/setting_restore.h"
#include "platform/audio.h"
#include "platform/clocks.h"
#include "platform/flash.h"
#include "model/settings.h"
#include "model/sysmon.h"
#include "platform/platform.h"
#include "platform/safety.h"
#include "ui/diag_panel.h"
#include "ui/images/icons.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "fw/wv_theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

/* The built-in themes, then the custom ones waveod Studio stored: picked here, made only there. */
static uint8_t theme_step(uint8_t theme, int d)
{
    uint8_t list[THEME_COUNT + WV_THEMES];
    int n = 0, at = 0;
    for (int i = 0; i < THEME_COUNT + WV_THEMES; i++) {
        int v = i < THEME_COUNT ? i : WV_THEME_FIRST + i - THEME_COUNT;
        if (i >= THEME_COUNT && !wv_theme_get(i - THEME_COUNT))
            continue;
        if (v == theme)
            at = n;
        list[n++] = (uint8_t)v;
    }
    return list[((at + d) % n + n) % n];
}

static void theme_name(uint8_t theme, char *out, unsigned size)
{
    const uint8_t *r = theme >= WV_THEME_FIRST ? wv_theme_get(theme - WV_THEME_FIRST) : 0;
    if (r)
        lv_snprintf(out, size, "%.*s", r[2], (const char *)r + 3);
    else
        lv_snprintf(out, size, "%s", T(MSG_SETTINGS_THEME_DARK + (theme < THEME_COUNT ? theme : 0)));
}

#ifndef WAVEOD_VERSION
#define WAVEOD_VERSION "dev"
#endif

#define BODY_Y    (UI_TOPBAR_H + 2)
#define RAIL_W    130                       /* the groups' card */
#define RAIL_PAD  3
#define RAIL_ROW  24
#define ICON      22
#define ICON_X    6
#define RAIL_TX   (ICON_X + ICON + 6)
#define LIST_X    (UI_GUTTER + RAIL_W + UI_GAP)
#define LIST_W    (UI_W - UI_GUTTER - LIST_X)
#define ROW_H     36
#define VIS       6                         /* settings in view */
#define ROW_W     (LIST_W - LIST_COL_PAD - LIST_COL_END - 2 * LIST_COL_RING)    /* inside a row's ring */
#define ROW_IN_H  (ROW_H - 2 * LIST_COL_RING)
#define ROW_PAD   8                         /* a row's texts from its ends */
#define TEXT_GAP  10                        /* between a name and its value, at least */
#define CARET     12
#define CARET_GAP 5
#define BAR_W     80
#define BAR_H     3
#define BAR_Y     (ROW_IN_H - 6)
#define DRAG_PX   24                        /* finger travel per step */

enum row {
    R_TUNER, R_A4, R_TUNER_OUT, R_TUNER_VIEW, R_INPUT_LEVEL, R_INPUT_MODE, R_AUX, R_CABS, R_USB_MODE, R_USB_REC, R_USB_WET,
    R_USB_AUX, R_USB_MON, R_MIDI_SOURCE, R_MIDI_TRS, R_MIDI_USB, R_CLOCK_SOURCE, R_CLOCK_OUT, R_EQ, R_EQ_EDIT,
    R_TEMPO, R_EXP1_CAL, R_EXP2_CAL, R_EXP2_JACK, R_EXT1, R_EXT2, R_CONTROLS, R_CAB_ENGINE, R_SPILL, R_SCENE_EDIT,
    R_SCENE_VIEW, R_BRIGHTNESS, R_CURSOR, R_LANGUAGE, R_THEME, R_LATENCY, R_CPU_TEMP, R_CPU_CLOCK, R_BOOT_LOCK, R_CLOCKS, R_DIAG,
    R_SAFETY_TEST, R_VERSION, R_BANK_SELECT, R_STANDBY, R_TUNER_STRUM, R_AUTO_CAB, R_VOLUMES, R_BOOT_ANIM, R_STOMP_VIEW, R_SLEEP,
    R_DEEP, R_DEEP_SOUND, R_AWAKE, R_DEEP_LIGHT, R_HOLD, R_LOCK, R_COUNT
};

/* the settings' names (Pedal 1 / 2 and the clocks' line: title()) */
static const uint16_t titles[R_COUNT] = {
    [R_TUNER] = MSG_FSKEYS_FN_TUNER,
    [R_EQ_EDIT] = MSG_SETTINGS_EQ_CURVE,
    [R_A4] = MSG_SETTINGS_A4,
    [R_TUNER_OUT] = MSG_SETTINGS_TUNER_OUT,
    [R_TUNER_VIEW] = MSG_SETTINGS_TUNER_VIEW,
    [R_TUNER_STRUM] = MSG_SETTINGS_TUNER_STRUM,
    [R_INPUT_LEVEL] = MSG_SETTINGS_INPUT_LEVEL,
    [R_INPUT_MODE] = MSG_SETTINGS_INPUT_MODE,
    [R_AUX] = MSG_SETTINGS_AUX,
    [R_CABS] = MSG_SETTINGS_CABS,
    [R_USB_MODE] = MSG_SETTINGS_USB_MODE,
    [R_USB_REC] = MSG_SETTINGS_USB_REC,
    [R_USB_WET] = MSG_SETTINGS_USB_WET,
    [R_USB_AUX] = MSG_SETTINGS_USB_AUX,
    [R_USB_MON] = MSG_SETTINGS_USB_MON,
    [R_MIDI_SOURCE] = MSG_SETTINGS_MIDI_IN,
    [R_MIDI_TRS] = MSG_SETTINGS_MIDI_TRS,
    [R_MIDI_USB] = MSG_SETTINGS_MIDI_USB,
    [R_CLOCK_SOURCE] = MSG_SETTINGS_CLOCK_SOURCE,
    [R_CLOCK_OUT] = MSG_SETTINGS_CLOCK_OUT,
    [R_EQ] = MSG_MENU_CARD_EQ,
    [R_TEMPO] = MSG_SETTINGS_TEMPO,
    [R_EXP2_JACK] = MSG_SETTINGS_EXP2_JACK,
    [R_EXT1] = MSG_SETTINGS_EXT1,
    [R_EXT2] = MSG_SETTINGS_EXT2,
    [R_CONTROLS] = MSG_SETTINGS_CONTROLS,
    [R_BRIGHTNESS] = MSG_SETTINGS_BRIGHTNESS,
    [R_CURSOR] = MSG_SETTINGS_CURSOR,
    [R_LANGUAGE] = MSG_SETTINGS_LANGUAGE,
    [R_THEME] = MSG_SETTINGS_THEME,
    [R_BOOT_ANIM] = MSG_SETTINGS_BOOT_ANIM,
    [R_CAB_ENGINE] = MSG_SETTINGS_CAB_ENGINE,
    [R_SPILL] = MSG_SETTINGS_SPILL,
    [R_SCENE_EDIT] = MSG_SETTINGS_SCENE_EDIT,
    [R_SCENE_VIEW] = MSG_SETTINGS_SCENE_VIEW,
    [R_STOMP_VIEW] = MSG_SETTINGS_STOMP_VIEW,
    [R_LATENCY] = MSG_SETTINGS_CARD_LATENCY,
    [R_CPU_TEMP] = MSG_SETTINGS_CPU_TEMP,
    [R_CPU_CLOCK] = MSG_SETTINGS_CPU_CLOCK,
    [R_BOOT_LOCK] = MSG_SETTINGS_BOOT_LOCK,
    [R_DIAG] = MSG_SETTINGS_DIAG,
    [R_SAFETY_TEST] = MSG_SETTINGS_SAFETY_TEST,
    [R_VERSION] = MSG_SETTINGS_VERSION,
    [R_BANK_SELECT] = MSG_SETTINGS_BANK_SELECT,
    [R_AUTO_CAB] = MSG_SETTINGS_AUTO_CAB,
    [R_STANDBY] = MSG_SETTINGS_STANDBY,
    [R_SLEEP] = MSG_SETTINGS_SLEEP,
    [R_DEEP] = MSG_SETTINGS_STANDBY_AFTER,
    [R_DEEP_SOUND] = MSG_SETTINGS_STANDBY_SOUND,
    [R_AWAKE] = MSG_SETTINGS_PLAYING_AWAKE,
    [R_DEEP_LIGHT] = MSG_SETTINGS_STANDBY_LIGHT,
    [R_HOLD] = MSG_SETTINGS_HOLD_TIME,
    [R_LOCK] = MSG_SETTINGS_STAGE_LOCK,
    [R_VOLUMES] = MSG_SETTINGS_VOLUMES,
};

static const char *title(int row, char *buf, unsigned size)
{
    if (row == R_EXP1_CAL || row == R_EXP2_CAL) {
        lv_snprintf(buf, size, T(MSG_SETTINGS_EXP_PEDAL), row == R_EXP2_CAL ? 2 : 1);
        return buf;
    }
    if (row == R_CLOCKS)
        return "CPU \xC2\xB7 RAM \xC2\xB7 flash";
    return T(titles[row]);
}

/* the groups: name, icon, settings from the top (-1 ends) */
#define GROUP_ROWS 8
enum group { G_AUDIO, G_TUNER, G_USB, G_MIDI, G_PEDALS, G_PRESETS, G_DISPLAY, G_POWER, G_ABOUT, GROUPS };
static const struct group_def {
    uint16_t name;                          /* enum i18n_msg */
    const lv_image_dsc_t *icon;
    int8_t rows[GROUP_ROWS];
} groups[GROUPS] = {
    [G_AUDIO] = { MSG_SETTINGS_CARD_AUDIO, &icon_g_io, { R_INPUT_MODE, R_INPUT_LEVEL, R_AUX, R_CABS, R_VOLUMES, R_EQ,
        R_EQ_EDIT, R_LATENCY } },
    [G_TUNER] = { MSG_FSKEYS_FN_TUNER, &icon_g_tuner, { R_A4, R_TUNER_OUT, R_TUNER_VIEW, R_TUNER_STRUM, R_TUNER, -1 } },
    [G_USB] = { MSG_SETTINGS_CARD_USB, &icon_g_usb, { R_USB_MODE, R_USB_REC, R_USB_MON, R_USB_WET, R_USB_AUX, -1 } },
    [G_MIDI] = { MSG_SETTINGS_CARD_MIDI, &icon_g_midi, { R_MIDI_SOURCE, R_MIDI_TRS, R_MIDI_USB, R_CLOCK_SOURCE,
        R_CLOCK_OUT, -1 } },
    [G_PEDALS] = { MSG_SETTINGS_CARD_PEDALS, &icon_g_exp, { R_EXP1_CAL, R_EXP2_CAL, R_EXP2_JACK, R_EXT1, R_EXT2,
        R_CONTROLS, -1 } },
    [G_PRESETS] = { MSG_SETTINGS_CARD_PRESETS, &icon_g_presets, { R_TEMPO, R_SPILL, R_SCENE_EDIT, R_CAB_ENGINE,
        R_BANK_SELECT, R_AUTO_CAB, -1 } },
    [G_DISPLAY] = { MSG_SETTINGS_CARD_DISPLAY, &icon_g_display, { R_BRIGHTNESS, R_LANGUAGE, R_THEME,
        R_SCENE_VIEW, R_STOMP_VIEW, R_CURSOR, R_BOOT_ANIM, -1 } },
    [G_POWER] = { MSG_SETTINGS_CARD_POWER, &icon_g_latency, { R_STANDBY, R_SLEEP, R_DEEP, R_DEEP_SOUND, R_AWAKE,
        R_DEEP_LIGHT, R_HOLD, R_LOCK } },
    [G_ABOUT] = { MSG_SETTINGS_CARD_SYSTEM, &icon_g_system, { R_VERSION, R_CPU_TEMP, R_CPU_CLOCK, R_BOOT_LOCK, R_DIAG,
        R_CLOCKS, R_SAFETY_TEST, -1 } },
};

static const uint16_t input_modes[3] = { MSG_SETTINGS_IN_ACOUSTIC, MSG_SETTINGS_IN_GUITAR, MSG_SETTINGS_IN_LINE };
/* the screen's timeout in seconds (globals.standby): never, then up to an hour; the original offers 5 min / 30 min /
   always on */
static const uint16_t standby_s[] = { 0, 60, 300, 600, 1800, 3600 };
#define STANDBY_CHOICES ((int)(sizeof standby_s / sizeof standby_s[0]))

/* the choice a stored value is at (one the original or the editor wrote may lie between two: the next one) */
static int standby_choice(unsigned s)
{
    int i = 0;
    while (i < STANDBY_CHOICES - 1 && standby_s[i] < s)
        i++;
    return i;
}

/* SLEEP in minutes (settings.sleep_min): never, then up to SETTINGS_SLEEP_MAX */
static const uint8_t sleep_min[] = { 0, 1, 5, 10, 30, SETTINGS_SLEEP_MAX };
#define SLEEP_CHOICES ((int)(sizeof sleep_min / sizeof sleep_min[0]))

/* as standby_choice: the editor may have written a time between two choices */
static int sleep_choice(unsigned m)
{
    int i = 0;
    while (i < SLEEP_CHOICES - 1 && sleep_min[i] < m)
        i++;
    return i;
}

static int hold_choice(uint8_t fs_hold)
{
    int tenths = (int)settings_hold_ms(fs_hold) / 100, i = 0;
    while (i < SETTINGS_HOLD_CHOICES - 1 && settings_hold_tenths[i] < tenths)
        i++;
    return i;
}

static const uint16_t exp2_jacks[3] = { MSG_SETTINGS_JACK_PEDAL, MSG_SETTINGS_JACK_FS1, MSG_SETTINGS_JACK_FS2 };

/* cabinets on the outputs, as one choice: index = no cab on L | no cab on R << 1 */
static const uint16_t cab_outputs[4] = { MSG_SETTINGS_CAB_BOTH, MSG_SETTINGS_CAB_R, MSG_SETTINGS_CAB_L,
                                         MSG_SETTINGS_CAB_NONE };
static const uint8_t cab_cycle[4] = { 0, 2, 1, 3 };     /* order of the choices: both, L only, R only, none */

/* USB recording channels 1 / 2: index = processed L | processed R << 1 */
static const uint16_t usb_wet[4] = { MSG_SETTINGS_WET_DD, MSG_SETTINGS_WET_WD, MSG_SETTINGS_WET_DW,
                                     MSG_SETTINGS_WET_WW };

/* MIDI (midi/midi.h): the original editor's lists (the TRS port is "the jack") */
static const uint16_t midi_sources[3] = { MSG_SETTINGS_MIDI_TRS_ONLY, MSG_SETTINGS_MIDI_USB_ONLY,
                                          MSG_SETTINGS_TRS_USB };
static const uint16_t clock_sources[5] = { MSG_SETTINGS_CLK_INTERNAL, MSG_SETTINGS_CLK_TRS, MSG_SETTINGS_CLK_USB,
                                           MSG_SETTINGS_CLK_EXTERNAL, MSG_SETTINGS_CLK_BOTH };

/* the clock out: off, the jack, USB, both */
static const char *clock_out_name(int i)
{
    switch (i & 3) {
    case 0:  return T(MSG_FSKEYS_OFF);
    case 1:  return T(MSG_SETTINGS_CLK_OUT_JACK);
    case 2:  return "USB";
    default: return T(MSG_SETTINGS_TRS_USB);
    }
}

/* deliberate failures (platform/safety.h): the pedal restarts and tells what happened; 0 = none chosen */
static const uint16_t safety_tests[4] = { MSG_SETTINGS_TEST_CHOOSE, MSG_SETTINGS_TEST_FAULT, MSG_SETTINGS_TEST_HANG,
                                          MSG_SETTINGS_TEST_HANG_NOIRQ };

/* the bootloader's write protection in the flash chip (platform/flash.h enum flash_lock) */
static const uint16_t boot_lock_names[4] = { MSG_SETTINGS_LOCK_NONE, MSG_SETTINGS_LOCK_ON, MSG_SETTINGS_LOCK_FAILED,
                                             MSG_SETTINGS_LOCK_UNSUPPORTED };

static struct {
    lv_obj_t *group[GROUPS], *icon[GROUPS], *name[GROUPS];
    struct list_col list;
    struct row_obj {
        lv_obj_t *value, *caret, *track, *fill;
        lv_obj_t *hold;                     /* where the "hold to restore" bar grows */
        uint32_t value_set;                 /* a hash of the text given (a cut label holds the dots) */
    } row[VIS];
    int sel;                                /* selected group */
    int cur, top;                           /* its row with the ring, the first one in view */
    int drag_start, drag_row;
    int test;                               /* the crash test offered */
    int exp_seen[2];                        /* pedal values shown */
    uint32_t lat_seen;
    uint32_t temp_seen;                     /* sysmon's seq shown */
} s SDRAM_BSS;

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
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

/* a label that may end in "...": set when the text is not the one given last */
static void set_hashed(lv_obj_t *l, uint32_t *set, const char *text)
{
    uint32_t h = list_col_hash(text);
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, text);
    }
}

static int group_rows(int g)
{
    int n = 0;
    while (n < GROUP_ROWS && groups[g].rows[n] >= 0)
        n++;
    return n;
}

/* the setting on row i of the selected group, -1 = none */
static int row_at(int i)
{
    return i >= 0 && i < group_rows(s.sel) ? groups[s.sel].rows[i] : -1;
}

/* ---------------------------------------------------------------- values */

static void change(struct ui_ctx *ui, int row, int d)
{
    struct settings *st = ui->settings;
    struct globals *g = ui->globals;
    switch (row) {
    case R_A4:
        st->a4 = (uint16_t)clamp(st->a4 + d, 430, 450);
        break;
    case R_TUNER_OUT:
        if (d)
            st->tuner_mute = !st->tuner_mute;
        break;
    case R_TUNER_VIEW:
        if (d)
            st->tuner_strobe = !st->tuner_strobe;
        break;
    case R_TUNER_STRUM:                     /* from the next time the tuner opens */
        if (d)
            st->tuner_mono = !st->tuner_mono;
        break;
    case R_INPUT_LEVEL:
        g->input_level = (int8_t)clamp(g->input_level + d, -20, 20);
        globals_apply(g);
        break;
    case R_INPUT_MODE:
        g->input_mode = (uint8_t)((g->input_mode + 3 + d % 3) % 3);
        globals_apply(g);
        break;
    case R_AUX:
        g->aux_level = (uint8_t)clamp(g->aux_level + d, 0, 100);
        globals_apply(g);
        break;
    case R_CABS: {
        int now = g->no_cab[0] | g->no_cab[1] << 1, i = 0;
        while (cab_cycle[i] != now)
            i++;
        int next = cab_cycle[((i + d) % 4 + 4) % 4];
        g->no_cab[0] = (uint8_t)(next & 1);
        g->no_cab[1] = (uint8_t)(next >> 1);
        globals_apply(g);
        break;
    }
    case R_USB_MODE:                        /* the computer sees the pedal again with the other configuration */
        if (d) {
            g->usb_mode = !g->usb_mode;
            globals_apply(g);
        }
        break;
    case R_USB_REC:
        g->usb_rec_level = (int8_t)clamp(g->usb_rec_level + d, -20, 20);
        globals_apply(g);
        break;
    case R_USB_MON:
        g->usb_mon_level = (int8_t)clamp(g->usb_mon_level + d, -20, 20);
        globals_apply(g);
        break;
    case R_USB_AUX:
        if (d) {
            g->usb_rec_aux = !g->usb_rec_aux;
            globals_apply(g);
        }
        break;
    case R_USB_WET: {
        int v = ((g->usb_rec_wet[0] | g->usb_rec_wet[1] << 1) + d % 4 + 4) % 4;
        g->usb_rec_wet[0] = (uint8_t)(v & 1);
        g->usb_rec_wet[1] = (uint8_t)(v >> 1);
        globals_apply(g);
        break;
    }
    case R_MIDI_SOURCE:
        g->midi_source = (uint8_t)(((g->midi_source < 3 ? g->midi_source : 2) + 3 + d % 3) % 3);
        globals_apply(g);
        break;
    case R_MIDI_TRS:
    case R_MIDI_USB: {
        int16_t *ch = &g->midi_channel[row == R_MIDI_USB];
        *ch = (int16_t)((((*ch >= 0 && *ch <= 16) ? *ch : 0) + 17 + d % 17) % 17);
        globals_apply(g);
        break;
    }
    case R_CLOCK_SOURCE:
        g->clock_source = (uint8_t)(((g->clock_source < 5 ? g->clock_source : 4) + 5 + d % 5) % 5);
        globals_apply(g);
        break;
    case R_CLOCK_OUT:
        g->clock_out = (uint8_t)(((g->clock_out & 3) + 4 + d % 4) % 4);
        globals_apply(g);
        break;
    case R_EQ:
        if (d) {
            g->eq_on = !g->eq_on;
            globals_apply(g);
        }
        break;
    case R_TEMPO: {
        /* off below 40 BPM; the effects follow it instead of the presets' tempo while it is on */
        int bpm = g->tempo_mode && g->bpm ? g->bpm : 39;
        bpm = clamp(bpm + d, 39, 300);
        if (!g->tempo_mode && d > 0)
            bpm = g->bpm ? g->bpm : ui->rig->preset.bpm;
        g->tempo_mode = bpm >= 40;
        if (bpm >= 40)
            g->bpm = (uint16_t)bpm;
        rig_set_global_tempo(ui->rig, g->tempo_mode ? g->bpm : 0);
        break;
    }
    case R_EXP2_JACK:
        g->exp2_jack = (uint8_t)((g->exp2_jack + 3 + d % 3) % 3);
        break;
    case R_EXT1:
    case R_EXT2:
        g->ext_fn[row == R_EXT2] = (int8_t)assign_fn_step(g->ext_fn[row == R_EXT2], d);
        break;
    case R_BANK_SELECT:                     /* WAIT: BANK - / + open the bank screen (scr_bank.c) */
        if (d)
            g->bank_select = g->bank_select == BANK_WAIT ? BANK_INSTANT : BANK_WAIT;
        break;
    case R_AUTO_CAB:                        /* an amp chosen takes its cabinet along (model/rig.c) */
        if (d)
            g->auto_cab = !g->auto_cab;
        break;
    case R_STANDBY:                         /* ui.c switches the backlight off */
        if (d)
            g->standby = standby_s[clamp(standby_choice(g->standby) + d, 0, STANDBY_CHOICES - 1)];
        break;
    case R_SLEEP:                           /* ui.c switches the backlight and the LEDs off */
        if (d)
            st->sleep_min = sleep_min[clamp(sleep_choice(st->sleep_min) + d, 0, SLEEP_CHOICES - 1)];
        break;
    case R_DEEP:
        if (d)
            st->standby_min = sleep_min[clamp(sleep_choice(st->standby_min) + d, 0, SLEEP_CHOICES - 1)];
        break;
    case R_DEEP_SOUND:
        if (d)
            st->standby_sound = !st->standby_sound;
        break;
    case R_AWAKE:
        if (d)
            st->playing_off = !st->playing_off;
        break;
    case R_DEEP_LIGHT:
        if (d)
            st->standby_dark = !st->standby_dark;
        break;
    case R_HOLD:
        if (d) {
            int to = settings_hold_tenths[clamp(hold_choice(st->fs_hold) + d, 0, SETTINGS_HOLD_CHOICES - 1)];
            st->fs_hold = (uint8_t)(to == 7 ? 0 : to);
        }
        break;
    case R_LOCK:                            /* on at once; off by MENU held (ui.c) */
        if (d > 0)
            ui_stage_lock();
        break;
    case R_BRIGHTNESS:
        st->brightness = (uint8_t)clamp(st->brightness + 10 * d, 10, 100);
        settings_apply(st);
        break;
    case R_CPU_CLOCK: {                     /* at once (settings_apply); a crash with it on turns it off */
        int to = clamp(st->cpu_clock + d, 0, SETTINGS_CPU_CHOICES - 1);
        if (!st->cpu_clock && to) {         /* the overclock going on: a warning, then TURBO typed (scr_name.c) */
            ui_name_turbo(to);
            break;
        }
        st->cpu_clock = (uint8_t)to;
        settings_apply(st);
        break;
    }
    case R_SPILL:                           /* from the next preset change */
        st->spill = (uint8_t)clamp(st->spill + d, 0, SETTINGS_SPILL_CHOICES - 1);
        settings_apply(st);
        break;
    case R_SCENE_EDIT:                      /* AUTO: a parameter turned while the scenes are in play joins them */
        if (d) {
            st->scene_manual = !st->scene_manual;
            ui->rig->scene_auto = !st->scene_manual;
        }
        break;
    case R_SCENE_VIEW:                      /* the scenes tab builds itself again when shown */
        st->scene_view = (uint8_t)((st->scene_view + SETTINGS_SCENE_VIEWS + d % SETTINGS_SCENE_VIEWS) % SETTINGS_SCENE_VIEWS);
        break;
    case R_STOMP_VIEW:                      /* the stomp tab builds itself again when shown */
        st->stomp_view = (uint8_t)((st->stomp_view + SETTINGS_STOMP_VIEWS + d % SETTINGS_STOMP_VIEWS) % SETTINGS_STOMP_VIEWS);
        break;
    case R_SAFETY_TEST:
        s.test = (s.test + 4 + d % 4) % 4;
        break;
    case R_CURSOR:
        if (d) {
            st->touch_cursor = !st->touch_cursor;
            gesture_cursor_set(st->touch_cursor);
        }
        break;
    case R_LANGUAGE:                        /* ui_tick builds every screen again in it */
        if (d) {
            st->language = (uint8_t)((st->language + LANG_COUNT + d % LANG_COUNT) % LANG_COUNT);
            settings_apply(st);
        }
        break;
    case R_THEME:                           /* ui_tick builds every screen again in its colours */
        if (d) {
            st->theme = theme_step(st->theme, d);
            settings_apply(st);
        }
        break;
    case R_BOOT_ANIM:                       /* from the next power-up */
        if (d)
            st->boot_anim_off = !st->boot_anim_off;
        break;
    case R_CAB_ENGINE:                      /* A / B: the preset reloads on the other engine */
        if (d) {
            st->cab_original = !st->cab_original;
            settings_apply(st);
            rig_rebuild(ui->rig);
        }
        break;
    case R_DIAG:
        if (d)
            diag_toggle();
        break;
    default:
        break;
    }
    ui->rev++;
}

/* a tap on the setting, or MENU on it */
static void activate(struct ui_ctx *ui, int row)
{
    switch (row) {
    case R_TUNER:
        ui_open_tuner();
        break;
    case R_EQ_EDIT:
        ui_go(SCR_EQ);
        break;
    case R_CONTROLS:
        ui_global_controls();
        break;
    case R_LATENCY:
        ui_go(SCR_LATENCY);
        break;
    case R_VOLUMES:
        ui_go(SCR_VOLUMES);
        break;
    case R_EXP1_CAL:
    case R_EXP2_CAL:
        ui->exp_cal = row == R_EXP2_CAL;
        ui_go(SCR_EXP_CAL);
        break;
    case R_SAFETY_TEST:
        if (!s.test)
            break;
        settings_save(ui->settings, &ui->rig->src);     /* the test restarts the pedal */
        globals_save(ui->globals, &ui->rig->src);
        safety_test((enum safety_test)(s.test - 1));
        break;
    case R_VERSION:
    case R_CPU_TEMP:
    case R_BOOT_LOCK:
    case R_CLOCKS:
        break;
    default:
        change(ui, row, 1);                 /* toggles flip, choices step */
        break;
    }
}

/* it opens a screen of its own */
static int opens(int row)
{
    return row == R_TUNER || row == R_EQ_EDIT || row == R_CONTROLS || row == R_LATENCY || row == R_EXP1_CAL ||
           row == R_EXP2_CAL || row == R_VOLUMES;
}

/* shown, not set: the knobs leave it alone */
static int is_info(int row)
{
    return opens(row) || row == R_VERSION || row == R_CPU_TEMP || row == R_BOOT_LOCK || row == R_CLOCKS;
}

static void signed_db(char *out, unsigned size, int db)
{
    lv_snprintf(out, size, "%s%d dB", db > 0 ? "+" : "", db);
}

static void latency_text(char *out, unsigned size)
{
    struct latency_result r;
    latency_get(&r);
    if (r.status == LAT_OK || r.status == LAT_UNSTABLE) {
        int n = (int)(r.mean * (100000.0f / AUDIO_RATE) + 0.5f);       /* hundredths of a ms */
        lv_snprintf(out, size, "%d.%02d ms", n / 100, n % 100);
    } else {
        lv_snprintf(out, size, "%s", T(MSG_SETTINGS_NOT_MEASURED));
    }
}

/* a language's own name ("PORTUGUÊS") in sentence case: the letters after the first in lower case (ASCII and the
   Latin-1 capitals the names have) */
static void sentence(char *out, unsigned size, const char *name)
{
    unsigned n = 0;
    for (const uint8_t *p = (const uint8_t *)name; *p && n + 2 < size; p++) {
        uint8_t c = *p;
        if (n && c >= 'A' && c <= 'Z')
            c = (uint8_t)(c + 32);
        out[n++] = (char)c;
        if (c == 0xC3 && p[1] >= 0x80 && p[1] <= 0x9E && p[1] != 0x97) {
            int first = n == 1;             /* the C3 just written was the name's first byte */
            out[n] = (char)(first ? p[1] : p[1] + 0x20);
            n++;
            p++;
        }
    }
    out[n] = 0;
}

/* the value and its position in the range (-1 = no bar) */
static float value_text(const struct ui_ctx *ui, int row, char *out, unsigned size)
{
    const struct settings *st = ui->settings;
    const struct globals *g = ui->globals;
    switch (row) {
    case R_TUNER:       lv_snprintf(out, size, "%s", T(MSG_SETTINGS_OPEN)); return -1;
    case R_EQ_EDIT:     lv_snprintf(out, size, "%s", T(MSG_CHAIN_EDIT)); return -1;
    case R_A4:          lv_snprintf(out, size, "%d Hz", st->a4); return (st->a4 - 430) / 20.0f;
    case R_TUNER_OUT:   lv_snprintf(out, size, "%s", T(st->tuner_mute ? MSG_SETTINGS_MUTE : MSG_FSKEYS_ON)); return -1;
    case R_TUNER_VIEW:  lv_snprintf(out, size, "%s", T(st->tuner_strobe ? MSG_SETTINGS_STROBE : MSG_SETTINGS_NEEDLE)); return -1;
    case R_TUNER_STRUM: lv_snprintf(out, size, "%s", T(st->tuner_mono ? MSG_FSKEYS_OFF : MSG_FSKEYS_ON)); return -1;
    case R_INPUT_LEVEL: signed_db(out, size, g->input_level); return (g->input_level + 20) / 40.0f;
    case R_INPUT_MODE:  lv_snprintf(out, size, "%s", T(g->input_mode < 3 ? input_modes[g->input_mode] : MSG_SETTINGS_IN_MODE4)); return -1;
    case R_AUX:         lv_snprintf(out, size, "%d", g->aux_level); return g->aux_level / 100.0f;
    case R_CABS:        lv_snprintf(out, size, "%s", T(cab_outputs[g->no_cab[0] | g->no_cab[1] << 1])); return -1;
    case R_USB_MODE:    lv_snprintf(out, size, T(MSG_SETTINGS_USB_CHANNELS), g->usb_mode ? 2 : 6, g->usb_mode ? 2 : 4); return -1;
    case R_USB_REC:     signed_db(out, size, g->usb_rec_level); return (g->usb_rec_level + 20) / 40.0f;
    case R_USB_MON:     signed_db(out, size, g->usb_mon_level); return (g->usb_mon_level + 20) / 40.0f;
    case R_USB_AUX:     lv_snprintf(out, size, "%s", T(g->usb_rec_aux ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_USB_WET:     lv_snprintf(out, size, "%s", T(usb_wet[g->usb_rec_wet[0] | g->usb_rec_wet[1] << 1])); return -1;
    case R_MIDI_SOURCE: lv_snprintf(out, size, "%s", T(midi_sources[g->midi_source < 3 ? g->midi_source : 2])); return -1;
    case R_MIDI_TRS:
    case R_MIDI_USB: {
        int ch = g->midi_channel[row == R_MIDI_USB];
        if (ch == 0)
            lv_snprintf(out, size, "Omni");
        else
            lv_snprintf(out, size, "%d", ch);
        return -1;
    }
    case R_CLOCK_SOURCE: lv_snprintf(out, size, "%s", g->clock_source < 5 ? T(clock_sources[g->clock_source]) : "-"); return -1;
    case R_CLOCK_OUT:   lv_snprintf(out, size, "%s", clock_out_name(g->clock_out)); return -1;
    case R_EQ:          lv_snprintf(out, size, "%s", T(g->eq_on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_TEMPO:
        if (g->tempo_mode && g->bpm) {
            lv_snprintf(out, size, "%d BPM", g->bpm);
            return (g->bpm - 40) / 260.0f;
        }
        lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        return 0;
    case R_EXP1_CAL:
    case R_EXP2_CAL: {                      /* the range; the bar is where the pedal is now */
        int n = row == R_EXP2_CAL;
        lv_snprintf(out, size, "%d \xE2\x80\x93 %d", g->exp_min[n], g->exp_max[n]);
        return expression_value(ui->pedals, n) / 255.0f;
    }
    case R_EXP2_JACK:   lv_snprintf(out, size, "%s", T(exp2_jacks[g->exp2_jack % 3])); return -1;
    case R_EXT1:
    case R_EXT2: {
        int fn = g->ext_fn[row == R_EXT2];
        lv_snprintf(out, size, "%s", fn == FSF_NONE ? "-" : fs_fn_name(fn));
        return -1;
    }
    case R_BRIGHTNESS:  lv_snprintf(out, size, "%d%%", st->brightness); return st->brightness / 100.0f;
    case R_STANDBY:
        if (!g->standby)
            lv_snprintf(out, size, "%s", T(MSG_SETTINGS_NEVER));
        else if (g->standby % 60)
            lv_snprintf(out, size, "%d s", g->standby);
        else
            lv_snprintf(out, size, T(MSG_SETTINGS_MINUTES), g->standby / 60);
        return standby_choice(g->standby) / (float)(STANDBY_CHOICES - 1);
    case R_CURSOR:      lv_snprintf(out, size, "%s", T(st->touch_cursor ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_SLEEP:
        if (!st->sleep_min)
            lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        else
            lv_snprintf(out, size, T(MSG_SETTINGS_MINUTES), st->sleep_min);
        return sleep_choice(st->sleep_min) / (float)(SLEEP_CHOICES - 1);
    case R_DEEP:
        if (!st->standby_min)
            lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        else
            lv_snprintf(out, size, T(MSG_SETTINGS_MINUTES), st->standby_min);
        return sleep_choice(st->standby_min) / (float)(SLEEP_CHOICES - 1);
    case R_DEEP_SOUND:  lv_snprintf(out, size, "%s", T(st->standby_sound ? MSG_SETTINGS_KEEP_PLAYING : MSG_SETTINGS_MUTE)); return -1;
    case R_AWAKE:       lv_snprintf(out, size, "%s", T(st->playing_off ? MSG_FSKEYS_OFF : MSG_FSKEYS_ON)); return -1;
    case R_DEEP_LIGHT:  lv_snprintf(out, size, "%s", T(st->standby_dark ? MSG_FSKEYS_OFF : MSG_SETTINGS_BREATHING_RED)); return -1;
    case R_HOLD: {
        unsigned ms = settings_hold_ms(st->fs_hold);
        lv_snprintf(out, size, "%u.%u s", ms / 1000, ms % 1000 / 100);
        return hold_choice(st->fs_hold) / (float)(SETTINGS_HOLD_CHOICES - 1);
    }
    case R_LOCK:        lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF)); return -1;
    case R_BOOT_ANIM:   lv_snprintf(out, size, "%s", T(st->boot_anim_off ? MSG_FSKEYS_OFF : MSG_FSKEYS_ON)); return -1;
    case R_CAB_ENGINE:  lv_snprintf(out, size, "%s", st->cab_original ? T(MSG_SETTINGS_CAB_ORIGINAL) : "waveod"); return -1;
    case R_LANGUAGE:    sentence(out, size, i18n_lang_names[st->language < LANG_COUNT ? st->language : 0]); return -1;
    case R_THEME:
        theme_name(st->theme, out, size);
        return -1;
    case R_SPILL:
        if (st->spill && st->spill < SETTINGS_SPILL_CHOICES)
            lv_snprintf(out, size, T(MSG_SETTINGS_SPILL_UP_TO), settings_spill_ms[st->spill] / 1000);
        else
            lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        return st->spill / (float)(SETTINGS_SPILL_CHOICES - 1);
    case R_SCENE_EDIT:  lv_snprintf(out, size, "%s", T(st->scene_manual ? MSG_SETTINGS_MANUAL : MSG_SETTINGS_AUTO)); return -1;
    case R_SCENE_VIEW: {
        static const uint16_t views[SETTINGS_SCENE_VIEWS] = { MSG_SETTINGS_SCENE_CARDS, MSG_SETTINGS_SCENE_CHAIN,
                                                              MSG_SETTINGS_SCENE_CHAIN_BANK };
        lv_snprintf(out, size, "%s", T(views[st->scene_view < SETTINGS_SCENE_VIEWS ? st->scene_view : 0]));
        return -1;
    }
    case R_STOMP_VIEW: {
        static const uint16_t views[SETTINGS_STOMP_VIEWS] = { MSG_SETTINGS_SCENE_CARDS, MSG_SETTINGS_STOMP_BADGES,
                                                              MSG_SETTINGS_SCENE_CHAIN };
        lv_snprintf(out, size, "%s", T(views[st->stomp_view < SETTINGS_STOMP_VIEWS ? st->stomp_view : 0]));
        return -1;
    }
    case R_BANK_SELECT: lv_snprintf(out, size, "%s", T(g->bank_select == BANK_WAIT ? MSG_SETTINGS_BANK_WAIT : MSG_SETTINGS_BANK_INSTANT)); return -1;
    case R_AUTO_CAB:    lv_snprintf(out, size, "%s", T(g->auto_cab ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_CONTROLS:    lv_snprintf(out, size, "%d", ui->rig->global.count); return -1;
    case R_LATENCY:     latency_text(out, size); return -1;
    case R_VOLUMES: {                       /* what MASTER turns */
        static const char *const outs[SETTINGS_MASTER_OUTS] = { "L + R", "L", "R", 0, "L = R" };
        int m = st->master_out < SETTINGS_MASTER_OUTS ? st->master_out : 0;
        lv_snprintf(out, size, "MASTER \xC2\xB7 %s", outs[m] ? outs[m] : T(MSG_VOLUMES_SEND_SHORT));
        return -1;
    }
    case R_DIAG:        lv_snprintf(out, size, "%s", T(diag_shown() ? MSG_SETTINGS_DIAG_HIDE : MSG_SETTINGS_DIAG_SHOW)); return -1;
    case R_SAFETY_TEST: lv_snprintf(out, size, "%s", T(safety_tests[s.test])); return -1;
    case R_VERSION:     lv_snprintf(out, size, "%s", WAVEOD_VERSION); return -1;
    case R_BOOT_LOCK:   lv_snprintf(out, size, "%s", T(boot_lock_names[flash_lock_state() & 3])); return -1;
    case R_CPU_CLOCK:
        if (st->cpu_clock && st->cpu_clock < SETTINGS_CPU_CHOICES)
            lv_snprintf(out, size, "%d MHz", settings_cpu_mhz[st->cpu_clock]);
        else
            lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        return st->cpu_clock / (float)(SETTINGS_CPU_CHOICES - 1);
    case R_CLOCKS: {                        /* the core, the SDRAM and the flash controllers, in MHz */
        struct clock_tree t;
        plat_clock_tree(0, &t);
        if (!t.core)
            lv_snprintf(out, size, "\xE2\x80\x93");     /* the fonts have no em dash */
        else
            lv_snprintf(out, size, "%u \xC2\xB7 %u \xC2\xB7 %u MHz%s", (unsigned)((t.core + 500000u) / 1000000u),
                        (unsigned)((t.semc + 500000u) / 1000000u), (unsigned)((t.flexspi + 500000u) / 1000000u),
                        t.semc_on_core ? " \xC2\xB7 RAM = CPU" : "");     /* the SDRAM's clock is the core's */
        return -1;
    }
    case R_CPU_TEMP: {                      /* now, the highest since start-up, the clock */
        const struct sysmon *m = sysmon_get();
        char now[24], max[32] = "";
        sysmon_temp_text(m->temp, now, sizeof now);
        if (m->temp_max != PLAT_TEMP_NONE) {
            max[0] = ' ', max[1] = '\xC2', max[2] = '\xB7', max[3] = ' ';
            lv_snprintf(max + 4, sizeof max - 4, T(MSG_SETTINGS_TEMP_MAX), (m->temp_max + 5) / 10);
        }
        lv_snprintf(out, size, "%s%s \xC2\xB7 %d MHz", now, max,
                    settings_cpu_mhz[st->cpu_clock < SETTINGS_CPU_CHOICES ? st->cpu_clock : 0]);
        return -1;
    }
    default:            out[0] = 0; return -1;
    }
}

/* ---------------------------------------------------------------- hold to restore */

static const uint8_t restorable[R_COUNT] = {
    [R_A4] = SET_A4, [R_TUNER_OUT] = SET_TUNER_OUT, [R_TUNER_VIEW] = SET_TUNER_VIEW,
    [R_TUNER_STRUM] = SET_TUNER_STRUM, [R_INPUT_LEVEL] = SET_INPUT_LEVEL, [R_INPUT_MODE] = SET_INPUT_MODE,
    [R_AUX] = SET_AUX, [R_CABS] = SET_CABS, [R_USB_MODE] = SET_USB_MODE, [R_USB_REC] = SET_USB_REC,
    [R_USB_MON] = SET_USB_MON, [R_USB_AUX] = SET_USB_AUX, [R_USB_WET] = SET_USB_WET,
    [R_MIDI_SOURCE] = SET_MIDI_SOURCE, [R_MIDI_TRS] = SET_MIDI_TRS, [R_MIDI_USB] = SET_MIDI_USB,
    [R_CLOCK_SOURCE] = SET_CLOCK_SOURCE, [R_CLOCK_OUT] = SET_CLOCK_OUT, [R_EQ] = SET_EQ, [R_TEMPO] = SET_TEMPO,
    [R_EXP2_JACK] = SET_EXP2_JACK, [R_EXT1] = SET_EXT1, [R_EXT2] = SET_EXT2, [R_BANK_SELECT] = SET_BANK_SELECT,
    [R_AUTO_CAB] = SET_AUTO_CAB, [R_STANDBY] = SET_STANDBY, [R_BRIGHTNESS] = SET_BRIGHTNESS,
    [R_CURSOR] = SET_CURSOR, [R_LANGUAGE] = SET_LANGUAGE, [R_THEME] = SET_THEME, [R_BOOT_ANIM] = SET_BOOT_ANIM,
    [R_CAB_ENGINE] = SET_CAB_ENGINE, [R_SPILL] = SET_SPILL, [R_SCENE_EDIT] = SET_SCENE_EDIT,
    [R_SCENE_VIEW] = SET_SCENE_VIEW, [R_STOMP_VIEW] = SET_STOMP_VIEW,
    [R_SLEEP] = SET_SLEEP, [R_DEEP] = SET_STANDBY_MIN, [R_DEEP_SOUND] = SET_STANDBY_SOUND,
    [R_AWAKE] = SET_PLAYING_OFF, [R_DEEP_LIGHT] = SET_STANDBY_DARK, [R_HOLD] = SET_FS_HOLD,
};

/* the settings as the flash has them (read into the caller's stack: no room to keep a copy) */
struct saved {
    struct settings st;
    struct globals g;
};

static void load_saved(const struct ui_ctx *ui, struct saved *was)
{
    settings_load(&was->st, &ui->rig->src);
    globals_load(&was->g, &ui->rig->src);
}

/* a press on the row k in view: is there something a hold would restore? */
static int can_restore(struct ui_ctx *ui, int k)
{
    int row = row_at(s.top + k);
    if (row < 0 || !restorable[row])
        return 0;
    struct saved was;
    load_saved(ui, &was);
    return setting_differs(restorable[row], ui->settings, ui->globals, &was.st, &was.g);
}

static void restore(struct ui_ctx *ui, int row)
{
    enum setting_id id = restorable[row];
    struct saved was;
    load_saved(ui, &was);
    if (!setting_restore(id, ui->settings, ui->globals, &was.st, &was.g))
        return;
    if (id == SET_TEMPO)
        rig_set_global_tempo(ui->rig, ui->globals->tempo_mode ? ui->globals->bpm : 0);
    else if (setting_is_global(id))
        globals_apply(ui->globals);
    else
        settings_apply(ui->settings);
    if (id == SET_CURSOR)
        gesture_cursor_set(ui->settings->touch_cursor);
    if (id == SET_SCENE_EDIT)
        ui->rig->scene_auto = !ui->settings->scene_manual;
    if (id == SET_CAB_ENGINE)
        rig_rebuild(ui->rig);
    ui->rev++;
    int lang = i18n_lang;                   /* a restored language says so itself (ui_tick rebuilds in it) */
    if (id == SET_LANGUAGE)
        i18n_set(ui->settings->language);
    ui_toast(T(MSG_SETTINGS_RESTORED));
    i18n_set(lang);
}

/* ---------------------------------------------------------------- touch */

/* the ring on a row of a group, in view */
static void select_row(struct ui_ctx *ui, int group, int row)
{
    if (group != s.sel || row != s.cur)
        gesture_hold_cancel();              /* another setting under the finger, maybe */
    if (group != s.sel)
        s.top = 0;
    s.sel = group;
    s.cur = row;
    list_col_keep(&s.top, s.cur, VIS, group_rows(s.sel));
    ui->rev++;
}

/* MENU turned: row by row, past a group's end into the next one (round after the last) */
static void step_row(struct ui_ctx *ui, int d)
{
    int g = s.sel, r = s.cur;
    for (; d > 0; d--)
        if (++r >= group_rows(g)) {
            g = (g + 1) % GROUPS;
            r = 0;
        }
    for (; d < 0; d++)
        if (--r < 0) {
            g = (g + GROUPS - 1) % GROUPS;
            r = group_rows(g) - 1;
        }
    select_row(ui, g, r);
}

/* a tap on a group: its first setting, also when it is the one selected */
static void on_group(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        select_row(ui, g->tag, 0);
}

/* a drag sideways on a setting: a step per DRAG_PX */
static void drag(struct ui_ctx *ui, const struct gesture *g, int row)
{
    if (g->first) {
        s.drag_start = 0;
        s.drag_row = row;
    }
    int steps = g->dx / DRAG_PX;
    if (steps != s.drag_start && s.drag_row >= 0) {
        change(ui, s.drag_row, steps - s.drag_start);
        s.drag_start = steps;
    }
}

/* the settings' card, between and under the rows: only scrolls */
static void on_list(struct ui_ctx *ui, const struct gesture *g)
{
    if (list_col_touch(&s.list, g, &s.top, group_rows(s.sel)) == -2)
        ui->rev++;
}

static void on_row(struct ui_ctx *ui, const struct gesture *g)
{
    int i = s.top + g->tag, row = row_at(i);
    if (g->kind == GESTURE_DRAG && g->vertical) {
        on_list(ui, g);
    } else if (g->kind == GESTURE_DRAG) {
        if (g->first && row >= 0)
            select_row(ui, s.sel, i);
        drag(ui, g, g->first ? (row >= 0 && !is_info(row) ? row : -1) : s.drag_row);
    } else if (g->kind == GESTURE_TAP && row >= 0) {
        select_row(ui, s.sel, i);
        activate(ui, row);
    } else if (g->kind == GESTURE_LONG && row >= 0) {
        restore(ui, row);
    }
}

/* ---------------------------------------------------------------- drawing */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    lv_obj_t *rail = theme_box(root, UI_GUTTER, BODY_Y, RAIL_W, 2 * RAIL_PAD + GROUPS * RAIL_ROW, C_SURFACE);
    lv_obj_set_style_radius(rail, R_CARD, 0);
    for (int i = 0; i < GROUPS; i++) {
        lv_obj_t *box = theme_box(rail, RAIL_PAD, RAIL_PAD + i * RAIL_ROW, RAIL_W - 2 * RAIL_PAD, RAIL_ROW, C_SURFACE);
        lv_obj_set_style_radius(box, R_TILE, 0);
        gesture_bind(box, on_group, i);
        s.group[i] = box;
        s.icon[i] = theme_icon(box, groups[i].icon, C_SECOND);
        lv_obj_set_pos(s.icon[i], ICON_X, (RAIL_ROW - ICON) / 2);
        s.name[i] = theme_label(box, &font_body_16, C_PRIMARY, 0);
        theme_one_line(s.name[i], RAIL_W - 2 * RAIL_PAD - RAIL_TX - 2);
        lv_obj_set_pos(s.name[i], RAIL_TX, (RAIL_ROW - lv_font_get_line_height(&font_body_16)) / 2);
        lv_label_set_text(s.name[i], T(groups[i].name));
    }
    list_col_create(&s.list, root, LIST_X, BODY_Y, LIST_W, ROW_H, VIS, on_list);
    for (int i = 0; i < VIS; i++) {
        struct row_obj *r = &s.row[i];
        lv_obj_t *box = s.list.rows[i].box;
        r->value = theme_label(box, &font_body_16, C_SECOND, 0);
        lv_label_set_long_mode(r->value, LV_LABEL_LONG_DOT);
        r->value_set = 0;
        r->caret = theme_icon(box, &icon_next_12, C_SECOND);
        lv_obj_set_pos(r->caret, ROW_W - ROW_PAD - CARET, (ROW_IN_H - CARET) / 2);
        r->track = theme_box(box, 0, BAR_Y, BAR_W, BAR_H, C_RAISED);
        r->fill = theme_box(r->track, 0, 0, 0, BAR_H, C_ACCENT);
        r->hold = theme_box(box, ROW_PAD, ROW_IN_H - 2, ROW_W - 2 * ROW_PAD, 2, C_BG);
        lv_obj_set_style_bg_opa(r->hold, LV_OPA_TRANSP, 0);
        gesture_bind_restore(box, on_row, i, r->hold, can_restore);
    }
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    for (int n = 0; n < 2; n++)
        s.exp_seen[n] = -1;
}

static void leave(struct ui_ctx *ui)
{
    gesture_hold_cancel();                  /* not on a screen no longer shown */
    if (diag_shown())
        diag_toggle();
    int err = settings_save(ui->settings, &ui->rig->src);
    err |= globals_save(ui->globals, &ui->rig->src);
    if (err)
        ui_toast(T(MSG_SETTINGS_SAVE_FAILED));
}

/* the pedals' values, the latency result and the temperature are on screen: redraw when they move */
static void tick(struct ui_ctx *ui)
{
    struct latency_result r;
    latency_get(&r);
    int moved = r.seq != s.lat_seen || sysmon_get()->seq != s.temp_seen;
    s.lat_seen = r.seq;
    s.temp_seen = sysmon_get()->seq;
    if (s.sel == G_PEDALS)
        for (int n = 0; n < 2; n++) {
            int v = expression_value(ui->pedals, n);
            moved |= v != s.exp_seen[n];
            s.exp_seen[n] = v;
        }
    if (moved)
        ui->rev++;
}

/* a value's colour: the accent on the row the knobs change; the processor's red from 85 C, the bootloader's
   protection in green, a failed one in red */
static uint32_t value_color(int row, int ring)
{
    if (row == R_CPU_TEMP) {
        int t = sysmon_get()->temp;
        return t != PLAT_TEMP_NONE && t >= 850 ? C_CLIP : C_SECOND;
    }
    if (row == R_BOOT_LOCK) {
        int lock = flash_lock_state();
        return lock == FLASH_LOCK_ON ? C_TUNED : lock == FLASH_LOCK_FAILED ? C_CLIP : C_SECOND;
    }
    return ring && !is_info(row) ? C_ACCENT : C_SECOND;
}

/* row i in view: the name takes what it needs, the value the rest (a name too long for both leaves it half) */
static void refresh_row(struct ui_ctx *ui, int i)
{
    int k = s.top + i, row = row_at(k), ring = k == s.cur;
    show(s.list.rows[i].box, row >= 0);
    if (row < 0)
        return;
    struct row_obj *r = &s.row[i];
    char value[96], buf[32];
    float frac = value_text(ui, row, value, sizeof value);
    const char *name = title(row, buf, sizeof buf);
    const lv_font_t *f = &font_body_16;
    int lh = lv_font_get_line_height(f), caret = opens(row);
    int right = ROW_W - ROW_PAD - (caret ? CARET + CARET_GAP : 0), room = right - ROW_PAD - TEXT_GAP;
    int nw = lv_text_get_width(name, (uint32_t)strlen(name), f, 0) + 1;
    int vw = lv_text_get_width(value, (uint32_t)strlen(value), f, 0) + 1;
    if (nw + vw > room) {
        if (vw > room - nw)
            vw = room - nw > room / 2 ? room - nw : vw < room / 2 ? vw : room / 2;
        nw = room - vw;
    }
    list_col_paint(&s.list, i, 0, ring);
    list_col_name(&s.list, i, f, ROW_PAD, nw, name);
    lv_obj_set_size(r->value, vw, lh);
    lv_obj_set_pos(r->value, right - vw, (ROW_IN_H - lh) / 2);
    set_hashed(r->value, &r->value_set, value);
    theme_set_color(r->value, value_color(row, ring));
    show(r->caret, caret);
    int pedal = row == R_EXP1_CAL || row == R_EXP2_CAL, bar = frac >= 0 && (ring || pedal);
    show(r->track, bar);
    if (bar) {
        lv_obj_set_x(r->track, right - BAR_W);
        lv_obj_set_width(r->fill, (int)((frac > 1 ? 1 : frac) * BAR_W + 0.5f));
        theme_set_bg(r->fill, ring ? C_ACCENT : C_QUIET);
    }
}

static void refresh(struct ui_ctx *ui)
{
    int row = row_at(s.cur);
    char note[96], buf[32];
    if (opens(row))
        lv_snprintf(note, sizeof note, T(MSG_SETTINGS_NOTE_OPEN), title(row, buf, sizeof buf));
    else
        lv_snprintf(note, sizeof note, "%s", T(MSG_SETTINGS_NOTE_KNOBS));
    top_bar_sub_note(T(MSG_MENU_CARD_SETTINGS), note);
    for (int i = 0; i < GROUPS; i++) {
        int on = i == s.sel;
        theme_set_bg(s.group[i], on ? C_ACCENT_BG : C_SURFACE);
        theme_set_icon(s.icon[i], groups[i].icon, on ? C_ACCENT : theme_ink(i, C_SECOND));
        theme_outline(s.group[i], on ? 0 : theme_edge(i, 0));
        theme_set_color(s.name[i], on ? C_ACCENT : C_PRIMARY);
    }
    list_col_clamp(&s.top, VIS, group_rows(s.sel));
    list_col_thumb(&s.list, s.top, group_rows(s.sel));
    for (int i = 0; i < VIS; i++)
        refresh_row(ui, i);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        step_row(ui, d);
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB1);
    if (d) {
        select_row(ui, ((s.sel + d) % GROUPS + GROUPS) % GROUPS, 0);
        return 1;
    }
    for (int k = ENC_KNOB1 + 1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (!d)
            continue;
        int row = row_at(s.cur);
        select_row(ui, s.sel, s.cur);       /* scrolled away by the finger: in view again */
        if (row >= 0 && !is_info(row))
            change(ui, row, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        int row = row_at(s.cur);
        select_row(ui, s.sel, s.cur);
        if (row >= 0)
            activate(ui, row);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        if (diag_shown()) {
            diag_toggle();
            ui->rev++;
        } else {
            ui_back();
        }
        return 1;
    }
    return ui_pressed(ev, BTN_EFX) && diag_shown();    /* the panel stays up: not the chain under it */
}

const struct screen screen_settings = { create, enter, refresh, input, leave, tick };
