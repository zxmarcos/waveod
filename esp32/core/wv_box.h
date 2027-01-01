/*
 * The box: what waveod Studio's API is to a phone on the network, on a board between the pedal and the network
 * (specs/011-esp32-bridge). One task owns it: nothing here is called from two threads.
 */
#pragma once

#include "wv_pedal.h"

/* what the board keeps across power cycles: whole values by name */
struct wv_store {
    void *ctx;
    char *(*load)(void *ctx, const char *name);                 /* malloc'd, NULL = none */
    int (*save)(void *ctx, const char *name, const char *data); /* 0 = kept */
};

#define WV_NEEDS    8                           /* the pedal's protocol, at least */

enum wv_phase { WV_SEARCHING, WV_SILENT, WV_OLD, WV_CONNECTED };

struct wv_box {
    struct wv_pedal pedal;
    struct wv_store store;
    enum wv_phase phase;
    unsigned protocol, attempts, connections;
    char version[25];
    char midi_next[16][16];                     /* midi_cc buttons with two values: which is next */
    int midi_next_n;
};

void wv_box_init(struct wv_box *b, const struct wv_port *port, const struct wv_store *store);
/* the pedal's cable went in or out, or a while has passed: look again */
void wv_box_connect(struct wv_box *b);
void wv_box_lost(struct wv_box *b);

/* May a device of `level` ("play" or "edit") call this? Anything not listed is refused. */
int wv_allowed(const char *level, const char *name, const struct wv_jv *args);
/* the operations of a level, as remote.hello lists them */
void wv_operations(const char *level, struct wv_w *w);

/* run an operation the caller may run: 0 and its result in w, or -1 and why (nothing useful in w) */
int wv_call(struct wv_box *b, const char *name, const struct wv_jv *args, struct wv_w *w, struct wv_err *e);
/* what plays now (the `state` event's data) */
void wv_live_state(struct wv_box *b, struct wv_w *w);
/* does a successful call change what plays / the layouts? */
int wv_moves(const char *name);
int wv_restyles(const char *name);

/* wv_layouts.c */
int wv_layouts_call(struct wv_box *b, const char *name, const struct wv_jv *arg, struct wv_w *w,
                    struct wv_err *e);
