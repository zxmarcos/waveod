#include "model/rig.h"
#include "model/control.h"
#include "model/favorites.h"
#include "model/modulation.h"
#include "engine/audio_engine.h"
#include "engine/blocks.h"
#include "engine/cabir.h"
#include "fw/globals_format.h"
#include "model/param_format.h"
#include "model/route.h"
#include "platform/safety.h"
#include "platform/sdram.h"
#include "platform/time.h"
#include "ui/i18n.h"                       /* the notices */
#include <string.h>

static int knob_param(const struct rig *r, int slot, int knob);

static void emit(struct rig *r, enum rig_event ev, int a, int b)
{
    r->gen++;
    if (r->listener && !r->quiet)
        r->listener(r, ev, a, b);
}

void rig_listen(struct rig *r, rig_listener fn)
{
    r->listener = fn;
}

void rig_set_dirty(struct rig *r, int dirty)
{
    if (r->dirty == (dirty != 0))
        return;
    r->dirty = (uint8_t)(dirty != 0);
    emit(r, RIG_EV_DIRTY, r->dirty, 0);
}

void rig_set_controls(struct rig *r, const struct preset_controls *c, const struct preset_mods *m)
{
    struct preset_controls *now = &r->preset.controls;
    if (c->count != now->count || memcmp(c->c, now->c, (size_t)c->count * sizeof c->c[0]) != 0)
        memset(r->midi_sent, 0, sizeof r->midi_sent);
    for (int k = 0; k < CK_KEYS; k++)
        if (c->keymode[k] != now->keymode[k])
            r->alt_keys &= (uint8_t)~(1u << k);
    *now = *c;
    r->preset.mods = *m;
    rig_set_dirty(r, 1);
    r->gen++;                                   /* the screens and the modulators read them again */
}

static void notice(struct rig *r, const char *text)
{
    strncpy(r->notice, text, RIG_NOTICE_LEN - 1);
    r->notice[RIG_NOTICE_LEN - 1] = 0;
}

/* fmt (a text of the catalog) with its %d written as v: the model has no printf (the tests build it without LVGL) */
static void format_int(char *out, unsigned size, const char *fmt, int v)
{
    unsigned n = 0;
    for (const char *f = fmt; *f && n + 1 < size; f++) {
        if (f[0] != '%' || f[1] != 'd') {
            out[n++] = *f;
            continue;
        }
        char digits[12];
        int k = 0;
        unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
        do
            digits[k++] = (char)('0' + u % 10);
        while ((u /= 10) && k < (int)sizeof digits);
        if (v < 0 && n + 1 < size)
            out[n++] = '-';
        while (k > 0 && n + 1 < size)
            out[n++] = digits[--k];
        f++;
    }
    out[n] = 0;
}

/* a parameter at its default; its word is one the slot stores from now on */
static void set_default(struct preset_slot *s, const struct lib_param *p)
{
    if (p->idx >= PRESET_KNOBS)
        return;
    s->knobs[p->idx] = p->def;
    if (p->idx >= s->kn)
        s->kn = (uint8_t)(p->idx + 1);
}

/* FUN_00022230: defaults go to the knob positions the effect uses, the others keep their values (of the original's
   15; the words past them start from 0: they are stored only for an effect that uses them); a Cab / IR also gets
   the parameters of waveod's engine block at their defaults, whatever engine runs it (the knobs may hold another
   effect's) */
static void load_defaults(const struct catalog_item *item, struct preset_slot *s)
{
    struct lib_param p;
    for (int k = PRESET_KNOBS_V1; k < PRESET_KNOBS; k++)
        s->knobs[k] = 0.0f;
    s->kn = PRESET_KNOBS_V1;
    for (int k = 0; k < item->nparams; k++)
        if (catalog_param(item, k, &p) == 0)
            set_default(s, &p);
    const struct wvfx_desc *e = item->block ? 0 : blocks_engine(s->menu, 1);
    for (int k = 0; e && blocks_param(e, k, &p) == 0; k++)
        set_default(s, &p);
}

/* A preset stored when its effect had fewer parameters (or by a firmware that kept 15 words): the words past the
   stored ones at the effect's defaults, not at 0. */
static void fill_defaults(const struct catalog_item *item, struct preset_slot *s)
{
    struct lib_param p;
    int have = preset_slot_words(s);
    s->kn = (uint8_t)have;
    for (int k = 0; k < item->nparams; k++)
        if (catalog_param(item, k, &p) == 0 && p.idx >= have)
            set_default(s, &p);
}

/* A Cab / IR slot with MIC B off: its knob words are cleared (0 = MIC B's defaults). Some of them hold another
   effect's values in the original's presets (engine/cabmic.h), which MIC B turned on would take as its own. */
static void clear_mic_b(struct preset_slot *s)
{
    if ((s->menu != MENU_CAB && s->menu != MENU_IR) || s->knobs[CABIR_KNOB_B_SOURCE] >= 0.5f)
        return;
    for (int k = 0; k < CABIR_B_WORDS; k++)
        s->knobs[cabir_b_words[k]] = 0.0f;
}

void rig_resolve(const struct rig *r, struct preset *p)
{
    for (int i = 0; i < PRESET_SLOTS; i++) {
        struct preset_slot *s = &p->slot[i];
        if (s->menu < 0)
            continue;
        clear_mic_b(s);
        int menu = s->menu, index = 0;
        enum resolve_result res = catalog_resolve(&r->cat, &menu, s->id, &index);
        if (res == RESOLVE_INVALID) {
            s->menu = -1;
            continue;
        }
        s->menu = (int8_t)menu;
        s->index = (int16_t)index;
        struct catalog_item item;
        if (catalog_item(&r->cat, menu, index, &item) != 0)
            continue;
        if (res == RESOLVE_FALLBACK) {
            s->id = item.id;
            load_defaults(&item, s);
        } else {
            fill_defaults(&item, s);        /* (an uninstalled effect has no parameters: what is stored stays) */
        }
    }
    /* drop chain positions that point at empty slots */
    int n = 0;
    for (int pos = 0; pos < p->count; pos++) {
        int sl = p->order[pos];
        if (sl >= 0 && sl < PRESET_SLOTS && p->slot[sl].menu >= 0)
            p->order[n++] = (int8_t)sl;
    }
    for (int pos = n; pos < PRESET_SLOTS; pos++)
        p->order[pos] = -1;
    p->count = (uint8_t)n;
}

static void resolve_slots(struct rig *r)
{
    rig_resolve(r, &r->preset);
}

static void set_route(struct rig *r)
{
    struct chain_prog prog;
    route_program(&r->preset, &prog);
    chain_set_prog(&r->chain, &prog);
}

/* The chain just built starts. An overload the main loop has not dealt with yet (ui_tick) was the chain's before it: it
   must not switch this one off. One too heavy by itself trips the guard again. */
static void start_built(void)
{
    engine_overload_take();
    engine_resume();
}

