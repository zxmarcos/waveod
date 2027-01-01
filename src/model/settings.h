/*
 * Pedal settings (waveod's own, see fw/settings_record.h): display brightness, tuner reference and output,
 * touch marker. Loaded at start-up, applied at once when changed, written to the flash on settings_save.
 */
#pragma once

#include "fw/presets.h"
#include "dsp/global_eq.h"
#include <stdint.h>

/* The pedal's jacks, as Settings › Input and output › Volumes lists them: the inputs, then the outputs. INPUT and
   AUX IN have no volume of their own: their cards set the global Input level and AUX level (struct globals). */
enum io_jack { JACK_INPUT, JACK_RETURN, JACK_AUX, JACK_OUT_L, JACK_OUT_R, JACK_SEND, SETTINGS_JACKS };
#define JACK_OUTS 3                         /* JACK_OUT_L.. */

/* What the MASTER knob turns: both main outputs, each at its own volume (the original's), or one output alone (the
   others follow only their volume on the screen), or both main outputs at the knob's level alone (MASTER_LR_SAME,
   their volumes kept for MASTER_LR). New values go at the end: the value is stored. */
enum master_out { MASTER_LR, MASTER_L, MASTER_R, MASTER_SEND, MASTER_LR_SAME, SETTINGS_MASTER_OUTS };

#define SETTINGS_EDITORS_OFF 4

struct settings {
    uint8_t brightness;                     /* 10..100 % */
    uint16_t a4;                            /* 430..450 Hz */
    uint8_t tuner_mute;                     /* output silenced while tuning */
    uint8_t touch_cursor;                   /* marker under the finger */
    uint8_t scene_mode;                     /* the footswitches start in scene mode (else globals fs_group) */
    uint8_t cab_original;                   /* Cab / User IR on the original's engine instead of waveod's (A / B) */
    uint8_t spill;                          /* spillover: index of settings_spill_ms (0 = off) */
    uint8_t tuner_strobe;                   /* the tuner shows a strobe instead of the needle */
    uint8_t scene_manual;                   /* KNOBS NA CENA: MANUAL (else AUTO: a parameter turned while the scenes
                                               are in play becomes a scene parameter; rig.scene_auto) */
    uint8_t drum_user;                      /* the drum machine plays MEUS RITMOS place drum_user - 1 (0 = the bank's
                                               pattern, chosen in the globals shared with the original) */
    uint8_t language;                       /* the screens' language: ui/i18n.h enum i18n_lang (0 = English) */
    uint8_t ctl_list;                       /* CONTROLES opens as the list of keys (else the cards) */
    uint8_t cpu_clock;                      /* index of settings_cpu_mhz: 0 = 600 MHz, else an overclock */
    uint8_t scene_view;                     /* the scenes tab: 0 the cards, 1 the chain over the scene keys, 2 the same with
                                               BANK - / + over C / D (SETTINGS_SCENE_VIEWS) */
    uint8_t theme;                          /* the screens' colours: ui/theme.h enum theme_id (0 = Dark), or a custom
                                               theme (fw/wv_theme.h) */
    uint8_t tuner_mono;                     /* the tuner reads one note only: no strummed view of the six strings */
    uint8_t io_vol[SETTINGS_JACKS];         /* each jack's own volume, 0..100 (100 = as it comes), enum io_jack;
                                               model/io_volume.h. JACK_INPUT and JACK_AUX: always 100, unused */
    uint8_t master_out;                     /* what the MASTER knob turns: enum master_out (the default, MASTER_LR_SAME, is
                                               the original's MASTER) */
    uint8_t eq_profile;                     /* the global EQ profile playing, 0..EQ_PROFILES - 1 (model/eq_profile.h) */
    uint8_t eq_outs;                        /* the outputs the global EQ is on: dsp/global_eq.h GEQ_OUT_* bits */
    uint8_t master_hold;                    /* MASTER held at level master_hold - 1 (0..100) after a change of what it
                                               turns, until the knob reaches it; 0 = not held (model/io_volume.h) */
    uint8_t boot_anim_off;                  /* no start-up animation (ui/boot.h): the home screen at once */
    uint8_t stomp_view;                     /* the stomp tab: 0 the cards, 1 the cards under the chain's tiles, 2 the
                                               chain tab's grid over the pairs, A, B and C / D under BANK - / +
                                               (SETTINGS_STOMP_VIEWS) */
    uint32_t editor_off[SETTINGS_EDITORS_OFF];  /* the blocks whose module's editor failed (app/recovery.c), 0 = none:
                                               edited with their rows until the effects' library is written again */
    uint8_t sleep_min;                      /* minutes with no control touched before the screen and the footswitch LEDs
                                               go off (0 = never; ui/idle_plan.h), at most SETTINGS_SLEEP_MAX: REST on the screen */
    uint8_t standby_min;                    /* minutes not in use before STANDBY (0 = never), at most
                                               SETTINGS_SLEEP_MAX */
    uint8_t standby_sound;                  /* STANDBY: 0 = muted, 1 = the sound goes on */
    uint8_t standby_dark;                   /* STANDBY's light: 0 = breathing red, 1 = none */
    uint8_t playing_off;                    /* 1 = playing does not hold STANDBY off */
    uint8_t fs_hold;                        /* a footswitch's long press in tenths of a second, one of
                                               settings_hold_tenths; 0 = the usual 0.7 s */
};

#define EQ_PROFILES 10                       /* the global EQ's profiles (model/eq_profile.h) */
#define SETTINGS_LANGUAGES 32                /* stored indices kept (ui/i18n_msgs.h has how many exist) */
#define SETTINGS_SPILL_CHOICES 5
extern const uint16_t settings_spill_ms[SETTINGS_SPILL_CHOICES];     /* 0 (off), 2, 5, 10, 20 s */

#define SETTINGS_CPU_CHOICES 5
#define SETTINGS_SCENE_VIEWS 3
#define SETTINGS_STOMP_VIEWS 3
#define SETTINGS_THEMES 7
#define SETTINGS_SLEEP_MAX 60
#define SETTINGS_HOLD_CHOICES 5
extern const uint8_t settings_hold_tenths[SETTINGS_HOLD_CHOICES];    /* 3, 5, 7, 10, 15 */
/* fs_hold in milliseconds */
static inline unsigned settings_hold_ms(uint8_t fs_hold)
{
    return fs_hold ? fs_hold * 100u : 700u;
}
extern const uint16_t settings_cpu_mhz[SETTINGS_CPU_CHOICES];        /* 600, 696, 720, 792, 816 */

/* The editor in the module of block `id`: whether it is off; off from now on; all of them on again. */
int settings_editor_is_off(const struct settings *s, uint32_t id);
void settings_editor_off(struct settings *s, uint32_t id);
void settings_editors_on(struct settings *s);

void settings_load(struct settings *s, const struct preset_source *src);
void settings_apply(const struct settings *s);

/* The CPU overclock (cpu_clock) is left at 600 MHz by settings_apply until this, once the watchdogs are armed
   (a hang with it on then resets the pedal, which starts again at 600 MHz: app/recovery.c). */
void settings_start_clock(const struct settings *s);

/* counts settings_apply calls (the UI redraws, and sets what it owns, when it moves) */
uint32_t settings_generation(void);

/* Write when different from what is stored. 0 = stored (or nothing to do). Mutes the audio briefly. */
int settings_save(const struct settings *s, struct preset_source *src);

/* Changed outside the settings screen: settings_poll writes it after a pause. */
void settings_touch(void);
void settings_poll(const struct settings *s, struct preset_source *src);
