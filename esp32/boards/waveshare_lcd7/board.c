/*
 * Pins and timings from Waveshare's ESP-IDF example (examples/ESP-IDF/09_lvgl_v9_demo).
 */
#include "board.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SDA             8
#define SCL             9
#define TOUCH_INT       4
#define W               800
#define H               480
#define DRAW_LINES      48

/* the CH422G takes each of its registers at an address of its own */
#define CH422G_MODE     0x24
#define CH422G_OUT      0x38
#define MODE_OUTPUTS    0x01
/* EXIO1 touch reset, 2 backlight, 3 panel reset, 4 SD card select, 5 USB (low) or CAN (high): always low here */
#define OUT_RESET       0x18                /* touch held in reset, backlight off */
#define OUT_RUN         0x1A
#define OUT_LIT         0x1E

#define GT911_STATUS    0x814E
#define GT911_POINT1    0x814F

static const char *TAG = "board";
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t expander_mode, expander_out, touch;
static esp_lcd_panel_handle_t panel;

static i2c_master_dev_handle_t device(uint8_t address, uint32_t hz)
{
    const i2c_device_config_t config = { .device_address = address, .scl_speed_hz = hz };
    i2c_master_dev_handle_t dev;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &config, &dev));
    return dev;
}

static void put(i2c_master_dev_handle_t dev, uint8_t value)
{
    esp_err_t err = i2c_master_transmit(dev, &value, 1, 100);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "expander: %s", esp_err_to_name(err));
}

void board_init(void)
{
    const i2c_master_bus_config_t config = {
        .i2c_port = -1, .sda_io_num = SDA, .scl_io_num = SCL, .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&config, &bus));
    expander_mode = device(CH422G_MODE, 100000);
    expander_out = device(CH422G_OUT, 100000);
    put(expander_mode, MODE_OUTPUTS);

    /* the GT911 takes its address from INT as reset ends: low = 0x5D */
    gpio_set_direction(TOUCH_INT, GPIO_MODE_OUTPUT);
    put(expander_out, OUT_RESET);
    gpio_set_level(TOUCH_INT, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    put(expander_out, OUT_RUN);
    vTaskDelay(pdMS_TO_TICKS(200));
    gpio_set_direction(TOUCH_INT, GPIO_MODE_INPUT);
}

void board_backlight(int on)
{
    put(expander_out, on ? OUT_LIT : OUT_RUN);
}

static void (*filtering)(uint16_t *rgb565, size_t n);

void board_filter(void (*filter)(uint16_t *rgb565, size_t n))
{
    filtering = filter;
}

static esp_err_t touch_read(uint16_t reg, uint8_t *out, size_t n)
{
    uint8_t at[2] = { (uint8_t)(reg >> 8), (uint8_t)reg };
    return i2c_master_transmit_receive(touch, at, 2, out, n, 20);
}

static void read_touch(lv_indev_t *indev, lv_indev_data_t *data)
{
    static int x, y, down;
    uint8_t status = 0, p[5];
    if (touch && touch_read(GT911_STATUS, &status, 1) == ESP_OK && (status & 0x80)) {
        down = (status & 0x0F) != 0;
        if (down && touch_read(GT911_POINT1, p, sizeof p) == ESP_OK) {       /* {id, x lo, x hi, y lo, y hi} */
            x = p[1] | p[2] << 8;
            y = p[3] | p[4] << 8;
        }
        uint8_t clear[3] = { GT911_STATUS >> 8, GT911_STATUS & 0xFF, 0 };
        i2c_master_transmit(touch, clear, sizeof clear, 20);
    }
    data->point.x = x;                      /* between two reports the last one stands */
    data->point.y = y;
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void flush(lv_display_t *display, const lv_area_t *a, uint8_t *pixels)
{
    if (filtering)
        filtering((uint16_t *)pixels, (size_t)lv_area_get_size(a));
    esp_lcd_panel_draw_bitmap(panel, a->x1, a->y1, a->x2 + 1, a->y2 + 1, pixels);
    lv_display_flush_ready(display);        /* the driver has copied it */
}

static uint32_t tick(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void panel_init(void)
{
    const esp_lcd_rgb_panel_config_t config = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .data_width = 16,
        .bits_per_pixel = 16,
        .num_fbs = 1,
        .bounce_buffer_size_px = W * 10,
        .psram_trans_align = 64,
        .hsync_gpio_num = 46, .vsync_gpio_num = 3, .de_gpio_num = 5, .pclk_gpio_num = 7, .disp_gpio_num = -1,
        /* B3..B7, G2..G7, R3..R7 */
        .data_gpio_nums = { 14, 38, 18, 17, 10, 39, 0, 45, 48, 47, 21, 1, 2, 42, 41, 40 },
        .timings = {
            .pclk_hz = 16 * 1000 * 1000, .h_res = W, .v_res = H,
            .hsync_pulse_width = 4, .hsync_back_porch = 8, .hsync_front_porch = 8,
            .vsync_pulse_width = 4, .vsync_back_porch = 8, .vsync_front_porch = 8,
            .flags.pclk_active_neg = 1,
        },
        .flags.fb_in_psram = 1,
    };
    ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
}

void board_display_init(void)
{
    panel_init();
    for (uint8_t address = 0x5D; address; address = address == 0x5D ? 0x14 : 0)
        if (i2c_master_probe(bus, address, 100) == ESP_OK) {
            touch = device(address, 400000);
            ESP_LOGI(TAG, "touch controller at %02x", address);
            break;
        }
    if (!touch)
        ESP_LOGE(TAG, "no touch controller");

    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(W, H);
    /* in PSRAM: the CPU copies it into the panel's picture, and Wi-Fi, USB and TLS need the internal memory */
    void *draw = heap_caps_malloc(W * DRAW_LINES * 2, MALLOC_CAP_SPIRAM);
    ESP_ERROR_CHECK(draw ? ESP_OK : ESP_ERR_NO_MEM);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, draw, NULL, W * DRAW_LINES * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, read_touch);
}
