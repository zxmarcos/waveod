#include "wv_link.h"
#include "editor/lzo.h"
#include <string.h>

static const uint8_t header[6] = { 0x21, 0x25, 0x4D, 0x50, 0x00, 0x00 };

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

size_t wv_link_message(uint32_t cmd, const void *payload, size_t n, uint8_t *msg, size_t max)
{
    if (max < 8 || (n && 8 + n + n / 255 + 21 > max))
        return 0;
    uint32_t z = n ? lzo1x_store(payload, (uint32_t)n, msg + 8) : 0;
    put32(msg, cmd);
    put32(msg + 4, z);
    return 8 + z <= WV_LINK_MAX ? 8 + z : 0;
}

size_t wv_link_packet(const uint8_t *msg, size_t total, size_t off, uint8_t flag, uint8_t *out)
{
    size_t n = total - off < WV_CHUNK ? total - off : WV_CHUNK;
    unsigned sum = 0;
    out[0] = 0xF0;
    memcpy(out + 1, header, 6);
    for (size_t i = 0; i < n; i++) {
        out[13 + 2 * i] = msg[off + i] >> 4;
        out[14 + 2 * i] = msg[off + i] & 0x0f;
        sum += out[13 + 2 * i] + out[14 + 2 * i];
    }
    out[7] = sum & 0x7f;
    out[8] = flag;
    out[9] = total & 0x7f;
    out[10] = (total >> 7) & 0x7f;
    out[11] = off & 0x7f;
    out[12] = (off >> 7) & 0x7f;
    out[13 + 2 * n] = 0xF7;
    return 14 + 2 * n;
}

enum wv_feed wv_link_feed(struct wv_reasm *r, const uint8_t *p, size_t n, uint32_t *cmd, uint8_t *out,
                          size_t *out_len)
{
    if (n < 14 || p[0] != 0xF0 || p[n - 1] != 0xF7 || p[3] != 'M' || p[4] != 'P')
        return WV_FEED_MORE;
    if (p[8] == WV_FLAG_NAK)
        return WV_FEED_NAK;
    size_t total = p[9] | (size_t)p[10] << 7, off = p[11] | (size_t)p[12] << 7;
    size_t bytes = (n - 14) / 2;
    if (off == 0) {
        r->total = total;
        r->got = 0;
    }
    if (total != r->total || off != r->got || off + bytes > r->total) {
        r->total = r->got = 0;
        return WV_FEED_MORE;
    }
    for (size_t i = 0; i < bytes; i++)
        r->buf[off + i] = (uint8_t)(p[13 + 2 * i] << 4 | (p[14 + 2 * i] & 0x0f));
    r->got += bytes;
    if (r->got != r->total || r->total < 8)
        return WV_FEED_MORE;
    size_t z = get32(r->buf + 4);
    if (z > r->total - 8)
        z = r->total - 8;
    *cmd = get32(r->buf);
    uint32_t got = WV_LINK_MAX * 4;
    if ((size_t)got > *out_len)
        got = (uint32_t)*out_len;
    if (!z) {
        *out_len = 0;
    } else if (lzo1x_decompress(r->buf + 8, (uint32_t)z, out, &got) == 0) {
        *out_len = got;
    } else if (z <= *out_len) {                 /* not every reply path compresses */
        memcpy(out, r->buf + 8, z);
        *out_len = z;
    } else {
        *out_len = 0;
    }
    r->total = r->got = 0;
    return WV_FEED_MESSAGE;
}
