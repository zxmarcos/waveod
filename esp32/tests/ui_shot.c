/*
 * The box's screens on a computer: fed with what a box answered, tapped where a finger would tap, saved as pictures.
 *
 *   ui_shot OUT_DIR state.json presets.json
 *
 * Prints each operation the screen asked for.
 */
#include "ui.h"
#include "picture.h"
#include "lvgl.h"
#include "wv_text.h"
#include "host/host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 800
#define H 480

static uint16_t frame[W * H];
static uint8_t draw[W * 48 * 2];
static uint32_t now;
static int touch_x, touch_y, touching;
static const char *out_dir, *presets;

static uint32_t tick(void) { return now; }

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    picture_apply((uint16_t *)px, (size_t)lv_area_get_size(a));
    for (int y = a->y1; y <= a->y2; y++, px += (a->x2 - a->x1 + 1) * 2)
        memcpy(&frame[y * W + a->x1], px, (size_t)(a->x2 - a->x1 + 1) * 2);
    lv_display_flush_ready(d);
}

static void read_touch(lv_indev_t *i, lv_indev_data_t *d)
{
    d->point.x = touch_x;
    d->point.y = touch_y;
    d->state = touching ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        now += 5;
        lv_timer_handler();
    }
}

static void tap(int x, int y)
{
    printf("tap %d %d\n", x, y);
    touch_x = x;
    touch_y = y;
    touching = 1;
    run(80);
    touching = 0;
    run(120);
}

static void asked(const char *name, const char *args)
{
    printf("call %s %s\n", name, args);
    if (!strcmp(name, "presets"))
        ui_presets(presets);
}

static void lit(int on) { printf("backlight %d\n", on); }
static void saved(const char *json) { printf("saved %s\n", json); }

static void shot(const char *name)
{
    static uint32_t rgb[W * H];
    char path[512];
    run(100);
    for (int i = 0; i < W * H; i++) {
        uint16_t p = frame[i];
        rgb[i] = (uint32_t)((p >> 11) * 255 / 31) << 16 | (uint32_t)(((p >> 5) & 63) * 255 / 63) << 8 |
                 (uint32_t)((p & 31) * 255 / 31);
    }
    snprintf(path, sizeof path, "%s/%s.png", out_dir, name);
    if (png_write_xrgb(path, rgb, W, H))
        exit(1);
}

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    static char *p;
    p = calloc(1, 1 << 20);
    if (!f || !p || !fread(p, 1, (1 << 20) - 1, f))
        exit(1);
    fclose(f);
    return p;
}

static void net_screens(void)
{
    static const char *const off = "{\"on\":false,\"ssid\":\"\",\"ip\":\"\",\"fingerprint\":\"\","
                                   "\"pair\":{\"left\":0,\"code\":-1,\"name\":\"\"},\"devices\":[]}";
#define ON(pair, devices) "{\"on\":true,\"ssid\":\"Home\",\"ip\":\"192.168.1.20\",\"fingerprint\":" \
    "\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\",\"pair\":" pair \
    ",\"devices\":" devices "}"
#define NO_PAIR "{\"left\":0,\"code\":-1,\"name\":\"\"}"
#define PHONE "[{\"id\":\"aaaaaaaaaaaaaaaa\",\"name\":\"My phone\",\"level\":\"play\"}]"
    ui_net(off);
    tap(724, 39);                   /* SETUP, from the waiting view */
    tap(684, 39);                   /* NETWORK */
    shot("net_off");
    tap(684, 39);                   /* turn on */
    ui_net(ON(NO_PAIR, "[]"));
    tap(160, 149);                  /* choose Wi-Fi */
    ui_networks("[{\"ssid\":\"Home\",\"secure\":true},{\"ssid\":\"Caf\\\"e\",\"secure\":false}]");
    shot("wifi");
    tap(400, 114);                  /* the first: asks for its password */
    for (int i = 0; i < 8; i++)
        tap(120, 300);              /* one letter, eight times */
    shot("password");
    tap(750, 440);                  /* the keyboard's tick */
    tap(160, 149);
    ui_networks("[{\"ssid\":\"Home\",\"secure\":true},{\"ssid\":\"Caf\\\"e\",\"secure\":false}]");
    tap(400, 182);                  /* the second is open: joined at once */
    tap(476, 149);                  /* pair a device */
    ui_net(ON("{\"left\":98,\"code\":-1,\"web\":148141,\"name\":\"\"}", "[]"));
    shot("pair_waiting");
    ui_net(ON("{\"left\":90,\"code\":4207,\"name\":\"My phone\"}", "[]"));
    shot("pair_code");
    tap(520, 360);                  /* allow */
    ui_net(ON(NO_PAIR, PHONE));
    shot("net_on");
    tap(476, 219);                  /* its level */
    tap(690, 219);                  /* remove it */
    tap(160, 417);                  /* the box's password */
    for (int i = 0; i < 8; i++)
        tap(120, 300);
    shot("box_password");
    tap(750, 440);
    tap(560, 417);                  /* power saving: the next time */
    tap(464, 39);                   /* update */
    ui_net("{\"on\":true,\"ssid\":\"Home\",\"ip\":\"192.168.1.20\",\"fingerprint\":\"\","
           "\"pair\":{\"left\":0,\"code\":-1,\"name\":\"\"},\"update\":{\"left\":290,\"code\":4207},\"devices\":" PHONE "}");
    shot("update");
    ui_net(ON(NO_PAIR, PHONE));     /* the window closed: the view goes */
    tap(716, 149);                  /* reset asks first */
    shot("reset");
    tap(280, 360);                  /* cancel */
    tap(716, 149);
    tap(520, 360);
}

