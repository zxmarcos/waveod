/* Scenes: their place in waveod's preset format and the rig switching them (model/rig.c, with the engine stubbed). */
#include "engine/module_loader.h"
#include "fw/catalog.h"
#include "fw/wv_preset.h"
#include "fw/wv_store.h"
#include "model/rig.h"
#include "test.h"
#include <string.h>

/* ---------------------------------------------------------------- the engine, stubbed: the rig's bookkeeping only */

static int builds;
static uint32_t broken_id;                  /* an effect whose module does not load (engine/chain.c load_slot) */

int chain_build(struct chain *c, const struct catalog *cat, const struct preset *p, uint16_t bpm)
{
    (void)cat;
    (void)bpm;
    builds++;
    int failed = 0;
    for (int i = 0; i < PRESET_SLOTS; i++) {
        struct chain_slot *s = &c->slot[i];
        s->menu = p->slot[i].menu;
        s->index = p->slot[i].index;
        s->id = p->slot[i].id;
        s->enabled = p->slot[i].on;
        memcpy(s->knobs, p->slot[i].knobs, sizeof s->knobs);
        s->status = s->menu < 0 ? MODULE_OK : s->index == CATALOG_MISSING ? MODULE_MISSING :
                    broken_id && s->id == broken_id ? MODULE_BAD_ELF : MODULE_OK;
        failed += s->status != MODULE_OK && s->status != MODULE_MISSING;   /* as the engine counts them */
    }
    memcpy(c->order, p->order, sizeof c->order);
    c->count = p->count;
    return failed;
}

void test_break_module(uint32_t id)
{
    broken_id = id;
}

void chain_set_tempo(struct chain *c, uint16_t bpm) { (void)c; (void)bpm; }
static int ramp_blocks[PRESET_SLOTS][PRESET_KNOBS];  /* the last chain_ramp's length per knob, -1 = none */
void chain_ramp(struct chain *c, int slot, int knob, float value, int blocks)
{
    c->slot[slot].knobs[knob] = value;
    ramp_blocks[slot][knob] = blocks;
}
void chain_bypass_all(struct chain *c)
{
    for (int i = 0; i < PRESET_SLOTS; i++)
        c->slot[i].enabled = 0;
}
int chain_build_side(struct chain *c, const struct catalog *cat, const struct preset *p, uint16_t bpm, int side)
{
    (void)side;
    return chain_build(c, cat, p, bpm);
}
int chain_out_of_memory(const struct chain *c) { (void)c; return 0; }
int engine_spill(struct chain *tail) { (void)tail; return 0; }
int engine_spill_fit(struct chain *next, int shared) { (void)next; (void)shared; return 0; }
int engine_spill_end(void) { return 0; }
int chain_build_over(struct chain *c, const struct catalog *cat, const struct preset *p, uint16_t bpm,
                     const struct chain *old, int *failed)
{
    (void)c, (void)cat, (void)p, (void)bpm, (void)old, (void)failed;
    return 0;
}
void engine_suspend(void) {}
void engine_resume(void) {}
static int overloaded;                      /* the guard switched the chain off, the main loop not told yet */
int engine_overload_take(void)
{
    int was = overloaded;
    overloaded = 0;
    return was;
}
int engine_flash_begin(void) { return 0; }
void engine_flash_end(int suspended) { (void)suspended; }
void engine_set_preset_level(uint8_t volume, int8_t pan) { (void)volume; (void)pan; }
void safety_note_preset(int index) { (void)index; }

/* ---------------------------------------------------------------- format */

