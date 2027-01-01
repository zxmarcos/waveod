/*
 * The remote control's layouts and what their buttons do: studio/waveod_studio/api/layouts.py in C.
 */
#include "wv_box.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LAYOUTS 32
#define MAX_BUTTONS 48
#define MAX_TEXT    24
#define PRESS_MS    80
#define LONG_EXTRA_MS 250
#define FILE_NAME   "layouts"

static const char *const defaults[] = { "presets", "stomp", "scenes" };
static const char *const modes[] = { "preset", "stomp", "scenes" };
static const char *const sets[] = { "toggle", "on", "off" };
static const char *const on_off[] = { "on", "off" };
/* protocol.BUTTONS from "A" on: no other may be pressed */
static const char *const switches[] = { "A", "B", "C", "D", "UP", "DOWN", "FS1", "FS2" };
#define SWITCH_BIT  8
static const struct { const char *name; uint8_t cc, value; } looper[] = {
    { "record", 60, 127 }, { "stop", 62, 0 }, { "play", 62, 127 }, { "undo", 63, 127 }, { "erase", 64, 127 },
};
enum { CC_MODE = 31, CC_TAP = 70, CC_TUNER = 58, CC_DRUMS = 93, CC_CTRL = 71 };
static const uint8_t cc_knob[3] = { 16, 18, 20 };

enum type {
    T_PRESET, T_PRESET_STEP, T_SCENE, T_BLOCK, T_FOOTSWITCH, T_MODE, T_TAP, T_TUNER, T_DRUMS, T_LOOPER, T_CTRL,
    T_BPM, T_VOLUME, T_PARAMETER, T_KNOB, T_MIDI_CC, T_MIDI_PC, T_N,
};
static const char *const types[T_N] = {
    "preset", "preset_step", "scene", "block", "footswitch", "mode", "tap", "tuner", "drums", "looper", "ctrl",
    "bpm", "volume", "parameter", "knob", "midi_cc", "midi_pc",
};

struct action {
    enum type type;
    long n;                         /* index, step, scene, ctrl / knob number, program, cc */
    long value, value2, channel, position;
    double fvalue;
    int word;                       /* set, mode, looper command */
    int has_value, has_value2, has_position, is_long;
    int keys[2], nkeys;
    const char *block;
};

static int bad(struct wv_err *e)
{
    return wv_fail(e, "py.action_bad");
}

static int number(const struct wv_jv *a, const char *name, long lo, long hi, long *out)
{
    return wv_jint(wv_jget(a, name), lo, hi, out);
}

static int word(const struct wv_jv *v, const char *const *words, int n)
{
    const char *s = wv_jstr(v);
    for (int i = 0; s && i < n; i++)
        if (!strcmp(words[i], s))
            return i;
    return -1;
}

/* a string of at most MAX_TEXT characters */
static const char *text(const struct wv_jv *v)
{
    const char *s = wv_jstr(v);
    size_t n = 0;
    for (const char *p = s; p && *p; p++)
        n += ((unsigned char)*p & 0xC0) != 0x80;
    return s && n <= MAX_TEXT ? s : NULL;
}

