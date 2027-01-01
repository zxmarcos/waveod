/*
 * How the screen looks: the theme, brightness and warmth, and the screen saver. The themes are the pedal's
 * palettes (src/ui/theme.c) as far as the box has roles for them.
 */
#include "ui_internal.h"
#include "picture.h"
#include <stdlib.h>

#define THEMES      5
#define SAVERS      5
#define DRIFT_MS    15000
#define EDGE        12              /* the saver's picture keeps this far from the screen's edges */
#define SAVER_H     150

static const struct palette palettes[THEMES] = {
    /* back      panel     off       text      dim       on        on text   warn      warn text */
    { 0x120C0A, 0x3F2E25, 0x231915, 0xFFF5EA, 0xB5A597, 0xFF9F5C, 0x1F0E03, 0xFF4A5C, 0x1F0E03, 0 },   /* warm */
    { 0x0A0A09, 0x2C2C2E, 0x1C1C1E, 0xF5F5F7, 0xAEAEB4, 0xF2AF48, 0x1A1204, 0xFB5855, 0x1A1204, 0 },   /* amber */
    { 0x040404, 0x2B2B2B, 0x171717, 0xF6F6F6, 0xADADAD, 0xFFFFFF, 0x101010, 0xD92D3A, 0xFFFFFF, 0 },   /* carbon */
    { 0x070A11, 0x232C3E, 0x151B28, 0xF1F5FB, 0xA9B3C8, 0x6FB8FF, 0x06121F, 0xFF5C68, 0x06121F, 0 },   /* midnight */
    { 0xE8E6E1, 0xFFFFFF, 0xD3D1CB, 0x151517, 0x5E5E64, 0x9C4E00, 0xFEFEFE, 0xD3302D, 0xFEFEFE, 1 },   /* light */
};
static const char *const theme_keys[THEMES] = {
    "box.theme_warm", "box.theme_amber", "box.theme_carbon", "box.theme_midnight", "box.theme_light",
};
static const int minutes[SAVERS] = { 0, 1, 5, 15, 30 };

const struct palette *ui_pal = &palettes[0];

/*
 * One colour a category, the pedal's (src/ui/theme.c) with amp, cab, wah and clone set further apart, in the order of the library's menus: dynamics, fx,
 * wah, drive, amp, cab, IR, EQ, modulation, delay, reverb, clone, loop, send, return, volume. Constant, so in flash.
 */
#define MENUS 16
static const uint32_t category[2][2][MENUS] = {
    {   /* dark themes: the colour, and a tint of it */
        { 0x17D0D8, 0xE698DF, 0xFF8CC6, 0xFF958D, 0xF08A32, 0xE6D75A, 0xE6D75A, 0x80CD82,
          0xC4A4FE, 0x73BDFF, 0x36D2BA, 0xD8C8B8, 0x9FB0FF, 0x9FB0FF, 0x9FB0FF, 0xB5C159 },
        { 0x003C41, 0x471E44, 0x521A26, 0x531B19, 0x4E2300, 0x3E2F00, 0x3E2F00, 0x0C3B11,
          0x372454, 0x003258, 0x003D32, 0x521D09, 0x242B5B, 0x242B5B, 0x242B5B, 0x303400 },
    },
    {   /* light */
        { 0x057176, 0x8E4089, 0xA23950, 0xA43B38, 0x925004, 0x756208, 0x756208, 0x1F7729,
          0x704CA6, 0x0967A7, 0x0C7365, 0xA24019, 0x4C59B2, 0x4C59B2, 0x4C59B2, 0x626A03 },
        { 0xC4F0F2, 0xF8DCF5, 0xFEDDE0, 0xFEDDDA, 0xFEE0C9, 0xEFE7C5, 0xEFE7C5, 0xD5EFD4,
          0xEAE1FE, 0xD3E9FE, 0xC7F1E7, 0xFDDFD4, 0xDFE5FD, 0xDFE5FD, 0xDFE5FD, 0xE5EAC9 },
    },
};

