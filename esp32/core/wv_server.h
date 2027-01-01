/*
 * The remote control contract v1 (specs/010-remote-service/contracts/remote-api.md) as the box serves it: pairing,
 * sessions and events. The transport (TLS on the board, plain TCP in the tests) only moves bytes: it opens a
 * connection, hands over what arrives, and calls tick often. One task calls everything here.
 */
#pragma once

#include "wv_box.h"

#define WV_CONNS        3
#define WV_LINE_MAX     32768           /* from a device: its largest call, a layout, is far smaller */
#define WV_DEVICES      16
#define WV_PAIR_S       120
#define WV_VERSION_TEXT "0.1.0"

struct wv_platform {
    void *ctx;
    void (*random)(void *ctx, uint8_t *out, size_t n);          /* cryptographically strong */
    uint32_t (*unix_time)(void *ctx);                           /* 0 = not known */
    /* queue bytes for a connection (never blocks); close it once they have gone */
    void (*send)(void *ctx, int conn, const char *data, size_t n);
    void (*close)(void *ctx, int conn);
};

struct wv_conn {
    int used, closing;
    char peer[46];
    char *line;
    size_t n, cap;
    char device[17];                    /* once authenticated */
    char cookie_of[17];                 /* a browser's, proven by its cookie before remote.hello */
    unsigned subs;
    int pairing;
    uint32_t opened, heard;
};

struct wv_server {
    struct wv_box *box;
    struct wv_platform plat;
    char name[41];
    uint8_t fingerprint[32];
    size_t fingerprint_len;             /* 0 without TLS */
    struct wv_conn conn[WV_CONNS];

    uint32_t pair_until;                /* 0 = closed */
    int pair_conn;                      /* -1 = nobody is trying */
    uint8_t pair_commit[32], pair_ns[32];
    char pair_name[161], pair_platform[65];
    long pair_code;                     /* -1 until the device revealed its number */
    char pair_mid[64];                  /* the reveal call's id, as JSON */
    long web_code;                      /* what a browser types, while the window is open */
    unsigned web_tries, web_ticket;
    char web_token[88];                 /* "id.token" once a browser was allowed */

    struct { char peer[46]; uint32_t at; } fails[32];
    unsigned fail_n;
    uint32_t state_at, meters_at;
    unsigned inputs;                    /* what paired devices asked for, pings apart: somebody is using them */
    char *last_state;
};

void wv_server_init(struct wv_server *s, struct wv_box *box, const struct wv_platform *plat, const char *name,
                    const uint8_t *fingerprint, size_t fingerprint_len);
void wv_server_end(struct wv_server *s);

/* a new connection from `peer` (an address as text): its number, or -1 = refuse it */
int wv_server_accept(struct wv_server *s, const char *peer);
void wv_server_data(struct wv_server *s, int conn, const char *data, size_t n);
void wv_server_gone(struct wv_server *s, int conn);         /* the transport lost it */
void wv_server_tick(struct wv_server *s);

int wv_is_local(const char *peer);

/* pairing, from the box's own screen or button */
void wv_pair_open(struct wv_server *s);
void wv_pair_cancel(struct wv_server *s);
/* seconds left; code -1 or the six digits waiting for an answer, name the device's */
int wv_pair_state(struct wv_server *s, long *code, const char **name);
/* what waits for the answer is a browser that typed the code */
int wv_pair_web_waiting(const struct wv_server *s);
/* the person's answer to the code they saw; 0 = taken */
int wv_pair_answer(struct wv_server *s, int allow, long code);
void wv_pair_code(const uint8_t *fingerprint, size_t fp_len, const uint8_t nc[32], const uint8_t ns[32], char out[7]);

/*
 * A browser (specs/011-esp32-bridge/contracts/web-transport.md) types the code the box shows, then the person
 * allows it: a ticket to ask wv_web_result with, or 0 = refused.
 */
unsigned wv_web_pair(struct wv_server *s, const char *peer, const char *code, const char *name);
/* 0 still waiting, 1 allowed (cookie filled, once), -1 refused or gone */
int wv_web_result(struct wv_server *s, unsigned ticket, char *cookie, size_t size);
/* a connection's cookie: 0 = it names a paired device, so remote.hello needs no token */
int wv_server_cookie(struct wv_server *s, int conn, const char *cookie);
int wv_server_barred(struct wv_server *s, const char *peer);    /* too many failures lately */

/* the paired devices: [{id, name, platform, level, paired, seen}] */
void wv_devices(struct wv_server *s, struct wv_w *w);
int wv_device_level(struct wv_server *s, const char *id, const char *level);    /* "play" or "edit" */

/*
 * The box's password (specs/011-esp32-bridge/plan.md). A browser that signs in with it is paired as one that may
 * edit and change the box's settings. Kept salted and stretched, never as typed.
 */
#define WV_PASSWORD_MIN 8
#define WV_PASSWORD_MAX 64
int wv_password_is_set(struct wv_server *s);
/* a new one signs out every browser that signed in with the old, but `keep` (NULL = all of them); -1 = not taken */
int wv_password_set(struct wv_server *s, const char *password, const char *keep);
/* 1 = signed in (cookie filled), 0 = wrong or none set, -1 = too many tries lately */
int wv_password_login(struct wv_server *s, const char *peer, const char *password, const char *name, char *cookie,
                      size_t size);
/* the signed-in browser this cookie proves, or NULL */
const char *wv_server_admin(struct wv_server *s, const char *cookie, char id[17]);
int wv_device_remove(struct wv_server *s, const char *id);
