/*
 * Stored preset (0x48C bytes), the same record in the factory bank and in the record store:
 *   +0x000 u16 0x5AA5   +0x002 u16 1   +0x004 u16 0xFFFF   +0x006 u16 0x48C (record size)
 *   +0x008 u16 preset number   +0x00A name[17]   +0x01E u8 volume   +0x01F i8 pan
 *   +0x020 u16 BPM      +0x022 i8 order[12] (slot of each chain position, -1 = end)
 *   +0x030 12 x {u8 on, i8 menu, i16 index, u32 id, f32 knobs[15]}   (empty slot: menu -1, index -1, id 0)
 *   +0x360 i8 quick knob target[3] (slot 0..11, QK_BPM, QK_VOLUME, -1)   +0x363 i8 quick knob parameter[3]
 *   +0x366 FX loop mode      +0x367 EXP 1 group (0 = A, 1 = B)
 *   +0x368 9 x {i8 slot, i8 parameter, u8 pad[2], f32 min, f32 max}: 3 targets of EXP 1A, EXP 1B, EXP 2
 *   +0x3D4 5 x {u8 member[12] (1 = the slot belongs to the CTRL), u8 display[12]}: CTRL 1-4 and the preset
 *          CTRL (the original rewrites `display` on load)
 *   +0x44D 2 x 26 footswitch functions (group 0 = stomp mode, 1 = preset mode): {press, hold} of FS A, B, C, D,
 *          BANK-, BANK+ and four more, then the combos A+B, B+C, C+D, BANK-+BANK+ and two more
 *   +0x481 style[10]
 * Parameters are in library order (the editor protocol's "order", not the knob position). Layout from the
 * original's preset import (FUN_0002E110) and the editor's preset model.
 * The record a preset was loaded from is kept (`raw`), so saving changes only the decoded fields.
 */
#pragma once

#include <stdint.h>

#define PRESET_COUNT        240
#define PRESET_SLOTS        12
#define PRESET_KNOBS        32      /* knob words of a slot */
#define PRESET_KNOBS_V1     15      /* ... of the original's record and editor protocol, the least a stored slot has */
#define PRESET_RECORD_SIZE  0x48C
#define PRESET_NAME_LEN     17

#define QUICK_KNOBS   3
#define QK_BPM        12                /* quick knob targets after the 12 slots */
#define QK_VOLUME     13
#define EXP_GROUPS    3                 /* EXP 1A, EXP 1B, EXP 2 */
#define EXP_TARGETS   3
#define CTRL_COUNT    5                 /* CTRL 1-4 (footswitch functions) and the preset CTRL */
#define FS_GROUPS     2
#define FS_ENTRIES    26
#define FS_KEYS       10                /* entries 2k / 2k+1 = press / hold of key k */
#define FS_COMBO      20                /* entries 20.. = combos */

enum fs_group { FS_STOMP, FS_PRESET };

/* footswitch functions (the original's FUN_0002693C) */
enum fs_function {
    FSF_NONE = 0, FSF_CTRL1 = 1, FSF_CTRL4 = 4, FSF_LOOPER = 5, FSF_DRUM = 6, FSF_TUNER = 7, FSF_TAP = 8,
    FSF_BANK_UP = 9, FSF_BANK_DOWN = 10, FSF_PRESET_UP = 11, FSF_PRESET_DOWN = 12, FSF_PRESET_A = 13,
    FSF_PRESET_D = 16, FSF_BANK_MENU = 17, FSF_DRUM_NEXT = 18, FSF_DRUM_PREV = 19, FSF_EXP_AB = 20,
    FSF_MODE = 23, FSF_SLOT1 = 24, FSF_SLOT12 = 35,
    /* waveod's (never in a record of the original's): the global EQ's profiles (model/eq_profile.h) */
    FSF_EQ_PREV = 40, FSF_EQ_NEXT = 41, FSF_EQ_1 = 42, FSF_EQ_10 = 51,
};

struct exp_target {
    int8_t slot;                /* -1 = none */
    int8_t param;
    float min, max;
};

