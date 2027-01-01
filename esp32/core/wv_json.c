#include "wv_json.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the length of the UTF-8 sequence at s (n bytes left), 0 when it is not one */
static size_t utf8_len(const uint8_t *s, size_t n)
{
    if (s[0] < 0x80)
        return 1;
    size_t len = s[0] >= 0xF0 ? 4 : s[0] >= 0xE0 ? 3 : 2;
    if (s[0] < 0xC2 || s[0] > 0xF4 || len > n)
        return 0;
    for (size_t i = 1; i < len; i++)
        if ((s[i] & 0xC0) != 0x80)
            return 0;
    if ((s[0] == 0xE0 && s[1] < 0xA0) || (s[0] == 0xED && s[1] > 0x9F) || (s[0] == 0xF0 && s[1] < 0x90) ||
        (s[0] == 0xF4 && s[1] > 0x8F))
        return 0;
    return len;
}

/* ---------------------------------------------------------------- parser */

struct parse {
    const char *p, *end;
    int nodes, max;
};

static void space(struct parse *s)
{
    while (s->p < s->end && (*s->p == ' ' || *s->p == '\t' || *s->p == '\r' || *s->p == '\n'))
        s->p++;
}

static int hex4(struct parse *s, unsigned *out)
{
    if (s->end - s->p < 4)
        return 0;
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = *s->p++;
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0)
            return 0;
        v = v * 16 + (unsigned)d;
    }
    *out = v;
    return 1;
}

static char *string(struct parse *s)
{
    if (s->p >= s->end || *s->p != '"')
        return NULL;
    s->p++;
    const char *q = s->p;
    while (q < s->end && *q != '"')
        q += *q == '\\' ? 2 : 1;
    if (q >= s->end)
        return NULL;
    char *out = malloc((size_t)(q - s->p) + 1), *o = out;      /* unescaping never makes it longer */
    if (!out)
        return NULL;
    while (s->p < q) {
        unsigned char c = (unsigned char)*s->p;
        if (c < 0x20)
            goto bad;
        if (c != '\\') {
            size_t n = utf8_len((const uint8_t *)s->p, (size_t)(q - s->p));
            if (!n)
                goto bad;
            memcpy(o, s->p, n);
            o += n;
            s->p += n;
            continue;
        }
        s->p++;
        char e = *s->p++;
        const char *from = "\"\\/bfnrt", *to = "\"\\/\b\f\n\r\t", *at = e ? strchr(from, e) : NULL;
        if (at) {
            *o++ = to[at - from];
            continue;
        }
        unsigned u, low;
        if (e != 'u' || !hex4(s, &u) || !u || (u >= 0xDC00 && u <= 0xDFFF))
            goto bad;
        if (u >= 0xD800 && u <= 0xDBFF) {
            if (s->end - s->p < 2 || s->p[0] != '\\' || s->p[1] != 'u')
                goto bad;
            s->p += 2;
            if (!hex4(s, &low) || low < 0xDC00 || low > 0xDFFF)
                goto bad;
            u = 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
        }
        if (u < 0x80) {
            *o++ = (char)u;
        } else if (u < 0x800) {
            *o++ = (char)(0xC0 | u >> 6);
            *o++ = (char)(0x80 | (u & 0x3F));
        } else if (u < 0x10000) {
            *o++ = (char)(0xE0 | u >> 12);
            *o++ = (char)(0x80 | (u >> 6 & 0x3F));
            *o++ = (char)(0x80 | (u & 0x3F));
        } else {
            *o++ = (char)(0xF0 | u >> 18);
            *o++ = (char)(0x80 | (u >> 12 & 0x3F));
            *o++ = (char)(0x80 | (u >> 6 & 0x3F));
            *o++ = (char)(0x80 | (u & 0x3F));
        }
    }
    s->p = q + 1;
    *o = 0;
    return out;
bad:
    free(out);
    return NULL;
}

static int digits(struct parse *s)
{
    const char *a = s->p;
    while (s->p < s->end && *s->p >= '0' && *s->p <= '9')
        s->p++;
    return s->p > a;
}

