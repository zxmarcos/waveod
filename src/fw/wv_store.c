#include "fw/wv_store.h"
#include "fw/bytes.h"
#include "fw/crc32.h"
#include "fw/flash_map.h"
#include "platform/flash.h"
#include "platform/sdram.h"
#include <string.h>

#define SECTOR_HDR   16
#define REC_HDR      16
#define ALIGN        16
#define SECTOR_MAGIC 0x31535657u            /* "WVS1" */
#define REC_MAGIC    0x5257u                /* "WR" */
#define RESERVE      1                      /* free sectors kept for the clean-up */

enum { S_FREE, S_DIRTY, S_USED };           /* erased, holding something else, ours */

static uint32_t sector_off(const struct wvs *s, int i)
{
    return s->base + (uint32_t)i * FLASH_SECTOR_SIZE;
}

static int blank(const uint8_t *p, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        if (p[i] != 0xff)
            return 0;
    return 1;
}

static unsigned round_up(unsigned n)
{
    return (n + ALIGN - 1) & ~(unsigned)(ALIGN - 1);
}

/* a valid record at `off` inside its sector: its total size, 0 = the end of the records (erased), -1 = damage;
   *type = -1 for an intact record of a type later firmware added (stepped over, not indexed, dropped by a
   clean-up) */
static int check_record(uint32_t off, uint32_t end, int *type, int *key, uint32_t *seq)
{
    const uint8_t *h = flash_ptr(off, REC_HDR);
    if (!h || off + REC_HDR > end)
        return 0;
    if (blank(h, REC_HDR))
        return 0;
    unsigned len = rd16(h + 6);
    if (rd16(h) != REC_MAGIC || rd16(h + 4) >= WVS_KEYS || off + REC_HDR + len > end)
        return -1;
    const uint8_t *body = flash_ptr(off + REC_HDR, len);
    uint32_t crc = crc32(crc32(0, h, 12), body, len);
    if (crc != rd32(h + 12))
        return -1;
    *type = h[2] < WVS_TYPES ? h[2] : -1;
    *key = rd16(h + 4);
    *seq = rd32(h + 8);
    return (int)round_up(REC_HDR + len);
}

static void scan_sector(struct wvs *s, int i)
{
    uint32_t base = sector_off(s, i), end = base + FLASH_SECTOR_SIZE, off = base + SECTOR_HDR;
    for (;;) {
        int type, key;
        uint32_t seq;
        int size = check_record(off, end, &type, &key, &seq);
        if (size == 0)
            break;
        if (size < 0) {                     /* cut short or damaged: append nothing more here */
            off = end;
            break;
        }
        struct wvs_index *e = type >= 0 ? &s->index[type][key] : 0;
        if (e && (!e->addr || seq > e->seq)) {
            e->addr = off;
            e->seq = seq;
        }
        if (seq >= s->next_seq)
            s->next_seq = seq + 1;
        off += (uint32_t)size;
    }
    if (off + REC_HDR > end)
        off = end;
    s->fill[i] = (uint16_t)(off - base);
}

void wvs_init(struct wvs *s, uint32_t base, uint32_t size)
{
    memset(s, 0, sizeof *s);
    s->base = base;
    s->head = -1;
    s->next_seq = 1;
    s->next_sseq = 1;
    uint32_t sectors = size / FLASH_SECTOR_SIZE;
    if (sectors > WVS_SECTORS_MAX)
        sectors = WVS_SECTORS_MAX;
    s->sectors = (int)sectors;
    for (int i = 0; i < s->sectors; i++) {
        const uint8_t *h = flash_ptr(sector_off(s, i), FLASH_SECTOR_SIZE);
        if (!h || blank(h, FLASH_SECTOR_SIZE)) {
            s->state[i] = S_FREE;
            continue;
        }
        if (rd32(h) != SECTOR_MAGIC || rd32(h + 8) != ~rd32(h + 4)) {
            s->state[i] = S_DIRTY;
            continue;
        }
        s->state[i] = S_USED;
        s->sseq[i] = rd32(h + 4);
        if (s->sseq[i] >= s->next_sseq)
            s->next_sseq = s->sseq[i] + 1;
        if (s->head < 0 || s->sseq[i] > s->sseq[s->head])
            s->head = i;
        scan_sector(s, i);
    }
}

