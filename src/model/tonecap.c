#include "model/tonecap.h"
#include "engine/capture.h"
#include "fw/ir_store.h"
#include "fw/presets.h"
#include "fw/tcap_store.h"
#include <string.h>
#include "ui/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

int tonecap_position(const struct rig *r, int slot)
{
    if (slot < 0 || slot >= PRESET_SLOTS)
        return -1;
    for (int pos = 0; pos < r->preset.count; pos++)
        if (r->preset.order[pos] == slot)
            return pos;
    return -1;
}

int tonecap_chain(const struct rig *r, int source_slot, int *send_pos, int *source_pos)
{
    int pos = tonecap_position(r, source_slot);
    if (pos <= 0)
        return -1;
    int prev = r->preset.order[pos - 1];
    if (prev < 0 || prev >= PRESET_SLOTS || r->preset.slot[prev].menu != MENU_SND)
        return -1;
    if (send_pos)
        *send_pos = pos - 1;
    if (source_pos)
        *source_pos = pos;
    return 0;
}

int tonecap_build_source(struct rig *r, int menu, int index)
{
    struct preset *p = &r->preset;
    struct catalog_item item;
    if ((menu != MENU_DRV && menu != MENU_AMP) || catalog_item(&r->cat, menu, index, &item) != 0)
        return -1;
    if (p->count + 2 > PRESET_SLOTS)
        return -1;                              /* the screen says why: no room for the send and the source */
    int before = p->count;
    if (rig_insert(r, 0, MENU_SND, 0) != 0)     /* the head: the SEND carries the dry guitar ... */
        return -1;
    if (rig_insert(r, 1, menu, index) != 0) {   /* ... and the model follows it, so the take compares both */
        rig_remove(r, 0);                       /* the send goes again: the preset as it was */
        return -1;
    }
    int send = r->preset.order[0], source = r->preset.order[1];
    int send_at, source_at;
    if (send < 0 || source < 0 || r->preset.slot[send].menu != MENU_SND ||
        r->preset.slot[source].id != item.id || r->preset.count != before + 2 ||
        tonecap_chain(r, source, &send_at, &source_at) != 0 || send_at != 0 || source_at != 1) {
        rig_remove(r, 1);
        rig_remove(r, 0);
        return -1;                              /* never measure through a chain that is not the wizard's */
    }
    return source;
}

/* the library parameter whose knob is `knob`, or -1 (the Clone entry's Gain is 0) */
static int param_at_knob(const struct rig *r, int slot, int knob)
{
    for (int k = 0, n = rig_param_count(r, slot); k < n; k++) {
        struct rig_param p;
        if (rig_param(r, slot, k, &p) == 0 && p.def.idx == knob)
            return k;
    }
    return -1;
}

/* The block's LEVEL curve, inverted (engine/tonecap_block.c: level_db): -24 dB at knob 0, 0 dB at 50, +12 dB at
   100, 0.48 dB a step below 50 and 0.24 above. Apply puts the take's measured trim on the Clone item's Volume, so
   the clone's loudness is the real rig's from the first block; the knob's range clamps it. The block owns the
   curve — this is its inverse, and the two must move together. */
static float level_knob(float db)
{
    const float k = 50.0f + (db <= 0.0f ? db / 0.48f : db / 0.24f);
    return k < 0.0f ? 0.0f : k > 100.0f ? 100.0f : k;
}

/* The Clone item of bank slot `slot` inserted at `pos`, with Gain 100 (the clone alone: the entry's 50 would leave
   it half dry), its Volume at the header's level trim (the block's LEVEL, the curve's inverse) and the three tone
   bands neutral at 50 (the capture is the correction, not a taste). Both applies leave this block on the preset; the
   caller restores the preset when it fails. Returns the block's slot, or -1. */
static int place_clone(struct rig *r, int pos, int slot, const struct tcap_header *h)
{
    if (!r || !h || slot < 0 || slot >= TCAP_SLOTS || pos < 0 || pos > r->preset.count)
        return -1;
    if (rig_insert(r, pos, MENU_CLONE, IR_CLONE_SLOTS + slot) != 0)
        return -1;                              /* the bank slot has no record, or no room for it */
    int cap = r->preset.order[pos];
    int gain = cap >= 0 ? param_at_knob(r, cap, 0) : -1;
    int volume = cap >= 0 ? param_at_knob(r, cap, 1) : -1;
    if (cap < 0 || gain < 0 || volume < 0)
        return -1;
    rig_param_set(r, cap, gain, 100.0f);
    rig_param_set(r, cap, volume, level_knob(h->level_db));
    for (int knob = 2; knob <= 4; knob++) {
        const int k = param_at_knob(r, cap, knob);
        if (k >= 0)
            rig_param_set(r, cap, k, 50.0f);
    }
    return cap;
}

int tonecap_apply(struct rig *r, int source_slot, int slot, const struct tcap_header *h)
{
    int send_pos, source_pos;
    if (slot < 0 || slot >= TCAP_SLOTS || !h || tonecap_chain(r, source_slot, &send_pos, &source_pos) != 0)
        return -1;
    struct preset before = r->preset;
    for (int k = 0, n = rig_param_count(r, source_slot); k < n; k++) {  /* the source as it was measured */
        struct rig_param p;
        if (rig_param(r, source_slot, k, &p) == 0 && p.def.idx >= 0 && p.def.idx < TCAP_SOURCE_KNOBS)
            rig_param_set(r, source_slot, k, h->source_knobs[p.def.idx]);
    }
    if (rig_remove(r, send_pos) != 0)
        return -1;
    source_pos = tonecap_position(r, source_slot);
    if (source_pos < 0) {
        r->preset = before;
        rig_rebuild(r);
        return -1;
    }
    int cap = place_clone(r, source_pos + 1, slot, h);
    if (cap < 0) {                              /* not a place: leave the preset as it was */
        r->preset = before;
        rig_rebuild(r);
        return -1;
    }
    return cap;
}

/* The Guitar mode's apply: the capture at the head of the chain. The instrument enters the first block, so the clone
   must be that block: anything before it would feed the clone an already-processed signal, and the correction was
   measured on the instrument's own spectrum. */
int tonecap_apply_guit(struct rig *r, int slot, const struct tcap_header *h)
{
    if (!r || slot < 0 || slot >= TCAP_SLOTS || !h)
        return -1;
    struct preset before = r->preset;
    int cap = place_clone(r, 0, slot, h);
    if (cap < 0) {
        r->preset = before;
        rig_rebuild(r);
        return -1;
    }
    return cap;
}

int tonecap_header_mode(int capture_mode)
{
    switch (capture_mode) {
    case CAP_GUIT: return TCAP_GUIT;
    case CAP_STOMP: return TCAP_STOMP;
    case CAP_AMP: return TCAP_AMP;
    default: return -1;                         /* the Cabinet / IR: no TCAP mode */
    }
}

int tonecap_free_preset(const struct rig *r)
{
    for (int i = 0; i < PRESET_COUNT; i++)
        if (presets_origin(&r->src, i) == PRESET_EMPTY)
            return i;
    return -1;
}