/* the action as it is kept and run; `stored`: a button's, where a slider has no value */
static int parse_action(const struct wv_jv *a, int stored, struct action *o)
{
    memset(o, 0, sizeof *o);
    if (!a || a->type != WJ_OBJ)
        return -1;
    int t = word(wv_jget(a, "type"), types, T_N);
    if (t < 0)
        return -1;
    o->type = (enum type)t;
    switch (o->type) {
    case T_PRESET:
        return number(a, "index", 0, 239, &o->n) ? 0 : -1;
    case T_PRESET_STEP:
        return number(a, "by", -1, 1, &o->n) && o->n ? 0 : -1;
    case T_SCENE:
        return number(a, "n", 0, 3, &o->n) ? 0 : -1;
    case T_BLOCK:
        o->word = wv_jget(a, "set") ? word(wv_jget(a, "set"), sets, 3) : 0;
        if (wv_jget(a, "position")) {
            o->has_position = 1;
            if (!number(a, "position", 1, 12, &o->position))
                return -1;
        } else if (!(o->block = text(wv_jget(a, "block")))) {
            return -1;
        }
        return o->word < 0 ? -1 : 0;
    case T_FOOTSWITCH: {
        const struct wv_jv *keys = wv_jget(a, "keys");
        o->nkeys = keys && keys->type == WJ_ARR ? wv_jlen(keys) : 0;
        if (o->nkeys < 1 || o->nkeys > 2)
            return -1;
        for (int i = 0; i < o->nkeys; i++)
            if ((o->keys[i] = word(wv_jat(keys, i), switches, 8)) < 0)
                return -1;
        const struct wv_jv *l = wv_jget(a, "long");
        o->is_long = l && l->type == WJ_BOOL && l->num != 0;
        return o->nkeys == 2 && o->keys[0] == o->keys[1] ? -1 : 0;
    }
    case T_MODE:
        o->word = word(wv_jget(a, "mode"), modes, 3);
        return o->word < 0 ? -1 : 0;
    case T_TAP:
        return 0;
    case T_TUNER:
    case T_DRUMS:
        o->word = word(wv_jget(a, "set"), on_off, 2);
        return o->word < 0 ? -1 : 0;
    case T_LOOPER: {
        const char *c = wv_jstr(wv_jget(a, "cmd"));
        for (o->word = 0; o->word < 5; o->word++)
            if (c && !strcmp(looper[o->word].name, c))
                return 0;
        return -1;
    }
    case T_CTRL:
        return number(a, "n", 1, 4, &o->n) ? 0 : -1;
    case T_BPM:
    case T_VOLUME:
    case T_PARAMETER:
    case T_KNOB:
        if (o->type == T_PARAMETER && (!(o->block = text(wv_jget(a, "block"))) || !number(a, "k", 0, 63, &o->n)))
            return -1;
        if (o->type == T_KNOB && !number(a, "n", 1, 3, &o->n))
            return -1;
        if (stored && !wv_jget(a, "value"))
            return 0;
        o->has_value = 1;
        if (o->type == T_PARAMETER) {
            const struct wv_jv *v = wv_jget(a, "value");
            if (!v || v->type != WJ_NUM || v->num > 1e9 || v->num < -1e9)
                return -1;
            o->fvalue = v->num;
            return 0;
        }
        return number(a, "value", o->type == T_BPM ? 40 : 0, o->type == T_BPM ? 300 : 100, &o->value) ? 0 : -1;
    case T_MIDI_CC:
    case T_MIDI_PC:
        if (o->type == T_MIDI_CC) {
            if (!number(a, "cc", 1, 119, &o->n) || !number(a, "value", 0, 127, &o->value))
                return -1;
            const struct wv_jv *v2 = wv_jget(a, "value2");
            if (v2 && v2->type != WJ_NULL) {
                o->has_value2 = 1;
                if (!number(a, "value2", 0, 127, &o->value2))
                    return -1;
            }
        } else if (!number(a, "program", 0, 127, &o->n)) {
            return -1;
        }
        const struct wv_jv *ch = wv_jget(a, "channel");
        return ch && ch->type != WJ_NULL && !number(a, "channel", 1, 16, &o->channel) ? -1 : 0;
    default:
        return -1;
    }
}