/* a block that is on is filled with its category's colour; one that is off keeps a tint of it and names it in it */
void ui_paint_block(lv_obj_t *button, lv_obj_t *kind, int menu, int on)
{
    ui_paint(button, on ? PAINT_ON : PAINT_OFF);
    if (menu < 0 || menu >= MENUS)
        return;                                 /* a category this box does not know: the theme's colours */
    const uint32_t (*c)[MENUS] = category[ui_pal->light];
    lv_obj_set_style_bg_color(button, lv_color_hex(c[on ? 0 : 1][menu]), 0);
    if (!on) {
        lv_obj_set_style_text_color(kind, lv_color_hex(c[0][menu]), 0);
        if (ui_pal->light) {                    /* a pale tint alone is lost on the pale ground */
            lv_obj_set_style_border_width(button, 2, 0);
            lv_obj_set_style_border_color(button, lv_color_hex(c[0][menu]), 0);
        }
    }
}

static struct { int theme, bright, warmth, after, off; } set = { 0, 100, 0, 0, 0 };
static struct ui_hooks hooks;
static lv_obj_t *view, *bright_value, *themes[THEMES], *warmths[PICTURE_WARMTHS], *savers[SAVERS], *shows[2];
static lv_obj_t *saver, *saver_box, *saver_label, *saver_name;
static int saving, lit = 1, view_open, playing = -1;
static char playing_label[8], playing_name[24];
static lv_timer_t *timer;
static uint32_t drifted_at, dice = 0x2545F491;

static void backlight(int on)
{
    if (on != lit && hooks.backlight)
        hooks.backlight(on);
    lit = on;
}

static void marks(void)
{
    for (int i = 0; i < THEMES; i++)
        ui_paint(themes[i], i == set.theme ? PAINT_ON : PAINT_PANEL);
    for (int i = 0; i < PICTURE_WARMTHS; i++)
        ui_paint(warmths[i], i == set.warmth ? PAINT_ON : PAINT_PANEL);
    for (int i = 0; i < SAVERS; i++)
        ui_paint(savers[i], minutes[i] == set.after ? PAINT_ON : PAINT_PANEL);
    for (int i = 0; i < 2; i++)
        ui_paint(shows[i], i == set.off ? PAINT_ON : PAINT_PANEL);
    lv_label_set_text_fmt(bright_value, "%d%%", set.bright);
}

static void apply(void)
{
    ui_pal = &palettes[set.theme];
    picture_set(set.bright, set.warmth);
    lv_display_t *d = lv_display_get_default();
    /* the slider, the keyboard and the text field are LVGL's own: its theme in the same colours */
    lv_display_set_theme(d, lv_theme_default_init(d, C_ON, C_WARN, !ui_pal->light, &font_value_20));
    lv_obj_set_style_bg_color(lv_screen_active(), C_BACK, 0);
    lv_obj_invalidate(lv_screen_active());
}

static void keep(void)
{
    char json[96];
    snprintf(json, sizeof json, "{\"theme\":%d,\"bright\":%d,\"warmth\":%d,\"after\":%d,\"off\":%d}", set.theme,
             set.bright, set.warmth, set.after, set.off);
    if (hooks.save)
        hooks.save(json);
}

static int within(const struct wv_jv *o, const char *key, int low, int high, int fallback)
{
    long v;
    return wv_jint(wv_jget(o, key), low, high, &v) ? (int)v : fallback;
}

void ui_settings(const char *json)
{
    struct wv_jv *v = json ? wv_jparse(json, strlen(json)) : NULL;
    set.theme = within(v, "theme", 0, THEMES - 1, 0);
    set.bright = within(v, "bright", 20, 100, 100);
    set.warmth = within(v, "warmth", 0, PICTURE_WARMTHS - 1, 0);
    set.after = within(v, "after", 0, 60, 0);
    set.off = within(v, "off", 0, 1, 0);
    wv_jfree(v);
    apply();
    ui_rebuild();
}

/* a theme change builds every object again, so it waits until the tap has been dealt with */
static void rebuild(void *arg)
{
    apply();
    view_open = 1;
    ui_rebuild();
}

