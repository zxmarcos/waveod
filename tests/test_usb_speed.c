/* The USB stack (src/usb) against the scripted host, at high and at full speed (docs/usb_full_speed.md). Its own
   program: the unit tests fake usb_midi. */
#include "host/host.h"
#include "platform/time.h"
#include "platform/usb.h"
#include "test.h"
#include "usb/usb_audio.h"
#include "usb/usb_desc.h"
#include "usb/usb_device.h"
#include "usb/usb_midi.h"
#include <string.h>

int test_failures, test_checks;

/* ---------------------------------------------------------------- fakes: no audio, no clock */

uint32_t time_ms(void) { return 0; }
void usb_audio_init(void) {}
void usb_audio_reset(void) {}
void usb_audio_set_interface(int iface, int alt) { (void)iface; (void)alt; }
int usb_audio_request(const struct usb_setup *s, uint8_t *data, int len) { (void)s; (void)data; (void)len; return -1; }
void usb_audio_xfer_done(uint8_t ep, const uint8_t *data, uint32_t len, int ok)
{
    (void)ep; (void)data; (void)len; (void)ok;
}

/* ---------------------------------------------------------------- the host's side */

static void check_speed(int high)
{
    const int packet = high ? 512 : 64;
    host_usb_set_speed(high);
    usb_device_init(USB_MODE_6X4);
    host_usb_reset();

    static const uint8_t get_config[8] = { 0x80, 6, 0, 2, 0, 0, 0xff, 0x0f };
    uint8_t d[1024];
    int n = host_usb_control(get_config, 0, d, sizeof d);
    CHECK(n == USB_DESC_CONFIG_6X4_LEN, "speed %d: the configuration is %d bytes", high, n);
    if (high)
        CHECK(!memcmp(d, usb_desc_config_6x4, USB_DESC_CONFIG_6X4_LEN), "high speed: the original's, byte for byte");

    int bulk = 0, changed = 0;
    for (int i = 0; i + 1 < n && d[i]; i += d[i])
        if (d[i + 1] == 5 && (d[i + 3] & 3) == 2) {
            bulk++;
            CHECK((d[i + 4] | d[i + 5] << 8) == packet, "speed %d: endpoint %02x takes %d", high, d[i + 2],
                  d[i + 4] | d[i + 5] << 8);
        }
    for (int i = 0; i < n; i++)
        changed += d[i] != usb_desc_config_6x4[i];
    CHECK(bulk == 2, "two MIDI endpoints, not %d", bulk);
    CHECK(changed == (high ? 0 : 4), "speed %d: %d bytes differ", high, changed);

    static const uint8_t set_config[8] = { 0x00, 9, 1, 0, 0, 0, 0, 0 };
    CHECK(host_usb_control(set_config, 0, 0, 0) == 0, "speed %d: configured", high);

    /* in: one full packet of the host's, taken at once (16 events of a SysEx, 3 bytes each) */
    uint8_t out[64], got[256];
    for (int i = 0; i < 16; i++) {
        out[4 * i] = 0x04;
        memset(out + 4 * i + 1, i + 1, 3);
    }
    CHECK(host_usb_out(USB_EP_MIDI_OUT, out, sizeof out) == 64, "speed %d: the packet is taken", high);
    int r = usb_midi_read(got, sizeof got);
    if (!high)
        CHECK(r == 48, "full speed: its bytes are there without a second packet (%d)", r);

    /* out: a long message arrives whole, in transfers that fit and end short of a packet */
    uint8_t msg[301], back[sizeof msg + 8];
    msg[0] = 0xF0;
    for (int i = 1; i < 300; i++)
        msg[i] = (uint8_t)(i & 0x7f);
    msg[300] = 0xF7;
    CHECK(usb_midi_write(msg, sizeof msg) == 0, "speed %d: queued", high);
    int len = 0, longest = 0;
    uint8_t in[512];
    for (int t = 0; t < 100; t++) {
        int k = host_usb_in(USB_EP_MIDI_IN, in, sizeof in);
        if (k < 0)
            break;
        longest = k > longest ? k : longest;
        for (int i = 0; i + 4 <= k; i += 4) {
            int bytes = (in[i] & 0x0f) == 0x5 ? 1 : (in[i] & 0x0f) == 0x6 ? 2 : 3;
            for (int b = 0; b < bytes && len < (int)sizeof back; b++)
                back[len++] = in[i + 1 + b];
        }
    }
    CHECK(len == (int)sizeof msg && !memcmp(back, msg, sizeof msg), "speed %d: %d bytes back", high, len);
    CHECK(longest < packet, "speed %d: the longest transfer is %d bytes", high, longest);
}

int main(void)
{
    check_speed(1);
    check_speed(0);
    check_speed(1);                         /* back on a computer: nothing stays changed */
    printf("%d checks, %d failed\n", test_checks, test_failures);
    return test_failures != 0;
}
