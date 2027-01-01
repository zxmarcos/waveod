/*
 * The box on the PC, for the tests: the core, a virtual pedal behind it, plain TCP on the loopback in place of the
 * board's TLS. It writes nothing to disk.
 *
 *   box_host FIRMWARE          serve; stdin: open | allow | deny | level ID L | remove ID | devices | quit
 *                              | setup 0|1 (the setup page of a board without a screen)
 *   box_host FIRMWARE --wire   the virtual pedal alone, SysEx over stdin / stdout, for Studio's own protocol code
 */
#include "vpedal.h"
#include "wv_listen.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct { char name[16]; char *data; } kept[8];

static char *load(void *ctx, const char *name)
{
    for (int i = 0; i < 8; i++)
        if (!strcmp(kept[i].name, name))
            return strdup(kept[i].data);
    return NULL;
}

static int save(void *ctx, const char *name, const char *data)
{
    for (int i = 0; i < 8; i++)
        if (!kept[i].name[0] || !strcmp(kept[i].name, name)) {
            snprintf(kept[i].name, sizeof kept[i].name, "%s", name);
            free(kept[i].data);
            kept[i].data = strdup(data);
            return 0;
        }
    return -1;
}

static void random_bytes(void *ctx, uint8_t *out, size_t n)
{
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(out, 1, n, f) != n)
        abort();
    fclose(f);
}

static uint32_t unix_time(void *ctx) { return 1700000000u; }

static int read_all(void *p, size_t n)
{
    uint8_t *d = p;
    while (n) {
        ssize_t k = read(0, d, n);
        if (k <= 0)
            return 0;
        d += k;
        n -= (size_t)k;
    }
    return 1;
}

static void put(const void *p, size_t n)
{
    if (write(1, p, n) != (ssize_t)n)
        exit(1);
}

/* 'S' u16 sysex: to the pedal. 'R': a millisecond passes; u16 count, then each u16 sysex */
static int wire(struct wv_port *port)
{
    static uint8_t d[65536], got[64][WV_SYSEX_MAX];
    uint8_t c;
    while (read_all(&c, 1)) {
        if (c == 'S') {
            uint16_t n;
            if (!read_all(&n, 2) || !read_all(d, n))
                break;
            port->send(port->ctx, d, n);
        } else {
            uint16_t count = 0, len[64];
            vpedal_run(1);
            int n;
            while (count < 64 && (n = port->recv(port->ctx, got[count], WV_SYSEX_MAX, 0)) > 0)
                len[count++] = (uint16_t)n;
            put(&count, 2);
            for (int i = 0; i < count; i++) {
                put(&len[i], 2);
                put(got[i], len[i]);
            }
        }
    }
    return 0;
}

static int command(struct wv_server *s, char *line)
{
    char a[32] = "", b[32] = "", c[32] = "";
    long code;
    const char *name;
    sscanf(line, "%31s %31s %31s", a, b, c);
    if (!strcmp(a, "open")) {
        wv_pair_open(s);
        puts("ok");
    } else if (!strcmp(a, "code")) {
        printf("%06ld\n", s->web_code);
    } else if (!strcmp(a, "allow") || !strcmp(a, "deny")) {
        wv_pair_state(s, &code, &name);
        if (code < 0) {
            puts("waiting");
        } else {
            printf("%06ld %s\n", code, name);
            wv_pair_answer(s, a[0] == 'a', code);
        }
    } else if (!strcmp(a, "level")) {
        puts(wv_device_level(s, b, c) ? "error" : "ok");
    } else if (!strcmp(a, "remove")) {
        puts(wv_device_remove(s, b) ? "error" : "ok");
    } else if (!strcmp(a, "devices")) {
        struct wv_w w = { 0 };
        wv_devices(s, &w);
        puts(w.p);
        wv_w_free(&w);
    } else {
        return 0;
    }
    fflush(stdout);
    return 1;
}

/* the setup page's ends, standing in for the board's: the state is the last thing it was asked to do */
static struct wv_setup setup;
static char asked[64] = "none";

