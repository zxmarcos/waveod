#include "fw/tcap_store.h"
#include "fw/crc32.h"
#include "fw/flash_map.h"
#include "fw/wv_store.h"
#include <stddef.h>
#include <string.h>
#include "ui/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define TYPE_TCAP 0                     /* key = slot */
#define TYPE_CAL  1                     /* key 0: the loopback calibration */

_Static_assert(sizeof(struct tcap_header) == TCAP_HEADER_SIZE,
               "struct tcap_header must keep the design's 160 bytes");

/* main-loop buffers in the common .bss (OCRAM): SDRAM_BSS is kept for what does not need the OCRAM's speed and
   has room reserved; the bank's state and the record on its way to the flash do not (docs/architecture.md) */
static struct wvs tcap_bank;
static uint8_t tcap_rec[TCAP_RECORD_SIZE];   /* the header and the taps on their way to the flash */

void tcap_open(void)
{
    wvs_init(&tcap_bank, FLASH_TCAP, FLASH_TCAP_SIZE);
}

uint32_t tcap_crc(const struct tcap_header *h, const int16_t *taps)
{
    const uint8_t *p = (const uint8_t *)h;
    const unsigned at = (unsigned)offsetof(struct tcap_header, crc32);
    uint32_t crc = crc32(0, p, at);
    crc = crc32(crc, p + at + sizeof h->crc32, sizeof *h - at - sizeof h->crc32);
    return taps ? crc32(crc, (const uint8_t *)taps, TCAP_TAP_BYTES) : crc;
}

int tcap_get(int slot, struct tcap_header *h, const int16_t **taps)
{
    if (slot < 0 || slot >= TCAP_SLOTS)
        return -1;
    unsigned len;
    const uint8_t *rec = wvs_get_on(&tcap_bank, TYPE_TCAP, slot, &len);
    if (!rec || len != TCAP_RECORD_SIZE)
        return -1;
    struct tcap_header head;
    memcpy(&head, rec, sizeof head);
    const int16_t *at = (const int16_t *)(const void *)(rec + sizeof head);
    if (memcmp(head.magic, TCAP_MAGIC, 4) != 0 || head.version != TCAP_VERSION ||
        head.crc32 != tcap_crc(&head, at))
        return -1;
    if (h)
        *h = head;
    if (taps)
        *taps = at;
    return 0;
}

int tcap_put(int slot, const struct tcap_header *h, const int16_t *taps)
{
    if (slot < 0 || slot >= TCAP_SLOTS || !h || !taps)
        return -1;
    struct tcap_header head = *h;
    memcpy(head.magic, TCAP_MAGIC, 4);
    head.version = TCAP_VERSION;
    head.taps_log2 = TCAP_TAPS_LOG2;
    head.reserved = 0;
    memset(head.reserved2, 0, sizeof head.reserved2);
    memset(head.reserved3, 0, sizeof head.reserved3);
    memset(head.reserved4, 0, sizeof head.reserved4);
    head.crc32 = tcap_crc(&head, taps);
    memcpy(tcap_rec, &head, sizeof head);
    memcpy(tcap_rec + sizeof head, taps, TCAP_TAP_BYTES);
    return wvs_put_on(&tcap_bank, TYPE_TCAP, slot, tcap_rec, TCAP_RECORD_SIZE) == 0 ? 0 : -1;
}

/* what a deleted slot keeps: a record of the slot that is shorter than a capture, so tcap_get refuses it and the slot
   reads empty. The log's newest record of a (type, key) is the one the index keeps, and the scan at start-up builds
   the index from the flash, so this outlives the power (wvs_forget_on alone would bring the capture back on the next
   start-up) and the clean-up then drops the capture as unreferenced. A slot that holds nothing (an empty one, or a
   record that already fails its header) needs no record of its own: nothing reads it as a capture. */
static const uint8_t tombstone[1] = { 0 };

int tcap_delete(int slot)
{
    if (slot < 0 || slot >= TCAP_SLOTS)
        return -1;
    if (tcap_get(slot, 0, 0) != 0)
        return 0;                           /* nothing to delete: an empty (or already refused) slot */
    return wvs_put_on(&tcap_bank, TYPE_TCAP, slot, tombstone, sizeof tombstone) == 0 ? 0 : -1;
}

int tcap_name(int slot, char out[TCAP_NAME_LEN + 1])
{
    struct tcap_header h;
    if (!out || tcap_get(slot, &h, 0) != 0)
        return -1;
    memcpy(out, h.name, TCAP_NAME_LEN);
    out[TCAP_NAME_LEN] = 0;
    return 0;
}

uint32_t tcap_data_off(int slot)
{
    uint32_t off;
    unsigned len;
    if (slot < 0 || slot >= TCAP_SLOTS ||
        wvs_offset_on(&tcap_bank, TYPE_TCAP, slot, &off, &len) != 0 || len != TCAP_RECORD_SIZE)
        return 0;                           /* a deleted slot's tombstone is shorter: no data to play */
    return off;
}

int tcap_cal_put(const void *data, uint32_t len)
{
    if (!data || !len || len > WVS_PAYLOAD_MAX)
        return -1;
    return wvs_put_on(&tcap_bank, TYPE_CAL, 0, data, (unsigned)len) == 0 ? 0 : -1;
}

const uint8_t *tcap_cal_get(uint32_t *len)
{
    unsigned n = 0;
    const uint8_t *p = wvs_get_on(&tcap_bank, TYPE_CAL, 0, &n);
    if (len)
        *len = p ? n : 0;                   /* no calibration: its length is zero, not the caller's stale value */
    return p;
}
