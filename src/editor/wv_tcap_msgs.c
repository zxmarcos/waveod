/*
 * Group 0xF of the editor protocol, protocol 27: the tone capture bank (fw/tcap_store.h) for waveod Studio, which
 * lists, reads and writes the 50 memories. Requests and answers as in editor/wv_msgs.c; a record is a capture as
 * the bank stores it (fw/tcap_format.h): the 160-byte struct tcap_header, then TCAP_TAPS int16 taps, 1184 bytes.
 *
 *   0x1F000034 tcap list  {}                            -> 50 x {u8 used, u8 mode (enum tcap_mode), char name[17]},
 *                                                          slot 0 first: 950 bytes in one message (WV_CHUNK holds
 *                                                          them, so there is no paging). used = a record passing
 *                                                          its magic, version and CRC; mode and name are its
 *                                                          header's (an empty slot: 0 and no name)
 *   0x1F000035 tcap read  {u32 slot}                    -> {u32 slot, u32 n, the record}; n = 0 for an empty or
 *                                                          invalid slot
 *   0x1F000036 tcap write {u32 slot, u32 n, the record} -> {u32 slot, i32 error}; the header and its CRC are
 *                                                          checked before anything is written. -10 no such slot
 *                                                          (>= 50); -12 not a capture record (the message short of
 *                                                          the n bytes it declares, n != 1184, or the magic,
 *                                                          version, tap count or CRC wrong); -11 the flash refused
 *                                                          it. The audio keeps playing and nothing in it reads the
 *                                                          flash (engine_flash_begin / end, as media_msgs.c);
 *                                                          then the chain is rebuilt (rig_rebuild), so a block
 *                                                          of the preset in play that holds the slot plays the
 *                                                          new capture from the next block
 *   0x1F000037 tcap delete {u32 slot}                   -> {u32 slot, i32 error}; the slot is empty afterwards, on
 *                                                          this run and after the next start-up (tcap_store.c
 *                                                          writes a record of the slot that is not a capture; a
 *                                                          slot that holds nothing needs none and is answered 0). -10
 *                                                          no such slot (>= 50), or a message that does not carry
 *                                                          its slot; -11 the flash refused the record. The flash
 *                                                          is written inside engine_flash_begin / end and the
 *                                                          chain is rebuilt, so a block of the preset in play that
 *                                                          held the slot resolves as missing and passes the signal
 *                                                          from the next block
 */
#include "editor/server.h"
#include "engine/audio_engine.h"
#include "fw/tcap_store.h"
#include "model/rig.h"
#include <string.h>
#include "platform/sdram.h"
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define SLOT_ENTRY (2 + TCAP_NAME_LEN)      /* {u8 used, u8 mode, char name[TCAP_NAME_LEN]} */

static uint8_t out[8 + TCAP_RECORD_SIZE] SDRAM_BSS;   /* OCRAM (the SDRAM is full up to the looper's buffer): a read's
                                               answer; a list's is SLOT_ENTRY * TCAP_SLOTS, smaller */

_Static_assert(TCAP_NAME_LEN == 17 && SLOT_ENTRY == 19,
               "the entry is the protocol's 19 bytes: used, mode and the header's 17-byte name");
_Static_assert(SLOT_ENTRY * TCAP_SLOTS <= sizeof out, "the 50 entries fit the answer buffer");

static void w32(unsigned at, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        out[at + i] = (uint8_t)(v >> (8 * i));
}

static void tcap_list(const struct msg *m)
{
    for (int slot = 0; slot < TCAP_SLOTS; slot++) {
        uint8_t *e = out + (unsigned)slot * SLOT_ENTRY;
        struct tcap_header h;
        memset(e, 0, SLOT_ENTRY);
        if (tcap_get(slot, &h, 0) != 0)
            continue;                       /* empty, out of range or failing its magic, version or CRC */
        e[0] = 1;
        e[1] = h.mode;
        memcpy(e + 2, h.name, TCAP_NAME_LEN);
    }
    reply(m->cmd, out, SLOT_ENTRY * (uint32_t)TCAP_SLOTS);
}

static void tcap_read(const struct msg *m)
{
    uint32_t slot = msg_word(m, 2), n = 0;
    struct tcap_header h;
    const int16_t *taps = 0;
    if (slot < TCAP_SLOTS && tcap_get((int)slot, &h, &taps) == 0 && taps) {
        memcpy(out + 8, &h, TCAP_HEADER_SIZE);
        memcpy(out + 8 + TCAP_HEADER_SIZE, taps, TCAP_TAP_BYTES);
        n = TCAP_RECORD_SIZE;
    }
    w32(0, slot);
    w32(4, n);
    reply(m->cmd, out, 8 + n);
}

/* whether the message carries a capture the bank would hold: exactly one record, the format's magic, version and
   tap count (tcap_is), then its CRC over the header and the taps — the one tcap_put stores, the header's reserved
   bytes being zero in a record the Studio writes */
static int record_ok(const uint8_t *rec, uint32_t n, struct tcap_header *h, const int16_t **taps)
{
    if (n != TCAP_RECORD_SIZE || !tcap_is(rec, n))
        return -1;
    memcpy(h, rec, sizeof *h);
    *taps = (const int16_t *)(const void *)(rec + TCAP_HEADER_SIZE);
    return h->crc32 == tcap_crc(h, *taps) ? 0 : -1;
}

static void tcap_write(const struct msg *m)
{
    uint32_t slot = msg_word(m, 2), n = msg_word(m, 3);
    int err = -10;
    if (slot < TCAP_SLOTS) {                            /* -10 is the slot's alone */
        struct tcap_header h;
        const int16_t *taps;
        err = -12;                                      /* the message does not carry the record it declares */
        if (m->len >= 16 && n <= m->len - 16 && record_ok(m->data + 16, n, &h, &taps) == 0) {
            int flash = engine_flash_begin();   /* the audio plays on: nothing in it reads the flash */
            err = tcap_put((int)slot, &h, taps) == 0 ? 0 : -11;
            engine_flash_end(flash);
            if (!err)
                rig_rebuild(srv.rig);           /* a block of the preset in play picks the capture up */
        }
    }
    w32(0, slot);
    w32(4, (uint32_t)err);
    reply(m->cmd, out, 8);
}

/* the slot's capture goes: tcap_delete appends a record of the slot that is not a capture, so the slot is empty on
   this run and after the next start-up. The chain is rebuilt, so a block of the preset in play that held the slot
   resolves as missing and passes the signal from the next block (catalog.c). A message that does not carry its slot
   asks for one that cannot exist: msg_word would read 0 (slot 0) out of a cut payload. */
static void tcap_forget(const struct msg *m)
{
    uint32_t slot = m->len >= 12 ? msg_word(m, 2) : 0xFFFFFFFFu;
    int err = -10;
    if (slot < TCAP_SLOTS) {                            /* -10 is the slot's alone */
        int flash = engine_flash_begin();   /* the audio plays on unless the chain reads the flash */
        err = tcap_delete((int)slot) == 0 ? 0 : -11;
        engine_flash_end(flash);
        if (!err)
            rig_rebuild(srv.rig);
    }
    w32(0, slot);
    w32(4, (uint32_t)err);
    reply(m->cmd, out, 8);
}

void msg_waveod_tcap(const struct msg *m)
{
    switch (m->cmd) {
    case CMD_WV_TCAP_LIST: tcap_list(m); break;
    case CMD_WV_TCAP_READ: tcap_read(m); break;
    case CMD_WV_TCAP_WRITE: tcap_write(m); break;
    case CMD_WV_TCAP_DELETE: tcap_forget(m); break;
    }
}
