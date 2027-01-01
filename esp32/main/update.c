#include "update.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include <string.h>

/* the image's header, its first segment's, and the description that starts that segment */
#define DESCRIBED   (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t))

static const char *TAG = "update";
extern const char page_start[] asm("_binary_update_html_start");
extern const char page_end[] asm("_binary_update_html_end");
static const esp_partition_t *slot;
static esp_ota_handle_t handle;
static uint8_t first[DESCRIBED];
static size_t had;

static int begin(void *ctx, size_t size)
{
    slot = esp_ota_get_next_update_partition(NULL);
    if (!slot || size < DESCRIBED || size > slot->size)
        return -1;
    had = 0;
    esp_err_t err = esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "begin: %s", esp_err_to_name(err));
        return -1;
    }
    ESP_LOGI(TAG, "receiving %u bytes", (unsigned)size);
    return 0;
}

/* an image for another board, or another program altogether, is not written over this one */
static int for_this_box(void)
{
    esp_app_desc_t desc;
    memcpy(&desc, first + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t), sizeof desc);
    return first[0] == ESP_IMAGE_HEADER_MAGIC && desc.magic_word == ESP_APP_DESC_MAGIC_WORD &&
           !strncmp(desc.project_name, esp_app_get_description()->project_name, sizeof desc.project_name);
}

static int put(void *ctx, const void *data, size_t n)
{
    const uint8_t *d = data;
    if (had < DESCRIBED) {
        size_t k = DESCRIBED - had < n ? DESCRIBED - had : n;
        memcpy(first + had, d, k);
        had += k;
        d += k;
        n -= k;
        if (had < DESCRIBED)
            return 0;
        if (!for_this_box() || esp_ota_write(handle, first, DESCRIBED) != ESP_OK) {
            ESP_LOGW(TAG, "not an image for this box");
            return -1;
        }
    }
    return !n || esp_ota_write(handle, d, n) == ESP_OK ? 0 : -1;
}

static void restart(void *arg)
{
    esp_restart();
}

static int end(void *ctx, int complete)
{
    static esp_timer_handle_t timer;
    if (!complete) {
        esp_ota_abort(handle);
        return -1;
    }
    esp_err_t err = esp_ota_end(handle);        /* checks the whole image */
    if (err == ESP_OK)
        err = esp_ota_set_boot_partition(slot);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "install: %s", esp_err_to_name(err));
        return -1;
    }
    ESP_LOGI(TAG, "installed, restarting");
    const esp_timer_create_args_t args = { .callback = restart, .name = "restart" };
    if (!timer && esp_timer_create(&args, &timer) == ESP_OK)
        esp_timer_start_once(timer, 2000 * 1000);       /* the answer gets out first */
    return 0;
}

const struct wv_update *update_sink(void)
{
    static struct wv_update sink = { .begin = begin, .write = put, .end = end };
    sink.page = page_start;
    sink.page_len = (size_t)(page_end - page_start);
    return &sink;
}

void update_confirm(void)
{
    esp_ota_mark_app_valid_cancel_rollback();
}
