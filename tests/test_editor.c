/*
 * The editor protocol's pieces that run on the host: LZO1X, the IR / Clone file systems.
 *
 * `--irfs-apply IN OPS OUT` (for tools/check_irfs.py): IN / OUT are 8 MB flash images; OPS holds records
 * {u8 op (0 write, 1 rename, 2 delete Clone), u8 kind (0 user IR, 1 Clone), u8 slot, char name[17], u32 n,
 * n bytes of data}, applied after mounting like the pedal does at start-up.
 */
#include "editor/lzo.h"
#include "fw/catalog.h"
#include "fw/library.h"
#include "fw/flash_map.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/wv_store.h"
#include "host/host.h"
#include "platform/flash.h"
#include "test.h"
#include <stdlib.h>
#include <string.h>

static void test_lzo(void)
{
    static uint8_t src[4000], z[4100], out[4000];
    for (int i = 0; i < (int)sizeof src; i++)
        src[i] = (uint8_t)(i * 7 + (i >> 5));
    static const uint32_t sizes[] = { 0, 1, 3, 4, 17, 238, 239, 255, 272, 273, 274, 528, 529, 1000, 4000 };
    int ok = 1;
    for (unsigned k = 0; k < sizeof sizes / sizeof sizes[0]; k++) {
        uint32_t n = lzo1x_store(src, sizes[k], z), got = sizeof out;
        if (lzo1x_decompress(z, n, out, &got) != 0 || got != sizes[k] || memcmp(out, src, got) != 0) {
            ok = 0;
            printf("  lzo: %u bytes do not come back\n", (unsigned)sizes[k]);
        }
    }
    CHECK(ok, "literal streams of every length class decompress");
    /* a real compressed stream: "abcabcabc..." as LZO1X-1 writes it (a literal run, then one long match) */
    static const uint8_t rle[] = { 0x14, 'a', 'b', 'c', 0x3e, 0x08, 0x00, 0x11, 0x00, 0x00 };
    uint32_t got = sizeof out;
    int r = lzo1x_decompress(rle, sizeof rle, out, &got);
    int same = r == 0 && got == 3 + 30 + 2;
    for (uint32_t i = 0; same && i < got; i++)
        same = out[i] == "abc"[i % 3];
    CHECK(same, "a match copies the earlier bytes (%d, %u)", r, (unsigned)got);
    uint32_t tiny = 10;
    CHECK(lzo1x_decompress(z, lzo1x_store(src, 100, z), out, &tiny) != 0, "too small an output is refused");
    CHECK(lzo1x_decompress(z, 5, out, &got) != 0, "a cut stream is refused");
}

/* waveod's delete: the slot reads as empty, its block serves others, and writing the slot again (also after a
   restart) never frees a block another slot has taken since: what clearing the marker alone would do */
static void test_delete(uint8_t *ir, uint8_t *cap, struct ir_dir *d)
{
    uint8_t *flash = host_flash_image();
    char name[18];
    for (int clone = 0; clone < 2; clone++) {
        enum irfs_kind kind = clone ? IRFS_CLONE : IRFS_USER;
        uint8_t *data = clone ? cap : ir;
        uint32_t size = clone ? IRFS_CLONE_DATA : IRFS_USER_DATA;
        #define AT(n) (clone ? ir_clone_data(d, n) : ir_user_data(n))
        irfs_write(kind, 5, "Five", data, size);
        CHECK(irfs_delete(kind, 5) == 0 && AT(5) == 0 && ir_fs_name(clone, 5, name) != 0, "kind %d: slot 6 deleted", clone);
        CHECK(irfs_delete(kind, 5) == 0 && irfs_rename(kind, 5, "x") != 0, "again is fine; an empty slot has no name");
        CHECK(irfs_delete(kind, clone ? IR_CLONE_SLOTS : 60) != 0, "a slot that does not exist is refused");
        irfs_mount();
        for (int s = 6; s < 10; s++) {
            data[1] = (uint8_t)s;
            irfs_write(kind, s, "Other", data, size);
        }
        data[1] = 5;
        CHECK(irfs_write(kind, 5, "Back", data, size) == 0, "written again");
        data[1] = 4;
        irfs_write(kind, 4, "Next", data, size);
        int ok = 1;
        for (int s = 4; s < 10; s++) {
            data[1] = (uint8_t)s;
            ok &= AT(s) && memcmp(flash + AT(s), data, size) == 0;
        }
        CHECK(ok, "kind %d: every slot holds its own data", clone);
        for (int s = 4; s < 10; s++)
            irfs_delete(kind, s);
        #undef AT
    }
}