static void test_format(void)
{
    static struct preset p, q;
    static uint8_t buf[4096];
    preset_clear(&p, "SCENES");
    for (int i = 0; i < 3; i++) {
        p.slot[i].menu = 3;
        p.slot[i].id = 0x100 + (uint32_t)i;
        p.slot[i].on = 1;
        p.slot[i].knobs[2] = 10.0f * (float)i;
        p.order[i] = (int8_t)i;
    }
    p.count = 3;
    preset_scenes_reset(&p);
    CHECK(p.scenes.on[0] == 7 && p.scenes.on[3] == 7 && !preset_scenes_used(&p), "reset: every scene = the blocks");
    int plain = wvp_encode(&p, buf, sizeof buf);
    CHECK(wvp_decode(buf, (unsigned)plain, &q) == 0 && q.scenes.on[2] == 7 && !preset_scenes_used(&q),
          "no scenes chunk: the blocks in every scene");

    /* scene 1 with block 1 off, a scene parameter, a name */
    p.scenes.on[1] = 5;
    strcpy(p.scenes.name[2], "SOLO");
    p.scenes.nparams = 1;
    p.scenes.param[0] = (struct scene_param){ 2, 2, { 20.0f, 35.0f, 50.0f, 20.0f } };
    int n = wvp_encode(&p, buf, sizeof buf);
    CHECK(n > plain && n - plain < 80, "the scenes chunk is small (%d bytes)", n - plain);
    CHECK(wvp_decode(buf, (unsigned)n, &q) == 0, "decode");
    CHECK(q.scenes.active == 0 && q.scenes.on[0] == 7 && q.scenes.on[1] == 5 && q.scenes.on[3] == 7,
          "masks %x %x %x", q.scenes.on[0], q.scenes.on[1], q.scenes.on[3]);
    CHECK(strcmp(q.scenes.name[2], "SOLO") == 0 && q.scenes.name[0][0] == 0, "names");
    CHECK(q.scenes.nparams == 1 && q.scenes.param[0].slot == 2 && q.scenes.param[0].knob == 2 &&
          q.scenes.param[0].value[1] == 35.0f && q.scenes.param[0].value[2] == 50.0f, "scene parameter");

    /* the slots are what plays: the active scene follows them */
    p.scenes.active = 1;
    p.slot[1].on = 1;
    p.slot[2].knobs[2] = 40.0f;
    n = wvp_encode(&p, buf, sizeof buf);
    wvp_decode(buf, (unsigned)n, &q);
    CHECK(q.scenes.active == 1 && q.scenes.on[1] == 7 && q.scenes.param[0].value[1] == 40.0f,
          "active scene from the slots");

    /* a malformed chunk: no scenes rather than garbage */
    unsigned at = (unsigned)plain;              /* the scenes chunk comes last */
    CHECK(buf[at] == 10, "scenes chunk tag");
    buf[at + 3 + 1] = 200;                      /* 200 scenes in a few bytes */
    wvp_decode(buf, (unsigned)n, &q);
    CHECK(q.scenes.on[1] == q.scenes.on[0] && q.scenes.nparams == 0, "malformed: the blocks in every scene");

    preset_unassign_slot(&p, 2);
    CHECK(p.scenes.nparams == 0, "removing a block forgets its scene parameters");
}

/* every chunk as big as it gets still fits WVP_MAX (the store's buffer) */
static void test_largest(void)
{
    static struct preset p;
    static uint8_t buf[8192];
    preset_clear(&p, "");
    memset(p.name, 'W', PRESET_NAME_LEN);
    memset(p.style, 'S', 10);
    for (int i = 0; i < PRESET_SLOTS; i++) {
        p.slot[i].menu = 3;
        p.slot[i].id = 0x100 + (uint32_t)i;
        p.slot[i].kn = PRESET_KNOBS;
        p.order[i] = (int8_t)i;
    }
    p.count = PRESET_SLOTS;
    p.controls.count = CONTROL_MAX;
    for (int i = 0; i < CONTROL_MAX; i++)
        p.controls.c[i] = (struct control){ .key = CK_EXP1A, .action = CA_MIDI, .arg = (uint8_t)i };
    for (int k = 0; k < CK_KEYS; k++) {
        memset(p.controls.label[k], 'L', CONTROL_LABEL);
        memset(p.controls.alt_label[k], 'M', CONTROL_LABEL);
    }
    for (int n = 0; n < SCENE_COUNT; n++) {
        memset(p.scenes.name[n], 'N', SCENE_NAME_LEN);
        p.scenes.on[n] = (uint16_t)n;
    }
    p.scenes.nparams = SCENE_PARAMS;
    for (int i = 0; i < SCENE_PARAMS; i++)
        p.scenes.param[i] = (struct scene_param){ (int8_t)(i % PRESET_SLOTS), (int8_t)(i / PRESET_SLOTS), { 1, 2, 3, 4 } };
    for (int m = 0; m < MOD_COUNT; m++)
        p.mods.m[m].type = MOD_LFO;
    p.route.in[2].kind = RIN_AUX;               /* lanes */
    int n = wvp_encode(&p, buf, sizeof buf);
    CHECK(n > 0 && n <= WVP_MAX, "the largest preset fits WVP_MAX (%d of %d bytes)", n, WVP_MAX);
    CHECK(n <= WVS_PAYLOAD_MAX, "and one record of the store");
}

/* ---------------------------------------------------------------- rig */

static int first_with_params(const struct rig *r, int from)
{
    for (int s = from; s < PRESET_SLOTS; s++)
        if (rig_slot_used(r, s) && rig_param_count(r, s) > 0)
            return s;
    return -1;
}

