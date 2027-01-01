/* The custom themes' records (src/fw/wv_theme.h). */
#include "fw/wv_store.h"
#include "fw/wv_theme.h"
#include "test.h"
#include <string.h>

void test_theme(void)
{
    uint8_t rec[WV_THEME_RECORD];
    memset(rec, 0x40, sizeof rec);
    rec[0] = 1;
    rec[1] = 3;
    rec[2] = 4;
    memcpy(rec + 3, "Mine", 4);
    CHECK(wv_theme_ok(rec, sizeof rec), "a good record");
    CHECK(!wv_theme_ok(rec, sizeof rec - 1), "a short one");
    for (int at = 0; at < 3; at++) {
        uint8_t was = rec[at];
        rec[at] = at == 2 ? 18 : 7;                 /* version, base, name length */
        CHECK(!wv_theme_ok(rec, sizeof rec), "byte %d out of range", at);
        rec[at] = was;
    }
    wvs_open();
    CHECK(wv_theme_put(-1, rec, sizeof rec) == -1 && wv_theme_put(WV_THEMES, rec, sizeof rec) == -1, "no such place");
    CHECK(wv_theme_put(1, rec, sizeof rec - 1) == -1, "not stored");
    CHECK(wv_theme_put(1, rec, sizeof rec) == 0, "stored");
    const uint8_t *got = wv_theme_get(1);
    CHECK(got && !memcmp(got, rec, sizeof rec), "read back");
    CHECK(wv_theme_colour(rec, 0) == 0x404040, "a colour");
    CHECK(!wv_theme_get(0) && !wv_theme_get(WV_THEMES), "the others are empty");
    wvs_open();
    CHECK(wv_theme_get(1) != 0, "still there after a start");
    CHECK(wv_theme_put(1, rec, 0) == 0 && !wv_theme_get(1), "removed");
    CHECK(wv_theme_put(1, rec, 0) == 0, "removed twice");
}
