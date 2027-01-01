/* Author: Matt Lalumiere */
/*
 * A custom theme as waveod Studio makes it, kept in waveod's store (fw/wv_store.h, WVS_THEMES + place). The pedal
 * stores, lists and shows these; it cannot make or edit one. An empty record is a removed theme.
 *
 *   u8 version (1), u8 base (a built-in theme: enum theme_id), u8 name length (1..17), char name[17],
 *   then 3 bytes (R, G, B) per colour: the roles (enum theme_role's order), each menu's bright colour, each menu's
 *   dim one, the six position hues for text and icons, the six for outlines (hue 0 black = none)
 */
#pragma once

#include <stdint.h>

#define WV_THEMES           8               /* places; settings.theme holds WV_THEME_FIRST + place */
#define WV_THEME_FIRST      128
#define WV_THEME_NAME       17
#define WV_THEME_BASES      7
#define WV_THEME_ROLES      26
#define WV_THEME_MENUS      16
#define WV_THEME_HUES       6
#define WV_THEME_COLOURS    (WV_THEME_ROLES + 2 * WV_THEME_MENUS + 2 * WV_THEME_HUES)
#define WV_THEME_HEADER     (3 + WV_THEME_NAME)
#define WV_THEME_RECORD     (WV_THEME_HEADER + 3 * WV_THEME_COLOURS)

/* 1 when the record can be shown */
int wv_theme_ok(const uint8_t *rec, unsigned len);

/* The record in place 0..WV_THEMES-1 (in the flash: read before the store is written again), or NULL. */
const uint8_t *wv_theme_get(int place);

/* Keep (len WV_THEME_RECORD) or remove (len 0) the theme of a place: 0, -1 refused, -2 no room, -3 flash. */
int wv_theme_put(int place, const uint8_t *rec, unsigned len);

/* Colour i of a record, 0xRRGGBB. */
static inline uint32_t wv_theme_colour(const uint8_t *rec, int i)
{
    const uint8_t *c = rec + WV_THEME_HEADER + 3 * i;
    return (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
}
