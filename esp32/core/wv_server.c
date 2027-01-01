#include "wv_server.h"
#include "wv_sha256.h"
#include "wv_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONTRACT        1
#define HANDSHAKE_MS    10000
#define IDLE_MS         30000
#define FAILS           5
#define FAIL_MS         60000
#define STATE_MS        300
#define METERS_MS       100
#define STORE_NAME      "remote"

enum { SUB_STATE = 1, SUB_METERS = 2, SUB_LAYOUTS = 4 };

static uint32_t now(struct wv_server *s)
{
    return s->box->pedal.port.now_ms(s->box->pedal.port.ctx);
}

static void hex(const uint8_t *d, size_t n, char *out)
{
    for (size_t i = 0; i < n; i++)
        snprintf(out + 2 * i, 3, "%02x", d[i]);
    out[2 * n] = 0;
}

static int unhex32(const char *s, uint8_t out[32])
{
    if (!s || strlen(s) != 64)
        return 0;
    for (int i = 0; i < 64; i++) {
        char c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0)
            return 0;
        out[i / 2] = (uint8_t)(i % 2 ? out[i / 2] << 4 | d : d);
    }
    return 1;
}

static void sha256(const void *data, size_t n, uint8_t out[32])
{
    struct wv_sha256 h;
    wv_sha256_init(&h);
    wv_sha256_add(&h, data, n);
    wv_sha256_end(&h, out);
}

void wv_pair_code(const uint8_t *fingerprint, size_t fp_len, const uint8_t nc[32], const uint8_t ns[32], char out[7])
{
    struct wv_sha256 h;
    uint8_t d[32];
    uint64_t v = 0;
    wv_sha256_init(&h);
    wv_sha256_add(&h, "waveod-pair-1", 13);
    wv_sha256_add(&h, fingerprint, fp_len);
    wv_sha256_add(&h, nc, 32);
    wv_sha256_add(&h, ns, 32);
    wv_sha256_end(&h, d);
    for (int i = 0; i < 8; i++)
        v = v << 8 | d[i];
    snprintf(out, 7, "%06u", (unsigned)(v % 1000000));
}

/* ---------------------------------------------------------------- what is kept: {"id", "devices": [...]} */

static struct wv_jv *stored(struct wv_server *s)
{
    char *text = s->box->store.load(s->box->store.ctx, STORE_NAME);
    struct wv_jv *d = text ? wv_jparse_max(text, strlen(text), WJ_STORED) : NULL;
    free(text);
    return d;
}

static const char *field(const struct wv_jv *d, const char *key)
{
    const char *v = wv_jstr(wv_jget(d, key));
    return v ? v : "";
}

static const struct wv_jv *find_device(const struct wv_jv *d, const char *id)
{
    const struct wv_jv *rows = wv_jget(d, "devices");
    for (const struct wv_jv *x = rows && rows->type == WJ_ARR ? rows->child : NULL; x; x = x->next)
        if (!strcmp(field(x, "id"), id) && *id)
            return x;
    return NULL;
}

/* write the store back: device `id` left out, or replaced by `with` when given (appended when new) */
static int keep(struct wv_server *s, const struct wv_jv *d, const char *id, const char *with)
{
    struct wv_w w = { 0 };
    char service[33];
    int done = 0;
    snprintf(service, sizeof service, "%s", field(d, "id"));
    if (!*service) {
        uint8_t r[16];
        s->plat.random(s->plat.ctx, r, sizeof r);
        hex(r, sizeof r, service);
    }
    wv_w_open(&w, '{');
    WJ_KV(&w, str, "id", service);
    wv_w_key(&w, "devices");
    wv_w_open(&w, '[');
    const struct wv_jv *rows = wv_jget(d, "devices");
    for (const struct wv_jv *x = rows && rows->type == WJ_ARR ? rows->child : NULL; x; x = x->next) {
        if (!id || strcmp(field(x, "id"), id)) {
            wv_w_value(&w, x);
        } else if (with) {
            wv_w_json(&w, with);
            done = 1;
        }
    }
    if (with && !done)
        wv_w_json(&w, with);
    wv_w_close(&w, ']');
    wv_w_close(&w, '}');
    int rc = w.err ? -1 : s->box->store.save(s->box->store.ctx, STORE_NAME, w.p);
    wv_w_free(&w);
    return rc;
}

static const char *service_id(struct wv_server *s, char out[33])
{
    struct wv_jv *d = stored(s);
    if (!*field(d, "id")) {
        keep(s, d, NULL, NULL);
        wv_jfree(d);
        d = stored(s);
    }
    snprintf(out, 33, "%s", field(d, "id"));
    wv_jfree(d);
    return out;
}

