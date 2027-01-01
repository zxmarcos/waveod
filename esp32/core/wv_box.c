#include "wv_box.h"
#include "wv_text.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void wv_box_init(struct wv_box *b, const struct wv_port *port, const struct wv_store *store)
{
    memset(b, 0, sizeof *b);
    b->pedal.port = *port;
    b->store = *store;
}

void wv_box_lost(struct wv_box *b)
{
    b->phase = WV_SEARCHING;
    b->protocol = 0;
    b->version[0] = 0;
}

void wv_box_connect(struct wv_box *b)
{
    struct wv_info info;
    struct wv_err e = { 0 };
    b->attempts++;
    if (wv_info(&b->pedal, &info, &e)) {
        wv_box_lost(b);
        b->phase = WV_SILENT;
        return;
    }
    b->protocol = info.protocol;
    memcpy(b->version, info.version, sizeof b->version);
    b->phase = info.protocol < WV_NEEDS ? WV_OLD : WV_CONNECTED;
    if (b->phase == WV_CONNECTED)
        b->connections++;
}

/* ---------------------------------------------------------------- who may call what */

static const struct op {
    const char *name;
    uint8_t edit;                   /* edit level only */
    uint8_t min, max;               /* arguments */
} ops[] = {
    { "status", 0, 0, 0 }, { "retry", 0, 0, 0 }, { "progress", 0, 0, 0 }, { "meters", 0, 0, 0 },
    { "rig", 0, 0, 0 }, { "block", 0, 1, 1 }, { "catalog", 0, 1, 1 }, { "presets", 0, 0, 0 },
    { "load", 0, 1, 1 }, { "edit", 0, 1, 6 }, { "drums", 0, 0, 0 }, { "drum_play", 0, 1, 2 },
    { "settings", 0, 0, 0 }, { "live_state", 0, 0, 0 }, { "layouts", 0, 0, 0 }, { "layout_save", 0, 1, 1 },
    { "layout_delete", 0, 1, 1 }, { "run_action", 0, 1, 1 },
    { "set_settings", 1, 1, 1 }, { "move", 1, 2, 2 }, { "copy", 1, 2, 2 },
};
#define OPS_N   (sizeof ops / sizeof ops[0])

static const struct op *find(const char *name)
{
    for (unsigned i = 0; i < OPS_N; i++)
        if (!strcmp(ops[i].name, name))
            return &ops[i];
    return NULL;
}

