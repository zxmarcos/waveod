#include "wv_pedal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int wv_fail(struct wv_err *e, const char *key)
{
    e->key = key;
    e->name = NULL;
    e->value[0] = 0;
    e->silent = 0;
    return -1;
}

int wv_fail_with(struct wv_err *e, const char *key, const char *name, const char *value)
{
    wv_fail(e, key);
    e->name = name;
    snprintf(e->value, sizeof e->value, "%s", value);
    return -1;
}

int wv_fail_n(struct wv_err *e, const char *key, const char *name, long n)
{
    char v[24];
    snprintf(v, sizeof v, "%ld", n);
    return wv_fail_with(e, key, name, v);
}

/* the pedal's error numbers (protocol.ERRORS) */
static int fail_pedal(struct wv_err *e, int err)
{
    static const struct { int n; const char *key; } known[] = {
        { -10, "py.err_position" }, { -11, "py.err_flash" }, { -12, "py.err_preset" }, { -21, "py.err_args" },
        { -22, "py.err_full" }, { -23, "py.err_flash" },
    };
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++)
        if (known[i].n == err)
            return wv_fail(e, known[i].key);
    return wv_fail_n(e, "py.err_n", "n", err);
}

int wv_request(struct wv_pedal *p, uint32_t cmd, const void *payload, size_t n, uint32_t timeout_ms, int retries,
               struct wv_err *e)
{
    uint8_t sysex[WV_SYSEX_MAX];
    size_t len = wv_link_message(cmd, payload, n, p->msg, sizeof p->msg);
    if (!len)
        return wv_fail(e, "py.err_args");
    for (int attempt = 0; attempt <= retries; attempt++) {
        while (p->port.recv(p->port.ctx, sysex, sizeof sysex, 0) > 0)
            ;                                   /* what nobody asked for */
        p->reasm.total = p->reasm.got = 0;
        for (size_t off = 0; off < len; off += WV_CHUNK) {
            size_t k = wv_link_packet(p->msg, len, off, WV_FLAG_REQ, sysex);
            if (p->port.send(p->port.ctx, sysex, k)) {
                wv_fail(e, "py.pedal_gone");
                e->silent = 1;
                return -1;
            }
        }
        uint32_t start = p->port.now_ms(p->port.ctx), spent = 0;
        while (spent < timeout_ms) {
            int got = p->port.recv(p->port.ctx, sysex, sizeof sysex, timeout_ms - spent);
            spent = p->port.now_ms(p->port.ctx) - start;
            if (got < 0)
                break;
            if (!got)
                continue;
            uint32_t back;
            size_t out = sizeof p->reply;
            enum wv_feed f = wv_link_feed(&p->reasm, sysex, (size_t)got, &back, p->reply, &out);
            if (f == WV_FEED_NAK)
                return wv_fail(e, "py.pedal_silent");
            if (f == WV_FEED_MESSAGE && back == cmd) {
                p->reply_len = out;
                return 0;
            }
        }
    }
    wv_fail(e, "py.pedal_silent");
    e->silent = 1;
    return -1;
}

/* ---------------------------------------------------------------- reading a reply */

struct rd {
    const uint8_t *d;
    size_t n, at;
    int bad;
};

static const uint8_t *take(struct rd *r, size_t n)
{
    static const uint8_t zero[8];
    if (r->at + n > r->n) {
        r->bad = 1;
        r->at = r->n;
        return zero;
    }
    const uint8_t *p = r->d + r->at;
    r->at += n;
    return p;
}

static unsigned u8(struct rd *r) { return *take(r, 1); }
static int i8(struct rd *r) { return (int8_t)u8(r); }
static unsigned u16(struct rd *r) { const uint8_t *p = take(r, 2); return (unsigned)(p[0] | p[1] << 8); }
static int i16(struct rd *r) { return (int16_t)u16(r); }

