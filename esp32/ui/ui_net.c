/*
 * Network services on the screen: on or off, the Wi-Fi network and its password, pairing a device, the paired
 * devices, and forgetting everything. The operations are "net.*" (main/net.h).
 */
#include "ui_internal.h"
#include <stdlib.h>

#define NETWORKS    20
#define DEVICES     16

static lv_obj_t *view, *on_label, *on_button, *off_text, *body, *status, *print_label, *device_box;
static lv_obj_t *wifi_view, *wifi_list, *pass_view, *pass_title, *pass_box, *keyboard;
static lv_obj_t *pair_view, *pair_label, *pair_code, *pair_allow, *pair_refuse, *reset_view;
static lv_obj_t *update_button, *update_view, *update_label, *update_code;
static lv_obj_t *secret_label, *power_label;
static int power_after = 5;
static int secret;                      /* the keyboard is taking the box's password, not a network's */
static int on;
static long code = -1;
static char *last_net;
static char ssids[NETWORKS][33], chosen[33], devices_drawn[2048];
static struct { char id[17]; int edit; } devices[DEVICES];

/* an operation with its arguments written by wv_json, so that any name or password arrives as typed */
static void ask(const char *name, const char *first, const char *second, long number)
{
    struct wv_w w = { 0 };
    wv_w_open(&w, '[');
    if (first)
        wv_w_str(&w, first);
    if (second)
        wv_w_str(&w, second);
    if (number >= 0)
        wv_w_int(&w, number);
    wv_w_close(&w, ']');
    if (!w.err)
        ui_call(name, w.p);
    wv_w_free(&w);
}

static void open_tapped(lv_event_t *e)
{
    ui_show(view, ui_tapped(e));
}

void ui_net_open(void)
{
    ui_show(view, 1);
}

static void on_tapped(lv_event_t *e)
{
    ask("net.on", NULL, NULL, !on);
}

/* ---------------------------------------------------------------- the Wi-Fi network and its password */

static void wifi_tapped(lv_event_t *e)
{
    int open = ui_tapped(e);
    ui_show(wifi_view, open);
    ui_show(pass_view, 0);
    if (open) {
        lv_obj_clean(wifi_list);
        ui_text(wifi_list, ui_tr("box.searching"), &font_value_20, C_DIM);
        ask("net.scan", NULL, NULL, -1);
    }
}

static void joined(const char *password)
{
    ask("net.join", chosen, password, -1);
    ui_show(wifi_view, 0);
    ui_show(pass_view, 0);
    lv_textarea_set_text(pass_box, "");
}

static void network_tapped(lv_event_t *e)
{
    int i = ui_tapped(e), secure = i >> 8;
    snprintf(chosen, sizeof chosen, "%s", ssids[i & 255]);
    if (!secure) {
        joined("");
        return;
    }
    secret = 0;
    lv_label_set_text(pass_title, chosen);
    lv_textarea_set_text(pass_box, "");
    ui_show(pass_view, 1);
}

/* how long nobody uses the box before its Wi-Fi may doze: a tap takes the next */
static void power_tapped(lv_event_t *e)
{
    static const int minutes[] = { 0, 1, 5, 15, 30 };
    int next = 0;
    for (int i = 4; i >= 0; i--)
        if (minutes[i] > power_after)
            next = minutes[i];
    ask("net.power_after", NULL, NULL, next);
}

/* the password a browser on the network signs in with */
static void secret_tapped(lv_event_t *e)
{
    secret = 1;
    lv_label_set_text(pass_title, ui_tr("box.box_password"));
    lv_textarea_set_text(pass_box, "");
    ui_show(pass_view, 1);
}

static void keyboard_done(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CANCEL) {
        ui_show(pass_view, 0);
        lv_textarea_set_text(pass_box, "");
    } else if (strlen(lv_textarea_get_text(pass_box)) >= 8) {       /* what WPA takes at least, and the box */
        if (secret) {
            ask("net.password", lv_textarea_get_text(pass_box), NULL, -1);
            ui_show(pass_view, 0);
            lv_textarea_set_text(pass_box, "");
        } else {
            joined(lv_textarea_get_text(pass_box));
        }
    }
}

