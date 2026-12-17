/*
 * The editor protocol's pieces that run on the host: LZO1X, the IR / Clone file systems.
 *
 * `--irfs-apply IN OPS OUT` (for tools/check_irfs.py): IN / OUT are 8 MB flash images; OPS holds records
 * {u8 op (0 write, 1 rename, 2 delete Clone), u8 kind (0 user IR, 1 Clone), u8 slot, char name[17], u32 n,
 * n bytes of data}, applied after mounting like the pedal does at start-up.
 */
#include "editor/lzo.h"
#include "editor/server.h"
#include "fw/catalog.h"
#include "fw/library.h"
#include "fw/flash_map.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "host/host.h"
#include "model/rig.h"
#include "nam/a2.h"
#include "nam/capture.h"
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

static void test_fs(void)
{
    uint8_t *flash = host_flash_image();
    memset(flash + FLASH_USER_IR_FS, 0xff, FLASH_USER_IR_FS_SIZE);
    memset(flash + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    irfs_mount();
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
    CHECK(irfs_delete_clone(2) == 0 && ir_fs_name(1, 2, name) != 0, "a deleted capture is gone");
    CHECK(irfs_write(IRFS_USER, 60, "x", ir, 16) != 0, "a slot beyond the directory (50) is refused");

    /* waveod's Clone slots past the original's 10 (fw/ir_store.h IR_CLONE_SLOTS) */
    cap[0] = 0x5a;
    CHECK(irfs_write(IRFS_CLONE, 15, "Plexi 16", cap, sizeof cap) == 0, "Clone slot 16 is written");
    at = ir_clone_data(&d, 15);
    CHECK(at && memcmp(flash + at, cap, sizeof cap) == 0 && ir_fs_name(1, 15, name) == 0 &&
          strcmp(name, "Plexi 16") == 0, "its data and name read back (%s)", name);
    CHECK(ir_clone_data(&d, 16) == 0 && ir_fs_name(1, 16, name) != 0, "slot 17 stays empty");
    CHECK(irfs_write(IRFS_CLONE, 20, "x", cap, 16) != 0 && ir_clone_data(&d, 20) == 0, "slot 21 does not exist");
    CHECK(irfs_rename(IRFS_CLONE, 15, "Plexi B") == 0 && ir_fs_name(1, 15, name) == 0 && strcmp(name, "Plexi B") == 0
          && ir_clone_data(&d, 15) == at, "a rename keeps the data");
    for (int s = 0; s < IR_CLONE_SLOTS; s++) {             /* every slot at once: 20 of the 25 blocks */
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
    CHECK(same, "all 20 hold their last capture");
    irfs_mount();                                           /* as after a restart */
    CHECK(irfs_write(IRFS_CLONE, 19, "After", cap, sizeof cap) == 0 && ir_fs_name(1, 19, name) == 0 &&
          strcmp(name, "After") == 0, "and after a fresh mount");
}

/* the catalog lists 20 Clone items: the directory's 10, then 10 with the directory's ids continued (with the
   firmware's library and IR directory: after host_flash_load_firmware); then the 50 tone captures */
static void clone_catalog(void)
{
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);   /* the tone capture bank: this test's alone */
    struct catalog cat;
    if (catalog_open(&cat) != 0 || !cat.irs.base) {
        CHECK(0, "catalog_open with the IR directory");
        return;
    }
    static uint8_t cap[IRFS_CLONE_DATA];
    memset(cap, 0x33, sizeof cap);
    CHECK(irfs_write(IRFS_CLONE, 17, "Slot 18", cap, sizeof cap) == 0 &&
          irfs_write(IRFS_CLONE, 19, "After", cap, sizeof cap) == 0, "slots 18 and 20 written");
    CHECK(catalog_count(&cat, MENU_CLONE) == IR_CLONE_SLOTS + IR_TCAP_COUNT, "%d Clone items",
          catalog_count(&cat, MENU_CLONE));
    struct catalog_item it;
    int ok = 1;
    for (int i = 0; i < IR_CLONE_SLOTS; i++)
        ok &= catalog_item(&cat, MENU_CLONE, i, &it) == 0 && it.id == IR_CLONE_ID(i);
    CHECK(ok, "their ids are 0x0F000000 + slot (the directory's for the first 10)");
    for (int i = IR_CLONE_COUNT; i < IR_CLONE_SLOTS; i++)
        ok &= ir_dir_find(&cat.irs, IR_CLONE_ID(i)) < 0;
    CHECK(ok, "no directory entry has the ids of slots 11..20");
    CHECK(catalog_item(&cat, MENU_CLONE, 12, &it) == 0 && strcmp(it.name, "Clone 13") == 0,
          "an empty slot past 10 is named like the directory's (%s)", it.name);
    CHECK(catalog_item(&cat, MENU_CLONE, 19, &it) == 0 && strcmp(it.name, "After") == 0,
          "a written one by its stored name (%s)", it.name);
    int menu = MENU_CLONE, index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_CLONE_ID(17), &index) == RESOLVE_EXACT && menu == MENU_CLONE && index == 17,
          "a preset's id 0x0F000011 finds slot 18 (%d)", index);
    CHECK(catalog_data(&cat, MENU_CLONE, 17) == ir_clone_data(&cat.irs, 17) && catalog_data(&cat, MENU_CLONE, 17),
          "and its data");
    CHECK(catalog_item(&cat, MENU_CLONE, IR_CLONE_SLOTS + IR_TCAP_COUNT, &it) != 0, "no item 71");

    /* the 50 tone captures (fw/tcap_store.c) follow the Clone file system's 20, at 0x1E000000 + slot */
    struct tcap_header h = {0};
    int16_t taps[TCAP_TAPS];
    memcpy(h.magic, TCAP_MAGIC, 4);
    h.version = TCAP_VERSION;
    h.mode = TCAP_AMP;
    h.taps_log2 = TCAP_TAPS_LOG2;
    h.sample_rate = 44100;
    strcpy(h.name, "Brit 800");
    for (int i = 0; i < TCAP_TAPS; i++)
        taps[i] = (int16_t)(i * 3);
    h.crc32 = tcap_crc(&h, taps);
    menu = MENU_CLONE;
    index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_TCAP_ID(3), &index) == RESOLVE_MISSING,
          "a preset whose capture was never written passes the signal (%d)", index);
    CHECK(tcap_put(3, &h, taps) == 0, "a tone capture in bank slot 3");
    CHECK(catalog_item(&cat, MENU_CLONE, IR_CLONE_SLOTS + 3, &it) == 0 && it.id == IR_TCAP_ID(3) &&
          strcmp(it.name, "Brit 800") == 0, "Clone item 23 is tone capture 4, by its stored name (%s)", it.name);
    uint32_t toff = catalog_data(&cat, MENU_CLONE, IR_CLONE_SLOTS + 3);
    CHECK(toff && toff == tcap_data_off(3), "its data is the bank's record (%#x)", toff);
    CHECK(catalog_clone_kind(&cat, IR_CLONE_SLOTS + 3) == CLONE_TCAP, "and it is a TCAP capture");
    /* a damaged record (a tap changed, a write cut by a power failure, another format) is no capture: the item
       falls back to the original's Clone module and a preset of it passes the signal */
    uint8_t *img = host_flash_image();
    img[toff + TCAP_HEADER_SIZE] ^= 0x01;
    CHECK(catalog_clone_kind(&cat, IR_CLONE_SLOTS + 3) == CLONE_ORIGINAL, "a damaged tap: no capture");
    menu = MENU_CLONE;
    index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_TCAP_ID(3), &index) == RESOLVE_MISSING,
          "and its preset passes the signal (%d)", index);
    img[toff + TCAP_HEADER_SIZE] ^= 0x01;
    CHECK(tcap_get(3, 0, 0) == 0, "the record is intact again");
    img[toff + 4] = 2;
    CHECK(catalog_clone_kind(&cat, IR_CLONE_SLOTS + 3) == CLONE_ORIGINAL, "another version: no capture");
    img[toff + 4] = TCAP_VERSION;
    img[toff] = 'X';
    CHECK(catalog_clone_kind(&cat, IR_CLONE_SLOTS + 3) == CLONE_ORIGINAL, "another magic: no capture");
    img[toff] = TCAP_MAGIC[0];
    menu = MENU_CLONE;
    index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_TCAP_ID(3), &index) == RESOLVE_EXACT && menu == MENU_CLONE &&
          index == IR_CLONE_SLOTS + 3, "a preset's id 0x1E000003 finds it (%d)", index);
    CHECK(tcap_delete(3) == 0, "the capture is deleted");
    menu = MENU_CLONE;
    index = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_TCAP_ID(3), &index) == RESOLVE_MISSING && index == CATALOG_MISSING,
          "the slot then passes the signal, never another clone (%d)", index);
    CHECK(catalog_clone_kind(&cat, IR_CLONE_SLOTS + 3) == CLONE_ORIGINAL && !catalog_data(&cat, MENU_CLONE,
          IR_CLONE_SLOTS + 3), "an empty one has no capture kind and no data");
}

