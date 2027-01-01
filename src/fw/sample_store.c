#include "fw/sample_store.h"
#include "fw/bytes.h"
#include "fw/crc32.h"
#include "fw/flash_map.h"
#include "platform/flash.h"
#include "platform/sdram.h"
#include <string.h>

_Static_assert(SAMPLE_SLOTS * SAMPLE_SLOT_SIZE <= FLASH_SAMPLES_SIZE, "the recordings fit their area");

#define TAG     "WVSM"
#define VERSION 1
#define HEADER  16
#define CHUNK   1024u                       /* bytes encoded and programmed at a time */

static const int16_t steps[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876,
    963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086,
    29794, 32767,
};
static const int8_t index_step[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

struct adpcm {
    int value, index;
};

/* one code into the decoder's state (the encoder runs the same, so both stay together) */
static SDRAM_FUNC int16_t decode(struct adpcm *a, unsigned code)
{
    int step = steps[a->index], d = step >> 3;
    if (code & 4)
        d += step;
    if (code & 2)
        d += step >> 1;
    if (code & 1)
        d += step >> 2;
    a->value += code & 8 ? -d : d;
    a->value = a->value > 32767 ? 32767 : a->value < -32768 ? -32768 : a->value;
    a->index += index_step[code & 7];
    a->index = a->index < 0 ? 0 : a->index > 88 ? 88 : a->index;
    return (int16_t)a->value;
}

#define LOOK 3                              /* samples the encoder looks ahead */

/* the smallest squared error `n` samples can be coded with from state `a`, and in *first the code that starts it */
static SDRAM_FUNC uint64_t search(const struct adpcm *a, const int16_t *in, int n, unsigned *first)
{
    int step = steps[a->index], d = in[0] - a->value;
    unsigned m = (unsigned)((d < 0 ? -d : d) * 4 / step), sign = d < 0 ? 8u : 0u;
    m = m > 7 ? 7 : m;
    uint64_t best = UINT64_MAX;
    for (unsigned c = m ? m - 1 : 0; c <= (m < 7 ? m + 1 : 7); c++) {
        struct adpcm next = *a;
        int64_t e = (int64_t)in[0] - decode(&next, sign | c);
        uint64_t err = (uint64_t)(e * e);
        unsigned rest;
        if (n > 1 && err < best)
            err += search(&next, in + 1, n - 1, &rest);
        if (err < best) {
            best = err;
            *first = sign | c;
        }
    }
    return best;
}

static SDRAM_FUNC unsigned encode(struct adpcm *a, const int16_t *in, uint32_t left)
{
    unsigned code = 0;
    search(a, in, left < LOOK ? (int)left : LOOK, &code);
    decode(a, code);
    return code;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static uint32_t slot_offset(int slot)
{
    return FLASH_SAMPLES + (uint32_t)slot * SAMPLE_SLOT_SIZE;
}

SDRAM_FUNC uint32_t sample_frames(int slot)
{
    if (slot < 0 || slot >= SAMPLE_SLOTS)
        return 0;
    const uint8_t *p = flash_ptr(slot_offset(slot), SAMPLE_SLOT_SIZE);
    if (!p || memcmp(p, TAG, 4) != 0 || rd32(p + 4) != VERSION)
        return 0;
    uint32_t frames = rd32(p + 8);
    if (!frames || frames > SAMPLE_FRAMES_MAX || crc32(0, p + SAMPLE_DATA, (frames + 1) / 2) != rd32(p + 12))
        return 0;
    return frames;
}

SDRAM_FUNC void sample_decode(const uint8_t *data, uint32_t n, int16_t *out)
{
    struct adpcm a = { 0, 0 };
    for (uint32_t i = 0; i < n; i++)
        out[i] = decode(&a, (data[i / 2] >> (i & 1 ? 4 : 0)) & 15u);
}

SDRAM_FUNC uint32_t sample_load(int slot, int16_t *out, uint32_t max)
{
    uint32_t n = sample_frames(slot);
    if (n > max)
        n = max;
    if (!n)
        return 0;
    sample_decode(flash_ptr(slot_offset(slot), SAMPLE_SLOT_SIZE) + SAMPLE_DATA, n, out);
    return n;
}

/* the effect library's end (its header's total size) must stay below the recordings */
static int library_clear(void)
{
    const uint8_t *lib = flash_ptr(FLASH_LIBRARY, 0x10);
    if (!lib)
        return 0;
    uint32_t total = rd32(lib + 0x0c);
    return total == 0xFFFFFFFFu || total <= FLASH_SAMPLES - FLASH_LIBRARY;
}

SDRAM_FUNC int sample_save(int slot, sample_reader read, uint32_t frames)
{
    static uint8_t out[CHUNK] SDRAM_BSS;
    static int16_t in[2 * CHUNK] SDRAM_BSS;
    if (slot < 0 || slot >= SAMPLE_SLOTS || !read || !frames || frames > SAMPLE_FRAMES_MAX)
        return -1;
    if (!library_clear())
        return -2;
    uint32_t base = slot_offset(slot);
    for (uint32_t off = 0; off < SAMPLE_SLOT_SIZE; off += FLASH_SECTOR_SIZE)
        if (flash_erase_sector(base + off))
            return -3;
    struct adpcm a = { 0, 0 };
    uint32_t crc = 0, at = SAMPLE_DATA;
    for (uint32_t from = 0; from < frames;) {
        uint32_t n = frames - from < 2 * CHUNK ? frames - from : 2 * CHUNK;
        if (read(in, from, n))
            return -1;
        memset(out, 0, sizeof out);
        for (uint32_t i = 0; i < n; i++)
            out[i / 2] |= (uint8_t)(encode(&a, in + i, n - i) << (i & 1 ? 4 : 0));
        uint32_t bytes = (n + 1) / 2;
        if (flash_program(base + at, out, bytes))
            return -3;
        crc = crc32(crc, out, bytes);
        at += bytes;
        from += n;
    }
    uint8_t h[HEADER];
    memcpy(h, TAG, 4);
    put32(h + 4, VERSION);
    put32(h + 8, frames);
    put32(h + 12, crc);
    return flash_program(base, h, sizeof h) ? -3 : 0;
}
