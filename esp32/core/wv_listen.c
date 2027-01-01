#include "wv_listen.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static uint32_t now(struct wv_listen *l)
{
    struct wv_port *p = &l->server->box->pedal.port;
    return p->now_ms(p->ctx);
}

static int nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    return flags < 0 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void wv_listen_init(struct wv_listen *l, struct wv_server *server, const struct wv_tls *tls)
{
    memset(l, 0, sizeof *l);
    l->server = server;
    l->tls = tls;
    l->fd = l->web_fd = -1;
    for (int i = 0; i < WV_SOCKETS; i++)
        l->c[i].fd = -1;
}

int wv_listen_start(struct wv_listen *l, uint32_t address, uint16_t port, int web)
{
    struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = address, .sin_port = htons(port) };
    socklen_t len = sizeof at;
    int one = 1;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (bind(fd, (struct sockaddr *)&at, sizeof at) || listen(fd, 4) || nonblocking(fd) ||
        getsockname(fd, (struct sockaddr *)&at, &len)) {
        close(fd);
        return -1;
    }
    *(web ? &l->web_fd : &l->fd) = fd;
    return ntohs(at.sin_port);
}

static void release(struct wv_listen *l, struct wv_link_conn *c)
{
    if (c->fd >= 0)
        wv_web_drop(l, c);
    if (c->fd < 0)
        return;
    if (c->ticket)
        wv_pair_cancel(l->server);              /* the browser left before the person answered */
    if (c->tls)
        l->tls->close(c->tls);
    close(c->fd);
    int sc = c->sc;
    free(c->in);
    free(c->msg);
    free(c->out);
    memset(c, 0, sizeof *c);
    c->fd = -1;
    if (sc >= 0)
        wv_server_gone(l->server, sc);
}

/* dead: nothing more can be written */
static void dead(struct wv_link_conn *c)
{
    c->n = c->off = 0;
    c->closing = 1;
}

void wv_listen_queue(struct wv_listen *l, struct wv_link_conn *c, const void *data, size_t n)
{
    if (c->fd < 0 || c->closing || !n)
        return;
    if (c->off) {
        memmove(c->out, c->out + c->off, c->n - c->off);
        c->n -= c->off;
        c->off = 0;
    }
    if (c->n + n > c->cap) {
        size_t cap = c->cap ? c->cap : 1024;
        while (cap < c->n + n)
            cap *= 2;
        char *p = cap <= WV_BACKLOG ? realloc(c->out, cap) : NULL;
        if (!p) {
            dead(c);
            return;
        }
        c->out = p;
        c->cap = cap;
    }
    memcpy(c->out + c->n, data, n);
    c->n += n;
}

void wv_listen_end(struct wv_listen *l, struct wv_link_conn *c)
{
    if (c->fd >= 0 && !c->closing) {
        c->closing = 1;
        c->closed_at = now(l);
    }
}

static struct wv_link_conn *of(struct wv_listen *l, int sc)
{
    for (int i = 0; i < WV_SOCKETS; i++)
        if (l->c[i].fd >= 0 && l->c[i].sc == sc)
            return &l->c[i];
    return NULL;
}

void wv_listen_send(void *ctx, int sc, const char *data, size_t n)
{
    struct wv_listen *l = ctx;
    struct wv_link_conn *c = of(l, sc);
    if (!c)
        return;
    if (c->web)
        wv_web_send(l, c, data, n);
    else
        wv_listen_queue(l, c, data, n);
}

void wv_listen_close(void *ctx, int sc)
{
    struct wv_listen *l = ctx;
    struct wv_link_conn *c = of(l, sc);
    if (c)
        wv_listen_end(l, c);
}

static long transfer(struct wv_listen *l, struct wv_link_conn *c, void *buf, size_t n, int out)
{
    if (c->tls)
        return out ? l->tls->write(c->tls, buf, n) : l->tls->read(c->tls, buf, n);
    ssize_t k = out ? send(c->fd, buf, n, MSG_NOSIGNAL) : recv(c->fd, buf, n, 0);
    if (k > 0)
        return k;
    return k < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? 0 : -1;
}

