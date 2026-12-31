/* The spillover's copy of a chain (chain.h, chain_tail): no hardware, no modules run, so the host tests use it. */
#include "engine/chain.h"
#include "platform/sdram.h"
#include "sdk/wvfx.h"
#include <string.h>

/* none of it runs in the audio interrupt: small, and partly in the SDRAM (it and the ITCM are nearly full) */
#define SMALL __attribute__((minsize))
#define COLD  SDRAM_FUNC SMALL

static int is_tail(const struct chain_slot *s)
{
    return (s->menu == MENU_DLY || s->menu == MENU_RVB) && s->enabled && s->status == MODULE_OK;
}

/* chain positions [*pos, *pos + n): from the first tail on (`seen`, also one before them on this path) they are kept */
SMALL static int span(const struct chain *c, int *pos, int n, int seen, uint16_t *keep, int *any)
{
    for (int end = *pos + n; *pos < end && *pos < c->count; ++*pos) {
        int i = c->order[*pos];
        if (i < 0 || i >= PRESET_SLOTS)
            continue;
        if (is_tail(&c->slot[i]))
            seen = *any = 1;
        if (seen)
            *keep |= (uint16_t)(1u << i);
    }
    return seen;
}

SMALL int chain_tail(const struct chain *c, struct chain *tail)
{
    *tail = *c;
    uint16_t keep = 0;
    int pos = 0, any = 0;
    const struct chain_prog *pg = chain_prog(c);
    if (!pg->n) {                               /* in series: one path */
        span(c, &pos, c->count, 0, &keep, &any);
    } else {
        /* a strand starts with what the one it is split from had, and has what is mixed into it from there on */
        int seen[CHAIN_STRANDS] = { 0 };
        for (int k = 0; k < pg->n; k++) {
            const struct chain_op *op = &pg->op[k];
            if (op->a >= CHAIN_STRANDS || op->b >= CHAIN_STRANDS)
                continue;
            if (op->kind == COP_SRC)
                seen[op->a] = 0;
            else if (op->kind == COP_RUN)
                seen[op->a] = span(c, &pos, op->n, seen[op->a], &keep, &any);
            else if (op->kind == COP_TAP)
                seen[op->b] = seen[op->a];
            else if (op->kind == COP_MIX)
                seen[op->a] |= seen[op->b];
        }
    }
    tail->skip = (uint16_t)~keep;
    tail->watch_from = tail->watch_to = 1.0f;
    for (int i = 0; i < CHAIN_RAMPS; i++)
        if (tail->ramp[i].left)                 /* a knob still moving ends where it was going */
            tail->slot[tail->ramp[i].slot].knobs[tail->ramp[i].knob] = tail->ramp[i].target;
    for (int i = 0; i < CHAIN_RAMPS; i++)
        tail->ramp[i].left = 0;
    return any;
}

SMALL int chain_same_ambience(const struct chain *c, const struct chain *old, int8_t from[PRESET_SLOTS])
{
    uint16_t taken = 0;
    int n = 0;
    for (int i = 0; i < PRESET_SLOTS; i++)
        from[i] = -1;
    for (int k = 0; k < c->count; k++) {            /* both in path order: the first delay goes on as the first */
        int i = c->order[k];
        if (i < 0 || i >= PRESET_SLOTS || from[i] >= 0 || !c->slot[i].enabled)
            continue;
        for (int m = 0; m < old->count; m++) {
            int j = old->order[m];
            if (j < 0 || j >= PRESET_SLOTS || taken >> j & 1u || !is_tail(&old->slot[j]) ||
                old->slot[j].menu != c->slot[i].menu || old->slot[j].index != c->slot[i].index ||
                old->slot[j].id != c->slot[i].id)
                continue;
            from[i] = (int8_t)j;
            taken |= (uint16_t)(1u << j);
            n++;
            break;
        }
    }
    return n;
}

COLD int chain_shares_tail(const struct chain *c, const struct chain *old)
{
    int8_t from[PRESET_SLOTS];
    uint16_t tails = 0;
    for (int m = 0; m < old->count; m++) {
        int j = old->order[m];
        if (j >= 0 && j < PRESET_SLOTS && is_tail(&old->slot[j]))
            tails |= (uint16_t)(1u << j);
    }
    return tails && chain_same_ambience(c, old, from) == __builtin_popcount(tails);
}

COLD void chain_slot_extent(const struct chain_slot *s, int side, uint32_t most[POOL_COUNT])
{
    for (int r = 0; r < POOL_COUNT; r++) {
        const struct pool *p = &pools[r];
        const uint8_t *mem = !s->block ? 0 : r == POOL_STATE ? s->state : r == POOL_BUFFER ? s->buffer : 0;
        uint32_t len[2] = { s->mod.region[r] ? s->mod.region_size[r] : 0,
                            !mem ? 0 : r == POOL_STATE ? s->block->state_size : s->block->buffer_size };
        uint32_t at[2] = { s->mod.region[r] - p->addr, mem ? (uint32_t)(mem - p->mem) : 0 };
        for (int k = 0; k < 2; k++) {
            uint32_t m = !len[k] ? 0 : side ? p->size - at[k] : at[k] + len[k];
            most[r] = m > most[r] ? m : most[r];
        }
    }
}

/* the module of `o` with its memory; menu, knobs and on / off stay the slot's own */
SMALL void chain_slot_take(struct chain_slot *s, const struct chain_slot *o)
{
    s->status = o->status;
    s->mod = o->mod;
    s->block = o->block;
    s->state = o->state;
    s->buffer = o->buffer;
    s->ctx = o->ctx;
}