/*
 * waveod's routing (not in the original): the blocks sit in a grid of 2 rows x 6 columns (the 12 slots); in
 * series the first row continues in the second, in parallel the first row's columns split..merge-1 are lane A,
 * the whole second row is lane B (the first row before the split is PRE, after the merge POST), in dual L/R lane
 * A runs from the split to the end of the first row and goes to the left output, the second row to the right one. Stored in the CTRL 1 / CTRL 2 `display` bytes, which the
 * original fills itself when it loads a preset: there it plays the chain in series, in `order`.
 */
#define ROUTE_COLS   6
#define ROUTE_ROWS   3                      /* the third row only with a source of its own (lanes, below) */
#define ROUTE_CELLS  (ROUTE_ROWS * ROUTE_COLS)      /* cell = row * ROUTE_COLS + column */
#define ROUTE_CELLS_V1 (2 * ROUTE_COLS)     /* the two rows the stored record's bytes and older firmware know */

enum route_mode { ROUTE_SERIAL, ROUTE_PARALLEL, ROUTE_DUAL, ROUTE_MODES };
enum route_joint { JOINT_BALANCE, JOINT_LEVEL_A, JOINT_LEVEL_B, JOINT_MIX, JOINT_PAN_A, JOINT_PAN_B, JOINT_PARAMS };

/*
 * Lanes (experimental): each row may take its signal from an input of its own and send it to an output of its
 * own, and a third row can be added. All zeros = the plain modes above, so every older preset is unchanged.
 *
 *   where a row's signal comes from (`in`)
 *     RIN_LINK   what the mode says: row 1 the guitar input, row 2 the end of row 1 (series) or the split of
 *                row 1 (parallel, dual); row 3: the row is off
 *     RIN_IN / RIN_RTN / RIN_AUX   the guitar input, the FX return, the AUX IN (stereo)
 *     RIN_SPLIT  row 3 only: a copy of row `row` (0 or 1) taken before its column `col` (0..6, 6 = at its end)
 *   where it goes (`out`)
 *     ROUT_LINK  what the mode says: row 2 the merge in row 1 (parallel) or the outputs; rows 1 and 3 the outputs
 *     ROUT_OUT / ROUT_SND   the L / R outputs (level, pan), the FX send (level; mono)
 *     ROUT_MERGE row 3 only: mixed into row `row` before its column `col` (0..6)
 *
 * `att` is how far below full level (0 = full, 100 = silent) and `pan` is 0 = the mode's (dual: row 1 left, row 2
 * right; else the centre) or 1 + (0 left .. 50 centre .. 100 right), so that zeros are the defaults.
 */
enum route_in { RIN_LINK, RIN_IN, RIN_RTN, RIN_AUX, RIN_SPLIT, RIN_KINDS };
enum route_out { ROUT_LINK, ROUT_OUT, ROUT_SND, ROUT_MERGE, ROUT_KINDS };

struct route_in_end {
    uint8_t kind;                           /* enum route_in */
    uint8_t row, col;                       /* RIN_SPLIT */
    uint8_t att;
};

struct route_out_end {
    uint8_t kind;                           /* enum route_out */
    uint8_t row, col;                       /* ROUT_MERGE */
    uint8_t att;
    uint8_t pan;
};

struct preset_route {
    uint8_t stored;                         /* read from the record (else laid out from `order`) */
    uint8_t mode;                           /* enum route_mode */
    uint8_t split;                          /* first column of lane A, 0..5 */
    uint8_t merge;                          /* column after lane A, split+1..6 (parallel) */
    int8_t cell[PRESET_SLOTS];              /* each used slot's cell, -1 = none */
    uint8_t joint[JOINT_PARAMS];            /* 0..100: split balance, level A, level B; merge mix, pan A, pan B */
    struct route_in_end in[ROUTE_ROWS];     /* lanes */
    struct route_out_end out[ROUTE_ROWS];
    uint8_t joint3[JOINT_PARAMS];           /* the third row's split and merge (A = the row it joins, B = itself) */
};