static void setup_state(void *ctx, struct wv_w *w)
{
    wv_w_open(w, '{');
    WJ_KV(w, str, "asked", asked);
    wv_w_close(w, '}');
}

static void setup_call(void *ctx, const char *name, const struct wv_jv *args)
{
    snprintf(asked, sizeof asked, "%s", name);
}

/* the update's end: counts and adds up what arrives; an image that starts with 'X' is refused */
static struct wv_update update;
static unsigned long got, sum, wanted, installed, thrown;

static int up_begin(void *ctx, size_t size)
{
    got = sum = 0;
    wanted = size;
    return size > 1u << 20 ? -1 : 0;
}

static int up_write(void *ctx, const void *data, size_t n)
{
    const uint8_t *d = data;
    if (!got && *d == 'X')
        return -1;
    for (size_t i = 0; i < n; i++)
        sum += d[i];
    got += n;
    return 0;
}

static int up_end(void *ctx, int complete)
{
    if (complete && got == wanted)
        installed++;
    else
        thrown++;
    return complete ? 0 : -1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || vpedal_start(argv[1])) {
        fprintf(stderr, "usage: box_host firmware.bin [--wire]\n");
        return 1;
    }
    struct wv_port port;
    vpedal_port(&port);
    if (argc > 2 && !strcmp(argv[2], "--wire"))
        return wire(&port);

    static struct wv_box box;
    static struct wv_server server;
    static struct wv_listen listener;
    struct wv_store store = { NULL, load, save };
    struct wv_platform plat = { &listener, random_bytes, unix_time, wv_listen_send, wv_listen_close };
    wv_box_init(&box, &port, &store);
    wv_box_connect(&box);
    wv_server_init(&server, &box, &plat, "waveod box (test)", NULL, 0);

    signal(SIGPIPE, SIG_IGN);
    wv_listen_init(&listener, &server, NULL);
    static char page[1 << 17];
    FILE *f = fopen(PAGE, "rb");
    listener.page = page;
    listener.page_len = f ? fread(page, 1, sizeof page, f) : 0;
    if (f)
        fclose(f);
    static const char setup_page[] = "<title>setup</title>";
    setup = (struct wv_setup){ .page = setup_page, .page_len = sizeof setup_page - 1, .state = setup_state,
                               .call = setup_call };
    listener.setup = &setup;
    static const char update_page[] = "<title>update</title>";
    update = (struct wv_update){ .page = update_page, .page_len = sizeof update_page - 1, .begin = up_begin,
                                 .write = up_write, .end = up_end };
    listener.update = &update;
    listener.build = "0.1.0 (test0000)";
    int at = wv_listen_start(&listener, htonl(INADDR_LOOPBACK), 0, 0);
    int web = wv_listen_start(&listener, htonl(INADDR_LOOPBACK), 0, 1);
    if (at < 0 || web < 0)
        return 1;
    printf("port %d %d\n", at, web);
    fflush(stdout);

    for (;;) {
        struct pollfd p = { 0, POLLIN, 0 };
        poll(&p, 1, 5);
        vpedal_run(5);
        if (p.revents) {
            char line[128];
            size_t n = 0;
            while (n + 1 < sizeof line && read(0, line + n, 1) == 1 && line[n] != '\n')
                n++;
            line[n] = 0;
            if (!strncmp(line, "setup ", 6)) {
                setup.address = line[6] == '1' ? htonl(INADDR_LOOPBACK) : 0;
                printf("ok\n");
                fflush(stdout);
            } else if (!strcmp(line, "update")) {
                long code = -1;
                wv_update_open(&listener);
                wv_update_left(&listener, &code);
                printf("%06ld\n", code);
                fflush(stdout);
            } else if (!strcmp(line, "updated")) {
                printf("%lu %lu %lu\n", installed, thrown, sum);
                fflush(stdout);
            } else if (!command(&server, line))
                break;
        }
        wv_listen_poll(&listener);
        wv_server_tick(&server);
    }
    wv_server_end(&server);
    wv_listen_stop(&listener);
    return 0;
}