int wv_allowed(const char *level, const char *name, const struct wv_jv *args)
{
    const struct op *o = find(name);
    int edit = !strcmp(level, "edit");
    if (!o || (!edit && strcmp(level, "play")) || (o->edit && !edit))
        return 0;
    if (!strcmp(name, "edit")) {
        long op;
        return wv_jint(wv_jat(args, 0), 0, WV_EDIT_OPS - 1, &op) && (op != WV_EDIT_SAVE || edit);
    }
    return 1;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

void wv_operations(const char *level, struct wv_w *w)
{
    const char *names[OPS_N];
    unsigned n = 0;
    for (unsigned i = 0; i < OPS_N; i++)
        if (!ops[i].edit || !strcmp(level, "edit"))
            names[n++] = ops[i].name;
    qsort(names, n, sizeof names[0], by_name);
    wv_w_open(w, '[');
    for (unsigned i = 0; i < n; i++)
        wv_w_str(w, names[i]);
    wv_w_close(w, ']');
}

int wv_moves(const char *name)
{
    return !strcmp(name, "load") || !strcmp(name, "edit") || !strcmp(name, "run_action") ||
           !strcmp(name, "move") || !strcmp(name, "copy") || !strcmp(name, "drum_play");
}

int wv_restyles(const char *name)
{
    return !strcmp(name, "layout_save") || !strcmp(name, "layout_delete");
}

/* ---------------------------------------------------------------- the operations */

static void phase_fields(struct wv_box *b, struct wv_w *w)
{
    static const char *const names[] = { "searching", "silent", "old", "connected" };
    static const char *const keys[] = { "py.link_none", "py.link_silent", "py.link_old", "" };
    char message[256] = "";
    if (b->phase == WV_OLD) {
        char have[12], need[12], half[256];
        snprintf(have, sizeof have, "%u", b->protocol);
        snprintf(need, sizeof need, "%u", WV_NEEDS);
        wv_text("py.link_old", "have", have, half, sizeof half);
        char *at = strstr(half, "{need}");
        if (at) {
            *at = 0;
            snprintf(message, sizeof message, "%.200s%s%.40s", half, need, at + 6);
        } else {
            memcpy(message, half, sizeof message);
        }
    } else if (b->phase != WV_CONNECTED) {
        wv_text(keys[b->phase], NULL, NULL, message, sizeof message);
    }
    wv_w_key(w, "phase");
    wv_w_str(w, names[b->phase]);
    wv_w_key(w, "message");
    wv_w_str(w, message);
    wv_w_key(w, "code");
    wv_w_str(w, keys[b->phase]);
    wv_w_key(w, "version");
    wv_w_str(w, b->version);
    wv_w_key(w, "protocol");
    wv_w_int(w, b->protocol);
}

void wv_live_state(struct wv_box *b, struct wv_w *w)
{
    static struct wv_rig rig;                   /* one task: too large for its stack */
    struct wv_err e = { 0 };
    int have = b->phase == WV_CONNECTED;
    if (have && wv_rig(&b->pedal, &rig, &e)) {
        if (e.silent)
            wv_box_lost(b);
        have = 0;
    }
    wv_w_open(w, '{');
    wv_w_key(w, "pedal");
    wv_w_open(w, '{');
    phase_fields(b, w);
    wv_w_close(w, '}');
    if (have) {
        char label[8] = "";
        if (rig.index >= 0 && rig.index < 240)
            snprintf(label, sizeof label, "%02d%c", rig.index / 4 + 1, "ABCD"[rig.index % 4]);
        wv_w_key(w, "preset");
        wv_w_open(w, '{');
        WJ_KV(w, int, "index", rig.index);
        WJ_KV(w, str, "label", label);
        WJ_KV(w, str, "name", rig.name);
        WJ_KV(w, bool, "modified", rig.dirty);
        wv_w_close(w, '}');
        WJ_KV(w, int, "volume", rig.volume);
        WJ_KV(w, int, "bpm", rig.has_bpm ? rig.bpm : rig.tempo);
        wv_w_key(w, "scene");
        wv_w_open(w, '{');
        WJ_KV(w, int, "active", rig.scene);
        wv_w_key(w, "names");
        wv_w_open(w, '[');
        for (int i = 0; i < 4; i++)
            wv_w_str(w, rig.scenes[i]);
        wv_w_close(w, ']');
        wv_w_close(w, '}');
        wv_w_key(w, "blocks");
        wv_w_open(w, '[');
        for (int i = 0, position = 0; i < rig.norder; i++)
            for (int k = 0; k < rig.nblocks; k++) {
                const struct wv_block *x = &rig.blocks[k];
                if (x->slot != rig.order[i])
                    continue;
                wv_w_open(w, '{');
                WJ_KV(w, int, "slot", x->slot);
                WJ_KV(w, int, "position", ++position);
                WJ_KV(w, str, "name", x->name);
                WJ_KV(w, str, "type", x->type);
                WJ_KV(w, int, "menu", x->menu);
                WJ_KV(w, bool, "on", x->on);
                wv_w_close(w, '}');
                break;
            }
        wv_w_close(w, ']');
        WJ_KV(w, int, "gen", rig.gen);
        WJ_KV(w, int, "loads", rig.loads);
    }
    wv_w_close(w, '}');
}

static int bad_call(struct wv_err *e)
{
    return wv_fail(e, "py.remote_bad_call");
}

static int pedal_call(struct wv_box *b, const char *name, const struct wv_jv *args, struct wv_w *w,
                      struct wv_err *e)
{
    struct wv_pedal *p = &b->pedal;
    const struct wv_jv *a0 = wv_jat(args, 0), *a1 = wv_jat(args, 1);
    long x = 0, y = 0;
    if (!strcmp(name, "rig")) {
        static struct wv_rig rig;
        if (wv_rig(p, &rig, e))
            return -1;
        wv_rig_json(p, &rig, w);
        return 0;
    }
    if (!strcmp(name, "block"))
        return wv_jint(a0, 0, 255, &x) ? wv_block_json(p, (int)x, w, e) : bad_call(e);
    if (!strcmp(name, "catalog"))
        return wv_jint(a0, -128, 127, &x) ? wv_catalog_json(p, (int)x, w, e) : bad_call(e);
    if (!strcmp(name, "presets"))
        return wv_presets_json(p, w, e);
    if (!strcmp(name, "drums"))
        return wv_drums_json(p, w, e);
    if (!strcmp(name, "settings"))
        return wv_settings_json(p, w, e);
    if (!strcmp(name, "set_settings"))
        return wv_set_settings(p, a0, w, e);
    if (!strcmp(name, "load")) {
        if (!wv_jint(a0, 0, 239, &x))
            return bad_call(e);
        if (wv_load(p, (int)x, e))
            return -1;
        wv_w_null(w);
        return 0;
    }
    if (!strcmp(name, "move") || !strcmp(name, "copy")) {
        if (!wv_jint(a0, 0, 239, &x) || !wv_jint(a1, 0, 239, &y))
            return bad_call(e);
        if (wv_move(p, (int)x, (int)y, name[0] == 'c', e))
            return -1;
        wv_w_null(w);
        return 0;
    }
    if (!strcmp(name, "drum_play")) {
        x = -1;
        if (!a0 || (a0->type != WJ_NULL && !wv_jint(a0, 0, 255, &x)) || (a1 && a1->type != WJ_BOOL))
            return bad_call(e);
        if (wv_drum_play(p, x, !a1 || a1->num != 0, e))
            return -1;
        return wv_drums_json(p, w, e);
    }
    if (!strcmp(name, "edit")) {
        long v[4] = { 0 };
        double value = 0;
        const char *text = NULL;
        const struct wv_jv *a;
        for (int i = 0; i < 4; i++)
            if ((a = wv_jat(args, i)) && !wv_jint(a, -2147483647L, 2147483647L, &v[i]))
                return bad_call(e);
        if ((a = wv_jat(args, 4))) {
            if (a->type != WJ_NUM || a->num > 3e38 || a->num < -3e38)
                return bad_call(e);
            value = a->num;
        }
        if ((a = wv_jat(args, 5)) && a->type != WJ_NULL && !(text = wv_jstr(a)))
            return bad_call(e);
        return wv_edit(p, (int)v[0], (int)v[1], (int)v[2], (int)v[3], (float)value, text, NULL, w, e);
    }
    return bad_call(e);
}

int wv_call(struct wv_box *b, const char *name, const struct wv_jv *args, struct wv_w *w, struct wv_err *e)
{
    const struct op *o = find(name);
    int n = wv_jlen(args);
    if (!o || n < o->min || n > o->max)
        return bad_call(e);
    if (!strcmp(name, "status")) {
        wv_w_open(w, '{');
        phase_fields(b, w);
        WJ_KV(w, str, "transport", "usb");
        WJ_KV(w, str, "name", b->phase == WV_SEARCHING ? "" : "USB MIDI");
        WJ_KV(w, int, "attempts", b->attempts);
        WJ_KV(w, int, "connections", b->connections);
        wv_w_close(w, '}');
    } else if (!strcmp(name, "retry")) {
        if (b->phase != WV_CONNECTED)
            wv_box_connect(b);
        wv_w_null(w);
    } else if (!strcmp(name, "progress")) {
        wv_w_null(w);
    } else if (!strcmp(name, "meters")) {
        struct wv_w m = { 0 };
        if (b->phase == WV_CONNECTED && b->protocol >= 21 && !wv_meters_json(&b->pedal, &m, e))
            wv_w_json(w, m.p);
        else
            wv_w_null(w);
        wv_w_free(&m);
    } else if (!strcmp(name, "live_state")) {
        wv_live_state(b, w);
    } else if (!strcmp(name, "layouts") || !strncmp(name, "layout_", 7) || !strcmp(name, "run_action")) {
        return wv_layouts_call(b, name, wv_jat(args, 0), w, e);
    } else {
        if (b->phase != WV_CONNECTED)
            return wv_fail(e, "py.pedal_disconnected");
        int rc = pedal_call(b, name, args, w, e);
        if (rc && e->silent)
            wv_box_lost(b);                     /* look for it again */
        return rc;
    }
    return 0;
}