static void test_rig(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    rig_load(&r, 0);
    int a = first_with_params(&r, 0), b = a >= 0 ? first_with_params(&r, a + 1) : -1;
    CHECK(a >= 0 && b >= 0, "01A has two blocks with parameters");
    if (a < 0 || b < 0)
        return;
    int a_on = r.preset.slot[a].on;
    rig_toggle(&r, a);
    rig_toggle(&r, a);
    CHECK(!preset_scenes_used(&r.preset), "outside scene mode the four scenes stay alike");
    r.scene_mode = 1;

    /* switching a block changes the active scene only */
    rig_toggle(&r, a);
    CHECK((r.preset.scenes.on[0] >> a & 1u) == (unsigned)!a_on && (r.preset.scenes.on[1] >> a & 1u) == (unsigned)a_on,
          "toggle in scene 1 only");
    rig_set_dirty(&r, 0);
    int before = builds;
    CHECK(rig_scene(&r, 1) == 0 && rig_scene_active(&r) == 1, "to scene 2");
    CHECK(r.preset.slot[a].on == a_on && r.chain.slot[a].enabled == a_on, "scene 2 has the block as it was");
    CHECK(builds == before, "no chain rebuild");
    CHECK(!r.dirty, "switching scenes is not an edit");

    /* a scene parameter: its value per scene; the others shared */
    struct rig_param p;
    rig_param(&r, b, 0, &p);
    float base = p.value;
    CHECK(rig_scene_param_toggle(&r, b, 0) == 1 && rig_scene_param(&r, b, 0), "parameter 1 of the block per scene");
    CHECK(r.dirty, "marking is an edit");
    rig_param_nudge(&r, b, 0, 3);
    rig_param(&r, b, 0, &p);
    if (p.value == base) {                      /* at the top of its range */
        rig_param_nudge(&r, b, 0, -3);
        rig_param(&r, b, 0, &p);
    }
    float in2 = p.value;
    CHECK(in2 != base, "moved in scene 2");
    struct rig_param q;
    int shared = rig_param_count(&r, b) > 1 ? 1 : -1;
    float shared_v = 0;
    if (shared > 0) {
        rig_param_nudge(&r, b, shared, 2);
        rig_param(&r, b, shared, &q);
        shared_v = q.value;
    }
    rig_scene(&r, 0);
    rig_param(&r, b, 0, &p);
    CHECK(p.value == base, "scene 1 keeps its value (%g, %g)", p.value, base);
    CHECK(r.preset.slot[a].on == !a_on, "scene 1 has the block switched");
    if (shared > 0) {
        rig_param(&r, b, shared, &q);
        CHECK(q.value == shared_v, "a parameter of the preset is the same in every scene");
    }
    rig_scene(&r, 1);
    rig_param(&r, b, 0, &p);
    CHECK(p.value == in2, "scene 2 has its value back");

    /* the expression pedal moves it without changing the scene */
    r.performing++;
    rig_param_nudge(&r, b, 0, -2);
    r.performing--;
    int i = preset_scene_param(&r.preset, b, p.def.idx);
    CHECK(i >= 0 && r.preset.scenes.param[i].value[1] == in2, "pedal moves are not stored in the scene");

    /* names, copy */
    rig_scene_set_name(&r, 3, "solo");
    char name[SCENE_NAME_LEN + 1];
    rig_scene_name(&r, 3, name);
    CHECK(strcmp(name, "solo") == 0, "scene name");
    rig_scene_set_name(&r, 2, "Scene 3");
    CHECK(r.preset.scenes.name[2][0] == 0, "the default name is stored as none");
    rig_scene_name(&r, 2, name);
    CHECK(strcmp(name, "Scene 3") == 0, "a scene without a name shows the default");
    rig_scene_copy(&r, 1, 3);
    CHECK(r.preset.scenes.on[3] == r.preset.scenes.on[1] && r.preset.scenes.param[i].value[3] == in2, "copy");

    /* saved with the preset and back */
    rig_scene(&r, 1);
    CHECK(rig_save(&r, 200) == 0, "save as 51A");
    rig_load(&r, 1);
    rig_load(&r, 200);
    CHECK(rig_scene_active(&r) == 1 && rig_scene_param(&r, b, 0), "loaded in scene 2, the scene parameter kept");
    rig_param(&r, b, 0, &p);
    CHECK(p.value == in2 && r.preset.slot[a].on == a_on, "scene 2's values play");
    rig_scene(&r, 0);
    rig_param(&r, b, 0, &p);
    CHECK(p.value == base && r.preset.slot[a].on == !a_on, "scene 1 from the flash");
    rig_scene_name(&r, 3, name);
    CHECK(strcmp(name, "solo") == 0, "name from the flash");
    rig_scene_name(&r, 2, name);
    CHECK(strcmp(name, "Scene 3") == 0, "no name in the flash: the default");

    /* the active scene's value and switch in every scene (the Studio's "in every scene") */
    i = preset_scene_param(&r.preset, b, p.def.idx);
    rig_set_dirty(&r, 0);
    CHECK(i >= 0 && r.preset.scenes.param[i].value[1] == in2, "scene 2 differs before the fill");
    CHECK(rig_scene_fill(&r, b, 0) == 1 && r.dirty, "fill: changed, an edit");
    int alike = 1;
    for (int n = 0; n < SCENE_COUNT; n++)
        alike &= r.preset.scenes.param[i].value[n] == base;
    CHECK(alike && rig_scene_param(&r, b, 0), "every scene at scene 1's value, still a scene parameter");
    CHECK(rig_scene_fill(&r, b, 0) == 0, "fill again: nothing to change");
    if (shared > 0)
        CHECK(rig_scene_fill(&r, b, shared) == -1, "a parameter of the preset is refused");
    CHECK(rig_scene_fill(&r, a, -1) == 1, "the block's switch in every scene");
    for (int n = 0; n < SCENE_COUNT; n++)
        CHECK((r.preset.scenes.on[n] >> a & 1u) == (unsigned)!a_on, "block as in scene 1, scene %d", n + 1);
    CHECK(r.preset.slot[a].on == !a_on, "the block plays as before");
    CHECK(rig_scene_fill(&r, PRESET_SLOTS, -1) == -1, "no such slot");

    /* a new block is on in every scene; a removed one leaves no scene parameter */
    int pos = -1;
    for (int k = 0; k < r.preset.count; k++)
        if (r.preset.order[k] == b)
            pos = k;
    CHECK(rig_remove(&r, pos) == 0 && !rig_scene_param(&r, b, 0) && r.preset.scenes.nparams == 0, "removed");
    for (int n = 0; n < SCENE_COUNT; n++)
        CHECK(!(r.preset.scenes.on[n] >> b & 1u), "removed block off in scene %d", n + 1);
}

