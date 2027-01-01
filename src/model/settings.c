#include "fw/wv_theme.h"
#include "model/settings.h"
#include "engine/audio_engine.h"
#include "engine/cabir.h"
#include "fw/settings_record.h"
#include "model/drum_user.h"
#include "model/io_volume.h"
#include "platform/display.h"
#include "platform/platform.h"
#include "platform/safety.h"
#include "platform/time.h"
#include <stddef.h>
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

/* stored layout (little endian, version 1 of the record) */
struct stored {
    uint8_t brightness;
    uint8_t tuner_mute;
    uint8_t touch_cursor;
    uint8_t scene_mode;                     /* was reserved (0) */
    uint16_t a4;
    uint8_t cab_original;                   /* added: older records are 6 bytes, read as 0 */
    uint8_t spill;                          /* the choice + 1; 0 (older records) = the default */
    uint8_t tuner_strobe;                   /* added: 0 (older records) = the needle */
    uint8_t scene_manual;                   /* added: 0 (older records) = AUTO */
    uint8_t drum_user;                      /* added: 0 (older records) = the bank's pattern */
    uint8_t language;                       /* added: 0 (older records) = English */
    uint8_t ctl_list;                       /* added: 0 (older records) = CONTROLES as cards */
    uint8_t cpu_clock;                      /* added: 0 (older records) = 600 MHz */
    uint8_t scene_view;                     /* added: 0 (older records) = the cards */
    uint8_t theme;                          /* added: 0 (older records) = Dark */
    uint8_t tuner_mono;                     /* added: 0 (older records) = the strummed view on */
    uint8_t io_cut[SETTINGS_JACKS];         /* added: 100 - each jack's volume, so 0 (older records) = 100; the
                                               INPUT and AUX IN bytes are reserved (written 0, not read: the first
                                               builds of the volumes stored a volume there) */
    uint8_t master_out;                     /* added: enum master_out with MASTER_LR and MASTER_LR_SAME swapped
                                               (stored_master), so 0 (older records) = L = R, the original's */
    uint8_t eq_profile;                     /* added: 0 (older records) = the first global EQ profile */
    uint8_t eq_outs;                        /* added: the global EQ's outputs ^ L + R, so 0 (older records) = L + R */
    uint8_t master_hold;                    /* added: MASTER's hold, level + 1; 0 (older records) = not held */
    uint8_t boot_anim_off;                  /* added, in the byte that padded the record: 0 (older records) = the
                                               start-up animation plays */
    uint8_t stomp_view;                     /* added: 0 (older records) = the cards */
    uint32_t editor_off[SETTINGS_EDITORS_OFF];  /* added: 0 (older records) = none; stored only when there is one */
    uint8_t sleep_min;                      /* added: 0 (older records) = the pedal never sleeps */
    uint8_t standby_min;                    /* added: 0 (older records) = no standby */
    uint8_t standby_sound;                  /* added: 0 (older records) = standby mutes */
    uint8_t standby_dark;                   /* added: 0 (older records) = the breathing light */
    uint8_t playing_off;                    /* added: 0 (older records) = playing keeps it awake */
    uint8_t fs_hold;                        /* added: 0 (older records) = 0.7 s */
};
#define STORED_PLAIN 30                     /* the record without editor_off and what follows it */
#define STORED_EARLY 36                     /* builds before protocol 34 had sleep_min..fs_hold right after
                                               stomp_view, where editor_off is now */
#define STORED_EARLY_AT 29
_Static_assert(offsetof(struct stored, stomp_view) + 1 <= STORED_PLAIN &&
               STORED_PLAIN <= offsetof(struct stored, editor_off), "all but editor_off");
_Static_assert(offsetof(struct stored, sleep_min) >= offsetof(struct stored, editor_off) +
               sizeof((struct stored *)0)->editor_off, "after the parent's fields");
_Static_assert(sizeof(struct stored) <= SETTINGS_RECORD_MAX, "the settings' record holds them");

