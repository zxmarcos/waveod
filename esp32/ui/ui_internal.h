/*
 * What the screens' files share: the look and the small builders (ui.c), and the network screens (ui_net.c).
 */
#pragma once

#include "ui.h"
#include "wv_json.h"
#include "wv_text.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(font_body_16)
LV_FONT_DECLARE(font_value_20)
LV_FONT_DECLARE(font_value_26)
LV_FONT_DECLARE(font_title_40)

#define W           800
#define H           480

struct palette {
    uint32_t back, panel, off, text, dim, on, on_text, warn, warn_text;
    int light;
};
extern const struct palette *ui_pal;            /* the chosen theme's */

#define C_BACK      lv_color_hex(ui_pal->back)
#define C_PANEL     lv_color_hex(ui_pal->panel)
#define C_OFF       lv_color_hex(ui_pal->off)
#define C_TEXT      lv_color_hex(ui_pal->text)
#define C_DIM       lv_color_hex(ui_pal->dim)
#define C_ON        lv_color_hex(ui_pal->on)
#define C_WARN      lv_color_hex(ui_pal->warn)

LV_FONT_DECLARE(font_hero_76)

enum paint { PAINT_PANEL, PAINT_OFF, PAINT_ON, PAINT_WARN };
/* a button's ground, with its labels in the colour that reads on it */
void ui_paint(lv_obj_t *button, enum paint paint);
/* an effect block: the colour of its category (the library's menu), full when it is on */
void ui_paint_block(lv_obj_t *button, lv_obj_t *kind, int menu, int on);

extern ui_call_fn ui_call;

const char *ui_tr(const char *key);
lv_obj_t *ui_panel(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t colour);
lv_obj_t *ui_text(lv_obj_t *parent, const char *s, const lv_font_t *font, lv_color_t colour);
/* a button with one centred line of text; returns the button, *label the text */
lv_obj_t *ui_button(lv_obj_t *parent, int x, int y, int w, int h, const char *s, lv_obj_t **label, lv_event_cb_t cb,
                    int value);
int ui_tapped(lv_event_t *e);                           /* the tapped button's value */
void ui_show(lv_obj_t *o, int on);

void ui_net_init(lv_obj_t *screen);                     /* its views lie above the others */
void ui_net_open(void);

void ui_look_hooks(const struct ui_hooks *hooks);
void ui_rebuild(void);                                  /* everything again, in the theme chosen */
void ui_look_init(lv_obj_t *screen);                    /* the display settings' view and the screen saver */
void ui_setup_open(void);
void ui_look_playing(const char *label, const char *name, int index);   /* index -1: no preset */
void ui_look_wake(void);
