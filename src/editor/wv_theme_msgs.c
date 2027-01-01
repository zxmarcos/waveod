/* Author: Matt Lalumiere */
/*
 * Group 0xF of the editor protocol, protocol 32: the custom themes of waveod Studio (fw/wv_theme.h: the pedal keeps,
 * shows and lists them, it makes none) and emptying a user IR or Clone slot. Requests and answers as in
 * editor/wv_msgs.c.
 *
 *   0x1F000034 themes {}                        -> {u8 n, per theme {u8 place, u8 base, u8 name length, name[17]}}
 *   0x1F000035 theme get {u32 place}            -> {u32 place, u32 n, the record (n = 0: none)}
 *   0x1F000036 theme put {u32 place, u32 n, the record}
 *                                               -> {u32 place, i32 error: 0, -1 refused, -2 no room, -3 flash};
 *                                                  n = 0 removes
 *   0x1F000037 theme show {u32 n, the record}   -> {i32 error}: the screens take these colours, nothing stored,
 *                                                  for THEME_PREVIEW_MS unless sent again; n = 0 ends it
 *   0x1F000038 media delete {u32 kind (0 user IR, 1 Clone), u32 slot}
 *                                               -> {u32 slot, i32 error}
 */
#include "editor/server.h"
#include "fw/bytes.h"
#include "fw/wv_theme.h"
#include "ui/theme.h"
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define ENTRY (3 + WV_THEME_NAME)

static uint8_t out[8 + WV_THEME_RECORD];
_Static_assert(sizeof out >= 1 + WV_THEMES * ENTRY, "the list fits");

static void w32(unsigned at, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        out[at + i] = (uint8_t)(v >> (8 * i));
}

/* the answer {u32 a, i32 b} */
static void answer(const struct msg *m, uint32_t a, int b)
{
    w32(0, a);
    w32(4, (uint32_t)b);
    reply(m->cmd, out, 8);
}

/* the record of `n` bytes at `at` of the request, NULL when the request is shorter */
static const uint8_t *record(const struct msg *m, unsigned at, uint32_t n)
{
    return at <= m->len && n <= m->len - at ? m->data + at : 0;
}

static void list(const struct msg *m)
{
    unsigned at = 1;
    out[0] = 0;
    for (int k = 0; k < WV_THEMES; k++) {
        const uint8_t *r = wv_theme_get(k);
        if (!r)
            continue;
        out[at] = (uint8_t)k;
        memcpy(out + at + 1, r + 1, ENTRY - 1);     /* base, name length, name */
        at += ENTRY;
        out[0]++;
    }
    reply(m->cmd, out, at);
}

static void get(const struct msg *m)
{
    uint32_t place = msg_word(m, 2);
    const uint8_t *r = place < WV_THEMES ? wv_theme_get((int)place) : 0;
    uint32_t n = r ? WV_THEME_RECORD : 0;
    w32(0, place);
    w32(4, n);
    if (n)
        memcpy(out + 8, r, n);
    reply(m->cmd, out, 8 + n);
}

void msg_waveod_themes(const struct msg *m)
{
    uint32_t a = msg_word(m, 2), b = msg_word(m, 3);
    switch (m->cmd) {
    case CMD_WV_THEMES:
        list(m);
        break;
    case CMD_WV_THEME_GET:
        get(m);
        break;
    case CMD_WV_THEME_PUT: {
        const uint8_t *r = record(m, 16, b);
        int err = a < WV_THEMES && r ? wv_theme_put((int)a, r, b) : -1;
        if (!err)
            theme_reload();                         /* it may be the one on the screen */
        answer(m, a, err);
        break;
    }
    case CMD_WV_THEME_SHOW: {
        const uint8_t *r = record(m, 12, a);
        int err = r ? theme_preview(r, a) : -1;
        w32(0, (uint32_t)err);
        reply(m->cmd, out, 4);
        break;
    }
    case CMD_WV_MEDIA_DELETE:
        answer(m, b, a <= 1 ? media_delete(a ? IRFS_CLONE : IRFS_USER, (int)b) : -1);
        break;
    default:
        break;
    }
}
