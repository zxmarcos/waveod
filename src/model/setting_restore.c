#include "model/setting_restore.h"
#include <stddef.h>
#include <string.h>

#define ST(f) { offsetof(struct settings, f), sizeof((struct settings *)0)->f }
#define GL(f) { offsetof(struct globals, f), sizeof((struct globals *)0)->f }

/* where each setting is, in the struct setting_is_global says (SET_TEMPO: two fields, below) */
static const struct {
    uint16_t at, size;
} fields[SET_COUNT] = {
    [SET_A4] = ST(a4),
    [SET_TUNER_OUT] = ST(tuner_mute),
    [SET_TUNER_VIEW] = ST(tuner_strobe),
    [SET_TUNER_STRUM] = ST(tuner_mono),
    [SET_BRIGHTNESS] = ST(brightness),
    [SET_CURSOR] = ST(touch_cursor),
    [SET_LANGUAGE] = ST(language),
    [SET_THEME] = ST(theme),
    [SET_BOOT_ANIM] = ST(boot_anim_off),
    [SET_CAB_ENGINE] = ST(cab_original),
    [SET_SPILL] = ST(spill),
    [SET_SCENE_EDIT] = ST(scene_manual),
    [SET_SCENE_VIEW] = ST(scene_view),
    [SET_STOMP_VIEW] = ST(stomp_view),
    [SET_SLEEP] = ST(sleep_min),
    [SET_STANDBY_MIN] = ST(standby_min),
    [SET_STANDBY_SOUND] = ST(standby_sound),
    [SET_STANDBY_DARK] = ST(standby_dark),
    [SET_PLAYING_OFF] = ST(playing_off),
    [SET_FS_HOLD] = ST(fs_hold),
    [SET_INPUT_LEVEL] = GL(input_level),
    [SET_INPUT_MODE] = GL(input_mode),
    [SET_AUX] = GL(aux_level),
    [SET_CABS] = GL(no_cab),
    [SET_USB_MODE] = GL(usb_mode),
    [SET_USB_REC] = GL(usb_rec_level),
    [SET_USB_MON] = GL(usb_mon_level),
    [SET_USB_AUX] = GL(usb_rec_aux),
    [SET_USB_WET] = GL(usb_rec_wet),
    [SET_MIDI_SOURCE] = GL(midi_source),
    [SET_MIDI_TRS] = GL(midi_channel[0]),
    [SET_MIDI_USB] = GL(midi_channel[1]),
    [SET_CLOCK_SOURCE] = GL(clock_source),
    [SET_CLOCK_OUT] = GL(clock_out),
    [SET_EQ] = GL(eq_on),
    [SET_EXP2_JACK] = GL(exp2_jack),
    [SET_EXT1] = GL(ext_fn[0]),
    [SET_EXT2] = GL(ext_fn[1]),
    [SET_BANK_SELECT] = GL(bank_select),
    [SET_AUTO_CAB] = GL(auto_cab),
    [SET_STANDBY] = GL(standby),
};

int setting_differs(enum setting_id id, const struct settings *st, const struct globals *g,
                    const struct settings *saved_st, const struct globals *saved_g)
{
    if (id <= SET_NONE || id >= SET_COUNT)
        return 0;
    if (id == SET_TEMPO)        /* off is off, whatever BPM it remembers */
        return !g->tempo_mode != !saved_g->tempo_mode || (g->tempo_mode && g->bpm != saved_g->bpm);
    const char *now = setting_is_global(id) ? (const char *)g : (const char *)st;
    const char *was = setting_is_global(id) ? (const char *)saved_g : (const char *)saved_st;
    return memcmp(now + fields[id].at, was + fields[id].at, fields[id].size) != 0;
}

int setting_restore(enum setting_id id, struct settings *st, struct globals *g, const struct settings *saved_st,
                    const struct globals *saved_g)
{
    if (!setting_differs(id, st, g, saved_st, saved_g))
        return 0;
    if (id == SET_TEMPO) {
        g->tempo_mode = saved_g->tempo_mode;
        g->bpm = saved_g->bpm;
        return 1;
    }
    char *now = setting_is_global(id) ? (char *)g : (char *)st;
    const char *was = setting_is_global(id) ? (const char *)saved_g : (const char *)saved_st;
    memcpy(now + fields[id].at, was + fields[id].at, fields[id].size);
    return 1;
}
