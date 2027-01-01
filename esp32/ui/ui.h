/*
 * The touchscreen (800x480): the preset that plays, its blocks and scenes, volume and tempo, the preset list and
 * saving. Plain LVGL: it runs on the board and, for the tests, on a computer. It knows the pedal only through the
 * box's operations (specs/011-esp32-bridge), by their names and JSON.
 */
#pragma once

/* ask for an operation: its name and its arguments as a JSON array */
typedef void (*ui_call_fn)(const char *name, const char *args);

/* what the screen needs of the board beyond drawing */
struct ui_hooks {
    void (*backlight)(int on);
    void (*save)(const char *settings_json);            /* keep the display settings */
    void (*used)(void);                                 /* the screen was just touched; may be NULL */
};

void ui_init(ui_call_fn call, const struct ui_hooks *hooks);
/* the display settings kept before, or NULL: the defaults */
void ui_settings(const char *json);
void ui_state(const char *live_state_json);             /* what plays now (the `state` event's data) */
void ui_presets(const char *presets_json);              /* the answer to "presets" */
void ui_message(const char *text);                      /* a short notice: why something failed */
void ui_net(const char *status_json);                   /* Wi-Fi, pairing and devices, as they change */
void ui_networks(const char *networks_json);            /* what a scan found */