static void theme_tapped(lv_event_t *e)
{
    set.theme = ui_tapped(e);
    keep();
    lv_async_call(rebuild, NULL);
}

static void bright_tapped(lv_event_t *e)
{
    int v = set.bright + ui_tapped(e);
    set.bright = v < 20 ? 20 : v > 100 ? 100 : v;
    apply();
    marks();
    keep();
}

static void warmth_tapped(lv_event_t *e)
{
    set.warmth = ui_tapped(e);
    apply();
    marks();
    keep();
}

static void after_tapped(lv_event_t *e)
{
    set.after = minutes[ui_tapped(e)];
    marks();
    keep();
}

static void shows_tapped(lv_event_t *e)
{
    set.off = ui_tapped(e);
    marks();
    keep();
}

static void open_tapped(lv_event_t *e)
{
    view_open = ui_tapped(e);
    ui_show(view, view_open);
}

static void network_tapped(lv_event_t *e)
{
    ui_net_open();
}

void ui_setup_open(void)
{
    view_open = 1;
    ui_show(view, 1);
}

/* ---------------------------------------------------------------- the screen saver */

void ui_look_wake(void)
{
    lv_display_trigger_activity(NULL);
    if (!saving)
        return;
    saving = 0;
    backlight(1);
    ui_show(saver, 0);
}

static void saver_tapped(lv_event_t *e)
{
    ui_look_wake();                 /* the tap wakes and does nothing else: the saver covers everything */
}

/* 0 to n - 1: where the picture goes needs no better chance than this */
static int roll(int n)
{
    dice ^= dice << 13;
    dice ^= dice >> 17;
    dice ^= dice << 5;
    return n > 0 ? (int)(dice % (uint32_t)n) : 0;
}

/* anywhere on the screen that holds the whole picture, and well away from where it is */
static void drift(void)
{
    int w = lv_obj_get_width(saver_box), x = lv_obj_get_x(saver_box), y = lv_obj_get_y(saver_box);
    int wide = W - 2 * EDGE - w, high = H - 2 * EDGE - SAVER_H, to_x = EDGE, to_y = EDGE;
    for (int i = 0; i < 8; i++) {
        to_x = EDGE + roll(wide + 1);
        to_y = EDGE + roll(high + 1);
        if (abs(to_x - x) + abs(to_y - y) > 120)
            break;
    }
    lv_obj_set_pos(saver_box, to_x, to_y);
}