/* the device's record with a new level or time of last use */
static int rewrite(struct wv_server *s, const char *id, const char *level, uint32_t seen)
{
    struct wv_jv *d = stored(s);
    const struct wv_jv *x = find_device(d, id);
    int rc = -1;
    if (x) {
        struct wv_w w = { 0 };
        wv_w_open(&w, '{');
        for (const struct wv_jv *c = x->child; c; c = c->next) {
            wv_w_key(&w, c->key);
            if (level && !strcmp(c->key, "level"))
                wv_w_str(&w, level);
            else if (seen && !strcmp(c->key, "seen"))
                wv_w_int(&w, seen);
            else
                wv_w_value(&w, c);
        }
        wv_w_close(&w, '}');
        if (!w.err)
            rc = keep(s, d, id, w.p);
        wv_w_free(&w);
    }
    wv_jfree(d);
    return rc;
}

void wv_devices(struct wv_server *s, struct wv_w *w)
{
    struct wv_jv *d = stored(s);
    const struct wv_jv *rows = wv_jget(d, "devices");
    wv_w_open(w, '[');
    for (const struct wv_jv *x = rows && rows->type == WJ_ARR ? rows->child : NULL; x; x = x->next) {
        wv_w_open(w, '{');
        for (const struct wv_jv *c = x->child; c; c = c->next)
            if (strcmp(c->key, "token_sha256")) {
                wv_w_key(w, c->key);
                wv_w_value(w, c);
            }
        wv_w_close(w, '}');
    }
    wv_w_close(w, ']');
    wv_jfree(d);
}

int wv_device_level(struct wv_server *s, const char *id, const char *level)
{
    return !strcmp(level, "play") || !strcmp(level, "edit") ? rewrite(s, id, level, 0) : -1;
}

/* ---------------------------------------------------------------- sending */

static void drop(struct wv_server *s, int i);

static void line(struct wv_server *s, int i, struct wv_w *w)
{
    wv_w_raw(w, "\n", 1);
    if (w->err)
        drop(s, i);
    else if (s->conn[i].used && !s->conn[i].closing)
        s->plat.send(s->plat.ctx, i, w->p, w->n);
    wv_w_free(w);
}

/* {"id": mid, "ok": ...}; mid is JSON already */
static void begin(struct wv_w *w, const char *mid, int ok)
{
    wv_w_open(w, '{');
    wv_w_key(w, "id");
    wv_w_json(w, mid);
    WJ_KV(w, bool, "ok", ok);
}

static void reply(struct wv_server *s, int i, const char *mid, const char *result)
{
    struct wv_w w = { 0 };
    begin(&w, mid, 1);
    wv_w_key(&w, "result");
    wv_w_json(&w, result);
    wv_w_close(&w, '}');
    line(s, i, &w);
}

static void refuse(struct wv_server *s, int i, const char *mid, const char *code, const struct wv_err *e)
{
    struct wv_w w = { 0 };
    char message[256];
    wv_text(e->key, e->name, e->value, message, sizeof message);
    begin(&w, mid, 0);
    WJ_KV(&w, str, "code", code);
    WJ_KV(&w, str, "message", message);
    wv_w_close(&w, '}');
    line(s, i, &w);
}

static void refuse_text(struct wv_server *s, int i, const char *mid, const char *code, const char *key)
{
    struct wv_err e;
    wv_fail(&e, key);
    refuse(s, i, mid, code, &e);
}

static void event(struct wv_server *s, int i, const char *name, const char *data)
{
    struct wv_w w = { 0 };
    wv_w_open(&w, '{');
    WJ_KV(&w, str, "event", name);
    wv_w_key(&w, "data");
    wv_w_json(&w, data);
    wv_w_close(&w, '}');
    line(s, i, &w);
}

static void publish(struct wv_server *s, unsigned sub, const char *name, const char *data)
{
    for (int i = 0; i < WV_CONNS; i++)
        if (s->conn[i].used && (s->conn[i].subs & sub))
            event(s, i, name, data);
}

static unsigned wanted(const struct wv_server *s)
{
    unsigned u = 0;
    for (int i = 0; i < WV_CONNS; i++)
        u |= s->conn[i].used && !s->conn[i].closing ? s->conn[i].subs : 0;
    return u;
}

/* ---------------------------------------------------------------- pairing */

#define PAIR_WEB    (-2)            /* pair_conn: a browser is waiting for the person's answer */

static void pair_end(struct wv_server *s)
{
    s->web_code = -1;
    s->pair_until = 0;
    s->pair_conn = -1;
    s->pair_code = -1;
}