/* one step of parameter k, up unless it is at the top */
static void move(struct rig *r, int slot, int k)
{
    struct rig_param p;
    rig_param(r, slot, k, &p);
    rig_param_nudge(r, slot, k, p.value < p.def.max ? 1 : -1);
}

static float value(struct rig *r, int slot, int k)
{
    struct rig_param p;
    rig_param(r, slot, k, &p);
    return p.value;
}

/* the scene parameters of `slot` that are 0 in every scene */
static int alike_count(const struct rig *r, int slot)
{
    int n = 0;
    for (int i = 0; i < r->preset.scenes.nparams; i++) {
        const struct scene_param *p = &r->preset.scenes.param[i];
        n += p->slot == slot && !p->value[0] && !p->value[1] && !p->value[2] && !p->value[3];
    }
    return n;
}

/* turning a parameter while the scenes are in play makes it a scene parameter (KNOBS NA CENA: AUTO) */
static void test_auto(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    rig_load(&r, 0);
    int b = first_with_params(&r, 0);
    while (b >= 0 && rig_param_count(&r, b) <= 2)
        b = first_with_params(&r, b + 1);
    CHECK(b >= 0, "01A has a block with three parameters");
    if (b < 0 || rig_param_count(&r, b) <= 2)
        return;
    r.scene_auto = 1;
    float base = value(&r, b, 0);
    move(&r, b, 0);
    CHECK(!rig_scene_editing(&r) && !rig_scene_param(&r, b, 0), "no scenes in play: the preset's parameter");
    rig_param_set(&r, b, 0, base);

    r.scene_mode = 1;
    CHECK(rig_scene_editing(&r), "scene mode: scenes in play");
    rig_scene(&r, 1);
    move(&r, b, 0);
    float in2 = value(&r, b, 0);
    CHECK(rig_scene_param(&r, b, 0) && in2 != base, "turned in scene 2: a scene parameter");
    rig_scene(&r, 0);
    CHECK(value(&r, b, 0) == base, "scene 1 keeps the value it had");
    rig_scene(&r, 1);
    CHECK(value(&r, b, 0) == in2, "scene 2 its own");

    r.preset_wide++;                            /* a pasted block, a footswitch link */
    move(&r, b, 1);
    r.preset_wide--;
    CHECK(!rig_scene_param(&r, b, 1), "moves that stay the preset's are not captured");
    r.performing++;                             /* a pedal */
    move(&r, b, 1);
    r.performing--;
    CHECK(!rig_scene_param(&r, b, 1), "pedal moves are not captured");
    r.scene_auto = 0;
    move(&r, b, 1);
    CHECK(!rig_scene_param(&r, b, 1), "KNOBS NA CENA: MANUAL");
    r.scene_auto = 1;

    /* back to the stored scene */
    int on = r.preset.slot[b].on;
    CHECK(rig_save(&r, 201) == 0, "save as 51B");
    move(&r, b, 0);
    rig_toggle(&r, b);
    move(&r, b, 2);
    CHECK(value(&r, b, 0) != in2 && r.preset.slot[b].on != on && rig_scene_param(&r, b, 2), "scene 2 edited");
    float k2 = value(&r, b, 2);
    CHECK(rig_scene_revert(&r, 1) == 0, "revert scene 2");
    CHECK(value(&r, b, 0) == in2 && r.preset.slot[b].on == on, "scene 2 as stored");
    CHECK(value(&r, b, 2) != k2 && rig_scene_param(&r, b, 2), "a new scene parameter gets the stored value");
    rig_scene(&r, 0);
    CHECK(value(&r, b, 0) == base, "scene 1 untouched");

    /* the limit */
    int unused = -1;
    for (int s = PRESET_SLOTS - 1; s >= 0 && unused < 0; s--)
        if (!rig_slot_used(&r, s))
            unused = s;
    struct preset_scenes keep = r.preset.scenes;
    for (int i = 0; i < SCENE_PARAMS; i++)
        r.preset.scenes.param[i] = (struct scene_param){ (int8_t)unused, (int8_t)(i % PRESET_KNOBS), { 0, 0, 0, 1 } };
    r.preset.scenes.nparams = SCENE_PARAMS;
    r.notice[0] = 0;
    move(&r, b, 1);
    CHECK(!rig_scene_param(&r, b, 1) && r.notice[0], "full: the preset's, and a notice (%s)", r.notice);
    struct rig_param q;
    rig_param(&r, b, 1, &q);
    CHECK(rig_param_set(&r, b, 1, q.value > q.def.min ? q.def.min : q.def.max) == 1, "... which the caller is told");
    r.scene_auto = 0;
    CHECK(rig_param_set(&r, b, 1, q.value) == 0, "not in MANUAL: a knob without the mark is the preset's");
    r.scene_auto = 1;

    /* full, but one is the same in every scene: it gives its place */
    struct scene_param *alike = &r.preset.scenes.param[SCENE_PARAMS - 2];
    float *knob = &r.preset.slot[unused].knobs[alike->knob], was = *knob;
    alike->value[3] = 0;
    *knob = 5;                                  /* a pedal has it elsewhere: the scenes bring it back, so it stays */
    r.notice[0] = 0;
    move(&r, b, 1);
    CHECK(!rig_scene_param(&r, b, 1) && r.notice[0] && alike_count(&r, unused) == 1,
          "full: one alike but moved by a pedal keeps its place");
    *knob = 0;
    r.scene_auto = 0;
    CHECK(rig_scene_param_toggle(&r, b, 1) == -1 && alike_count(&r, unused) == 1,
          "MANUAL: what was marked by hand stays marked");
    r.scene_auto = 1;
    r.notice[0] = 0;
    rig_scene(&r, 1);
    float all = value(&r, b, 1);
    move(&r, b, 1);
    float own = value(&r, b, 1);
    CHECK(rig_scene_param(&r, b, 1) && !r.notice[0] && r.preset.scenes.nparams == SCENE_PARAMS,
          "full: the one alike gives its place, no notice (%s)", r.notice);
    CHECK(alike_count(&r, unused) == 0 && *knob == 0, "... and keeps its value, the preset's now");
    rig_scene(&r, 0);
    CHECK(own != all && value(&r, b, 1) == all, "the other scenes keep the value it had");
    *knob = was;
    r.preset.scenes = keep;
}