#define STORED_V1 6                         /* the first layout, up to a4 */
#define SPILL_DEFAULT 3

const uint16_t settings_spill_ms[SETTINGS_SPILL_CHOICES] = { 0, 2000, 5000, 10000, 20000 };
const uint16_t settings_cpu_mhz[SETTINGS_CPU_CHOICES] = { 600, 696, 720, 792, 816 };
const uint8_t settings_hold_tenths[SETTINGS_HOLD_CHOICES] = { 3, 5, 7, 10, 15 };

/* master_out as stored and back (the same swap both ways): L = R, the pedal's own MASTER, is 0 */
static uint8_t stored_master(uint8_t v)
{
    return v == MASTER_LR ? MASTER_LR_SAME : v == MASTER_LR_SAME ? MASTER_LR : v;
}

static const struct settings defaults = {
    .brightness = 60, .a4 = 440, .tuner_mute = 1, .spill = SPILL_DEFAULT,
    .io_vol = { 100, 100, 100, 100, 100, 100 }, .master_out = MASTER_LR_SAME, .eq_outs = GEQ_OUT_DEFAULT,
};
static uint8_t clock_applied;               /* the cpu_clock the core runs at (0 = 600 MHz, the start-up's) */
static uint8_t clock_started;               /* settings_start_clock ran: the watchdogs are armed */

#define SAVE_AFTER_MS 2000

static uint8_t touched;
static uint32_t touched_at;
static uint32_t generation;

uint32_t settings_generation(void)
{
    return generation;
}

static void to_stored(const struct settings *s, struct stored *o)
{
    memset(o, 0, sizeof *o);
    o->brightness = s->brightness;
    o->tuner_mute = s->tuner_mute;
    o->touch_cursor = s->touch_cursor;
    o->scene_mode = s->scene_mode;
    o->a4 = s->a4;
    o->cab_original = s->cab_original;
    o->spill = s->spill == SPILL_DEFAULT ? 0 : (uint8_t)(s->spill + 1);
    o->tuner_strobe = s->tuner_strobe;
    o->scene_manual = s->scene_manual;
    o->drum_user = s->drum_user;
    o->language = s->language;
    o->ctl_list = s->ctl_list;
    o->cpu_clock = s->cpu_clock;
    o->scene_view = s->scene_view;
    o->theme = s->theme;
    o->tuner_mono = s->tuner_mono;
    for (int j = 0; j < SETTINGS_JACKS; j++)
        if (j != JACK_INPUT && j != JACK_AUX)
            o->io_cut[j] = (uint8_t)(100 - (s->io_vol[j] <= 100 ? s->io_vol[j] : 100));
    o->master_out = stored_master(s->master_out);
    o->eq_profile = s->eq_profile;
    o->eq_outs = (uint8_t)((s->eq_outs ^ GEQ_OUT_DEFAULT) & GEQ_OUT_ALL);
    o->master_hold = s->master_hold <= 101 ? s->master_hold : 0;
    o->boot_anim_off = s->boot_anim_off != 0;
    o->stomp_view = s->stomp_view;
    o->sleep_min = s->sleep_min <= SETTINGS_SLEEP_MAX ? s->sleep_min : 0;
    o->standby_min = s->standby_min <= SETTINGS_SLEEP_MAX ? s->standby_min : 0;
    o->standby_sound = s->standby_sound != 0;
    o->standby_dark = s->standby_dark != 0;
    o->playing_off = s->playing_off != 0;
    o->fs_hold = s->fs_hold;
    memcpy(o->editor_off, s->editor_off, sizeof o->editor_off);
}

/* the record is stored short while nothing after STORED_PLAIN is in use */
static unsigned stored_len(const struct stored *o)
{
    const uint8_t *b = (const uint8_t *)o;
    for (unsigned i = offsetof(struct stored, editor_off); i < sizeof *o; i++)
        if (b[i])
            return sizeof *o;
    return STORED_PLAIN;
}