/*
 * waveod's scenes (not in the original; stored only in waveod's own format, fw/wv_preset.c): states of the same
 * chain that a footswitch recalls without reloading it. Each scene has which blocks are on and the values of the
 * parameters marked as scene parameters; every other parameter is the same in all of them. The preset's slots
 * always hold the active scene (`on`, `knobs`). A preset without scenes has the four equal to its blocks.
 */
#define SCENE_COUNT     4
#define SCENE_NAME_LEN  10
#define SCENE_PARAMS    32

struct scene_param {
    int8_t slot;
    int8_t knob;                            /* knob position (struct preset_slot `knobs`) */
    float value[SCENE_COUNT];
};

struct preset_scenes {
    uint8_t active;                         /* the scene played: the one saved with the preset */
    uint8_t nparams;
    uint16_t on[SCENE_COUNT];               /* bit s = slot s on */
    char name[SCENE_COUNT][SCENE_NAME_LEN + 1];     /* "" = "CENA n" */
    struct scene_param param[SCENE_PARAMS];
};

/*
 * waveod's footswitch controls (fw/preset_controls.c; chunk 11 of waveod's format): a table of links "key ->
 * action" for each footswitch mode. They replace the original's footswitch functions and CTRL groups (`fs`,
 * `ctrl`, kept only as what a preset without the table is converted from).
 *
 * A key's links that change state (blocks, parameters) share the key's state: a press flips it and every link
 * follows (block on / off, or inverted; parameter at its `on` / `off` value); momentary links hold it on while the
 * key is down. The others (functions, scenes) just run. The state is read back from the first stateful link (the
 * block's switch, the parameter's value), so nothing about it is stored.
 *
 * The same table also holds the global controls (fw/presets.c keeps it; only functions, scenes and MIDI out
 * there). A key's group (key, mode, the press or the long press links) runs from the preset's table when that has
 * a link there, otherwise from the global one (model/control.c); CA_NOTHING keeps a key empty in a preset.
 */
#define CONTROL_MAX     48
#define CONTROL_LABEL   8
#define CK_KEYS         6                   /* A, B, C, D, BANK -, BANK + */

enum control_key {
    CK_A, CK_B, CK_C, CK_D, CK_BANK_DOWN, CK_BANK_UP,
    CK_COMBO,                               /* .. +3: A+B, B+C, C+D, BANK- + BANK+ */
    CK_AGAIN = CK_COMBO + 4,                /* preset mode: the active preset's key again (the preset CTRL) */
    CK_TOE,                                 /* EXP 1's toe switch (a key in every mode) */
    CK_EXP1A,                               /* the pedals: EXP 1 in group A / B, EXP 2 (every mode) */
    CK_EXP1B,
    CK_EXP2,
    CK_MOD1,                                /* .. +3: the preset's modulators (struct preset_mods), every mode */
    CK_EXT1 = CK_MOD1 + 4,                  /* the EXP 2 jack's footswitches 1 / 2 (GLOBAL › EXP 2 JACK), every */
    CK_EXT2,                                /* mode, press / long press / while held like A-D */
    CK_COUNT
};
#define CK_IS_PEDAL(k) ((k) >= CK_EXP1A && (k) <= CK_EXP2)
#define CK_IS_EXT(k) ((k) == CK_EXT1 || (k) == CK_EXT2)
/* every mode (one group for all three) and, but for the external footswitches, presses only */
#define CK_EVERY_MODE(k) ((k) >= CK_TOE)
#define CK_PRESS_ONLY(k) (CK_EVERY_MODE(k) && !CK_IS_EXT(k))
/* A modulator moves its parameter links like a pedal, from `off` (its 0) to `on` (its 1) along the curve, in the
   audio interrupt (engine/modulators.h); the preset's table only (a global link has no modulator to follow). */
#define CK_IS_MOD(k) ((k) >= CK_MOD1 && (k) < CK_MOD1 + 4)
/* A MIDI control change received, CK_MIDI + its number (every mode, like the pedals): a parameter or a MIDI out link
   follows its value (0..127 as heel..toe), a block is on from 64 up (arg 1: off), the rest run from 64 up. A CC with
   links in the preset does that instead of its fixed meaning (ui/midi_control.c). Not bank select (0) and the tempo
   pair (68 / 69). A link with CW_VALUE acts only when the CC arrives with one exact value (CONTROL_EXACT). */
