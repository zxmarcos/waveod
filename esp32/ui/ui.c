#include "ui_internal.h"
#include <stdlib.h>

#define BLOCKS      12
#define PRESETS     240
#define PAGE        20              /* five banks of four */
#define EDIT_SAVE   11

ui_call_fn ui_call;
static lv_obj_t *main_view, *list_view, *ask_view, *wait_view, *toast;
static lv_obj_t *label_preset, *label_name, *button_save, *blocks_box, *scene_buttons[4], *scene_labels[4];
static lv_obj_t *volume, *volume_value, *bpm_value, *wait_label, *list_box, *page_label, *ask_label;
static lv_timer_t *toast_timer;
static int preset_index = -1, bpm, page, presets_n;
static char *last_state;
static char preset_label[8], preset_names[PRESETS][20];

const char *ui_tr(const char *key)
{
    static char t[8][160];
    static int i;
    i = (i + 1) % 8;
    wv_text(key, NULL, NULL, t[i], sizeof t[i]);
    return t[i];
}

lv_obj_t *ui_panel(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t colour)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, colour, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

lv_obj_t *ui_text(lv_obj_t *parent, const char *s, const lv_font_t *font, lv_color_t colour)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, s);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    return l;
}

/* a button with one centred line of text; returns the button, *label the text */
lv_obj_t *ui_button(lv_obj_t *parent, int x, int y, int w, int h, const char *s, lv_obj_t **label,
                        lv_event_cb_t cb, int value)
{
    lv_obj_t *b = ui_panel(parent, x, y, w, h, C_PANEL);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)value);
    lv_obj_t *l = ui_text(b, s, &font_value_20, C_TEXT);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, w - 8);
    lv_obj_set_height(l, font_value_20.line_height);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    if (label)
        *label = l;
    return b;
}

int ui_tapped(lv_event_t *e)
{
    return (int)(intptr_t)lv_event_get_user_data(e);
}

void ui_paint(lv_obj_t *b, enum paint paint)
{
    uint32_t ground[] = { ui_pal->panel, ui_pal->off, ui_pal->on, ui_pal->warn };
    uint32_t ink[] = { ui_pal->text, ui_pal->dim, ui_pal->on_text, ui_pal->warn_text };
    lv_obj_set_style_bg_color(b, lv_color_hex(ground[paint]), 0);
    for (uint32_t i = 0; i < lv_obj_get_child_count(b); i++)
        lv_obj_set_style_text_color(lv_obj_get_child(b, (int32_t)i), lv_color_hex(ink[paint]), 0);
}