void settings_load(struct settings *s, const struct preset_source *src)
{
    struct stored o;
    *s = defaults;
    int len = settings_record_read(src, &o, sizeof o);
    if (len < STORED_V1)
        return;
    if (len == STORED_PLAIN || len == STORED_EARLY) {   /* byte 29 on: padding now, or an early build's fields */
        memcpy(&o.sleep_min, (const uint8_t *)&o + STORED_EARLY_AT, 6);
        memset(o.editor_off, 0, sizeof o.editor_off);
    }
    if (o.brightness >= 10 && o.brightness <= 100)
        s->brightness = o.brightness;
    if (o.a4 >= 430 && o.a4 <= 450)
        s->a4 = o.a4;
    s->tuner_mute = o.tuner_mute != 0;
    s->touch_cursor = o.touch_cursor != 0;
    s->scene_mode = o.scene_mode == 1;
    s->cab_original = o.cab_original == 1;
    if (o.spill >= 1 && o.spill <= SETTINGS_SPILL_CHOICES)
        s->spill = (uint8_t)(o.spill - 1);
    s->tuner_strobe = o.tuner_strobe == 1;
    s->scene_manual = o.scene_manual == 1;
    s->drum_user = o.drum_user <= DRUM_USER_SLOTS ? o.drum_user : 0;
    s->language = o.language < SETTINGS_LANGUAGES ? o.language : 0;
    s->ctl_list = o.ctl_list == 1;
    s->cpu_clock = o.cpu_clock < SETTINGS_CPU_CHOICES ? o.cpu_clock : 0;
    s->scene_view = o.scene_view < SETTINGS_SCENE_VIEWS ? o.scene_view : 0;
    s->theme = o.theme < SETTINGS_THEMES ||
               (o.theme >= WV_THEME_FIRST && o.theme < WV_THEME_FIRST + WV_THEMES) ? o.theme : 0;
    s->tuner_mono = o.tuner_mono == 1;
    for (int j = 0; j < SETTINGS_JACKS; j++)
        if (j != JACK_INPUT && j != JACK_AUX)
            s->io_vol[j] = (uint8_t)(o.io_cut[j] <= 100 ? 100 - o.io_cut[j] : 100);
    s->master_out = o.master_out < SETTINGS_MASTER_OUTS ? stored_master(o.master_out) : MASTER_LR_SAME;
    s->eq_profile = o.eq_profile < EQ_PROFILES ? o.eq_profile : 0;
    s->eq_outs = (uint8_t)((o.eq_outs ^ GEQ_OUT_DEFAULT) & GEQ_OUT_ALL);
    s->master_hold = o.master_hold <= 101 ? o.master_hold : 0;
    s->boot_anim_off = o.boot_anim_off == 1;
    s->stomp_view = o.stomp_view < SETTINGS_STOMP_VIEWS ? o.stomp_view : 0;
    s->sleep_min = o.sleep_min <= SETTINGS_SLEEP_MAX ? o.sleep_min : 0;
    s->standby_min = o.standby_min <= SETTINGS_SLEEP_MAX ? o.standby_min : 0;
    s->standby_sound = o.standby_sound == 1;
    s->standby_dark = o.standby_dark == 1;
    s->playing_off = o.playing_off == 1;
    for (int i = 0; i < SETTINGS_HOLD_CHOICES; i++)
        if (o.fs_hold == settings_hold_tenths[i])
            s->fs_hold = o.fs_hold;
    memcpy(s->editor_off, o.editor_off, sizeof s->editor_off);
}

int settings_editor_is_off(const struct settings *s, uint32_t id)
{
    for (int i = 0; i < SETTINGS_EDITORS_OFF; i++)
        if (id && s->editor_off[i] == id)
            return 1;
    return 0;
}