/* Rebuild the running chain from r->preset; returns the number of slots that failed. */
static int rebuild(struct rig *r)
{
    route_fit(&r->preset);
    engine_suspend();
    r->failed = chain_build(&r->chain, &r->cat, &r->preset, rig_tempo(r));
    set_route(r);
    engine_set_preset_level(r->preset.volume, r->preset.pan);
    modulation_update(r, 0);                /* the routes of these slots before the chain runs */
    start_built();
    return r->failed;
}

/* Another preset: with the spillover the old chain's tails ring out in the interrupt (engine_spill) while the
   new one loads into the other side of the pools; without it, or when it does not fit beside them, as rebuild. */
static int rebuild_spill(struct rig *r)
{
    route_fit(&r->preset);
    struct chain *tail = &r->tail[r->chain.side];
    if (!chain_tail(&r->chain, tail) || !engine_spill(tail))
        return rebuild(r);
    r->failed = chain_build_side(&r->chain, &r->cat, &r->preset, rig_tempo(r), !tail->side);
    if (chain_out_of_memory(&r->chain)) {
        engine_suspend();                   /* cuts the tail: the whole pools for the new preset */
        r->failed = chain_build(&r->chain, &r->cat, &r->preset, rig_tempo(r));
    }
    set_route(r);
    engine_spill_fit(&r->chain);            /* what does not fit beside the new preset goes before it plays */
    engine_set_preset_level(r->preset.volume, r->preset.pan);
    modulation_update(r, 0);
    start_built();
    return r->failed;
}

/* the same modules in another order or routing: no reload */
static void relink(struct rig *r)
{
    engine_suspend();
    memcpy(r->chain.order, r->preset.order, sizeof r->chain.order);
    r->chain.count = r->preset.count;
    set_route(r);
    engine_resume();
}

int rig_init(struct rig *r, int avoid)
{
    rig_listener keep = r->listener;
    const struct globals *globals = r->globals;
    int (*boost)(int) = r->boost;
    memset(r, 0, sizeof *r);
    r->boost = boost;
    r->listener = keep;
    r->globals = globals;
    int err = catalog_open(&r->cat);
    if (!err)
        cabir_sources(&r->cat);
    presets_open(&r->src);
    presets_global_controls(&r->global);
    if (err) {
        notice(r, T(MSG_RIG_NO_LIBRARY));
        preset_clear(&r->preset, T(MSG_RIG_NO_LIBRARY_NAME));
        return -1;
    }
    int index = r->src.last_index;
    if (avoid == RIG_AVOID_ANY || avoid == index) {
        /* safe mode: the place of the power-up preset, an empty chain, nothing of it loaded */
        r->index = index;
        r->origin = presets_origin(&r->src, index);
        preset_clear(&r->preset, T(MSG_RIG_SAFE_MODE));
        safety_note_preset(SAFETY_NONE);
        rebuild(r);
        r->loads++;
        emit(r, RIG_EV_LOAD, index, 0);
        return 1;
    }
    rig_load(r, index);
    return 0;
}

/* Another preset than the one that plays, while one of rig_slot_name_in, rig_scene_revert and rig_swap looks at it
   (too big for the stack). None of them runs inside another: what they call and what they tell (emit, notice) does
   not lead to one. */
static struct preset other SDRAM_BSS;

int rig_slot_name_in(const struct rig *r, int index, int slot, int *pos, char *out, unsigned size)
{
    if (slot < 0 || slot >= PRESET_SLOTS || index < 0 || index >= PRESET_COUNT || !size)
        return -1;
    presets_load(&r->src, index, &other);
    const struct preset_slot *s = &other.slot[slot];
    int menu = s->menu, item_index = 0;
    struct catalog_item item;
    if (menu < 0 || catalog_resolve(&r->cat, &menu, s->id, &item_index) == RESOLVE_INVALID ||
        catalog_item(&r->cat, menu, item_index, &item) != 0)
        return -1;
    *pos = -1;
    for (int i = 0; i < other.count; i++)
        if (other.order[i] == slot)
            *pos = i;
    strncpy(out, item.name, size - 1);
    out[size - 1] = 0;
    return 0;
}

void rig_load(struct rig *r, int index)
{
    if (index < 0)
        index = PRESET_COUNT - 1;
    if (index >= PRESET_COUNT)
        index = 0;
    safety_note_preset(index);              /* a crash from here on is told against this preset */
    r->index = index;
    r->origin = presets_load(&r->src, index, &r->preset);
    resolve_slots(r);
    r->scene_chosen = 0;
    r->held_keys = 0;                       /* a key still down holds nothing of this preset (its release still runs) */
    memset(r->midi_sent, 0, sizeof r->midi_sent);
    r->dirty = 0;                           /* FUN_00021660: cleared without telling */
    if (r->boost)
        r->boost(r->preset.boost);          /* a clock that changes suspends the chain: no spillover, rebuild resumes */
    if (rebuild_spill(r))
        notice(r, T(MSG_RIG_NO_MEMORY_CHAIN));
    r->loads++;
    emit(r, RIG_EV_LOAD, index, 0);
}

int rig_slot_used(const struct rig *r, int slot)
{
    return slot >= 0 && slot < PRESET_SLOTS && r->preset.slot[slot].menu >= 0;
}

int rig_slot_item(const struct rig *r, int slot, struct catalog_item *out)
{
    if (!rig_slot_used(r, slot))
        return -1;
    const struct preset_slot *s = &r->preset.slot[slot];
    return catalog_item(&r->cat, s->menu, s->index, out);
}


int rig_mic_first(const struct rig *r, int slot)
{
    struct catalog_item item;
    if (rig_slot_item(r, slot, &item) != 0 || !item.block || !(item.block->flags & WVFX_ENGINE))
        return -1;                          /* the Cab / IR engine is the one engine block */
    return item.engine.nparams;
}

int rig_param_count(const struct rig *r, int slot)
{
    struct catalog_item item;
    return rig_slot_item(r, slot, &item) == 0 ? item.nparams : 0;
}

/* sync switch of parameter k (f2 = 0x1N: switch is parameter N), or -1 */
static int sync_switch(const struct lib_param *p)
{
    return (p->f2 & 0xf0) == 0x10 ? (p->f2 & 0x0f) : -1;
}

int rig_param(const struct rig *r, int slot, int k, struct rig_param *out)
{
    struct catalog_item item;
    if (rig_slot_item(r, slot, &item) != 0 || catalog_param(&item, k, &out->def) != 0)
        return -1;
    /* the chain's words (a modulator's moves show), a gliding one at where it goes */
    out->value = out->def.idx < PRESET_KNOBS ? chain_knob(&r->chain, slot, out->def.idx) : 0.0f;
    out->synced = 0;
    int sw = sync_switch(&out->def);
    struct lib_param swp;
    if (sw >= 0 && catalog_param(&item, sw, &swp) == 0 && swp.idx < PRESET_KNOBS &&
        chain_knob(&r->chain, slot, swp.idx) >= 1.0f) {
        out->synced = 1;
        out->def.min = 0;
        out->def.max = 10;
        out->def.step = 1;
    }
    param_format(&out->def, out->value, out->synced, out->text, sizeof out->text);
    return 0;
}