void wv_pair_open(struct wv_server *s)
{
    wv_pair_cancel(s);
    uint8_t r[4];
    s->plat.random(s->plat.ctx, r, sizeof r);
    s->web_code = (long)(((uint32_t)r[0] << 24 | r[1] << 16 | r[2] << 8 | r[3]) % 1000000u);
    s->web_tries = 0;
    s->web_token[0] = 0;
    s->pair_until = now(s) + WV_PAIR_S * 1000;
    if (!s->pair_until)
        s->pair_until = 1;
}

void wv_pair_cancel(struct wv_server *s)
{
    int i = s->pair_conn;
    pair_end(s);
    if (i >= 0)
        drop(s, i);
}

static uint32_t pair_left(struct wv_server *s)
{
    int32_t left = s->pair_until ? (int32_t)(s->pair_until - now(s)) : 0;
    return left > 0 ? (uint32_t)left : 0;
}

int wv_pair_web_waiting(const struct wv_server *s)
{
    return s->pair_conn == PAIR_WEB;
}

int wv_pair_state(struct wv_server *s, long *code, const char **name)
{
    if (code)
        *code = s->pair_code;
    if (name)
        *name = s->pair_code >= 0 ? s->pair_name : "";
    return (int)((pair_left(s) + 999) / 1000);
}

static void failed(struct wv_server *s, const char *peer)
{
    unsigned i = s->fail_n++ % 32;
    snprintf(s->fails[i].peer, sizeof s->fails[i].peer, "%s", peer);
    s->fails[i].at = now(s) | 1;
}

static void pair_refused(struct wv_server *s, int i)
{
    failed(s, s->conn[i].peer);
    refuse_text(s, i, s->pair_mid, "remote.pair_refused", "py.remote_pair_refused");
    pair_end(s);
    drop(s, i);
}

/* a new paired device under `name`: its id and token, or -1 */
static int add_device(struct wv_server *s, const char *name, const char *platform, int signed_in, char id[17],
                      char token[65])
{
    uint8_t r[40], digest[32];
    char hash[65];
    s->plat.random(s->plat.ctx, r, sizeof r);
    hex(r, 8, id);
    hex(r + 8, 32, token);
    sha256(token, 64, digest);
    hex(digest, 32, hash);
    struct wv_jv *d = stored(s);
    uint32_t t = s->plat.unix_time(s->plat.ctx);
    int rc = -1;
    if (wv_jlen(wv_jget(d, "devices")) < WV_DEVICES) {
        struct wv_w w = { 0 };
        wv_w_open(&w, '{');
        WJ_KV(&w, str, "id", id);
        WJ_KV(&w, str, "name", name);
        WJ_KV(&w, str, "platform", platform);
        WJ_KV(&w, str, "level", signed_in ? "edit" : "play");
        WJ_KV(&w, str, "token_sha256", hash);
        WJ_KV(&w, int, "paired", t);
        WJ_KV(&w, int, "seen", t);
        WJ_KV(&w, bool, "secure", s->fingerprint_len != 0);
        if (signed_in)
            WJ_KV(&w, bool, "admin", 1);
        wv_w_close(&w, '}');
        if (!w.err)
            rc = keep(s, d, id, w.p);
        wv_w_free(&w);
    }
    wv_jfree(d);
    return rc;
}

static int admit(struct wv_server *s, char id[17], char token[65])
{
    return add_device(s, s->pair_name, s->pair_platform, 0, id, token);
}

int wv_pair_answer(struct wv_server *s, int allow, long code)
{
    int i = s->pair_conn;
    if ((i < 0 && i != PAIR_WEB) || s->pair_code < 0 || code != s->pair_code || !pair_left(s))
        return -1;
    char id[17], token[65];
    if (i == PAIR_WEB) {
        int rc = allow ? admit(s, id, token) : 0;
        if (allow && !rc)
            snprintf(s->web_token, sizeof s->web_token, "%s.%s", id, token);
        pair_end(s);
        return rc;
    }
    if (!allow) {
        pair_refused(s, i);
        return 0;
    }
    if (admit(s, id, token)) {
        pair_refused(s, i);
        return -1;
    }
    char result[160];
    snprintf(result, sizeof result, "{\"device_id\":\"%s\",\"token\":\"%s\",\"level\":\"play\"}", id, token);
    reply(s, i, s->pair_mid, result);
    pair_end(s);
    drop(s, i);
    return 0;
}

int wv_server_barred(struct wv_server *s, const char *peer)
{
    uint32_t t = now(s);
    int fails = 0;
    for (int i = 0; i < 32; i++)
        fails += s->fails[i].at && t - s->fails[i].at < FAIL_MS && !strcmp(s->fails[i].peer, peer);
    return fails >= FAILS;
}

static void cut(const char *s, unsigned max, char *out, size_t size);

