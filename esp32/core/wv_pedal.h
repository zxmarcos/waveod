/*
 * waveod's editor protocol (group 0xF), the part the box uses: studio/waveod_studio/protocol.py in C. Results are
 * written as JSON in the shapes of docs/studio_api.md.
 */
#pragma once

#include "wv_json.h"
#include "wv_link.h"

/* the MIDI link to the pedal, one whole SysEx or channel message at a time */
struct wv_port {
    void *ctx;
    int (*send)(void *ctx, const uint8_t *msg, size_t n);                 /* 0 = sent */
    /* the next SysEx within timeout_ms: its length, 0 = none yet, -1 = the port is gone */
    int (*recv)(void *ctx, uint8_t *sysex, size_t max, uint32_t timeout_ms);
    uint32_t (*now_ms)(void *ctx);
    void (*sleep_ms)(void *ctx, uint32_t ms);
};

/* why something failed: a catalog key (the reply's `code`), with at most one {placeholder} */
struct wv_err {
    const char *key;
    const char *name;
    char value[64];
    int silent;                     /* the pedal did not answer: it may be gone */
};

int wv_fail(struct wv_err *e, const char *key);                            /* returns -1 */
int wv_fail_with(struct wv_err *e, const char *key, const char *name, const char *value);
int wv_fail_n(struct wv_err *e, const char *key, const char *name, long n);

#define WV_REPLY_MAX    32768

struct wv_pedal {
    struct wv_port port;
    struct wv_reasm reasm;
    uint8_t msg[WV_LINK_MAX + 1];
    uint8_t reply[WV_REPLY_MAX];
    size_t reply_len;
};

enum {
    WV_INFO = 0x1F000001, WV_LIST = 0x1F000002, WV_LOAD = 0x1F000005, WV_MOVE = 0x1F000006, WV_COPY = 0x1F000007,
    WV_DRUMS = 0x1F000011, WV_DRUM_PLAY = 0x1F000014, WV_RIG = 0x1F000015, WV_BLOCK = 0x1F000016,
    WV_CATALOG = 0x1F000017, WV_EDIT = 0x1F000018, WV_SETTINGS = 0x1F000019, WV_SETTINGS_PUT = 0x1F00001A,
    WV_CONTROLS = 0x1F000020, WV_METERS = 0x1F000028,
};
enum {
    WV_EDIT_PARAM, WV_EDIT_ON, WV_EDIT_PLACE, WV_EDIT_MOVE, WV_EDIT_REMOVE, WV_EDIT_REPLACE, WV_EDIT_ROUTE,
    WV_EDIT_JOINT, WV_EDIT_SCENE, WV_EDIT_VOLUME, WV_EDIT_BPM, WV_EDIT_SAVE, WV_EDIT_SCENE_PICK,
    WV_EDIT_OPS = 24,
};

/* send a request and wait for its answer (p->reply); `retries` only for requests that change nothing */
int wv_request(struct wv_pedal *p, uint32_t cmd, const void *payload, size_t n, uint32_t timeout_ms, int retries,
               struct wv_err *e);

struct wv_info {
    unsigned protocol, presets, active, modified;
    char version[25];
};
int wv_info(struct wv_pedal *p, struct wv_info *out, struct wv_err *e);

#define WV_NAME     48
#define WV_BLOCKS   32
struct wv_block {
    int slot, on, menu, index, cell, kind, params;
    uint32_t id;
    char name[WV_NAME], type[WV_NAME];
};
struct wv_rig {
    uint32_t gen, loads;
    int index, dirty, volume, tempo, has_bpm, bpm, global_tempo;
    int mode, split, merge, joints[6], scene, editing;
    char name[WV_NAME], scenes[4][WV_NAME];
    int order[WV_BLOCKS], norder, nblocks;
    struct wv_block blocks[WV_BLOCKS];
    size_t tail;                    /* where the lanes and scenes start in the reply */
};
int wv_rig(struct wv_pedal *p, struct wv_rig *out, struct wv_err *e);
/* the whole rig as `rig()` gives it; `r` must be the one wv_rig just read (p->reply still holds it) */
void wv_rig_json(struct wv_pedal *p, const struct wv_rig *r, struct wv_w *w);

int wv_block_json(struct wv_pedal *p, int slot, struct wv_w *w, struct wv_err *e);
int wv_catalog_json(struct wv_pedal *p, int menu, struct wv_w *w, struct wv_err *e);
int wv_presets_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e);
int wv_meters_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e);
int wv_drums_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e);
int wv_settings_json(struct wv_pedal *p, struct wv_w *w, struct wv_err *e);
/* one setting's value from the last settings reply; 0 when it is not there */
int wv_setting(struct wv_pedal *p, int id, float *value, struct wv_err *e);
/* {name: value, "eq": {parameter: value}}; all settings afterwards. usb_mode is refused. */
int wv_set_settings(struct wv_pedal *p, const struct wv_jv *changes, struct wv_w *w, struct wv_err *e);

int wv_load(struct wv_pedal *p, int index, struct wv_err *e);
int wv_move(struct wv_pedal *p, int src, int dst, int copy, struct wv_err *e);
int wv_drum_play(struct wv_pedal *p, long place, int on, struct wv_err *e);        /* place -1: the bank's */
/* a live edit; *result as the pedal gives it; w (may be NULL) gets {result, gen[, param]} */
int wv_edit(struct wv_pedal *p, int op, int a, int b, int c, float value, const char *text, int *result,
            struct wv_w *w, struct wv_err *e);
/* hold these footswitches (bits of protocol.BUTTONS); the pedal lets go by itself after 2 s */
int wv_controls(struct wv_pedal *p, uint32_t buttons, struct wv_err *e);
