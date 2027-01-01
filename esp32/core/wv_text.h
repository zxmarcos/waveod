/*
 * The box's texts: the keys of waveod Studio's catalog that it uses (i18n/, tools/i18n.py).
 */
#pragma once

struct wv_text {
    const char *key;
    const char *const *texts;       /* one per language */
};

extern const char *const wv_text_langs[];
extern const int wv_text_lang_count;
extern const struct wv_text wv_text_table[];
extern const int wv_text_count;

/* the text of `key` in the language set, with {name} replaced by value (name NULL: none) */
void wv_text(const char *key, const char *name, const char *value, char *out, unsigned max);
void wv_text_language(const char *code);