static void flush(struct wv_listen *l, struct wv_link_conn *c)
{
    while (c->off < c->n) {
        size_t want = c->retry ? c->retry : c->n - c->off;
        if (want > 4096)
            want = 4096;
        long k = transfer(l, c, c->out + c->off, want, 1);
        if (k < 0) {
            dead(c);
            return;
        }
        c->retry = k ? 0 : want;
        if (!k)
            return;
        c->off += (size_t)k;
    }
    c->n = c->off = 0;
}

uint32_t wv_listen_now(struct wv_listen *l)
{
    return now(l);
}

static void welcome(struct wv_listen *l, int listening, int web)
{
    struct sockaddr_in from;
    socklen_t len = sizeof from;
    int fd = accept(listening, (struct sockaddr *)&from, &len);
    if (fd < 0)
        return;
    uint32_t a = ntohl(from.sin_addr.s_addr);
    struct wv_link_conn *c = NULL;
    for (int i = 0; i < WV_SOCKETS && !c; i++)
        if (l->c[i].fd < 0)
            c = &l->c[i];
    char peer[16];
    snprintf(peer, sizeof peer, "%u.%u.%u.%u", (unsigned)(a >> 24), (unsigned)(a >> 16) & 255,
             (unsigned)(a >> 8) & 255, (unsigned)a & 255);
    int sc = -1;
    int ok = c && !nonblocking(fd) && wv_is_local(peer);
    if (ok && !web)
        ok = (sc = wv_server_accept(l->server, peer)) >= 0;
    if (!ok) {
        close(fd);
        return;
    }
    c->fd = fd;
    c->sc = sc;
    c->web = web;
    struct sockaddr_in own;
    socklen_t own_len = sizeof own;
    c->setup = web && l->setup && !getsockname(fd, (struct sockaddr *)&own, &own_len) &&
               own.sin_addr.s_addr == l->setup->address;
    c->opened = now(l);
    memcpy(c->peer, peer, sizeof peer);
    c->ready = !l->tls;
    if (l->tls && !(c->tls = l->tls->open(l->tls->ctx, fd)))
        release(l, c);
}

void wv_listen_poll(struct wv_listen *l)
{
    if (l->fd >= 0)
        welcome(l, l->fd, 0);
    if (l->web_fd >= 0)
        welcome(l, l->web_fd, 1);
    for (int i = 0; i < WV_SOCKETS; i++) {
        struct wv_link_conn *c = &l->c[i];
        if (c->fd < 0)
            continue;
        if (c->web && !c->upgraded && !c->closing && !c->ticket && now(l) - c->opened >= WV_HTTP_MS) {
            release(l, c);
            continue;
        }
        if (!c->ready && !c->closing) {
            int r = l->tls->handshake(c->tls);
            if (r < 0)
                release(l, c);
            else if (!r)
                c->ready = 1;
            if (r)
                continue;
        }
        /* a few pieces at a time, so that one device cannot hold the task */
        for (int k = 0; k < 4 && c->ready && !c->closing; k++) {
            char data[2048];
            long n = transfer(l, c, data, sizeof data, 0);
            if (n < 0)
                dead(c);
            if (n <= 0)
                break;
            if (c->web)
                wv_web_data(l, c, data, (size_t)n);
            else
                wv_server_data(l->server, c->sc, data, (size_t)n);
        }
        if (c->web && c->ticket && !c->closing)
            wv_web_tick(l, c);
        if (c->ready)
            flush(l, c);
        if (c->closing && (!c->ready || c->off >= c->n || now(l) - c->closed_at >= WV_FLUSH_MS))
            release(l, c);
    }
}

void wv_listen_stop(struct wv_listen *l)
{
    for (int i = 0; i < WV_SOCKETS; i++) {
        if (l->c[i].fd >= 0 && l->c[i].ready)
            flush(l, &l->c[i]);
        release(l, &l->c[i]);
    }
    if (l->fd >= 0)
        close(l->fd);
    if (l->web_fd >= 0)
        close(l->web_fd);
    l->fd = l->web_fd = -1;
}