int rig_scene_editing(const struct rig *r)
{
    return r->scene_mode || r->scene_chosen || preset_scenes_used(&r->preset);
}

_Static_assert(SCENE_PARAMS == 32, "the limit's notice names it");

/* a scene parameter that no scene needs: the same value in all four and in the block now (a pedal may have it
   elsewhere, and a scene brings it back); its index or -1 */
static SDRAM_FUNC int scene_spare(const struct rig *r)
{
    const struct preset_scenes *sc = &r->preset.scenes;
    for (int i = 0; i < sc->nparams; i++) {
        const struct scene_param *sp = &sc->param[i];
        int n = 0;
        while (n < SCENE_COUNT && sp->value[n] == r->preset.slot[sp->slot].knobs[sp->knob])
            n++;
        if (n == SCENE_COUNT)
            return i;
    }
    return -1;
}

/* parameter (slot, knob position) becomes a scene parameter, every scene at its value now; its index or -1 */
static SDRAM_FUNC int scene_capture(struct rig *r, int slot, int idx)
{
    struct preset_scenes *sc = &r->preset.scenes;
    if (sc->nparams >= SCENE_PARAMS) {
        /* full: one that is alike in every scene is the preset's again (nothing sounds different; turned, it comes
           back by itself). Not in MANUAL: there the marks are the user's */
        int spare = r->scene_auto ? scene_spare(r) : -1;
        if (spare < 0) {
            notice(r, T(MSG_RIG_SCENE_LIMIT));
            return -1;
        }
        sc->param[spare] = sc->param[--sc->nparams];
    }
    struct scene_param *sp = &sc->param[sc->nparams];
    sp->slot = (int8_t)slot;
    sp->knob = (int8_t)idx;
    for (int n = 0; n < SCENE_COUNT; n++)
        sp->value[n] = r->preset.slot[slot].knobs[idx];
    return sc->nparams++;
}

/* 1 = it was to be the active scene's value only, but the scene parameters are full: it is every scene's */
static int set_knob(struct rig *r, int slot, int idx, float v)
{
    if (idx >= PRESET_KNOBS)
        return 0;
    int i = r->performing ? -1 : preset_scene_param(&r->preset, slot, idx);
    int captured = 0, full = 0;
    if (i < 0 && !r->performing && !r->preset_wide && r->scene_auto && rig_scene_editing(r)) {
        i = scene_capture(r, slot, idx);    /* turned while a scene plays: it belongs to the scenes from now on */
        captured = i >= 0;
        full = i < 0;
    }
    chain_ramp(&r->chain, slot, idx, v, 0); /* at once, a glide on its way (a scene's, a pedal's) dropped */
    r->preset.slot[slot].knobs[idx] = v;
    if (i >= 0)                             /* a scene parameter: the active scene's value */
        r->preset.scenes.param[i].value[r->preset.scenes.active] = v;
    if (!r->performing)                     /* (a while held link: not an edit, like set_on's) */
        rig_set_dirty(r, 1);
    if (captured)
        emit(r, RIG_EV_SCENE, r->preset.scenes.active, 0);
    return full;
}

int rig_param_set(struct rig *r, int slot, int k, float v)
{
    struct rig_param p;
    if (rig_param(r, slot, k, &p) != 0)
        return 0;
    float step = p.def.step > 0 ? p.def.step : 1.0f;
    if (v < p.def.min)
        v = p.def.min;
    if (v > p.def.max)
        v = p.def.max;
    long n = (long)((v - p.def.min) / step + (v >= p.def.min ? 0.5f : -0.5f));   /* quantize like 0x213CC */
    v = p.def.min + (float)n * step;
    if (v > p.def.max)
        v = p.def.max;
    if (v == p.value)
        return 0;
    float old = p.value;
    int full = set_knob(r, slot, p.def.idx, v);

    /* a sync switch (f2 = 0x2N) moves its value parameter N to 1/4 when turned on, to the default when off */
    if ((p.def.f2 & 0xf0) == 0x20 && (old >= 1.0f) != (v >= 1.0f)) {
        struct catalog_item item;
        struct lib_param vp;
        if (rig_slot_item(r, slot, &item) == 0 && catalog_param(&item, p.def.f2 & 0x0f, &vp) == 0)
            set_knob(r, slot, vp.idx, v >= 1.0f ? 4.0f : vp.def);
    }
    emit(r, RIG_EV_PARAM, slot, k);
    return full;
}

void rig_param_nudge(struct rig *r, int slot, int k, int steps)
{
    struct rig_param p;
    if (!steps || rig_param(r, slot, k, &p) != 0)
        return;
    float step = p.def.step > 0 ? p.def.step : 1.0f;
    rig_param_set(r, slot, k, p.value + (float)steps * step);
}

uint16_t rig_tempo(const struct rig *r)
{
    if (r->global_bpm)
        return r->global_bpm;
    return r->preset.bpm >= 40 && r->preset.bpm <= 300 ? r->preset.bpm : 120;
}

void rig_set_global_tempo(struct rig *r, uint16_t bpm)
{
    r->global_bpm = bpm >= 40 && bpm <= 300 ? bpm : 0;
    chain_set_tempo(&r->chain, rig_tempo(r));
}

void rig_set_bpm(struct rig *r, int bpm)
{
    bpm = bpm < 40 ? 40 : bpm > 300 ? 300 : bpm;
    if (r->preset.bpm == bpm)
        return;
    r->preset.bpm = (uint16_t)bpm;
    rig_set_dirty(r, 1);
    chain_set_tempo(&r->chain, rig_tempo(r));
}

void rig_set_boost(struct rig *r, int on)
{
    on = on != 0;
    if (r->preset.boost == on)
        return;
    r->preset.boost = (uint8_t)on;
    rig_set_dirty(r, 1);
    if (r->boost && r->boost(on))
        engine_resume();
}

/* the bit of `slot` in scene n's blocks */
static void scene_bit(struct rig *r, int n, int slot, int on)
{
    uint16_t bit = (uint16_t)(1u << slot);
    uint16_t *m = &r->preset.scenes.on[n];
    *m = on ? (uint16_t)(*m | bit) : (uint16_t)(*m & ~bit);
}

/* a new block (or no block) in `slot`: the same in every scene */
static void scene_all(struct rig *r, int slot, int on)
{
    for (int n = 0; n < SCENE_COUNT; n++)
        scene_bit(r, n, slot, on);
}

/* a block switched; by a performance control (rig.performing: auto-engaging pedals) it is not an edit */
static void set_on(struct rig *r, int slot, int on)
{
    r->preset.slot[slot].on = (uint8_t)on;
    r->chain.slot[slot].enabled = (uint8_t)on;
    if (r->performing)
        return;
    if (!rig_scene_editing(r))
        scene_all(r, slot, on);             /* no scenes in use: they stay alike */
    else
        scene_bit(r, r->preset.scenes.active, slot, on);
    rig_set_dirty(r, 1);
}