static void write_action(struct wv_w *w, const struct action *a)
{
    wv_w_open(w, '{');
    WJ_KV(w, str, "type", types[a->type]);
    switch (a->type) {
    case T_PRESET:      WJ_KV(w, int, "index", a->n); break;
    case T_PRESET_STEP: WJ_KV(w, int, "by", a->n); break;
    case T_SCENE:
    case T_CTRL:        WJ_KV(w, int, "n", a->n); break;
    case T_BLOCK:
        WJ_KV(w, str, "set", sets[a->word]);
        if (a->has_position)
            WJ_KV(w, int, "position", a->position);
        else
            WJ_KV(w, str, "block", a->block);
        break;
    case T_FOOTSWITCH:
        wv_w_key(w, "keys");
        wv_w_open(w, '[');
        for (int i = 0; i < a->nkeys; i++)
            wv_w_str(w, switches[a->keys[i]]);
        wv_w_close(w, ']');
        WJ_KV(w, bool, "long", a->is_long);
        break;
    case T_MODE:        WJ_KV(w, str, "mode", modes[a->word]); break;
    case T_TUNER:
    case T_DRUMS:       WJ_KV(w, str, "set", on_off[a->word]); break;
    case T_LOOPER:      WJ_KV(w, str, "cmd", looper[a->word].name); break;
    case T_BPM:
    case T_VOLUME:
    case T_PARAMETER:
    case T_KNOB:
        if (a->type == T_PARAMETER) {
            WJ_KV(w, str, "block", a->block);
            WJ_KV(w, int, "k", a->n);
        } else if (a->type == T_KNOB) {
            WJ_KV(w, int, "n", a->n);
        }
        if (a->has_value) {
            if (a->type == T_PARAMETER)
                WJ_KV(w, num, "value", a->fvalue);
            else
                WJ_KV(w, int, "value", a->value);
        }
        break;
    case T_MIDI_CC:
    case T_MIDI_PC:
        if (a->type == T_MIDI_CC) {
            WJ_KV(w, int, "cc", a->n);
            WJ_KV(w, int, "value", a->value);
            if (a->has_value2)
                WJ_KV(w, int, "value2", a->value2);
        } else {
            WJ_KV(w, int, "program", a->n);
        }
        if (a->channel)
            WJ_KV(w, int, "channel", a->channel);
        break;
    default:
        break;
    }
    wv_w_close(w, '}');
}

/* ---------------------------------------------------------------- layouts */

static int id_ok(const char *s)
{
    size_t n = 0;
    for (; s && s[n]; n++) {
        char c = s[n];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return 0;
    }
    return n >= 1 && n <= 32;
}

static int is_default(const char *id)
{
    for (int i = 0; i < 3; i++)
        if (!strcmp(defaults[i], id))
            return 1;
    return 0;
}

/* Python's idea of false: what `x or {}` replaces */
static int empty(const struct wv_jv *v)
{
    return !v || v->type == WJ_NULL || ((v->type == WJ_BOOL || v->type == WJ_NUM) && v->num == 0) ||
           (v->type == WJ_STR && !*v->str) || ((v->type == WJ_ARR || v->type == WJ_OBJ) && !v->child);
}

static int optional(const struct wv_jv *d, const char *key, long lo, long hi, long fallback, long *out)
{
    const struct wv_jv *v = wv_jget(d, key);
    *out = fallback;
    return !v || wv_jint(v, lo, hi, out);
}

static int check_style(const struct wv_jv *v, struct wv_w *w)
{
    long n;
    if (v->type != WJ_OBJ)
        return -1;
    wv_w_open(w, '{');
    if (wv_jget(v, "label")) {
        const char *s = text(wv_jget(v, "label"));
        if (!s)
            return -1;
        WJ_KV(w, str, "label", s);
    }
    if (wv_jget(v, "colour")) {
        if (!number(v, "colour", 0, 7, &n))
            return -1;
        WJ_KV(w, int, "colour", n);
    }
    if (wv_jget(v, "order")) {
        if (!number(v, "order", 0, 255, &n))
            return -1;
        WJ_KV(w, int, "order", n);
    }
    const struct wv_jv *h = wv_jget(v, "hidden");
    if (h)
        WJ_KV(w, bool, "hidden", h->type == WJ_BOOL && h->num != 0);
    wv_w_close(w, '}');
    return 0;
}