static void test_fs(void)
{
    uint8_t *flash = host_flash_image();
    memset(flash + FLASH_USER_IR_FS, 0xff, FLASH_USER_IR_FS_SIZE);
    memset(flash + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    memset(flash + FLASH_CLONE_EXT, 0xff, FLASH_CLONE_EXT_SIZE);
    memset(flash + FLASH_WV_STORE, 0xff, FLASH_WV_STORE_SIZE);
    wvs_open();
    irfs_mount();
    for (int k = 0; k < IR_CLONE_EXT_SLOTS; k++)
        ir_clone_ext_forget(k);
    static uint8_t ir[IRFS_USER_DATA], cap[IRFS_CLONE_DATA];
    for (unsigned i = 0; i < sizeof ir; i++)
        ir[i] = (uint8_t)(i * 13);
    for (unsigned i = 0; i < sizeof cap; i++)
        cap[i] = (uint8_t)(i * 5 + 1);
    char name[18];
    CHECK(irfs_write(IRFS_USER, 3, "Mesa 4x12", ir, sizeof ir) == 0, "a user IR is written on a blank area");
    uint32_t at = ir_user_data(3);
    CHECK(at && memcmp(flash + at, ir, sizeof ir) == 0, "its data reads back");
    CHECK(ir_fs_name(0, 3, name) == 0 && strcmp(name, "Mesa 4x12") == 0, "its name reads back (%s)", name);
    CHECK(ir_user_data(4) == 0 && ir_fs_name(0, 4, name) != 0, "the other slots stay empty");
    ir[0] ^= 0xff;
    CHECK(irfs_write(IRFS_USER, 3, "Mesa 2", ir, sizeof ir) == 0 && ir_user_data(3) != at, "rewriting moves it");
    CHECK(memcmp(flash + ir_user_data(3), ir, sizeof ir) == 0 && ir_fs_name(0, 3, name) == 0 &&
          strcmp(name, "Mesa 2") == 0, "the new data and name read back");
    uint32_t moved = ir_user_data(3);
    CHECK(irfs_rename(IRFS_USER, 3, "Renamed") == 0 && ir_fs_name(0, 3, name) == 0 && strcmp(name, "Renamed") == 0
          && ir_user_data(3) == moved, "a rename keeps the data");
    CHECK(irfs_write(IRFS_CLONE, 2, "Tweed", cap, sizeof cap) == 0, "a Clone capture is written");
    struct ir_dir d;
    memset(&d, 0, sizeof d);
    at = ir_clone_data(&d, 2);
    CHECK(at && memcmp(flash + at, cap, sizeof cap) == 0, "its data reads back");
    test_delete(ir, cap, &d);           /* before the original's delete, which leaves an entry naming its block */
    CHECK(irfs_delete_clone(2) == 0 && ir_fs_name(1, 2, name) != 0, "a deleted capture is gone");
    CHECK(irfs_write(IRFS_USER, 60, "x", ir, 16) != 0, "a slot beyond the directory (50) is refused");

    /* waveod's Clone slots past the original's 10 (fw/ir_store.h IR_CLONE_SLOTS) */
    cap[0] = 0x5a;
    CHECK(irfs_write(IRFS_CLONE, 15, "Plexi 16", cap, sizeof cap) == 0, "Clone slot 16 is written");
    at = ir_clone_data(&d, 15);
    CHECK(at && memcmp(flash + at, cap, sizeof cap) == 0 && ir_fs_name(1, 15, name) == 0 &&
          strcmp(name, "Plexi 16") == 0, "its data and name read back (%s)", name);
    CHECK(ir_clone_data(&d, 16) == 0 && ir_fs_name(1, 16, name) != 0, "slot 17 stays empty");
    CHECK(irfs_write(IRFS_CLONE, IR_CLONE_SLOTS, "x", cap, 16) != 0 && ir_clone_data(&d, IR_CLONE_SLOTS) == 0,
          "slot 34 does not exist");
    CHECK(irfs_rename(IRFS_CLONE, 15, "Plexi B") == 0 && ir_fs_name(1, 15, name) == 0 && strcmp(name, "Plexi B") == 0
          && ir_clone_data(&d, 15) == at, "a rename keeps the data");
    for (int s = 0; s < IR_CLONE_SLOTS; s++) {             /* every slot at once: 24 of the 25 blocks, the 10 past the IRs */
        cap[1] = (uint8_t)s;
        irfs_write(IRFS_CLONE, s, "All", cap, sizeof cap);
    }
    for (int round = 0; round < 3; round++)                 /* rewriting them over and over: one spare block is enough */
        for (int s = 0; s < IR_CLONE_SLOTS; s++) {
            cap[1] = (uint8_t)(s + 100 * round);
            CHECK(irfs_write(IRFS_CLONE, s, "Again", cap, sizeof cap) == 0, "rewrite %d of slot %d", round, s + 1);
        }
    int same = 1;
    for (int s = 0; s < IR_CLONE_SLOTS; s++) {
        uint32_t a = ir_clone_data(&d, s);
        cap[1] = (uint8_t)(s + 200);
        same &= a && memcmp(flash + a, cap, sizeof cap) == 0;
    }
    CHECK(same, "all 33 hold their last capture");
    irfs_mount();                                           /* as after a restart */
    wvs_open();
    CHECK(irfs_write(IRFS_CLONE, 19, "After", cap, sizeof cap) == 0 && ir_fs_name(1, 19, name) == 0 &&
          strcmp(name, "After") == 0, "and after a fresh mount");
    cap[1] = (uint8_t)(32 + 200);
    CHECK(ir_clone_data(&d, 32) && memcmp(flash + ir_clone_data(&d, 32), cap, sizeof cap) == 0,
          "slot 33 too (its directory in waveod's store)");
}

/* Clone slots 25..33, past the factory IRs: rewritten in place, their directory a record of waveod's store */
static void test_fs_ext(void)
{
    uint8_t *flash = host_flash_image();
    memset(flash + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    memset(flash + FLASH_CLONE_EXT, 0xff, FLASH_CLONE_EXT_SIZE);
    memset(flash + FLASH_WV_STORE, 0xff, FLASH_WV_STORE_SIZE);
    wvs_open();
    irfs_mount();
    for (int k = 0; k < IR_CLONE_EXT_SLOTS; k++)
        ir_clone_ext_forget(k);
    struct ir_dir d;
    memset(&d, 0, sizeof d);
    static uint8_t cap[IRFS_CLONE_DATA];
    for (unsigned i = 0; i < sizeof cap; i++)
        cap[i] = (uint8_t)(i * 7 + 3);
    char name[18];
    int ok = 1;
    for (int s = IR_CLONE_FS_SLOTS; s < IR_CLONE_SLOTS; s++)
        ok &= ir_clone_data(&d, s) == 0 && ir_fs_name(1, s, name) != 0;
    CHECK(ok, "slots 25..33 start empty");
    CHECK(irfs_write(IRFS_CLONE, 29, "Ext 30", cap, 5000) == 0, "slot 30 is written");
    uint32_t at = ir_clone_data(&d, 29);
    CHECK(at == FLASH_CLONE_EXT + 5 * FLASH_CLONE_EXT_BLOCK && memcmp(flash + at, cap, 5000) == 0 &&
          ir_fs_name(1, 29, name) == 0 && strcmp(name, "Ext 30") == 0, "in its own block, with its name (%s)", name);
    CHECK(irfs_rename(IRFS_CLONE, 29, "Renamed 30") == 0 && ir_fs_name(1, 29, name) == 0 &&
          strcmp(name, "Renamed 30") == 0 && ir_clone_data(&d, 29) == at, "a rename keeps the data");
    CHECK(irfs_rename(IRFS_CLONE, 30, "x") != 0, "an empty slot is not renamed");
    wvs_open();                                             /* as after a restart */
    irfs_mount();
    ir_clone_ext_forget(5);
    CHECK(ir_clone_data(&d, 29) == at && ir_fs_name(1, 29, name) == 0 && strcmp(name, "Renamed 30") == 0,
          "after a restart");
    flash[at + 4999] ^= 0x10;                               /* the block no longer matches its record */
    ir_clone_ext_forget(5);
    CHECK(ir_clone_data(&d, 29) == 0 && ir_fs_name(1, 29, name) != 0, "a block that does not match reads as empty");
    flash[at + 4999] ^= 0x10;
    ir_clone_ext_forget(5);
    CHECK(ir_clone_data(&d, 29) == at, "and as itself again when it does");
    /* a write cut after the erase: the old record names bytes that are gone */
    for (uint32_t s = 0; s < FLASH_CLONE_EXT_BLOCK; s += FLASH_SECTOR_SIZE)
        flash_erase_sector(at + s);
    ir_clone_ext_forget(5);
    CHECK(ir_clone_data(&d, 29) == 0, "a write cut by a power failure leaves the slot empty");
    CHECK(irfs_write(IRFS_CLONE, 32, "Full", cap, sizeof cap) == 0 && ir_clone_data(&d, 32) &&
          memcmp(flash + ir_clone_data(&d, 32), cap, sizeof cap) == 0, "slot 33 takes 8 KB");
    CHECK(irfs_delete(IRFS_CLONE, 32) == 0 && ir_clone_data(&d, 32) == 0 && ir_fs_name(1, 32, name) != 0,
          "a deleted one is empty");
    CHECK(irfs_write(IRFS_CLONE, 24, "Big", cap, sizeof cap + 100) == 0 &&
          memcmp(flash + ir_clone_data(&d, 24), cap, sizeof cap) == 0, "more than 8 KB keeps the first 8 KB");
    ok = 1;
    for (uint32_t i = FLASH_CLONE_FS; i < FLASH_CLONE_FS + FLASH_CLONE_FS_SIZE; i++)
        ok &= flash[i] == 0xff;
    CHECK(ok, "the Clone file system is not touched");

    /* a full store: a slot without a record yet is refused before its block is touched; a slot that has one
       still takes a new capture (the store replaces a record in its room) */
    cap[1] = 0x5a;
    CHECK(irfs_write(IRFS_CLONE, 29, "Keep", cap, 6000) == 0, "slot 30 written again");
    static uint8_t rec[4000];
    int full = 0;
    for (int key = 0; key < WVS_KEYS && !full; key++) {
        memset(rec, key, sizeof rec);
        full = wvs_put(WVS_PRESET, key, rec, sizeof rec) == -2;
    }
    for (int key = 0; key < WVS_KEYS && wvs_put(WVS_DRUM, key, rec, 64) == 0; key++)
        ;                                                   /* and to the last bytes */
    CHECK(full, "the store fills up");
    uint32_t at28 = ir_clone_ext_at(3);
    memset(flash + at28, 0x77, 100);                        /* what an old build left there */
    ir_clone_ext_forget(3);
    CHECK(irfs_write(IRFS_CLONE, 27, "New", cap, 6000) != 0 && ir_clone_data(&d, 27) == 0 &&
          flash[at28] == 0x77 && flash[at28 + 99] == 0x77, "a new slot is refused and its block not erased");
    cap[1] = 0xa5;
    CHECK(irfs_write(IRFS_CLONE, 29, "Again", cap, 6000) == 0, "slot 30 rewritten in the full store");
    ir_clone_ext_forget(5);
    at = ir_clone_data(&d, 29);
    CHECK(at && memcmp(flash + at, cap, 6000) == 0 && ir_fs_name(1, 29, name) == 0 && strcmp(name, "Again") == 0,
          "and reads back (%s)", name);
    memset(flash + FLASH_WV_STORE, 0xff, FLASH_WV_STORE_SIZE);
    wvs_open();
    for (int k = 0; k < IR_CLONE_EXT_SLOTS; k++)
        ir_clone_ext_forget(k);

    /* the original's slot 4 deleted: after a restart its block is free, but the original would free it again on
       its next write of slot 4, so waveod's slots never take it */
    for (int s = 0; s < IR_CLONE_FS_SLOTS; s++) {
        cap[1] = (uint8_t)s;
        irfs_write(IRFS_CLONE, s, "Fill", cap, sizeof cap);
    }
    uint32_t stale = ir_clone_data(&d, 3);
    CHECK(stale && irfs_delete_clone(3) == 0, "slot 4 deleted");
    irfs_mount();                                           /* as after a restart */
    ok = 1;
    for (int round = 0; round < 3; round++)
        for (int s = IR_CLONE_COUNT; s < IR_CLONE_FS_SLOTS; s++) {
            cap[1] = (uint8_t)(s + 50 * round);
            ok &= irfs_write(IRFS_CLONE, s, "Own", cap, sizeof cap) == 0 && ir_clone_data(&d, s) != stale;
        }
    CHECK(ok, "slots 11..24 rewritten over and over, never in the deleted slot's block");
    cap[1] = 0xb4;
    CHECK(irfs_write(IRFS_CLONE, 3, "Back", cap, sizeof cap) == 0 && ir_clone_data(&d, 3), "slot 4 written again");
    uint32_t back = ir_clone_data(&d, 3);
    cap[1] = (uint8_t)(10 + 100);
    CHECK(irfs_write(IRFS_CLONE, 10, "Own", cap, sizeof cap) == 0 && ir_clone_data(&d, 10) != back,
          "a slot of waveod's never takes a block in use, even one the original's rewrite marked free");
    cap[1] = 0xb4;
    CHECK(memcmp(flash + back, cap, sizeof cap) == 0, "slot 4 keeps its capture");
    ok = 1;
    for (int s = IR_CLONE_COUNT; s < IR_CLONE_FS_SLOTS; s++) {
        cap[1] = (uint8_t)(s + 100);
        ok &= ir_clone_data(&d, s) && memcmp(flash + ir_clone_data(&d, s), cap, sizeof cap) == 0;
    }
    CHECK(ok, "slots 11..24 kept their captures");
}

/* the catalog lists 33 Clone items: the directory's 10, then 23 with the directory's ids continued (with the
   firmware's library and IR directory: after host_flash_load_firmware) */
static void clone_catalog(void)
{
    struct catalog cat;
    if (catalog_open(&cat) != 0 || !cat.irs.base) {
        CHECK(0, "catalog_open with the IR directory");
        return;
    }
    static uint8_t cap[IRFS_CLONE_DATA];
    memset(cap, 0x33, sizeof cap);
    CHECK(irfs_write(IRFS_CLONE, 17, "Slot 18", cap, sizeof cap) == 0 &&
          irfs_write(IRFS_CLONE, 19, "After", cap, sizeof cap) == 0, "slots 18 and 20 written");
    CHECK(catalog_count(&cat, MENU_CLONE) == IR_CLONE_SLOTS, "%d Clone items", catalog_count(&cat, MENU_CLONE));
    struct catalog_item it;
    int ok = 1;
    for (int i = 0; i < IR_CLONE_SLOTS; i++)
        ok &= catalog_item(&cat, MENU_CLONE, i, &it) == 0 && it.id == IR_CLONE_ID(i);
    CHECK(ok, "their ids are 0x0F000000 + slot (the directory's for the first 10)");
    for (int i = IR_CLONE_COUNT; i < IR_CLONE_SLOTS; i++)
        ok &= ir_dir_find(&cat.irs, IR_CLONE_ID(i)) < 0;
    CHECK(ok, "no directory entry has the ids of slots 11..33");
    CHECK(catalog_item(&cat, MENU_CLONE, 12, &it) == 0 && strcmp(it.name, "Clone 13") == 0,
          "an empty slot past 10 is named like the directory's (%s)", it.name);
    CHECK(catalog_item(&cat, MENU_CLONE, 19, &it) == 0 && strcmp(it.name, "After") == 0,
          "a written one by its stored name (%s)", it.name);
    int menu = MENU_CLONE, index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_CLONE_ID(17), &index) == RESOLVE_EXACT && menu == MENU_CLONE && index == 17,
          "a preset's id 0x0F000011 finds slot 18 (%d)", index);
    CHECK(catalog_data(&cat, MENU_CLONE, 17) == ir_clone_data(&cat.irs, 17) && catalog_data(&cat, MENU_CLONE, 17),
          "and its data");
    CHECK(irfs_write(IRFS_CLONE, 29, "Past IRs", cap, 7000) == 0 && catalog_item(&cat, MENU_CLONE, 29, &it) == 0 &&
          strcmp(it.name, "Past IRs") == 0, "slot 30, past the IRs, by its stored name (%s)", it.name);
    menu = MENU_CLONE;
    index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_CLONE_ID(29), &index) == RESOLVE_EXACT && menu == MENU_CLONE &&
          index == 29 && catalog_data(&cat, MENU_CLONE, 29) == ir_clone_data(&cat.irs, 29) &&
          catalog_data(&cat, MENU_CLONE, 29) == FLASH_CLONE_EXT + 5 * FLASH_CLONE_EXT_BLOCK,
          "a preset's id 0x0F00001D finds it and its data (%d)", index);
    CHECK(catalog_item(&cat, MENU_CLONE, IR_CLONE_SLOTS, &it) != 0, "no item 34");
}

