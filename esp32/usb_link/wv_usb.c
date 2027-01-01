#include "wv_usb.h"
#include "wv_umidi.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/message_buffer.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "usb/usb_host.h"
#include <string.h>

static const char *TAG = "usb";

#define IN_TRANSFERS    4
#define QUEUE_BYTES     (48 * 1024)         /* more than the longest reply as SysEx packets */
#define MPS_MAX         64                  /* full speed bulk */
#define OUT_WAIT_MS     500

static struct {
    usb_host_client_handle_t client;
    usb_device_handle_t dev;
    usb_transfer_t *in[IN_TRANSFERS], *out;
    uint8_t ep_in, ep_out, intf;
    volatile bool ready, gone;
    int in_flight;                          /* IN transfers not yet given back: the client task's */
    uint8_t new_address;
    struct wv_umidi_rx rx;
    MessageBufferHandle_t queue;
    SemaphoreHandle_t lock, sent;           /* lock: the OUT transfer and the teardown */
} u;

static void queued(void *ctx, const uint8_t *msg, size_t n)
{
    if (!xMessageBufferSend(u.queue, msg, n, 0))
        ESP_LOGW(TAG, "queue full: %u bytes lost", (unsigned)n);
}

static void in_done(usb_transfer_t *t)
{
    if (t->status == USB_TRANSFER_STATUS_COMPLETED && u.ready) {
        wv_umidi_decode(&u.rx, t->data_buffer, (size_t)t->actual_num_bytes, queued, NULL);
        if (usb_host_transfer_submit(t) == ESP_OK)
            return;
    }
    if (t->status != USB_TRANSFER_STATUS_COMPLETED && t->status != USB_TRANSFER_STATUS_CANCELED &&
        t->status != USB_TRANSFER_STATUS_NO_DEVICE)
        ESP_LOGW(TAG, "IN transfer ended with status %d", (int)t->status);
    u.in_flight--;
}

static void out_done(usb_transfer_t *t)
{
    xSemaphoreGive(u.sent);
}

/* the MIDIStreaming interface and its two bulk endpoints */
static bool find_midi(const usb_config_desc_t *cfg, uint16_t *mps_in, uint16_t *mps_out)
{
    int offset = 0;
    const usb_standard_desc_t *d = (const usb_standard_desc_t *)cfg;
    bool midi = false;
    u.ep_in = u.ep_out = 0;
    while ((d = usb_parse_next_descriptor(d, cfg->wTotalLength, &offset))) {
        if (d->bDescriptorType == USB_B_DESCRIPTOR_TYPE_INTERFACE) {
            const usb_intf_desc_t *i = (const usb_intf_desc_t *)d;
            midi = i->bInterfaceClass == USB_CLASS_AUDIO && i->bInterfaceSubClass == 3 && !i->bAlternateSetting;
            if (midi)
                u.intf = i->bInterfaceNumber;
        } else if (midi && d->bDescriptorType == USB_B_DESCRIPTOR_TYPE_ENDPOINT) {
            const usb_ep_desc_t *e = (const usb_ep_desc_t *)d;
            if ((e->bmAttributes & USB_BM_ATTRIBUTES_XFERTYPE_MASK) != USB_BM_ATTRIBUTES_XFER_BULK)
                continue;
            if (e->bEndpointAddress & 0x80) {
                u.ep_in = e->bEndpointAddress;
                *mps_in = e->wMaxPacketSize;
            } else {
                u.ep_out = e->bEndpointAddress;
                *mps_out = e->wMaxPacketSize;
            }
        }
    }
    return u.ep_in && u.ep_out;
}

static void attach(uint8_t address)
{
    static const char *const speeds[] = { "low", "full", "high" };
    const usb_device_desc_t *dd;
    const usb_config_desc_t *cfg;
    usb_device_info_t info;
    uint16_t mps_in = 0, mps_out = 0;
    if (u.dev || usb_host_device_open(u.client, address, &u.dev) != ESP_OK)
        return;
    if (usb_host_device_info(u.dev, &info) != ESP_OK || usb_host_get_device_descriptor(u.dev, &dd) != ESP_OK ||
        usb_host_get_active_config_descriptor(u.dev, &cfg) != ESP_OK)
        goto close;
    ESP_LOGI(TAG, "device %04x:%04x at %s speed, configuration of %u bytes", dd->idVendor, dd->idProduct,
             info.speed <= USB_SPEED_HIGH ? speeds[info.speed] : "?", cfg->wTotalLength);
    if (!find_midi(cfg, &mps_in, &mps_out)) {
        ESP_LOGW(TAG, "no MIDI port: the pedal's USB mode must be 6-In 4-Out");
        goto close;
    }
    ESP_LOGI(TAG, "MIDI interface %u: IN %02x (%u bytes), OUT %02x (%u bytes)", u.intf, u.ep_in, mps_in, u.ep_out,
             mps_out);
    if (mps_in > MPS_MAX || mps_out != MPS_MAX) {
        ESP_LOGW(TAG, "endpoints too large for this board: the pedal needs the full speed firmware change");
        goto close;
    }
    esp_err_t err = usb_host_interface_claim(u.client, u.dev, u.intf, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "claim failed: %s", esp_err_to_name(err));
        goto close;
    }
    u.rx.len = 0;
    u.rx.in = 0;
    xMessageBufferReset(u.queue);
    u.gone = false;
    u.ready = true;
    for (int i = 0; i < IN_TRANSFERS; i++) {
        u.in[i]->device_handle = u.dev;
        u.in[i]->bEndpointAddress = u.ep_in;
        u.in[i]->callback = in_done;
        u.in[i]->num_bytes = mps_in;
        if (usb_host_transfer_submit(u.in[i]) == ESP_OK)
            u.in_flight++;
    }
    return;