void ui_networks(const char *json)
{
    struct wv_jv *v = wv_jparse(json, strlen(json));
    lv_obj_clean(wifi_list);
    int i = 0;
    for (const struct wv_jv *c = v && v->type == WJ_ARR ? v->child : NULL; c && i < NETWORKS; c = c->next, i++) {
        const char *name = wv_jstr(wv_jget(c, "ssid"));
        const struct wv_jv *secure = wv_jget(c, "secure");
        snprintf(ssids[i], sizeof ssids[0], "%s", name ? name : "");
        ui_button(wifi_list, 0, i * 68, W - 40, 60, ssids[i], NULL, network_tapped,
                  i | (secure && secure->num != 0) << 8);
    }
    if (!i)
        ui_text(wifi_list, ui_tr("box.no_networks"), &font_value_20, C_DIM);
    wv_jfree(v);
}

/* ---------------------------------------------------------------- pairing and devices */

static void pair_tapped(lv_event_t *e)
{
    ask(ui_tapped(e) ? "net.pair_open" : "net.pair_cancel", NULL, NULL, -1);
}

static void answer_tapped(lv_event_t *e)
{
    if (code >= 0) {
        char a[32];
        snprintf(a, sizeof a, "[%d,%ld]", ui_tapped(e), code);  /* the code the person saw */
        ui_call("net.pair_answer", a);
    }
}

static void level_tapped(lv_event_t *e)
{
    int i = ui_tapped(e);
    ask("net.device_level", devices[i].id, devices[i].edit ? "play" : "edit", -1);
}

static void remove_tapped(lv_event_t *e)
{
    ask("net.device_remove", devices[ui_tapped(e)].id, NULL, -1);
}

static void reset_tapped(lv_event_t *e)
{
    ui_show(reset_view, ui_tapped(e) == 1);
    if (ui_tapped(e) == 2)
        ask("net.reset", NULL, NULL, -1);
}

static void fill_devices(const struct wv_jv *list)
{
    struct wv_w w = { 0 };
    if (list)
        wv_w_value(&w, list);
    int same = !w.err && w.p && !strcmp(w.p, devices_drawn);
    snprintf(devices_drawn, sizeof devices_drawn, "%s", !w.err && w.p ? w.p : "");
    wv_w_free(&w);
    if (same)
        return;                             /* drawn already: a finger may be on a button */
    lv_obj_clean(device_box);
    int i = 0;
    for (const struct wv_jv *c = list && list->type == WJ_ARR ? list->child : NULL; c && i < DEVICES;
         c = c->next, i++) {
        const char *id = wv_jstr(wv_jget(c, "id")), *name = wv_jstr(wv_jget(c, "name"));
        const char *level = wv_jstr(wv_jget(c, "level"));
        snprintf(devices[i].id, sizeof devices[0].id, "%s", id ? id : "");
        devices[i].edit = level && !strcmp(level, "edit");
        lv_obj_t *n = ui_text(device_box, name ? name : "?", &font_value_20, C_TEXT);
        lv_obj_set_pos(n, 0, i * 60 + 14);
        lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
        lv_obj_set_size(n, 330, font_value_20.line_height);
        lv_obj_t *b = ui_button(device_box, 350, i * 60, 220, 52,
                                ui_tr(devices[i].edit ? "box.level_edit" : "box.level_play"), NULL, level_tapped, i);
        if (devices[i].edit)
            ui_paint(b, PAINT_ON);
        ui_button(device_box, 590, i * 60, 170, 52, ui_tr("box.remove"), NULL, remove_tapped, i);
    }
    if (!i)
        ui_text(device_box, ui_tr("box.no_devices"), &font_value_20, C_DIM);
}

static const char *string(const struct wv_jv *o, const char *key)
{
    const char *s = wv_jstr(wv_jget(o, key));
    return s ? s : "";
}

static long number(const struct wv_jv *o, const char *key)
{
    long v;
    return wv_jint(wv_jget(o, key), -1000000, 1000000, &v) ? v : -1;
}

static void update_tapped(lv_event_t *e)
{
    ask(ui_tapped(e) ? "net.update_open" : "net.update_close", NULL, NULL, -1);
}

/* the window for new firmware: where a browser goes, and what it types there */
static void show_update(const struct wv_jv *update, const char *ip)
{
    long left = number(update, "left"), typed = number(update, "code");
    ui_show(update_view, on && left > 0);
    if (left <= 0)
        return;
    char line[240];
    wv_text("box.update_open", "address", *ip ? ip : "...", line, sizeof line);
    lv_label_set_text_fmt(update_label, "%s", line);
    lv_label_set_text_fmt(update_code, "%03ld %03ld\n%ld s", typed / 1000, typed % 1000, left);
    ui_look_wake();
}

