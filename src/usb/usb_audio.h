/*
 * USB audio (UAC 2.0, 44.1 kHz): recording to the computer (IN 0x81) and playback from it (OUT 0x01), after
 * the original (FUN_0003880C class requests, FUN_000369C0 / FUN_000364B8 transfers, FUN_0003678C /
 * FUN_00036284 the audio loop's side).
 *
 * Channels (6-In 4-Out; the 2-In 2-Out configuration carries the first two of each, waveod's 8-In 6-Out two more
 * each way):
 *   recording  1/2 dry guitar or processed (per side, global setting), x record level (+ AUX IN)
 *              3/4 processed, before AUX IN and the computer's playback (+ AUX IN)
 *              5/6 the final mix, as it goes to the outputs before MASTER
 *              7/8 (8-In 6-Out) the USB loop's send: what the USB Loop / USB SND blocks send
 *   playback   1/2 mixed into the output after the effects, x monitor level
 *              3   into the effects chain with the guitar (re-amping), at unity: the computer's volume and mute
 *                  for the pedal apply to 1/2 only (waveod; the original scales 3 too); 4 unused
 *              5/6 (8-In 6-Out) the USB loop's return, to the USB Loop / USB RTN blocks
 * The loop's channels are at unity whatever the computer's volumes and mutes, as playback 3: the blocks' knobs
 * are their levels.
 *
 * Formats: alternate setting 1 = 16-bit (6-In 4-Out, 8-In 6-Out) or 24-bit in 4 bytes (2-In 2-Out), 2 = 24-bit
 * in 4 bytes. The recording endpoint paces itself on the audio clock (5 or 6 frames per microframe, kept around
 * a fill target of the ring), and the host derives the playback rate from it (implicit feedback).
 *
 * Samples cross in "converter units": floats on the 32-bit scale of the converters. The engine's buffers have
 * room for the most channels (8-In 6-Out); a configuration with fewer takes the first ones, and the others of
 * playback read 0.
 */
#pragma once

#include "usb/usb_device.h"
#include <stdint.h>

#define USB_REC_CHANNELS   8
#define USB_PLAY_CHANNELS  6
#define USB_PLAY_REAMP     2                /* playback 3: into the chain (audio_engine.c) */
#define USB_REC_SEND       6                /* recording 7 / 8: the USB loop's send */
#define USB_PLAY_RETURN    4                /* playback 5 / 6: the USB loop's return */

void usb_audio_init(void);
void usb_audio_reset(void);                         /* bus reset / configuration change: streams stopped */
void usb_audio_set_interface(int iface, int alt);
/* a class request to the audio function: IN fills data, returns its length; OUT gets the data stage;
   -1 = stall */
int usb_audio_request(const struct usb_setup *s, uint8_t *data, int len);
void usb_audio_xfer_done(uint8_t ep, const uint8_t *data, uint32_t len, int ok);

/* audio interrupt: `n` frames of the 6 recording channels (interleaved) */
void usb_audio_record(const float *frames, int n);
/* audio interrupt: `n` frames of the 6 playback channels (interleaved, feature unit gains applied);
   0 = nothing is streaming (frames zeroed) */
int usb_audio_play(float *frames, int n);

/* audio interrupt: the computer streams the USB loop's return (8-In 6-Out, playback on) */
int usb_audio_return_live(void);

/* diagnostics */
struct usb_audio_stats {
    uint8_t rec_alt, play_alt;
    uint16_t rec_fill, play_fill;           /* frames waiting in the rings */
    uint32_t rec_packets, play_packets;
    uint32_t rec_short, play_under, play_over;
};
void usb_audio_stats(struct usb_audio_stats *out);
