/*
 * The start of a box without a screen (plan.md, "Headless boards"): the pedal on its own task, a light for the
 * state, an add-on screen when one is wired, and the setup hotspot when a person asks for it at the box.
 */
#include "board.h"
#include "pedal_task.h"
#include "store.h"
#include "wv_json.h"
#include "wv_oled.h"
#include "wv_usb.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdlib.h>
#include <string.h>

#define AGAIN_MS    3000            /* a second reset within this long asks for setup */
#define SHIFT_MS    60000

/* was reset pressed twice? The mark lives in flash: RAM need not outlast the reset button. */
static int pressed_twice(void)
{
    char *mark = store_get("boot", NULL);
    int twice = mark && mark[0] == '1';
    free(mark);
    store_put("boot", twice ? "0" : "1", 1);
    return twice;
}

void app_main(void)
{
    store_init();
    board_init();
    int setup = pressed_twice(), marked = !setup, held = 0, ready = 0, open = 0;
    int screen = board_oled_start(), shift = 0, draw = 1;
    char *state = NULL, *net = NULL;
    static uint8_t picture[WV_OLED_BYTES];
    wv_usb_start();
    pedal_task_start();
    TickType_t started = xTaskGetTickCount();
    if (setup)
        pedal_call("net.setup", "[1]");
    for (;;) {
        struct report_msg m;
        while (pedal_report(&m)) {
            struct wv_jv *v = wv_jparse(m.text, strlen(m.text));
            if (m.kind == REPORT_STATE) {
                ready = wv_jget(v, "preset") && wv_jget(v, "preset")->type != WJ_NULL;
            } else if (m.kind == REPORT_NET) {
                const struct wv_jv *s = wv_jget(v, "setup");
                open = s && s->num != 0;
            }
            wv_jfree(v);
            if (m.kind == REPORT_STATE || m.kind == REPORT_NET) {
                char **last = m.kind == REPORT_STATE ? &state : &net;
                free(*last);
                *last = m.text;             /* kept for the screen */
                draw = 1;
            } else {
                free(m.text);
            }
        }
        int now_shift = (int)((xTaskGetTickCount() - started) / pdMS_TO_TICKS(SHIFT_MS)) % 4;
        if (screen && (draw || now_shift != shift)) {
            shift = now_shift;
            draw = 0;
            wv_oled_draw(picture, state, net, shift);
            board_oled_show(picture);
        }
        if (marked && xTaskGetTickCount() - started >= pdMS_TO_TICKS(AGAIN_MS)) {
            marked = 0;
            store_put("boot", "0", 1);
        }
        int down = board_button();
        if (down && !held)
            pedal_call("net.setup", "[1]");
        held = down;
        board_light(open ? LIGHT_SETUP : ready ? LIGHT_READY : LIGHT_SEARCHING);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
