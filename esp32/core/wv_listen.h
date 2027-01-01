/*
 * The service's connections over BSD sockets (a computer's or lwIP's), never blocking: it accepts, moves bytes
 * between the sockets and wv_server, and queues what cannot be written at once. Two ports: the apps' lines, and
 * the browser's HTTP with a WebSocket (wv_web.c). TLS comes in through wv_tls; without it (the tests) the bytes are
 * plain. Call everything from the task that owns the server.
 */
#pragma once

#include "wv_server.h"

#define WV_SOCKETS      8               /* open at once: the sessions, and a browser fetching the page */
#define WV_BACKLOG      (512 * 1024)    /* a connection that falls this far behind is dropped */
#define WV_FLUSH_MS     2000            /* what a closing connection still gets */
#define WV_HTTP_MAX     4096            /* a browser's request, headers and body */
#define WV_HTTP_MS      10000           /* to make it */

struct wv_tls {
    void *ctx;
    void *(*open)(void *ctx, int fd);                   /* one connection's session; NULL = refuse */
    int (*handshake)(void *s);                          /* 0 done, 1 not yet, -1 failed */
    long (*read)(void *s, void *buf, size_t n);         /* bytes, 0 nothing yet, -1 closed or broken */
    long (*write)(void *s, const void *buf, size_t n);  /* the same; after 0, called again with the same n */
    void (*close)(void *s);                             /* says goodbye if it can, and frees */
};

/*
 * The setup page of a box without a screen. It answers only to a connection made to `address` (the box's own
 * hotspot), and does what the screen of another box does.
 */
struct wv_setup {
    uint32_t address;                   /* network byte order; 0 = closed */
    const char *page;
    size_t page_len;
    void *ctx;
    void (*state)(void *ctx, struct wv_w *w);
    void (*call)(void *ctx, const char *name, const struct wv_jv *args);
};

/*
 * New firmware over the network. Off until a person opens a window at the box, which shows a code; the upload must
 * carry it. The board writes the bytes; `end` with complete = 0 throws them away.
 */
struct wv_update {
    const char *page;
    size_t page_len;
    void *ctx;
    int (*begin)(void *ctx, size_t size);               /* 0 = ready for that many bytes */
    int (*write)(void *ctx, const void *data, size_t n);        /* 0 = written */
    int (*end)(void *ctx, int complete);                /* 0 = installed */
};

#define WV_UPDATE_MS    (5 * 60 * 1000)
#define WV_UPDATE_TRIES 3               /* wrong codes, after which the window closes */

struct wv_link_conn {
    int fd, ready, closing;
    int setup;                          /* made to the hotspot's address */
    void *tls;
    char peer[16];
    int sc;                             /* wv_server's connection, -1 = none */
    int web, upgraded;                  /* a browser's; a WebSocket by now */
    unsigned ticket;                    /* a pairing request held open */
    size_t upload;                      /* bytes of an update still to come */
    char *in;                           /* a browser's request or frames */
    size_t in_n, in_cap;
    char *msg;                          /* a WebSocket message in pieces */
    size_t msg_n, msg_cap;
    char *out;
    size_t n, off, cap, retry;
    uint32_t opened, closed_at;
};

struct wv_listen {
    struct wv_server *server;
    const struct wv_tls *tls;           /* NULL = plain */
    const struct wv_setup *setup;       /* NULL on a box with a screen */
    const struct wv_update *update;     /* NULL = no updates */
    uint32_t update_opened;
    int update_open;
    unsigned update_tries;
    long update_code;
    int fd, web_fd;                     /* -1 = not listening */
    const char *build;                  /* this firmware's version, shown on the pages; NULL = not known */
    const char *page;                   /* the browser's page */
    size_t page_len;
    struct wv_link_conn c[WV_SOCKETS];
};

void wv_listen_init(struct wv_listen *l, struct wv_server *server, const struct wv_tls *tls);
/* listen on an address (network byte order) and port (0 = any): the port, or -1. web: the browser's port */
int wv_listen_start(struct wv_listen *l, uint32_t address, uint16_t port, int web);
/* accept, read, write and close what is due */
void wv_listen_poll(struct wv_listen *l);
void wv_listen_stop(struct wv_listen *l);
uint32_t wv_listen_now(struct wv_listen *l);    /* ms */

/* the update window, from the box itself */
void wv_update_open(struct wv_listen *l);
void wv_update_close(struct wv_listen *l);
int wv_update_left(struct wv_listen *l, long *code);       /* seconds; 0 = closed */

/* wv_platform's send and close, with the wv_listen as their ctx */
void wv_listen_send(void *listen, int conn, const char *data, size_t n);
void wv_listen_close(void *listen, int conn);

/* between wv_listen.c and wv_web.c */
void wv_listen_queue(struct wv_listen *l, struct wv_link_conn *c, const void *data, size_t n);
void wv_listen_end(struct wv_listen *l, struct wv_link_conn *c);    /* close once what is queued has gone */
void wv_web_data(struct wv_listen *l, struct wv_link_conn *c, const char *data, size_t n);
void wv_web_send(struct wv_listen *l, struct wv_link_conn *c, const char *line, size_t n);
void wv_web_tick(struct wv_listen *l, struct wv_link_conn *c);
void wv_web_drop(struct wv_listen *l, struct wv_link_conn *c);       /* the connection goes */