static int pos_of(const struct rig *r, int slot)
{
    for (int k = 0; k < r->preset.count; k++)
        if (r->preset.order[k] == slot)
            return k;
    return -1;
}

/* A block whose effect was uninstalled, or whose module does not load, must not block the preset's other edits
   (each was rolled back as "not enough memory", removing that block included). */
static void test_missing(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    rig_load(&r, 0);
    int a = first_with_params(&r, 0), b = a >= 0 ? first_with_params(&r, a + 1) : -1;
    CHECK(a >= 0 && b >= 0, "01A has two blocks with parameters");
    if (a < 0 || b < 0)
        return;

    /* a's effect uninstalled: kept as MISSING, passing the signal, no failure */
    r.preset.slot[a].index = CATALOG_MISSING;
    r.notice[0] = 0;
    rig_rebuild(&r);
    CHECK(r.chain.slot[a].status == MODULE_MISSING && r.failed == 0 && !r.notice[0],
          "an uninstalled effect is no memory failure (%s)", r.notice);
    int menu = r.preset.slot[b].menu, index = r.preset.slot[b].index, count = r.preset.count;
    CHECK(rig_insert(&r, 0, menu, index) == 0 && r.preset.count == count + 1, "a block inserted beside it");
    CHECK(rig_move(&r, 0, r.preset.count - 1) == 0, "a block moved");
    CHECK(rig_remove(&r, pos_of(&r, b)) == 0 && r.preset.count == count, "another block removed");
    CHECK(rig_remove(&r, pos_of(&r, a)) == 0 && !rig_slot_used(&r, a), "the missing block removed");

    /* a's module does not load: told, but the other edits go on; an edit that brings a failure is rolled back */
    rig_load(&r, 0);
    broken_id = r.preset.slot[a].id;
    r.notice[0] = 0;
    rig_rebuild(&r);
    CHECK(r.failed == 1 && r.notice[0], "a module that does not load is told");
    count = r.preset.count;
    CHECK(rig_remove(&r, pos_of(&r, b)) == 0 && r.preset.count == count - 1, "another block removed beside it");
    int am = r.preset.slot[a].menu, ai = r.preset.slot[a].index;
    count = r.preset.count;
    CHECK(rig_insert(&r, 0, am, ai) == -1 && r.preset.count == count, "a second copy of it is not inserted");
    CHECK(rig_remove(&r, pos_of(&r, a)) == 0 && r.failed == 0, "the block that does not load removed");
    broken_id = 0;
}