unsigned wv_web_pair(struct wv_server *s, const char *peer, const char *code, const char *name)
{
    char expected[7];
    if (wv_server_barred(s, peer) || !pair_left(s) || s->pair_conn != -1)
        return 0;
    snprintf(expected, sizeof expected, "%06ld", s->web_code);
    if (!code || strcmp(code, expected)) {
        failed(s, peer);
        if (++s->web_tries >= 3)
            pair_end(s);                /* a code cannot be guessed at */
        return 0;
    }
    cut(name, 40, s->pair_name, sizeof s->pair_name);
    snprintf(s->pair_platform, sizeof s->pair_platform, "browser");
    s->pair_conn = PAIR_WEB;
    s->pair_code = s->web_code;
    s->web_token[0] = 0;
    return ++s->web_ticket ? s->web_ticket : ++s->web_ticket;
}

int wv_web_result(struct wv_server *s, unsigned ticket, char *cookie, size_t size)
{
    if (ticket != s->web_ticket)
        return -1;
    if (s->pair_conn == PAIR_WEB)
        return 0;
    if (!s->web_token[0])
        return -1;
    snprintf(cookie, size, "%s", s->web_token);
    s->web_token[0] = 0;
    return 1;
}

/* does `token` belong to device `id`, on this kind of connection? */
static int proven(struct wv_server *s, const char *id, const char *token)
{
    uint8_t digest[32];
    char hash[65];
    sha256(token, strlen(token), digest);
    hex(digest, 32, hash);
    struct wv_jv *d = stored(s);
    const struct wv_jv *rec = find_device(d, id);
    const char *kept = rec ? field(rec, "token_sha256") : "";
    const struct wv_jv *secure = wv_jget(rec, "secure");
    unsigned diff = strlen(kept) != 64;
    for (int k = 0; !diff && k < 64; k++)
        diff |= (unsigned char)(kept[k] ^ hash[k]);
    /* a token is good only over the kind of connection it was given out on */
    if (rec && (secure && secure->num != 0) != (s->fingerprint_len != 0))
        diff = 1;
    int ok = rec && !diff;
    wv_jfree(d);
    return ok;
}

int wv_server_cookie(struct wv_server *s, int i, const char *cookie)
{
    const char *dot = cookie ? strchr(cookie, '.') : NULL;
    char id[17];
    if (i < 0 || i >= WV_CONNS || !dot || dot - cookie != 16)
        return -1;
    memcpy(id, cookie, 16);
    id[16] = 0;
    if (!proven(s, id, dot + 1)) {
        failed(s, s->conn[i].peer);
        return -1;
    }
    snprintf(s->conn[i].cookie_of, sizeof s->conn[i].cookie_of, "%s", id);
    return 0;
}

/* ---------------------------------------------------------------- the password */

#define PASSWORD_NAME   "admin"
#define ROUNDS          5000            /* some tenths of a second on the box */

/* PBKDF2-HMAC-SHA256, one block */
static void stretch(const char *password, const uint8_t salt[16], uint8_t out[32])
{
    uint8_t pad[64] = { 0 }, u[32], first[20];
    struct wv_sha256 inner, outer, h;
    size_t n = strlen(password);
    if (n > sizeof pad)
        sha256(password, n, pad);
    else
        memcpy(pad, password, n);
    for (int i = 0; i < 64; i++)
        pad[i] ^= 0x36;
    wv_sha256_init(&inner);
    wv_sha256_add(&inner, pad, sizeof pad);
    for (int i = 0; i < 64; i++)
        pad[i] ^= 0x36 ^ 0x5c;
    wv_sha256_init(&outer);
    wv_sha256_add(&outer, pad, sizeof pad);
    memcpy(first, salt, 16);
    memcpy(first + 16, "\0\0\0\1", 4);
    for (int round = 0; round < ROUNDS; round++) {
        h = inner;
        wv_sha256_add(&h, round ? u : first, round ? sizeof u : sizeof first);
        wv_sha256_end(&h, u);
        h = outer;
        wv_sha256_add(&h, u, sizeof u);
        wv_sha256_end(&h, u);
        for (int i = 0; i < 32; i++)
            out[i] = round ? out[i] ^ u[i] : u[i];
    }
}

static struct wv_jv *password_record(struct wv_server *s)
{
    char *text = s->box->store.load(s->box->store.ctx, PASSWORD_NAME);
    struct wv_jv *d = text ? wv_jparse(text, strlen(text)) : NULL;
    free(text);
    return d;
}

int wv_password_is_set(struct wv_server *s)
{
    struct wv_jv *d = password_record(s);
    int set = strlen(field(d, "hash")) == 64;
    wv_jfree(d);
    return set;
}

static int signed_in(const struct wv_jv *device)
{
    const struct wv_jv *admin = wv_jget(device, "admin");
    return admin && admin->num != 0;
}