static uint32_t u32(struct rd *r)
{
    const uint8_t *p = take(r, 4);
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static float f32(struct rd *r)
{
    uint32_t u = u32(r);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

/* {u8 n, bytes} into out, cut to fit */
static void text(struct rd *r, char *out, size_t max)
{
    size_t n = u8(r);
    if (r->at + n > r->n) {
        r->bad = 1;
        n = r->n - r->at;
    }
    size_t k = n < max - 1 ? n : max - 1;
    memcpy(out, r->d + r->at, k);
    out[k] = 0;
    r->at += n;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void putf(uint8_t *p, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    put32(p, u);
}

static struct rd reader(const struct wv_pedal *p)
{
    struct rd r = { p->reply, p->reply_len, 0, 0 };
    return r;
}

static int short_reply(struct wv_err *e)
{
    return wv_fail(e, "py.err_args");
}

/* a fixed field of Latin-1, ending at the first NUL */
static void field(struct wv_w *w, const uint8_t *s, size_t n)
{
    size_t k = 0;
    while (k < n && s[k])
        k++;
    wv_w_latin1(w, s, k);
}

int wv_info(struct wv_pedal *p, struct wv_info *out, struct wv_err *e)
{
    if (wv_request(p, WV_INFO, NULL, 0, 4000, 1, e))
        return -1;
    if (p->reply_len < 52 || memcmp(p->reply, "WVOD", 4))
        return wv_fail(e, "py.bad_info");
    struct rd r = reader(p);
    take(&r, 4);
    out->protocol = u16(&r);
    out->presets = u16(&r);
    out->active = u16(&r);
    out->modified = u8(&r) != 0;
    memcpy(out->version, p->reply + 28, 24);
    out->version[24] = 0;
    return 0;
}

int wv_rig(struct wv_pedal *p, struct wv_rig *o, struct wv_err *e)
{
    if (wv_request(p, WV_RIG, NULL, 0, 4000, 0, e))
        return -1;
    struct rd r = reader(p);
    memset(o, 0, sizeof *o);
    o->gen = u32(&r);
    o->loads = u32(&r);
    o->index = (int)u16(&r);
    o->dirty = u8(&r) != 0;
    o->volume = (int)u8(&r);
    o->tempo = (int)u16(&r);
    o->mode = (int)u8(&r);
    o->split = (int)u8(&r);
    o->merge = (int)u8(&r);
    for (int i = 0; i < 6; i++)
        o->joints[i] = (int)u8(&r);
    o->scene = (int)u8(&r);
    o->editing = u8(&r) != 0;
    text(&r, o->name, sizeof o->name);
    for (int i = 0; i < 4; i++)
        text(&r, o->scenes[i], sizeof o->scenes[i]);
    o->norder = (int)u8(&r);
    if (o->norder > WV_BLOCKS)
        return short_reply(e);
    for (int i = 0; i < o->norder; i++)
        o->order[i] = i8(&r);
    o->nblocks = (int)u8(&r);
    if (o->nblocks > WV_BLOCKS)
        return short_reply(e);
    for (int i = 0; i < o->nblocks; i++) {
        struct wv_block *b = &o->blocks[i];
        b->slot = (int)u8(&r);
        b->on = u8(&r) != 0;
        b->menu = i8(&r);
        b->index = i16(&r);
        b->id = u32(&r);
        b->cell = i8(&r);
        b->kind = (int)u8(&r);
        b->params = (int)u8(&r);
        text(&r, b->name, sizeof b->name);
        text(&r, b->type, sizeof b->type);
    }
    o->tail = r.at;
    if (r.bad)
        return short_reply(e);
    /* the preset's own tempo comes after the lanes: find it now */
    while (r.at < r.n && !r.bad) {
        unsigned tag = u8(&r);
        if (tag == 1) {                         /* lanes: rows, holds, 3 rows of 16, 6 joints, 18 cells */
            take(&r, 2 + 3 * 16 + 6 + 18);
        } else if (tag == 2) {
            o->has_bpm = 1;
            o->bpm = (int)u16(&r);
            o->global_tempo = (int)u16(&r);
        } else if (tag == 3) {
            take(&r, 8);
            unsigned n = u8(&r);
            while (n--)
                take(&r, 18);
        } else {
            break;
        }
    }
    return 0;
}

static const char *item_kind(int kind)
{
    static const char *const kinds[] = { "library", "builtin", "module", "missing", "missing" };
    return kind >= 0 && kind < 5 ? kinds[kind] : "?";
}

#define KEY_INT(w, k, v)    (wv_w_key(w, k), wv_w_int(w, v))
#define KEY_BOOL(w, k, v)   (wv_w_key(w, k), wv_w_bool(w, v))
#define KEY_NUM(w, k, v)    (wv_w_key(w, k), wv_w_num(w, v))
#define KEY_STR(w, k, v)    (wv_w_key(w, k), wv_w_str(w, v))

/* protocol.py's _lanes */
static void lanes(struct rd *r, struct wv_w *w)
{
    static const char *const in_keys[] = { "kind", "row", "col", "level" };
    static const char *const out_keys[] = { "kind", "row", "col", "level", "pan" };
    static const char *const end_keys[] = { "src", "srow", "scol", "dst", "drow", "dcol" };
    wv_w_open(w, '{');
    KEY_INT(w, "rows", u8(r));
    KEY_BOOL(w, "holds", u8(r) != 0);
    wv_w_key(w, "row");
    wv_w_open(w, '[');
    for (int row = 0; row < 3; row++) {
        wv_w_open(w, '{');
        wv_w_key(w, "in");
        wv_w_open(w, '{');
        for (int i = 0; i < 4; i++)
            KEY_INT(w, in_keys[i], u8(r));
        wv_w_close(w, '}');
        wv_w_key(w, "out");
        wv_w_open(w, '{');
        for (int i = 0; i < 5; i++)
            KEY_INT(w, out_keys[i], u8(r));
        wv_w_close(w, '}');
        for (int i = 0; i < 6; i++)
            KEY_INT(w, end_keys[i], u8(r));
        unsigned flags = u8(r);
        wv_w_key(w, "live");
        wv_w_open(w, '{');
        KEY_BOOL(w, "in", (flags & 1) != 0);
        KEY_BOOL(w, "out", (flags & 2) != 0);
        KEY_BOOL(w, "pan", (flags & 4) != 0);
        wv_w_close(w, '}');
        wv_w_close(w, '}');
    }
    wv_w_close(w, ']');
    wv_w_key(w, "joint3");
    wv_w_open(w, '[');
    for (int i = 0; i < 6; i++)
        wv_w_int(w, u8(r));
    wv_w_close(w, ']');
    wv_w_key(w, "cells");
    wv_w_open(w, '[');
    for (int i = 0; i < 18; i++)
        wv_w_int(w, i8(r));
    wv_w_close(w, ']');
    wv_w_close(w, '}');
}

void wv_rig_json(struct wv_pedal *p, const struct wv_rig *o, struct wv_w *w)
{
    wv_w_open(w, '{');
    KEY_INT(w, "gen", o->gen);
    KEY_INT(w, "loads", o->loads);
    KEY_INT(w, "index", o->index);
    KEY_BOOL(w, "dirty", o->dirty);
    KEY_INT(w, "volume", o->volume);
    KEY_INT(w, "tempo", o->tempo);
    wv_w_key(w, "route");
    wv_w_open(w, '{');
    KEY_INT(w, "mode", o->mode);
    KEY_INT(w, "split", o->split);
    KEY_INT(w, "merge", o->merge);
    wv_w_key(w, "joints");
    wv_w_open(w, '[');
    for (int i = 0; i < 6; i++)
        wv_w_int(w, o->joints[i]);
    wv_w_close(w, ']');
    wv_w_close(w, '}');
    KEY_STR(w, "name", o->name);
    wv_w_key(w, "scene");
    wv_w_open(w, '{');
    KEY_INT(w, "active", o->scene);
    KEY_BOOL(w, "editing", o->editing);
    wv_w_key(w, "names");
    wv_w_open(w, '[');
    for (int i = 0; i < 4; i++)
        wv_w_str(w, o->scenes[i]);
    wv_w_close(w, ']');
    wv_w_close(w, '}');
    wv_w_key(w, "order");
    wv_w_open(w, '[');
    for (int i = 0; i < o->norder; i++)
        wv_w_int(w, o->order[i]);
    wv_w_close(w, ']');
    wv_w_key(w, "blocks");
    wv_w_open(w, '[');
    for (int i = 0; i < o->nblocks; i++) {
        const struct wv_block *b = &o->blocks[i];
        wv_w_open(w, '{');
        KEY_INT(w, "slot", b->slot);
        KEY_BOOL(w, "on", b->on);
        KEY_INT(w, "menu", b->menu);
        KEY_INT(w, "index", b->index);
        KEY_INT(w, "id", b->id);
        KEY_INT(w, "cell", b->cell);
        KEY_STR(w, "kind", item_kind(b->kind));
        KEY_INT(w, "params", b->params);
        KEY_STR(w, "name", b->name);
        KEY_STR(w, "type", b->type);
        wv_w_close(w, '}');
    }
    wv_w_close(w, ']');
    struct rd r = reader(p);
    r.at = o->tail;
    while (r.at < r.n && !r.bad) {
        unsigned tag = u8(&r);
        if (tag == 1) {
            wv_w_key(w, "lanes");
            lanes(&r, w);
        } else if (tag == 2) {
            KEY_INT(w, "bpm", u16(&r));
            KEY_INT(w, "global_tempo", u16(&r));
        } else if (tag == 3) {
            wv_w_key(w, "scenes");
            wv_w_open(w, '{');
            wv_w_key(w, "on");
            wv_w_open(w, '[');
            for (int i = 0; i < 4; i++)
                wv_w_int(w, u16(&r));
            wv_w_close(w, ']');
            wv_w_key(w, "params");
            wv_w_open(w, '[');
            for (unsigned n = u8(&r); n && !r.bad; n--) {
                wv_w_open(w, '{');
                KEY_INT(w, "slot", u8(&r));
                KEY_INT(w, "knob", u8(&r));
                wv_w_key(w, "values");
                wv_w_open(w, '[');
                for (int i = 0; i < 4; i++)
                    wv_w_num(w, f32(&r));
                wv_w_close(w, ']');
                wv_w_close(w, '}');
            }
            wv_w_close(w, ']');
            wv_w_close(w, '}');
        } else {
            break;
        }
    }
    wv_w_close(w, '}');
}

/* protocol.py's _param */
static void param(struct rd *r, int k, struct wv_w *w)
{
    char s[256];
    unsigned knob = u8(r), flags = u8(r);
    wv_w_open(w, '{');
    KEY_INT(w, "k", k);
    KEY_INT(w, "knob", knob);
    KEY_BOOL(w, "synced", (flags & 1) != 0);
    KEY_BOOL(w, "scene", (flags & 2) != 0);
    static const char *const keys[] = { "min", "max", "step", "default", "value" };
    for (int i = 0; i < 5; i++)
        KEY_NUM(w, keys[i], f32(r));
    text(r, s, sizeof s);
    KEY_STR(w, "name", s);
    text(r, s, sizeof s);
    KEY_STR(w, "text", s);
    wv_w_key(w, "options");
    wv_w_open(w, '[');
    for (unsigned n = u8(r); n && !r->bad; n--) {
        text(r, s, sizeof s);
        wv_w_str(w, s);
    }
    wv_w_close(w, ']');
    wv_w_close(w, '}');
}

int wv_block_json(struct wv_pedal *p, int slot, struct wv_w *w, struct wv_err *e)
{
    uint8_t q[4];
    put32(q, (uint32_t)slot);
    if (wv_request(p, WV_BLOCK, q, 4, 4000, 0, e))
        return -1;
    struct rd r = reader(p);
    uint32_t got = u32(&r), err = u32(&r);
    if (got != (uint32_t)slot || err || r.bad)
        return wv_fail_n(e, "py.block_missing", "n", slot);
    wv_w_open(w, '[');
    int n = (int)u8(&r);
    for (int k = 0; k < n && !r.bad; k++)
        param(&r, k, w);
    wv_w_close(w, ']');
    return r.bad ? short_reply(e) : 0;
}

int wv_catalog_json(struct wv_pedal *p, int menu, struct wv_w *w, struct wv_err *e)
{
    uint8_t q[8];
    int first = 0;
    wv_w_open(w, '[');
    for (;;) {
        put32(q, (uint32_t)menu);
        put32(q + 4, (uint32_t)first);
        if (wv_request(p, WV_CATALOG, q, 8, 4000, 0, e))
            return -1;
        struct rd r = reader(p);
        u32(&r);
        uint32_t count = u32(&r);
        u32(&r);
        unsigned n = u8(&r);
        int last = -1;
        for (unsigned i = 0; i < n && !r.bad; i++) {
            char name[WV_NAME], type[WV_NAME];
            last = (int)u16(&r);
            uint32_t id = u32(&r);
            unsigned kind = u8(&r);
            text(&r, name, sizeof name);
            text(&r, type, sizeof type);
            wv_w_open(w, '{');
            KEY_INT(w, "index", last);
            KEY_INT(w, "id", id);
            KEY_STR(w, "kind", item_kind((int)kind));
            KEY_STR(w, "name", name);
            KEY_STR(w, "type", type);
            wv_w_close(w, '}');
        }
        if (r.bad)
            return short_reply(e);
        if (!n || (uint32_t)last + 1 >= count || last + 1 <= first)
            break;
        first = last + 1;
    }
    wv_w_close(w, ']');
    return 0;
}

int wv_presets_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e)
{
    if (wv_request(p, WV_LIST, NULL, 0, 4000, 0, e))
        return -1;
    struct rd r = reader(p);
    unsigned count = u16(&r), active = u16(&r);
    if (r.bad || 4 + 19 * (size_t)count > p->reply_len)
        return short_reply(e);
    wv_w_open(w, '[');
    for (unsigned i = 0; i < count; i++) {
        const uint8_t *entry = take(&r, 19);
        wv_w_open(w, '{');
        KEY_INT(w, "index", i);
        KEY_INT(w, "origin", entry[0]);
        KEY_INT(w, "place", entry[1]);
        wv_w_key(w, "name");
        field(w, entry + 2, 17);
        KEY_BOOL(w, "active", i == active);
        wv_w_close(w, '}');
    }
    wv_w_close(w, ']');
    return 0;
}

int wv_meters_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e)
{
    if (wv_request(p, WV_METERS, NULL, 0, 500, 0, e))
        return -1;
    if (p->reply_len < 24)
        return wv_fail(e, "py.meters_short");
    struct rd r = reader(p);
    float in = f32(&r), out = f32(&r), worst = f32(&r), period = f32(&r), temp = f32(&r), mhz = f32(&r);
    int pools = p->reply_len >= 24 + 4 * 8;
    float preset = NAN;
    wv_w_open(w, '{');
    KEY_NUM(w, "in_peak", in);
    KEY_NUM(w, "out_peak", out);
    KEY_NUM(w, "worst_ms", worst);
    KEY_NUM(w, "period_ms", period);
    wv_w_key(w, "temp_c");
    wv_w_num(w, isnan(temp) ? NAN : round((double)temp * 10) / 10);
    KEY_INT(w, "core_mhz", llround(mhz));
    wv_w_key(w, "pools");
    if (pools) {
        wv_w_open(w, '[');
        for (int i = 0; i < 4; i++) {
            wv_w_open(w, '{');
            KEY_INT(w, "used", u32(&r));
            KEY_INT(w, "size", u32(&r));
            wv_w_close(w, '}');
        }
        wv_w_close(w, ']');
    } else {
        wv_w_null(w);
    }
    wv_w_key(w, "mods");
    if (p->reply_len > 24 + 4 * 8) {
        r.at = 24 + 4 * 8;
        unsigned n = u8(&r);
        wv_w_open(w, '[');
        for (unsigned i = 0; i < n && r.at + 15 <= r.n; i++) {
            wv_w_open(w, '{');
            KEY_INT(w, "mod", u8(&r));
            KEY_INT(w, "slot", u8(&r));
            KEY_INT(w, "knob", u8(&r));
            KEY_NUM(w, "value", f32(&r));
            KEY_NUM(w, "off", f32(&r));
            KEY_NUM(w, "on", f32(&r));
            wv_w_close(w, '}');
        }
        wv_w_close(w, ']');
        if (r.at + 4 <= r.n)
            preset = f32(&r);
    } else {
        wv_w_null(w);
    }
    KEY_NUM(w, "preset_rms", preset);
    wv_w_close(w, '}');
    return 0;
}

int wv_drums_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e)
{
    if (wv_request(p, WV_DRUMS, NULL, 0, 4000, 0, e))
        return -1;
    struct rd r = reader(p);
    unsigned places = u8(&r), sounds = u8(&r), most = u16(&r), sel = u8(&r), playing = u8(&r);
    if (8 + 22 * (size_t)places > p->reply_len)
        return short_reply(e);
    wv_w_open(w, '{');
    KEY_INT(w, "places", places);
    KEY_INT(w, "sounds", sounds);
    KEY_INT(w, "max_events", most);
    wv_w_key(w, "playing_place");
    if (sel == 0xFF)
        wv_w_null(w);
    else
        wv_w_int(w, sel);
    KEY_BOOL(w, "playing", playing != 0);
    wv_w_key(w, "slots");
    wv_w_open(w, '[');
    for (unsigned i = 0; i < places; i++) {
        r.at = 8 + 22 * i;
        unsigned used = u8(&r), flags = u8(&r), bpm = u16(&r), count = u16(&r);
        if (!used) {
            wv_w_null(w);
            continue;
        }
        wv_w_open(w, '{');
        KEY_INT(w, "place", i);
        KEY_BOOL(w, "once", (flags & 1) != 0);
        KEY_INT(w, "bpm", bpm);
        KEY_INT(w, "events", count);
        wv_w_key(w, "name");
        field(w, take(&r, 16), 16);
        wv_w_close(w, '}');
    }
    wv_w_close(w, ']');
    wv_w_close(w, '}');
    return 0;
}

