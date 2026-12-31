/*
 * The four memory pools effect modules are loaded into, at the addresses the original app uses; the state pool is
 * larger than the original's (192 KB), into the window it kept for its own RAM words:
 *
 *   region 0  code + header   ITCM   0x00058000  128 KB   (ELF addresses 0x0xxxxxxx)
 *   region 1  constants       SDRAM  0x81301000  128 KB   (0x1xxxxxxx, ER_SROM)
 *   region 2  state           OCRAM  0x20204000  272 KB   (0x2xxxxxxx, ER_IRAM)
 *   region 3  large buffers   SDRAM  0x81321000  6.8 MB   (0x3xxxxxxx, ER_SRAM)
 *
 * All modules of a preset share the pools; they are emptied before the chain is loaded again.
 * A pool has a device address (what the module sees) and a pointer the loader writes through; both are
 * the same on the pedal, the simulator backs them with host memory.
 *
 * Each pool fills from both ends (waveod's, for the spillover): side 0 from the start up, as the original, side
 * 1 from the end down. A preset is loaded into one side while the other keeps the previous preset, whose delays
 * and reverbs still ring out (engine/audio_engine.h, engine_spill).
 */
#pragma once

#include <stdint.h>

#define POOL_COUNT 4

/* On the pedal the SDRAM after the buffer pool is free up to the room of a module's editor (its code, copied there when
   its screen opens: ui/block_ui.c), which ends at the frame buffers (board/qme200/qme200.ld): the capture heap takes
   what is free with the pool (editor/wv_capture_msgs.c). */
#define EDITOR_CODE_SIZE     0x8000u
#define EDITOR_CODE          (0x81F00000u - EDITOR_CODE_SIZE)
#define POOL_BUFFER_FREE_END EDITOR_CODE

enum pool_id { POOL_CODE, POOL_CONST, POOL_STATE, POOL_BUFFER };

struct pool {
    uint32_t addr;          /* device address */
    uint32_t size;
    uint32_t used;          /* side 0: bytes from the start */
    uint8_t *mem;           /* where the loader writes */
    uint32_t top;           /* side 1: bytes from the end */
};

extern struct pool pools[POOL_COUNT];

void pools_init(void);

/* Both sides emptied; allocations go to side 0. */
void pools_reset(void);

/* Side `side` (0 / 1) emptied, the other kept; allocations go to `side`. */
void pools_use(int side);

/* Both sides emptied but for the outer `bytes` of each pool's side `side`, where the delays and reverbs are that the next
   preset takes over (chain_build_over); allocations go on from there. */
void pools_keep(int side, const uint32_t bytes[POOL_COUNT]);

/* Reserve `size` bytes (8-byte aligned start) in the side in use; returns the device address or 0 when the
   pool is full (up to the other side). */
uint32_t pool_alloc(enum pool_id id, uint32_t size);

/* Pointer for a device address inside any pool (0 if outside). */
uint8_t *pool_ptr(uint32_t addr, uint32_t len);

/* Bytes the preset in play holds in the pool: its side's (the other side may still hold the previous preset's tails). */
uint32_t pool_used(enum pool_id id);

/* The effects' memory for the top bar's MEM meter: the fullest pool's pool_used in % of its size, rounded (the
   Studio shows the same from the meters message). */
int pools_percent(void);

/* What pool_alloc can still give: the bytes between the two sides. */
uint32_t pool_room(enum pool_id id);

/* Whether the side not in use holds something (the previous preset, ringing out), or the one in use what pools_keep left. */
int pool_shared(enum pool_id id);