/* parameter k of `slot` with values far apart in scenes 1 and 2; its knob position, or -1 */
static int two_values(struct rig *r, int slot, int k)
{
    struct rig_param p;
    if (rig_param(r, slot, k, &p) != 0 || p.def.idx >= PRESET_KNOBS || p.def.min == p.def.max)
        return -1;
    rig_scene(r, 0);
    if (!rig_scene_param(r, slot, k) && rig_scene_param_toggle(r, slot, k) != 1)
        return -1;
    rig_param_set(r, slot, k, p.def.min);
    rig_scene(r, 1);
    rig_param_set(r, slot, k, p.def.max);
    return p.def.idx;
}

static void forget_ramps(void)
{
    memset(ramp_blocks, 0xff, sizeof ramp_blocks);
}

/* a scene's new values glide in (a level's step is a click); switches, options and a block coming on: at once */
static void test_glide(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    int gs = -1, gk = -1, os = -1, ok = -1;     /* a continuous parameter, one with named options */
    for (int preset = 0; preset < 40 && (gs < 0 || os < 0); preset++) {
        rig_load(&r, preset);
        for (int s = 0; s < PRESET_SLOTS; s++) {
            if (!rig_slot_used(&r, s))
                continue;
            for (int k = 0; k < rig_param_count(&r, s); k++) {
                struct rig_param p;
                if (rig_param(&r, s, k, &p) != 0 || p.def.idx >= PRESET_KNOBS || p.def.f2)
                    continue;
                float step = p.def.step > 0 ? p.def.step : 1.0f;
                if (gs < 0 && !p.def.options && (p.def.max - p.def.min) / step >= 50)
                    gs = s, gk = k;
                if (os < 0 && p.def.options && p.def.max > p.def.min)
                    os = s, ok = k;
            }
        }
        if (gs >= 0 && os >= 0)
            break;
        gs = gk = os = ok = -1;                 /* both in one preset */
    }
    CHECK(gs >= 0 && os >= 0, "a preset with a continuous parameter and one with options");
    if (gs < 0 || os < 0)
        return;
    r.scene_mode = 1;
    for (int n = 0; n < 2; n++) {               /* on in scenes 1 and 2 */
        rig_scene(&r, n);
        if (!r.preset.slot[gs].on)
            rig_toggle(&r, gs);
    }
    int gi = two_values(&r, gs, gk), oi = two_values(&r, os, ok);
    CHECK(gi >= 0 && oi >= 0, "both scene parameters");
    if (gi < 0 || oi < 0)
        return;

    forget_ramps();
    rig_scene(&r, 0);
    CHECK(ramp_blocks[gs][gi] > 0, "a continuous parameter glides into the scene (%d blocks)", ramp_blocks[gs][gi]);
    CHECK(ramp_blocks[os][oi] == 0, "named options change at once (%d)", ramp_blocks[os][oi]);
    struct rig_param p;
    rig_param(&r, gs, gk, &p);
    CHECK(p.value == p.def.min, "the parameter shows the scene's value");

    forget_ramps();
    rig_scene(&r, 0);
    CHECK(ramp_blocks[gs][gi] == -1, "the same scene again: nothing moves");

    /* the block off in scene 2: coming on in scene 1 it takes its value at once */
    rig_scene(&r, 1);
    if (r.preset.slot[gs].on)
        rig_toggle(&r, gs);
    forget_ramps();
    rig_scene(&r, 0);
    CHECK(r.chain.slot[gs].enabled && ramp_blocks[gs][gi] == 0, "a block coming on: its value at once (%d)",
          ramp_blocks[gs][gi]);
}

static int blocks_on(const struct rig *r)
{
    int n = 0;
    for (int i = 0; i < PRESET_SLOTS; i++)
        n += rig_slot_used(r, i) && r->preset.slot[i].on && r->chain.slot[i].enabled;
    return n;
}

