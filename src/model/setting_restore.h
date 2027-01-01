/*
 * Put one setting of the settings screen back to its saved value: the one in the flash, which is the one it had
 * before it was changed there (changes are written when the screen is left). The caller applies what it restored
 * (globals_apply, settings_apply...).
 */
#pragma once

#include "fw/globals_format.h"
#include "model/settings.h"

/* the settings that can be restored; a setting stored in two fields (cabinets, USB record, tempo) is one */
enum setting_id {
    SET_NONE,
    /* struct settings */
    SET_A4, SET_TUNER_OUT, SET_TUNER_VIEW, SET_TUNER_STRUM, SET_BRIGHTNESS, SET_CURSOR, SET_LANGUAGE, SET_THEME,
    SET_BOOT_ANIM, SET_CAB_ENGINE, SET_SPILL, SET_SCENE_EDIT, SET_SCENE_VIEW, SET_STOMP_VIEW, SET_SLEEP,
    SET_STANDBY_MIN, SET_STANDBY_SOUND, SET_STANDBY_DARK, SET_PLAYING_OFF, SET_FS_HOLD,
    /* struct globals */
    SET_INPUT_LEVEL, SET_INPUT_MODE, SET_AUX, SET_CABS, SET_USB_MODE, SET_USB_REC, SET_USB_MON, SET_USB_AUX,
    SET_USB_WET, SET_MIDI_SOURCE, SET_MIDI_TRS, SET_MIDI_USB, SET_CLOCK_SOURCE, SET_CLOCK_OUT, SET_EQ, SET_TEMPO,
    SET_EXP2_JACK, SET_EXT1, SET_EXT2, SET_BANK_SELECT, SET_AUTO_CAB, SET_STANDBY,
    SET_COUNT
};

/* kept in struct globals (else in struct settings) */
static inline int setting_is_global(enum setting_id id)
{
    return id >= SET_INPUT_LEVEL;
}

/* 1 when the setting is not as saved: there is something to restore */
int setting_differs(enum setting_id id, const struct settings *st, const struct globals *g,
                    const struct settings *saved_st, const struct globals *saved_g);

/* Copy the saved value of this setting alone into st / g. 1 when that changed it. */
int setting_restore(enum setting_id id, struct settings *st, struct globals *g, const struct settings *saved_st,
                    const struct globals *saved_g);