/* ---------------------------------------------------------------- settings (protocol.SETTING_IDS) */

static const struct { const char *name; uint8_t id; } setting_ids[] = {
    { "input_mode", 1 }, { "input_level", 2 }, { "aux", 3 }, { "cabs", 4 }, { "usb_mode", 5 }, { "usb_rec", 6 },
    { "usb_mon", 7 }, { "usb_wet", 8 }, { "usb_aux", 9 }, { "midi_source", 10 }, { "midi_trs", 11 },
    { "midi_usb", 12 }, { "clock_source", 13 }, { "clock_out", 14 }, { "eq_on", 15 }, { "tempo", 16 },
    { "exp2_jack", 17 }, { "ext1", 18 }, { "ext2", 19 }, { "exp1_min", 20 }, { "exp1_max", 21 }, { "exp2_min", 22 },
    { "exp2_max", 23 }, { "bank_select", 24 }, { "standby", 25 }, { "auto_cab", 26 }, { "a4", 32 },
    { "tuner_mute", 33 }, { "tuner_strobe", 34 }, { "brightness", 35 }, { "cursor", 36 }, { "cab_original", 37 },
    { "spill", 38 }, { "scene_manual", 39 }, { "language", 40 }, { "cpu_clock", 41 }, { "scene_view", 42 },
    { "tuner_mono", 43 }, { "master_out", 44 }, { "eq_profile", 45 }, { "eq_outs", 46 }, { "boot_anim_off", 47 },
    { "vol_return", 97 }, { "vol_out_l", 99 }, { "vol_out_r", 100 }, { "vol_send", 101 }, { "cpu_temp", 48 },
    { "cpu_temp_max", 49 }, { "cpu_temp_min", 50 }, { "stomp_view", 51 }, { "sleep", 52 }, { "standby_after", 53 },
    { "standby_sound", 54 }, { "standby_dark", 55 }, { "playing_off", 56 }, { "theme", 57 }, { "fs_hold", 58 },
};
#define SETTINGS_N  (sizeof setting_ids / sizeof setting_ids[0])
#define SETTING_EQ  64
#define EQ_N        31
#define ID_USB_MODE 5

