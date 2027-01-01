/*
 * The editor protocol's link layer as the computer runs it (studio/waveod_studio/usb/htmidi.py; the pedal's side
 * is src/editor/link.c): SysEx packets carrying one message {u32 cmd, u32 n, n bytes of LZO1X}.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#define WV_LINK_MAX     16383                   /* a transfer's length is 14 bits */
#define WV_CHUNK        0xB8                    /* bytes per packet */
#define WV_SYSEX_MAX    512
#define WV_FLAG_REQ     0x11
#define WV_FLAG_DATA    0x12
#define WV_FLAG_NAK     0x13

/* the message for `cmd` into msg; its length, 0 when it does not fit */
size_t wv_link_message(uint32_t cmd, const void *payload, size_t n, uint8_t *msg, size_t max);

/* the packet carrying msg[off..] into out (WV_SYSEX_MAX bytes); its length */
size_t wv_link_packet(const uint8_t *msg, size_t total, size_t off, uint8_t flag, uint8_t *out);

struct wv_reasm {
    uint8_t buf[WV_LINK_MAX + 1];
    size_t total, got;
};

enum wv_feed { WV_FEED_MORE, WV_FEED_MESSAGE, WV_FEED_NAK };

/* one SysEx from the pedal; WV_FEED_MESSAGE: cmd and its payload (decompressed) in out, *out_len long */
enum wv_feed wv_link_feed(struct wv_reasm *r, const uint8_t *sysex, size_t n, uint32_t *cmd, uint8_t *out,
                          size_t *out_len);
