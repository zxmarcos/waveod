/*
 * The running effect chain: up to 12 slots with a loaded module each, processed in chain order on one
 * shared stereo buffer, exactly like the original audio loop (FUN_00031e18).
 *
 * Loading follows the original re-init (FUN_000204F4 mode 3): the pools are emptied, the modules are loaded
 * in slot order (not chain order; waveod: the delays and reverbs that are on first, chain.c build) and each Init
 * receives the slot knobs and its context word.
 */
#pragma once

#include "engine/pools.h"
#include "engine/module_loader.h"
#include "fw/catalog.h"
#include "fw/preset_format.h"

struct wvfx_desc;

struct chain_slot {
    int8_t menu;                    /* -1 = empty */
    int16_t index;                  /* catalog index in the menu */
    uint32_t id;
    int status;                     /* enum module_error of the last load */
    struct module mod;
    const struct wvfx_desc *block;  /* a block of waveod's (sdk/wvfx.h) instead of mod, with its memory: */
    void *state, *buffer;           /* in the state and buffer pools */
    uint32_t ctx;                   /* Init context word */
    float knobs[PRESET_KNOBS];      /* read by the module every block */
    uint8_t enabled;
    /* its process's cycles in the interrupt (the cycle counter; 0 on the PC), since the last chain_profile_reset */
    uint32_t cyc_blocks, cyc_last, cyc_max;
    uint64_t cyc_sum;
};

/*
 * The routing as the interrupt runs it: the model's steps (model/route.h, route_plan) with their gains worked
 * out (model/route_prog.c). A strand is one stereo buffer; the chain's positions are taken in order by the RUN
 * steps. No steps = the chain in series on the caller's buffer, as the original plays it.
 *   COP_SRC  strand a = source b (enum chain_source) x g[0]
 *   COP_RUN  strand a through the next n chain positions
 *   COP_TAP  strand b = strand a x g[1], then strand a x g[0] (a split)
 *   COP_MIX  strand a = strand a x {g[0] left, g[1] right} + strand b x {g[2], g[3]} (a merge)
 *   COP_OUT  strand a x {g[0], g[1]} added to the outputs
 *   COP_SND  strand a's two sides' mean x g[0] added to the FX send
 */
enum chain_op_kind { COP_SRC, COP_RUN, COP_TAP, COP_MIX, COP_OUT, COP_SND };
enum chain_source { CSRC_IN, CSRC_RTN, CSRC_AUX };
#define CHAIN_OPS     24
#define CHAIN_STRANDS 3

struct chain_op {
    uint8_t kind, a, b, n;
    float g[4];
};

struct chain_prog {
    uint8_t n;                              /* steps; 0 = in series */
    uint8_t sources;                        /* bit per enum chain_source that some strand starts from */
    uint8_t sends;                          /* some strand ends on the FX send */
    struct chain_op op[CHAIN_OPS];
};

/* A knob word moving to `target` over `left` audio blocks (expression pedal moves and scene changes without
   steps). The main loop writes `left` last; the interrupt steps it down. Room for every scene parameter at once
   plus the pedals'. */
#define CHAIN_RAMPS (SCENE_PARAMS + 8)
struct chain_ramp {
    int8_t slot;
    uint8_t knob;
    volatile uint8_t left;
    float target, step;
};

struct chain {
    struct chain_slot slot[PRESET_SLOTS];
    struct chain_ramp ramp[CHAIN_RAMPS];
    int8_t order[PRESET_SLOTS];
    uint8_t count;
    uint32_t beat_ms;
    /* routing (waveod's): the steps in use are prog[prog_cur]; the main loop writes the other and switches */
    struct chain_prog prog[2];
    volatile uint8_t prog_cur;
    uint8_t side;                          /* the pools' side its modules are in (engine/pools.h) */
    uint16_t skip;                          /* slots not run (bit per slot; a spillover's blocks before its tails) */
    uint16_t watch;                         /* slots whose output level is measured (the ones a tail will skip) */
    uint16_t flash_data;                    /* slots whose module reads its data from the flash itself (no room
                                               for a copy): the flash may not be written while they run */
    float watch_peak;                       /* the largest sample out of them, this block */
    float watch_from, watch_to;             /* a gain on their outputs over this block (a tail fades them out: 1, 1 = none) */
    volatile uint8_t profile_reset;         /* the slots' cycle counts cleared at the next block (main loop sets) */
};

/*
 * Load every slot of `p` (resolved menu/index/id/knobs already set by the caller in p) and run Init.
 * Must not run while the audio interrupt processes the chain (see engine_suspend).
 * `bpm` is the tempo the modules follow (40..300). Returns the number of slots that failed to load; a slot whose
 * effect is not installed (MODULE_MISSING) passes the signal and is not counted.
 */
int chain_build(struct chain *c, const struct catalog *cat, const struct preset *p, uint16_t bpm);

/* The same into one side of the pools, the other side kept (a spillover runs from it). The chain has
   MODULE_NO_MEMORY in some slot when the preset did not fit beside it (chain_out_of_memory). */
int chain_build_side(struct chain *c, const struct catalog *cat, const struct preset *p, uint16_t bpm, int side);
int chain_out_of_memory(const struct chain *c);

/*
 * The delays and reverbs two presets have in common, for when the tail of the first does not fit beside the second:
 * the second goes on with the first's, as they are (loaded, with what still rings in them), at its own knobs.
 * No chain may be running (the tail faded out: engine_spill_end).
 *
 * chain_same_ambience: per slot of `c`, the slot of `old` with the same effect, both on; -1 = none.
 * chain_shares_tail: 1 = every delay and reverb of `old` that is on goes on in `c`.
 * chain_build_over: loads `p`, which is in `c` already, anew with them instead of copies of its own, into the same
 * side of the pools and over all the other memory; *failed as chain_build returns. 0 when they have none in common
 * (`c` is as it was) or it does not fit, which only happens when it did not beside `old` either (`c` is then to be
 * built again).
 */