/* ------------------------------------------------- the editor protocol's tone capture commands (editor/wv_tcap_msgs.c) */

#define TCAP_ENTRY 19                       /* {u8 used, u8 mode, char name[17]} */

struct server srv;                          /* the handlers' context (editor/server.c on the pedal) */

/* the answer the handlers sent last, as the server would write it */
static struct {
    uint32_t cmd, n;
    uint8_t data[8 + TCAP_RECORD_SIZE];
} answer;

void reply(uint32_t cmd, const void *payload, uint32_t n)
{
    answer.cmd = cmd;
    answer.n = n;
    memcpy(answer.data, payload, n < sizeof answer.data ? n : sizeof answer.data);
}

static uint32_t answer_word(unsigned k)
{
    return k * 4 + 4 <= answer.n ? (uint32_t)answer.data[4 * k] | (uint32_t)answer.data[4 * k + 1] << 8 |
                                  (uint32_t)answer.data[4 * k + 2] << 16 |
                                  (uint32_t)answer.data[4 * k + 3] << 24 : 0;
}

/* one request as the server hands it to a group: {u32 cmd, u32 n, the payload} */
static void send(uint32_t cmd, const void *payload, uint32_t n, void (*group)(const struct msg *))
{
    static uint8_t buf[8 + 16 + TCAP_RECORD_SIZE];
    memcpy(buf, &cmd, 4);
    memcpy(buf + 4, &n, 4);
    if (n)
        memcpy(buf + 8, payload, n);
    const struct msg m = { cmd, buf, 8 + n, 8 + n, FLAG_REQUEST };
    group(&m);
}

