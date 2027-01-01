#include "wv_oled.h"
#include "vpedal.h"
#include "wv_server.h"
#include "wv_sha256.h"
#include "wv_umidi.h"
#include "editor/lzo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed, checks;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void test_sha256(void)
{
    static const uint8_t abc[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad };
    struct wv_sha256 s;
    uint8_t h[32];
    wv_sha256_init(&s);
    wv_sha256_add(&s, "abc", 3);
    wv_sha256_end(&s, h);
    CHECK(!memcmp(h, abc, 32));
}

struct got { int n; size_t len; uint8_t d[1024]; };

static void on_sysex(void *ctx, const uint8_t *m, size_t n)
{
    struct got *g = ctx;
    g->n++;
    g->len = n;
    memcpy(g->d, m, n);
}

static void test_umidi(void)
{
    for (size_t len = 2; len < 40; len++) {
        uint8_t msg[64], ev[128];
        msg[0] = 0xF0;
        for (size_t i = 1; i + 1 < len; i++)
            msg[i] = (uint8_t)(i & 0x7f);
        msg[len - 1] = 0xF7;
        size_t n = wv_umidi_encode(msg, len, ev, sizeof ev);
        CHECK(n == (len + 2) / 3 * 4);
        struct wv_umidi_rx rx = { .len = 0 };
        struct got g = { 0 };
        wv_umidi_decode(&rx, ev, n, on_sysex, &g);
        CHECK(g.n == 1 && g.len == len && !memcmp(g.d, msg, len));
    }
    uint8_t cc[3] = { 0xB0, 7, 100 }, ev[8];
    CHECK(wv_umidi_encode(cc, 3, ev, sizeof ev) == 4 && ev[0] == 0x0B && ev[1] == 0xB0 && ev[3] == 100);
}

/* a message through the packets and back, as long as a transfer gets */
static void test_link(void)
{
    static uint8_t payload[15000], msg[WV_LINK_MAX + 1], out[WV_REPLY_MAX];
    static struct wv_reasm r;
    static const size_t sizes[] = { 0, 1, 5, 238, 239, 255 + 18, 4096, 15000 };
    for (unsigned s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        size_t n = sizes[s];
        for (size_t i = 0; i < n; i++)
            payload[i] = (uint8_t)(i * 31 + (i >> 8));
        size_t len = wv_link_message(0x1F000001, payload, n, msg, sizeof msg), got = 0;
        CHECK(len >= 8);
        int done = 0;
        for (size_t off = 0; off < len; off += WV_CHUNK) {
            uint8_t sx[WV_SYSEX_MAX];
            size_t k = wv_link_packet(msg, len, off, WV_FLAG_DATA, sx), olen = sizeof out;
            uint32_t cmd;
            enum wv_feed f = wv_link_feed(&r, sx, k, &cmd, out, &olen);
            if (f == WV_FEED_MESSAGE) {
                done = 1;
                got = olen;
                CHECK(cmd == 0x1F000001);
            }
        }
        CHECK(done && got == n && !memcmp(out, payload, n));
    }
    CHECK(wv_link_message(1, payload, sizeof payload, msg, 100) == 0);
}

static int json_ok(const char *text)
{
    struct wv_jv *v = wv_jparse(text, strlen(text));
    int ok = v != NULL;
    wv_jfree(v);
    return ok;
}

static void test_json(void)
{
    CHECK(json_ok("{\"a\":[1,-2.5e3,true,null,\"x\\u00e9\\ud83c\\udfb8\"]}"));
    static const char *const bad[] = { "", "{", "{\"a\"}", "[1,]", "01", "1.", "NaN", "\"\\u0000\"", "\"\\ud800\"",
                                       "\"\x01\"", "\"\xff\"", "{}x", "'a'", "tru", "\"abc", "\"\\" };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(!json_ok(bad[i]));
    char deep[100] = "";
    memset(deep, '[', 40);
    memset(deep + 40, ']', 40);
    CHECK(!json_ok(deep));
    struct wv_w w = { 0 };
    wv_w_open(&w, '{');
    wv_w_key(&w, "a\"\n");
    wv_w_latin1(&w, (const uint8_t *)"\xe9", 1);
    wv_w_key(&w, "n");
    wv_w_num(&w, 0.5);
    wv_w_close(&w, '}');
    CHECK(!strcmp(w.p, "{\"a\\\"\\u000a\":\"\xc3\xa9\",\"n\":0.5}"));
    wv_w_free(&w);
}

