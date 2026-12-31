/*
 * Audio block processing (runs in the audio interrupt), modelled on the original loop FUN_00031E18:
 *
 *   guitar = (ADC0 R / 2 - ADC0 L / 2) x input level / K     K = 980586112 (the effects' full scale)
 *   FX return = (ADC1 R / 2 - ADC1 L / 2) / K,  AUX IN = -ADC2 L / R x AUX level / K
 *   {guitar, FX return} -> fixed input filter H(z)
 *   io = guitar on both channels, side chain = guitar + FX return -> chain (in place; Cab / IR moved to the
 *   end for the "no cab" outputs) -> preset volume / pan -> global EQ -> + AUX IN -> output filter 1 / H(z)
 *   DAC = { L x MASTER^2 x K, FX send x K (through 1 / H(z) too), R x MASTER^2 x K, 0 }
 * Each jack also has a volume of its own (engine_set_jacks), 1 unless set, and MASTER may turn another output
 * (model/io_volume.h).
 *
 * Effect modules were tuned for this scaling and these filters, so they must stay exactly as in the original.
 * A row of the chain with AUX IN as its source (model/route.h) takes -ADC2 L / R / K, without the AUX level, and
 * AUX IN then leaves the straight path to the outputs.
 * The looper (engine/looper.c) adds its loop before the chain (PRE) or before the global EQ (POST), the drum
 * machine (engine/drums.c) after the global EQ. USB audio (usb/usb_audio.h): playback channel 3 joins the
 * guitar before the chain, 1 / 2 the output after AUX IN; recording taps the dry / processed signal after the
 * preset level and the final mix.
 */
#pragma once

#include "engine/chain.h"
#include "fw/globals_format.h"
#include <stdint.h>

struct engine_stats {
    float in_peak, out_peak;        /* since the last read, 0..1 of the converters' full scale (the ADC after
                                       the input level, the DAC) */
    float preset_rms;               /* since the last read, the highest: the preset's RMS (300 ms), after its
                                       volume and with its spillover tails, before the global EQ, the looper's
                                       POST loop, the drums, AUX IN and MASTER; on the DAC's scale with MASTER at
                                       100 % and the jack's volume at 1 (0 dB = what would reach full scale there) */
    float block_ms, worst_ms;       /* processing time of one block (budget 1.45 ms at 44.1 kHz / 64) */
    float max_ms;                   /* slowest block since start-up (never reset) */
    uint32_t blocks;
    uint32_t overruns;              /* blocks over the 1.25 ms the original allows */
    uint32_t overloads;             /* times the overload guard switched the chain off */
    uint32_t spills;                /* tails handed over (engine_spill) */
    uint32_t spill_cuts;            /* tails cut for a slow block */
    uint32_t runaways;              /* times a chain or a tail gave out no sound but runaway numbers (engine_runaway) */
};

void engine_init(struct chain *chain, uint32_t core_hz);

/* The core clock changed (an overclock): block times count in ms at the new rate. 0 = unknown (kept). */
void engine_set_core_hz(uint32_t core_hz);

/* audio_callback for audio_start() */
void engine_audio(const int32_t *in, int32_t *out, int frames);

/* Stop touching the chain (after a short fade) / start again with a fade in. A suspend also cuts the
   spillover's tails (within a block). */
void engine_suspend(void);
void engine_resume(void);

/* Around a write to the flash (presets, settings): the audio keeps playing, since nothing in it reads the flash
   (the original IR / Clone modules get a copy of their data, chain.c), unless a slot of the chain or of a tail
   could not have its copy: then as engine_suspend / engine_resume. begin returns what end takes. */
int engine_flash_begin(void);
void engine_flash_end(int suspended);

/*
 * Spillover: the delays and reverbs of the preset that was playing ring out while the next one loads and
 * plays (waveod's; the original cuts the sound at every preset change).
 *
 * engine_spill, instead of engine_suspend before loading another preset: `tail` (chain_tail of the running
 * chain, kept untouched until it ends) takes the chain's place in the interrupt from the next block, so the
 * chain is free to load as after a suspend, into the other side of the pools (chain_build_side). The guitar
 * leaves it over 6 ms; once the slots before the delays and reverbs are silent (or after 300 ms) and the new
 * chain runs, only the slots of the tails keep running, with silence in, at the old preset's level, added after
 * the new preset's level. A tail ends after the time set,
 * after 2.5 s of silence, at the next change (faded over 6 ms; engine_spill waits for that, its side of the
 * pools being the one to load), at a suspend, the tuner's mute, when it does not fit beside the new preset
 * (engine_spill_fit), or on blocks over 1.05 ms (the first one ends the drain early, the next cuts the tail; the chain
 * itself goes on). Returns 1 when handed over, 0 when off or the audio is not running (suspend as before).
 */
void engine_set_spill(uint32_t ms);             /* how long a tail may ring; 0 = no spillover */
int engine_spill(struct chain *tail);
/*
 * Before engine_resume, with the next preset loaded in `next`: room for it beside the tail. `next` is measured on a few
 * blocks of silence while the old preset still plays; what does not fit in a block goes first, with nothing overlapping:
 * the slots before the old delays and reverbs fade out (6 ms) and stop, or, when not even the tail fits, the tail does.
 * `shared` = `next` can take the whole tail over (chain_shares_tail): both play only with some time to spare, as a block
 * that comes out slower than measured cuts the tail while they do, and then it is lost.
 * Takes some milliseconds (the dry run, then the fade). Returns 1 when no tail rings any more: it had to go, here or
 * already while `next` loaded, and its modules are free, with what still rang in them (chain_build_over); 0 also after
 * one that ran away.
 */