void ui_show(lv_obj_t *o, int on)
{
    if (on)
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void action(const char *fmt, int value)
{
    char a[96];
    snprintf(a, sizeof a, fmt, value);
    ui_call("run_action", a);
}

static void block_tapped(lv_event_t *e) { action("[{\"type\":\"block\",\"position\":%d}]", ui_tapped(e)); }
static void scene_tapped(lv_event_t *e) { action("[{\"type\":\"scene\",\"n\":%d}]", ui_tapped(e)); }
static void step_tapped(lv_event_t *e) { action("[{\"type\":\"preset_step\",\"by\":%d}]", ui_tapped(e)); }

static void bpm_tapped(lv_event_t *e)
{
    int v = bpm + ui_tapped(e);
    if (v >= 40 && v <= 300) {
        bpm = v;                            /* so that taps in a row add up before the state comes back */
        lv_label_set_text_fmt(bpm_value, "%d", v);
        action("[{\"type\":\"bpm\",\"value\":%d}]", v);
    }
}

static void volume_moved(lv_event_t *e)
{
    lv_label_set_text_fmt(volume_value, "%d", (int)lv_slider_get_value(volume));
}

static void volume_released(lv_event_t *e)
{
    action("[{\"type\":\"volume\",\"value\":%d}]", (int)lv_slider_get_value(volume));
}

/* ---------------------------------------------------------------- saving */

static void save_tapped(lv_event_t *e)
{
    char place[40], question[160];
    if (preset_index < 0 || preset_index >= PRESETS)
        return;
    snprintf(place, sizeof place, "%s %s", preset_label, lv_label_get_text(label_name));
    wv_text("box.save_ask", "place", place, question, sizeof question);
    lv_label_set_text(ask_label, question);
    lv_obj_set_user_data(ask_view, (void *)(intptr_t)preset_index);     /* the place asked about */
    ui_show(ask_view, 1);
}

static void answer_tapped(lv_event_t *e)
{
    int place = (int)(intptr_t)lv_obj_get_user_data(ask_view);
    ui_show(ask_view, 0);
    if (ui_tapped(e) && place == preset_index) {
        char a[24];
        snprintf(a, sizeof a, "[%d,%d]", EDIT_SAVE, place);
        ui_call("edit", a);
    }
}

/* ---------------------------------------------------------------- the preset list */

static void setup_tapped(lv_event_t *e)
{
    ui_setup_open();
}

static void preset_tapped(lv_event_t *e)
{
    char a[16];
    snprintf(a, sizeof a, "[%d]", ui_tapped(e));
    ui_call("load", a);
    ui_show(list_view, 0);
}

static void fill_list(void)
{
    lv_obj_clean(list_box);
    for (int i = 0; i < PAGE && page * PAGE + i < presets_n; i++) {
        int at = page * PAGE + i;
        char line[40];
        lv_obj_t *l;
        snprintf(line, sizeof line, "%02d%c %s", at / 4 + 1, "ABCD"[at % 4], preset_names[at]);
        lv_obj_t *b = ui_button(list_box, (i % 4) * 196 + 10, (i / 4) * 78, 188, 70, line, &l, preset_tapped, at);
        if (at == preset_index)
            ui_paint(b, PAINT_ON);
    }
    lv_label_set_text_fmt(page_label, "%02d - %02d", page * PAGE / 4 + 1, (page * PAGE + PAGE) / 4);
}

static void page_tapped(lv_event_t *e)
{
    int pages = (PRESETS + PAGE - 1) / PAGE;
    page = (page + ui_tapped(e) + pages) % pages;
    fill_list();
}

static void list_tapped(lv_event_t *e)
{
    int open = ui_tapped(e);
    ui_show(list_view, open);
    if (open) {
        page = preset_index >= 0 ? preset_index / PAGE : 0;
        fill_list();                        /* what was read before, until the answer comes */
        ui_call("presets", "[]");
    }
}

void ui_presets(const char *json)
{
    struct wv_jv *v = wv_jparse_max(json, strlen(json), WJ_STORED);
    if (v && v->type == WJ_ARR) {
        presets_n = 0;
        for (const struct wv_jv *c = v->child; c && presets_n < PRESETS; c = c->next) {
            const char *name = wv_jstr(wv_jget(c, "name"));
            snprintf(preset_names[presets_n++], sizeof preset_names[0], "%s", name ? name : "");
        }
        fill_list();
    }
    wv_jfree(v);
}

/* ---------------------------------------------------------------- what plays */

static long number(const struct wv_jv *o, const char *key, long fallback)
{
    long v;
    return wv_jint(wv_jget(o, key), -1000000, 1000000, &v) ? v : fallback;
}

static const char *string(const struct wv_jv *o, const char *key)
{
    const char *s = wv_jstr(wv_jget(o, key));
    return s ? s : "";
}

static int truth(const struct wv_jv *o, const char *key)
{
    const struct wv_jv *v = wv_jget(o, key);
    return v && v->type == WJ_BOOL && v->num != 0;
}

/* a block's type as shown. The pedal sends three of its groups as fixed Portuguese words, whatever the language;
 * "/" means none */
static const char *type_name(const char *type)
{
    if (!strcmp(type, "Gabinetes"))
        return ui_tr("box.type_cabs");
    if (!strcmp(type, "Capturas"))
        return ui_tr("box.type_captures");
    if (!strcmp(type, "Usu\xC3\xA1rio"))
        return ui_tr("box.type_user");
    return strcmp(type, "/") ? type : "";
}

static void fill_blocks(const struct wv_jv *blocks)
{
    lv_obj_clean(blocks_box);
    int i = 0;
    for (const struct wv_jv *c = blocks && blocks->type == WJ_ARR ? blocks->child : NULL; c && i < BLOCKS;
         c = c->next, i++) {
        int on = truth(c, "on");
        lv_obj_t *name;
        lv_obj_t *b = ui_button(blocks_box, (i % 6) * 131 + 7, (i / 6) * 112, 123, 104, string(c, "name"), &name,
                             block_tapped, (int)number(c, "position", i + 1));
        lv_label_set_long_mode(name, LV_LABEL_LONG_WRAP);
        lv_obj_set_height(name, 2 * font_value_20.line_height);
        lv_obj_align(name, LV_ALIGN_CENTER, 0, 10);
        const char *kind = string(c, "type");
        lv_obj_t *type = ui_text(b, type_name(kind), &font_body_16, C_TEXT);
        lv_obj_align(type, LV_ALIGN_TOP_MID, 0, 6);
        ui_paint_block(b, type, (int)number(c, "menu", -1), on);
    }
}

void ui_state(const char *json)
{
    if (json != last_state) {
        free(last_state);
        last_state = strdup(json);
    }
    struct wv_jv *v = wv_jparse(json, strlen(json));
    const struct wv_jv *pedal = wv_jget(v, "pedal"), *preset = wv_jget(v, "preset"), *scene = wv_jget(v, "scene");
    if (!v) {
        return;
    }
    if (!preset) {
        const char *message = string(pedal, "message");
        lv_label_set_text(wait_label, *message ? message : ui_tr("box.waiting"));
        ui_show(wait_view, 1);
        ui_show(ask_view, 0);
        ui_show(list_view, 0);
        preset_index = -1;
        ui_look_playing("", "", -1);
    } else {
        ui_show(wait_view, 0);
        preset_index = (int)number(preset, "index", -1);
        snprintf(preset_label, sizeof preset_label, "%s", string(preset, "label"));
        lv_label_set_text(label_preset, preset_label);
        lv_label_set_text(label_name, string(preset, "name"));
        int modified = truth(preset, "modified");
        ui_show(button_save, modified);
        lv_obj_set_style_text_color(label_preset, modified ? C_WARN : C_TEXT, 0);
        fill_blocks(wv_jget(v, "blocks"));
        ui_look_playing(preset_label, string(preset, "name"), preset_index);
        const struct wv_jv *names = wv_jget(scene, "names");
        for (int i = 0; i < 4; i++) {
            const char *name = wv_jstr(wv_jat(names, i));
            lv_label_set_text(scene_labels[i], name ? name : "");
            ui_paint(scene_buttons[i], i == number(scene, "active", -1) ? PAINT_ON : PAINT_PANEL);
        }
        if (!lv_obj_has_state(volume, LV_STATE_PRESSED)) {
            lv_slider_set_value(volume, (int32_t)number(v, "volume", 0), LV_ANIM_OFF);
            lv_label_set_text_fmt(volume_value, "%d", (int)number(v, "volume", 0));
        }
        bpm = (int)number(v, "bpm", 120);
        lv_label_set_text_fmt(bpm_value, "%d", bpm);
    }
    wv_jfree(v);
}

/* ---------------------------------------------------------------- notices */

static void toast_done(lv_timer_t *t)
{
    ui_show(toast, 0);
    lv_timer_pause(t);
}

void ui_message(const char *s)
{
    lv_label_set_text(toast, s);
    ui_show(toast, 1);
    lv_timer_reset(toast_timer);
    lv_timer_resume(toast_timer);
}

/* ---------------------------------------------------------------- built once */

static void build(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, C_BACK, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    main_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    label_preset = ui_text(main_view, "", &font_title_40, C_TEXT);
    lv_obj_set_pos(label_preset, 14, 12);
    label_name = ui_text(main_view, "", &font_title_40, C_TEXT);
    lv_obj_set_pos(label_name, 120, 12);
    lv_label_set_long_mode(label_name, LV_LABEL_LONG_DOT);
    lv_obj_set_size(label_name, 250, font_title_40.line_height);
    ui_button(main_view, 384, 10, 128, 58, ui_tr("box.setup"), NULL, setup_tapped, 0);
    button_save = ui_button(main_view, 522, 10, 128, 58, ui_tr("box.save"), NULL, save_tapped, 0);
    ui_paint(button_save, PAINT_WARN);
    ui_button(main_view, 660, 10, 128, 58, ui_tr("box.presets"), NULL, list_tapped, 1);

    blocks_box = ui_panel(main_view, 0, 84, W, 216, C_BACK);
    for (int i = 0; i < 4; i++)
        scene_buttons[i] = ui_button(main_view, i * 197 + 9, 308, 189, 58, "", &scene_labels[i], scene_tapped, i);

    ui_button(main_view, 9, 376, 96, 94, "<", NULL, step_tapped, -1);
    ui_button(main_view, 695, 376, 96, 94, ">", NULL, step_tapped, 1);

    lv_obj_t *t = ui_text(main_view, ui_tr("box.volume"), &font_body_16, C_DIM);
    lv_obj_set_pos(t, 130, 382);
    volume_value = ui_text(main_view, "", &font_value_26, C_TEXT);
    lv_obj_set_pos(volume_value, 370, 376);
    volume = lv_slider_create(main_view);
    lv_obj_set_pos(volume, 142, 430);
    lv_obj_set_size(volume, 260, 16);
    lv_slider_set_range(volume, 0, 100);
    lv_obj_set_ext_click_area(volume, 20);
    lv_obj_add_event_cb(volume, volume_moved, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(volume, volume_released, LV_EVENT_RELEASED, NULL);

    t = ui_text(main_view, ui_tr("box.tempo"), &font_body_16, C_DIM);
    lv_obj_set_pos(t, 440, 382);
    ui_button(main_view, 440, 410, 70, 56, "-", NULL, bpm_tapped, -1);
    bpm_value = ui_text(main_view, "", &font_title_40, C_TEXT);
    lv_obj_set_width(bpm_value, 90);
    lv_obj_set_style_text_align(bpm_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(bpm_value, 517, 414);
    ui_button(main_view, 614, 410, 70, 56, "+", NULL, bpm_tapped, 1);

    list_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    ui_button(list_view, 10, 10, 128, 58, ui_tr("box.back"), NULL, list_tapped, 0);
    ui_button(list_view, 500, 10, 90, 58, "<", NULL, page_tapped, -1);
    ui_button(list_view, 698, 10, 90, 58, ">", NULL, page_tapped, 1);
    page_label = ui_text(list_view, "", &font_value_26, C_TEXT);
    lv_obj_set_width(page_label, 108);
    lv_obj_set_style_text_align(page_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(page_label, 590, 26);
    list_box = ui_panel(list_view, 0, 84, W, 390, C_BACK);

    wait_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    wait_label = ui_text(wait_view, ui_tr("box.waiting"), &font_value_26, C_TEXT);
    lv_obj_set_width(wait_label, W - 80);
    lv_obj_set_style_text_align(wait_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(wait_label);
    ui_button(wait_view, 660, 10, 128, 58, ui_tr("box.setup"), NULL, setup_tapped, 0);

    ask_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    lv_obj_set_style_bg_opa(ask_view, LV_OPA_90, 0);
    lv_obj_add_flag(ask_view, LV_OBJ_FLAG_CLICKABLE);                  /* nothing under it can be touched */
    ask_label = ui_text(ask_view, "", &font_value_26, C_TEXT);
    lv_obj_set_width(ask_label, W - 100);
    lv_obj_set_style_text_align(ask_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(ask_label, LV_ALIGN_CENTER, 0, -60);
    ui_button(ask_view, 180, 300, 200, 80, ui_tr("box.cancel"), NULL, answer_tapped, 0);
    lv_obj_t *yes = ui_button(ask_view, 420, 300, 200, 80, ui_tr("box.save"), NULL, answer_tapped, 1);
    ui_paint(yes, PAINT_WARN);

    ui_look_init(screen);                   /* the settings lie under the network screens they open */
    ui_net_init(screen);

    toast = ui_text(screen, "", &font_value_20, C_TEXT);
    lv_obj_set_style_bg_color(toast, C_WARN, 0);
    lv_obj_set_style_bg_opa(toast, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(toast, 12, 0);
    lv_obj_set_style_radius(toast, 8, 0);
    lv_obj_align(toast, LV_ALIGN_TOP_MID, 0, 80);
    ui_show(list_view, 0);
    ui_show(ask_view, 0);
    ui_show(toast, 0);
}

void ui_rebuild(void)
{
    lv_obj_clean(lv_screen_active());
    build();
    if (last_state)
        ui_state(last_state);
}

void ui_init(ui_call_fn fn, const struct ui_hooks *hooks)
{
    ui_call = fn;
    ui_look_hooks(hooks);
    toast_timer = lv_timer_create(toast_done, 3000, NULL);
    lv_timer_pause(toast_timer);
    build();
}