static int number(struct parse *s, double *out)
{
    const char *a = s->p;
    if (s->p < s->end && *s->p == '-')
        s->p++;
    if (s->p < s->end && *s->p == '0')
        s->p++;
    else if (!digits(s))
        return 0;
    if (s->p < s->end && *s->p == '.') {
        s->p++;
        if (!digits(s))
            return 0;
    }
    if (s->p < s->end && (*s->p == 'e' || *s->p == 'E')) {
        s->p++;
        if (s->p < s->end && (*s->p == '+' || *s->p == '-'))
            s->p++;
        if (!digits(s))
            return 0;
    }
    char tmp[40];
    size_t n = (size_t)(s->p - a);
    if (n >= sizeof tmp)
        return 0;
    memcpy(tmp, a, n);
    tmp[n] = 0;
    *out = strtod(tmp, NULL);
    return isfinite(*out);
}

static struct wv_jv *value(struct parse *s, int depth)
{
    space(s);
    if (s->p >= s->end || depth > WJ_DEPTH || ++s->nodes > s->max)
        return NULL;
    struct wv_jv *v = calloc(1, sizeof *v);
    if (!v)
        return NULL;
    char c = *s->p;
    size_t left = (size_t)(s->end - s->p);
    if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        struct wv_jv **tail = &v->child;
        v->type = c == '{' ? WJ_OBJ : WJ_ARR;
        s->p++;
        space(s);
        if (s->p < s->end && *s->p == close) {
            s->p++;
            return v;
        }
        for (;;) {
            char *key = NULL;
            if (c == '{') {
                space(s);
                key = string(s);
                space(s);
                if (!key || s->p >= s->end || *s->p++ != ':') {
                    free(key);
                    goto bad;
                }
            }
            struct wv_jv *item = value(s, depth + 1);
            if (!item) {
                free(key);
                goto bad;
            }
            item->key = key;
            *tail = item;
            tail = &item->next;
            space(s);
            if (s->p >= s->end)
                goto bad;
            if (*s->p == close) {
                s->p++;
                return v;
            }
            if (*s->p++ != ',')
                goto bad;
        }
    }
    if (c == '"') {
        v->type = WJ_STR;
        v->str = string(s);
        if (v->str)
            return v;
    } else if (left >= 4 && !memcmp(s->p, "null", 4)) {
        s->p += 4;
        return v;
    } else if ((left >= 4 && !memcmp(s->p, "true", 4)) || (left >= 5 && !memcmp(s->p, "false", 5))) {
        v->type = WJ_BOOL;
        v->num = c == 't';
        s->p += c == 't' ? 4 : 5;
        return v;
    } else if (number(s, &v->num)) {
        v->type = WJ_NUM;
        return v;
    }
bad:
    wv_jfree(v);
    return NULL;
}

struct wv_jv *wv_jparse(const char *text, size_t n)
{
    return wv_jparse_max(text, n, WJ_NODES);
}

struct wv_jv *wv_jparse_max(const char *text, size_t n, int nodes)
{
    struct parse s = { text, text + n, 0, nodes };
    struct wv_jv *v = value(&s, 1);
    space(&s);
    if (v && s.p != s.end) {
        wv_jfree(v);
        return NULL;
    }
    return v;
}

void wv_jfree(struct wv_jv *v)
{
    while (v) {
        struct wv_jv *next = v->next;
        wv_jfree(v->child);
        free(v->key);
        free(v->str);
        free(v);
        v = next;
    }
}

const struct wv_jv *wv_jget(const struct wv_jv *o, const char *key)
{
    const struct wv_jv *found = NULL;
    if (o && o->type == WJ_OBJ)
        for (const struct wv_jv *c = o->child; c; c = c->next)
            if (!strcmp(c->key, key))
                found = c;                      /* the last wins, as in Python */
    return found;
}

const struct wv_jv *wv_jat(const struct wv_jv *a, int i)
{
    const struct wv_jv *c = a && a->type == WJ_ARR && i >= 0 ? a->child : NULL;
    while (c && i--)
        c = c->next;
    return c;
}

int wv_jlen(const struct wv_jv *a)
{
    int n = 0;
    if (a && (a->type == WJ_ARR || a->type == WJ_OBJ))
        for (const struct wv_jv *c = a->child; c; c = c->next)
            n++;
    return n;
}

int wv_jint(const struct wv_jv *v, long lo, long hi, long *out)
{
    if (!v || v->type != WJ_NUM || v->num != floor(v->num) || v->num < (double)lo || v->num > (double)hi)
        return 0;
    *out = (long)v->num;
    return 1;
}

const char *wv_jstr(const struct wv_jv *v)
{
    return v && v->type == WJ_STR ? v->str : NULL;
}