/* drop signed-in browsers but `keep_id`: all of them, or just the one unused longest */
static void sign_out(struct wv_server *s, const char *keep_id, int only_oldest)
{
    char gone[WV_DEVICES + 1][17];
    int n = 0;
    double oldest = 0;
    struct wv_jv *d = stored(s);
    const struct wv_jv *rows = wv_jget(d, "devices");
    for (const struct wv_jv *x = rows && rows->type == WJ_ARR ? rows->child : NULL; x && n <= WV_DEVICES; x = x->next) {
        if (!signed_in(x) || (keep_id && !strcmp(field(x, "id"), keep_id)))
            continue;
        const struct wv_jv *seen = wv_jget(x, "seen");
        if (only_oldest && n && (seen ? seen->num : 0) >= oldest)
            continue;
        if (only_oldest) {
            oldest = seen ? seen->num : 0;
            n = 0;
        }
        snprintf(gone[n++], sizeof gone[0], "%s", field(x, "id"));
    }
    wv_jfree(d);
    for (int i = 0; i < n; i++)
        wv_device_remove(s, gone[i]);
}

int wv_password_set(struct wv_server *s, const char *password, const char *keep_id)
{
    size_t n = password ? strlen(password) : 0;
    if (n < WV_PASSWORD_MIN || n > WV_PASSWORD_MAX)
        return -1;
    uint8_t salt[16], digest[32];
    char salt_text[33], hash[65], record[160];
    s->plat.random(s->plat.ctx, salt, sizeof salt);
    stretch(password, salt, digest);
    hex(salt, sizeof salt, salt_text);
    hex(digest, sizeof digest, hash);
    snprintf(record, sizeof record, "{\"salt\":\"%s\",\"hash\":\"%s\"}", salt_text, hash);
    if (s->box->store.save(s->box->store.ctx, PASSWORD_NAME, record))
        return -1;
    sign_out(s, keep_id, 0);
    return 0;
}

int wv_password_login(struct wv_server *s, const char *peer, const char *password, const char *name, char *cookie,
                      size_t size)
{
    if (wv_server_barred(s, peer))
        return -1;
    struct wv_jv *d = password_record(s);
    const char *kept = field(d, "hash"), *salt_text = field(d, "salt");
    uint8_t salt[16], digest[32];
    char hash[65], id[17], token[65], called[161];
    int ok = password && strlen(password) <= WV_PASSWORD_MAX && strlen(kept) == 64 && strlen(salt_text) == 32;
    for (int i = 0; ok && i < 16; i++) {
        unsigned byte;
        ok = sscanf(salt_text + 2 * i, "%2x", &byte) == 1;
        salt[i] = (uint8_t)byte;
    }
    if (ok) {
        unsigned diff = 0;
        stretch(password, salt, digest);
        hex(digest, sizeof digest, hash);
        for (int k = 0; k < 64; k++)
            diff |= (unsigned char)(kept[k] ^ hash[k]);
        ok = !diff;
    }
    wv_jfree(d);
    if (!ok) {
        failed(s, peer);
        return 0;
    }
    d = stored(s);
    int full = wv_jlen(wv_jget(d, "devices")) >= WV_DEVICES;
    wv_jfree(d);
    if (full)
        sign_out(s, NULL, 1);
    cut(name, 40, called, sizeof called);
    if (add_device(s, called, "browser", 1, id, token))
        return 0;
    snprintf(cookie, size, "%s.%s", id, token);
    return 1;
}

const char *wv_server_admin(struct wv_server *s, const char *cookie, char id[17])
{
    const char *dot = cookie ? strchr(cookie, '.') : NULL;
    if (!dot || dot - cookie != 16)
        return NULL;
    memcpy(id, cookie, 16);
    id[16] = 0;
    if (!proven(s, id, dot + 1))
        return NULL;
    struct wv_jv *d = stored(s);
    int admin = signed_in(find_device(d, id));
    wv_jfree(d);
    return admin ? id : NULL;
}

/* ---------------------------------------------------------------- the connections */

static void drop(struct wv_server *s, int i)
{
    struct wv_conn *c = &s->conn[i];
    if (!c->used || c->closing)
        return;
    c->closing = 1;
    c->subs = 0;
    if (s->pair_conn == i)
        pair_end(s);                    /* one try per window: a guess cannot be repeated */
    s->plat.close(s->plat.ctx, i);
}

void wv_server_gone(struct wv_server *s, int i)
{
    if (i < 0 || i >= WV_CONNS || !s->conn[i].used)
        return;
    if (s->pair_conn == i)
        pair_end(s);
    free(s->conn[i].line);
    memset(&s->conn[i], 0, sizeof s->conn[i]);
}

