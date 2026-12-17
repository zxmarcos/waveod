/*
 * The WVS log (fw/wv_store.c) running on a caller-owned instance, as the tone capture bank does: two logs on two
 * ranges of the flash keep their own state. The preset store's instance is exercised by test_wvstore.c. Then the
 * tone capture bank (fw/tcap_store.c) itself, on its own area.
 */
#include "fw/flash_map.h"
#include "fw/tcap_store.h"
#include "fw/wv_store.h"
#include "host/host.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

static void test_bank(void);

/* two instances do not share state: writing the second leaves the first as it was */
void test_tcap_store(void)
{
    struct wvs a, b;
    uint8_t *img = host_flash_image();
    memset(img + FLASH_WV_STORE, 0xff, FLASH_WV_STORE_SIZE);      /* run after the preset-store tests */
    /* 0x33000 = 51 sectors each: a whole number of sectors, as the clean-up erases them */
    wvs_init(&a, FLASH_WV_STORE, 0x33000);
    wvs_init(&b, FLASH_WV_STORE + 0x33000, 0x33000);
    CHECK(wvs_put_on(&a, 0, 7, "alpha", 5) == 0, "put a");
    CHECK(wvs_put_on(&b, 0, 7, "beta", 4) == 0, "put b");
    unsigned na, nb;
    CHECK(wvs_get_on(&a, 0, 7, &na) && na == 5, "a keeps its record");
    CHECK(wvs_get_on(&b, 0, 7, &nb) && nb == 4, "b keeps its record");
    /* the in-place read the capture bank uses: the payload's own flash offset, inside a's half */
    uint32_t off = 0;
    unsigned nl = 0;
    CHECK(wvs_offset_on(&a, 0, 7, &off, &nl) == 0 && nl == 5, "offset of a's record");
    CHECK(off >= FLASH_WV_STORE && off < FLASH_WV_STORE + 0x33000, "a's record lies in a's half");
    test_bank();
}

/* the 50-slot bank on its own flash area, through the tone capture API */
static void test_bank(void)
{
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);
    tcap_open();
    struct tcap_header h = {0};
    int16_t taps[TCAP_TAPS];
    memcpy(h.magic, "TCAP", 4); h.version = 1; h.mode = 2; h.taps_log2 = 9; h.sample_rate = 44100;
    snprintf(h.name, sizeof h.name, "Brit 800");
    for (int i = 0; i < TCAP_TAPS; i++) taps[i] = (int16_t)(i * 3);
    h.crc32 = tcap_crc(&h, taps);
    CHECK(tcap_put(0, &h, taps) == 0, "put slot 0");
    CHECK(tcap_put(49, &h, taps) == 0, "put slot 49");
    struct tcap_header r; const int16_t *rt;
    CHECK(tcap_get(0, &r, &rt) == 0 && memcmp(rt, taps, sizeof taps) == 0, "read back");
    CHECK(tcap_delete(49) == 0 && tcap_get(49, &r, &rt) != 0, "delete");
    uint32_t programs = host_flash_programs;
    CHECK(tcap_delete(48) == 0 && host_flash_programs == programs, "an empty slot is done without a write");
    CHECK(tcap_data_off(49) == 0, "a deleted slot has no data offset to play");
    tcap_open();                                        /* the start-up scan, from the flash alone */
    CHECK(tcap_get(49, &r, &rt) != 0, "and the delete outlives the scan: the record does not come back");
    CHECK(tcap_get(0, &r, &rt) == 0, "the other slot is untouched");
    CHECK(tcap_put(50, &h, taps) != 0, "refuse slot 50");
    CHECK(memcmp(h.magic, "TCAP", 4) == 0, "header intact");

    /* the name, and the calibration (type 1, key 0: a type of its own beside the capture in slot 0) */
    char name[TCAP_NAME_LEN + 1];
    CHECK(tcap_name(0, name) == 0 && strcmp(name, "Brit 800") == 0, "name");
    static const uint8_t cal[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint32_t cl = 0xdeadbeefu;
    const uint8_t *cp = tcap_cal_get(&cl);
    CHECK(!cp && cl == 0, "no calibration yet, and its length reads back as zero (got %u)", (unsigned)cl);
    CHECK(tcap_cal_put(cal, sizeof cal) == 0, "cal put");
    cp = tcap_cal_get(&cl);
    CHECK(cp && cl == sizeof cal && memcmp(cp, cal, cl) == 0, "cal get");

    /* a record damaged in the flash (a tap changed, a programming cut by a power failure, another format) reads
       as absent: the header's magic, version and CRC are checked before the block can play a wrong curve */
    uint8_t *img = host_flash_image();
    uint32_t at = tcap_data_off(0);
    CHECK(at != 0, "slot 0 has an offset");
    img[at + TCAP_HEADER_SIZE] ^= 0x01;
    CHECK(tcap_get(0, &r, &rt) != 0, "a changed tap fails the CRC");
    CHECK(tcap_put(0, &h, taps) == 0, "slot 0 written again");
    at = tcap_data_off(0);
    img[at + 4] = 2;
    CHECK(tcap_get(0, &r, &rt) != 0, "another version is refused");
    CHECK(tcap_put(0, &h, taps) == 0, "slot 0 written again");
    img[tcap_data_off(0)] = 'X';
    CHECK(tcap_get(0, &r, &rt) != 0, "another magic is refused");
}