/* ---------------------------------------------------------------- writer */

void wv_w_free(struct wv_w *w)
{
    free(w->p);
    memset(w, 0, sizeof *w);
}

void wv_w_raw(struct wv_w *w, const char *s, size_t n)
{
    if (w->err)
        return;
    if (w->n + n + 1 > w->cap) {
        size_t cap = w->cap ? w->cap : 256;
        while (cap < w->n + n + 1)
            cap *= 2;
        char *p = realloc(w->p, cap);
        if (!p) {
            w->err = 1;
            return;
        }
        w->p = p;
        w->cap = cap;
    }
    memcpy(w->p + w->n, s, n);
    w->n += n;
    w->p[w->n] = 0;
}

static void item(struct wv_w *w)
{
    if (w->comma)
        wv_w_raw(w, ",", 1);
    w->comma = 1;
}

void wv_w_open(struct wv_w *w, char c)
{
    item(w);
    wv_w_raw(w, &c, 1);
    w->comma = 0;
}

void wv_w_close(struct wv_w *w, char c)
{
    wv_w_raw(w, &c, 1);
    w->comma = 1;
}

static void quoted(struct wv_w *w, const uint8_t *s, size_t n, int latin1)
{
    wv_w_raw(w, "\"", 1);
    for (size_t i = 0; i < n;) {
        uint8_t c = s[i];
        if (c == '"' || c == '\\') {
            char e[2] = { '\\', (char)c };
            wv_w_raw(w, e, 2);
            i++;
        } else if (c < 0x20) {
            char e[8];
            snprintf(e, sizeof e, "\\u%04x", c);
            wv_w_raw(w, e, 6);
            i++;
        } else if (c < 0x80) {
            wv_w_raw(w, (const char *)s + i, 1);
            i++;
        } else if (latin1) {
            char e[2] = { (char)(0xC0 | c >> 6), (char)(0x80 | (c & 0x3F)) };
            wv_w_raw(w, e, 2);
            i++;
        } else {
            size_t len = utf8_len(s + i, n - i);
            wv_w_raw(w, len ? (const char *)s + i : "\xEF\xBF\xBD", len ? len : 3);
            i += len ? len : 1;
        }
    }
    wv_w_raw(w, "\"", 1);
}

void wv_w_key(struct wv_w *w, const char *key)
{
    item(w);
    quoted(w, (const uint8_t *)key, strlen(key), 0);
    wv_w_raw(w, ":", 1);
    w->comma = 0;
}

void wv_w_json(struct wv_w *w, const char *json)
{
    item(w);
    wv_w_raw(w, json, strlen(json));
}

void wv_w_null(struct wv_w *w)
{
    wv_w_json(w, "null");
}

void wv_w_bool(struct wv_w *w, int v)
{
    wv_w_json(w, v ? "true" : "false");
}

void wv_w_int(struct wv_w *w, long long v)
{
    char t[24];
    snprintf(t, sizeof t, "%lld", v);
    wv_w_json(w, t);
}

void wv_w_num(struct wv_w *w, double v)
{
    char t[32];
    if (!isfinite(v)) {
        wv_w_null(w);
        return;
    }
    snprintf(t, sizeof t, "%.9g", v);           /* a float32 comes back exactly */
    wv_w_json(w, t);
}

void wv_w_str(struct wv_w *w, const char *s)
{
    item(w);
    quoted(w, (const uint8_t *)s, strlen(s), 0);
}

void wv_w_latin1(struct wv_w *w, const uint8_t *s, size_t n)
{
    item(w);
    quoted(w, s, n, 1);
}

void wv_w_value(struct wv_w *w, const struct wv_jv *v)
{
    switch (v ? v->type : WJ_NULL) {
    case WJ_NULL: wv_w_null(w); break;
    case WJ_BOOL: wv_w_bool(w, v->num != 0); break;
    case WJ_NUM:  wv_w_num(w, v->num); break;
    case WJ_STR:  wv_w_str(w, v->str); break;
    case WJ_ARR:
    case WJ_OBJ:
        wv_w_open(w, v->type == WJ_ARR ? '[' : '{');
        for (const struct wv_jv *c = v->child; c; c = c->next) {
            if (v->type == WJ_OBJ)
                wv_w_key(w, c->key);
            wv_w_value(w, c);
        }
        wv_w_close(w, v->type == WJ_ARR ? ']' : '}');
        break;
    }
}
