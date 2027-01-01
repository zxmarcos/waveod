/*
 * USB MIDI 1.0 event packets, the computer's side (the pedal's: src/usb/usb_midi.c).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

/* one message (a SysEx, or a channel message of 2 or 3 bytes) as 4-byte events; the bytes written, 0 when out
   (max bytes) is too small */
size_t wv_umidi_encode(const uint8_t *msg, size_t len, uint8_t *out, size_t max);

/* events back to SysEx messages: feed any number of whole events */
struct wv_umidi_rx {
    uint8_t sysex[1024];
    size_t len;
    int in;
};

void wv_umidi_decode(struct wv_umidi_rx *rx, const uint8_t *events, size_t len,
                     void (*sysex)(void *ctx, const uint8_t *msg, size_t n), void *ctx);
