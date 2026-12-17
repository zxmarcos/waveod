/*
 * The tone capture bank (flash FLASH_TCAP, FLASH_TCAP_SIZE): 50 captures and the loopback calibration, one WVS log
 * (fw/wv_store.h) on its own flash area. Type 0 is a capture, keyed by slot (0..TCAP_SLOTS-1); type 1 is the
 * calibration, key 0. A record is TCAP_RECORD_SIZE bytes: struct tcap_header, then TCAP_TAPS int16 taps
 * (fw/tcap_format.h).
 *
 * The log's CRC already catches a record cut by a power failure; tcap_get also checks the header's own magic,
 * version and CRC, so a slot that was never a capture reads as absent rather than as a wrong curve. Records are
 * appended and the log compacts as it fills (wvs_put_on), and the 24 sectors hold 50 records of 1184 bytes with
 * room to spare. Writing blocks: suspend the audio first, as for the preset store.
 */
#pragma once

#include "fw/tcap_format.h"
#include <stdint.h>

#define TCAP_SLOTS 50

/* Scan the bank (read only). Call once at start-up, before any other call here. */
void tcap_open(void);

/* The capture in `slot`: its header and a pointer to its taps in the flash (0 = none; either output may be 0).
   0 = found and valid, -1 = empty, out of range or failing its magic/version/CRC. */
int tcap_get(int slot, struct tcap_header *h, const int16_t **taps);

/* Store a capture in `slot`, replacing what was there. The CRC is recalculated and the format's magic, version and
   tap count are written over the caller's (it keeps its own copy). 0 = written and verified, -1 = bad arguments,
   no room or flash failure. */
int tcap_put(int slot, const struct tcap_header *h, const int16_t *taps);

/* The slot no longer holds anything: a record of the slot that is not a capture is appended over it (the log's
   newest record of the slot is the one that counts), so the slot is empty after the next start-up's scan as well and
   the clean-up drops the capture. A slot that already holds nothing is done without a write. 0 = done, -1 = out of
   range, no room or a flash failure. */
int tcap_delete(int slot);

/* The name of the capture in `slot`, NUL-terminated; -1 = empty or out of range. */
int tcap_name(int slot, char out[TCAP_NAME_LEN + 1]);

/* Flash offset of the slot's record (the header, the taps after it), read in place by the block; 0 = empty. */
uint32_t tcap_data_off(int slot);

/* The loopback calibration blob (engine/capture.h documents its format): 0 = stored, -1 = not. When there is
   none, a non-null `len` reads back 0. */
int tcap_cal_put(const void *data, uint32_t len);
const uint8_t *tcap_cal_get(uint32_t *len);