int engine_spill_fit(struct chain *next, int shared);
int engine_spill_end(void);                     /* the tail fades out now (6 ms), waited for; returns as engine_spill_fit */
int engine_spilling(void);                      /* a tail is ringing */

/* MASTER and the jacks' own volumes (model/io_volume.h): master 0..1, already shaped (squared by the engine); the
   volumes linear gains 0..1 (1 = as they come): ret = the FX return (where it is read), out = L, R, FX send (after
   MASTER); `knob` = the outputs MASTER scales (bit 0 L, 1 R, 2 FX send; the original's: 3). The input and AUX IN
   have only their levels below. */
struct engine_jacks {
    float master, ret, out[3];
    uint8_t knob;
};

/* All of them at once: the interrupt takes them together, from its next block (each gain then moves to its new
   value over that block). */
void engine_set_jacks(const struct engine_jacks *j);

void engine_set_master(float linear);           /* MASTER alone, the rest as they are */

/* Global settings (fw/globals_format.h), applied from the next block. */
void engine_set_input_level(int db);            /* -20..20, ramped by 0.01 per block */
void engine_set_aux_level(int percent);         /* 0..100 */
void engine_set_no_cab(int left, int right);    /* outputs without the Cab / User IR blocks */
/* USB audio: record level and monitor level (dB, -20..20), AUX IN into the recording, recording 1 / 2 processed */
void engine_set_usb(int rec_db, int mon_db, int rec_aux, int wet_l, int wet_r);
void engine_set_global_eq(int on, const float params[EQ_PARAMS]);
/* The outputs the global EQ is on (dsp/global_eq.h GEQ_OUT_* bits: L, R, FX send; L + R as the original). */
void engine_set_global_eq_outs(unsigned outs);
void engine_set_preset_level(uint8_t volume, int8_t pan);

/* Silence the output and stop running the chain (tuner); fades out and back in. */
void engine_set_mute(int on);

/* Tuner input: the guitar signal decimated to 22.05 kHz, collected while feeding is on. engine_tuner_read
   copies the samples that arrived since the last call (the newest TUNER_RING at most). */
void engine_tuner_feed(int on);
int engine_tuner_read(float *dst, int max);
/* 1 when engine_tuner_read had to skip samples since this was last asked (the reader fell behind): what is read
   from then on does not follow what was read before. */
int engine_tuner_gap(void);

/* Copy and reset the peak meters. */
void engine_stats(struct engine_stats *out);

/* Copy without resetting anything (diagnostics). */
void engine_stats_peek(struct engine_stats *out);

/* The editor's meters (0x1F000028, the Studio's status bar): the peaks, the preset's RMS and the slowest block since
   its last read, then reset, apart from the screen's (engine_stats resets those every 50 ms). Main loop only. */
void engine_meters_take(float *in_peak, float *out_peak, float *preset_rms, float *worst_ms);

/* Where the interrupt's block time goes besides the slots (protocol 11 profile, tools/bench.py --profile): the
   mean cycles of each section of engine_audio since the last reset. */
enum engine_section {
    ESEC_CONVERT,                   /* the converters' words (DMA buffer) -> floats */
    ESEC_IN_FILTER,                 /* the input filter H(z) */
    ESEC_USB_PLAY,                  /* USB playback taken */
    ESEC_SPREAD,                    /* guitar / FX return / send buffers, the tuner */
    ESEC_PRE,                       /* looper, side chain, spillover hand-over, modulators */
    ESEC_CHAIN,                     /* chain_process: the slots and what runs between them */
    ESEC_MID,                       /* analyser, fades, the spillover's tails */
    ESEC_LEVEL,                     /* preset volume / pan, USB recording 1-4 */
    ESEC_EQ,                        /* looper POST, global EQ */
    ESEC_DRUMS,                     /* the drum machine */
    ESEC_MIX,                       /* AUX IN, USB playback 1 / 2, USB recording */
    ESEC_OUT_FILTER,                /* the main outputs' filter 1 / H(z) */
    ESEC_SEND_FILTER,               /* the FX send's */
    ESEC_DAC,                       /* floats -> converters */
    ESEC_STATS,                     /* latency test, statistics */
    ENGINE_SECTIONS
};
uint32_t engine_sections(uint32_t mean[ENGINE_SECTIONS]);      /* returns the blocks counted */
void engine_sections_reset(void);                              /* counted afresh from the next block */

/* 1 once after the overload guard (engine/overload.h) has switched every slot of the chain off in the audio
   interrupt; the caller brings the preset in line and tells the user. */
int engine_overload_take(void);

/* 1 while the chain is silenced because a block of it ran away (samples 120 dB over full scale, infinite or not a number:
   its state is lost, and nothing but its init brings it back). The caller rebuilds the chain (rig_rebuild); engine_resume
   ends it. */
int engine_runaway(void);