void ui_net(const char *json)
{
    if (json != last_net) {
        free(last_net);
        last_net = strdup(json);
    }
    struct wv_jv *v = wv_jparse(json, strlen(json));
    if (!v)
        return;
    const struct wv_jv *flag = wv_jget(v, "on"), *pair = wv_jget(v, "pair");
    const char *ssid = string(v, "ssid"), *ip = string(v, "ip"), *print = string(v, "fingerprint");
    char line[420];
    on = flag && flag->num != 0;
    lv_label_set_text(on_label, ui_tr(on ? "box.turn_off" : "box.turn_on"));
    ui_paint(on_button, on ? PAINT_PANEL : PAINT_ON);
    ui_show(off_text, !on);
    ui_show(update_button, on);
    power_after = wv_jget(v, "power_after") ? (int)number(v, "power_after") : 5;
    char power[64];
    if (power_after)
        snprintf(power, sizeof power, "%s: %d min", ui_tr("box.power_save"), power_after);
    else
        snprintf(power, sizeof power, "%s: %s", ui_tr("box.power_save"), ui_tr("box.never"));
    lv_label_set_text(power_label, power);
    const struct wv_jv *set = wv_jget(v, "password_set");
    lv_label_set_text(secret_label, ui_tr(set && set->num != 0 ? "box.password_change" : "box.password_set_button"));
    show_update(wv_jget(v, "update"), ip);
    ui_show(body, on);
    if (!*ssid)
        snprintf(line, sizeof line, "%s", ui_tr("box.no_wifi"));
    else if (*ip)
        snprintf(line, sizeof line, "%s   %s", ssid, ip);
    else
        wv_text("box.joining", "name", ssid, line, sizeof line);
    lv_label_set_text(status, line);
    /* the certificate's SHA-256, to compare with what a browser or an app shows */
    if (strlen(print) == 64)
        lv_label_set_text_fmt(print_label, "SHA-256  %.16s %.16s %.16s %.16s", print, print + 16, print + 32,
                              print + 48);
    else
        lv_label_set_text(print_label, "");
    fill_devices(wv_jget(v, "devices"));

    long left = number(pair, "left");
    code = left > 0 ? number(pair, "code") : -1;
    ui_show(pair_view, on && left > 0);
    if (left > 0)
        ui_look_wake();
    if (left > 0) {
        if (code >= 0) {
            wv_text("box.wants_to_pair", "name", string(pair, "name"), line, sizeof line);
            lv_label_set_text_fmt(pair_code, "%03ld %03ld", code / 1000, code % 1000);
        } else {
            char seconds[12];
            snprintf(seconds, sizeof seconds, "%ld", left);
            wv_text("box.pair_waiting", "seconds", seconds, line, sizeof line);
            char web[200];
            long typed = number(pair, "web");
            if (typed >= 0 && *ip) {
                char digits[16];
                snprintf(digits, sizeof digits, "%06ld", typed % 1000000);
                wv_text("box.pair_browser", "address", ip, web, sizeof web);
                size_t at = strlen(line);
                snprintf(line + at, sizeof line - at, "\n\n%s %s", web, digits);
            }
        }
        lv_label_set_text(pair_label, line);
    }
    ui_show(pair_code, code >= 0);
    ui_show(pair_allow, code >= 0);
    wv_jfree(v);
}

/* ---------------------------------------------------------------- built once */

static lv_obj_t *centred(lv_obj_t *parent, const char *s, const lv_font_t *font, int y)
{
    lv_obj_t *t = ui_text(parent, s, font, C_TEXT);
    lv_obj_set_width(t, W - 80);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(t, 40, y);
    return t;
}