static void test_pair_code(void)
{
    uint8_t fp[32], nc[32], ns[32];
    char code[7];
    memset(fp, 1, 32);
    memset(nc, 2, 32);
    memset(ns, 3, 32);
    wv_pair_code(fp, 32, nc, ns, code);
    CHECK(!strcmp(code, "652415"));
    wv_pair_code(fp, 0, nc, ns, code);
    CHECK(!strcmp(code, "743299"));
    static const char *const local[] = { "127.0.0.1", "10.1.2.3", "172.31.0.1", "192.168.1.9", "169.254.3.3", "::1",
                                         "fe80::1", "fd00::2", "::ffff:192.168.0.2" };
    static const char *const outside[] = { "8.8.8.8", "172.32.0.1", "192.169.0.1", "2001:db8::1", "::ffff:8.8.8.8",
                                           "", "local", "fd::1" };
    for (unsigned i = 0; i < sizeof local / sizeof local[0]; i++)
        CHECK(wv_is_local(local[i]));
    for (unsigned i = 0; i < sizeof outside / sizeof outside[0]; i++)
        CHECK(!wv_is_local(outside[i]));
}

/* random damage to what comes from outside: nothing may read or write where it should not (BOX_SANITIZE) */
static uint32_t rnd(void)
{
    static uint32_t x = 2463534242u;
    x ^= x << 13;
    x ^= x >> 17;
    return x ^= x << 5;
}

static size_t damage(uint8_t *d, size_t n, size_t max)
{
    for (int k = 1 + (int)(rnd() % 4); k; k--)
        switch (rnd() % 3) {
        case 0: if (n) d[rnd() % n] = (uint8_t)rnd(); break;
        case 1: if (n) n = rnd() % n; break;
        default: if (n < max) d[n++] = "{}[],:\"\\0e+-"[rnd() % 13]; break;
        }
    return n;
}

static void test_fuzz(void)
{
    static const char *const seeds[] = {
        "{\"id\":1,\"name\":\"remote.pair_begin\",\"args\":[{\"commit\":\"00\"}]}",
        "{\"a\":[1,-2.5e3,true,null,\"x\\u00e9\\ud83c\\udfb8\"],\"b\":{\"c\":\"d\"}}",
    };
    static struct wv_reasm r;
    static uint8_t msg[WV_LINK_MAX + 1], out[WV_REPLY_MAX];
    size_t len = wv_link_message(7, "0123456789abcdef", 16, msg, sizeof msg);
    for (int i = 0; i < 20000; i++) {
        uint8_t d[512];
        const char *seed = seeds[i & 1];
        size_t n = strlen(seed);
        memcpy(d, seed, n);
        n = damage(d, n, sizeof d);
        uint8_t *exact = malloc(n ? n : 1);             /* a read past the end is caught */
        memcpy(exact, d, n);
        wv_jfree(wv_jparse((const char *)exact, n));
        free(exact);

        n = wv_link_packet(msg, len, 0, WV_FLAG_DATA, d);
        n = damage(d, n, sizeof d);
        exact = malloc(n ? n : 1);
        memcpy(exact, d, n);
        size_t olen = sizeof out;
        uint32_t cmd;
        wv_link_feed(&r, exact, n, &cmd, out, &olen);
        static struct wv_umidi_rx rx;
        struct got g = { 0 };
        wv_umidi_decode(&rx, exact, n, on_sysex, &g);
        free(exact);
    }
    CHECK(1);
}

/* what was written is JSON */
static struct wv_jv *parsed(struct wv_w *w)
{
    struct wv_jv *v = w->p ? wv_jparse(w->p, w->n) : NULL;
    wv_w_free(w);
    return v;
}