#define CK_MIDI 0x80
#define CK_IS_MIDI(k) ((k) >= CK_MIDI)
#define CK_MIDI_CC_OK(cc) ((cc) > 0 && (cc) < 128 && (cc) != 68 && (cc) != 69)
#define CK_VALID(k) ((k) < CK_COUNT || (CK_IS_MIDI(k) && CK_MIDI_CC_OK((k) - CK_MIDI)))
#define CK_SWEEPS(k) (CK_IS_PEDAL(k) || CK_IS_MIDI(k) || CK_IS_MOD(k))    /* a position, not a press: values heel..toe, a curve */
enum control_mode { CM_PRESET = 1, CM_STOMP = 2, CM_SCENE = 4, CM_ALL = 7 };   /* bits */
enum control_when {
    CW_PRESS, CW_HOLD, CW_MOMENT,           /* released (not held) / held / while down */
    CW_VALUE                                /* MIDI keys only: the CC received with the value in `curve`, 0..127, each
                                               time it arrives; the other values do nothing. A block goes on (arg:
                                               off, or flips), a parameter to `on`, a MIDI out CC sends `on`, the
                                               rest run. Firmware from before it drops such a link. */
};
enum control_action {
    CA_NONE,
    CA_FN,                                  /* arg = enum fs_function (tuner, tap, presets, looper...) */
    CA_BLOCK,                               /* slot on with the key, arg = enum control_block; on a pedal:
                                               arg 0 = on with its EXP 1 group, 1 = on when it moves (auto) */
    CA_PARAM,                               /* slot, arg = knob position: `on` / `off` value with the key; on a
                                               pedal `off` at the heel, `on` at the toe, along `curve` */
    CA_SCENE,                               /* arg = scene, SCENE_NEXT, SCENE_PREV */
    CA_MIDI,                                /* MIDI out on both ports: slot = channel 0..15, arg = CC number, `off` /
                                               `on` its values (state like a block's: a press flips it, momentary
                                               holds it; a pedal sweeps it); CF_PC: program change arg, sent on the
                                               press */
    CA_NOTHING,                             /* the key does nothing here: not even the global links (a preset's
                                               table only) */
    CA_MOD,                                 /* triggers modulator arg (an ADSR, MOD_ADSR; slot -1): a momentary link
                                               opens its gate while the key is down, a press / long press is a tap;
                                               a MIDI CC is down from 64 up. The preset's table only. */
    CA_COUNT
};
/* CA_BLOCK's arg (not a pedal's): on with the key's state, off with it, or CB_TOGGLE: each press (a MIDI CC: each value
   from 64 up, the lower ones ignored) flips the block as it is, whatever the key's other links do. No momentary one.
   Firmware from before CB_TOGGLE plays it as CB_REVERSED. */
enum control_block { CB_ON, CB_REVERSED, CB_TOGGLE };
#define SCENE_NEXT 0xfe
#define SCENE_PREV 0xfd

struct control {
    uint8_t key;                            /* enum control_key */
    uint8_t modes;                          /* enum control_mode bits */
    uint8_t when;                           /* enum control_when */
    uint8_t action;                         /* enum control_action */
    int8_t slot;
    uint8_t arg;
    uint8_t curve;                          /* pedals and MIDI keys: enum control_curve; CW_VALUE: the CC's value */
    uint8_t flags;                          /* CF_ORDER, CF_PC, CF_ALT */
    float off, on;                          /* CA_PARAM, CA_MIDI */
};

/* a MIDI key's link that waits for one value of its CC (l->curve) */
#define CONTROL_EXACT(l) ((l)->when == CW_VALUE)

