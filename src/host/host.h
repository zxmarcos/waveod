/*
 * PC simulator back end: controls driven by a script, frame buffer saved as PNG, flash built from a
 * firmware update file (.bin). Time is virtual and only moves when the script says so, which makes the
 * screenshots reproducible.
 */
#pragma once

#include <stdint.h>

/* flash */
int host_flash_load_firmware(const char *path);
uint8_t *host_flash_image(void);                /* the whole 8 MB image (created erased when needed) */
extern uint32_t host_flash_erases, host_flash_programs;
/* the next N programs fail, and write nothing, as a worn page would (the tests' fault injection: test_editor.c's
   delete asks what the pedal answers when the flash refuses it); 0 = none */
extern int host_flash_fail_programs;

/* the firmware update's calls (flash_update_erase / flash_update_program): what flash_lock_state answers (they
   want FLASH_LOCK_ON), the operations so far, and the faults the tests ask for: host_flash_cut = n cuts the power
   in the n-th operation from now (left half done, an erase with its first bytes still there; it and all the later
   ones fail, host_flash_dead says so),
   host_flash_fail = n makes only the n-th fail */
extern int host_flash_lock, host_flash_cut, host_flash_fail, host_flash_dead;
extern uint32_t host_flash_update_ops, host_flash_block_erases;

/* the PC editor asked for the bootloader (plat_enter_bootloader) */
extern int host_bootloader_requests;
extern int host_restarts;                       /* and for a plain restart (plat_restart) */

/* time */
void host_time_advance(uint32_t ms);

/* controls */
void host_buttons_set(uint32_t mask, int pressed);
void host_encoder_turn(int enc, int detents);
void host_pot_set(int pot, uint16_t value);
void host_touch_set(int pressed, int x, int y);

/* display */
int host_display_save_png(const char *path);
const uint32_t *host_display_pixels(void);       /* the shown frame buffer, DISPLAY_W x DISPLAY_H */

/* audio: run the registered callback for `blocks` silent blocks */
void host_audio_run(int blocks);
void host_audio_tone(int input, double hz, double level);  /* 0 guitar, 1 FX return, 2 AUX IN; 0 Hz = silence */
int host_audio_send(const char *path);                      /* the FX send into a file, float32 */
/* a WAV file on the guitar input from now on, its first channel at gain_db (0 dB: full scale = what full scale on
   USB playback channel 3, the re-amping, brings into the chain); 0 / "" = none, -1 = not read */
int host_audio_wav(const char *path, double gain_db);
/* the outputs (L, R) from now on into path as float32 pairs, 1.0 = the converters' full scale; 0 / "" = stop */
int host_audio_out(const char *path);
/* a cable from output word out_word (0 = L, 1 = FX send, 2 = R; -1 = none) to the guitar input (the FX return
   for the send), extra samples beyond the buffers' LAT_BUFFERS */
void host_audio_loop(int out_word, int aux, int extra);

/* USB: the test plays the host (host_usb.c) */
void host_usb_reset(void);
int host_usb_connected(void);
uint8_t host_usb_address(void);
/* a whole control transfer; IN: bytes received into in, OUT: 0; -1 = stalled */
int host_usb_control(const uint8_t setup[8], const uint8_t *out, uint8_t *in, int max);
int host_usb_in(uint8_t ep, uint8_t *buf, int max);           /* the oldest queued IN transfer, -1 = none */
int host_usb_out(uint8_t ep, const uint8_t *data, int len);   /* into the oldest queued OUT transfer */

/* MIDI: bytes into the TRS input, what the TRS output sent, one run of the clock timer (its next interval) */
void host_midi_in(const uint8_t *data, int len);
int host_midi_out(uint8_t *buf, int max);
uint32_t host_midi_clock_tick(void);

/* crash protection: how the previous run ended (safety_last_crash), deliberate test failures asked for */
struct crash_info;
void host_crash_set(const struct crash_info *c);
extern int host_safety_tests;

/* footswitch LEDs: "A=green B=off ..." */
void host_leds_text(char *out, unsigned size);

/* The screen in a window, played by hand until it is closed (host_window.c; Windows). run lets time pass, command
   takes one of the script's commands, its pictures go to dir. */
void host_window(void (*run)(uint32_t ms), void (*command)(const char *cmd), const char *dir, int scale);

/* PNG encoder (RGB, uncompressed deflate) */
int png_write_xrgb(const char *path, const uint32_t *pixels, int w, int h);