void rig_set_on(struct rig *r, int slot, int on)
{
    if (!rig_slot_used(r, slot) || (r->preset.slot[slot].on != 0) == (on != 0))
        return;
    set_on(r, slot, on != 0);
    emit(r, RIG_EV_ON, slot, 0);
}

void rig_knob_set(struct rig *r, int slot, int knob, float value)
{
    int k = rig_slot_used(r, slot) ? knob_param(r, slot, knob) : -1;
    if (k >= 0)
        rig_param_set(r, slot, k, value);
}

int rig_param_knob(const struct rig *r, int slot, int k)
{
    struct rig_param p;
    return rig_param(r, slot, k, &p) == 0 && p.def.idx < PRESET_KNOBS ? p.def.idx : -1;
}

#define GLIDE_BLOCKS 8                      /* ~12 ms: about the time between two readings of a pedal */
#define GLIDE_STEPS  20                     /* parameters with at least this many steps glide */
#define SCENE_GLIDE_BLOCKS 20               /* ~29 ms: a scene's new levels and tones without a click */

/* switches (tempo sync), named options and short ranges change at once, the others may glide */
static int glides(const struct rig_param *p)
{
    float step = p->def.step > 0 ? p->def.step : 1.0f;
    return (p->def.max - p->def.min) / step >= GLIDE_STEPS && (p->def.f2 & 0xf0) != 0x20 && !p->synced &&
           !p->def.options;
}

void rig_knob_glide(struct rig *r, int slot, int knob, float v)
{
    int k = rig_slot_used(r, slot) ? knob_param(r, slot, knob) : -1;
    struct rig_param p;
    if (k < 0 || rig_param(r, slot, k, &p) != 0)
        return;
    float step = p.def.step > 0 ? p.def.step : 1.0f;
    v = v < p.def.min ? p.def.min : v > p.def.max ? p.def.max : v;
    long n = (long)((v - p.def.min) / step + 0.5f);
    v = p.def.min + (float)n * step;
    if (r->preset.slot[slot].knobs[knob] == v)
        return;
    r->preset.slot[slot].knobs[knob] = v;
    chain_ramp(&r->chain, slot, knob, v, glides(&p) ? GLIDE_BLOCKS : 0);
}

void rig_exp(struct rig *r, int group, float pos)
{
    if (group < 0 || group >= EXP_GROUPS)
        return;
    control_exp(r, CK_EXP1A + group, pos, time_ms());
    emit(r, RIG_EV_EXP, group, 0);
}

void rig_exp_group(struct rig *r, int group)
{
    if (group < 0 || group > 1 || r->preset.exp_group == group)
        return;
    int from = r->preset.exp_group;
    r->preset.exp_group = (uint8_t)group;
    control_exp_group(r, CK_EXP1A + from, CK_EXP1A + group);
}
void rig_toggle(struct rig *r, int slot)
{
    if (!rig_slot_used(r, slot))
        return;
    set_on(r, slot, !r->preset.slot[slot].on);
    emit(r, RIG_EV_ON, slot, 0);
}

/* ---------------------------------------------------------------- scenes */

/* library order of the parameter at knob position `knob`, or -1 */
static int knob_param(const struct rig *r, int slot, int knob)
{
    struct catalog_item item;
    if (rig_slot_item(r, slot, &item) != 0)
        return -1;
    int n = rig_param_count(r, slot);
    for (int k = 0; k < n; k++) {
        struct lib_param p;
        if (catalog_param(&item, k, &p) == 0 && p.idx == knob)
            return k;
    }
    return -1;
}

/* a modulator moves the knob (it writes the word every block: a glide would fight it) */
static int modulated(const struct rig *r, int slot, int knob)
{
    const struct preset_controls *c = &r->preset.controls;
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (CK_IS_MOD(l->key) && l->action == CA_PARAM && l->slot == slot && control_knob(r, l) == knob)
            return 1;
    }
    return 0;
}

int rig_scene(struct rig *r, int n)
{
    if (n < 0 || n >= SCENE_COUNT)
        return -1;
    struct preset_scenes *sc = &r->preset.scenes;
    sc->active = (uint8_t)n;
    uint16_t woke = 0;                      /* blocks that come on: not heard on the way, their values at once */
    for (int slot = 0; slot < PRESET_SLOTS; slot++)
        if (rig_slot_used(r, slot)) {
            uint8_t on = (uint8_t)(sc->on[n] >> slot & 1u);
            if (on && !r->chain.slot[slot].enabled)
                woke |= (uint16_t)(1u << slot);
            r->preset.slot[slot].on = on;
            r->chain.slot[slot].enabled = on;
        }
    /* the scene's values glide in (a step in a level or a tone is a click), switches and options at once */
    for (int i = 0; i < sc->nparams; i++) {
        const struct scene_param *sp = &sc->param[i];
        if (!rig_slot_used(r, sp->slot))
            continue;
        float v = sp->value[n];
        r->preset.slot[sp->slot].knobs[sp->knob] = v;
        int k = knob_param(r, sp->slot, sp->knob);
        if (chain_knob(&r->chain, sp->slot, sp->knob) != v) {
            struct rig_param p;
            int glide = k >= 0 && !(woke >> sp->slot & 1u) && rig_param(r, sp->slot, k, &p) == 0 && glides(&p) &&
                        !modulated(r, sp->slot, sp->knob);
            chain_ramp(&r->chain, sp->slot, sp->knob, v, glide ? SCENE_GLIDE_BLOCKS : 0);
        }
        if (k >= 0)
            emit(r, RIG_EV_PARAM, sp->slot, k);
    }
    control_moment_held(r);                 /* a key still down keeps what it holds over the scene's */
    emit(r, RIG_EV_ALL_ON, -1, 0);
    emit(r, RIG_EV_SCENE, n, 0);
    return 0;
}

int rig_scene_active(const struct rig *r)
{
    return r->preset.scenes.active;
}

int rig_scene_param(const struct rig *r, int slot, int k)
{
    struct rig_param p;
    return rig_param(r, slot, k, &p) == 0 && preset_scene_param(&r->preset, slot, p.def.idx) >= 0;
}

int rig_scene_param_toggle(struct rig *r, int slot, int k)
{
    struct rig_param p;
    if (rig_param(r, slot, k, &p) != 0 || p.def.idx >= PRESET_KNOBS)
        return -1;
    struct preset_scenes *sc = &r->preset.scenes;
    int i = preset_scene_param(&r->preset, slot, p.def.idx);
    int now;
    if (i >= 0) {                           /* back to the preset: the value it has now, in every scene */
        sc->param[i] = sc->param[--sc->nparams];
        now = 0;
    } else if (scene_capture(r, slot, p.def.idx) < 0) {
        return -1;
    } else {
        now = 1;
    }
    rig_set_dirty(r, 1);
    emit(r, RIG_EV_SCENE, sc->active, 0);
    return now;
}