/* the areas as they were around fn (both Clone areas, the user IRs, waveod's store), for the tests after it */
static void keeping_areas(void (*fn)(void))
{
    static uint8_t user[FLASH_USER_IR_FS_SIZE], clone[FLASH_CLONE_FS_SIZE], ext[FLASH_CLONE_EXT_SIZE],
        store[FLASH_WV_STORE_SIZE];
    uint8_t *flash = host_flash_image();
    memcpy(user, flash + FLASH_USER_IR_FS, sizeof user);
    memcpy(clone, flash + FLASH_CLONE_FS, sizeof clone);
    memcpy(ext, flash + FLASH_CLONE_EXT, sizeof ext);
    memcpy(store, flash + FLASH_WV_STORE, sizeof store);
    irfs_mount();
    fn();
    memcpy(flash + FLASH_USER_IR_FS, user, sizeof user);
    memcpy(flash + FLASH_CLONE_FS, clone, sizeof clone);
    memcpy(flash + FLASH_CLONE_EXT, ext, sizeof ext);
    memcpy(flash + FLASH_WV_STORE, store, sizeof store);
    wvs_open();
    irfs_mount();
    for (int k = 0; k < IR_CLONE_EXT_SLOTS; k++)
        ir_clone_ext_forget(k);
}

void test_clone_catalog(void)
{
    keeping_areas(clone_catalog);
}

