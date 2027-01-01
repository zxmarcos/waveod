/* Author: Matt Lalumiere */
#include "fw/wv_theme.h"
#include "engine/audio_engine.h"
#include "fw/wv_store.h"
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

int wv_theme_ok(const uint8_t *rec, unsigned len)
{
    return rec && len == WV_THEME_RECORD && rec[0] == 1 && rec[1] < WV_THEME_BASES && rec[2] >= 1 &&
           rec[2] <= WV_THEME_NAME;
}

const uint8_t *wv_theme_get(int place)
{
    unsigned len = 0;
    const uint8_t *r = place >= 0 && place < WV_THEMES ? wvs_get(WVS_MAP, WVS_THEMES + place, &len) : 0;
    return wv_theme_ok(r, len) ? r : 0;
}

int wv_theme_put(int place, const uint8_t *rec, unsigned len)
{
    if (place < 0 || place >= WV_THEMES || (len && !wv_theme_ok(rec, len)))
        return -1;
    if (!len && !wv_theme_get(place))
        return 0;
    int flash = engine_flash_begin();     /* the audio plays on: nothing in it reads the flash */
    int err = wvs_put(WVS_MAP, WVS_THEMES + place, rec, len);
    engine_flash_end(flash);
    return err;
}