void settings_editor_off(struct settings *s, uint32_t id)
{
    if (!id || settings_editor_is_off(s, id))
        return;
    memmove(s->editor_off + 1, s->editor_off, sizeof s->editor_off - sizeof s->editor_off[0]);
    s->editor_off[0] = id;                      /* the oldest goes when the list is full */
    settings_touch();
}

void settings_editors_on(struct settings *s)
{
    for (int i = 0; i < SETTINGS_EDITORS_OFF; i++)
        if (s->editor_off[i]) {
            memset(s->editor_off, 0, sizeof s->editor_off);
            settings_touch();
            return;
        }
}

void settings_apply(const struct settings *s)
{
    generation++;
    display_backlight(s->brightness);
    cabir_set_in_use(!s->cab_original);         /* the chain follows at its next build */
    io_volume_apply(s);
    engine_set_global_eq_outs(s->eq_outs);
    engine_set_spill(settings_spill_ms[s->spill < SETTINGS_SPILL_CHOICES ? s->spill : SPILL_DEFAULT]);
    uint8_t clock = s->cpu_clock < SETTINGS_CPU_CHOICES ? s->cpu_clock : 0;
    if (clock_started && clock != clock_applied) {     /* at once; a crash with it on turns it off (app/recovery.c) */
        safety_note_clock(clock > clock_applied ? clock : clock_applied);    /* while it moves: the higher */
        engine_set_core_hz(plat_set_core_mhz(settings_cpu_mhz[clock], engine_set_core_hz));   /* then measured */
        safety_note_clock(clock);
        clock_applied = clock;
    }
}

void settings_start_clock(const struct settings *s)
{
    clock_started = 1;
    settings_apply(s);
}

int settings_save(const struct settings *s, struct preset_source *src)
{
    struct stored now, before;
    to_stored(s, &now);
    int stored = settings_record_read(src, &before, sizeof before);
    if (stored >= STORED_V1 && memcmp(&now, &before, sizeof now) == 0)
        return 0;                           /* unchanged */
    if (stored < 0 && s->brightness == defaults.brightness && s->a4 == defaults.a4 &&
        s->tuner_mute == defaults.tuner_mute && s->touch_cursor == defaults.touch_cursor &&
        s->scene_mode == defaults.scene_mode && s->cab_original == defaults.cab_original &&
        s->spill == defaults.spill && s->tuner_strobe == defaults.tuner_strobe &&
        s->scene_manual == defaults.scene_manual && s->drum_user == defaults.drum_user &&
        s->language == defaults.language && s->ctl_list == defaults.ctl_list &&
        s->cpu_clock == defaults.cpu_clock && s->scene_view == defaults.scene_view && s->theme == defaults.theme &&
        s->tuner_mono == defaults.tuner_mono && s->master_out == defaults.master_out &&
        s->eq_profile == defaults.eq_profile && s->eq_outs == defaults.eq_outs &&
        s->master_hold == defaults.master_hold && s->boot_anim_off == defaults.boot_anim_off &&
        s->stomp_view == defaults.stomp_view &&
        s->sleep_min == defaults.sleep_min && s->standby_min == defaults.standby_min &&
        s->standby_sound == defaults.standby_sound && s->standby_dark == defaults.standby_dark &&
        s->playing_off == defaults.playing_off && s->fs_hold == defaults.fs_hold &&
        memcmp(s->io_vol, defaults.io_vol, sizeof s->io_vol) == 0 &&
        memcmp(s->editor_off, defaults.editor_off, sizeof s->editor_off) == 0)
        return 0;                           /* nothing stored and nothing to store */
    int flash = engine_flash_begin();     /* the audio plays on: nothing in it reads the flash */
    int err = settings_record_write(src, &now, stored_len(&now));
    engine_flash_end(flash);
    return err;
}

void settings_touch(void)
{
    touched = 1;
    touched_at = time_ms();
}

void settings_poll(const struct settings *s, struct preset_source *src)
{
    if (touched && time_ms() - touched_at >= SAVE_AFTER_MS) {
        touched = 0;
        settings_save(s, src);
    }
}