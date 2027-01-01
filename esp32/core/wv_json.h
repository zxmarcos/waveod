/*
 * JSON as the box needs it: a parser for what clients send (untrusted) and a writer for what it answers.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

enum wv_jtype { WJ_NULL, WJ_BOOL, WJ_NUM, WJ_STR, WJ_ARR, WJ_OBJ };

struct wv_jv {
    enum wv_jtype type;
    char *key;                      /* in an object */
    char *str;
    double num;                     /* also a bool's 0 / 1 */
    struct wv_jv *child, *next;
};

#define WJ_DEPTH    16
#define WJ_NODES    4096            /* from a device */
#define WJ_STORED   65536           /* what the box kept itself: 32 full layouts */

/* NULL on anything that is not one well formed value (no NaN, no NUL in a string, valid UTF-8) */
struct wv_jv *wv_jparse(const char *text, size_t n);
/* the same with another limit on the number of values */
struct wv_jv *wv_jparse_max(const char *text, size_t n, int nodes);
void wv_jfree(struct wv_jv *v);
const struct wv_jv *wv_jget(const struct wv_jv *obj, const char *key);
const struct wv_jv *wv_jat(const struct wv_jv *arr, int i);
int wv_jlen(const struct wv_jv *arr);
/* a whole number in lo..hi; 0 otherwise */
int wv_jint(const struct wv_jv *v, long lo, long hi, long *out);
const char *wv_jstr(const struct wv_jv *v);                   /* NULL when not a string */

/* the writer: commas come by themselves. `err` is set when memory runs out. */
struct wv_w {
    char *p;
    size_t n, cap;
    int err, comma;
};

void wv_w_free(struct wv_w *w);
void wv_w_raw(struct wv_w *w, const char *s, size_t n);
void wv_w_open(struct wv_w *w, char c);                       /* '{' or '[' */
void wv_w_close(struct wv_w *w, char c);
void wv_w_key(struct wv_w *w, const char *key);
void wv_w_null(struct wv_w *w);
void wv_w_bool(struct wv_w *w, int v);
void wv_w_int(struct wv_w *w, long long v);
void wv_w_num(struct wv_w *w, double v);                      /* NaN and infinity: null */
void wv_w_str(struct wv_w *w, const char *s);                 /* UTF-8; bad bytes become U+FFFD */
void wv_w_latin1(struct wv_w *w, const uint8_t *s, size_t n);
void wv_w_value(struct wv_w *w, const struct wv_jv *v);
void wv_w_json(struct wv_w *w, const char *json);             /* a value already written */

/* key and value in one */
#define WJ_KV(w, kind, key, v)  (wv_w_key(w, key), wv_w_##kind(w, v))