void rig_scene_set_name(struct rig *r, int n, const char *name)
{
    if (n < 0 || n >= SCENE_COUNT)
        return;
    char t[SCENE_NAME_LEN + 1];
    strncpy(t, name, SCENE_NAME_LEN);
    t[SCENE_NAME_LEN] = 0;
    int len = (int)strlen(t);
    while (len > 0 && t[len - 1] == ' ')
        t[--len] = 0;
    char def[SCENE_NAME_LEN + 1];
    rig_scene_name(r, -1 - n, def);
    if (strcmp(t, def) == 0)                /* the default name: stored as none */
        t[0] = 0;
    if (strcmp(t, r->preset.scenes.name[n]) == 0)
        return;
    memcpy(r->preset.scenes.name[n], t, sizeof t);
    rig_set_dirty(r, 1);
    emit(r, RIG_EV_SCENE, r->preset.scenes.active, 0);
}

/* n < 0: the default name of scene -1 - n */
void rig_scene_name(const struct rig *r, int n, char out[SCENE_NAME_LEN + 1])
{
    if (n >= 0 && n < SCENE_COUNT && r->preset.scenes.name[n][0]) {
        memcpy(out, r->preset.scenes.name[n], SCENE_NAME_LEN + 1);
        return;
    }
    if (n < 0)
        n = -1 - n;
    format_int(out, SCENE_NAME_LEN + 1, T(MSG_RIG_SCENE_DEFAULT), n % SCENE_COUNT + 1);
}

void rig_scene_copy(struct rig *r, int from, int to)
{
    struct preset_scenes *sc = &r->preset.scenes;
    if (from < 0 || from >= SCENE_COUNT || to < 0 || to >= SCENE_COUNT || from == to)
        return;
    sc->on[to] = sc->on[from];
    for (int i = 0; i < sc->nparams; i++)
        sc->param[i].value[to] = sc->param[i].value[from];
    rig_set_dirty(r, 1);
    if (to == sc->active)
        rig_scene(r, to);
    else
        emit(r, RIG_EV_SCENE, sc->active, 0);
}

int rig_scene_fill(struct rig *r, int slot, int k)
{
    struct preset_scenes *sc = &r->preset.scenes;
    if (slot < 0 || slot >= PRESET_SLOTS || !rig_slot_used(r, slot))
        return -1;
    int changed = 0;
    if (k < 0) {                            /* the block: on or off in every scene as in the active one */
        int on = sc->on[sc->active] >> slot & 1u;
        for (int n = 0; n < SCENE_COUNT; n++)
            if ((sc->on[n] >> slot & 1u) != (unsigned)on) {
                scene_bit(r, n, slot, on);
                changed = 1;
            }
    } else {
        struct rig_param p;
        if (rig_param(r, slot, k, &p) != 0 || p.def.idx >= PRESET_KNOBS)
            return -1;
        int i = preset_scene_param(&r->preset, slot, p.def.idx);
        if (i < 0)
            return -1;
        struct scene_param *sp = &sc->param[i];
        for (int n = 0; n < SCENE_COUNT; n++)
            if (sp->value[n] != sp->value[sc->active]) {
                sp->value[n] = sp->value[sc->active];
                changed = 1;
            }
    }
    if (changed) {
        rig_set_dirty(r, 1);
        emit(r, RIG_EV_SCENE, sc->active, 0);
    }
    return changed;
}

/* the slot holds the same effect in both presets */
static int same_block(const struct preset *a, const struct preset *b, int slot)
{
    return a->slot[slot].menu >= 0 && b->slot[slot].menu >= 0 && a->slot[slot].id == b->slot[slot].id;
}

int rig_scene_revert(struct rig *r, int n)
{
    if (n < 0 || n >= SCENE_COUNT)
        return -1;
    if (presets_load(&r->src, r->index, &other) == PRESET_EMPTY)
        return -1;
    rig_resolve(r, &other);
    struct preset_scenes *sc = &r->preset.scenes;
    const struct preset_scenes *ss = &other.scenes;
    static struct preset_scenes before SDRAM_BSS;
    before = *sc;
    for (int slot = 0; slot < PRESET_SLOTS; slot++)     /* blocks added since keep what they have */
        if (same_block(&r->preset, &other, slot)) {
            uint16_t bit = (uint16_t)(1u << slot);
            sc->on[n] = (uint16_t)((sc->on[n] & ~bit) | (ss->on[n] & bit));
        }
    for (int i = 0; i < sc->nparams; i++) {
        struct scene_param *sp = &sc->param[i];
        if (!same_block(&r->preset, &other, sp->slot))
            continue;
        int j = preset_scene_param(&other, sp->slot, sp->knob);
        sp->value[n] = j >= 0 ? ss->param[j].value[n] : other.slot[sp->slot].knobs[sp->knob];
    }
    memcpy(sc->name[n], ss->name[n], sizeof sc->name[n]);
    if (memcmp(&before, sc, sizeof before) != 0)
        rig_set_dirty(r, 1);
    if (n == sc->active)
        rig_scene(r, n);
    else
        emit(r, RIG_EV_SCENE, sc->active, 0);
    return 0;
}

void rig_overload_bypass(struct rig *r)
{
    chain_bypass_all(&r->chain);
    /* the scenes keep their blocks: emptying the active one left its key recalling silence from then on, while
       the others (alike until then) still brought the sound back */
    for (int i = 0; i < PRESET_SLOTS; i++) {                /* FUN_00022514: every slot, told one by one */
        r->preset.slot[i].on = 0;
        rig_set_dirty(r, 1);
        emit(r, RIG_EV_ON, i, 0);
    }
}

void rig_set_name(struct rig *r, const char *name)
{
    char n[PRESET_NAME_LEN + 1];
    strncpy(n, name, PRESET_NAME_LEN);
    n[PRESET_NAME_LEN] = 0;
    int len = (int)strlen(n);
    while (len > 0 && n[len - 1] == ' ')                /* stored names are compared trimmed */
        n[--len] = 0;
    if (strcmp(n, r->preset.name) == 0)
        return;
    memcpy(r->preset.name, n, sizeof n);
    if (r->dirty)
        r->gen++;                                       /* already modified: the screens still redraw the name */
    else
        rig_set_dirty(r, 1);
}

void rig_set_volume(struct rig *r, int volume)
{
    if (volume < 0)
        volume = 0;
    if (volume > 100)
        volume = 100;
    r->preset.volume = (uint8_t)volume;
    engine_set_preset_level(r->preset.volume, r->preset.pan);
    rig_set_dirty(r, 1);
    emit(r, RIG_EV_VOLUME, volume, 0);
}

/* a slot got another effect: quick knob and expression targets on a parameter it does not have go back to
   its first parameter, expression ranges outside it to its range (FUN_00021230) */
static void revalidate(struct rig *r, int slot, const struct catalog_item *item)
{
    struct preset *p = &r->preset;
    int n = rig_param_count(r, slot);
    struct lib_param first;
    int has_first = catalog_param(item, 0, &first) == 0;
    for (int i = 0; i < QUICK_KNOBS; i++)
        if (p->qk_target[i] == slot && p->qk_param[i] >= n)
            p->qk_param[i] = 0;
    for (int g = 0; g < EXP_GROUPS; g++)
        for (int t = 0; t < EXP_TARGETS; t++) {
            struct exp_target *x = &p->exp[g][t];
            if (x->slot != slot)
                continue;
            struct lib_param lp;
            int ok = x->param < n && catalog_param(item, x->param, &lp) == 0 && x->max <= lp.max &&
                     x->min >= lp.min;
            if (!ok && has_first) {
                x->param = 0;
                x->min = first.min;
                x->max = first.max;
            }
        }
}