/* themes, warmth, brightness and the screen saver; the screen is back on the waiting view's SETUP */
static void look_screens(const char *state)
{
    ui_state(state);
    tap(74, 39);                    /* BACK from the network view */
    tap(74, 39);                    /* and from the settings */
    tap(448, 39);                   /* SETUP */
    shot("setup");
    tap(607, 120);                  /* midnight */
    shot("setup_midnight");
    tap(730, 120);                  /* light */
    shot("setup_light");
    tap(237, 120);                  /* warm */
    tap(712, 268);                  /* warmth high */
    tap(237, 194);                  /* darker */
    shot("setup_warm_dim");
    static const char *const names[] = { "warm", "amber", "carbon", "midnight", "light" };
    tap(483, 194);
    tap(252, 268);
    for (int i = 0; i < 5; i++) {   /* the blocks' colours in every theme */
        char file[24];
        tap(237 + i * 123, 120);
        tap(74, 39);
        snprintf(file, sizeof file, "blocks_%s", names[i]);
        shot(file);
        tap(448, 39);
    }
    tap(237, 120);
    tap(712, 268);
    tap(237, 194);
    tap(483, 194);                  /* brighter */
    tap(252, 268);                  /* warmth off */
    tap(360, 342);                  /* saver after a minute */
    tap(74, 39);                    /* BACK */
    shot("main_warm");
    run(61000);
    shot("saver");
    run(15000);
    shot("saver_moved");
    run(15000);
    shot("saver_moved_again");
    tap(104, 138);                  /* wakes, and does not toggle the block under it */
    tap(448, 39);
    tap(636, 416);                  /* saver: screen off */
    tap(74, 39);
    run(61000);
    tap(104, 138);                  /* wakes */
}

int main(int argc, char **argv)
{
    if (argc < 4)
        return 2;
    out_dir = argv[1];
    const char *state = slurp(argv[2]);
    presets = slurp(argv[3]);
    if (argc > 4)
        wv_text_language(argv[4]);

    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_flush_cb(d, flush);
    lv_display_set_buffers(d, draw, NULL, sizeof draw, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, read_touch);
    static const struct ui_hooks hooks = { lit, saved, NULL };
    ui_init(asked, &hooks);
    ui_settings(NULL);
    shot("waiting");

    ui_state(state);
    shot("main");
    tap(68, 136);                   /* the first block */
    tap(300, 337);                  /* the second scene */
    tap(743, 423);                  /* next preset */
    tap(649, 438);                  /* tempo + */
    tap(586, 39);                   /* save: asks first */
    shot("ask");
    tap(280, 340);                  /* cancel */
    tap(586, 39);
    tap(520, 340);                  /* save */
    tap(724, 39);                   /* the preset list */
    shot("presets");
    tap(743, 39);                   /* next page */
    tap(104, 119);                  /* its first preset */
    shot("after");
    ui_message("the pedal did not answer");
    shot("message");
    ui_state("{\"pedal\":{\"phase\":\"silent\",\"message\":\"The pedal is connected but did not answer.\"}}");
    shot("silent");
    tap(68, 136);                   /* nothing under the notice can be touched */
    net_screens();
    look_screens(state);
    return 0;
}