static void request(uint32_t cmd, const void *payload, uint32_t n)
{
    send(cmd, payload, n, msg_waveod_tcap);
}

static void request_rig(uint32_t cmd, const void *payload, uint32_t n)
{
    send(cmd, payload, n, msg_waveod_rig);
}

static void tcap_record(struct tcap_header *h, int16_t *taps, enum tcap_mode mode, const char *name, int seed)
{
    memset(h, 0, sizeof *h);
    memcpy(h->magic, TCAP_MAGIC, 4);
    h->version = TCAP_VERSION;
    h->mode = (uint8_t)mode;
    h->taps_log2 = TCAP_TAPS_LOG2;
    h->sample_rate = 44100;
    strncpy(h->name, name, TCAP_NAME_LEN);
    for (int i = 0; i < TCAP_TAPS; i++)
        taps[i] = (int16_t)(i * seed - 1000);
    h->crc32 = tcap_crc(h, taps);
}

static void tcap_write(uint32_t slot, const struct tcap_header *h, const int16_t *taps)
{
    uint8_t rec[TCAP_RECORD_SIZE];
    memcpy(rec, h, TCAP_HEADER_SIZE);
    memcpy(rec + TCAP_HEADER_SIZE, taps, TCAP_TAP_BYTES);
    uint32_t args[2] = { slot, TCAP_RECORD_SIZE };
    uint8_t payload[8 + TCAP_RECORD_SIZE];
    memcpy(payload, args, 8);
    memcpy(payload + 8, rec, TCAP_RECORD_SIZE);
    request(0x1F000032u, payload, sizeof payload);
}