/* the slots whose module did not load (out of memory, a broken module); an uninstalled one is not among them */
static uint32_t failed_slots(const struct rig *r)
{
    uint32_t mask = 0;
    for (int i = 0; i < PRESET_SLOTS; i++) {
        const struct chain_slot *s = &r->chain.slot[i];
        if (s->menu >= 0 && s->status != MODULE_OK && s->status != MODULE_MISSING)
            mask |= 1u << i;
    }
    return mask;
}

/* structural edit helper: apply, rebuild, roll back when a module does not fit. Only a failure the edit brought
   rolls it back: a slot that failed before (a preset that never fitted, a broken module) must not block every
   edit of the preset, removing that very block included. */
static int commit(struct rig *r, const struct preset *before, int slot, int assign)
{
    uint32_t was = failed_slots(r);         /* the running chain is `before`'s */
    rebuild(r);
    uint32_t now = failed_slots(r);
    int edited = slot >= 0 && slot < PRESET_SLOTS && r->preset.slot[slot].menu >= 0;
    if (!(now & ~was) && !(edited && (now >> slot & 1u))) {
        if (assign)                         /* FUN_00021138 / FUN_00021230 tell the assignments first */
            emit(r, RIG_EV_ASSIGN, slot, 0);
        rig_set_dirty(r, 1);
        emit(r, RIG_EV_CHAIN, slot, 0);
        return 0;
    }
    r->preset = *before;
    rebuild(r);
    notice(r, T(MSG_RIG_NO_MEMORY_BLOCK));
    return -1;
}

/* ---------------------------------------------------------------- favorites (model/favorites.h) */

static void param_name(const struct lib_param *p, char out[FAV_PNAME_LEN + 1])
{
    unsigned n = 0;
    while (p->name && n < FAV_PNAME_LEN && p->name[n]) {
        out[n] = p->name[n];
        n++;
    }
    out[n] = 0;
}

int rig_favorite_of(const struct rig *r, int slot, const char *name, struct favorite *out)
{
    memset(out, 0, sizeof *out);
    out->menu = -1;
    if (!rig_slot_used(r, slot) || !name || !name[0])
        return -1;
    const struct preset_slot *s = &r->preset.slot[slot];
    unsigned n = 0;
    while (n < FAV_NAME_LEN && name[n]) {
        out->name[n] = name[n];
        n++;
    }
    out->menu = s->menu;
    out->index = s->index;
    out->id = s->id;
    _Static_assert(PRESET_KNOBS <= FAV_KNOBS, "a favorite holds every word of a slot");
    out->n = (uint8_t)preset_slot_words(s);
    for (int i = 0; i < out->n; i++)
        out->knob[i] = s->knobs[i];
    for (int k = 0, count = rig_param_count(r, slot); k < count; k++) {
        struct rig_param p;
        if (rig_param(r, slot, k, &p) == 0 && p.def.idx < out->n && !out->knob_name[p.def.idx][0])
            param_name(&p.def, out->knob_name[p.def.idx]);
    }
    return 0;
}

/* a favorite's values into the block of its model: each parameter from the knob word saved under its name (the
   same place first), else from the same place when that one had no name; kept in the parameter's range */
static void favorite_knobs(struct rig *r, int slot, const struct favorite *f)
{
    int wide = r->preset_wide;
    r->preset_wide = 1;                     /* the block's values, not scene parameters taken on the way */
    for (int k = 0, count = rig_param_count(r, slot); k < count; k++) {
        struct rig_param p;
        char nm[FAV_PNAME_LEN + 1];
        if (rig_param(r, slot, k, &p) != 0)
            continue;
        param_name(&p.def, nm);
        int at = -1;
        if (p.def.idx < f->n && strcmp(f->knob_name[p.def.idx], nm) == 0)
            at = p.def.idx;
        for (int i = 0; i < f->n && at < 0 && nm[0]; i++)
            if (strcmp(f->knob_name[i], nm) == 0)
                at = i;
        if (at < 0 && p.def.idx < f->n && !f->knob_name[p.def.idx][0])
            at = p.def.idx;
        if (at < 0)
            continue;
        float v = f->knob[at];
        v = v < p.def.min ? p.def.min : v > p.def.max ? p.def.max : v;
        if (v != p.value) {
            set_knob(r, slot, p.def.idx, v);
            emit(r, RIG_EV_PARAM, slot, k);
        }
    }
    r->preset_wide = wide;
}

/* a model just chosen: its default favorite's values, if it has one */
static void model_default(struct rig *r, int slot)
{
    static struct favorite f;
    const struct preset_slot *s = &r->preset.slot[slot];
    int k = favorites_default(s->menu, s->id);
    if (k >= 0 && favorites_get(k, &f) == 0)
        favorite_knobs(r, slot, &f);
}

/* ---------------------------------------------------------------- auto cab */

/*
 * Auto cab (the original's Auto CAB Match, record 0 +0x11: FUN_00022230 -> FUN_0001eec8): a slot that gets an amp
 * takes the amp's cabinet to the Cab blocks after it. The library names the cabinet of each amp (lib_entry link_id,
 * an id of the IR directory; FUN_0001b250 -> FUN_000252a4).
 *
 * As the original does: every Cab block the amp plays through up to the next amp, never a User IR; nothing is
 * inserted; an amp without a cabinet of its own, or with one this pedal does not have, changes nothing; a cabinet
 * chosen by hand stays until an amp is chosen again.
 *
 * Not as the original does:
 *  - "after the amp" follows the routing, not the chain order: a lane beside the amp's is not after it, and where
 *    two amps are mixed the cabinet is neither's;
 *  - a Clone is an amp too: the cabinets after a capture are its own;
 *  - the cabinet's knobs stay (the original loads its defaults): here they are the microphones' too, and the
 *    browser loads every model it passes;
 *  - a block that becomes a Cab keeps the cabinet asked for (the original gives it the cabinet of the amp before).
 */
#define AMP_NONE  (-1)
#define AMP_MIXED (-2)

