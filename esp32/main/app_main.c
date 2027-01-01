/*
 * The box's start (specs/011-esp32-bridge): the screen on this task, the pedal on its own.
 */
#include "board.h"
#include "net.h"
#include "pedal_task.h"
#include "picture.h"
#include "store.h"
#include "ui.h"
#include "wv_usb.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "waveod";

static void keep_screen(const char *json)
{
    store_put("screen", json, strlen(json));
}

void app_main(void)
{
    store_init();
    board_init();
    board_display_init();
    wv_usb_start();
    pedal_task_start();
    board_filter(picture_apply);
    static const struct ui_hooks hooks = { board_backlight, keep_screen, net_used };
    ui_init(pedal_call, &hooks);
    char *kept = store_get("screen", NULL);
    ui_settings(kept);
    free(kept);
    lv_refr_now(NULL);
    board_backlight(1);                     /* lit once there is a picture */
    ESP_LOGI(TAG, "screen up");
    for (;;) {
        struct report_msg m;
        while (pedal_report(&m)) {
            if (m.kind == REPORT_STATE)
                ui_state(m.text);
            else if (m.kind == REPORT_PRESETS)
                ui_presets(m.text);
            else if (m.kind == REPORT_NET)
                ui_net(m.text);
            else if (m.kind == REPORT_NETWORKS)
                ui_networks(m.text);
            else
                ui_message(m.text);
            free(m.text);
        }
        uint32_t wait = lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(wait < 5 ? 5 : wait > 30 ? 30 : wait));
    }
}