int wvs_offset_on(struct wvs *s, int type, int key, uint32_t *off, unsigned *len)
{
    if (type < 0 || type >= WVS_TYPES || key < 0 || key >= WVS_KEYS || !s->index[type][key].addr)
        return -1;
    uint32_t at = s->index[type][key].addr;
    const uint8_t *h = flash_ptr(at, REC_HDR);
    *off = at + REC_HDR;
    *len = rd16(h + 6);
    return 0;
}

const uint8_t *wvs_get_on(struct wvs *s, int type, int key, unsigned *len)
{
    uint32_t off;
    if (wvs_offset_on(s, type, key, &off, len) != 0)
        return 0;
    return flash_ptr(off, *len);
}

void wvs_forget_on(struct wvs *s, int type, int key)
{
    if (type >= 0 && type < WVS_TYPES && key >= 0 && key < WVS_KEYS)
        s->index[type][key].addr = 0;
}

/* ---------------------------------------------------------------- writing */

static int count_free(const struct wvs *s)
{
    int n = 0;
    for (int i = 0; i < s->sectors; i++)
        n += s->state[i] != S_USED;
    return n;
}

/* a fresh sector becomes the head */
static int open_sector(struct wvs *s)
{
    int pick = -1;
    for (int i = 0; i < s->sectors && pick < 0; i++)        /* an erased one first */
        if (s->state[i] == S_FREE)
            pick = i;
    for (int i = 0; i < s->sectors && pick < 0; i++)
        if (s->state[i] == S_DIRTY)
            pick = i;
    if (pick < 0)
        return -2;
    uint32_t off = sector_off(s, pick);
    const uint8_t *now = flash_ptr(off, FLASH_SECTOR_SIZE);
    if (!blank(now, FLASH_SECTOR_SIZE) && flash_erase_sector(off) != 0)
        return -3;
    uint8_t h[SECTOR_HDR];
    uint32_t seq = s->next_sseq++;
    memset(h, 0xff, sizeof h);
    put32le(h, SECTOR_MAGIC);
    put32le(h + 4, seq);
    put32le(h + 8, ~seq);
    if (flash_program(off, h, sizeof h) != 0) {
        s->state[pick] = S_DIRTY;
        return -3;
    }
    s->state[pick] = S_USED;
    s->sseq[pick] = seq;
    s->fill[pick] = SECTOR_HDR;
    s->head = pick;
    return 0;
}

/* the record in s->buf (header filled, `size` bytes with the alignment) at the head; its flash offset */
static int append(struct wvs *s, unsigned size, uint32_t *at)
{
    if (s->head < 0 || s->fill[s->head] + size > FLASH_SECTOR_SIZE) {
        int err = open_sector(s);
        if (err)
            return err;
    }
    uint32_t off = sector_off(s, s->head) + s->fill[s->head];
    unsigned len = REC_HDR + rd16(s->buf + 6);
    s->fill[s->head] = (uint16_t)(s->fill[s->head] + size);
    if (flash_program(off, s->buf, len) != 0) {
        s->fill[s->head] = FLASH_SECTOR_SIZE;               /* close it: the next record goes elsewhere */
        return -3;
    }
    *at = off;
    return 0;
}

static int live(const struct wvs *s, uint32_t off, int type, int key)
{
    return type >= 0 && s->index[type][key].addr == off;
}

/* copy the live records of the oldest sector to the head and erase it */
static int clean_one(struct wvs *s)
{
    int victim = -1;
    for (int i = 0; i < s->sectors; i++)
        if (s->state[i] == S_USED && i != s->head && (victim < 0 || s->sseq[i] < s->sseq[victim]))
            victim = i;
    if (victim < 0)
        return -2;
    uint32_t base = sector_off(s, victim), end = base + FLASH_SECTOR_SIZE;
    for (uint32_t off = base + SECTOR_HDR; off < base + s->fill[victim];) {
        int type, key;
        uint32_t seq;
        int size = check_record(off, end, &type, &key, &seq);
        if (size <= 0)
            break;
        if (live(s, off, type, key)) {
            memcpy(s->buf, flash_ptr(off, (unsigned)size), (unsigned)size);   /* same seq: still the newest */
            uint32_t at;
            int err = append(s, (unsigned)size, &at);
            if (err)
                return err;
            s->index[type][key].addr = at;
        }
        off += (uint32_t)size;
    }
    if (flash_erase_sector(base) != 0) {
        s->state[victim] = S_DIRTY;
        return -3;
    }
    s->state[victim] = S_FREE;
    return 0;
}