/* the Cab blocks (bit = slot) that play the amp in `slot`: the ones its signal reaches before another amp */
static uint32_t cabs_of_amp(const struct preset *p, int slot)
{
    struct route_plan pl;
    uint32_t cabs = 0;
    int8_t amp[ROUTE_ROWS];                 /* per strand: the amp its signal passed last */
    memset(amp, AMP_NONE, sizeof amp);
    if (!route_plan(&p->route, &pl)) {      /* a routing that cannot be played: the chain order */
        for (int pos = 0; pos < p->count; pos++) {
            int s = p->order[pos];
            if (s < 0 || s >= PRESET_SLOTS)
                continue;
            if (p->slot[s].menu == MENU_AMP || p->slot[s].menu == MENU_CLONE)
                amp[0] = (int8_t)s;
            else if (p->slot[s].menu == MENU_CAB && amp[0] == slot)
                cabs |= 1u << s;
        }
        return cabs;
    }
    for (int i = 0; i < pl.nop; i++) {
        const struct route_op *op = &pl.op[i];
        switch (op->kind) {
        case ROP_SRC:
            amp[op->a] = AMP_NONE;
            break;
        case ROP_TAP:
            amp[op->b] = amp[op->a];
            break;
        case ROP_MIX:                       /* a dry strand takes the other's amp; two amps make it neither's */
            if (amp[op->a] == AMP_NONE)
                amp[op->a] = amp[op->b];
            else if (amp[op->b] != AMP_NONE && amp[op->b] != amp[op->a])
                amp[op->a] = AMP_MIXED;
            break;
        case ROP_RUN:
            for (int c = pl.seg[op->b].first; c < pl.seg[op->b].end; c++) {
                int s = route_slot_at(p, c);
                if (s < 0)
                    continue;
                if (p->slot[s].menu == MENU_AMP || p->slot[s].menu == MENU_CLONE)
                    amp[op->a] = (int8_t)s;
                else if (p->slot[s].menu == MENU_CAB && amp[op->a] == slot)
                    cabs |= 1u << s;
            }
            break;
        default:
            break;
        }
    }
    return cabs;
}

/* `slot` just got `item` (before the chain is rebuilt: a rebuild that fails takes the cabinets back too) */
static void auto_cab(struct rig *r, int slot, const struct catalog_item *item)
{
    struct preset *p = &r->preset;
    int menu = MENU_CAB, index = 0;
    if (!r->globals || !r->globals->auto_cab || p->slot[slot].menu != MENU_AMP || item->engine.link_id == -1 ||
        catalog_resolve(&r->cat, &menu, (uint32_t)item->engine.link_id, &index) != RESOLVE_EXACT || menu != MENU_CAB)
        return;
    route_fit(p);                           /* a block just inserted has no cell before it */
    uint32_t cabs = cabs_of_amp(p, slot);
    for (int s = 0; s < PRESET_SLOTS; s++)
        if (cabs >> s & 1) {
            p->slot[s].index = (int16_t)index;
            p->slot[s].id = (uint32_t)item->engine.link_id;
        }
}

int rig_favorite_apply(struct rig *r, const struct favorite *f, int slot, int cell)
{
    int menu = f->menu, index = 0;
    if (catalog_resolve(&r->cat, &menu, f->id, &index) != RESOLVE_EXACT)
        return -2;
    if (slot >= 0) {
        if (rig_replace(r, slot, menu, index) != 0)
            return -1;
    } else if ((slot = rig_place(r, cell, menu, index)) < 0) {
        return -1;
    }
    favorite_knobs(r, slot, f);
    return slot;
}

int rig_replace(struct rig *r, int slot, int menu, int index)
{
    struct catalog_item item;
    if (!rig_slot_used(r, slot) || catalog_item(&r->cat, menu, index, &item) != 0)
        return -1;
    struct preset_slot *s = &r->preset.slot[slot];
    if (s->menu == menu && s->index == index)       /* FUN_00022230: nothing to do */
        return 0;
    struct preset before = r->preset;
    /* another menu: its assignments are forgotten (FUN_00021138); another model of the same menu: checked
       against it (FUN_00021230) */
    if (s->menu != menu)
        preset_unassign_slot(&r->preset, slot);
    preset_scene_forget(&r->preset, slot);  /* the knobs mean something else now */
    preset_controls_forget(&r->preset, slot, 1);
    s->menu = (int8_t)menu;
    s->index = (int16_t)index;
    s->id = item.id;
    load_defaults(&item, s);
    if (before.slot[slot].menu == menu)
        revalidate(r, slot, &item);
    auto_cab(r, slot, &item);
    if (commit(r, &before, slot, 1) != 0)
        return -1;
    model_default(r, slot);
    return 0;
}

int rig_insert(struct rig *r, int pos, int menu, int index)
{
    struct preset *p = &r->preset;
    struct catalog_item item;
    if (catalog_item(&r->cat, menu, index, &item) != 0)
        return -1;
    int slot = -1;
    for (int i = 0; i < PRESET_SLOTS && slot < 0; i++)
        if (p->slot[i].menu < 0)
            slot = i;
    if (slot < 0 || p->count >= PRESET_SLOTS) {
        notice(r, T(MSG_RIG_CHAIN_FULL));
        emit(r, RIG_EV_CHAIN_FULL, 0, 0);
        return -1;
    }
    if (pos < 0 || pos > p->count)
        pos = p->count;
    struct preset before = *p;
    preset_unassign_slot(p, slot);          /* the empty slot's leftovers (FUN_00022230 -> FUN_00021138) */
    struct preset_slot *s = &p->slot[slot];
    s->on = 1;                              /* knobs the effect does not use keep their old values */
    s->menu = (int8_t)menu;
    s->index = (int16_t)index;
    s->id = item.id;
    load_defaults(&item, s);
    p->route.cell[slot] = -1;               /* goes into the lane of the block before it (route_fit) */
    scene_all(r, slot, 1);
    for (int i = p->count; i > pos; i--)
        p->order[i] = p->order[i - 1];
    p->order[pos] = (int8_t)slot;
    p->count++;
    auto_cab(r, slot, &item);
    if (commit(r, &before, slot, 1) != 0)
        return -1;
    model_default(r, slot);
    return 0;
}

int rig_move(struct rig *r, int from, int to)
{
    struct preset *p = &r->preset;
    if (from < 0 || from >= p->count || to < 0 || to >= p->count)
        return -1;
    if (from == to)
        return 0;
    struct preset before = *p;
    int8_t slot = p->order[from];
    for (int i = from; i + 1 < p->count; i++)
        p->order[i] = p->order[i + 1];
    for (int i = p->count - 1; i > to; i--)
        p->order[i] = p->order[i - 1];
    p->order[to] = slot;
    return commit(r, &before, -1, 0);
}

int rig_remove(struct rig *r, int pos)
{
    struct preset *p = &r->preset;
    if (pos < 0 || pos >= p->count)
        return -1;
    struct preset before = *p;
    int slot = p->order[pos];
    for (int i = pos; i + 1 < p->count; i++)
        p->order[i] = p->order[i + 1];
    p->count--;
    p->order[p->count] = -1;
    if (slot >= 0 && slot < PRESET_SLOTS) {
        p->slot[slot].menu = -1;            /* FUN_00022430: knobs stay */
        p->slot[slot].index = 0;
        p->slot[slot].id = 0;
        p->slot[slot].on = 0;
        p->route.cell[slot] = -1;           /* the others keep their cells */
        preset_unassign_slot(p, slot);
        scene_all(r, slot, 0);
    }
    return commit(r, &before, slot, 1);
}