/* a CPU overload switches the blocks off, it does not edit the scenes: recalling one brings its blocks back */
static void test_overload_bypass(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    rig_load(&r, 0);
    int all = blocks_on(&r);
    uint16_t mask = r.preset.scenes.on[0];
    CHECK(all > 1 && !preset_scenes_used(&r.preset), "01A: blocks on (%d), its scenes alike", all);
    rig_overload_bypass(&r);
    CHECK(blocks_on(&r) == 0 && r.dirty, "the overload: every block off, the preset edited");
    CHECK(r.preset.scenes.on[0] == mask && !preset_scenes_used(&r.preset),
          "the scenes keep their blocks (%x, was %x)", r.preset.scenes.on[0], mask);
    rig_scene(&r, 0);
    CHECK(blocks_on(&r) == all, "scene 1 again: its blocks back (%d of %d)", blocks_on(&r), all);

    /* scenes in use, the overload in scene 2: that scene is not emptied either */
    int a = -1;
    for (int i = 0; i < PRESET_SLOTS && a < 0; i++)
        if (rig_slot_used(&r, i) && r.preset.slot[i].on)
            a = i;
    r.scene_mode = 1;
    rig_scene(&r, 1);
    rig_toggle(&r, a);
    CHECK(blocks_on(&r) == all - 1, "scene 2 with one block less");
    rig_overload_bypass(&r);
    rig_scene(&r, 0);
    CHECK(blocks_on(&r) == all, "after an overload in scene 2: scene 1 whole");
    rig_scene(&r, 1);
    CHECK(blocks_on(&r) == all - 1 && !r.preset.slot[a].on, "... and scene 2 as it was");

    /* an overload still to be told when another preset loads, or this one is built again, was the old chain's (#58) */
    overloaded = 1;
    rig_load(&r, 1);
    CHECK(!engine_overload_take() && blocks_on(&r) > 1, "the old preset's overload is not the new one's");
    overloaded = 1;
    rig_rebuild(&r);
    CHECK(!engine_overload_take(), "... nor that of the chain built again");
}

/* swapping with a free place (the save screen): the preset goes there and the place it came from is free, not an
   empty preset; read from the flash again too. One of waveod's own records, then one of the original's. */
static void test_swap_free(void)
{
    static struct rig r;
    static struct preset p;
    static struct preset_source again;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    int a = -1, b = -1;                             /* two free places */
    for (int i = PRESET_COUNT - 1; i >= 0 && a < 0; i--)
        if (presets_origin(&r.src, i) == PRESET_EMPTY) {
            a = b;
            b = i;
        }
    CHECK(a >= 0, "two free places (%d, %d)", a, b);
    if (a < 0)
        return;

    CHECK(rig_save(&r, a) == 0 && r.index == a && presets_place(&r.src, a) == PLACE_WAVEOD, "01A saved at a free place");
    CHECK(rig_swap(&r, b) == 0 && r.index == b, "swapped with the other free place");
    CHECK(presets_origin(&r.src, a) == PRESET_EMPTY && presets_place(&r.src, a) == PLACE_EMPTY &&
          presets_origin(&r.src, b) == PRESET_USER, "the place it came from is free, the preset at the other");
    presets_open(&again);
    CHECK(presets_place(&again, a) == PLACE_EMPTY && presets_load(&again, a, &p) == PRESET_EMPTY &&
          presets_load(&again, b, &p) == PRESET_USER && strcmp(p.name, r.preset.name) == 0,
          "... as the flash has it (\"%s\")", p.name);
    CHECK(rig_swap(&r, a) == 0 && presets_origin(&r.src, a) == PRESET_USER && presets_place(&r.src, b) == PLACE_EMPTY,
          "and back");

    /* a preset of the original's, never saved by waveod: its place has no record to drop, only the map changes */
    int f = 119;
    rig_load(&r, f);
    int rec = presets_map_value(&r.src, f);
    char name[PRESET_NAME_LEN + 1];
    memcpy(name, r.preset.name, sizeof name);
    CHECK(presets_place(&r.src, f) == PLACE_ORIGINAL && r.origin != PRESET_EMPTY, "30D is the original's (\"%s\")", name);
    CHECK(rig_swap(&r, b) == 0 && presets_place(&r.src, f) == PLACE_EMPTY && presets_origin(&r.src, f) == PRESET_EMPTY &&
          presets_map_value(&r.src, f) == rec, "swapped with a free place: 30D is free, its record number kept");
    presets_open(&again);
    CHECK(presets_load(&again, f, &p) == PRESET_EMPTY && presets_load(&again, b, &p) == PRESET_USER &&
          strcmp(p.name, name) == 0, "... as the flash has it");

    /* two presets still change places */
    rig_load(&r, a);                                /* 01A's copy */
    CHECK(rig_swap(&r, b) == 0 && presets_load(&r.src, a, &p) == PRESET_USER && strcmp(p.name, name) == 0 &&
          presets_origin(&r.src, b) == PRESET_USER, "two presets swapped: both still there");
    rig_load(&r, a);
    CHECK(rig_swap(&r, f) == 0 && presets_place(&r.src, a) == PLACE_EMPTY && presets_load(&r.src, f, &p) == PRESET_USER &&
          strcmp(p.name, name) == 0, "30D back at its place");
}

