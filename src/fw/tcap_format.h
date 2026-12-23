/*
 * A tone capture: the 160-byte header the capture flow fills and the 512-tap minimum-phase FIR it measured
 * (dsp/…, engine/tonecap_block.c). Stored as one record of the tone capture bank (fw/tcap_store.c): this header
 * followed by the taps (int16 little-endian, TCAP_TAP_BYTES). All fields little-endian.
 *
 *   +0x000 char magic[4]        "TCAP"
 *   +0x004 u8   version         1
 *   +0x005 u8   mode            enum tcap_mode: 0 GUIT, 1 STOMP, 2 AMP
 *   +0x006 u8   taps_log2       9 (512 taps)
 *   +0x007 u8   reserved
 *   +0x008 u32  source_id       library id of the source model (0 = none)
 *   +0x00C char source_name[16]
 *   +0x01C char name[17]        not NUL-terminated when full (tcap_name() adds the NUL)
 *   +0x02D u8   reserved2[3]
 *   +0x030 f32  level_db        the measured level trim
 *   +0x034 f32  max_boost_db    diagnostics
 *   +0x038 f32  max_cut_db
 *   +0x03C u32  sample_rate     44100
 *   +0x040 u32  crc32           of the header without this field, then the taps
 *   +0x044 u8   source_on       1 = the source was on at the capture
 *   +0x045 u8   reserved3[3]
 *   +0x048 f32  source_knobs[15] the source's knobs at the capture
 *   +0x084 u8   reserved4[28]   pads the header to 160 bytes
 *
 * The struct is packed: the offsets above are the whole layout, with no implicit padding (reserved fields keep
 * room for a later version). The bank's record is exactly TCAP_RECORD_SIZE = 160 + 1024 bytes (WVS_PAYLOAD_MAX is
 * 4048).
 *
 * The Guitar mode's record (mode 0, F3) has no source model: source_id is 0, source_on is 0 (nothing internal was in
 * the path) and the 15 source_knobs are zero. source_name carries the instrument that was measured - the capture's
 * own name, truncated to its 16 characters - the only description of the target a record holds; `name` is the user's
 * label for the capture, as in the other modes. The taps correct the player's own instrument (the second take) to
 * the target (the first): the wizard places the Clone item at the head of the chain, where the instrument enters.
 */
#pragma once

#include <stdint.h>

#define TCAP_MAGIC        "TCAP"
#define TCAP_VERSION      1
#define TCAP_TAPS         512
#define TCAP_TAPS_LOG2    9
#define TCAP_TAP_BYTES    (TCAP_TAPS * 2)
#define TCAP_HEADER_SIZE  160u
#define TCAP_RECORD_SIZE  (TCAP_HEADER_SIZE + TCAP_TAP_BYTES)

#define TCAP_NAME_LEN        17                 /* stored name, no room for the NUL */
#define TCAP_SOURCE_NAME_LEN 16
#define TCAP_SOURCE_KNOBS    15

enum tcap_mode { TCAP_GUIT, TCAP_STOMP, TCAP_AMP, TCAP_MODES };

struct __attribute__((packed)) tcap_header {
    char magic[4];
    uint8_t version;
    uint8_t mode;                       /* enum tcap_mode */
    uint8_t taps_log2;                  /* TCAP_TAPS_LOG2 */
    uint8_t reserved;
    uint32_t source_id;
    char source_name[TCAP_SOURCE_NAME_LEN];
    char name[TCAP_NAME_LEN];
    uint8_t reserved2[3];
    float level_db;
    float max_boost_db;
    float max_cut_db;
    uint32_t sample_rate;
    uint32_t crc32;
    uint8_t source_on;
    uint8_t reserved3[3];
    float source_knobs[TCAP_SOURCE_KNOBS];
    uint8_t reserved4[28];              /* TCAP_HEADER_SIZE - the fields above */
};

/* CRC-32 (fw/crc32.h) of the header without its crc32 field, then the taps: what a stored record carries. */
uint32_t tcap_crc(const struct tcap_header *h, const int16_t *taps);

/* whether `data` (a Clone slot's, `size` bytes) starts like a capture this firmware runs (engine/tonecap_block.c):
   the magic, the version and the tap count; the CRC is checked when it loads */
static inline int tcap_is(const void *data, uint32_t size)
{
    const struct tcap_header *h = (const struct tcap_header *)data;
    return h && size >= TCAP_RECORD_SIZE && h->magic[0] == TCAP_MAGIC[0] && h->magic[1] == TCAP_MAGIC[1] &&
           h->magic[2] == TCAP_MAGIC[2] && h->magic[3] == TCAP_MAGIC[3] && h->version == TCAP_VERSION &&
           h->taps_log2 == TCAP_TAPS_LOG2;
}