static const char *setting_name(unsigned id)
{
    for (unsigned i = 0; i < SETTINGS_N; i++)
        if (setting_ids[i].id == id)
            return setting_ids[i].name;
    return NULL;
}

/* the list of a settings reply that starts at `base` */
static int settings_list(struct wv_pedal *p, size_t base, struct wv_w *w, struct wv_err *e)
{
    if (p->reply_len < base + 4 || base + 4 + 20 * (size_t)p->reply[base] > p->reply_len)
        return short_reply(e);
    unsigned n = p->reply[base];
    size_t eq_at[EQ_N] = { 0 };
    wv_w_open(w, '{');
    for (unsigned k = 0; k <= n + EQ_N; k++) {
        size_t at;
        unsigned id;
        if (k < n) {
            at = base + 4 + 20 * k;
            id = p->reply[at];
            if (id >= SETTING_EQ && id < SETTING_EQ + EQ_N) {
                eq_at[id - SETTING_EQ] = at;
                continue;
            }
            const char *name = setting_name(id);
            if (!name)
                continue;
            wv_w_key(w, name);
        } else {
            if (k == n) {
                wv_w_key(w, "eq");
                wv_w_open(w, '[');
                continue;
            }
            at = eq_at[k - n - 1];
            id = SETTING_EQ;
            if (!at) {
                wv_w_null(w);
                continue;
            }
        }
        struct rd r = reader(p);
        r.at = at + 1;
        unsigned flags = u8(&r);
        take(&r, 2);
        float v = f32(&r), lo = f32(&r), hi = f32(&r), step = f32(&r);
        wv_w_open(w, '{');
        wv_w_key(w, "value");
        if (id >= 48 && id <= 50)               /* the temperatures: tenths, NaN unknown */
            wv_w_num(w, isnan(v) ? NAN : round((double)v * 10) / 10);
        else if (k < n)
            wv_w_num(w, nearbyint(v));
        else
            wv_w_num(w, v);
        KEY_NUM(w, "min", lo);
        KEY_NUM(w, "max", hi);
        KEY_NUM(w, "step", step);
        KEY_BOOL(w, "ro", (flags & 1) != 0);
        wv_w_close(w, '}');
    }
    wv_w_close(w, ']');
    wv_w_close(w, '}');
    return 0;
}

