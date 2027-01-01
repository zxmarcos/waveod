#include "wv_text.h"
#include <stdio.h>
#include <string.h>

static int lang;

void wv_text_language(const char *code)
{
    lang = 0;
    for (int i = 0; i < wv_text_lang_count; i++)
        if (!strcmp(wv_text_langs[i], code))
            lang = i;
}

void wv_text(const char *key, const char *name, const char *value, char *out, unsigned max)
{
    const char *t = key;
    for (int i = 0; i < wv_text_count; i++)
        if (!strcmp(wv_text_table[i].key, key))
            t = wv_text_table[i].texts[lang];
    unsigned n = 0;
    size_t len = name ? strlen(name) : 0;
    while (*t && n + 1 < max) {
        if (name && *t == '{' && !strncmp(t + 1, name, len) && t[len + 1] == '}') {
            for (const char *v = value; *v && n + 1 < max; v++)
                out[n++] = *v;
            t += len + 2;
        } else {
            out[n++] = *t++;
        }
    }
    out[n] = 0;
}