enum control_curve { CC_LINEAR, CC_SLOW, CC_FAST, CC_COUNT };   /* slow: fine near the heel; fast: near the toe */
#define CF_ORDER 1                          /* CA_PARAM: arg is the parameter in library order (converted EXP targets) */
#define CF_PC    2                          /* CA_MIDI: a program change, not a control change */
/* A footswitch's (A..D, BANK -/+) second function (keys in ALTERNATE mode, keymode below): its links with CF_ALT
   play instead of the others while the key is switched to it (held ALT_HOLD_MS, ui/footswitch.c; struct rig's
   alt_keys), with a colour and a card name of their own (alt_colour, alt_label below). In FREE mode they are kept
   but do nothing. */
#define CF_ALT   4
/* A footswitch's mode per footswitch mode, struct preset_controls' keymode[key] (bits = enum control_mode):
   FREE (0: its links as they are, press, long press and momentary) or ALTERNATE (the mode's bit: two functions,
   the links without CF_ALT and those with it, held ALT_HOLD_MS to switch; only their press links act, the long
   press and momentary ones are kept but do nothing). A preset's table decides where it has KM_SET(mode), else the
   global table does (whose KM_SET bits mean nothing). */
#define KM_SET(mode) ((mode) << 4)
/* A key switched to its second function goes back to the first this long after it was last pressed (alt_auto
   below: the index; 0 = never). */
#define ALT_AUTO_COUNT 6
#define ALT_AUTO_SECONDS { 0, 5, 10, 15, 30, 60 }
#define AUTO_OFF_MS 500                     /* an auto block goes off after this long at the heel */

struct preset_controls {
    uint8_t count;
    uint8_t colour[CK_KEYS];                /* LED / card colour in preset and stomp mode, 0 = from the block */
    char label[CK_KEYS][CONTROL_LABEL + 1]; /* name on the stomp card, "" = from the links */
    uint8_t keymode[CK_KEYS];               /* FREE / ALTERNATE per footswitch mode, KM_SET: the preset's own */
    uint8_t scene_colour[CK_KEYS];          /* LED / card colour in scene mode, 0 = automatic (a scene cyan) */
    /* an ALTERNATE key's second function: its own colour (0 = the first function's; the low three bits, the fourth
       is kept for later) and card name ("" = from its links) */
    uint8_t alt_colour[CK_KEYS];
    uint8_t alt_scene_colour[CK_KEYS];
    char alt_label[CK_KEYS][CONTROL_LABEL + 1];
    /* an ALTERNATE key's auto off: an index into alt_auto_s below (0 = off), where the key's second function is
       decided (the preset's table where it has KM_SET(mode), else the global one's) */
    uint8_t alt_auto[CK_KEYS];
    struct control c[CONTROL_MAX];
};

/*
 * waveod's modulators (chunk 12 of waveod's format; engine/modulators.h runs them): four per preset, each the
 * key CK_MOD1 + n of the control table, whose parameter links it moves between their `off` and `on` values.
 *   LFO   a shape repeating at `rate` Hz or, synced, once per note division of the tempo; restarts at `phase`
 *         when the preset loads
 *   ENV   the guitar's level at the chain's input: `sens` dB more, then -60 dB .. 0 dB as 0..1, rising in
 *         `attack` ms, falling in `release` ms
 *   SEQ   `steps` values (0..100) one after the other, a step per 1 / rate s or per division; `glide` (% of a step)
 *         slides into each
 *   ADSR  0 until a key triggers it (CA_MOD links): up to 1 in `attack` ms, down to `sustain` % in `decay` ms,
 *         there while the gate is open, back to 0 in `release` ms. Each stage bends along its curve (-100 slow
 *         start .. 0 straight .. +100 fast start) and starts from where the value is (no jump when it is
 *         triggered again). `trig`: HOLD = the gate is the key held (a tap plays it as a SHOT), LATCH = a press
 *         opens it, the next closes it, SHOT = a press plays A, D, `hold` ms at the sustain, then R. `retrig` 1 =
 *         a new attack starts from 0. PICK = every pick at the chain's input reaching `thresh` dB plays it as a
 *         SHOT (its keys too).
 */