close:
    usb_host_device_close(u.client, u.dev);
    u.dev = NULL;
}

/* after the cable went: once every transfer is back */
static void detach(void)
{
    xSemaphoreTake(u.lock, portMAX_DELAY);
    usb_host_interface_release(u.client, u.dev, u.intf);
    usb_host_device_close(u.client, u.dev);
    u.dev = NULL;
    u.gone = false;
    xSemaphoreGive(u.lock);
    ESP_LOGI(TAG, "device gone");
}

static void client_event(const usb_host_client_event_msg_t *m, void *arg)
{
    if (m->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        u.new_address = m->new_dev.address;
    } else if (m->event == USB_HOST_CLIENT_EVENT_DEV_GONE && u.dev == m->dev_gone.dev_hdl) {
        u.ready = false;
        u.gone = true;
        usb_host_endpoint_halt(u.dev, u.ep_in);
        usb_host_endpoint_flush(u.dev, u.ep_in);
    }
}

static void client_task(void *arg)
{
    const usb_host_client_config_t config = {
        .max_num_event_msg = 8,
        .async = { .client_event_callback = client_event },
    };
    ESP_ERROR_CHECK(usb_host_client_register(&config, &u.client));
    for (;;) {
        usb_host_client_handle_events(u.client, pdMS_TO_TICKS(100));
        if (u.gone && !u.in_flight)
            detach();
        if (u.new_address && !u.dev) {
            attach(u.new_address);
            u.new_address = 0;
        }
    }
}

static void library_task(void *arg)
{
    const usb_host_config_t config = { .intr_flags = ESP_INTR_FLAG_LEVEL1 };
    ESP_ERROR_CHECK(usb_host_install(&config));
    xTaskNotifyGive(arg);
    for (;;) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
    }
}

/* one packet per OUT transfer: the pedal reads them so (usb-full-speed) */
static int port_send(void *ctx, const uint8_t *msg, size_t n)
{
    static uint8_t events[1024];
    int rc = -1;
    xSemaphoreTake(u.lock, portMAX_DELAY);
    size_t len = u.ready ? wv_umidi_encode(msg, n, events, sizeof events) : 0;
    for (size_t off = 0; off < len; off += MPS_MAX) {
        size_t k = len - off < MPS_MAX ? len - off : MPS_MAX;
        memcpy(u.out->data_buffer, events + off, k);
        u.out->device_handle = u.dev;
        u.out->bEndpointAddress = u.ep_out;
        u.out->callback = out_done;
        u.out->num_bytes = (int)k;
        xSemaphoreTake(u.sent, 0);
        if (usb_host_transfer_submit(u.out) != ESP_OK)
            goto out;
        if (!xSemaphoreTake(u.sent, pdMS_TO_TICKS(OUT_WAIT_MS))) {
            ESP_LOGW(TAG, "the pedal takes no data");
            usb_host_endpoint_halt(u.dev, u.ep_out);
            usb_host_endpoint_flush(u.dev, u.ep_out);
            xSemaphoreTake(u.sent, pdMS_TO_TICKS(OUT_WAIT_MS));
            usb_host_endpoint_clear(u.dev, u.ep_out);
            goto out;
        }
        if (u.out->status != USB_TRANSFER_STATUS_COMPLETED)
            goto out;
    }
    rc = len ? 0 : -1;
out:
    xSemaphoreGive(u.lock);
    return rc;
}

static int port_recv(void *ctx, uint8_t *sysex, size_t max, uint32_t timeout_ms)
{
    if (!u.ready)
        return -1;
    return (int)xMessageBufferReceive(u.queue, sysex, max, pdMS_TO_TICKS(timeout_ms));
}

static uint32_t port_now(void *ctx)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void port_sleep(void *ctx, uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

bool wv_usb_connected(void)
{
    return u.ready;
}

void wv_usb_port(struct wv_port *port)
{
    *port = (struct wv_port){ NULL, port_send, port_recv, port_now, port_sleep };
}

void wv_usb_start(void)
{
    u.queue = xMessageBufferCreateWithCaps(QUEUE_BYTES, MALLOC_CAP_SPIRAM);
    u.lock = xSemaphoreCreateMutex();
    u.sent = xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(u.queue && u.lock && u.sent ? ESP_OK : ESP_ERR_NO_MEM);
    for (int i = 0; i < IN_TRANSFERS; i++)
        ESP_ERROR_CHECK(usb_host_transfer_alloc(MPS_MAX, 0, &u.in[i]));
    ESP_ERROR_CHECK(usb_host_transfer_alloc(MPS_MAX, 0, &u.out));
    xTaskCreate(library_task, "usb_lib", 4096, xTaskGetCurrentTaskHandle(), 6, NULL);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    xTaskCreate(client_task, "usb_midi", 4096, NULL, 7, NULL);
}