static void tcap_read_back(uint32_t slot, uint8_t *rec, uint32_t *n)
{
    uint32_t args = slot;
    request(0x1F000031u, &args, 4);
    *n = answer_word(1) <= TCAP_RECORD_SIZE ? answer_word(1) : 0;
    if (rec && *n)
        memcpy(rec, answer.data + 8, *n);
}

static void tcap_delete_req(uint32_t slot)
{
    request(0x1F000033u, &slot, 4);
}

void test_tcap_commands(void)
{
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);
    tcap_open();
    static struct rig r;
    memset(&r, 0, sizeof r);
    if (catalog_open(&r.cat) != 0) {
        CHECK(0, "catalog_open with the tone capture bank");
        return;
    }
    srv.rig = &r;

    static struct tcap_header h, h2;
    static int16_t taps[TCAP_TAPS], taps2[TCAP_TAPS];
    static uint8_t writing[TCAP_RECORD_SIZE];
    tcap_record(&h, taps, TCAP_AMP, "Brit 800", 3);
    CHECK(tcap_put(3, &h, taps) == 0, "a capture in bank slot 3");

    /* list: 50 entries of 19 bytes in one message, the written slot used with its mode and name */
    request(0x1F000030u, 0, 0);
    CHECK(answer.cmd == 0x1F000030u && answer.n == TCAP_SLOTS * TCAP_ENTRY,
          "the list answers 50 entries in one message (%u bytes)", answer.n);
    const uint8_t *e = answer.data + 3 * TCAP_ENTRY;
    CHECK(e[0] == 1 && e[1] == TCAP_AMP && memcmp(e + 2, h.name, TCAP_NAME_LEN) == 0,
          "bank slot 3 is used, an amp capture named %s", "Brit 800");
    int only = 1;
    for (int s = 0; s < TCAP_SLOTS; s++)
        only &= s == 3 ? answer.data[s * TCAP_ENTRY] == 1 : answer.data[s * TCAP_ENTRY] == 0;
    CHECK(only, "the other slots are empty");

    /* read: the 1184-byte record as the bank holds it (n = 0 for a slot that holds nothing) */
    uint32_t n = 0;
    tcap_read_back(3, writing, &n);
    CHECK(answer.cmd == 0x1F000031u && answer_word(0) == 3 && n == TCAP_RECORD_SIZE,
          "the read answers slot 3 and its 1184 bytes (%u)", n);
    uint32_t at = tcap_data_off(3);
    CHECK(at && memcmp(writing, host_flash_image() + at, TCAP_RECORD_SIZE) == 0, "the bytes are the record");
    tcap_read_back(4, writing, &n);
    CHECK(n == 0 && answer.n == 8, "an empty slot reads as no record (%u)", n);
    tcap_read_back(50, writing, &n);
    CHECK(n == 0, "a slot past 49 reads as no record");

    /* write: a second capture, validated, stored with the audio suspended, then read back and in the catalog */
    tcap_record(&h2, taps2, TCAP_STOMP, "AC30", 7);
    int windows = test_flash_windows, guarded = test_flash_writes_guarded, builds = test_chain_builds();
    uint32_t programs = host_flash_programs;
    tcap_write(7, &h2, taps2);
    CHECK(answer.cmd == 0x1F000032u && answer_word(0) == 7 && (int32_t)answer_word(1) == 0,
          "the write answers slot 7 and no error (%d)", (int)answer_word(1));
    CHECK(test_flash_windows == windows + 1, "the write opened one flash window");
    CHECK(host_flash_programs > programs, "the record reached the flash (%u programs)",
          (unsigned)(host_flash_programs - programs));
    CHECK(test_flash_writes_guarded - guarded == (int)(host_flash_programs - programs),
          "every program of it ran inside the window (%d inside, %u outside)",
          test_flash_writes_guarded - guarded, (unsigned)(host_flash_programs - programs));
    CHECK(test_chain_builds() > builds, "and the chain was rebuilt (%d builds)", test_chain_builds() - builds);
    n = 0;
    tcap_read_back(7, writing, &n);
    CHECK(n == TCAP_RECORD_SIZE && memcmp(writing, &h2, TCAP_HEADER_SIZE) == 0 &&
          memcmp(writing + TCAP_HEADER_SIZE, taps2, TCAP_TAP_BYTES) == 0, "it reads back as it was written");
    struct catalog_item item;
    CHECK(catalog_clone_kind(&r.cat, IR_CLONE_SLOTS + 7) == CLONE_TCAP, "the catalog sees it as a capture");
    CHECK(catalog_item(&r.cat, MENU_CLONE, IR_CLONE_SLOTS + 7, &item) == 0 && strcmp(item.name, "AC30") == 0,
          "by its stored name (%s)", item.name);

    /* a record damaged in the flash (a tap changed, a write cut by a power failure): no record, and not used */
    uint32_t off7 = tcap_data_off(7);
    host_flash_image()[off7 + TCAP_HEADER_SIZE] ^= 1;
    n = 0;
    tcap_read_back(7, writing, &n);
    CHECK(n == 0 && answer.n == 8, "a damaged record reads as no record (%u)", n);
    request(0x1F000030u, 0, 0);
    CHECK(answer.data[7 * TCAP_ENTRY] == 0, "and is listed as an empty slot");
    host_flash_image()[off7 + TCAP_HEADER_SIZE] ^= 1;
    CHECK(tcap_get(7, 0, 0) == 0, "the record is intact again");

    /* a record that does not pass: refused, and nothing is written */
    windows = test_flash_windows;
    programs = host_flash_programs;
    h2.crc32 ^= 1;
    tcap_write(8, &h2, taps2);
    CHECK((int32_t)answer_word(1) == -12, "a damaged CRC is refused (%d)", (int)answer_word(1));
    CHECK(host_flash_programs == programs && test_flash_windows == windows && tcap_get(8, 0, 0) != 0,
          "and nothing reached the flash");
    h2.crc32 ^= 1;
    h2.magic[0] = 'X';
    tcap_write(8, &h2, taps2);
    CHECK((int32_t)answer_word(1) == -12, "another format is refused (%d)", (int)answer_word(1));
    h2.magic[0] = TCAP_MAGIC[0];
    tcap_write(8, &h2, taps2);                  /* the same record, whole: accepted */
    CHECK((int32_t)answer_word(1) == 0 && tcap_get(8, 0, 0) == 0, "the record itself is accepted");

    /* a bad slot, and records the message does not carry whole */
    windows = test_flash_windows;
    programs = host_flash_programs;
    tcap_write(50, &h2, taps2);
    CHECK((int32_t)answer_word(1) == -10, "slot 50 is refused (%d)", (int)answer_word(1));
    uint8_t short_record[8 + TCAP_RECORD_SIZE - 1];
    uint32_t args[2] = { 9, TCAP_RECORD_SIZE - 1 };
    memcpy(short_record, args, 8);
    memcpy(short_record + 8, &h2, TCAP_RECORD_SIZE - 1);
    request(0x1F000032u, short_record, sizeof short_record);
    CHECK((int32_t)answer_word(1) == -12, "a record of the wrong length is refused (%d)", (int)answer_word(1));
    /* the record declared but cut short (a lost chunk), and a length no message could carry */
    uint8_t cut[8 + 16];
    uint32_t cut_args[2] = { 9, TCAP_RECORD_SIZE };
    memcpy(cut, cut_args, 8);
    memcpy(cut + 8, &h2, 16);
    request(0x1F000032u, cut, sizeof cut);
    CHECK((int32_t)answer_word(1) == -12, "a record cut short is refused (%d)", (int)answer_word(1));
    uint32_t huge[2] = { 9, 0xFFFFFFFFu };
    request(0x1F000032u, huge, sizeof huge);
    CHECK((int32_t)answer_word(1) == -12, "a length that cannot be carried is refused (%d)", (int)answer_word(1));
    CHECK(host_flash_programs == programs && test_flash_windows == windows, "and none of them wrote the flash");

    /* delete: the slot is empty afterwards, on this run and after the scan at start-up (the bank keeps a record of
       the slot that is not a capture), the chain is rebuilt and a block of the preset in play that held the slot has
       nothing to play */
    tcap_write(7, &h2, taps2);
    CHECK((int32_t)answer_word(1) == 0 && tcap_get(7, 0, 0) == 0, "slot 7 holds a capture again");
    windows = test_flash_windows;
    builds = test_chain_builds();
    tcap_delete_req(7);
    CHECK(answer.cmd == 0x1F000033u && answer.n == 8 && answer_word(0) == 7 && (int32_t)answer_word(1) == 0,
          "the delete answers slot 7 and no error in its 8 bytes (n %u, %d)", answer.n, (int)answer_word(1));
    CHECK(test_flash_windows == windows + 1, "it opened one flash window");
    CHECK(test_chain_builds() > builds, "and rebuilt the chain (%d builds)", test_chain_builds() - builds);
    n = 0;
    tcap_read_back(7, writing, &n);
    CHECK(n == 0 && answer.n == 8, "the slot reads as no record (%u)", n);
    request(0x1F000030u, 0, 0);
    CHECK(answer.data[7 * TCAP_ENTRY] == 0, "and is listed as an empty slot");
    CHECK(catalog_clone_kind(&r.cat, IR_CLONE_SLOTS + 7) == CLONE_ORIGINAL && !catalog_data(&r.cat, MENU_CLONE,
          IR_CLONE_SLOTS + 7), "a block of it is not a capture and has no data: the signal passes");
    tcap_open();                                /* the pedal's start-up scan, from the flash alone */
    CHECK(tcap_get(7, 0, 0) != 0, "after the start-up scan the slot is still empty");
    CHECK(tcap_get(8, 0, 0) == 0, "the record beside it is untouched");
    tcap_write(7, &h2, taps2);                  /* and the slot takes a capture again */
    CHECK((int32_t)answer_word(1) == 0 && tcap_get(7, 0, 0) == 0, "a new capture in the slot the delete emptied");

    /* a message that does not carry its slot is not slot 0: a cut or corrupt payload would read 0 there, and 0 is a
       real slot. It asks for a slot that cannot exist (-10) and nothing is written. */
    tcap_write(0, &h, taps);
    CHECK((int32_t)answer_word(1) == 0 && tcap_get(0, 0, 0) == 0, "a capture in bank slot 0 to protect");
    windows = test_flash_windows;
    programs = host_flash_programs;
    request(0x1F000033u, 0, 0);                  /* 8 bytes: {cmd, n} and no slot at all */
    CHECK((int32_t)answer_word(1) == -10 && answer_word(0) == 0xFFFFFFFFu && answer.n == 8,
          "a delete with no payload is refused and echoes no slot (%#x, %d)", answer_word(0),
          (int)answer_word(1));
    request(0x1F000033u, "abc", 3);              /* three bytes of a slot */
    CHECK((int32_t)answer_word(1) == -10, "and one cut inside its slot too (%d)", (int)answer_word(1));
    CHECK(host_flash_programs == programs && test_flash_windows == windows, "neither wrote the flash");
    CHECK(tcap_get(0, 0, 0) == 0, "slot 0 still holds its capture");

    /* a slot past the bank, and a flash that refuses the delete: -10 and -11, the record kept */
    windows = test_flash_windows;
    programs = host_flash_programs;
    tcap_delete_req(50);
    CHECK((int32_t)answer_word(1) == -10 && answer_word(0) == 50, "slot 50 is refused (%d)", (int)answer_word(1));
    CHECK(host_flash_programs == programs && test_flash_windows == windows, "and nothing wrote the flash");
    host_flash_fail_programs = 1;                /* the program the delete needs fails, as a worn page does */
    tcap_delete_req(7);
    CHECK((int32_t)answer_word(1) == -11, "a flash that refuses it answers -11 (%d)", (int)answer_word(1));
    CHECK(tcap_get(7, 0, 0) == 0, "and the record is still there");
    CHECK(host_flash_fail_programs == 0, "the fault was spent: no later test writes with it armed");

    /* The Clone menu as the Studio's browser lists it (0x1F000017): the tone capture bank's items are named
       "Capturas" (a block of waveod's there is the capture block), a file-system slot with a NAM capture "NAM". */
    uint32_t arg[2] = { MENU_CLONE, IR_CLONE_SLOTS + 3 };
    request_rig(0x1F000017u, arg, sizeof arg);
    const uint8_t *d = answer.data;
    uint32_t idx = answer.n > 13 ? (uint32_t)d[13] | (uint32_t)d[14] << 8 : 0;
    uint32_t cid = answer.n > 19 ? (uint32_t)d[15] | (uint32_t)d[16] << 8 | (uint32_t)d[17] << 16 |
                                   (uint32_t)d[18] << 24 : 0;
    unsigned nl = answer.n > 20 ? d[20] : 0;
    unsigned tl = answer.n > 21 + nl ? d[21 + nl] : 0;
    const char *type = (const char *)d + 22 + nl;
    CHECK(answer.cmd == 0x1F000017u && answer_word(0) == MENU_CLONE && answer_word(2) == IR_CLONE_SLOTS + 3 &&
          answer.n > 22 && d[12] > 0,
          "the catalog lists the Clone menu from item 24 (%u items)", answer.n > 12 ? d[12] : 0);
    CHECK(idx == IR_CLONE_SLOTS + 3 && cid == IR_TCAP_ID(3) && d[19] == 1 && tl == 8 &&
          memcmp(type, "Capturas", 8) == 0, "Clone item 24 is a tone capture: Capturas, not NAM (%.*s)", (int)tl, type);

    static uint8_t nam[NAM_CAPTURE_BYTES];
    struct nam_capture nh;
    memset(&nh, 0, sizeof nh);
    nh.magic = NAM_CAPTURE_MAGIC;
    nh.version = NAM_CAPTURE_VERSION;
    nh.nweights = A2_NUM_WEIGHTS;
    nh.sample_rate = 44100.0f;
    memcpy(nam, &nh, sizeof nh);
    static uint8_t clone_before[FLASH_CLONE_FS_SIZE];
    uint8_t *img = host_flash_image();
    memcpy(clone_before, img + FLASH_CLONE_FS, sizeof clone_before);
    irfs_mount();
    CHECK(irfs_write(IRFS_CLONE, 5, "NAM one", nam, sizeof nam) == 0, "a NAM capture in Clone slot 6");
    arg[0] = MENU_CLONE, arg[1] = 5;
    request_rig(0x1F000017u, arg, sizeof arg);
    d = answer.data;
    nl = answer.n > 20 ? d[20] : 0;
    tl = answer.n > 21 + nl ? d[21 + nl] : 0;
    type = (const char *)d + 22 + nl;
    CHECK(answer.n > 22 && d[12] > 0 && ((uint32_t)d[13] | (uint32_t)d[14] << 8) == 5 && tl == 3 &&
          memcmp(type, "NAM", 3) == 0, "a file-system slot with a NAM capture: NAM (%.*s)", (int)tl, type);
    memcpy(img + FLASH_CLONE_FS, clone_before, sizeof clone_before);
    irfs_mount();

    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);
    tcap_open();
    srv.rig = 0;
}

/* the two areas as they were around fn, for the tests after it */
static void keeping_areas(void (*fn)(void))
{
    static uint8_t user[FLASH_USER_IR_FS_SIZE], clone[FLASH_CLONE_FS_SIZE];
    uint8_t *flash = host_flash_image();
    memcpy(user, flash + FLASH_USER_IR_FS, sizeof user);
    memcpy(clone, flash + FLASH_CLONE_FS, sizeof clone);
    irfs_mount();
    fn();
    memcpy(flash + FLASH_USER_IR_FS, user, sizeof user);
    memcpy(flash + FLASH_CLONE_FS, clone, sizeof clone);
    irfs_mount();
}

void test_clone_catalog(void)
{
    keeping_areas(clone_catalog);
}

void test_editor(void)
{
    test_lzo();
    keeping_areas(test_fs);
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