#define MOD_COUNT 4
#define MOD_STEPS 16
#define MOD_ADSR_MS 10000                   /* longest ADSR stage */
enum mod_type { MOD_OFF, MOD_LFO, MOD_ENV, MOD_SEQ, MOD_ADSR, MOD_TYPES };
#define MOD_DB_MIN (-60)                    /* the lowest pick level (an ADSR's thresh), dB */
enum mod_shape { MS_SINE, MS_TRIANGLE, MS_SQUARE, MS_SAW_UP, MS_SAW_DOWN, MS_RANDOM, MS_SMOOTH, MS_SHAPES };
enum mod_trig { MT_HOLD, MT_LATCH, MT_SHOT, MT_PICK, MT_COUNT };

struct preset_mod {
    uint8_t type;                       /* enum mod_type */
    uint8_t shape;                      /* LFO: enum mod_shape */
    uint8_t sync;                       /* 0 = rate in Hz, 1..11 = note division (param_sync_divisions) + 1 */
    uint8_t steps;                      /* SEQ: 1..MOD_STEPS */
    float rate;                         /* Hz, 0.05..20 (an LFO cycle, a SEQ step) */
    uint8_t phase;                      /* LFO: where it starts, % of a cycle */
    uint8_t glide;                      /* SEQ: % of a step */
    int8_t sens;                        /* ENV: dB, -20..40 */
    uint8_t pad;
    uint16_t attack, release;           /* ENV, ADSR: ms */
    uint8_t step[MOD_STEPS];            /* SEQ: 0..100 */
    uint16_t decay, hold;               /* ADSR: ms (hold: SHOT only) */
    uint8_t sustain;                    /* ADSR: 0..100 */
    uint8_t trig;                       /* ADSR: enum mod_trig */
    int8_t curve[3];                    /* ADSR: attack, decay, release, -100..100 */
    uint8_t retrig;                     /* ADSR: 1 = a new attack starts from 0 */
    int8_t thresh;                      /* ADSR (PICK mode): dB a pick must reach, MOD_DB_MIN..0 */
};

struct preset_mods {
    struct preset_mod m[MOD_COUNT];
};

/* A modulator as a new one of `type` is: 1 Hz, a sine; 10 / 200 ms; 8 steps rising from 0 to 100. */
void preset_mod_default(struct preset_mod *m, int type);
int preset_mods_used(const struct preset_mods *mods);

struct preset_slot {
    uint8_t on;
    int8_t menu;                /* -1 = empty slot */
    int16_t index;              /* index in the menu when saved (re-resolved by id on load) */
    uint32_t id;
    float knobs[PRESET_KNOBS];
    uint8_t kn;                 /* words that are stored: PRESET_KNOBS_V1, or more when the effect uses more (0 reads as
                                   PRESET_KNOBS_V1). A word past them was never set: rig_resolve gives it the
                                   effect's default */
};

static inline int preset_slot_words(const struct preset_slot *s)
{
    return s->kn < PRESET_KNOBS_V1 ? PRESET_KNOBS_V1 : s->kn > PRESET_KNOBS ? PRESET_KNOBS : s->kn;
}

struct preset {
    char name[PRESET_NAME_LEN + 1];
    char style[11];
    uint8_t volume;
    int8_t pan;
    uint16_t bpm;
    uint8_t count;                      /* chain length */
    int8_t order[PRESET_SLOTS];         /* slot of each chain position */
    struct preset_slot slot[PRESET_SLOTS];
    int8_t qk_target[QUICK_KNOBS];      /* slot, QK_BPM, QK_VOLUME, -1 */
    int8_t qk_param[QUICK_KNOBS];
    uint8_t fx_loop;
    uint8_t exp_group;                  /* EXP 1: 0 = A, 1 = B */
    struct exp_target exp[EXP_GROUPS][EXP_TARGETS];
    uint8_t ctrl[CTRL_COUNT][PRESET_SLOTS];
    int8_t fs[FS_GROUPS][FS_ENTRIES];
    struct preset_route route;
    struct preset_scenes scenes;
    struct preset_controls controls;
    struct preset_mods mods;            /* waveod's modulators (chunk 12) */
    uint8_t boost;                      /* the faster clock while it plays, with settings.boost on (model/settings.h) */
    uint8_t raw[PRESET_RECORD_SIZE];    /* the stored record, for the fields not decoded */
};