int rig_place(struct rig *r, int cell, int menu, int index)
{
    struct preset *p = &r->preset;
    struct catalog_item item;
    if (route_lane(&p->route, cell) == ROUTE_HIDDEN || route_slot_at(p, cell) >= 0 ||
        catalog_item(&r->cat, menu, index, &item) != 0)
        return -1;
    int slot = -1;
    for (int i = 0; i < PRESET_SLOTS && slot < 0; i++)
        if (p->slot[i].menu < 0)
            slot = i;
    if (slot < 0 || p->count >= PRESET_SLOTS) {
        notice(r, T(MSG_RIG_CHAIN_FULL));
        emit(r, RIG_EV_CHAIN_FULL, 0, 0);
        return -1;
    }
    struct preset before = *p;
    preset_unassign_slot(p, slot);
    struct preset_slot *s = &p->slot[slot];
    s->on = 1;
    s->menu = (int8_t)menu;
    s->index = (int16_t)index;
    s->id = item.id;
    load_defaults(&item, s);
    p->route.cell[slot] = (int8_t)cell;
    scene_all(r, slot, 1);
    route_apply_order(p);
    auto_cab(r, slot, &item);
    if (commit(r, &before, slot, 1) != 0)
        return -1;
    model_default(r, slot);
    return slot;
}

/* the order changed but not the modules */
static void reordered(struct rig *r)
{
    relink(r);
    rig_set_dirty(r, 1);
    emit(r, RIG_EV_CHAIN, -1, 0);
}

int rig_move_cell(struct rig *r, int slot, int cell)
{
    struct preset *p = &r->preset;
    if (!rig_slot_used(r, slot) || p->route.cell[slot] < 0 || route_lane(&p->route, cell) == ROUTE_HIDDEN ||
        p->route.cell[slot] == cell)
        return -1;
    int other = route_slot_at(p, cell);
    if (other >= 0)
        p->route.cell[other] = p->route.cell[slot];
    p->route.cell[slot] = (int8_t)cell;
    route_apply_order(p);
    reordered(r);
    return 0;
}

int rig_insert_cell(struct rig *r, int slot, int lane, int at)
{
    struct preset *p = &r->preset;
    struct preset_route next = p->route;
    if (!rig_slot_used(r, slot) || route_insert(p, &next, slot, lane, at) != ROUTE_INSERT_OK)
        return -1;
    p->route = next;
    route_apply_order(p);
    reordered(r);
    return 0;
}

int rig_route(struct rig *r, int mode, int split, int merge)
{
    if (!route_set(&r->preset, mode, split, merge))
        return 0;
    reordered(r);
    return 1;
}

void rig_joint(struct rig *r, int k, int value)
{
    if (!route_param_set(&r->preset.route, k, value))
        return;
    set_route(r);
    rig_set_dirty(r, 1);
}

int rig_route_in(struct rig *r, int row, int kind, int from, int col)
{
    if (!route_set_in(&r->preset, row, kind, from, col))
        return 0;
    reordered(r);
    return 1;
}

int rig_route_out(struct rig *r, int row, int kind, int to, int col)
{
    if (!route_set_out(&r->preset, row, kind, to, col))
        return 0;
    reordered(r);
    return 1;
}

int rig_route_mode(struct rig *r, int mode)
{
    if (!route_set_mode(&r->preset, mode))
        return 0;
    reordered(r);
    return 1;
}

int rig_route_third(struct rig *r, int on)
{
    if (!route_third(&r->preset, on))
        return 0;
    reordered(r);
    return 1;
}

void rig_rebuild(struct rig *r)
{
    cabir_sources(&r->cat);                 /* a user IR written: MIC B's list names it */
    if (rebuild(r))
        notice(r, T(MSG_RIG_NO_MEMORY_CHAIN));
}

void rig_library_writing(struct rig *r)
{
    lib_open(&r->cat.wvl, 0, 0);            /* nothing reads the library while it is rewritten */
}

void rig_library_changed(struct rig *r)
{
    catalog_reopen_wvlib(&r->cat);
    rig_resolve(r, &r->preset);             /* indices moved; a missing effect may be there now, or gone */
    rig_rebuild(r);
    emit(r, RIG_EV_CHAIN, -1, 0);
}

int rig_save(struct rig *r, int index)
{
    if (index < 0 || index >= PRESET_COUNT)
        return -1;
    int flash = engine_flash_begin();       /* the audio plays on: nothing in it reads the flash */
    int err = presets_store(&r->src, index, &r->preset);
    if (!err)
        presets_set_startup(&r->src, index);    /* and power up on it */
    engine_flash_end(flash);
    if (err) {
        char text[RIG_NOTICE_LEN];
        format_int(text, sizeof text, T(MSG_RIG_SAVE_FAILED), -err);
        notice(r, text);
        return -1;
    }
    int moved = r->index != index;
    r->index = index;
    r->origin = PRESET_USER;
    rig_set_dirty(r, 0);                    /* FUN_000210B4: told */
    emit(r, RIG_EV_SAVED, index, moved);
    return 0;
}

void rig_startup_poll(struct rig *r)
{
    uint32_t now = time_ms();
    if (r->loads != r->startup_loads) {
        r->startup_loads = r->loads;
        r->startup_at = now;
        return;
    }
    if (!r->loads || r->index < 0 || r->index >= PRESET_COUNT || r->index == r->src.last_index ||
        now - r->startup_at < RIG_STARTUP_AFTER_MS)
        return;
    int flash = engine_flash_begin();       /* the audio plays on: nothing in it reads the flash */
    if (presets_set_startup(&r->src, r->index) != 0)
        r->startup_at = now;                /* failed: tried again later, not on every pass */
    engine_flash_end(flash);
}

int rig_store_global(struct rig *r)
{
    int flash = engine_flash_begin();       /* the audio plays on: nothing in it reads the flash */
    int err = presets_store_global_controls(&r->global);
    engine_flash_end(flash);
    if (!err)
        presets_global_controls(&r->global);    /* as stored: what may not be global left out */
    return err;
}

int rig_swap(struct rig *r, int index)
{
    int from = r->index;
    if (index < 0 || index >= PRESET_COUNT || index == from)
        return -1;
    int vacant = presets_load(&r->src, index, &other) == PRESET_EMPTY;
    if (rig_save(r, index) != 0)
        return -1;
    int flash = engine_flash_begin();       /* the audio plays on: nothing in it reads the flash */
    /* a free place swapped with: the place the preset came from is the free one now, not an empty preset */
    int err = vacant ? presets_erase(&r->src, from) : presets_store(&r->src, from, &other);
    engine_flash_end(flash);
    if (err) {
        notice(r, T(MSG_RIG_SWAP_FAILED));
        return -1;
    }
    return 0;
}

int rig_erase(struct rig *r, int index)
{
    if (index < 0 || index >= PRESET_COUNT)
        return -10;
    int flash = engine_flash_begin();       /* the audio plays on: nothing in it reads the flash */
    int err = presets_erase(&r->src, index);
    engine_flash_end(flash);
    if (err) {
        char text[RIG_NOTICE_LEN];
        format_int(text, sizeof text, T(MSG_RIG_ERASE_FAILED), -err);
        notice(r, text);
    }
    return err;
}