/* deleting a stored preset (rig_erase: the presets screen, the Studio): its place is free, its record goes, the
   neighbours stay; the preset playing is left to its caller, which loads the free place again */
static void test_erase(void)
{
    static struct rig r;
    static struct preset p, keep, was;
    static struct preset_source again;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    int a = 50;                                     /* 13C, between two factory presets; put back at the end */
    CHECK(presets_load(&r.src, a, &was) != PRESET_EMPTY && presets_origin(&r.src, a - 1) != PRESET_EMPTY &&
          presets_origin(&r.src, a + 1) != PRESET_EMPTY, "13B, 13C, 13D hold presets");
    char before[PRESET_NAME_LEN + 1], after[PRESET_NAME_LEN + 1], name[PRESET_NAME_LEN + 1];
    char left[PRESET_NAME_LEN + 1], right[PRESET_NAME_LEN + 1];
    presets_name(&r.src, a - 1, left);
    presets_name(&r.src, a + 1, right);
    int places = (int)presets_place(&r.src, a - 1) * 3 + (int)presets_place(&r.src, a + 1);

    /* one of waveod's records: the map entry and the record go */
    CHECK(rig_save(&r, a) == 0 && presets_place(&r.src, a) == PLACE_WAVEOD, "01A saved at %d", a);
    uint16_t key = r.src.wmap[a];
    unsigned len;
    rig_load(&r, 0);
    CHECK(rig_erase(&r, a) == 0 && presets_place(&r.src, a) == PLACE_EMPTY && presets_origin(&r.src, a) == PRESET_EMPTY,
          "deleted: the place is free");
    CHECK(!wvs_get(WVS_PRESET, key, &len), "its record is gone (key %u)", key);
    presets_name(&r.src, a - 1, before);
    presets_name(&r.src, a + 1, after);
    CHECK(left[0] && right[0] && strcmp(before, left) == 0 && strcmp(after, right) == 0 &&
          (int)presets_place(&r.src, a - 1) * 3 + (int)presets_place(&r.src, a + 1) == places,
          "the neighbours stay (\"%s\", \"%s\")", before, after);
    presets_open(&again);
    CHECK(presets_place(&again, a) == PLACE_EMPTY && presets_load(&again, a, &p) == PRESET_EMPTY, "... as the flash has it");
    CHECK(rig_erase(&r, a) == 0 && presets_place(&r.src, a) == PLACE_EMPTY, "a free place deleted again: nothing to do");
    CHECK(rig_erase(&r, -1) == -10 && rig_erase(&r, PRESET_COUNT) == -10, "out of range: refused");
    CHECK(rig_save(&r, a) == 0 && presets_place(&r.src, a) == PLACE_WAVEOD, "the place takes a preset again");

    /* the preset playing, with changes: the stored one goes, the rig keeps what it plays until it loads again */
    rig_load(&r, a);
    rig_set_volume(&r, r.preset.volume == 30 ? 31 : 30);
    CHECK(r.dirty, "the preset playing has changes");
    CHECK(rig_erase(&r, a) == 0 && presets_place(&r.src, a) == PLACE_EMPTY && r.dirty && r.index == a,
          "deleted while it plays: the edits still play");
    rig_load(&r, a);
    CHECK(r.origin == PRESET_EMPTY && !r.dirty && r.preset.name[0] == 0, "loaded again: an empty preset, nothing changed");
    CHECK(presets_store(&r.src, a, &was) == 0, "13C put back");
    rig_load(&r, 0);

    /* one of the original's (never saved by waveod): only the map changes, its record number stays for the editor */
    int f = 118;
    presets_load(&r.src, f, &keep);
    int rec = presets_map_value(&r.src, f);
    presets_name(&r.src, f, name);
    CHECK(presets_place(&r.src, f) == PLACE_ORIGINAL, "30C is the original's (\"%s\")", name);
    CHECK(rig_erase(&r, f) == 0 && presets_place(&r.src, f) == PLACE_EMPTY && presets_map_value(&r.src, f) == rec,
          "deleted: 30C is free, its record number kept");
    presets_open(&again);
    CHECK(presets_load(&again, f, &p) == PRESET_EMPTY, "... as the flash has it");
    CHECK(presets_store(&r.src, f, &keep) == 0, "30C put back");
}

void test_scenes(void)
{
    test_swap_free();
    test_erase();
    test_overload_bypass();
    test_format();
    test_largest();
    test_rig();
    test_auto();
    test_missing();
    test_glide();
}
