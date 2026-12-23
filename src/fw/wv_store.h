/*
 * waveod's own store (flash 0x3A3000-0x40A000, FLASH_WV_STORE): a log of records in 4 KB sectors, separate from
 * the original's record store. No update writes there: the bootloader erases only the sectors a section's data
 * reaches, the original's app (and the patched ones) end below 0x3A3000 and tools/mkfw.py refuses a waveod image
 * that would reach it (research/NOTES.md, "Dump da flash").
 *
 *   sector  "WVS1" u32 seq u32 ~seq u32 0xFFFFFFFF, then records
 *   record  u16 0x5257 "WR", u8 type, u8 0, u16 key, u16 length, u32 seq, u32 CRC-32 (of the 12 bytes before it and
 *           the payload), the payload; each record starts on a 16-byte boundary and stays inside its sector
 *
 * The newest record (highest seq) of a (type, key) wins. Records are only appended; when the free sectors run
 * low the oldest sector's live records are copied to the head and the sector erased. A record cut by a power
 * failure fails its CRC and closes its sector (nothing more is appended there). Sectors that hold anything
 * else (what earlier firmware left) are erased the first time they are needed.
 *
 * One log runs on a range of the flash given as a struct wvs the caller owns: the preset store's static instance
 * (wvs_open and the functions below it, FLASH_WV_STORE) and the tone capture bank's, in its own area. Each
 * instance keeps its own state, ~17 KB of SDRAM; the flash ranges must not overlap.
 *
 * Writing blocks while the flash is busy: suspend the audio first (nothing may read the flash meanwhile).
 */
#pragma once

#include "fw/flash_map.h"
#include "platform/flash.h"
#include <stdint.h>

#define WVS_TYPES       3
#define WVS_MAP         0               /* key 0: the preset map (fw/presets.c) */
#define WVS_GLOBAL_CONTROLS 1           /* type WVS_MAP, key 1: the global control table (fw/presets.c) */
#define WVS_GLOBAL_REV  2               /* type WVS_MAP, key 2: u8, the defaults' revision the table was saved
                                           against (GLOBAL_CONTROLS_REV; none = 0) */
#define WVS_FAVORITES   64              /* type WVS_MAP, keys 64..191: the favorites (model/favorites.h), one each */
#define WVS_EQ_PROFILES 192             /* type WVS_MAP, keys 192..201: the global EQ's profiles (model/eq_profile.h) */
#define WVS_PRESET      1               /* key = preset record number (fw/wv_preset.h) */
#define WVS_DRUM        2               /* key = place of a drum pattern of waveod's (model/drum_user.h) */
#define WVS_KEYS        512             /* keys per type */
#define WVS_PAYLOAD_MAX 4048            /* sector size - sector header - record header - alignment */
#define WVS_SECTORS_MAX (FLASH_WV_STORE_SIZE / FLASH_SECTOR_SIZE)  /* 103: the preset store, the largest log */

/* Where the newest record of a (type, key) is: its flash offset and sequence; addr 0 = none. */
struct wvs_index {
    uint32_t addr;
    uint32_t seq;
};

/* One log's state, on [base, base + size) of the flash (whole sectors: size is rounded down). */
struct wvs {
    uint32_t base;
    int sectors;
    int head;                           /* sector being appended to, -1 = none */
    uint32_t next_sseq, next_seq;
    uint8_t state[WVS_SECTORS_MAX];     /* enum S_* */
    uint32_t sseq[WVS_SECTORS_MAX];     /* sector sequence (S_USED) */
    uint16_t fill[WVS_SECTORS_MAX];     /* where the next record goes; FLASH_SECTOR_SIZE = closed */
    struct wvs_index index[WVS_TYPES][WVS_KEYS];
    uint8_t buf[FLASH_SECTOR_SIZE];     /* a record on its way to the flash */
};

/* Scan the range (read only). Whole sectors are used (size is rounded down); base should be sector aligned, as
   erasing a sector needs it. */
void wvs_init(struct wvs *s, uint32_t base, uint32_t size);

/* Payload of the newest record of (type, key) and its length, or 0. */
const uint8_t *wvs_get_on(struct wvs *s, int type, int key, unsigned *len);

/* Flash offset of that payload and its length: 0 = found, -1 = there is none (the capture bank reads it in place,
   through flash_ptr / flash_device_addr, without copying). */
int wvs_offset_on(struct wvs *s, int type, int key, uint32_t *off, unsigned *len);

/* Append a record. 0 = written and verified, -1 = bad arguments, -2 = no room, -3 = flash failure. */
int wvs_put_on(struct wvs *s, int type, int key, const void *data, unsigned len);

/* The record of (type, key) is no longer needed: the next clean-up drops it. */
void wvs_forget_on(struct wvs *s, int type, int key);

/* Statistics for the diagnostics and the tests. */
struct wvs_stats {
    unsigned sectors, used, free, live_bytes;
};
void wvs_stats_on(const struct wvs *s, struct wvs_stats *out);

/* ---------------------------------------------------------------- the preset store's instance */

/* Scan the preset store (FLASH_WV_STORE, read only). */
void wvs_open(void);

/* The same calls on the preset store's instance. */
const uint8_t *wvs_get(int type, int key, unsigned *len);
int wvs_put(int type, int key, const void *data, unsigned len);
void wvs_forget(int type, int key);
void wvs_stats(struct wvs_stats *out);