int wv_settings_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e)
{
    if (wv_request(p, WV_SETTINGS, NULL, 0, 4000, 0, e))
        return -1;
    return settings_list(p, 0, w, e);
}

int wv_setting(struct wv_pedal *p, int id, float *value, struct wv_err *e)
{
    if (wv_request(p, WV_SETTINGS, NULL, 0, 4000, 0, e))
        return -1;
    for (unsigned k = 0; p->reply_len >= 4 && k < p->reply[0] && 4 + 20 * (size_t)(k + 1) <= p->reply_len; k++)
        if (p->reply[4 + 20 * k] == id) {
            struct rd r = reader(p);
            r.at = 8 + 20 * k;
            *value = f32(&r);
            return 0;
        }
    return short_reply(e);
}

static int add_pair(uint8_t *q, unsigned *n, unsigned id, const struct wv_jv *v)
{
    if (!v || (v->type != WJ_NUM && v->type != WJ_BOOL) || *n >= 96)
        return 0;
    put32(q + 4 + 8 * *n, id);
    putf(q + 8 + 8 * *n, (float)v->num);
    ++*n;
    return 1;
}

int wv_set_settings(struct wv_pedal *p, const struct wv_jv *changes, struct wv_w *w, struct wv_err *e)
{
    uint8_t q[4 + 8 * 96];
    unsigned n = 0;
    if (!changes || changes->type != WJ_OBJ)
        return wv_fail(e, "py.err_args");
    for (const struct wv_jv *c = changes->child; c; c = c->next) {
        if (!strcmp(c->key, "eq")) {
            if (c->type != WJ_OBJ)
                return wv_fail(e, "py.err_args");
            for (const struct wv_jv *x = c->child; x; x = x->next) {
                int k = 0, digits = 0;          /* 0..30: nothing else may reach another setting's number */
                for (const char *s = x->key; *s >= '0' && *s <= '9' && digits < 3; s++, digits++)
                    k = k * 10 + (*s - '0');
                if (!digits || x->key[digits] || k >= EQ_N || !add_pair(q, &n, (unsigned)(SETTING_EQ + k), x))
                    return wv_fail(e, "py.err_args");
            }
            continue;
        }
        unsigned i = 0;
        while (i < SETTINGS_N && strcmp(setting_ids[i].name, c->key))
            i++;
        if (i == SETTINGS_N)
            return wv_fail_with(e, "py.setting_unknown_name", "name", c->key);
        if (setting_ids[i].id == ID_USB_MODE || !add_pair(q, &n, setting_ids[i].id, c))
            return wv_fail(e, "py.err_args");
    }
    put32(q, n);
    if (wv_request(p, WV_SETTINGS_PUT, q, 4 + 8 * (size_t)n, 8000, 0, e))
        return -1;
    struct rd r = reader(p);
    int err = (int)u32(&r);
    unsigned bad = u32(&r);
    if (err) {
        const char *name = setting_name(bad);
        static const char *const why[] = { "py.setting_unknown", "py.setting_pedal_only", "py.setting_range" };
        if (name && err <= -10 && err >= -12)
            return wv_fail_with(e, why[-10 - err], "what", name);
        return wv_fail_n(e, "py.err_n", "n", err);
    }
    return settings_list(p, 8, w, e);
}