/* The controls of a preset that has no table: from the original's footswitch functions and CTRL groups (`fs`,
   `ctrl`), plus scene mode (A-D scenes 1-4, BANK -/+ previous / next preset, the pairs as in preset mode). The
   groups that are what the factory global table does are left to it (dropped), those empty here while it has
   links there get a CA_NOTHING link: with the factory global table a preset plays as the original did. */
void preset_controls_legacy(const struct preset *p, struct preset_controls *out);

/* Everything the original's fields give, the factory functions included (what preset_controls_legacy leaves
   to the global table). */
void preset_controls_original(const struct preset *p, struct preset_controls *out);

/* The factory global table: what the factory presets' footswitch functions do in every preset (preset mode A-D =
   preset A-D, BANK -/+ = bank, the pairs tuner / looper / next mode; scene mode A-D = scenes 1-4, BANK -/+ =
   bank too; the toe switch = EXP A/B). */
void preset_controls_factory(struct preset_controls *out);

/* The factory defaults' revision a stored global table was saved against (fw/presets.c keeps it beside the table):
   0 = by v0.4.1 or earlier, whose scene mode BANK -/+ were preset -/+. */
#define GLOBAL_CONTROLS_REV 1

/* A global table stored before revision 1 whose scene mode BANK -/+ (press and hold, both keys) are still exactly
   that old default: they become bank -/+ as in the factory table now. 1 = changed. */
int preset_controls_global_upgrade(struct preset_controls *c);

/* Whether a link may be global: functions, scenes, MIDI out (nothing tied to a preset's blocks). */
int preset_control_global_ok(const struct control *link);

/* Forget the links to `slot`: all of them (removed), or only the parameter ones (another effect there). */
void preset_controls_forget(struct preset *p, int slot, int params_only);

/* Add a link; -1 when the table is full. */
int preset_control_add(struct preset_controls *c, const struct control *link);
void preset_control_remove(struct preset_controls *c, int i);

/* Link i out of the table with every link like it on its key (the same link in the key's other modes, as when a link
   shared by several modes was split to be edited in one): the global table's removal, which takes a function off a
   key everywhere (a footswitch pair's looper...). Returns the modes it was in (0: no such link). */
int preset_control_remove_alike(struct preset_controls *c, int i);

/* Scenes of a preset that has none: all four the blocks as they are, no scene parameters, no names. */
void preset_scenes_reset(struct preset *p);

/* Scene parameter entry of (slot, knob), or -1. */
int preset_scene_param(const struct preset *p, int slot, int knob);

/* Forget the scene parameters of `slot` (its effect changed or it was removed). */
void preset_scene_forget(struct preset *p, int slot);

/* Whether the scenes are more than the reset state (wv_preset.c stores them only then). */
int preset_scenes_used(const struct preset *p);

/* The original's preset template (fw/preset_default.c, generated by tools/gen_defaults.py). */
extern const uint8_t preset_template[PRESET_RECORD_SIZE];

/* Forget every assignment (quick knobs, expression targets, CTRL membership, scene parameters, footswitch links)
   that points at `slot`, as the original does when a block is removed (FUN_00021138). */
void preset_unassign_slot(struct preset *p, int slot);

/* Decode a stored record; returns -1 when the magic is wrong. */
int preset_decode(const uint8_t *rec, struct preset *out);

/* Record for preset number `index`: `raw` with the decoded fields written over it. */
void preset_encode(const struct preset *p, int index, uint8_t out[PRESET_RECORD_SIZE]);

/* The routing of a preset without one: the chain in series, `order` filling the grid row by row. */
void preset_route_default(const struct preset *p, struct preset_route *r);

/* Empty preset (no effects). */
void preset_clear(struct preset *p, const char *name);

/* "01A" style label of a preset number (4 per bank, banks 01..60). */
void preset_label(int index, char out[8]);