static int check_options(const struct wv_jv *o, const char *kind, struct wv_w *w)
{
    long n;
    wv_w_open(w, '{');
    const struct wv_jv *s = wv_jget(o, "setlist");
    if (!strcmp(kind, "presets") && s && s->type != WJ_NULL) {
        if (s->type != WJ_ARR || wv_jlen(s) > 240)
            return -1;
        wv_w_key(w, "setlist");
        wv_w_open(w, '[');
        for (const struct wv_jv *c = s->child; c; c = c->next) {
            if (!wv_jint(c, 0, 239, &n))
                return -1;
            wv_w_int(w, n);
        }
        wv_w_close(w, ']');
    }
    if (!strcmp(kind, "stomp")) {
        const struct wv_jv *h = wv_jget(o, "hidden"), *ctrl = wv_jget(o, "ctrl");
        if (!empty(h)) {
            if (h->type != WJ_ARR || wv_jlen(h) > MAX_BUTTONS)
                return -1;
            wv_w_key(w, "hidden");
            wv_w_open(w, '[');
            for (const struct wv_jv *c = h->child; c; c = c->next) {
                const char *t = text(c);
                if (!t)
                    return -1;
                wv_w_str(w, t);
            }
            wv_w_close(w, ']');
        }
        if (ctrl && ctrl->type == WJ_BOOL && ctrl->num != 0)
            WJ_KV(w, bool, "ctrl", 1);
    }
    const struct wv_jv *style = wv_jget(o, "style");
    if (strcmp(kind, "custom") && !empty(style)) {
        if (style->type != WJ_OBJ || wv_jlen(style) > 64)
            return -1;
        wv_w_key(w, "style");
        wv_w_open(w, '{');
        for (const struct wv_jv *c = style->child; c; c = c->next) {
            size_t chars = 0;
            for (const char *k = c->key; *k; k++)
                chars += ((unsigned char)*k & 0xC0) != 0x80;
            if (chars > MAX_TEXT)
                return -1;
            wv_w_key(w, c->key);
            if (check_style(c, w))
                return -1;
        }
        wv_w_close(w, '}');
    }
    wv_w_close(w, '}');
    return 0;
}

/* the layout as it is kept, written to w; -1 for anything else */
static int check_layout(const struct wv_jv *d, struct wv_w *w)
{
    const char *id = wv_jstr(wv_jget(d, "id"));
    if (!d || d->type != WJ_OBJ || !id_ok(id))
        return -1;
    const char *kind = is_default(id) ? id : "custom";
    const struct wv_jv *k = wv_jget(d, "kind"), *o = wv_jget(d, "options"), *buttons = wv_jget(d, "buttons");
    if (k && (!wv_jstr(k) || strcmp(wv_jstr(k), kind)))
        return -1;
    if (!empty(o) && o->type != WJ_OBJ)
        return -1;
    const char *name = wv_jget(d, "name") ? text(wv_jget(d, "name")) : "";
    long columns;
    if (!name || !optional(d, "columns", 1, 8, 2, &columns))
        return -1;
    wv_w_open(w, '{');
    WJ_KV(w, str, "id", id);
    WJ_KV(w, str, "kind", kind);
    WJ_KV(w, str, "name", name);
    WJ_KV(w, int, "columns", columns);
    wv_w_key(w, "options");
    if (check_options(empty(o) ? NULL : o, kind, w))
        return -1;
    wv_w_key(w, "buttons");
    wv_w_open(w, '[');
    if (!empty(buttons)) {
        if (buttons->type != WJ_ARR || wv_jlen(buttons) > MAX_BUTTONS)
            return -1;
        for (const struct wv_jv *b = buttons->child; b; b = b->next) {
            const char *bid = wv_jstr(wv_jget(b, "id"));
            if (!id_ok(bid))
                return -1;
            for (const struct wv_jv *x = buttons->child; x != b; x = x->next)
                if (!strcmp(wv_jstr(wv_jget(x, "id")), bid))
                    return -1;
            const char *label = wv_jget(b, "label") ? text(wv_jget(b, "label")) : "";
            long colour;
            struct action a;
            if (!label || !optional(b, "colour", 0, 7, 0, &colour) || parse_action(wv_jget(b, "action"), 1, &a))
                return -1;
            wv_w_open(w, '{');
            WJ_KV(w, str, "id", bid);
            WJ_KV(w, str, "label", label);
            WJ_KV(w, int, "colour", colour);
            wv_w_key(w, "action");
            write_action(w, &a);
            wv_w_close(w, '}');
        }
    }
    wv_w_close(w, ']');
    wv_w_close(w, '}');
    return 0;
}

/* the kept layouts: an array of checked layouts, parsed; damaged entries are left out. NULL when what is kept cannot
   be read at all (it must then not be written over) */