/* ---------------------------------------------------------------- changes */

int wv_load(struct wv_pedal *p, int index, struct wv_err *e)
{
    uint8_t q[4];
    put32(q, (uint32_t)index);
    return wv_request(p, WV_LOAD, q, 4, 4000, 0, e);
}

int wv_move(struct wv_pedal *p, int src, int dst, int copy, struct wv_err *e)
{
    uint8_t q[8];
    put32(q, (uint32_t)src);
    put32(q + 4, (uint32_t)dst);
    if (wv_request(p, copy ? WV_COPY : WV_MOVE, q, 8, 8000, 0, e))
        return -1;
    struct rd r = reader(p);
    take(&r, 8);
    int err = (int)u32(&r);
    if (r.bad)
        return short_reply(e);
    return err ? fail_pedal(e, err) : 0;
}

int wv_drum_play(struct wv_pedal *p, long place, int on, struct wv_err *e)
{
    uint8_t q[8];
    put32(q, place < 0 ? 0xFFFFFFFFu : (uint32_t)place);
    put32(q + 4, on ? 1 : 0);
    if (wv_request(p, WV_DRUM_PLAY, q, 8, 4000, 0, e))
        return -1;
    struct rd r = reader(p);
    if (u32(&r))
        return wv_fail_n(e, "py.drum_empty", "n", place + 1);
    return 0;
}