int wvs_put_on(struct wvs *s, int type, int key, const void *data, unsigned len)
{
    if (type < 0 || type >= WVS_TYPES || key < 0 || key >= WVS_KEYS || len > WVS_PAYLOAD_MAX)
        return -1;
    unsigned size = round_up(REC_HDR + len);
    /* everything live plus this record must fit the sectors outside the reserve and the head (the record it
       replaces goes). Records do not cross sectors, so with records of at most m bytes a full sector holds at
       least max(room - m, m) */
    unsigned live = 0, m = size, room = FLASH_SECTOR_SIZE - SECTOR_HDR;
    for (int t = 0; t < WVS_TYPES; t++)
        for (int k = 0; k < WVS_KEYS; k++)
            if (s->index[t][k].addr && !(t == type && k == key)) {
                unsigned r = round_up(REC_HDR + rd16(flash_ptr(s->index[t][k].addr, REC_HDR) + 6));
                live += r;
                m = r > m ? r : m;
            }
    unsigned per = room - m > m ? room - m : m;
    if (live + size > (unsigned)(s->sectors - RESERVE - 1) * per)
        return -2;
    /* room for the record without taking the last free sectors, which the clean-up needs */
    for (int tries = 0; s->head < 0 || s->fill[s->head] + size > FLASH_SECTOR_SIZE; tries++) {
        if (count_free(s) > RESERVE)
            break;
        if (tries >= s->sectors)
            return -2;                                      /* everything is live: full */
        int err = clean_one(s);
        if (err)
            return err;
    }
    uint8_t *h = s->buf;
    uint32_t seq = s->next_seq++;
    put16le(h, REC_MAGIC);
    h[2] = (uint8_t)type;
    h[3] = 0;
    put16le(h + 4, (uint16_t)key);
    put16le(h + 6, (uint16_t)len);
    put32le(h + 8, seq);
    if (len)
        memcpy(h + REC_HDR, data, len);
    put32le(h + 12, crc32(crc32(0, h, 12), h + REC_HDR, len));
    uint32_t at;
    int err = append(s, size, &at);
    if (err)
        return err;
    s->index[type][key].addr = at;
    s->index[type][key].seq = seq;
    return 0;
}

void wvs_stats_on(const struct wvs *s, struct wvs_stats *out)
{
    memset(out, 0, sizeof *out);
    out->sectors = (unsigned)s->sectors;
    for (int i = 0; i < s->sectors; i++)
        out->used += s->state[i] == S_USED;
    out->free = (unsigned)s->sectors - out->used;
    for (int t = 0; t < WVS_TYPES; t++)
        for (int k = 0; k < WVS_KEYS; k++)
            if (s->index[t][k].addr)
                out->live_bytes += REC_HDR + rd16(flash_ptr(s->index[t][k].addr, REC_HDR) + 6);
}

/* ---------------------------------------------------------------- the preset store's instance */

static struct wvs wvs_presets SDRAM_BSS;

void wvs_open(void)
{
    wvs_init(&wvs_presets, FLASH_WV_STORE, FLASH_WV_STORE_SIZE);
}

const uint8_t *wvs_get(int type, int key, unsigned *len)
{
    return wvs_get_on(&wvs_presets, type, key, len);
}

int wvs_put(int type, int key, const void *data, unsigned len)
{
    return wvs_put_on(&wvs_presets, type, key, data, len);
}

void wvs_forget(int type, int key)
{
    wvs_forget_on(&wvs_presets, type, key);
}

void wvs_stats(struct wvs_stats *out)
{
    wvs_stats_on(&wvs_presets, out);
}