int wv_device_remove(struct wv_server *s, const char *id)
{
    struct wv_jv *d = stored(s);
    int rc = find_device(d, id) ? keep(s, d, id, NULL) : -1;
    wv_jfree(d);
    for (int i = 0; !rc && i < WV_CONNS; i++)
        if (s->conn[i].used && !strcmp(s->conn[i].device, id)) {
            event(s, i, "closing", "{\"reason\":\"removed\"}");
            drop(s, i);
        }
    return rc;
}

/* the local network or this board: IPv4 private and link-local ranges, IPv6 unique-local and link-local */
int wv_is_local(const char *peer)
{
    if (!strncmp(peer, "::ffff:", 7) && strchr(peer + 7, '.'))
        peer += 7;
    unsigned a, b, c, d;
    char end;
    if (sscanf(peer, "%u.%u.%u.%u%c", &a, &b, &c, &d, &end) == 4 && a < 256 && b < 256 && c < 256 && d < 256)
        return a == 127 || a == 10 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) ||
               (a == 169 && b == 254);
    if (!strchr(peer, ':'))
        return 0;
    if (!strcmp(peer, "::1"))
        return 1;
    char *stop;
    unsigned long first = strtoul(peer, &stop, 16);
    return *stop == ':' && ((first & 0xfe00) == 0xfc00 || (first & 0xffc0) == 0xfe80);
}

int wv_server_accept(struct wv_server *s, const char *peer)
{
    uint32_t t = now(s);
    if (!wv_is_local(peer) || wv_server_barred(s, peer))
        return -1;
    for (int i = 0; i < WV_CONNS; i++) {
        struct wv_conn *c = &s->conn[i];
        if (c->used)
            continue;
        c->used = 1;
        snprintf(c->peer, sizeof c->peer, "%s", peer);
        c->opened = c->heard = t;
        return i;
    }
    return -1;
}

/* a string cut to `max` characters */
static void cut(const char *s, unsigned max, char *out, size_t size)
{
    size_t n = 0;
    unsigned chars = 0;
    if (!s || !*s) {
        snprintf(out, size, "?");
        return;
    }
    for (; s[n] && n + 4 < size; n++)
        if (((unsigned char)s[n] & 0xC0) != 0x80 && ++chars > max)
            break;
    memcpy(out, s, n);
    out[n] = 0;
}

static int proven(struct wv_server *s, const char *id, const char *token);

static void hello(struct wv_server *s, int i, const char *mid, const struct wv_jv *a)
{
    long contract = 0;
    if (!wv_jint(wv_jget(a, "contract"), -1000000, 1000000, &contract) || contract != CONTRACT) {
        int older = wv_jget(a, "contract") && contract < CONTRACT;
        refuse_text(s, i, mid, "remote.contract", older ? "py.remote_update_app" : "py.remote_update_computer");
        drop(s, i);
        return;
    }
    /* a browser proved who it is with its cookie as it connected */
    const char *cookie_of = s->conn[i].cookie_of;
    const char *id = *cookie_of ? cookie_of : field(a, "device_id");
    int ok = *cookie_of || proven(s, id, field(a, "token"));
    struct wv_jv *d = stored(s);
    const struct wv_jv *rec = find_device(d, id);
    if (!ok || !rec) {
        wv_jfree(d);
        failed(s, s->conn[i].peer);
        refuse_text(s, i, mid, "remote.auth", "py.remote_auth");
        drop(s, i);
        return;
    }
    const char *level = strcmp(field(rec, "level"), "edit") ? "play" : "edit";
    snprintf(s->conn[i].device, sizeof s->conn[i].device, "%s", id);

    struct wv_w w = { 0 };
    char service[33];
    wv_w_open(&w, '{');
    WJ_KV(&w, int, "contract", CONTRACT);
    WJ_KV(&w, int, "contract_min", CONTRACT);
    wv_w_key(&w, "service");
    wv_w_open(&w, '{');
    WJ_KV(&w, str, "id", service_id(s, service));
    WJ_KV(&w, str, "name", s->name);
    WJ_KV(&w, str, "version", WV_VERSION_TEXT);
    wv_w_close(&w, '}');
    WJ_KV(&w, str, "level", level);
    wv_w_key(&w, "operations");
    wv_operations(level, &w);
    wv_w_key(&w, "state");
    wv_live_state(s->box, &w);
    wv_w_close(&w, '}');
    wv_jfree(d);
    if (w.err)
        drop(s, i);
    else
        reply(s, i, mid, w.p);
    wv_w_free(&w);
    uint32_t t = s->plat.unix_time(s->plat.ctx);
    if (t)
        rewrite(s, s->conn[i].device, NULL, t);
}