int wv_edit(struct wv_pedal *p, int op, int a, int b, int c, float value, const char *txt, int *result,
            struct wv_w *w, struct wv_err *e)
{
    uint8_t q[20 + 256];
    size_t n = 20;
    put32(q, (uint32_t)op);
    put32(q + 4, (uint32_t)a);
    put32(q + 8, (uint32_t)b);
    put32(q + 12, (uint32_t)c);
    putf(q + 16, value);
    if (txt) {
        size_t k = strlen(txt);
        if (k > 255)
            k = 255;
        q[20] = (uint8_t)k;
        memcpy(q + 21, txt, k);
        n = 21 + k;
    }
    if (wv_request(p, WV_EDIT, q, n, op == WV_EDIT_SAVE ? 8000 : 4000, 0, e))
        return -1;
    struct rd r = reader(p);
    u32(&r);
    int res = (int)u32(&r);
    uint32_t gen = u32(&r);
    if (r.bad)
        return short_reply(e);
    if (result)
        *result = res;
    if (w) {
        wv_w_open(w, '{');
        KEY_INT(w, "result", res);
        KEY_INT(w, "gen", gen);
        if (op == WV_EDIT_PARAM && res >= 0 && r.at < r.n) {
            wv_w_key(w, "param");
            param(&r, b, w);
        }
        wv_w_close(w, '}');
    }
    return r.bad ? short_reply(e) : 0;
}

int wv_controls(struct wv_pedal *p, uint32_t buttons, struct wv_err *e)
{
    uint8_t q[40] = { 0 };                      /* <I4iiiiHHHH: buttons, turns, touch, x, y, pots */
    put32(q, buttons);
    put32(q + 20, 0xFFFFFFFFu);                 /* touch -1: the panel's own */
    memset(q + 32, 0xFF, 6);                    /* pots 0xFFFF: the pedal's own */
    return wv_request(p, WV_CONTROLS, q, sizeof q, 4000, 0, e);
}
