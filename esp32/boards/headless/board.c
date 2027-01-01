#include "board.h"
#include "pins.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include <string.h>

/* The pins are the board's own (boards/<name>/pins.h). -1 = not fitted. */
#define TIMEOUT 100             /* ms */

static i2c_master_dev_handle_t oled;

static void set(int pin, int lit)
{
    if (pin >= 0)
        gpio_set_level(pin, lit ? LIGHT_LEVEL : !LIGHT_LEVEL);
}

void board_init(void)
{
    const int lights[] = { PIN_RED, PIN_GREEN, PIN_BLUE };
    for (int i = 0; i < 3; i++)
        if (lights[i] >= 0) {
            gpio_reset_pin(lights[i]);
            gpio_set_direction(lights[i], GPIO_MODE_OUTPUT);
        }
    if (PIN_BUTTON >= 0) {
        gpio_reset_pin(PIN_BUTTON);
        gpio_set_direction(PIN_BUTTON, GPIO_MODE_INPUT);
        gpio_set_pull_mode(PIN_BUTTON, GPIO_PULLUP_ONLY);
    }
    board_light(LIGHT_OFF);
}

void board_light(enum light l)
{
    set(PIN_RED, l == LIGHT_SEARCHING);
    set(PIN_GREEN, l == LIGHT_READY);
    set(PIN_BLUE, l == LIGHT_SETUP);
}

int board_button(void)
{
    return PIN_BUTTON >= 0 && !gpio_get_level(PIN_BUTTON);
}

int board_oled_start(void)
{
    const i2c_master_bus_config_t config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,   /* the module has its own as well */
    };
    i2c_master_bus_handle_t bus;
    if (PIN_SDA < 0 || PIN_SCL < 0)
        return 0;
    if (i2c_new_master_bus(&config, &bus) != ESP_OK)
        return 0;
    for (uint16_t address = 0x3C; address <= 0x3D && !oled; address++) {
        const i2c_device_config_t device = { .device_address = address, .scl_speed_hz = 400000 };
        if (i2c_master_probe(bus, address, TIMEOUT) == ESP_OK)
            i2c_master_bus_add_device(bus, &device, &oled);
    }
    if (!oled)
        return 0;
    /* commands, each after a 0x00: off, clock, 64 lines, offset 0, first line 0, charge pump on, rows written one
       page after another, turned the usual way up, pins, contrast, precharge, common level, from memory, not
       inverted, on */
    static const uint8_t start[] = {
        0x00, 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0x7F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF,
    };
    return i2c_master_transmit(oled, start, sizeof start, TIMEOUT) == ESP_OK;
}

void board_oled_show(const uint8_t *fb)
{
    static const uint8_t window[] = { 0x00, 0x21, 0, 127, 0x22, 0, 7 };     /* the whole screen */
    static uint8_t data[1 + 1024] = { 0x40 };
    if (!oled || i2c_master_transmit(oled, window, sizeof window, TIMEOUT) != ESP_OK)
        return;
    memcpy(data + 1, fb, 1024);
    i2c_master_transmit(oled, data, sizeof data, TIMEOUT);
}
