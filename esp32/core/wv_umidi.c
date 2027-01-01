#include "wv_umidi.h"

/* MIDI bytes carried by each code index number (USB MIDI 1.0, table 4-1) */
static const uint8_t cin_len[16] = { 0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1 };

size_t wv_umidi_encode(const uint8_t *msg, size_t len, uint8_t *out, size_t max)
{
    if (!len)
        return 0;
    size_t at = 0, i = 0;
    while (i < len) {
        size_t left = len - i, n = left > 3 ? 3 : left;
        uint8_t cin;
        if (msg[0] == 0xF0)
            cin = left > 3 ? 0x4 : (uint8_t)(0x4 + left);      /* 5, 6 or 7: the SysEx ends here */
        else
            cin = msg[0] >> 4;
        if (at + 4 > max)
            return 0;
        out[at] = cin;
        for (size_t k = 0; k < 3; k++)
            out[at + 1 + k] = k < n ? msg[i + k] : 0;
        at += 4;
        i += n;
    }
    return at;
}

void wv_umidi_decode(struct wv_umidi_rx *rx, const uint8_t *events, size_t len,
                     void (*sysex)(void *ctx, const uint8_t *msg, size_t n), void *ctx)
{
    for (size_t e = 0; e + 4 <= len; e += 4) {
        int n = cin_len[events[e] & 0x0f];
        for (int k = 0; k < n; k++) {
            uint8_t b = events[e + 1 + k];
            if (b >= 0xF8)
                continue;                       /* real time may come anywhere */
            if (b == 0xF0) {
                rx->in = 1;
                rx->len = 0;
            } else if ((b & 0x80) && b != 0xF7) {
                rx->in = 0;                     /* another message: the SysEx was cut short */
            }
            if (!rx->in)
                continue;
            if (rx->len < sizeof rx->sysex)
                rx->sysex[rx->len++] = b;
            else
                rx->in = 0;
            if (b == 0xF7 && rx->in) {
                rx->in = 0;
                sysex(ctx, rx->sysex, rx->len);
            }
        }
    }
}