/* pairing or authentication; anything else closes the connection */
static void before(struct wv_server *s, int i, const char *mid, const char *name, const struct wv_jv *args)
{
    const struct wv_jv *a = args && args->type == WJ_ARR && wv_jlen(args) == 1 ? args->child : NULL;
    if (a && a->type != WJ_OBJ)
        a = NULL;
    int pairing = s->conn[i].pairing;
    if (!strcmp(name, "remote.hello") && !pairing) {
        hello(s, i, mid, a);
    } else if (!strcmp(name, "remote.pair_begin") && !pairing) {
        if (!unhex32(wv_jstr(wv_jget(a, "commit")), s->pair_commit) || !pair_left(s) || s->pair_conn >= 0) {
            failed(s, s->conn[i].peer);
            refuse_text(s, i, mid, "remote.pair_closed", "py.remote_pair_closed");
            drop(s, i);
            return;
        }
        const struct wv_jv *device = wv_jget(a, "device");
        cut(wv_jstr(wv_jget(device, "name")), 40, s->pair_name, sizeof s->pair_name);
        cut(wv_jstr(wv_jget(device, "platform")), 16, s->pair_platform, sizeof s->pair_platform);
        s->pair_conn = i;
        s->pair_code = -1;
        s->conn[i].pairing = 1;
        s->plat.random(s->plat.ctx, s->pair_ns, 32);
        char ns[65], service[33];
        hex(s->pair_ns, 32, ns);
        struct wv_w w = { 0 };
        wv_w_open(&w, '{');
        WJ_KV(&w, str, "ns", ns);
        WJ_KV(&w, str, "id", service_id(s, service));
        WJ_KV(&w, str, "name", s->name);
        wv_w_close(&w, '}');
        if (!w.err)
            reply(s, i, mid, w.p);
        wv_w_free(&w);
    } else if (!strcmp(name, "remote.pair_reveal") && pairing && s->pair_conn == i && s->pair_code < 0) {
        uint8_t nc[32], digest[32];
        snprintf(s->pair_mid, sizeof s->pair_mid, "%s", mid);
        int ok = unhex32(wv_jstr(wv_jget(a, "nc")), nc);
        if (ok) {
            sha256(nc, 32, digest);
            ok = !memcmp(digest, s->pair_commit, 32) && pair_left(s);
        }
        if (!ok) {
            pair_refused(s, i);
            return;
        }
        char code[7];
        wv_pair_code(s->fingerprint, s->fingerprint_len, nc, s->pair_ns, code);
        s->pair_code = atol(code);      /* now the person compares and answers */
    } else {
        drop(s, i);
    }
}

static void call(struct wv_server *s, int i, const char *mid, const char *name, const struct wv_jv *args)
{
    struct wv_conn *c = &s->conn[i];
    struct wv_jv *d = stored(s);
    const struct wv_jv *rec = find_device(d, c->device);
    const char *level = rec && !strcmp(field(rec, "level"), "edit") ? "edit" : "play";
    int paired = rec != NULL;
    wv_jfree(d);
    if (!paired) {
        event(s, i, "closing", "{\"reason\":\"removed\"}");
        drop(s, i);
        return;
    }
    if (name && !strcmp(name, "remote.ping")) {
        reply(s, i, mid, "null");
        return;
    }
    s->inputs++;
    if (name && !strcmp(name, "remote.subscribe")) {
        const struct wv_jv *kinds = wv_jat(args, 0);
        c->subs = 0;
        for (const struct wv_jv *k = kinds && kinds->type == WJ_ARR ? kinds->child : NULL; k; k = k->next) {
            const char *t = wv_jstr(k);
            c->subs |= !t ? 0 : !strcmp(t, "state") ? SUB_STATE : !strcmp(t, "meters") ? SUB_METERS
                       : !strcmp(t, "layouts") ? SUB_LAYOUTS : 0;
        }
        reply(s, i, mid, "null");
        if (c->subs & SUB_STATE) {
            struct wv_w w = { 0 };
            wv_live_state(s->box, &w);
            if (!w.err)
                event(s, i, "state", w.p);
            wv_w_free(&w);
        }
        return;
    }
    if (!name || (args && args->type != WJ_ARR)) {
        refuse_text(s, i, mid, "error", "py.remote_bad_call");
        return;
    }
    if (!wv_allowed(level, name, args)) {
        refuse_text(s, i, mid, "remote.not_allowed", "py.remote_not_allowed");
        return;
    }
    struct wv_w w = { 0 };
    struct wv_err e = { 0 };
    int rc = wv_call(s->box, name, args, &w, &e);
    if (!rc && !w.err)
        reply(s, i, mid, w.p);
    else if (!rc)
        refuse_text(s, i, mid, "error", "py.remote_busy");
    else
        refuse(s, i, mid, e.key, &e);
    wv_w_free(&w);
    if (!rc && wv_moves(name))
        s->state_at = now(s) - STATE_MS;            /* read the state at once */
    if (!rc && wv_restyles(name))
        publish(s, SUB_LAYOUTS, "layouts", "{}");
}

