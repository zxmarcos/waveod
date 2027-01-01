/* Hold to restore on the settings screen (model/setting_restore.c): the saved value back, one setting at a time. */
#include "model/setting_restore.h"
#include "test.h"
#include <string.h>

void test_setting_restore(void)
{
    static struct globals g, was_g;
    struct settings st = { .brightness = 60, .a4 = 440 }, was_st;
    globals_decode(globals_factory, &was_g);
    g = was_g;
    was_st = st;

    for (int id = SET_NONE; id < SET_COUNT; id++)
        CHECK(!setting_differs(id, &st, &g, &was_st, &was_g), "nothing changed: setting %d", id);

    /* every setting: a change of its own is seen by it alone, and restoring puts everything back */
    for (int id = SET_NONE + 1; id < SET_COUNT; id++) {
        switch (id) {
        case SET_A4:           st.a4 = 432; break;
        case SET_TUNER_OUT:    st.tuner_mute ^= 1; break;
        case SET_TUNER_VIEW:   st.tuner_strobe ^= 1; break;
        case SET_TUNER_STRUM:  st.tuner_mono ^= 1; break;
        case SET_BRIGHTNESS:   st.brightness = 100; break;
        case SET_CURSOR:       st.touch_cursor ^= 1; break;
        case SET_LANGUAGE:     st.language = 1; break;
        case SET_THEME:        st.theme = 1; break;
        case SET_BOOT_ANIM:    st.boot_anim_off ^= 1; break;
        case SET_CAB_ENGINE:   st.cab_original ^= 1; break;
        case SET_SPILL:        st.spill++; break;
        case SET_SCENE_EDIT:   st.scene_manual ^= 1; break;
        case SET_SCENE_VIEW:   st.scene_view = 2; break;
        case SET_STOMP_VIEW:   st.stomp_view = 2; break;
        case SET_SLEEP:        st.sleep_min = 5; break;
        case SET_STANDBY_MIN:  st.standby_min = 10; break;
        case SET_STANDBY_SOUND: st.standby_sound = 1; break;
        case SET_STANDBY_DARK: st.standby_dark = 1; break;
        case SET_PLAYING_OFF:  st.playing_off = 1; break;
        case SET_FS_HOLD:      st.fs_hold = 10; break;
        case SET_INPUT_LEVEL:  g.input_level = -7; break;
        case SET_INPUT_MODE:   g.input_mode = INPUT_LINE; break;
        case SET_AUX:          g.aux_level = 80; break;
        case SET_CABS:         g.no_cab[1] ^= 1; break;
        case SET_USB_MODE:     g.usb_mode ^= 1; break;
        case SET_USB_REC:      g.usb_rec_level = 5; break;
        case SET_USB_MON:      g.usb_mon_level = -5; break;
        case SET_USB_AUX:      g.usb_rec_aux ^= 1; break;
        case SET_USB_WET:      g.usb_rec_wet[1] ^= 1; break;
        case SET_MIDI_SOURCE:  g.midi_source ^= 1; break;
        case SET_MIDI_TRS:     g.midi_channel[0] = 9; break;
        case SET_MIDI_USB:     g.midi_channel[1] = 10; break;
        case SET_CLOCK_SOURCE: g.clock_source ^= 1; break;
        case SET_CLOCK_OUT:    g.clock_out ^= 1; break;
        case SET_EQ:           g.eq_on ^= 1; break;
        case SET_TEMPO:        g.tempo_mode = 1; g.bpm = 100; break;
        case SET_EXP2_JACK:    g.exp2_jack = EXP2_TWO_SWITCHES; break;
        case SET_EXT1:         g.ext_fn[0]++; break;
        case SET_EXT2:         g.ext_fn[1]++; break;
        case SET_BANK_SELECT:  g.bank_select ^= 1; break;
        case SET_AUTO_CAB:     g.auto_cab ^= 1; break;
        case SET_STANDBY:      g.standby = 1800; break;
        }
        for (int other = SET_NONE; other < SET_COUNT; other++)
            CHECK(setting_differs(other, &st, &g, &was_st, &was_g) == (other == id), "changed %d, asked %d", id, other);
        CHECK(setting_restore(id, &st, &g, &was_st, &was_g) == 1, "setting %d restored", id);
        CHECK(!setting_differs(id, &st, &g, &was_st, &was_g), "setting %d as saved", id);
        if (id != SET_TEMPO)    /* a tempo off keeps the saved BPM, nothing else to compare */
            CHECK(memcmp(&st, &was_st, sizeof st) == 0 && memcmp(&g, &was_g, sizeof g) == 0, "all back after %d", id);
        CHECK(setting_restore(id, &st, &g, &was_st, &was_g) == 0, "a second hold on %d changes nothing", id);
        st = was_st;
        g = was_g;
    }

    /* the saved value, not the factory one, and only the setting asked for */
    was_g.input_level = 6;
    g.input_level = -3;
    g.aux_level = 10;
    CHECK(setting_restore(SET_INPUT_LEVEL, &st, &g, &was_st, &was_g) == 1 && g.input_level == 6 && g.aux_level == 10,
          "saved level back (%d), AUX left alone (%d)", g.input_level, g.aux_level);

    /* a tempo off: the BPM it remembers does not count */
    g = was_g;
    g.tempo_mode = was_g.tempo_mode = 0;
    g.bpm = 90;
    was_g.bpm = 140;
    CHECK(!setting_differs(SET_TEMPO, &st, &g, &was_st, &was_g), "tempo off both");
}