int chain_same_ambience(const struct chain *c, const struct chain *old, int8_t from[PRESET_SLOTS]);
int chain_shares_tail(const struct chain *c, const struct chain *old);
void chain_slot_take(struct chain_slot *s, const struct chain_slot *o);     /* one slot of them */
void chain_slot_extent(const struct chain_slot *s, int side, uint32_t most[POOL_COUNT]);     /* how far the slot fills that
                                       side of each pool, if more than `most` (a delay or reverb: its init allocates nothing) */
int chain_build_over(struct chain *c, const struct catalog *cat, const struct preset *p, uint16_t bpm,
                     const struct chain *old, int *failed);

/*
 * A spillover of `c` (the running chain) into `tail`: a copy that runs the same loaded modules, so it must take
 * their place in the interrupt at a block boundary (engine_spill). Its `skip` holds the slots before the tails:
 * a slot keeps running when a delay or reverb that is on comes before it on its path, or is it (the parallel
 * lanes each from their split; after the merge, when either lane had one). Returns 0, and nothing is to
 * spill, when no delay or reverb is on.
 */
int chain_tail(const struct chain *c, struct chain *tail);


/* Change the tempo: a single word the modules read every block (the original recomputes it every block). */
void chain_set_tempo(struct chain *c, uint16_t bpm);

/* Cabinets left out of an output (the original's "no cab" settings, FUN_00020F30): bit 0 = L, bit 1 = R. */
enum { CAB_OFF_L = 1, CAB_OFF_R = 2 };

/* The routing's steps (copied). They take effect at the next audio block, whole; call with the audio suspended
   when the order changes too. */
void chain_set_prog(struct chain *c, const struct chain_prog *p);

/* One block of the steps (chain_prog.c; chain_process calls it): `span` runs the next n chain positions on a
   strand's buffer with its side chain. `extra[2]`, the AUX IN, may be 0. */
typedef void (*chain_span_fn)(void *ctx, int n, float *io, float *aux);
void chain_prog_run(const struct chain_prog *pg, float *io, float *aux, float **extra, int frames,
                    chain_span_fn span, void *ctx);

static inline const struct chain_prog *chain_prog(const struct chain *c)
{
    return &c->prog[c->prog_cur & 1];
}

/* Whether a strand of the routing starts from `source` (the AUX IN in a row: the engine keeps it off the outputs). */
static inline int chain_uses(const struct chain *c, int source)
{
    return chain_prog(c)->sources >> source & 1;
}

/* Whether a strand ends on the FX send (the engine fades it with the chain's output). */
static inline int chain_sends(const struct chain *c)
{
    return chain_prog(c)->sends;
}

/* Process one block in chain order. With a `no_cab` mask the Cab and User IR slots run after the whole chain,
   on the side that keeps them (the original's audio loop): the other side gets the signal from before the
   cabinet; with both bits set they do not run at all. With parallel lanes or dual outputs each Cab / IR runs
   in its place and the side without cabinets keeps the signal from before it.
   `io` is the guitar input and takes the outputs; `aux` the side chain (guitar + FX return); `extra` the FX
   send, the FX return and, for the routing's steps, the AUX IN (0 = none). */
void chain_process(struct chain *c, float *io, float *aux, float **extra, int frames, int no_cab);

/* Knob `knob` of `slot` to `value` over `blocks` audio blocks (0 = at once; a ramp on that knob is dropped).
   From the main loop, while the audio runs. */
void chain_ramp(struct chain *c, int slot, int knob, float value, int blocks);

/* The value knob `knob` of `slot` has or is moving to (a ramp's target, not the word on its way). */
static inline float chain_knob(const struct chain *c, int slot, int knob)
{
    for (int i = 0; i < CHAIN_RAMPS; i++) {
        const struct chain_ramp *r = &c->ramp[i];
        if (r->left && r->slot == slot && r->knob == knob)
            return r->target;
    }
    return c->slot[slot].knobs[knob];
}

/* Main loop: work the audio interrupt leaves to the blocks (their poll; the Cab / IR engine's mic changes). */
void chain_poll(struct chain *c);

/* Switch every slot off (the modules stay loaded), as the original does on a CPU overload. */
void chain_bypass_all(struct chain *c);

/*
 * One slot on its own, for a measurement (engine/bench.h): `c` cleared, its slot 0 = `ps` (menu, catalog index,
 * on, knobs) loaded into side `side` of the pools (the other side, the running chain's, kept) from the catalog, or
 * from `elf` when given (the original's module or a block of waveod's built as one; `ps->index` is the menu index
 * its header gets). Returns the slot's status.
 * chain_run_slot runs slot i's process as chain_process would.
 */
int chain_load_one(struct chain *c, const struct catalog *cat, const struct preset_slot *ps, const uint8_t *elf,
                   uint32_t elf_size, uint16_t bpm, int side);
void chain_run_slot(struct chain *c, int i, float *io, float *aux, float **extra, int frames);

/* One block of silence through every slot of `c`, each on its own (no routing: its strands' buffers are the interrupt's),
   from the main loop while the interrupt runs another chain: what the preset costs before it plays. */
void chain_dry_run(struct chain *c);

/* The slots' cycle counts (cyc_*) cleared from the next block the interrupt runs (main loop). */
void chain_profile_reset(struct chain *c);
