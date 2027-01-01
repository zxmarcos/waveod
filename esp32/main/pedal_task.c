#include "pedal_task.h"
#include "net.h"
#include "store.h"
#include "update.h"
#include "wv_box.h"
#include "wv_text.h"
#include "wv_usb.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATE_MS    300
#define RETRY_MS    2000
#define PROVEN_MS   5000                /* up this long, a new image is kept: before a person presses reset */
#define LANGUAGE    40                  /* the pedal's setting: the screen follows it */

struct request {
    char name[20], args[256];      /* the longest: a network's name and password */
};

static const char *TAG = "pedal";
static QueueHandle_t requests, reports;
static struct wv_box box;

static void report(enum report kind, const char *text)
{
    struct report_msg m = { kind, strdup(text) };
    if (m.text && !xQueueSend(reports, &m, pdMS_TO_TICKS(100)))
        free(m.text);
}

static void language(void)
{
    static const char *const codes[] = { "en", "pt-BR", "es", "de", "it" };     /* i18n/languages.json */
    struct wv_err e = { 0 };
    float v = 0;
    if (!wv_setting(&box.pedal, LANGUAGE, &v, &e) && v >= 0 && v < 5)
        wv_text_language(codes[(int)v]);
}

static void run(const struct request *r)
{
    struct wv_jv *args = wv_jparse(r->args, strlen(r->args));
    struct wv_w w = { 0 };
    struct wv_err e = { 0 };
    if (!strncmp(r->name, "net.", 4)) {
        ESP_LOGI(TAG, "%s", r->name);                   /* never its arguments: a password may be in them */
        net_call(r->name + 4, args);
        wv_jfree(args);
        return;
    }
    ESP_LOGI(TAG, "%s %s", r->name, r->args);
    if (wv_call(&box, r->name, args, &w, &e)) {
        char text[200];
        wv_text(e.key, e.name, e.value, text, sizeof text);
        ESP_LOGW(TAG, "%s: %s", r->name, text);
        report(REPORT_MESSAGE, text);
    } else if (!strcmp(r->name, "presets") && !w.err) {
        report(REPORT_PRESETS, w.p);
    }
    wv_w_free(&w);
    wv_jfree(args);
}

/* internal memory is what runs short: the log says how much is left */
static void memory(void)
{
    ESP_LOGI(TAG, "internal memory: %u free, %u in one piece, %u at the lowest",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
}

static void task(void *arg)
{
    struct wv_port port;
    char *last = NULL, *last_net = NULL;
    TickType_t state_at = 0, tried_at = 0, net_at = 0, memory_at = 0;
    int proven = 0;
    TickType_t started = xTaskGetTickCount();
    wv_usb_port(&port);
    wv_box_init(&box, &port, store_box());
    net_start(&box);
    for (;;) {
        struct request r;
        int asked = xQueueReceive(requests, &r, pdMS_TO_TICKS(10));
        TickType_t now = xTaskGetTickCount();
        if (!wv_usb_connected()) {
            if (box.phase != WV_SEARCHING)
                wv_box_lost(&box);
        } else if (box.phase != WV_CONNECTED && now - tried_at >= pdMS_TO_TICKS(RETRY_MS)) {
            tried_at = now;
            wv_box_connect(&box);
            if (box.phase == WV_CONNECTED) {
                ESP_LOGI(TAG, "connected: waveod %s, protocol %u", box.version, box.protocol);
                language();
            }
        }
        if (asked)
            run(&r);
        net_poll();
        if (!proven && now - started >= pdMS_TO_TICKS(PROVEN_MS)) {
            proven = 1;
            update_confirm();
        }
        if (now - memory_at >= pdMS_TO_TICKS(10000)) {
            memory_at = now;
            memory();
        }
        struct wv_w n = { 0 };
        if (net_networks(&n) && !n.err)
            report(REPORT_NETWORKS, n.p);
        wv_w_free(&n);
        if (asked || now - net_at >= pdMS_TO_TICKS(STATE_MS)) {
            struct wv_w w = { 0 };
            net_at = now;
            net_status(&w);
            if (!w.err && (!last_net || strcmp(last_net, w.p))) {
                report(REPORT_NET, w.p);
                free(last_net);
                last_net = w.p;
                w.p = NULL;
            }
            wv_w_free(&w);
        }
        if (asked || xTaskGetTickCount() - state_at >= pdMS_TO_TICKS(STATE_MS)) {
            struct wv_w w = { 0 };
            state_at = xTaskGetTickCount();
            wv_live_state(&box, &w);
            if (!w.err && (!last || strcmp(last, w.p))) {
                report(REPORT_STATE, w.p);
                net_used();                         /* a footswitch or a knob on the pedal counts too */
                free(last);
                last = w.p;
                w.p = NULL;
            }
            wv_w_free(&w);
        }
    }
}

void pedal_call(const char *name, const char *args)
{
    struct request r;
    snprintf(r.name, sizeof r.name, "%s", name);
    snprintf(r.args, sizeof r.args, "%s", args);
    if (!xQueueSend(requests, &r, 0))
        ESP_LOGW(TAG, "busy: %s dropped", name);
}

int pedal_report(struct report_msg *out)
{
    return xQueueReceive(reports, out, 0);
}

void pedal_task_start(void)
{
    requests = xQueueCreate(8, sizeof(struct request));
    reports = xQueueCreate(8, sizeof(struct report_msg));
    ESP_ERROR_CHECK(requests && reports ? ESP_OK : ESP_ERR_NO_MEM);
    xTaskCreate(task, "pedal", 16384, NULL, 5, NULL);
}