void ui_net_init(lv_obj_t *screen)
{
    view = ui_panel(screen, 0, 0, W, H, C_BACK);
    ui_button(view, 10, 10, 128, 58, ui_tr("box.back"), NULL, open_tapped, 0);
    lv_obj_t *title = ui_text(view, ui_tr("box.network"), &font_value_26, C_TEXT);
    lv_obj_set_pos(title, 160, 26);
    on_button = ui_button(view, 580, 10, 208, 58, ui_tr("box.turn_on"), &on_label, on_tapped, 0);
    update_button = ui_button(view, 360, 10, 208, 58, ui_tr("box.update"), NULL, update_tapped, 1);
    off_text = centred(view, ui_tr("box.net_off"), &font_value_26, 200);

    body = ui_panel(view, 0, 80, W, H - 80, C_BACK);
    status = ui_text(body, "", &font_value_20, C_TEXT);
    lv_obj_set_pos(status, 16, 6);
    ui_button(body, 10, 40, 300, 58, ui_tr("box.choose_wifi"), NULL, wifi_tapped, 1);
    ui_button(body, 326, 40, 300, 58, ui_tr("box.pair_device"), NULL, pair_tapped, 1);
    lv_obj_t *r = ui_button(body, 642, 40, 148, 58, ui_tr("box.reset"), NULL, reset_tapped, 1);
    ui_paint(r, PAINT_OFF);
    device_box = ui_panel(body, 16, 112, 776, 190, C_BACK);
    lv_obj_add_flag(device_box, LV_OBJ_FLAG_SCROLLABLE);
    ui_button(body, 10, 310, 300, 54, ui_tr("box.password_set_button"), &secret_label, secret_tapped, 0);
    ui_button(body, 326, 310, 466, 54, ui_tr("box.power_save"), &power_label, power_tapped, 0);
    print_label = ui_text(body, "", &font_body_16, C_DIM);
    lv_obj_set_pos(print_label, 16, 372);

    wifi_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    ui_button(wifi_view, 10, 10, 128, 58, ui_tr("box.back"), NULL, wifi_tapped, 0);
    wifi_list = ui_panel(wifi_view, 20, 84, W - 40, H - 90, C_BACK);
    lv_obj_add_flag(wifi_list, LV_OBJ_FLAG_SCROLLABLE);

    pass_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    lv_obj_add_flag(pass_view, LV_OBJ_FLAG_CLICKABLE);
    pass_title = centred(pass_view, "", &font_value_26, 24);
    pass_box = lv_textarea_create(pass_view);
    lv_textarea_set_one_line(pass_box, true);
    lv_textarea_set_password_mode(pass_box, false);             /* typed once, seen by who types it */
    lv_textarea_set_max_length(pass_box, 63);
    lv_obj_set_style_text_font(pass_box, &lv_font_montserrat_20, 0);
    lv_obj_set_size(pass_box, W - 160, 56);
    lv_obj_set_pos(pass_box, 80, 90);
    keyboard = lv_keyboard_create(pass_view);
    lv_keyboard_set_textarea(keyboard, pass_box);
    lv_obj_set_style_text_font(keyboard, &lv_font_montserrat_20, 0);
    lv_obj_set_size(keyboard, W, 300);
    lv_obj_add_event_cb(keyboard, keyboard_done, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(keyboard, keyboard_done, LV_EVENT_CANCEL, NULL);

    pair_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    lv_obj_add_flag(pair_view, LV_OBJ_FLAG_CLICKABLE);
    pair_label = centred(pair_view, "", &font_value_26, 90);
    pair_code = centred(pair_view, "", &font_title_40, 210);
    pair_refuse = ui_button(pair_view, 180, 320, 200, 80, ui_tr("box.cancel"), NULL, pair_tapped, 0);
    pair_allow = ui_button(pair_view, 420, 320, 200, 80, ui_tr("box.allow"), NULL, answer_tapped, 1);
    ui_paint(pair_allow, PAINT_WARN);

    update_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    lv_obj_add_flag(update_view, LV_OBJ_FLAG_CLICKABLE);
    update_label = centred(update_view, "", &font_value_26, 90);
    update_code = centred(update_view, "", &font_title_40, 200);
    ui_button(update_view, 300, 340, 200, 80, ui_tr("box.cancel"), NULL, update_tapped, 0);

    reset_view = ui_panel(screen, 0, 0, W, H, C_BACK);
    lv_obj_add_flag(reset_view, LV_OBJ_FLAG_CLICKABLE);
    centred(reset_view, ui_tr("box.reset_ask"), &font_value_26, 150);
    ui_button(reset_view, 180, 320, 200, 80, ui_tr("box.cancel"), NULL, reset_tapped, 0);
    lv_obj_t *yes = ui_button(reset_view, 420, 320, 200, 80, ui_tr("box.reset"), NULL, reset_tapped, 2);
    ui_paint(yes, PAINT_WARN);

    devices_drawn[0] = 0;
    ui_show(body, 0);
    ui_show(view, 0);
    ui_show(update_view, 0);
    ui_show(update_button, 0);
    ui_show(wifi_view, 0);
    ui_show(pass_view, 0);
    ui_show(pair_view, 0);
    ui_show(reset_view, 0);
    if (last_net)
        ui_net(last_net);
}
