#include "vpedal.h"
#include "wv_umidi.h"
#include "app/app.h"
#include "host/host.h"
#include "platform/audio.h"
#include <string.h>

#define MIDI_OUT    0x03
#define MIDI_IN     0x83
#define QUEUE       128

static uint32_t now;
static long audio_done;
static struct wv_umidi_rx rx;
static struct { size_t n; uint8_t d[WV_SYSEX_MAX]; } queue[QUEUE];
static unsigned head, count;

static void queued(void *ctx, const uint8_t *msg, size_t n)
{
    if (count < QUEUE && n <= sizeof queue[0].d) {
        unsigned i = (head + count++) % QUEUE;
        queue[i].n = n;
        memcpy(queue[i].d, msg, n);
    }
}

static void drain(void)
{
    uint8_t b[1024];
    int n;
    while ((n = host_usb_in(MIDI_IN, b, sizeof b)) >= 0)
        wv_umidi_decode(&rx, b, (size_t)n, queued, NULL);
}

void vpedal_run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 1) {
        host_time_advance(1);
        now++;
        long want = (long)((uint64_t)now * 44100 / 1000 / AUDIO_FRAMES);
        host_audio_run((int)(want - audio_done));
        audio_done = want;
        app_step();
        drain();
    }
}

static int send(void *ctx, const uint8_t *msg, size_t n)
{
    uint8_t ev[1024];
    size_t len = wv_umidi_encode(msg, n, ev, sizeof ev);
    if (!len)
        return -1;
    for (size_t off = 0; off < len; off += 64) {
        int k = (int)(len - off < 64 ? len - off : 64), tries = 0;
        while (host_usb_out(MIDI_OUT, ev + off, k) < 0) {
            if (++tries > 2000)
                return -1;
            vpedal_run(1);
        }
    }
    return 0;
}

static int recv(void *ctx, uint8_t *sysex, size_t max, uint32_t timeout_ms)
{
    drain();
    for (uint32_t t = 0; !count && t < timeout_ms; t++)
        vpedal_run(1);
    if (!count)
        return 0;
    size_t n = queue[head].n;
    if (n > max)
        n = 0;
    memcpy(sysex, queue[head].d, n);
    head = (head + 1) % QUEUE;
    count--;
    return (int)n;
}

static uint32_t now_ms(void *ctx) { return now; }
static void sleep_ms(void *ctx, uint32_t ms) { vpedal_run(ms); }

void vpedal_port(struct wv_port *p)
{
    *p = (struct wv_port){ NULL, send, recv, now_ms, sleep_ms };
}

static int control(uint8_t type, uint8_t request, uint16_t value)
{
    uint8_t setup[8] = { type, request, (uint8_t)value, (uint8_t)(value >> 8) };
    return host_usb_control(setup, NULL, NULL, 0);
}

int vpedal_start(const char *firmware)
{
    if (host_flash_load_firmware(firmware))
        return -1;
    host_flash_practice();
    app_init();
    vpedal_run(300);
    host_usb_reset();
    if (control(0x00, 5 /* SET_ADDRESS */, 1) || control(0x00, 9 /* SET_CONFIGURATION */, 1))
        return -1;
    vpedal_run(300);
    drain();
    head = count = 0;
    return 0;
}