/* the picture is as wide as its wider line, so that it can move sideways too */
static void show_playing(void)
{
    lv_label_set_text(saver_label, playing >= 0 ? playing_label : "");
    lv_label_set_text(saver_name, playing >= 0 ? playing_name : "");
    lv_obj_update_layout(saver);
    int w = LV_MAX(lv_obj_get_width(saver_label), lv_obj_get_width(saver_name));
    lv_obj_set_width(saver_box, w);
    lv_obj_align(saver_label, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_align(saver_name, LV_ALIGN_TOP_MID, 0, 100);
    lv_obj_update_layout(saver);
    int x = lv_obj_get_x(saver_box);            /* a longer name must not reach over the edge */
    if (x + w > W - EDGE)
        lv_obj_set_x(saver_box, W - EDGE - w);
}

void ui_look_playing(const char *label, const char *name, int index)
{
    int changed = index != playing;
    playing = index;
    snprintf(playing_label, sizeof playing_label, "%s", label);
    snprintf(playing_name, sizeof playing_name, "%s", name);
    if (!saver_label)
        return;
    show_playing();
    if (saving && changed && set.off)
        ui_look_wake();             /* a footswitch brings a dark screen back */
}

static void watch(lv_timer_t *t)
{
    uint32_t now = lv_tick_get();
    if (hooks.used && lv_display_get_inactive_time(NULL) < 600)
        hooks.used();
    if (!saving && set.after && lv_display_get_inactive_time(NULL) >= (uint32_t)set.after * 60000u) {
        saving = 1;
        drifted_at = now;
        dice ^= now;
        dice += !dice;                      /* zero would stay zero */
        show_playing();
        drift();
        ui_show(saver_box, !set.off);
        lv_obj_set_style_bg_color(saver, set.off ? lv_color_black() : C_BACK, 0);
        ui_show(saver, 1);
        lv_obj_move_foreground(saver);
        backlight(!set.off);
    } else if (saving && !set.off && now - drifted_at >= DRIFT_MS) {
        drifted_at = now;           /* the picture moves, so that nothing stays on the same pixels */
        drift();
    }
}

/* ---------------------------------------------------------------- built with the rest */

void ui_look_hooks(const struct ui_hooks *h)
{
    if (h)
        hooks = *h;
    picture_set(set.bright, set.warmth);
    timer = lv_timer_create(watch, 500, NULL);
}

static lv_obj_t *row(const char *key, int y)
{
    lv_obj_t *t = ui_text(view, ui_tr(key), &font_body_16, C_DIM);
    lv_obj_set_pos(t, 16, y + 20);
    return t;
}

void ui_look_init(lv_obj_t *screen)
{
    view = ui_panel(screen, 0, 0, W, H, C_BACK);
    ui_button(view, 10, 10, 128, 58, ui_tr("box.back"), NULL, open_tapped, 0);
    lv_obj_t *title = ui_text(view, ui_tr("box.setup"), &font_value_26, C_TEXT);
    lv_obj_set_pos(title, 160, 26);
    ui_button(view, 580, 10, 208, 58, ui_tr("box.network"), NULL, network_tapped, 0);

    row("box.theme", 90);
    for (int i = 0; i < THEMES; i++)
        themes[i] = ui_button(view, 180 + i * 123, 90, 115, 60, ui_tr(theme_keys[i]), NULL, theme_tapped, i);
    row("box.brightness", 164);
    ui_button(view, 180, 164, 115, 60, "-", NULL, bright_tapped, -10);
    bright_value = ui_text(view, "", &font_value_26, C_TEXT);
    lv_obj_set_width(bright_value, 115);
    lv_obj_set_style_text_align(bright_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(bright_value, 303, 180);
    ui_button(view, 426, 164, 115, 60, "+", NULL, bright_tapped, 10);
    row("box.warmth", 238);
    static const char *const warm_keys[PICTURE_WARMTHS] = {
        "box.warmth_off", "box.warmth_low", "box.warmth_medium", "box.warmth_high",
    };
    for (int i = 0; i < PICTURE_WARMTHS; i++)
        warmths[i] = ui_button(view, 180 + i * 153, 238, 145, 60, ui_tr(warm_keys[i]), NULL, warmth_tapped, i);
    row("box.saver", 312);
    for (int i = 0; i < SAVERS; i++) {
        char text[24];
        if (minutes[i])
            snprintf(text, sizeof text, "%d min", minutes[i]);
        else
            snprintf(text, sizeof text, "%s", ui_tr("box.never"));
        savers[i] = ui_button(view, 180 + i * 123, 312, 115, 60, text, NULL, after_tapped, i);
    }
    row("box.saver_shows", 386);
    shows[0] = ui_button(view, 180, 386, 299, 60, ui_tr("box.saver_preset"), NULL, shows_tapped, 0);
    shows[1] = ui_button(view, 487, 386, 299, 60, ui_tr("box.saver_off"), NULL, shows_tapped, 1);

    saver = ui_panel(screen, 0, 0, W, H, C_BACK);
    lv_obj_add_flag(saver, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(saver, saver_tapped, LV_EVENT_CLICKED, NULL);
    saver_box = ui_panel(saver, EDGE, 140, W - 2 * EDGE, SAVER_H, C_BACK);
    lv_obj_set_style_bg_opa(saver_box, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(saver_box, LV_OBJ_FLAG_CLICKABLE);
    saver_label = ui_text(saver_box, "", &font_hero_76, C_ON);
    saver_name = ui_text(saver_box, "", &font_title_40, C_TEXT);

    marks();
    ui_show(view, view_open);
    ui_show(saver, saving);
}