void test_editor(void)
{
    test_lzo();
    keeping_areas(test_fs);
    keeping_areas(test_fs_ext);
}

int irfs_apply(const char *in_path, const char *ops_path, const char *out_path)
{
    uint8_t *flash = host_flash_image();
    FILE *in = fopen(in_path, "rb"), *ops = fopen(ops_path, "rb");
    if (!in || !ops || fread(flash, 1, FLASH_SIZE, in) != FLASH_SIZE)
        return 1;
    fclose(in);
    irfs_mount();
    static uint8_t data[IRFS_CLONE_DATA];
    uint8_t h[20];
    while (fread(h, 1, sizeof h, ops) == sizeof h) {
        uint32_t n;
        char name[18];
        if (fread(&n, 4, 1, ops) != 1 || n > sizeof data || fread(data, 1, n, ops) != n)
            return 1;
        memcpy(name, h + 3, 17);
        name[17] = 0;
        enum irfs_kind kind = h[1] ? IRFS_CLONE : IRFS_USER;
        if (h[0] == 0)
            irfs_write(kind, h[2], name, data, n);
        else if (h[0] == 1)
            irfs_rename(kind, h[2], name);
        else
            irfs_delete_clone(h[2]);
    }
    fclose(ops);
    FILE *out = fopen(out_path, "wb");
    if (!out || fwrite(flash, 1, FLASH_SIZE, out) != FLASH_SIZE)
        return 1;
    fclose(out);
    return 0;
}