static struct wv_jv *kept(struct wv_box *b)
{
    char *data = b->store.load(b->store.ctx, FILE_NAME);
    struct wv_jv *all = data ? wv_jparse_max(data, strlen(data), WJ_STORED) : NULL;
    int unread = data && !all;
    free(data);
    if (unread)
        return NULL;
    struct wv_w w = { 0 };
    wv_w_open(&w, '[');
    const struct wv_jv *rows = wv_jget(all, "layouts");
    for (const struct wv_jv *d = rows && rows->type == WJ_ARR ? rows->child : NULL; d; d = d->next) {
        struct wv_w one = { 0 };
        if (!check_layout(d, &one) && !one.err)
            wv_w_json(&w, one.p);
        wv_w_free(&one);
    }
    wv_w_close(&w, ']');
    wv_jfree(all);
    struct wv_jv *out = w.err ? NULL : wv_jparse_max(w.p, w.n, WJ_STORED);
    wv_w_free(&w);
    return out;
}

static const struct wv_jv *by_id(const struct wv_jv *rows, const char *id)
{
    const struct wv_jv *found = NULL;
    for (const struct wv_jv *d = rows ? rows->child : NULL; d; d = d->next)
        if (!strcmp(wv_jstr(wv_jget(d, "id")), id))
            found = d;
    return found;
}

/* the kept rows with the one named `id` replaced by `with` (NULL: taken out; a new one goes last) */
static int keep(struct wv_box *b, const struct wv_jv *rows, const char *id, const char *with, struct wv_err *e)
{
    struct wv_w w = { 0 };
    int done = 0;
    wv_w_open(&w, '{');
    WJ_KV(&w, int, "version", 1);
    wv_w_key(&w, "layouts");
    wv_w_open(&w, '[');
    for (const struct wv_jv *d = rows ? rows->child : NULL; d; d = d->next) {
        if (strcmp(wv_jstr(wv_jget(d, "id")), id)) {
            wv_w_value(&w, d);
        } else if (with && !done) {
            wv_w_json(&w, with);
            done = 1;
        }
    }
    if (with && !done)
        wv_w_json(&w, with);
    wv_w_close(&w, ']');
    wv_w_close(&w, '}');
    int rc = w.err || b->store.save(b->store.ctx, FILE_NAME, w.p) ? wv_fail(e, "py.err_full") : 0;
    wv_w_free(&w);
    return rc;
}

static void list(struct wv_box *b, struct wv_w *w)
{
    struct wv_jv *rows = kept(b);
    wv_w_open(w, '{');
    wv_w_key(w, "layouts");
    wv_w_open(w, '[');
    for (int i = 0; i < 3; i++) {
        const struct wv_jv *d = by_id(rows, defaults[i]);
        if (d) {
            wv_w_value(w, d);
            continue;
        }
        wv_w_open(w, '{');
        WJ_KV(w, str, "id", defaults[i]);
        WJ_KV(w, str, "kind", defaults[i]);
        WJ_KV(w, str, "name", "");
        WJ_KV(w, int, "columns", 2);
        wv_w_key(w, "options");
        wv_w_json(w, "{}");
        wv_w_key(w, "buttons");
        wv_w_json(w, "[]");
        wv_w_close(w, '}');
    }
    for (const struct wv_jv *d = rows ? rows->child : NULL; d; d = d->next)
        if (!is_default(wv_jstr(wv_jget(d, "id"))))
            wv_w_value(w, d);
    wv_w_close(w, ']');
    wv_w_close(w, '}');
    wv_jfree(rows);
}

static int save(struct wv_box *b, const struct wv_jv *layout, struct wv_w *w, struct wv_err *e)
{
    struct wv_w one = { 0 };
    if (check_layout(layout, &one) || one.err) {
        wv_w_free(&one);
        return bad(e);
    }
    const char *id = wv_jstr(wv_jget(layout, "id"));
    struct wv_jv *rows = kept(b);
    int own = 0, rc;
    if (!rows) {
        wv_w_free(&one);
        return wv_fail(e, "py.err_full");
    }
    for (const struct wv_jv *d = rows->child; d; d = d->next)
        own += !is_default(wv_jstr(wv_jget(d, "id")));
    if (!by_id(rows, id) && !is_default(id) && own >= MAX_LAYOUTS - 3)
        rc = wv_fail_n(e, "py.layouts_full", "n", MAX_LAYOUTS);
    else
        rc = keep(b, rows, id, one.p, e);
    if (!rc)
        wv_w_json(w, one.p);
    wv_jfree(rows);
    wv_w_free(&one);
    return rc;
}

