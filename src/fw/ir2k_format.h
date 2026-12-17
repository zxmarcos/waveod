/*
 * A 2048-tap (46 ms) impulse response measured by the Cabinet / IR wizard and stored in a Clone slot (the
 * original's file system, fw/ir_fs.h IRFS_CLONE): the same 24-bit taps and 0.95 peak of a User IR slot, twice as
 * long, played by engine/ir2k_block.c instead of the original's Clone module. The User IR slots keep their 1024
 * taps (engine/capture.h), so a long IR never takes one of them.
 *
 * A Clone slot holds 0x2000 bytes (IRFS_CLONE_DATA); this record is 6280. All fields little-endian:
 *
 *   +0x000 char magic[4]        "IR2K"
 *   +0x004 u16  version         1
 *   +0x006 u16  taps            2048 (IR2K_TAPS)
 *   +0x008 u32  sample_rate     44100
 *   +0x00C char name[17]        as the directory stores it (fw/ir_fs.h), not NUL-terminated when full
 *   +0x01D u8   reserved[3]
 *   +0x020 u32  crc32           of the header without this field, then the taps (fw/crc32.h, ir2k_crc)
 *   +0x024 i32  peak            the direct sound's lag in the take's IR (a diagnostic)
 *   +0x028 u8   reserved[0x60]  zeros
 *   +0x088 taps                2048 x 3 bytes: the tap x 2^23, two's complement, little-endian
 *
 * The header is 0x88 bytes, as a NAM capture's (nam/capture.h), and it leaves the words the original's Clone module
 * reads as its IR lengths (+0x7c and +0x84) at zero: the original firmware finds no IR there and passes the signal
 * through such a slot, so a preset holding one keeps playing on the stock firmware, without the IR. (The same
 * pattern a NAM capture uses; see docs/nam.md.) One side effect worth knowing: the original's Clone screen lists
 * the slot with the name it was stored with but plays nothing of it.
 *
 * The taps are the take's impulse response from CAP_IR_PRE (8) taps before the direct sound, zero-padded past the
 * deconvolution's block, normalised to a 0.95 peak and quantised as a User IR slot is (engine/capture.c
 * capture_ir2k_to_clone); the block decodes them as value x 2^-23.
 *
 * `name` and `peak` are the record describing itself: the slot's name as it was stored (the directory's copy is
 * what the catalog and the screens read) and the direct sound's lag in the take, in samples - a position, not a
 * level (the taps are already normalised) - kept for a diagnostic or a later reader of the file. The block reads
 * neither.
 */
#pragma once

#include <stdint.h>

#define IR2K_MAGIC        "IR2K"
#define IR2K_VERSION      1
#define IR2K_TAPS         2048
#define IR2K_TAP_BYTES    (IR2K_TAPS * 3)
#define IR2K_HEADER       0x88u
#define IR2K_BYTES        (IR2K_HEADER + IR2K_TAP_BYTES)      /* 6280, of a slot's 8192 */
#define IR2K_RATE         44100u

struct __attribute__((packed)) ir2k_header {
    char magic[4];                      /* "IR2K" */
    uint16_t version;                   /* IR2K_VERSION */
    uint16_t taps;                      /* IR2K_TAPS */
    uint32_t sample_rate;               /* IR2K_RATE */
    char name[17];
    uint8_t reserved[3];
    uint32_t crc32;
    int32_t peak;
    uint8_t zeros[IR2K_HEADER - 0x28];  /* the original's Clone module reads its IR lengths at +0x7c and +0x84 */
};

_Static_assert(sizeof(struct ir2k_header) == IR2K_HEADER, "the header is 0x88 bytes, as a NAM capture's");
_Static_assert(IR2K_BYTES <= 0x2000u, "an IR2K record fits one Clone slot (IRFS_CLONE_DATA)");

/* CRC-32 (IEEE) of the header without its crc32 field, then the taps that follow it at +IR2K_HEADER. */
uint32_t ir2k_crc(const struct ir2k_header *h);

/* whether `data` (a Clone slot's, `size` bytes) starts like an IR2K record: the magic, the version and the tap
   count (the CRC is checked when the block loads it, as the NAM and tone capture engines do) */
static inline int ir2k_is(const void *data, uint32_t size)
{
    const struct ir2k_header *h = (const struct ir2k_header *)data;
    return h && size >= IR2K_BYTES && h->magic[0] == IR2K_MAGIC[0] && h->magic[1] == IR2K_MAGIC[1] &&
           h->magic[2] == IR2K_MAGIC[2] && h->magic[3] == IR2K_MAGIC[3] && h->version == IR2K_VERSION &&
           h->taps == IR2K_TAPS;
}

/* an IR2K record whose header and taps pass their CRC: what engine/ir2k_block.c runs. 0 = damaged. */
static inline int ir2k_valid(const void *data, uint32_t size)
{
    const struct ir2k_header *h = (const struct ir2k_header *)data;
    return ir2k_is(data, size) && h->crc32 == ir2k_crc(h);
}