static void test_pedal(const char *firmware)
{
    static struct wv_pedal p;
    struct wv_err e = { 0 };
    struct wv_info info;
    struct wv_w w = { 0 };
    struct wv_jv *v;
    CHECK(vpedal_start(firmware) == 0);
    vpedal_port(&p.port);
#define OK(call) do { int rc_ = (call); CHECK(rc_ == 0); if (rc_) printf("  %s\n", e.key ? e.key : "?"); } while (0)
    OK(wv_info(&p, &info, &e));
    CHECK(info.protocol >= 8 && info.presets > 0 && info.version[0]);
    static struct wv_rig rig;
    OK(wv_rig(&p, &rig, &e));
    CHECK(rig.nblocks > 0 && rig.has_bpm);
    wv_rig_json(&p, &rig, &w);
    v = parsed(&w);
    CHECK(v && wv_jlen(wv_jget(v, "blocks")) == rig.nblocks && wv_jget(v, "lanes") && wv_jget(v, "scenes"));
    wv_jfree(v);
    OK(wv_block_json(&p, rig.blocks[0].slot, &w, &e));
    v = parsed(&w);
    CHECK(v && wv_jlen(v) == rig.blocks[0].params);
    wv_jfree(v);
    OK(wv_catalog_json(&p, rig.blocks[0].menu, &w, &e));
    v = parsed(&w);
    CHECK(v && wv_jlen(v) > 1);
    wv_jfree(v);
    OK(wv_presets_json(&p, &w, &e));
    v = parsed(&w);
    CHECK(v && wv_jlen(v) == (int)info.presets);
    wv_jfree(v);
    OK(wv_meters_json(&p, &w, &e));
    v = parsed(&w);
    CHECK(v && wv_jget(v, "in_peak") && wv_jlen(wv_jget(v, "pools")) == 4);
    wv_jfree(v);
    OK(wv_drums_json(&p, &w, &e));
    v = parsed(&w);
    CHECK(v && wv_jlen(wv_jget(v, "slots")) > 0);
    wv_jfree(v);
    OK(wv_settings_json(&p, &w, &e));
    v = parsed(&w);
    CHECK(v && wv_jget(v, "tempo") && wv_jlen(wv_jget(v, "eq")) == 31);
    wv_jfree(v);

    /* changes, read back */
    struct wv_jv *changes = wv_jparse("{\"tempo\":137}", 13);
    OK(wv_set_settings(&p, changes, &w, &e));
    wv_jfree(changes);
    wv_w_free(&w);
    float tempo = 0;
    OK(wv_setting(&p, 16, &tempo, &e));
    CHECK(tempo == 137);
    static const char *const refused[] = { "{\"usb_mode\":1}", "{\"nope\":1}", "{\"eq\":{\"-59\":1}}",
                                           "{\"eq\":{\"31\":1}}", "{\"tempo\":\"1\"}" };
    for (unsigned i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        changes = wv_jparse(refused[i], strlen(refused[i]));
        CHECK(wv_set_settings(&p, changes, &w, &e) != 0);
        wv_jfree(changes);
    }
    OK(wv_load(&p, 5, &e));
    vpedal_run(300);
    OK(wv_rig(&p, &rig, &e));
    CHECK(rig.index == 5);
    int slot = rig.blocks[0].slot, was = rig.blocks[0].on, result = -1;
    OK(wv_edit(&p, WV_EDIT_ON, slot, !was, 0, 0, NULL, &result, &w, &e));
    wv_w_free(&w);
    CHECK(result >= 0);
    OK(wv_rig(&p, &rig, &e));
    CHECK(rig.blocks[0].on == !was && rig.dirty);
    OK(wv_controls(&p, 0, &e));
    CHECK(wv_block_json(&p, 99, &w, &e) != 0);
    wv_w_free(&w);
}

/* the add-on screen: something drawn for every state, nothing written outside it */
static void test_oled(void)
{
    static const char *const state = "{\"preset\":{\"label\":\"60D\",\"name\":\"Caf\u00e9 crunch lead 2x\"}}";
    static const char *const nets[] = {
        NULL,
        "{\"setup\":true,\"ap\":\"waveod-box-8DB0\",\"password\":\"abcdefgh2345\",\"ip\":\"\",\"pair\":{\"left\":0}}",
        "{\"ip\":\"192.168.1.50\",\"pair\":{\"left\":90,\"code\":-1,\"web\":148141}}",
        "{\"pair\":{\"left\":90,\"code\":482913,\"web\":148141,\"name\":\"A phone with a very long name indeed\"}}",
    };
    uint8_t fb[WV_OLED_BYTES + 1], before[WV_OLED_BYTES];
    fb[WV_OLED_BYTES] = 0x5A;
    memset(before, 0, sizeof before);
    for (int i = 0; i < 4; i++) {
        wv_oled_draw(fb, state, nets[i], 3);
        CHECK(memcmp(fb, before, WV_OLED_BYTES) != 0);
        memcpy(before, fb, WV_OLED_BYTES);
    }
    wv_oled_draw(fb, NULL, NULL, 0);
    CHECK(memcmp(fb, before, WV_OLED_BYTES) != 0 && fb[WV_OLED_BYTES] == 0x5A);
}

int main(int argc, char **argv)
{
    test_sha256();
    test_umidi();
    test_link();
    test_json();
    test_pair_code();
    test_oled();
    test_fuzz();
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        printf("%d checks, %d failed; the pedal tests skipped: no firmware file\n", checks, failed);
        return failed ? 1 : 77;
    }
    fclose(f);
    test_pedal(argv[1]);
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