/* ---------------------------------------------------------------- what a button does */

static int done(int result, struct wv_err *e)
{
    return result < 0 ? wv_fail(e, "py.action_refused") : 0;
}

static int edit(struct wv_box *b, int op, int a, int bb, float value, struct wv_err *e)
{
    int result = 0;
    if (wv_edit(&b->pedal, op, a, bb, 0, value, NULL, &result, NULL, e))
        return -1;
    return done(result, e);
}

static int block_action(struct wv_box *b, const struct action *a, struct wv_err *e)
{
    static struct wv_rig rig;
    if (wv_rig(&b->pedal, &rig, e))
        return -1;
    const struct wv_block *found = NULL;
    int position = 0;
    for (int i = 0; i < rig.norder && !found; i++)
        for (int k = 0; k < rig.nblocks; k++) {
            const struct wv_block *x = &rig.blocks[k];
            if (x->slot != rig.order[i])
                continue;
            position++;
            if (a->has_position ? position == a->position : !strcmp(x->type, a->block))
                found = x;
            break;
        }
    if (!found)
        return wv_fail(e, "py.action_no_block");
    if (a->type == T_PARAMETER)
        return edit(b, WV_EDIT_PARAM, found->slot, (int)a->n, (float)a->fvalue, e);
    int on = a->word == 0 ? !found->on : a->word == 1;
    return edit(b, WV_EDIT_ON, found->slot, on, 0, e);
}

/* the footswitches as a foot would: held a moment, or long enough for the pedal's long press */
static int press(struct wv_box *b, const struct action *a, struct wv_err *e)
{
    struct wv_port *port = &b->pedal.port;
    uint32_t mask = 0, hold = PRESS_MS;
    for (int i = 0; i < a->nkeys; i++)
        mask |= 1u << (SWITCH_BIT + a->keys[i]);
    if (a->is_long) {
        float tenths = 7;
        struct wv_err ignored = { 0 };
        if (wv_setting(&b->pedal, 58 /* fs_hold */, &tenths, &ignored) || tenths <= 0 || tenths > 100)
            tenths = 7;
        hold = (uint32_t)(tenths * 100) + LONG_EXTRA_MS;
    }
    int rc = wv_controls(&b->pedal, mask, e);
    while (!rc && hold) {
        uint32_t step = hold < 1000 ? hold : 1000;
        port->sleep_ms(port->ctx, step);
        hold -= step;
        if (hold)
            rc = wv_controls(&b->pedal, mask, e);   /* the pedal lets go by itself after 2 s */
    }
    struct wv_err release = { 0 };
    int lifted = wv_controls(&b->pedal, 0, &release);
    port->sleep_ms(port->ctx, PRESS_MS);            /* seen as released before the next press */
    if (!rc && lifted) {
        *e = release;
        rc = -1;
    }
    return rc;
}

static int send_midi(struct wv_box *b, const uint8_t *msg, size_t n, struct wv_err *e)
{
    if (b->pedal.port.send(b->pedal.port.ctx, msg, n)) {
        wv_fail(e, "py.pedal_gone");
        e->silent = 1;
        return -1;
    }
    return 0;
}

