#include "store.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stdlib.h>
#include <string.h>

#define SPACE "waveod"

static const char *TAG = "store";

void store_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void *store_get(const char *name, size_t *n)
{
    nvs_handle_t h;
    size_t size = 0;
    char *out = NULL;
    if (nvs_open(SPACE, NVS_READONLY, &h) != ESP_OK)
        return NULL;
    if (nvs_get_blob(h, name, NULL, &size) == ESP_OK && (out = calloc(1, size + 1)) &&
        nvs_get_blob(h, name, out, &size) != ESP_OK) {
        free(out);
        out = NULL;
    }
    nvs_close(h);
    if (n)
        *n = out ? size : 0;
    return out;
}

int store_put(const char *name, const void *data, size_t n)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(SPACE, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_blob(h, name, data, n);
        if (err == ESP_OK)
            err = nvs_commit(h);
        nvs_close(h);
    }
    if (err != ESP_OK)
        ESP_LOGE(TAG, "%s not kept: %s", name, esp_err_to_name(err));
    return err == ESP_OK ? 0 : -1;
}

void store_erase(void)
{
    nvs_flash_deinit();
    ESP_ERROR_CHECK(nvs_flash_erase());
}

static char *load(void *ctx, const char *name)
{
    return store_get(name, NULL);
}

static int save(void *ctx, const char *name, const char *data)
{
    return store_put(name, data, strlen(data));
}

const struct wv_store *store_box(void)
{
    static const struct wv_store store = { NULL, load, save };
    return &store;
}