static void message(struct wv_server *s, int i, const char *text, size_t n)
{
    struct wv_jv *m = wv_jparse(text, n);
    if (!m || m->type != WJ_OBJ) {
        wv_jfree(m);
        drop(s, i);
        return;
    }
    const struct wv_jv *id = wv_jget(m, "id"), *args = wv_jget(m, "args");
    const char *name = wv_jstr(wv_jget(m, "name"));
    char mid[64] = "null";
    struct wv_w w = { 0 };
    if (id && (id->type == WJ_NUM || id->type == WJ_STR)) {
        wv_w_value(&w, id);
        if (!w.err && w.n < sizeof mid)
            memcpy(mid, w.p, w.n + 1);
        wv_w_free(&w);
    }
    if (s->conn[i].device[0])
        call(s, i, mid, name, args);
    else
        before(s, i, mid, name ? name : "", args);
    wv_jfree(m);
}

void wv_server_data(struct wv_server *s, int i, const char *data, size_t n)
{
    if (i < 0 || i >= WV_CONNS)
        return;
    struct wv_conn *c = &s->conn[i];
    if (!c->used || c->closing)
        return;
    c->heard = now(s);
    while (n && c->used && !c->closing) {
        const char *nl = memchr(data, '\n', n);
        size_t take = nl ? (size_t)(nl - data) : n;
        if (c->n + take > WV_LINE_MAX) {
            drop(s, i);
            return;
        }
        if (c->n + take > c->cap) {
            size_t cap = c->cap ? c->cap : 512;
            while (cap < c->n + take)
                cap *= 2;
            char *p = realloc(c->line, cap);
            if (!p) {
                drop(s, i);
                return;
            }
            c->line = p;
            c->cap = cap;
        }
        if (take)
            memcpy(c->line + c->n, data, take);
        c->n += take;
        data += take;
        n -= take;
        if (!nl)
            break;
        data++;
        n--;
        size_t len = c->n;
        c->n = 0;
        message(s, i, c->line ? c->line : "", len);
    }
}

void wv_server_tick(struct wv_server *s)
{
    uint32_t t = now(s);
    if (s->pair_until && !pair_left(s)) {
        if (s->pair_conn >= 0 && s->pair_code >= 0)
            pair_refused(s, s->pair_conn);          /* nobody answered in time */
        else
            wv_pair_cancel(s);
    }
    for (int i = 0; i < WV_CONNS; i++) {
        struct wv_conn *c = &s->conn[i];
        if (!c->used || c->closing)
            continue;
        t = now(s);
        if (c->pairing)
            continue;                               /* waits for the person: the window bounds it */
        if (c->device[0] ? t - c->heard > IDLE_MS : t - c->opened > HANDSHAKE_MS)
            drop(s, i);
    }
    unsigned subs = wanted(s);
    t = now(s);
    if ((subs & SUB_METERS) && t - s->meters_at >= METERS_MS) {
        struct wv_w w = { 0 };
        struct wv_err e = { 0 };
        s->meters_at = t;
        if (!wv_call(s->box, "meters", NULL, &w, &e) && !w.err && strcmp(w.p, "null"))
            publish(s, SUB_METERS, "meters", w.p);
        wv_w_free(&w);
    }
    if (!(subs & SUB_STATE)) {
        free(s->last_state);
        s->last_state = NULL;
    } else if (now(s) - s->state_at >= STATE_MS) {
        struct wv_w w = { 0 };
        s->state_at = now(s);
        wv_live_state(s->box, &w);
        if (!w.err && (!s->last_state || strcmp(s->last_state, w.p))) {
            publish(s, SUB_STATE, "state", w.p);
            free(s->last_state);
            s->last_state = w.p;
            w.p = NULL;
        }
        wv_w_free(&w);
    }
}

void wv_server_init(struct wv_server *s, struct wv_box *box, const struct wv_platform *plat, const char *name,
                    const uint8_t *fingerprint, size_t fingerprint_len)
{
    memset(s, 0, sizeof *s);
    s->box = box;
    s->plat = *plat;
    cut(name, 40, s->name, sizeof s->name);
    if (fingerprint_len == 32) {
        memcpy(s->fingerprint, fingerprint, 32);
        s->fingerprint_len = 32;
    }
    s->pair_conn = -1;
    s->pair_code = -1;
    s->web_code = -1;
}

void wv_server_end(struct wv_server *s)
{
    for (int i = 0; i < WV_CONNS; i++) {
        if (s->conn[i].used && s->conn[i].device[0])
            event(s, i, "closing", "{\"reason\":\"off\"}");
        drop(s, i);
    }
    pair_end(s);
    free(s->last_state);
    s->last_state = NULL;
}
