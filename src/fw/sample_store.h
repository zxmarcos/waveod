/*
 * The looper's saved recordings (waveod's): a few short mono loops in flash (fw/flash_map.h FLASH_SAMPLES), as
 * IMA ADPCM, 4 bits a sample at 44.1 kHz. Each slot is its own run of sectors: a header page, then the data.
 * The header is written last, so a write cut short leaves the slot empty.
 *
 *   header  "WVSM", u32 version 1, u32 frames, u32 CRC-32 of the data; data from +0x100
 *
 * Writing blocks while the flash is busy: engine_flash_begin first.
 */
#pragma once

#include <stdint.h>

#define SAMPLE_SLOTS      3
#define SAMPLE_SLOT_SIZE  0x16000u
#define SAMPLE_DATA       0x100u
#define SAMPLE_FRAMES_MAX ((SAMPLE_SLOT_SIZE - SAMPLE_DATA) * 2u)     /* 179712: 4.07 s */

/* Frames of the slot's recording, 0 when it is empty or damaged. */
uint32_t sample_frames(int slot);

/* The recording into out (at most `max` frames); the frames written. */
uint32_t sample_load(int slot, int16_t *out, uint32_t max);

/* `n` samples of IMA ADPCM (the low half of a byte first) into out. */
void sample_decode(const uint8_t *data, uint32_t n, int16_t *out);

/* Store `frames` (1..SAMPLE_FRAMES_MAX) frames, fetched in pieces through `read` (0 = done). 0 = stored;
   -1 = bad arguments, -2 = the effect library reaches into the area, -3 = flash failure. */
typedef int (*sample_reader)(int16_t *out, uint32_t from, uint32_t count);
int sample_save(int slot, sample_reader read, uint32_t frames);