static int midi_action(struct wv_box *b, const struct action *a, struct wv_err *e)
{
    float source = 1, usb = 1;
    struct wv_err ignored = { 0 };
    if (wv_setting(&b->pedal, 10 /* midi_source */, &source, e) && e->silent)
        return -1;
    if (source == 0)
        return wv_fail(e, "py.midi_not_usb");       /* TRS jack only */
    wv_setting(&b->pedal, 12 /* midi_usb */, &usb, &ignored);
    int channel = a->channel ? (int)a->channel : usb >= 1 && usb <= 16 ? (int)usb : 1;
    uint8_t msg[3] = { (uint8_t)(0xB0 | (channel - 1)), 0, 127 };
    switch (a->type) {
    case T_MIDI_PC:
        msg[0] = (uint8_t)(0xC0 | (channel - 1));
        msg[1] = (uint8_t)a->n;
        return send_midi(b, msg, 2, e);
    case T_MIDI_CC:
        msg[1] = (uint8_t)a->n;
        msg[2] = (uint8_t)a->value;
        if (a->has_value2) {                        /* two values take turns */
            char key[16] = { 0 };
            snprintf(key, sizeof key, "%d,%ld,%ld,%ld", channel, a->n, a->value, a->value2);
            int i = 0;
            while (i < b->midi_next_n && strcmp(b->midi_next[i], key))
                i++;
            if (i < b->midi_next_n) {               /* listed: the second is next */
                msg[2] = (uint8_t)a->value2;
                memcpy(b->midi_next[i], b->midi_next[--b->midi_next_n], sizeof key);
            } else {
                if (b->midi_next_n == 16)
                    b->midi_next_n = 0;
                memcpy(b->midi_next[b->midi_next_n++], key, sizeof key);
            }
        }
        break;
    case T_MODE:   msg[1] = CC_MODE; msg[2] = (uint8_t)a->word; break;
    case T_TAP:    msg[1] = CC_TAP; break;
    case T_TUNER:  msg[1] = CC_TUNER; msg[2] = a->word == 0 ? 127 : 0; break;
    case T_DRUMS:  msg[1] = CC_DRUMS; msg[2] = a->word == 0 ? 127 : 0; break;
    case T_LOOPER: msg[1] = looper[a->word].cc; msg[2] = looper[a->word].value; break;
    case T_CTRL:   msg[1] = (uint8_t)(CC_CTRL + a->n - 1); break;
    default:       msg[1] = cc_knob[a->n - 1]; msg[2] = (uint8_t)a->value; break;
    }
    return send_midi(b, msg, 3, e);
}

static int run_action(struct wv_box *b, const struct wv_jv *action, struct wv_err *e)
{
    struct action a;
    if (parse_action(action, 0, &a))
        return bad(e);
    if (b->phase != WV_CONNECTED)
        return wv_fail(e, "py.pedal_disconnected");
    switch (a.type) {
    case T_PRESET:
        return wv_load(&b->pedal, (int)a.n, e);
    case T_PRESET_STEP: {
        static struct wv_rig rig;
        if (wv_rig(&b->pedal, &rig, e))
            return -1;
        return wv_load(&b->pedal, (int)((rig.index + a.n + 240) % 240), e);
    }
    case T_SCENE:     return edit(b, WV_EDIT_SCENE_PICK, (int)a.n, 0, 0, e);
    case T_VOLUME:    return edit(b, WV_EDIT_VOLUME, (int)a.value, 0, 0, e);
    case T_BPM:       return edit(b, WV_EDIT_BPM, (int)a.value, 0, 0, e);
    case T_BLOCK:
    case T_PARAMETER: return block_action(b, &a, e);
    case T_FOOTSWITCH:return press(b, &a, e);
    default:          return midi_action(b, &a, e);
    }
}

int wv_layouts_call(struct wv_box *b, const char *name, const struct wv_jv *arg, struct wv_w *w,
                    struct wv_err *e)
{
    if (!strcmp(name, "layouts")) {
        list(b, w);
        return 0;
    }
    if (!strcmp(name, "layout_save"))
        return save(b, arg, w, e);
    if (!strcmp(name, "layout_delete")) {
        const char *id = wv_jstr(arg);
        struct wv_jv *rows = kept(b);
        int rc = id && by_id(rows, id) ? keep(b, rows, id, NULL, e) : 0;
        wv_jfree(rows);
        wv_w_null(w);
        return rc;
    }
    if (run_action(b, arg, e)) {
        if (e->silent)
            wv_box_lost(b);
        return -1;
    }
    wv_w_null(w);
    return 0;
}
