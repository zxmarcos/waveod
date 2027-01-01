#include "picture.h"

static uint8_t red[32], green[64], blue[32];
static int plain = 1;

void picture_set(int brightness, int warmth)
{
    /* what is left of green and blue, percent: less blue first */
    static const int greens[PICTURE_WARMTHS] = { 100, 95, 90, 84 }, blues[PICTURE_WARMTHS] = { 100, 85, 70, 55 };
    int b = brightness < 20 ? 20 : brightness > 100 ? 100 : brightness;
    int w = warmth < 0 ? 0 : warmth >= PICTURE_WARMTHS ? PICTURE_WARMTHS - 1 : warmth;
    for (int i = 0; i < 32; i++) {
        red[i] = (uint8_t)((i * b + 50) / 100);
        blue[i] = (uint8_t)((i * b * blues[w] + 5000) / 10000);
    }
    for (int i = 0; i < 64; i++)
        green[i] = (uint8_t)((i * b * greens[w] + 5000) / 10000);
    plain = b == 100 && !w;
}

void picture_apply(uint16_t *p, size_t n)
{
    for (size_t i = 0; !plain && i < n; i++)
        p[i] = (uint16_t)(red[p[i] >> 11] << 11 | green[(p[i] >> 5) & 63] << 5 | blue[p[i] & 31]);
}
