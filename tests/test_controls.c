/* Footswitch links: the conversion of the original's functions, the format, and keys at work (model/control.c, with
   the engine stubbed in test_scenes.c). */
#include "fw/wv_preset.h"
#include "model/control.h"
#include "model/expression.h"
#include <math.h>
#include "test.h"
#include <string.h>

static int ran_fn, ran_scene, runs;

static void run(void *ctx, const struct control *l)
{
    (void)ctx;
    runs++;
    if (l->action == CA_FN)
        ran_fn = l->arg;
    else
        ran_scene = l->arg;
}

static int find(const struct preset_controls *c, int key, int mode, int when, int action, int slot, int arg)
{
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (l->key == key && (l->modes & mode) && l->when == when && l->action == action &&
            (slot < -1 || l->slot == slot) && (arg < 0 || l->arg == arg))
            return i;
    }
    return -1;
}

/* a parameter with a range of at least 3 steps in a used slot */
static int some_param(const struct rig *r, int *slot, struct rig_param *p)
{
    for (int s = 0; s < PRESET_SLOTS; s++)
        for (int k = 0; rig_slot_used(r, s) && k < rig_param_count(r, s); k++)
            if (rig_param(r, s, k, p) == 0 && p->def.idx < PRESET_KNOBS &&
                p->def.max - p->def.min >= 3 * (p->def.step > 0 ? p->def.step : 1)) {
                *slot = s;
                return k;
            }
    return -1;
}

static void test_legacy(void)
{
    static struct preset_source src;
    static struct preset p;
    presets_open(&src);
    presets_load(&src, 0, &p);
    const struct preset_controls *c = &p.controls;
    CHECK(c->count > 0 && c->count <= CONTROL_MAX, "01A: %d links", c->count);
    /* stomp A = CTRL 1: its member blocks */
    int members = 0;
    for (int s = 0; s < PRESET_SLOTS; s++)
        members += p.ctrl[0][s] == 1 && p.slot[s].menu >= 0;
    int blocks = 0;
    for (int i = 0; i < c->count; i++)
        blocks += c->c[i].key == CK_A && (c->c[i].modes & CM_STOMP) && c->c[i].action == CA_BLOCK;
    CHECK(members > 0 && blocks == members, "stomp A: the %d blocks of CTRL 1 (%d)", members, blocks);
    CHECK(find(c, CK_A, CM_PRESET, CW_PRESS, CA_FN, -2, -1) < 0 && find(c, CK_COMBO, CM_ALL, CW_PRESS, CA_FN, -2, -1) < 0
          && find(c, CK_TOE, CM_ALL, CW_PRESS, CA_FN, -2, -1) < 0, "the factory functions left to the global table");
    static struct preset_controls f, o;
    preset_controls_factory(&f);
    CHECK(find(&f, CK_A, CM_PRESET, CW_PRESS, CA_FN, -2, FSF_PRESET_A) >= 0, "factory global: preset A of the bank");
    CHECK(find(&f, CK_B, CM_SCENE, CW_PRESS, CA_SCENE, -2, 1) >= 0, "factory global: scene mode B = scene 2");
    CHECK(find(&f, CK_BANK_UP, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_BANK_UP) >= 0 &&
          find(&f, CK_BANK_UP, CM_SCENE, CW_HOLD, CA_FN, -2, FSF_BANK_UP) >= 0 &&
          find(&f, CK_BANK_DOWN, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_BANK_DOWN) >= 0,
          "factory global: scene mode BANK -/+ = bank -/+ (the BANK screen on WAIT), held too");
    {
        /* a global table stored by v0.4.1 or earlier: scene mode BANK -/+ = preset -/+, links of their own */
        static struct preset_controls old, mine;
        old = f;
        for (int i = 0; i < old.count; i++)
            if ((old.c[i].key == CK_BANK_DOWN || old.c[i].key == CK_BANK_UP) && old.c[i].action == CA_FN)
                old.c[i].modes &= (uint8_t)~CM_SCENE;
        for (int hold = 0; hold < 2; hold++) {
            struct control d = { .key = CK_BANK_DOWN, .modes = CM_SCENE, .when = hold ? CW_HOLD : CW_PRESS,
                                 .action = CA_FN, .slot = -1, .arg = FSF_PRESET_DOWN };
            preset_control_add(&old, &d);
            d.key = CK_BANK_UP;
            d.arg = FSF_PRESET_UP;
            preset_control_add(&old, &d);
        }
        mine = old;
        int n = old.count;
        CHECK(preset_controls_global_upgrade(&old) == 1 && old.count == n &&
              find(&old, CK_BANK_UP, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_BANK_UP) >= 0 &&
              find(&old, CK_BANK_DOWN, CM_SCENE, CW_HOLD, CA_FN, -2, FSF_BANK_DOWN) >= 0 &&
              find(&old, CK_BANK_UP, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_PRESET_UP) < 0 &&
              find(&old, CK_BANK_UP, CM_PRESET, CW_HOLD, CA_FN, -2, FSF_BANK_UP) >= 0,
              "global upgrade: the old scene mode BANK -/+ become bank -/+, preset mode kept");
        CHECK(preset_controls_global_upgrade(&old) == 0, "global upgrade: once only");
        int up = find(&mine, CK_BANK_UP, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_PRESET_UP);
        mine.c[up].arg = FSF_TAP;               /* the user chose something else: nothing changes */
        static struct preset_controls before;
        before = mine;
        CHECK(preset_controls_global_upgrade(&mine) == 0 && memcmp(&mine, &before, sizeof mine) == 0,
              "global upgrade: a group the user changed keeps the whole table as it is");
        /* the old default on a link shared with preset mode: split, the preset mode half kept */
        static struct preset_controls shared;
        memset(&shared, 0, sizeof shared);
        for (int k = 0; k < 2; k++)
            for (int hold = 0; hold < 2; hold++) {
                struct control l = { .key = (uint8_t)(k ? CK_BANK_UP : CK_BANK_DOWN), .modes = CM_SCENE | CM_PRESET,
                                     .when = hold ? CW_HOLD : CW_PRESS, .action = CA_FN, .slot = -1,
                                     .arg = k ? FSF_PRESET_UP : FSF_PRESET_DOWN };
                preset_control_add(&shared, &l);
            }
        CHECK(preset_controls_global_upgrade(&shared) == 1 && shared.count == 8 &&
              find(&shared, CK_BANK_UP, CM_PRESET, CW_PRESS, CA_FN, -2, FSF_PRESET_UP) >= 0 &&
              find(&shared, CK_BANK_UP, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_BANK_UP) >= 0 &&
              find(&shared, CK_BANK_UP, CM_SCENE, CW_PRESS, CA_FN, -2, FSF_PRESET_UP) < 0,
              "global upgrade: a link shared with preset mode split");
    }
    int tuner = find(&f, CK_COMBO, CM_PRESET, CW_PRESS, CA_FN, -2, FSF_TUNER);
    CHECK(tuner >= 0 && (f.c[tuner].modes & CM_SCENE) && (f.c[tuner].modes & CM_STOMP),
          "factory global: A+B = tuner, one link for the three modes");
    int global_ok = 1;
    for (int i = 0; i < f.count; i++)
        global_ok &= preset_control_global_ok(&f.c[i]);
    CHECK(global_ok && f.count >= 20, "factory global: %d links, functions and scenes only", f.count);
    CHECK(find(c, CK_AGAIN, CM_PRESET, CW_PRESS, CA_BLOCK, -2, -1) >= 0, "the preset CTRL on the active key again");

    /* every factory preset: each group as the preset's table, or the factory global one where it has none, does
       what the original's fields say */
    int groups_ok = 1, nothing = 0, bad = -1;
    for (int n = 0; n < PRESET_COUNT && groups_ok; n++) {
        static struct preset x;
        presets_load(&src, n, &x);
        preset_controls_original(&x, &o);
        const struct preset_controls *t = &x.controls;
        for (int key = 0; key < CK_COUNT; key++)
            for (int mode = CM_PRESET; mode <= CM_SCENE; mode <<= 1)
                for (int hold = 0; hold < 2; hold++) {
                    int own = 0;
                    for (int i = 0; i < t->count; i++)
                        own += t->c[i].key == key && (t->c[i].modes & mode) &&
                               (hold ? t->c[i].when == CW_HOLD : t->c[i].when != CW_HOLD);
                    const struct preset_controls *e = own ? t : &f;
                    int ne = 0, no = 0;
                    for (int i = 0; i < e->count; i++) {
                        const struct control *l = &e->c[i];
                        if (l->key != key || !(l->modes & mode) || (hold ? l->when != CW_HOLD : l->when == CW_HOLD))
                            continue;
                        if (l->action == CA_NOTHING) {
                            nothing++;
                            continue;
                        }
                        ne++;
                        if (find(&o, key, mode, l->when, l->action, l->slot, l->arg) < 0)
                            groups_ok = 0;
                    }
                    for (int i = 0; i < o.count; i++)
                        no += o.c[i].key == key && (o.c[i].modes & mode) &&
                              (hold ? o.c[i].when == CW_HOLD : o.c[i].when != CW_HOLD);
                    if (ne != no || !groups_ok) {
                        groups_ok = 0;
                        bad = n * 1000 + key * 10 + mode;
                    }
                }
    }
    CHECK(groups_ok, "240 factory presets: preset table + factory global = the original's fields (%d)", bad);

    /* a preset whose stomp D is TAP keeps it; one whose preset mode A does nothing gets a NOTHING link */
    static struct preset y;
    presets_load(&src, 0, &y);
    y.fs[FS_PRESET][0] = FSF_NONE;
    y.fs[FS_PRESET][1] = FSF_NONE;
    static struct preset_controls yc;
    preset_controls_legacy(&y, &yc);
    CHECK(find(&yc, CK_A, CM_PRESET, CW_PRESS, CA_NOTHING, -2, -1) >= 0 &&
          find(&yc, CK_A, CM_PRESET, CW_HOLD, CA_NOTHING, -2, -1) >= 0, "an empty key where the global has links: NOTHING");
    (void)nothing;

    /* the format: not stored while it is the conversion; stored (without the original's fields) once changed */
    static uint8_t buf[4096];
    int plain = wvp_encode(&p, buf, sizeof buf);
    static struct preset q;
    wvp_decode(buf, (unsigned)plain, &q);
    CHECK(q.controls.count == c->count, "plain: converted again on load");
    struct control l = { .key = CK_C, .modes = CM_STOMP, .when = CW_MOMENT, .action = CA_PARAM,
                         .slot = (int8_t)p.order[0], .arg = 1, .off = 10.0f, .on = 90.0f };
    CHECK(preset_control_add(&p.controls, &l) == 0, "add a link");
    strcpy(p.controls.label[2], "SOLO");
    p.controls.colour[2] = 1;
    int n = wvp_encode(&p, buf, sizeof buf);
    CHECK(n > 0 && n < plain + 6 * c->count + 80, "stored table: %d bytes (plain %d)", n, plain);
    wvp_decode(buf, (unsigned)n, &q);
    int i = find(&q.controls, CK_C, CM_STOMP, CW_MOMENT, CA_PARAM, p.order[0], 1);
    CHECK(q.controls.count == p.controls.count && i >= 0 && q.controls.c[i].off == 10.0f &&
          q.controls.c[i].on == 90.0f, "the table back, the parameter link's values");
    CHECK(strcmp(q.controls.label[2], "SOLO") == 0 && q.controls.colour[2] == 1, "label, colour");
    preset_controls_forget(&q, p.order[0], 1);
    CHECK(find(&q.controls, CK_C, CM_STOMP, CW_MOMENT, CA_PARAM, -2, -1) < 0, "another effect: parameter links go");
}

static void test_keys(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;
    struct rig_param p;
    int ps = -1, k = some_param(&r, &ps, &p);
    CHECK(k >= 0, "a parameter to link");
    if (k < 0)
        return;

    /* key D: two blocks (the second inverted) and a parameter, in stomp mode */
    int a = -1, b = -1;
    for (int pos = 0; pos < r.preset.count; pos++) {
        int s = r.preset.order[pos];
        if (s == ps || !rig_slot_used(&r, s))
            continue;
        if (a < 0)
            a = s;
        else if (b < 0)
            b = s;
    }
    for (int i = c->count - 1; i >= 0; i--)
        if (c->c[i].key == CK_D)
            preset_control_remove(c, i);
    float lo = p.def.min, hi = p.def.min + 2 * (p.def.step > 0 ? p.def.step : 1);
    struct control la = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_BLOCK, .slot = (int8_t)a };
    struct control lb = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_BLOCK, .slot = (int8_t)b, .arg = 1 };
    struct control lp = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_PARAM, .slot = (int8_t)ps,
                          .arg = (uint8_t)p.def.idx, .off = lo, .on = hi };
    preset_control_add(c, &la);
    preset_control_add(c, &lb);
    preset_control_add(c, &lp);
    rig_set_on(&r, a, 0);
    rig_set_on(&r, b, 1);
    rig_knob_set(&r, ps, p.def.idx, lo);
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 0, "key D off");
    CHECK(control_press(&r, CK_D, CM_STOMP, 0, run, 0) == 3, "a press acts on the three links");
    rig_param(&r, ps, k, &p);
    CHECK(r.preset.slot[a].on && !r.preset.slot[b].on && p.value == hi && r.chain.slot[a].enabled,
          "on: block on, the inverted one off, the parameter at its ON value");
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 1, "key D on");
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    rig_param(&r, ps, k, &p);
    CHECK(!r.preset.slot[a].on && r.preset.slot[b].on && p.value == lo, "off again: everything back");

    /* the state follows the block when it is switched elsewhere */
    rig_toggle(&r, a);
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 1, "the state is read back from the first block");

    /* momentary: on while down */
    for (int i = c->count - 1; i >= 0; i--)
        if (c->c[i].key == CK_C)
            preset_control_remove(c, i);
    lp.key = CK_C;
    lp.when = CW_MOMENT;
    preset_control_add(c, &lp);
    rig_knob_set(&r, ps, p.def.idx, lo);
    control_moment(&r, CK_C, CM_STOMP, 1, run, 0);
    rig_param(&r, ps, k, &p);
    CHECK(p.value == hi, "momentary: ON value while down");
    control_moment(&r, CK_C, CM_STOMP, 0, run, 0);
    rig_param(&r, ps, k, &p);
    CHECK(p.value == lo, "momentary: OFF value on release");
    CHECK(control_press(&r, CK_C, CM_STOMP, 0, run, 0) == 0, "a momentary link does nothing on the press");

    /* functions and scenes go to the caller */
    runs = 0;
    control_press(&r, CK_A, CM_PRESET, 0, run, 0);
    CHECK(runs == 1 && ran_fn == FSF_PRESET_A, "preset mode A: the function to the caller");
    control_press(&r, CK_B, CM_SCENE, 0, run, 0);
    CHECK(ran_scene == 1, "scene mode B: scene 2 to the caller");

    /* a removed block takes its links along */
    int pos = -1;
    for (int i = 0; i < r.preset.count; i++)
        if (r.preset.order[i] == a)
            pos = i;
    rig_remove(&r, pos);
    CHECK(find(c, CK_D, CM_STOMP, CW_PRESS, CA_BLOCK, a, -1) < 0 &&
          find(c, CK_D, CM_STOMP, CW_PRESS, CA_BLOCK, b, -1) >= 0, "removing a block removes its links only");
}

static void test_pedals(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;

    /* 01A: EXP 1A = the volume block's level, EXP 1B = the wah; the toe switch flips the group */
    const struct control *toe = control_first(&r, CK_TOE, CM_ALL, 0, CA_FN);
    CHECK(toe && toe->arg == FSF_EXP_AB && control_from_global(&r, CK_TOE, CM_ALL, 0, 0), "toe switch: EXP A/B (global)");
    int va = find(c, CK_EXP1A, CM_ALL, CW_PRESS, CA_PARAM, 1, -1);
    int wb = find(c, CK_EXP1B, CM_ALL, CW_PRESS, CA_PARAM, 4, -1);
    CHECK(va >= 0 && wb >= 0 && (c->c[va].flags & CF_ORDER), "EXP targets converted to parameter links");
    if (va < 0 || wb < 0)
        return;
    struct control vol = c->c[va];
    int knob = control_knob(&r, &vol);
    CHECK(knob >= 0, "the converted link finds its knob (%d)", knob);
    rig_set_dirty(&r, 0);
    control_exp(&r, CK_EXP1A, 1.0f, 10);
    CHECK(r.preset.slot[1].knobs[knob] == vol.on && r.chain.slot[1].knobs[knob] == vol.on, "toe: the max (%g)",
          r.preset.slot[1].knobs[knob]);
    control_exp(&r, CK_EXP1A, 0.0f, 20);
    CHECK(r.preset.slot[1].knobs[knob] == vol.off, "heel: the min");
    CHECK(!r.dirty, "pedal moves are not edits");

    /* curves */
    CHECK(control_curve(CC_SLOW, 0.5f) == 0.25f && control_curve(CC_FAST, 0.5f) == 0.75f &&
          control_curve(CC_LINEAR, 0.3f) == 0.3f, "curves");

    /* EXP 1 group B: the wah on, the volume block off */
    rig_set_on(&r, 1, 1);
    rig_set_on(&r, 4, 0);
    rig_exp_group(&r, 1);
    CHECK(r.preset.slot[4].on && !r.preset.slot[1].on, "group B: wah on, volume off");
    rig_exp_group(&r, 0);
    CHECK(!r.preset.slot[4].on && r.preset.slot[1].on, "group A again");

    /* an auto block on EXP 2: on when it moves, off after AUTO_OFF_MS at the heel */
    struct control au = { .key = CK_EXP2, .modes = CM_ALL, .action = CA_BLOCK, .slot = 4, .arg = 1 };
    preset_control_add(c, &au);
    rig_set_on(&r, 4, 0);
    rig_set_dirty(&r, 0);
    control_exp(&r, CK_EXP2, 0.5f, 1000);
    CHECK(r.preset.slot[4].on && r.chain.slot[4].enabled, "auto: on when the pedal moves");
    control_exp(&r, CK_EXP2, 0.0f, 2000);
    CHECK(!control_exp_tick(&r, 2000 + AUTO_OFF_MS - 1) && r.preset.slot[4].on, "auto: still on at the heel");
    CHECK(control_exp_tick(&r, 2000 + AUTO_OFF_MS) && !r.preset.slot[4].on, "auto: off after %d ms", AUTO_OFF_MS);
    CHECK(!r.dirty, "auto switching is not an edit");
    control_exp(&r, CK_EXP2, 0.0f, 3000);
    control_exp(&r, CK_EXP2, 0.3f, 3100);
    CHECK(!control_exp_tick(&r, 3000 + AUTO_OFF_MS) && r.preset.slot[4].on, "leaving the heel cancels the timer");

    /* the pedal links in the format: curve and flags kept */
    struct control cv = { .key = CK_EXP2, .modes = CM_ALL, .action = CA_PARAM, .slot = 4, .arg = 0,
                          .curve = CC_SLOW, .off = 1.0f, .on = 2.0f };
    preset_control_add(c, &cv);
    static uint8_t buf[4096];
    static struct preset q;
    int n = wvp_encode(&r.preset, buf, sizeof buf);
    wvp_decode(buf, (unsigned)n, &q);
    int i = find(&q.controls, CK_EXP2, CM_ALL, CW_PRESS, CA_PARAM, 4, 0);
    int j = find(&q.controls, CK_EXP1A, CM_ALL, CW_PRESS, CA_PARAM, 1, -1);
    CHECK(i >= 0 && q.controls.c[i].curve == CC_SLOW && q.controls.c[i].on == 2.0f, "pedal link: curve kept");
    CHECK(j >= 0 && (q.controls.c[j].flags & CF_ORDER), "converted link: library order kept");
}

/* new links from the assign screen (control_add_param) */
static void test_editing(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;
    struct rig_param p;
    int slot = -1, k = some_param(&r, &slot, &p);
    CHECK(k >= 0, "01A has a parameter to link");
    if (k < 0)
        return;
    int n0 = c->count;
    int i = control_add_param(&r, CK_B, CM_STOMP, CW_HOLD, slot, k);
    CHECK(i == n0 && c->c[i].key == CK_B && c->c[i].modes == CM_STOMP && c->c[i].when == CW_HOLD &&
          c->c[i].action == CA_PARAM && c->c[i].slot == slot && c->c[i].arg == p.def.idx && !(c->c[i].flags & CF_ORDER),
          "footswitch link: the key, mode, press and parameter");
    CHECK(c->c[i].off == p.value && c->c[i].on == (p.value < p.def.max ? p.def.max : p.def.min),
          "footswitch link: OFF = the value now, ON = the other end");
    int j = control_add_param(&r, CK_EXP2, CM_STOMP, CW_HOLD, slot, k);
    CHECK(j == i + 1 && c->c[j].modes == CM_ALL && c->c[j].when == CW_PRESS && c->c[j].off == p.def.min &&
          c->c[j].on == p.def.max && c->c[j].curve == CC_LINEAR, "pedal link: every mode, the whole range");
    struct rig_param q;
    CHECK(control_param_index(&r, &c->c[i], &q) == k && q.def.idx == p.def.idx, "the link's parameter back");
    int first = control_find_param(&r, slot, p.def.idx, 0);
    CHECK(first >= 0 && first <= i && control_find_param(&r, slot, p.def.idx, i + 1) == j &&
          control_find_param(&r, slot, p.def.idx, j + 1) < 0, "finding the parameter's links");
    CHECK(control_add_param(&r, CK_A, CM_STOMP, CW_PRESS, slot, rig_param_count(&r, slot)) < 0 && c->count == j + 1,
          "no such parameter: no link");

    /* the held key moves it, alone in its group */
    float target = c->c[i].on;
    control_press(&r, CK_B, CM_STOMP, 1, run, 0);
    CHECK(r.preset.slot[slot].knobs[p.def.idx] == target, "held B: the parameter at ON (%g)",
          r.preset.slot[slot].knobs[p.def.idx]);

    while (control_add_param(&r, CK_C, CM_STOMP, CW_PRESS, slot, k) >= 0)
        ;
    CHECK(c->count == CONTROL_MAX, "a full table refuses more (%d)", c->count);
}

/* learning a pedal (model/expression.c): it moved a quarter of its range and rested, or its toe switch */
static int learn_until(struct expression *x, const struct rig *r, const struct globals *g, int raw0, int raw1,
                       int ms, uint32_t *at)
{
    const int raw[2] = { raw0, raw1 };
    for (int t = 0; t < ms; t += 10) {
        test_now += 10;
        int key = expression_learn(x, r, g, raw);
        if (key >= 0) {
            *at = test_now;
            return key;
        }
    }
    return -1;
}

static void test_learn(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    static struct globals g;
    memset(&g, 0, sizeof g);
    g.exp_min[0] = g.exp_min[1] = 0;
    g.exp_max[0] = 200;
    g.exp_max[1] = 255;
    g.exp_toe[0] = 230;
    g.exp2_jack = EXP2_PEDAL;
    static struct expression x;
    expression_init(&x);
    uint32_t at = 0;
    test_now = 1000;

    expression_learn_start(&x);
    CHECK(learn_until(&x, &r, &g, 0, 0, 500, &at) < 0, "pedals at rest: nothing learned");
    uint32_t start = test_now;
    int key = learn_until(&x, &r, &g, 100 << 4, 0, 2000, &at);
    CHECK(key == CK_EXP1A && at - start >= LEARN_REST_MS, "EXP 1 to the middle: EXP 1A once it rests (%d, %u ms)",
          key, (unsigned)(at - start));

    r.preset.exp_group = 1;
    expression_learn_start(&x);
    key = learn_until(&x, &r, &g, 0, 0, 2000, &at);
    CHECK(key == CK_EXP1B, "back to the heel in group B: EXP 1B (%d)", key);

    expression_learn_start(&x);
    start = test_now;
    key = learn_until(&x, &r, &g, 250 << 4, 0, 2000, &at);
    CHECK(key == CK_TOE && at - start < LEARN_REST_MS, "a stomp past the threshold: the toe switch (%d)", key);

    expression_learn_start(&x);
    key = learn_until(&x, &r, &g, 250 << 4, 200 << 4, 2000, &at);
    CHECK(key == CK_EXP2, "EXP 2 (%d)", key);

    g.exp2_jack = EXP2_ONE_SWITCH;
    expression_learn_start(&x);
    CHECK(learn_until(&x, &r, &g, 250 << 4, 0, 1000, &at) < 0, "the EXP 2 jack with a footswitch: not a pedal");
    test_now = 0;
}

/* polls pedal EXP 1 at raw (+ jitter, its sign flipping every 10 ms) for ms; how many polls reported a move */
static int pedal_for(struct expression *x, struct rig *r, const struct globals *g, int raw, int jitter, int ms)
{
    int moves = 0;
    for (int t = 0; t < ms; t += 5) {
        test_now += 5;
        const int v[2] = { raw + ((t / 10) & 1 ? jitter : -jitter), 0 };
        moves += expression_poll(x, r, g, v, 0, 0);
    }
    return moves;
}

/* the pedal follows at once, ignores a pedal's jitter at rest, and a calibrated pedal reaches both ends */
static void test_pedal_response(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    static struct globals g;
    memset(&g, 0, sizeof g);
    g.exp_min[0] = 19;                      /* the pedal's own calibration (heel 22 .. toe 171 when played) */
    g.exp_max[0] = 171;
    g.exp_toe[0] = 180;
    static struct expression x;
    expression_init(&x);
    test_now = 1000;

    pedal_for(&x, &r, &g, 22 << 4, 0, 50);
    CHECK(x.pos[0] == 0.0f, "at the heel, a little above the calibrated heel: 0 (%g)", (double)x.pos[0]);
    int moves = pedal_for(&x, &r, &g, 22 << 4, 6, 500);
    CHECK(moves == 0 && x.pos[0] == 0.0f, "jitter of 6 counts at rest: no move (%d)", moves);
    pedal_for(&x, &r, &g, 60 << 4, 0, 400);
    moves = 0;
    for (int i = 0; i < 40; i++)
        moves += pedal_for(&x, &r, &g, (60 << 4) + (i % 5 == 2 ? 28 : i % 5 == 4 ? -28 : 0) + ((i / 2) & 1 ? 6 : -6),
                           0, 5);
    CHECK(moves == 0, "in the middle with peaks of 28 counts: no move (%d)", moves);

    pedal_for(&x, &r, &g, 170 << 4, 0, 10);
    CHECK(x.pos[0] > 0.9999f, "to the toe (a little short of the calibrated toe): 1 within 10 ms (%g)",
          (double)x.pos[0]);

    pedal_for(&x, &r, &g, 95 << 4, 0, 10);
    float lin = expression_position(&g, 0, 95 << 4), want = atanf(0.30933624f * lin) / 0.3f;
    float near = 24.0f / ((171 - 19) * 16.0f) / (1.0f - 2.0f * EXP_END_ZONE) * 1.01f;   /* the trail, EXP 1's curve */
    CHECK(lin > 0.45f && lin < 0.55f && fabsf(x.pos[0] - want) <= near,
          "to the middle: within the trail in 10 ms (%g, %g)", (double)x.pos[0], (double)want);
    pedal_for(&x, &r, &g, 95 << 4, 0, 400);
    CHECK(fabsf(x.pos[0] - want) < 0.001f, "... and there exactly once at rest (%g, %g)", (double)x.pos[0], (double)want);
    float mid = x.pos[0];
    moves = pedal_for(&x, &r, &g, 95 << 4, 7, 500);
    CHECK(moves == 0 && x.pos[0] == mid, "jitter in the middle: no move (%d)", moves);
    pedal_for(&x, &r, &g, (95 << 4) + 20, 0, 100);
    CHECK(x.pos[0] > mid, "20 counts further (0.8 %% of the range): it follows (%g)", (double)x.pos[0]);

    pedal_for(&x, &r, &g, 0, 0, 10);
    CHECK(x.pos[0] == 0.0f, "back to the heel: 0 within 10 ms (%g)", (double)x.pos[0]);
    test_now = 0;
}

/* the MIDI out bytes sent since the last call (TRS port; USB gets the same) */
static int sent(uint8_t *buf)
{
    uint8_t usb[64];
    int n = test_midi_out(0, buf, 64);
    return test_midi_out(1, usb, 64) == n && !memcmp(buf, usb, (size_t)n) ? n : -1;
}

/* a block link that flips its block by itself (CB_TOGGLE), from a footswitch and from a MIDI CC */
static void test_block_toggle(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;
    c->count = 0;
    int s[3], n = 0;
    for (int pos = 0; pos < r.preset.count && n < 3; pos++)
        if (rig_slot_used(&r, r.preset.order[pos]))
            s[n++] = r.preset.order[pos];
    CHECK(n == 3, "01A has three blocks");
    if (n != 3)
        return;
    struct preset_slot *b = r.preset.slot;
    struct control t = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_BLOCK, .slot = (int8_t)s[0],
                         .arg = CB_TOGGLE };
    preset_control_add(c, &t);
    t.slot = (int8_t)s[1];
    preset_control_add(c, &t);
    rig_set_on(&r, s[0], 1);
    rig_set_on(&r, s[1], 0);
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 1, "the light: the first one's block");
    CHECK(control_press(&r, CK_D, CM_STOMP, 0, run, 0) == 2 && !b[s[0]].on && b[s[1]].on, "a press swaps on and off");
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 0, "the light follows");
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(b[s[0]].on && !b[s[1]].on, "again: back");
    rig_set_on(&r, s[1], 1);
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(!b[s[0]].on && !b[s[1]].on, "one switched elsewhere meanwhile: each flips as it is");

    /* beside an on / off link: that one keeps the key's state, whatever the toggle before it shows */
    t.slot = (int8_t)s[2];
    t.arg = CB_ON;
    preset_control_add(c, &t);
    rig_set_on(&r, s[0], 1);
    rig_set_on(&r, s[2], 0);
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(!b[s[0]].on && b[s[2]].on, "with an on / off link: its block on, the toggle's flipped");
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(b[s[0]].on && !b[s[2]].on, "... and both back");

    /* a long press, and no momentary one */
    c->count = 0;
    t.arg = CB_TOGGLE;
    t.when = CW_HOLD;
    preset_control_add(c, &t);
    control_press(&r, CK_D, CM_STOMP, 1, run, 0);
    CHECK(b[s[2]].on, "a long press flips it too");
    t.when = CW_PRESS;
    CHECK(!control_moment_ok(&r, c, &t), "no toggle while held");
    t.arg = CB_ON;
    CHECK(control_moment_ok(&r, c, &t), "an on / off link: yes");

    /* a MIDI CC: a controller that sends 127 on every press, the block off as the preset has it (issue #23) */
    c->count = 0;
    t.key = CK_MIDI + 71;
    t.modes = CM_ALL;
    t.arg = CB_TOGGLE;
    preset_control_add(c, &t);
    rig_set_on(&r, s[2], 0);
    rig_set_dirty(&r, 0);
    CHECK(control_midi(&r, 71, 127, run, 0) == 1 && b[s[2]].on, "CC 71 at 127: on at the first press");
    CHECK(control_midi(&r, 71, 0, run, 0) == 0 && b[s[2]].on, "the 0 as the switch is let go: nothing");
    control_midi(&r, 71, 63, run, 0);
    CHECK(b[s[2]].on, "63: nothing");
    control_midi(&r, 71, 64, run, 0);
    CHECK(!b[s[2]].on, "64: off");
    control_midi(&r, 71, 127, run, 0);
    CHECK(b[s[2]].on, "127: on");
    control_midi(&r, 71, 127, run, 0);
    CHECK(!b[s[2]].on, "127 again: off");
    CHECK(!r.dirty, "not an edit, as the other MIDI moves");

    static uint8_t buf[4096];
    static struct preset q;
    t.key = CK_D;
    t.modes = CM_STOMP;
    preset_control_add(c, &t);
    wvp_decode(buf, (unsigned)wvp_encode(&r.preset, buf, sizeof buf), &q);
    CHECK(q.controls.count == 2 && q.controls.c[0].arg == CB_TOGGLE && q.controls.c[1].arg == CB_TOGGLE &&
          q.controls.c[0].action == CA_BLOCK && q.controls.c[1].slot == s[2], "the format keeps it");
}

/* MIDI keys (CK_MIDI + CC) and MIDI out links (CA_MIDI) */
static void test_midi_links(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;
    c->count = 0;
    struct rig_param p;
    int slot = -1, k = some_param(&r, &slot, &p);
    CHECK(k >= 0, "01A has a parameter to link");
    if (k < 0)
        return;
    uint8_t b[64];
    sent(b);

    /* a CC moving a parameter: every mode, the whole range, heel..toe = 0..127 */
    int i = control_add_param(&r, CK_MIDI + 20, CM_STOMP, CW_HOLD, slot, k);
    CHECK(i == 0 && c->c[i].modes == CM_ALL && c->c[i].when == CW_PRESS && c->c[i].off == p.def.min &&
          c->c[i].on == p.def.max, "MIDI key link: every mode, pressed, the whole range");
    CHECK(control_add_param(&r, CK_MIDI + 69, CM_ALL, CW_PRESS, slot, k) < 0 &&
          control_add_param(&r, CK_MIDI, CM_ALL, CW_PRESS, slot, k) < 0, "no links on CC 0 / 69");
    rig_set_dirty(&r, 0);
    CHECK(control_midi(&r, 20, 127, run, 0) == 1 && r.preset.slot[slot].knobs[p.def.idx] == p.def.max,
          "CC 20 at 127: the max (%g)", r.preset.slot[slot].knobs[p.def.idx]);
    control_midi(&r, 20, 0, run, 0);
    CHECK(r.preset.slot[slot].knobs[p.def.idx] == p.def.min, "CC 20 at 0: the min");
    CHECK(!r.dirty, "MIDI moves are not edits");
    CHECK(control_midi(&r, 21, 127, run, 0) == 0 && control_midi(&r, 69, 127, run, 0) == 0,
          "a CC without links: nothing (its fixed meaning)");

    /* a block from 64 up (arg 1: off), a function from 64 up */
    struct control blk = { .key = CK_MIDI + 85, .modes = CM_ALL, .action = CA_BLOCK, .slot = (int8_t)slot };
    struct control fn = { .key = CK_MIDI + 86, .modes = CM_ALL, .action = CA_FN, .arg = FSF_TAP };
    preset_control_add(c, &blk);
    preset_control_add(c, &fn);
    control_midi(&r, 85, 64, run, 0);
    int on = r.preset.slot[slot].on;
    control_midi(&r, 85, 63, run, 0);
    CHECK(on && !r.preset.slot[slot].on, "CC 85: the block on at 64, off at 63");
    runs = ran_fn = 0;
    control_midi(&r, 86, 0, run, 0);
    CHECK(runs == 0, "CC 86 at 0: the function does not run");
    control_midi(&r, 86, 127, run, 0);
    CHECK(runs == 1 && ran_fn == FSF_TAP, "CC 86 at 127: tap");

    /* a footswitch sending a CC: a press flips it, like a block (the LED follows) */
    c->count = 0;
    struct control out = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS };
    control_set_midi(&out, 0);
    CHECK(out.action == CA_MIDI && out.arg == 80 && out.slot == 0 && out.off == 0.0f && out.on == 127.0f &&
          !(out.flags & CF_PC), "MIDI out defaults: CC 80, channel 1, 0 / 127");
    out.slot = 2;
    control_set_midi(&out, 0);
    CHECK(out.slot == 2, "the channel kept");
    preset_control_add(c, &out);
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 0, "nothing sent yet: off");
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    int n = sent(b);
    CHECK(n == 3 && b[0] == 0xB2 && b[1] == 80 && b[2] == 127, "D: CC 80 127 on channel 3 (%d: %02X %d %d)", n, b[0],
          b[1], b[2]);
    CHECK(control_state(&r, CK_D, CM_STOMP, 0) == 1, "on now");
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    n = sent(b);
    CHECK(n == 3 && b[2] == 0 && control_state(&r, CK_D, CM_STOMP, 0) == 0, "D again: CC 80 0, off");

    c->c[0].when = CW_MOMENT;
    control_moment(&r, CK_D, CM_STOMP, 1, run, 0);
    n = sent(b);
    control_moment(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(n == 3 && b[2] == 127 && sent(b) == 3 && b[2] == 0, "momentary: 127 down, 0 up");

    /* a program change, on every press */
    struct control pc = { .key = CK_A, .modes = CM_STOMP, .when = CW_PRESS };
    control_set_midi(&pc, 1);
    pc.arg = 5;
    preset_control_add(c, &pc);
    control_press(&r, CK_A, CM_STOMP, 0, run, 0);
    control_press(&r, CK_A, CM_STOMP, 0, run, 0);
    n = sent(b);
    CHECK(n == 4 && b[0] == 0xC0 && b[1] == 5 && b[2] == 0xC0 && b[3] == 5, "A: program change 5 twice (%d)", n);
    CHECK(control_state(&r, CK_A, CM_STOMP, 0) < 0, "a program change has no state");

    /* a pedal sweeping a CC: sent when the value changes */
    struct control sw = { .key = CK_EXP2, .modes = CM_ALL };
    control_set_midi(&sw, 0);
    sw.arg = 11;
    preset_control_add(c, &sw);
    control_exp(&r, CK_EXP2, 0.5f, 100);
    n = sent(b);
    control_exp(&r, CK_EXP2, 0.501f, 110);
    CHECK(n == 3 && b[0] == 0xB0 && b[1] == 11 && b[2] == 64 && sent(b) == 0, "EXP 2 halfway: CC 11 64, once");
    control_exp(&r, CK_EXP2, 1.0f, 120);
    CHECK(sent(b) == 3 && b[2] == 127, "EXP 2 at the toe: 127");

    /* a CC sent on as another (MIDI key to MIDI out) */
    struct control tr = { .key = CK_MIDI + 7, .modes = CM_ALL };
    control_set_midi(&tr, 0);
    CHECK(tr.arg == 7, "MIDI key: its own number by default");
    tr.arg = 12;
    tr.on = 100.0f;
    preset_control_add(c, &tr);
    control_midi(&r, 7, 127, run, 0);
    CHECK(sent(b) == 3 && b[1] == 12 && b[2] == 100, "CC 7 at 127: CC 12 at 100");

    /* the format keeps them; a bad channel is dropped */
    c->c[c->count - 1].curve = CC_FAST;
    struct control bad = pc;
    bad.slot = 16;
    preset_control_add(c, &bad);
    static uint8_t buf[4096];
    static struct preset q;
    int len = wvp_encode(&r.preset, buf, sizeof buf);
    wvp_decode(buf, (unsigned)len, &q);
    CHECK(q.controls.count == c->count - 1, "decoded: %d links of %d", q.controls.count, c->count);
    int ok = q.controls.count == c->count - 1;
    for (int j = 0; ok && j < q.controls.count; j++) {
        const struct control *x = &q.controls.c[j], *y = &c->c[j];
        ok = x->key == y->key && x->action == y->action && x->slot == y->slot && x->arg == y->arg &&
             x->flags == y->flags && x->curve == y->curve && x->off == y->off && x->on == y->on && x->when == y->when;
    }
    CHECK(ok, "MIDI keys and MIDI out links kept (flags, channel, values, curve)");
    sent(b);
}

/* a CC's link as every version before CW_VALUE wrote it: every value of the CC acts, after loading too */
static void test_midi_every_value(void)
{
    static struct rig r;
    static struct preset q;
    static uint8_t buf[4096];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    int slot = 0;
    while (slot < PRESET_SLOTS - 1 && !rig_slot_used(&r, slot))
        slot++;
    struct preset_controls *c = &r.preset.controls;
    for (int curve = 0; curve < CC_COUNT; curve++) {
        struct control l = { .key = CK_MIDI + 20, .modes = CM_ALL, .action = CA_BLOCK, .slot = (int8_t)slot,
                             .curve = (uint8_t)curve };
        c->count = 0;
        preset_control_add(c, &l);
        int n = wvp_encode(&r.preset, buf, sizeof buf);
        CHECK(n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && q.controls.count == 1 &&
              q.controls.c[0].when == CW_PRESS && q.controls.c[0].curve == curve && !CONTROL_EXACT(&q.controls.c[0]),
              "an old CC link of curve %d loads as it was", curve);
        *c = q.controls;
        int acted = 0, right = 0;
        for (int v = 0; v < 128; v++) {
            rig_set_on(&r, slot, v < 64);
            acted += control_midi(&r, 20, v, run, 0);
            right += (r.preset.slot[slot].on != 0) == (v >= 64);
        }
        CHECK(acted == 128 && right == 128, "it acts at every value: %d, right %d of 128", acted, right);
    }
}

/* a MIDI CC's links for one value (CW_VALUE): they act each time that value arrives and at no other, beside links that
   follow the CC; the format keeps the value, an older firmware (when <= CW_MOMENT) drops the link */
static void test_midi_exact(void)
{
    static struct rig r;
    uint8_t b[64];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    sent(b);
    int slot = -1;
    for (int i = 0; i < PRESET_SLOTS && slot < 0; i++)
        if (rig_slot_used(&r, i))
            slot = i;
    CHECK(slot >= 0, "a block to switch (%d)", slot);
    struct preset_controls *c = &r.preset.controls;
    c->count = 0;

    struct control on = { .key = CK_MIDI + 20, .modes = CM_ALL, .action = CA_BLOCK, .slot = (int8_t)slot };
    struct control off = on, scene = on;
    control_set_exact(&on, 5);
    control_set_exact(&off, 100);
    off.arg = CB_REVERSED;
    control_set_exact(&scene, 0);
    scene.action = CA_SCENE;
    scene.slot = -1;
    scene.arg = 2;
    preset_control_add(c, &on);
    preset_control_add(c, &off);
    preset_control_add(c, &scene);
    rig_set_on(&r, slot, 0);
    int before = runs;
    int others = 0;
    for (int v = 0; v < 128; v++)
        if (v != 0 && v != 5 && v != 100)
            others += control_midi(&r, 20, v, run, 0);
    CHECK(others == 0 && !r.preset.slot[slot].on && runs == before, "CC 20 at the other 125 values: nothing");
    CHECK(control_midi(&r, 20, 5, run, 0) == 1 && r.preset.slot[slot].on, "CC 20 = 5: the block on");
    control_midi(&r, 20, 5, run, 0);
    CHECK(r.preset.slot[slot].on, "= 5 again: still on");
    CHECK(control_midi(&r, 20, 100, run, 0) == 1 && !r.preset.slot[slot].on, "= 100: off");
    CHECK(control_midi(&r, 20, 0, run, 0) == 1 && runs == before + 1, "= 0: the scene, once");
    CHECK(control_midi(&r, 21, 5, run, 0) == 0, "another CC at 5: nothing");

    /* the assign screen's search: a link for one value is found by that value only, one that follows the CC by any */
    int key = CK_MIDI + 20;
    CHECK(control_find_block(&r, key, slot, 0, 5) == 0 && control_find_block(&r, key, slot, 0, 100) == 1 &&
          control_find_block(&r, key, slot, 0, 9) < 0, "found at 5 and at 100, not at 9");
    struct control every = { .key = (uint8_t)key, .modes = CM_ALL, .action = CA_BLOCK, .slot = (int8_t)slot };
    preset_control_add(c, &every);
    CHECK(control_find_block(&r, key, slot, 0, 9) == 3, "one that follows the CC: at 9 too");
    c->count--;

    c->c[0].arg = CB_TOGGLE;
    control_midi(&r, 20, 5, run, 0);
    int first = r.preset.slot[slot].on;
    control_midi(&r, 20, 6, run, 0);
    control_midi(&r, 20, 5, run, 0);
    CHECK(first && !r.preset.slot[slot].on, "a toggle flips at each 5");

    /* a controller that alternates 127 and 0 itself, one value per press (issue #57): a toggle for each value flips at
       every press, whatever the block and the controller start at */
    c->count = 0;
    struct control flip = every;
    flip.arg = CB_TOGGLE;
    control_set_exact(&flip, 127);
    preset_control_add(c, &flip);
    control_set_exact(&flip, 0);
    preset_control_add(c, &flip);
    for (int start = 0; start < 4; start++) {
        int state = start & 1, flips = 0;
        rig_set_on(&r, slot, state);
        for (int press = 0; press < 4; press++) {
            control_midi(&r, 20, (press + (start >> 1)) & 1 ? 0 : 127, run, 0);
            flips += r.preset.slot[slot].on == (state ^= 1);
        }
        CHECK(flips == 4, "block %s, first value %d: %d of 4 presses flip it", start & 1 ? "on" : "off",
              start >> 1 ? 0 : 127, flips);
    }

    /* a MIDI out: the one value, every time; a program change; beside a link that follows every value */
    c->count = 0;
    struct control cc = { .key = CK_MIDI + 20, .modes = CM_ALL };
    struct control pc = cc, follow = cc;
    control_set_midi(&cc, 0);
    cc.arg = 30;
    cc.on = 77.0f;
    control_set_exact(&cc, 64);
    control_set_midi(&pc, 1);
    pc.arg = 9;
    control_set_exact(&pc, 3);
    control_set_midi(&follow, 0);
    follow.arg = 31;
    preset_control_add(c, &cc);
    preset_control_add(c, &pc);
    CHECK(control_midi(&r, 20, 127, run, 0) == 0 && sent(b) == 0, "= 127: nothing sent");
    control_midi(&r, 20, 64, run, 0);
    int n = sent(b);
    control_midi(&r, 20, 64, run, 0);
    CHECK(n == 3 && b[1] == 30 && b[2] == 77 && sent(b) == 3, "= 64: CC 30 at 77, each time");
    control_midi(&r, 20, 3, run, 0);
    CHECK(sent(b) == 2 && b[0] == 0xC0 && b[1] == 9, "= 3: program change 9");
    preset_control_add(c, &follow);
    CHECK(control_midi(&r, 20, 10, run, 0) == 1 && sent(b) == 3 && b[1] == 31 && b[2] == 10,
          "beside them, a link that follows the CC");

    /* a parameter glides to its value; at the others it stays */
    int pslot = -1, k = -1;
    struct rig_param p;
    for (int i = 0; i < PRESET_SLOTS && k < 0; i++)
        for (int j = 0; rig_slot_used(&r, i) && j < rig_param_count(&r, i) && k < 0; j++)
            if (rig_param(&r, i, j, &p) == 0 && p.def.idx < PRESET_KNOBS && p.def.max > p.def.min)
                pslot = i, k = j;
    CHECK(k >= 0, "a parameter to move");
    c->count = 0;
    int at = control_add_param(&r, CK_MIDI + 20, CM_ALL, CW_PRESS, pslot, k);
    CHECK(at == 0, "its link");
    control_set_exact(&c->c[0], 40);
    int knob = control_knob(&r, &c->c[0]);
    c->c[0].on = p.def.min;
    control_midi(&r, 20, 40, run, 0);
    float low = r.preset.slot[pslot].knobs[knob];
    c->c[0].on = p.def.max;
    control_midi(&r, 20, 41, run, 0);
    float same = r.preset.slot[pslot].knobs[knob];
    control_midi(&r, 20, 40, run, 0);
    CHECK(low == p.def.min && same == low && r.preset.slot[pslot].knobs[knob] == p.def.max,
          "a knob set at = 40 only (%g, %g, %g)", (double)low, (double)same, (double)r.preset.slot[pslot].knobs[knob]);

    /* the format: the value kept, also over the curves' range; not on a footswitch, not past 127 */
    c->count = 0;
    preset_control_add(c, &on);
    preset_control_add(c, &cc);
    preset_control_add(c, &follow);
    c->c[2].curve = CC_SLOW;
    struct control bad = on;
    bad.curve = 128;
    preset_control_add(c, &bad);
    bad = on;
    bad.key = CK_A;
    preset_control_add(c, &bad);
    static uint8_t buf[4096];
    static struct preset q;
    int len = wvp_encode(&r.preset, buf, sizeof buf);
    wvp_decode(buf, (unsigned)len, &q);
    CHECK(q.controls.count == 3 && CONTROL_EXACT(&q.controls.c[0]) && q.controls.c[0].curve == 5 &&
          CONTROL_EXACT(&q.controls.c[1]) && q.controls.c[1].curve == 64 && q.controls.c[1].on == 77.0f &&
          q.controls.c[2].when == CW_PRESS && q.controls.c[2].curve == CC_SLOW,
          "decoded: %d links, the values kept, the bad ones dropped", q.controls.count);
    control_set_exact(&q.controls.c[1], -1);
    CHECK(q.controls.c[1].when == CW_PRESS && q.controls.c[1].curve == CC_LINEAR, "back to every value: linear");
    sent(b);
}

/* a footswitch's mode (keymode): FREE plays its links as they are (the CF_ALT ones do nothing); ALTERNATE has two
   functions, the CF_ALT links playing while the key is switched to them (across preset loads), press links only */
static void test_alt(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    int slot = -1;
    for (int i = 0; i < PRESET_SLOTS && slot < 0; i++)
        if (rig_slot_used(&r, i))
            slot = i;
    CHECK(slot >= 0, "a block to switch (%d)", slot);
    struct preset_controls *c = &r.preset.controls;
    c->count = 0;
    memset(c->keymode, 0, sizeof c->keymode);
    memset(r.global.keymode, 0, sizeof r.global.keymode);
    struct control blk = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_BLOCK, .slot = (int8_t)slot };
    struct control tap = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                           .arg = FSF_TAP, .flags = CF_ALT };
    struct control hold = { .key = CK_D, .modes = CM_STOMP, .when = CW_HOLD, .action = CA_FN, .slot = -1,
                            .arg = FSF_TUNER };
    preset_control_add(c, &blk);
    preset_control_add(c, &tap);
    preset_control_add(c, &hold);

    /* FREE (the default): the second function's links do nothing, the switch neither; the long press works */
    CHECK(!control_alternate(&r, CK_D, CM_STOMP) && control_keymode(c, CK_D, CM_STOMP, 0) == -1 &&
          control_keymode(&r.global, CK_D, CM_STOMP, 1) == 0, "D: FREE, from the global table");
    control_alt_flip(&r, CK_D);
    CHECK(!control_alt(&r, CK_D, CM_STOMP) && control_count(&r, CK_D, CM_STOMP, 1, CA_NONE) == 1 &&
          !control_acts(&r, &c->c[1], CM_STOMP, 0) && control_acts(&r, &c->c[2], CM_STOMP, 0),
          "FREE, switched: still its links, the long press too; the CF_ALT one does nothing");
    int on = r.preset.slot[slot].on;
    runs = 0;
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(r.preset.slot[slot].on != on && runs == 0, "FREE: the press switches the block");

    /* ALTERNATE in stomp mode (the preset's own): switched, the second function plays; no long press */
    control_set_keymode(c, CK_D, CM_STOMP, 1);
    CHECK(control_alternate(&r, CK_D, CM_STOMP) && !control_alternate(&r, CK_D, CM_PRESET) &&
          control_keymode(c, CK_D, CM_STOMP, 0) == 1 && control_keymode(c, CK_D, CM_PRESET, 0) == -1 &&
          control_alt(&r, CK_D, CM_STOMP), "ALTERNATE in stomp mode only, switched to its second function");
    on = r.preset.slot[slot].on;
    runs = ran_fn = 0;
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    const struct control *first = control_first(&r, CK_D, CM_STOMP, 0, CA_NONE);
    CHECK(runs == 1 && ran_fn == FSF_TAP && r.preset.slot[slot].on == on && first && first->arg == FSF_TAP &&
          control_state(&r, CK_D, CM_STOMP, 0) == -1, "function 2: the press taps, the block stays");
    CHECK(control_count(&r, CK_D, CM_STOMP, 1, CA_NONE) == 0 && !control_acts(&r, &c->c[2], CM_STOMP, 0) &&
          control_acts(&r, &c->c[1], CM_STOMP, 0) && !control_acts(&r, &c->c[0], CM_STOMP, 0),
          "ALTERNATE: no long press links act");
    control_alt_flip(&r, CK_D);
    runs = 0;
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(runs == 0 && r.preset.slot[slot].on != on && control_state(&r, CK_D, CM_STOMP, 0) >= 0,
          "switched back: function 1, the block again");

    /* momentary links do nothing in ALTERNATE (in either function) */
    struct control mom = { .key = CK_D, .modes = CM_STOMP, .when = CW_MOMENT, .action = CA_BLOCK,
                           .slot = (int8_t)slot };
    preset_control_add(c, &mom);
    rig_set_on(&r, slot, 0);
    CHECK(control_moment(&r, CK_D, CM_STOMP, 1, run, 0) == 0 && !r.preset.slot[slot].on,
          "ALTERNATE: the momentary link does nothing");
    control_set_keymode(c, CK_D, CM_STOMP, 0);
    CHECK(control_moment(&r, CK_D, CM_STOMP, 1, run, 0) == 1 && r.preset.slot[slot].on &&
          control_keymode(c, CK_D, CM_STOMP, 0) == 0, "FREE (the preset's own): the momentary link again");
    control_moment(&r, CK_D, CM_STOMP, 0, run, 0);
    control_set_keymode(c, CK_D, CM_STOMP, 1);

    /* the second function's colour: its own, else the first one's; scene mode's apart; the global table's where the
       preset sets none; its card name while the key plays it */
    c->colour[CK_D] = 5;
    CHECK(control_colour(&r, CK_D, CM_STOMP, 0) == 5 && control_colour(&r, CK_D, CM_STOMP, 1) == 5,
          "no colour for the second function: the first one's");
    c->alt_colour[CK_D] = 2;
    c->alt_scene_colour[CK_D] = 6;
    CHECK(control_colour(&r, CK_D, CM_STOMP, 0) == 5 && control_colour(&r, CK_D, CM_STOMP, 1) == 2 &&
          control_colour(&r, CK_D, CM_PRESET, 1) == 2 && control_colour(&r, CK_D, CM_SCENE, 1) == 6 &&
          control_colour(&r, CK_D, CM_SCENE, 0) == 0, "the second function's own colour, scene mode's apart");
    CHECK(control_colours(c, CM_STOMP, 1) == c->alt_colour &&
          control_colours(c, CM_SCENE, 1) == c->alt_scene_colour && control_colours(c, CM_STOMP, 0) == c->colour,
          "the array of each");
    c->colour[CK_D] = c->alt_colour[CK_D] = 0;
    r.global.colour[CK_D] = 1;
    r.global.alt_colour[CK_D] = 4;
    CHECK(control_colour(&r, CK_D, CM_STOMP, 0) == 1 && control_colour(&r, CK_D, CM_STOMP, 1) == 4,
          "none in the preset: the global table's, per function");
    c->colour[CK_D] = 5;
    CHECK(control_colour(&r, CK_D, CM_STOMP, 1) == 5, "the preset's first colour before the global table's second");
    r.global.colour[CK_D] = r.global.alt_colour[CK_D] = 0;
    c->colour[CK_D] = 0;
    c->alt_colour[CK_D] = 2;
    strcpy(c->label[CK_D], "DRIVE");
    strcpy(c->alt_label[CK_D], "TAP 2");
    CHECK(strcmp(control_label(&r, CK_D, CM_STOMP, 0), "DRIVE") == 0, "the first function's card name");
    CHECK(strcmp(control_label(&r, CK_D, CM_STOMP, 1), "TAP 2") == 0, "the second function's");
    /* the name is the preset's also where the key plays the global links; the global table's only with its links */
    strcpy(r.global.label[CK_D], "ALL");
    CHECK(control_from_global(&r, CK_D, CM_SCENE, 0, 0) && !control_from_global(&r, CK_D, CM_STOMP, 0, 0) &&
          strcmp(control_label(&r, CK_D, CM_SCENE, 0), "DRIVE") == 0, "a scene key's name in the preset");
    r.global.label[CK_D][0] = 0;
    CHECK(control_from_global(&r, CK_D, CM_PRESET, 0, 0) && !control_label(&r, CK_D, CM_PRESET, 0)[0],
          "preset mode: a key that loads its preset keeps the preset's name");
    strcpy(r.global.label[CK_D], "ALL");
    c->label[CK_D][0] = 0;
    CHECK(strcmp(control_label(&r, CK_D, CM_SCENE, 0), "ALL") == 0 && !control_label(&r, CK_D, CM_STOMP, 0)[0],
          "none in the preset: the global table's, for its own links only");
    r.global.label[CK_D][0] = 0;
    strcpy(c->label[CK_D], "DRIVE");

    /* auto off: kept where the second function is decided (the preset's own, else the global table's) */
    r.global.alt_auto[CK_D] = 2;
    c->alt_auto[CK_D] = 0;
    CHECK(control_alt_auto(&r, CK_D, CM_STOMP) == 0, "the preset's own second function: its auto off (never), not the global one");
    c->alt_auto[CK_D] = 4;
    CHECK(control_alt_auto(&r, CK_D, CM_STOMP) == 30 && control_alt_auto(&r, CK_D, CM_PRESET) == 0,
          "... 30 s in stomp mode; a key FREE in another mode has none");
    control_set_keymode(&r.global, CK_C, CM_STOMP, 1);
    r.global.alt_auto[CK_C] = 5;
    c->alt_auto[CK_C] = 1;
    CHECK(control_alt_auto(&r, CK_C, CM_STOMP) == 60, "following every preset: the global table's auto off (60 s)");
    r.global.alt_auto[CK_C] = 1;
    CHECK(control_alt_auto(&r, CK_C, CM_STOMP) == 5 && control_alt_auto_index(5) == 1 && control_alt_auto_index(60) == 5 &&
          control_alt_auto_index(7) == 0, "5 s; the intervals' indexes (an odd value: never)");
    /* when it is due: playing its second function, idle for the interval; never while on the first, FREE or Off */
    c->alt_auto[CK_D] = 3;                                      /* 15 s */
    CHECK(control_alt(&r, CK_D, CM_STOMP) == 0, "D is on its first function here");
    CHECK(!control_alt_auto_due(&r, CK_D, CM_STOMP, 60000), "on the first function: never due");
    control_alt_flip(&r, CK_D);
    CHECK(control_alt(&r, CK_D, CM_STOMP) && !control_alt_auto_due(&r, CK_D, CM_STOMP, 0) &&
          !control_alt_auto_due(&r, CK_D, CM_STOMP, 14999), "on the second function: not due before 15 s");
    CHECK(control_alt_auto_due(&r, CK_D, CM_STOMP, 15000) && control_alt_auto_due(&r, CK_D, CM_STOMP, 600000),
          "... due from 15 s on");
    CHECK(!control_alt_auto_due(&r, CK_D, CM_PRESET, 600000), "in a mode where the key is FREE: never");
    c->alt_auto[CK_D] = 0;
    CHECK(!control_alt_auto_due(&r, CK_D, CM_STOMP, 600000), "Off: never due");
    c->alt_auto[CK_D] = 1;
    CHECK(!control_alt_auto_due(&r, CK_D, CM_STOMP, 4999) && control_alt_auto_due(&r, CK_D, CM_STOMP, 5000),
          "5 s: due at 5000 ms");
    c->alt_auto[CK_D] = 5;
    CHECK(!control_alt_auto_due(&r, CK_D, CM_STOMP, 59999) && control_alt_auto_due(&r, CK_D, CM_STOMP, 60000),
          "60 s: due at 60000 ms");
    control_alt_flip(&r, CK_D);
    CHECK(!control_alt_auto_due(&r, CK_D, CM_STOMP, 600000), "back on the first function: not due again");
    control_set_keymode(&r.global, CK_C, CM_STOMP, 0);
    r.global.alt_auto[CK_C] = c->alt_auto[CK_C] = 0;
    r.global.alt_auto[CK_D] = 0;
    c->alt_auto[CK_D] = 0;

    /* stored and read back: when + 0x80, the modes after the labels, the scene mode colours after them, then the
       second functions' colours and names */
    static uint8_t buf[WVP_MAX];
    static struct preset_controls back;
    c->keymode[CK_A] = (uint8_t)(KM_SET(CM_PRESET));
    c->scene_colour[CK_B] = 3;
    c->colour[CK_B] = 5;
    int n = wvp_encode_controls(c, buf, sizeof buf);
    CHECK(n > 0 && wvp_decode_controls(buf, (unsigned)n, &back) == 0 && back.count == c->count &&
          back.c[1].flags == CF_ALT && back.c[1].when == CW_PRESS && back.c[0].flags == 0 &&
          back.c[2].when == CW_HOLD && memcmp(back.keymode, c->keymode, sizeof c->keymode) == 0 &&
          back.scene_colour[CK_B] == 3 && back.colour[CK_B] == 5,
          "encoded and decoded: the second function's links, the keys' modes and both colours kept");
    CHECK(back.alt_colour[CK_D] == 2 && back.alt_scene_colour[CK_D] == 6 &&
          strcmp(back.alt_label[CK_D], "TAP 2") == 0 && strcmp(back.label[CK_D], "DRIVE") == 0 &&
          back.alt_label[CK_A][0] == 0 && back.alt_colour[CK_A] == 0,
          "... and the second function's colours and name");
    c->alt_auto[CK_D] = 3;                                      /* auto off: 15 s, kept after the names */
    c->alt_auto[CK_A] = ALT_AUTO_COUNT + 2;                     /* (out of range: never) */
    int na = wvp_encode_controls(c, buf, sizeof buf);
    CHECK(na == n && wvp_decode_controls(buf, (unsigned)na, &back) == 0 && back.alt_auto[CK_D] == 3 &&
          back.alt_auto[CK_A] == 0,
          "the keys' auto off stored after the names and read back (an index out of range reads as never)");
    c->alt_auto[CK_D] = c->alt_auto[CK_A] = 0;
    n = wvp_encode_controls(c, buf, sizeof buf);
    unsigned full = (unsigned)(buf[1] | buf[2] << 8);
    unsigned autos = CK_KEYS;                                   /* a byte per key */
    unsigned second = 3 * CK_KEYS + (unsigned)strlen("TAP 2") + autos;   /* two colours and a name's length per key, the name */
    unsigned len = full - autos;                                /* firmware from before the auto off */
    buf[1] = (uint8_t)len;
    buf[2] = (uint8_t)(len >> 8);
    back.alt_auto[CK_D] = 9;
    CHECK(wvp_decode_controls(buf, (unsigned)n - autos, &back) == 0 && back.alt_auto[CK_D] == 0 &&
          strcmp(back.alt_label[CK_D], "TAP 2") == 0, "a table without the auto off: never, the rest kept");
    len = full - second;                                        /* firmware from before the second function's */
    buf[1] = (uint8_t)len;
    buf[2] = (uint8_t)(len >> 8);
    CHECK(wvp_decode_controls(buf, (unsigned)n - second, &back) == 0 && back.alt_colour[CK_D] == 0 &&
          back.alt_scene_colour[CK_D] == 0 && back.alt_label[CK_D][0] == 0 && back.scene_colour[CK_B] == 3 &&
          strcmp(back.label[CK_D], "DRIVE") == 0,
          "a table without the second function's colours and names: none, the rest kept");
    len = full - second - CK_KEYS;                              /* firmware from before scene colours */
    buf[1] = (uint8_t)len;
    buf[2] = (uint8_t)(len >> 8);
    CHECK(wvp_decode_controls(buf, (unsigned)n - second - CK_KEYS, &back) == 0 && back.scene_colour[CK_B] == 0 &&
          back.colour[CK_B] == 5 && memcmp(back.keymode, c->keymode, sizeof c->keymode) == 0,
          "a table without the scene mode colours: automatic, the rest kept");
    len = full - second - 2 * CK_KEYS;                          /* as firmware from before the modes wrote it */
    buf[1] = (uint8_t)len;
    buf[2] = (uint8_t)(len >> 8);
    CHECK(wvp_decode_controls(buf, (unsigned)n - second - 2 * CK_KEYS, &back) == 0 && back.keymode[CK_D] == 0 &&
          back.count == c->count, "a table without the modes: every key FREE");
    c->keymode[CK_A] = 0;
    c->scene_colour[CK_B] = 0;
    c->colour[CK_B] = 0;
    c->alt_colour[CK_D] = c->alt_scene_colour[CK_D] = 0;
    c->label[CK_D][0] = c->alt_label[CK_D][0] = 0;

    /* the switch (held ALT_HOLD_MS) goes only to a function that has links */
    CHECK(!control_alt(&r, CK_D, CM_STOMP) && control_alt_ready(&r, CK_D, CM_STOMP), "function 2 has TAP: the key switches");
    control_alt_flip(&r, CK_D);
    CHECK(control_alt_ready(&r, CK_D, CM_STOMP), "... and back to function 1 (the block)");
    control_alt_flip(&r, CK_D);
    CHECK(!control_alt_ready(&r, CK_A, CM_STOMP), "a FREE key never switches");
    preset_control_remove(c, 1);
    CHECK(!control_alt_ready(&r, CK_D, CM_STOMP), "function 2 empty: the key does not switch to it");

    /* ALTERNATE with an empty second function, switched all the same (its links were another preset's): the key
       does nothing, and switches back */
    control_alt_flip(&r, CK_D);
    CHECK(control_alt_ready(&r, CK_D, CM_STOMP), "on an empty function 2: back to function 1");
    on = r.preset.slot[slot].on;
    runs = 0;
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(control_alt(&r, CK_D, CM_STOMP) && runs == 0 && r.preset.slot[slot].on == on,
          "ALTERNATE, function 2 empty: the press does nothing");

    /* the global table's mode and second function, the switch kept across a preset load */
    struct control gtap = tap;
    preset_control_add(&r.global, &gtap);
    control_set_keymode(&r.global, CK_D, CM_STOMP, 1);
    rig_load(&r, 1);
    r.preset.controls.count = 0;
    memset(r.preset.controls.keymode, 0, sizeof r.preset.controls.keymode);
    runs = ran_fn = 0;
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(control_alternate(&r, CK_D, CM_STOMP) && control_alt(&r, CK_D, CM_STOMP) && runs == 1 &&
          ran_fn == FSF_TAP && control_edit_alternate(&r, &r.preset.controls, CK_D, CM_STOMP),
          "global ALTERNATE, after a preset load: still TAP");
    struct control none = { .key = CK_D, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_NOTHING, .slot = -1,
                            .flags = CF_ALT };
    preset_control_add(&r.preset.controls, &none);
    runs = 0;
    control_press(&r, CK_D, CM_STOMP, 0, run, 0);
    CHECK(control_alt(&r, CK_D, CM_STOMP) && runs == 0 && control_first(&r, CK_D, CM_STOMP, 0, CA_NONE) == 0,
          "a preset's NOTHING keeps the global second function out");
    r.preset.controls.count = 0;
    control_set_keymode(&r.preset.controls, CK_D, CM_STOMP, 0);
    CHECK(!control_alternate(&r, CK_D, CM_STOMP) && !control_alt(&r, CK_D, CM_STOMP) &&
          !control_edit_alternate(&r, &r.preset.controls, CK_D, CM_STOMP) &&
          control_edit_alternate(&r, &r.global, CK_D, CM_STOMP), "a preset FREE where the global table is ALTERNATE");
    r.global.count--;
    memset(r.global.keymode, 0, sizeof r.global.keymode);
    r.alt_keys = 0;
}

/* a link added to a group that runs from the global table joins its links (control_own_group): an ADSR trigger
   learned on key A in scene mode leaves A recalling scene 1 */
static void test_own_group(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;
    r.preset.mods.m[0].type = MOD_ADSR;
    int before = c->count;
    CHECK(control_from_global(&r, CK_A, CM_SCENE, 0, 0), "01A: key A's scene comes from the global table");
    CHECK(control_own_group(&r, CK_A, CM_SCENE, 0, 0) == 0 && c->count == before + 1 &&
          c->c[before].action == CA_SCENE && c->c[before].arg == 0 && c->c[before].modes == CM_SCENE &&
          !control_from_global(&r, CK_A, CM_SCENE, 0, 0), "the group copied into the preset, scene mode only");
    struct control trig = { .key = CK_A, .modes = CM_SCENE, .when = CW_MOMENT, .action = CA_MOD, .slot = -1 };
    preset_control_add(c, &trig);
    rig_scene(&r, 1);
    runs = 0;
    ran_scene = -1;
    CHECK(control_press(&r, CK_A, CM_SCENE, 0, run, 0) == 1 && runs == 1 && ran_scene == 0,
          "with the trigger: A still recalls scene 1");
    CHECK(control_moment(&r, CK_A, CM_SCENE, 1, run, 0) == 1 && control_gates(&r, CK_A, CM_SCENE),
          "... and holds the ADSR's gate");
    control_moment(&r, CK_A, CM_SCENE, 0, run, 0);
    CHECK(control_own_group(&r, CK_A, CM_SCENE, 0, 0) == 0 && c->count == before + 2, "the preset's own group: nothing copied");

    /* every mode's keys (the toe switch): the global link in every mode */
    before = c->count;
    CHECK(control_from_global(&r, CK_TOE, CM_ALL, 0, 0) && control_own_group(&r, CK_TOE, CM_ALL, 0, 0) == 0 &&
          c->count == before + 1 && c->c[before].modes == CM_ALL && c->c[before].arg == FSF_EXP_AB,
          "the toe switch's EXP A/B copied for every mode");

    /* no room for the group and the link to come: nothing copied */
    struct control fill = { .key = CK_AGAIN, .modes = CM_PRESET, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                            .arg = FSF_TAP };
    while (c->count < CONTROL_MAX - 1)
        preset_control_add(c, &fill);
    CHECK(control_from_global(&r, CK_B, CM_SCENE, 0, 0) && control_own_group(&r, CK_B, CM_SCENE, 0, 0) == -1 &&
          c->count == CONTROL_MAX - 1, "a full table: refused");
}

/* which links may be momentary (control_moment_ok) and what a momentary link does (control_holds) */
static void test_moment_ok(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls, *g = &r.global;
    memset(c->keymode, 0, sizeof c->keymode);
    memset(g->keymode, 0, sizeof g->keymode);
    struct control l = { .key = CK_B, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                         .arg = FSF_TAP };
    CHECK(control_moment_ok(&r, c, &l), "a FREE footswitch's press link may be momentary");
    l.when = CW_MOMENT;
    CHECK(control_moment_ok(&r, c, &l), "... and back (a momentary one is a press link too)");
    l.when = CW_HOLD;
    CHECK(!control_moment_ok(&r, c, &l), "a long press link may not");
    l.when = CW_PRESS;
    static const int yes[] = { CK_COMBO, CK_COMBO + 3, CK_AGAIN, CK_EXT1, CK_EXT2, CK_BANK_UP };
    static const int no[] = { CK_TOE, CK_EXP1A, CK_EXP1B, CK_EXP2, CK_MOD1, CK_MIDI + 20 };
    int ok = 1;
    for (unsigned i = 0; i < sizeof yes / sizeof yes[0]; i++) {
        l.key = (uint8_t)yes[i];
        ok &= control_moment_ok(&r, c, &l);
    }
    CHECK(ok, "a pair, the preset's key, the external footswitches, BANK +: yes");
    ok = 1;
    for (unsigned i = 0; i < sizeof no / sizeof no[0]; i++) {
        l.key = (uint8_t)no[i];
        ok &= !control_moment_ok(&r, c, &l);
    }
    CHECK(ok, "the toe switch, the pedals, a modulator, a MIDI CC: no");

    l.key = CK_B;
    l.flags = CF_ALT;
    CHECK(!control_moment_ok(&r, c, &l), "a second function's link: no");
    l.flags = 0;
    control_set_keymode(c, CK_B, CM_STOMP, 1);
    CHECK(!control_moment_ok(&r, c, &l), "an ALTERNATE key's first function: no");
    l.modes = CM_STOMP | CM_SCENE;
    CHECK(control_moment_ok(&r, c, &l), "... unless the link is also in a mode where the key is FREE");
    l.modes = CM_STOMP;
    control_set_keymode(c, CK_B, CM_STOMP, -1);
    control_set_keymode(g, CK_B, CM_STOMP, 1);
    CHECK(!control_moment_ok(&r, c, &l) && control_moment_ok(&r, c, &l) == control_moment_ok(&r, g, &l),
          "ALTERNATE in the global table, the preset as every preset: no (either table)");
    control_set_keymode(c, CK_B, CM_STOMP, 0);
    CHECK(control_moment_ok(&r, c, &l) && !control_moment_ok(&r, g, &l), "the preset FREE: yes there, not globally");
    memset(c->keymode, 0, sizeof c->keymode);
    memset(g->keymode, 0, sizeof g->keymode);

    struct control h = { .key = CK_A, .modes = CM_STOMP, .when = CW_MOMENT, .slot = 0 };
    static const int holds[] = { CA_BLOCK, CA_PARAM, CA_MOD };
    static const int once[] = { CA_FN, CA_SCENE, CA_NOTHING, CA_NONE };
    ok = 1;
    for (unsigned i = 0; i < sizeof holds / sizeof holds[0]; i++) {
        h.action = (uint8_t)holds[i];
        ok &= control_holds(&h);
    }
    h.action = CA_MIDI;
    h.flags = 0;
    ok &= control_holds(&h);
    CHECK(ok, "a block, a parameter, a MIDI CC out, a modulator's gate: held while down");
    ok = 1;
    for (unsigned i = 0; i < sizeof once / sizeof once[0]; i++) {
        h.action = (uint8_t)once[i];
        ok &= !control_holds(&h);
    }
    h.action = CA_MIDI;
    h.flags = CF_PC;
    ok &= !control_holds(&h);
    CHECK(ok, "a function, a scene, a program change: once, on the way down");
}

/* a group's source (control_source, control_set_source): the global table, the preset, nothing; turning back
   loses no link */
static void test_source(void)
{
    static struct rig r;
    static struct control kept[CONTROL_MAX];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls;
    int nkept = 0, before = c->count;
    CHECK(control_source(&r, CK_A, CM_PRESET, 0, 0) == CS_GLOBAL && control_source(&r, CK_A, CM_PRESET, 1, 0) == CS_GLOBAL,
          "01A: preset mode's A from the global table, press and long press");
    CHECK(control_source(&r, CK_A, CM_STOMP, 0, 0) == CS_PRESET, "... stomp mode's A the preset's");

    CHECK(control_set_source(&r, CK_A, CM_PRESET, 0, 0, CS_PRESET, kept, &nkept) == 0 && c->count == before + 1 &&
          c->c[before].action == CA_FN && c->c[before].arg == FSF_PRESET_A && c->c[before].modes == CM_PRESET &&
          control_source(&r, CK_A, CM_PRESET, 0, 0) == CS_PRESET && control_source(&r, CK_A, CM_PRESET, 1, 0) == CS_GLOBAL,
          "to the preset: the global press link copied, the long press still global");

    /* a link of two modes beside it, then nothing: both kept aside, the other mode keeps its link */
    struct control tap = { .key = CK_A, .modes = CM_PRESET | CM_SCENE, .when = CW_MOMENT, .action = CA_FN, .slot = -1,
                           .arg = FSF_TAP };
    preset_control_add(c, &tap);
    CHECK(control_set_source(&r, CK_A, CM_PRESET, 0, 0, CS_NOTHING, kept, &nkept) == 0 && nkept == 2 &&
          kept[0].arg == FSF_PRESET_A && kept[1].arg == FSF_TAP && kept[1].modes == CM_PRESET &&
          c->count == before + 2 && c->c[before].arg == FSF_TAP && c->c[before].modes == CM_SCENE &&
          c->c[before + 1].action == CA_NOTHING && c->c[before + 1].when == CW_PRESS &&
          control_source(&r, CK_A, CM_PRESET, 0, 0) == CS_NOTHING, "to nothing: its links kept aside, one NOTHING link");
    runs = 0;
    control_press(&r, CK_A, CM_PRESET, 0, run, 0);
    CHECK(runs == 0, "... and the key does nothing");
    CHECK(control_set_source(&r, CK_A, CM_PRESET, 0, 0, CS_PRESET, kept, &nkept) == 0 && nkept == 0 &&
          c->count == before + 3 && c->c[before + 1].arg == FSF_PRESET_A && c->c[before + 2].arg == FSF_TAP &&
          c->c[before + 2].when == CW_MOMENT && control_source(&r, CK_A, CM_PRESET, 0, 0) == CS_PRESET,
          "back to the preset: the kept links, not the global ones");
    CHECK(control_set_source(&r, CK_A, CM_PRESET, 0, 0, CS_GLOBAL, kept, &nkept) == 0 && nkept == 2 &&
          c->count == before + 1 && control_from_global(&r, CK_A, CM_PRESET, 0, 0), "to the global table: kept aside again");
    nkept = 0;

    /* the long press group on its own */
    CHECK(control_set_source(&r, CK_A, CM_PRESET, 1, 0, CS_NOTHING, kept, &nkept) == 0 && nkept == 0 &&
          c->c[c->count - 1].action == CA_NOTHING && c->c[c->count - 1].when == CW_HOLD &&
          control_source(&r, CK_A, CM_PRESET, 1, 0) == CS_NOTHING && control_source(&r, CK_A, CM_PRESET, 0, 0) == CS_GLOBAL,
          "the long press group to nothing: the press group stays global");
    CHECK(control_set_source(&r, CK_A, CM_PRESET, 1, 0, CS_GLOBAL, kept, &nkept) == 0 && c->count == before + 1,
          "... and back");

    /* nothing to make a group the preset's with: B+C has no global link */
    CHECK(control_source(&r, CK_COMBO + 1, CM_PRESET, 0, 0) == CS_GLOBAL &&
          control_set_source(&r, CK_COMBO + 1, CM_PRESET, 0, 0, CS_PRESET, kept, &nkept) == 1 && c->count == before + 1,
          "no global links and none kept: not the preset's");

    /* the last link of a group removed by the player stays removed: a NOTHING link keeps the global ones out */
    control_set_source(&r, CK_C, CM_PRESET, 0, 0, CS_PRESET, kept, &nkept);
    preset_control_remove(c, c->count - 1);
    CHECK(control_from_global(&r, CK_C, CM_PRESET, 0, 0) && control_keep_out(&r, CK_C, CM_PRESET, 0, 0) == 1 &&
          control_source(&r, CK_C, CM_PRESET, 0, 0) == CS_NOTHING && control_keep_out(&r, CK_C, CM_PRESET, 0, 0) == 0,
          "the group's last link removed: NOTHING, once");
    CHECK(control_keep_out(&r, CK_COMBO + 1, CM_PRESET, 0, 0) == 0 && control_source(&r, CK_COMBO + 1, CM_PRESET, 0, 0) == CS_GLOBAL,
          "no global links for the group: nothing to keep out");

    /* a full table: refused, nothing changed */
    struct control fill = { .key = CK_AGAIN, .modes = CM_PRESET, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                            .arg = FSF_TAP };
    while (c->count < CONTROL_MAX)
        preset_control_add(c, &fill);
    CHECK(control_set_source(&r, CK_B, CM_PRESET, 0, 0, CS_PRESET, kept, &nkept) == -1 &&
          control_set_source(&r, CK_B, CM_PRESET, 0, 0, CS_NOTHING, kept, &nkept) == -1 && c->count == CONTROL_MAX &&
          control_source(&r, CK_B, CM_PRESET, 0, 0) == CS_GLOBAL, "a full table: refused");
}

/* a group's links in a table of one's choice (control_group_links), and why a link does nothing
   (control_link_problem) */
static void test_group_links(void)
{
    static struct rig r;
    const struct control *out[CONTROL_MAX];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls, *g = &r.global;
    int n = control_group_links(&r, g, CK_A, CM_PRESET, 0, 0, 0, out, CONTROL_MAX);
    CHECK(n >= 1 && out[0]->action == CA_FN && out[0]->arg == FSF_PRESET_A &&
          control_group_links(&r, c, CK_A, CM_PRESET, 0, 0, 0, out, CONTROL_MAX) == 0,
          "01A preset mode A: preset A in the global table, nothing in the preset's");
    CHECK(control_set_source(&r, CK_A, CM_PRESET, 0, 0, CS_NOTHING, 0, 0) == 0 &&
          control_group_links(&r, c, CK_A, CM_PRESET, 0, 0, 0, out, CONTROL_MAX) == 1 && out[0]->action == CA_NOTHING &&
          control_group_links(&r, g, CK_A, CM_PRESET, 0, 0, 0, out, CONTROL_MAX) == n && out[0]->arg == FSF_PRESET_A,
          "nothing in the preset: its NOTHING link; the global one still there (elsewhere)");
    CHECK(control_group_links(&r, c, CK_A, CM_PRESET, 1, 0, 0, out, CONTROL_MAX) == 0, "... the long press group apart");
    n = control_group_links(&r, g, CK_TOE, CM_ALL, 0, 0, 0, out, CONTROL_MAX);
    CHECK(n >= 1 && out[0]->arg == FSF_EXP_AB, "the toe switch, every mode: EXP A/B");

    /* the press group with its momentary links, without the long press and the second function's */
    int press = 0, moment = 0;
    for (int i = 0; i < c->count; i++)
        if (c->c[i].key == CK_B && (c->c[i].modes & CM_STOMP) && !(c->c[i].flags & CF_ALT)) {
            press += c->c[i].when != CW_HOLD;
            moment += c->c[i].when == CW_MOMENT;
        }
    struct control down = { .key = CK_B, .modes = CM_STOMP, .when = CW_MOMENT, .action = CA_FN, .slot = -1,
                            .arg = FSF_TAP };
    struct control held = { .key = CK_B, .modes = CM_STOMP, .when = CW_HOLD, .action = CA_FN, .slot = -1,
                            .arg = FSF_TUNER };
    struct control second = { .key = CK_B, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                              .arg = FSF_LOOPER, .flags = CF_ALT };
    preset_control_add(c, &down);
    preset_control_add(c, &held);
    preset_control_add(c, &second);
    n = control_group_links(&r, c, CK_B, CM_STOMP, 0, 0, 0, out, CONTROL_MAX);
    CHECK(n == press + 1 && out[n - 1]->when == CW_MOMENT && out[n - 1]->arg == FSF_TAP,
          "FREE B: the press group, the while held link last (%d of %d)", n, press + 1);
    CHECK(control_group_links(&r, c, CK_B, CM_STOMP, 1, 0, 0, out, CONTROL_MAX) >= 1 && control_group_links(&r, c,
          CK_B, CM_STOMP, 0, 1, 0, out, CONTROL_MAX) == 0, "FREE B: a long press; no second function");
    control_set_keymode(c, CK_B, CM_STOMP, 1);
    n = control_group_links(&r, c, CK_B, CM_STOMP, 0, 1, 0, out, CONTROL_MAX);
    CHECK(n == 1 && out[0]->arg == FSF_LOOPER && control_group_links(&r, c, CK_B, CM_STOMP, 1, 0, 0, out, 0) == 0 &&
          control_group_links(&r, c, CK_B, CM_STOMP, 0, 0, 0, out, CONTROL_MAX) == press - moment,
          "ALTERNATE B: the second function's press link; no long press; the first one's press links only");
    CHECK(control_group_links(&r, c, CK_B, CM_STOMP, 0, 0, 0, out, 1) == press - moment, "max: the count all the same");

    /* the key's mode as played (the preset sets FREE) or as the global table has it (ALTERNATE) */
    struct control g2 = { .key = CK_C, .modes = CM_SCENE, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                          .arg = FSF_TUNER, .flags = CF_ALT };
    preset_control_add(g, &g2);
    control_set_keymode(g, CK_C, CM_SCENE, 1);
    control_set_keymode(c, CK_C, CM_SCENE, 0);
    CHECK(control_group_links(&r, g, CK_C, CM_SCENE, 0, 1, 1, out, CONTROL_MAX) == 1 && out[0]->arg == FSF_TUNER &&
          control_group_links(&r, g, CK_C, CM_SCENE, 0, 1, 0, out, CONTROL_MAX) == 0,
          "global: the global table's mode; else the preset's");

    /* what is wrong with a link */
    int used = -1, empty = -1;
    for (int s = 0; s < PRESET_SLOTS; s++) {
        if (rig_slot_used(&r, s) && used < 0)
            used = s;
        if (!rig_slot_used(&r, s) && empty < 0)
            empty = s;
    }
    struct control blk = { .key = CK_A, .modes = CM_STOMP, .action = CA_BLOCK, .slot = (int8_t)used };
    CHECK(used >= 0 && control_link_problem(&r, &blk) == CP_NONE, "a block in the chain: fine");
    int16_t index = r.preset.slot[used].index;
    r.preset.slot[used].index = CATALOG_MISSING;
    CHECK(control_link_problem(&r, &blk) == CP_NOT_INSTALLED, "its effect not installed");
    r.preset.slot[used].index = index;
    blk.slot = (int8_t)empty;
    CHECK(empty >= 0 && control_link_problem(&r, &blk) == CP_NO_BLOCK, "an empty slot: no block");
    struct rig_param p;
    int ps = -1, k = some_param(&r, &ps, &p);
    struct control prm = { .key = CK_A, .modes = CM_STOMP, .action = CA_PARAM, .slot = (int8_t)ps };
    CHECK(k >= 0 && control_set_param(&r, &prm, k) == 0 && control_link_problem(&r, &prm) == CP_NONE,
          "a parameter link: fine");
    prm.arg = 200;
    CHECK(control_link_problem(&r, &prm) == CP_NO_PARAM, "a parameter the block has not");
    prm.slot = (int8_t)empty;
    CHECK(control_link_problem(&r, &prm) == CP_NO_BLOCK, "a parameter of an empty slot: no block");
    struct control mod = { .key = CK_A, .modes = CM_STOMP, .when = CW_MOMENT, .action = CA_MOD, .slot = -1, .arg = 1 };
    r.preset.mods.m[1].type = MOD_LFO;
    CHECK(control_link_problem(&r, &mod) == CP_NOT_ADSR, "a trigger of an LFO: does nothing");
    r.preset.mods.m[1].type = MOD_ADSR;
    CHECK(control_link_problem(&r, &mod) == CP_NONE, "... of an ADSR: fine");
    mod.arg = MOD_COUNT;
    CHECK(control_link_problem(&r, &mod) == CP_NOT_ADSR, "... of no modulator");
    struct control fn = { .key = CK_A, .modes = CM_STOMP, .action = CA_FN, .slot = -1, .arg = FSF_TAP };
    struct control none = { .key = CK_A, .modes = CM_STOMP, .action = CA_NOTHING, .slot = -1 };
    CHECK(control_link_problem(&r, &fn) == CP_NONE && control_link_problem(&r, &none) == CP_NONE,
          "a function, chosen silence: fine");
}

/* a scene mode colour as the table's only change is saved with the preset */
static void test_scene_colour(void)
{
    static struct rig r;
    static struct preset q;
    static uint8_t buf[WVP_MAX];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    r.preset.controls.scene_colour[CK_A] = 3;
    int n = wvp_encode(&r.preset, buf, sizeof buf);
    CHECK(n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && q.controls.scene_colour[CK_A] == 3 &&
          q.controls.count == r.preset.controls.count, "scene colour kept (%d)", q.controls.scene_colour[CK_A]);
}

/* ... and so is a second function's colour, or its card name */
static void test_alt_colour(void)
{
    static struct rig r;
    static struct preset q;
    static uint8_t buf[WVP_MAX];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    r.preset.controls.alt_colour[CK_C] = 4;
    int n = wvp_encode(&r.preset, buf, sizeof buf);
    CHECK(n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && q.controls.alt_colour[CK_C] == 4 &&
          q.controls.count == r.preset.controls.count, "second function's colour kept (%d)",
          q.controls.alt_colour[CK_C]);
    r.preset.controls.alt_colour[CK_C] = 0;
    strcpy(r.preset.controls.alt_label[CK_C], "LEAD");
    n = wvp_encode(&r.preset, buf, sizeof buf);
    CHECK(n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && strcmp(q.controls.alt_label[CK_C], "LEAD") == 0,
          "second function's card name kept");

    /* the largest table's chunk is WVP_CONTROLS_MAX bytes (the buffer the global table is stored from) */
    static struct preset_controls c;
    static uint8_t chunk[WVP_CONTROLS_MAX];
    memset(&c, 0, sizeof c);
    c.count = CONTROL_MAX;
    for (int i = 0; i < CONTROL_MAX; i++)
        c.c[i] = (struct control){ .key = CK_A, .modes = CM_STOMP, .action = CA_MIDI, .arg = (uint8_t)i };
    for (int k = 0; k < CK_KEYS; k++) {
        memset(c.label[k], 'L', CONTROL_LABEL);
        memset(c.alt_label[k], 'M', CONTROL_LABEL);
    }
    n = wvp_encode_controls(&c, chunk, sizeof chunk);
    CHECK(n == WVP_CONTROLS_MAX && wvp_encode_controls(&c, chunk, sizeof chunk - 1) < 0,
          "48 MIDI links and every card name full: %d bytes, WVP_CONTROLS_MAX %d", n, WVP_CONTROLS_MAX);
}

/* the global table: where a preset has no links, its links run; stored and read back */
static void test_global(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    uint8_t b[64];
    sent(b);
    CHECK(r.global.count >= 20 && control_from_global(&r, CK_A, CM_PRESET, 0, 0), "power-up: the factory global table");

    /* preset mode BANK+ = TAP in the global table; a preset link of its own wins; NOTHING keeps it empty */
    struct preset_controls *g = &r.global;
    for (int i = g->count - 1; i >= 0; i--)
        if (g->c[i].key == CK_BANK_UP && (g->c[i].modes & CM_PRESET) && g->c[i].when == CW_PRESS)
            preset_control_remove(g, i);
    struct control tap = { .key = CK_BANK_UP, .modes = CM_PRESET, .when = CW_PRESS, .action = CA_FN, .arg = FSF_TAP };
    preset_control_add(g, &tap);
    runs = ran_fn = 0;
    control_press(&r, CK_BANK_UP, CM_PRESET, 0, run, 0);
    CHECK(runs == 1 && ran_fn == FSF_TAP, "global BANK+ = tap, in a preset without a link there");
    struct control own = tap;
    own.arg = FSF_TUNER;
    preset_control_add(&r.preset.controls, &own);
    runs = ran_fn = 0;
    control_press(&r, CK_BANK_UP, CM_PRESET, 0, run, 0);
    CHECK(runs == 1 && ran_fn == FSF_TUNER && !control_from_global(&r, CK_BANK_UP, CM_PRESET, 0, 0),
          "the preset's own link wins (tuner)");
    r.preset.controls.c[r.preset.controls.count - 1].action = CA_NOTHING;
    runs = 0;
    CHECK(control_press(&r, CK_BANK_UP, CM_PRESET, 0, run, 0) == 0 && runs == 0 &&
          control_first(&r, CK_BANK_UP, CM_PRESET, 0, CA_NONE) == 0, "NOTHING: neither the preset nor the global");
    CHECK(control_first(&r, CK_BANK_UP, CM_PRESET, 1, CA_FN) != 0, "the long press group still the global one");

    /* a global MIDI out CC on stomp C held down, its state kept across preset loads; a global MIDI key */
    struct control cc = { .key = CK_C, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_MIDI, .slot = 1, .arg = 30,
                          .off = 0, .on = 127 };
    struct control key = { .key = CK_MIDI + 40, .modes = CM_ALL, .when = CW_PRESS, .action = CA_SCENE, .arg = 2 };
    preset_control_add(g, &cc);
    preset_control_add(g, &key);
    r.preset.controls.count = 0;            /* nothing of the preset's own */
    control_press(&r, CK_C, CM_STOMP, 0, run, 0);
    int n = sent(b);
    CHECK(n == 3 && b[0] == 0xB1 && b[1] == 30 && b[2] == 127 && control_state(&r, CK_C, CM_STOMP, 0) == 1,
          "global MIDI out: CC 30 127 on channel 2, the key on");
    rig_load(&r, 1);
    r.preset.controls.count = 0;
    CHECK(control_state(&r, CK_C, CM_STOMP, 0) == 1, "after a preset load the global CC's state is kept");
    runs = ran_scene = 0;
    CHECK(control_midi(&r, 40, 127, run, 0) == 1 && runs == 1 && ran_scene == 2, "global MIDI key: CC 40 = scene 3");

    /* stored (block and parameter links left out) and read back */
    struct control blk = { .key = CK_D, .modes = CM_STOMP, .action = CA_BLOCK, .slot = 0 };
    preset_control_add(g, &blk);
    strcpy(g->label[CK_C], "LOOP");
    CHECK(presets_store_global_controls(g) == 0, "global table stored");
    static struct preset_controls back;
    presets_global_controls(&back);
    CHECK(back.count == g->count - 1 && strcmp(back.label[CK_C], "LOOP") == 0 &&
          find(&back, CK_D, CM_STOMP, CW_PRESS, CA_BLOCK, -2, -1) < 0 &&
          find(&back, CK_C, CM_STOMP, CW_PRESS, CA_MIDI, 1, 30) >= 0, "read back: %d links, the block link left out",
          back.count);
    static struct rig r2;
    memset(&r2, 0, sizeof r2);
    rig_init(&r2, RIG_AVOID_NONE);
    CHECK(r2.global.count == back.count && find(&r2.global, CK_C, CM_STOMP, CW_PRESS, CA_MIDI, 1, 30) >= 0,
          "power-up: the stored table");

    preset_controls_factory(&back);        /* the other tests start from the factory table */
    CHECK(presets_store_global_controls(&back) == 0, "factory table stored back");
    sent(b);
}

/* the global table: C+D's looper (factory, every mode) removed everywhere, also after being split to be edited in
   one mode; the pair then does nothing in a preset without links of its own, and stays so after a restart */
static void test_global_remove(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *g = &r.global;
    const int cd = CK_COMBO + 2;
    int modes = 0, n0 = g->count, orig = 0, i;
    for (i = 0; i < g->count; i++)
        if (g->c[i].key == cd && g->c[i].action == CA_FN && g->c[i].arg == FSF_LOOPER) {
            modes |= g->c[i].modes;
            orig++;
        }
    CHECK(modes == CM_ALL, "factory: C+D = looper in every mode (%#x)", modes);

    /* opened in preset mode: the pedal's links screen splits it (that mode's own copy) */
    for (i = 0; i < g->count && !(g->c[i].key == cd && g->c[i].action == CA_FN); i++)
        ;
    struct control copy = g->c[i];
    copy.modes = CM_PRESET;
    g->c[i].modes &= (uint8_t)~CM_PRESET;
    preset_control_add(g, &copy);
    int removed = preset_control_remove_alike(g, g->count - 1);
    int left = 0;
    for (i = 0; i < g->count; i++)
        left += g->c[i].key == cd;
    CHECK(removed == CM_ALL && left == 0 && g->count == n0 - orig,
          "removed: modes %#x, %d C+D links left, %d -> %d links", removed, left, n0, g->count);
    CHECK(preset_control_remove_alike(g, g->count) == 0, "out of range: nothing");

    r.preset.controls.count = 0;
    for (int mode = CM_PRESET; mode <= CM_SCENE; mode <<= 1) {
        runs = 0;
        CHECK(control_press(&r, cd, mode, 0, run, 0) == 0 && runs == 0, "C+D does nothing in mode %d", mode);
    }
    runs = ran_fn = 0;
    control_press(&r, CK_COMBO, CM_PRESET, 0, run, 0);
    CHECK(runs == 1 && ran_fn == FSF_TUNER, "A+B still the tuner");

    CHECK(presets_store_global_controls(g) == 0, "stored");
    static struct rig r2;
    memset(&r2, 0, sizeof r2);
    rig_init(&r2, RIG_AVOID_NONE);
    left = 0;
    for (i = 0; i < r2.global.count; i++)
        left += r2.global.c[i].key == cd;
    CHECK(r2.global.count == g->count && left == 0, "after a restart: still no C+D link (%d links)", r2.global.count);

    static struct preset_controls back;
    preset_controls_factory(&back);
    CHECK(presets_store_global_controls(&back) == 0, "factory table stored back");
}

/* control_set_source on a second function (alt 1) and on the keys of every mode (CM_ALL) */
static void test_source_more(void)
{
    static struct rig r;
    static struct control kept[CONTROL_MAX];
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls, *g = &r.global;
    int nkept = 0, before = c->count;

    /* C in scene mode, ALTERNATE in the global table with the tuner as its second function */
    struct control tuner = { .key = CK_C, .modes = CM_SCENE, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                             .arg = FSF_TUNER, .flags = CF_ALT };
    preset_control_add(g, &tuner);
    control_set_keymode(g, CK_C, CM_SCENE, 1);
    int src0 = control_source(&r, CK_C, CM_SCENE, 0, 0);
    CHECK(control_source(&r, CK_C, CM_SCENE, 0, 1) == CS_GLOBAL, "alt 1: the second function from the global table");
    CHECK(control_set_source(&r, CK_C, CM_SCENE, 0, 1, CS_PRESET, kept, &nkept) == 0 && c->count == before + 1 &&
          c->c[before].arg == FSF_TUNER && (c->c[before].flags & CF_ALT) && c->c[before].modes == CM_SCENE &&
          control_source(&r, CK_C, CM_SCENE, 0, 1) == CS_PRESET && control_source(&r, CK_C, CM_SCENE, 0, 0) == src0,
          "alt 1 to the preset: the tuner copied with CF_ALT, the first function as it was");
    CHECK(control_set_source(&r, CK_C, CM_SCENE, 0, 1, CS_NOTHING, kept, &nkept) == 0 && nkept == 1 &&
          kept[0].arg == FSF_TUNER && c->count == before + 1 && c->c[before].action == CA_NOTHING &&
          (c->c[before].flags & CF_ALT) && control_source(&r, CK_C, CM_SCENE, 0, 1) == CS_NOTHING,
          "alt 1 to nothing: a NOTHING link of the second function, the tuner kept aside");
    CHECK(control_set_source(&r, CK_C, CM_SCENE, 0, 1, CS_PRESET, kept, &nkept) == 0 && nkept == 0 &&
          c->count == before + 1 && c->c[before].arg == FSF_TUNER && (c->c[before].flags & CF_ALT),
          "alt 1 back to the preset: the kept tuner");
    CHECK(control_set_source(&r, CK_C, CM_SCENE, 0, 1, CS_GLOBAL, 0, 0) == 0 && c->count == before &&
          control_source(&r, CK_C, CM_SCENE, 0, 1) == CS_GLOBAL, "alt 1 back to the global table");

    /* the toe switch (every mode): the global EXP A/B copied for all three modes, then nothing, then global */
    CHECK(control_source(&r, CK_TOE, CM_ALL, 0, 0) == CS_GLOBAL &&
          control_set_source(&r, CK_TOE, CM_ALL, 0, 0, CS_PRESET, kept, &nkept) == 0 && c->count == before + 1 &&
          c->c[before].arg == FSF_EXP_AB && c->c[before].modes == CM_ALL &&
          control_source(&r, CK_TOE, CM_ALL, 0, 0) == CS_PRESET, "CM_ALL: the toe switch's global link copied");
    CHECK(control_set_source(&r, CK_TOE, CM_ALL, 0, 0, CS_NOTHING, kept, &nkept) == 0 && nkept == 1 &&
          c->c[before].action == CA_NOTHING && c->c[before].modes == CM_ALL &&
          control_source(&r, CK_TOE, CM_PRESET, 0, 0) == CS_NOTHING, "CM_ALL to nothing: one NOTHING link for all modes");
    CHECK(control_set_source(&r, CK_TOE, CM_ALL, 0, 0, CS_GLOBAL, kept, &nkept) == 0 && c->count == before,
          "CM_ALL back to the global table");
    nkept = 0;

    /* a pedal with links of its own: to the global table (none there) and back, nothing lost */
    int own = 0, first = -1;
    for (int i = 0; i < c->count; i++)
        if (c->c[i].key == CK_EXP1A) {
            own++;
            first = first < 0 ? i : first;
        }
    struct control was = first >= 0 ? c->c[first] : (struct control){ 0 };
    CHECK(own > 0 && control_source(&r, CK_EXP1A, CM_ALL, 0, 0) == CS_PRESET &&
          control_set_source(&r, CK_EXP1A, CM_ALL, 0, 0, CS_GLOBAL, kept, &nkept) == 0 && nkept == own &&
          c->count == before - own && control_source(&r, CK_EXP1A, CM_ALL, 0, 0) == CS_GLOBAL,
          "CM_ALL: EXP 1A's %d links kept aside", own);
    int back = -1;
    CHECK(control_set_source(&r, CK_EXP1A, CM_ALL, 0, 0, CS_PRESET, kept, &nkept) == 0 && nkept == 0 &&
          c->count == before && (back = find(c, CK_EXP1A, CM_ALL, was.when, was.action, was.slot, was.arg)) >= 0 &&
          c->c[back].off == was.off && c->c[back].on == was.on && c->c[back].modes == was.modes,
          "... and back, as they were");
}

static int sets_brute(const struct preset_controls *c, int key, int mode)
{
    int n = 0;
    for (int i = 0; i < c->count; i++)
        n += c->c[i].key == key && (c->c[i].modes & mode) != 0;
    return n > 0;
}

/* how many presets set a key up themselves (control_presets_own): the cheap read, a brute force, an edit, an empty
   place */
static void test_presets_own(void)
{
    static struct rig r;
    static struct preset p;
    static struct preset_controls t;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);

    /* one of waveod's own records too (place 237, an EXT 2 link of its own) */
    presets_load(&r.src, 237, &p);
    struct control ext = { .key = CK_EXT2, .modes = CM_ALL, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                           .arg = FSF_TAP };
    preset_control_add(&p.controls, &ext);
    CHECK(presets_store(&r.src, 237, &p) == 0 && presets_place(&r.src, 237) == PLACE_WAVEOD, "place 237 stored by waveod");

    int same = 1, places = 0;
    for (int i = 0; i < PRESET_COUNT; i++) {
        int empty = presets_load(&r.src, i, &p) == PRESET_EMPTY, got = presets_controls(&r.src, i, &t);
        places += !empty;
        same &= (got != 0) == empty &&
                (empty || (t.count == p.controls.count && memcmp(t.c, p.controls.c, t.count * sizeof t.c[0]) == 0 &&
                           memcmp(t.keymode, p.controls.keymode, sizeof t.keymode) == 0));
    }
    CHECK(same, "presets_controls = presets_load's table, %d places", places);

    static const int keys[] = { CK_A, CK_B, CK_C, CK_D, CK_BANK_UP, CK_COMBO, CK_AGAIN, CK_TOE, CK_EXP1A, CK_EXP2,
                                CK_EXT1, CK_EXT2, CK_MIDI + 7 };
    static const int modes[] = { CM_PRESET, CM_STOMP, CM_SCENE };
    int ok = 1, tried = 0, some = 0;
    for (unsigned k = 0; k < sizeof keys / sizeof keys[0]; k++)
        for (unsigned m = 0; m < 3; m++) {
            int key = keys[k], mode = CK_EVERY_MODE(key) ? CM_ALL : modes[m], brute = 0;
            for (int i = 0; i < PRESET_COUNT; i++) {
                if (i == r.index) {
                    brute += sets_brute(&r.preset.controls, key, mode);
                } else if (presets_load(&r.src, i, &p) != PRESET_EMPTY) {
                    brute += sets_brute(&p.controls, key, mode);
                }
            }
            int n = control_presets_own(&r, key, mode);
            ok &= n == brute;
            some += n > 0;
            tried++;
        }
    CHECK(ok && some > 0, "control_presets_own = a brute force (%d keys and modes, %d with presets of their own)",
          tried, some);
    CHECK(control_preset_sets(&r, 237, CK_EXT2, CM_ALL) == 1, "waveod's own record read cheap: its EXT 2 link");
    CHECK(control_table_sets(&r.global, &r.global, CK_A, CM_PRESET) == 0, "the global table sets nothing of its own");

    /* the loaded preset as edited */
    int n0 = control_presets_own(&r, CK_EXT1, CM_ALL), was = r.preset.controls.count;
    struct control none = { .key = CK_EXT1, .modes = CM_ALL, .when = CW_PRESS, .action = CA_NOTHING, .slot = -1 };
    CHECK(!sets_brute(&r.preset.controls, CK_EXT1, CM_ALL), "01A: no EXT 1 link of its own");
    preset_control_add(&r.preset.controls, &none);
    CHECK(control_presets_own(&r, CK_EXT1, CM_ALL) == n0 + 1, "a NOTHING link added to the loaded preset: one more");
    r.preset.controls.count = (uint8_t)was;

    /* an empty place is not counted */
    int n3 = control_presets_own(&r, CK_EXT2, CM_ALL);
    uint16_t keep = r.src.wmap[237];
    r.src.wmap[237] = WMAP_EMPTY;
    CHECK(control_preset_sets(&r, 237, CK_EXT2, CM_ALL) == 0 && control_presets_own(&r, CK_EXT2, CM_ALL) == n3 - 1,
          "an empty place: not counted");
    r.src.wmap[237] = keep;
}

static int count_key(const struct preset_controls *c, int key)
{
    int n = 0;
    for (int i = 0; i < c->count; i++)
        n += c->c[i].key == key;
    return n;
}

/* the assign screen's links (control_add_block, control_find_block, control_add_param_keep): a free key, a key
   with its own links, a key playing the global table's with and without them kept, a long press, the keys of
   every mode, a second function, a full table (nothing written) */
static void test_assign_links(void)
{
    static struct rig r;
    struct rig_param p;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    struct preset_controls *c = &r.preset.controls, *g = &r.global;
    memset(c->keymode, 0, sizeof c->keymode);
    memset(g->keymode, 0, sizeof g->keymode);
    int slot = -1, k = some_param(&r, &slot, &p);
    CHECK(k >= 0, "assign: a block with a parameter");
    for (int i = c->count - 1; i >= 0; i--)
        if (c->c[i].key == CK_B)
            preset_control_remove(c, i);
    for (int i = g->count - 1; i >= 0; i--)
        if (g->c[i].key == CK_B)
            preset_control_remove(g, i);
    int n0 = c->count, i = control_add_block(&r, CK_B, 0, slot, 1);
    CHECK(i == n0 && c->count == n0 + 1 && c->c[i].key == CK_B && c->c[i].modes == CM_STOMP &&
          c->c[i].when == CW_PRESS && c->c[i].action == CA_BLOCK && c->c[i].slot == slot && c->c[i].arg == 0 &&
          c->c[i].flags == 0, "a free key: one block link, stomp mode, pressed");
    CHECK(control_find_block(&r, CK_B, slot, 0, 0) == i && control_find_block(&r, CK_B, slot, 1, 0) < 0 &&
          control_find_block(&r, CK_B, slot == 0 ? 1 : 0, 0, 0) < 0, "found again on its press, not on the long press");
    c->c[i].modes = CM_PRESET;
    CHECK(control_find_block(&r, CK_B, slot, 0, 0) < 0, "a link out of stomp mode is not the screen's");
    preset_control_remove(c, i);

    /* a key with its own links: nothing copied */
    int own = count_key(c, CK_A);
    CHECK(own > 0 && !control_from_global(&r, CK_A, CM_STOMP, 0, 0), "01A: stomp A has links of its own");
    n0 = c->count;
    i = control_add_block(&r, CK_A, 0, slot, 1);
    CHECK(i == n0 && c->count == n0 + 1 && count_key(c, CK_A) == own + 1, "its own group: the link added, nothing copied");
    preset_control_remove(c, i);

    /* a key playing the global table's links: kept (copied for stomp mode) or replaced */
    int gn = g->count, in_global = count_key(g, CK_BANK_DOWN);
    CHECK(control_from_global(&r, CK_BANK_DOWN, CM_STOMP, 0, 0) && count_key(c, CK_BANK_DOWN) == 0,
          "01A: stomp BANK - plays the global table's");
    n0 = c->count;
    int busy = control_count(&r, CK_BANK_DOWN, CM_STOMP, 0, CA_NONE) + control_count(&r, CK_BANK_DOWN, CM_STOMP, 1, CA_NONE);
    CHECK(busy > 0, "it is in use (%d)", busy);
    i = control_add_block(&r, CK_BANK_DOWN, 0, slot, 1);
    int copied = find(c, CK_BANK_DOWN, CM_STOMP, CW_PRESS, CA_FN, -2, FSF_BANK_DOWN);
    CHECK(i == c->count - 1 && c->count > n0 + 1 && copied >= n0 && copied < i && c->c[copied].modes == CM_STOMP &&
          !control_from_global(&r, CK_BANK_DOWN, CM_STOMP, 0, 0) && g->count == gn &&
          count_key(g, CK_BANK_DOWN) == in_global, "keep both: the global bank step copied, stomp mode, global untouched");
    CHECK(control_count(&r, CK_BANK_DOWN, CM_STOMP, 0, CA_FN) == 1 && control_count(&r, CK_BANK_DOWN, CM_STOMP, 0, CA_BLOCK) == 1,
          "... and both act");
    while (count_key(c, CK_BANK_DOWN))
        for (int j = 0; j < c->count; j++)
            if (c->c[j].key == CK_BANK_DOWN) {
                preset_control_remove(c, j);
                break;
            }
    n0 = c->count;
    i = control_add_block(&r, CK_BANK_DOWN, 0, slot, 0);
    CHECK(i == n0 && c->count == n0 + 1 && control_count(&r, CK_BANK_DOWN, CM_STOMP, 0, CA_FN) == 0 &&
          control_count(&r, CK_BANK_DOWN, CM_STOMP, 0, CA_BLOCK) == 1, "replace: the block alone, the bank step gone here");
    preset_control_remove(c, i);

    /* the long press */
    for (int j = c->count - 1; j >= 0; j--)
        if (c->c[j].key == CK_C && c->c[j].when == CW_HOLD)
            preset_control_remove(c, j);
    i = control_add_block(&r, CK_C, 1, slot, 1);
    CHECK(i >= 0 && c->c[i].when == CW_HOLD && c->c[i].modes == CM_STOMP && control_find_block(&r, CK_C, slot, 1, 0) == i &&
          control_find_block(&r, CK_C, slot, 0, 0) != i, "held: a long press link");
    preset_control_remove(c, i);

    /* the keys of every mode: pressed; a pedal on when it moves */
    static const int every[] = { CK_EXP1A, CK_EXP2, CK_TOE, CK_EXT1, CK_MIDI + 20 };
    int ok = 1;
    for (unsigned e = 0; e < sizeof every / sizeof every[0]; e++) {
        i = control_add_block(&r, every[e], 1, slot, 0);
        ok &= i >= 0 && c->c[i].modes == CM_ALL && c->c[i].when == CW_PRESS &&
              c->c[i].arg == (CK_IS_PEDAL(every[e]) ? 1 : 0) && control_find_block(&r, every[e], slot, 0, 0) == i &&
              control_find_block(&r, every[e], slot, 1, 0) == i;
        if (i >= 0)
            preset_control_remove(c, i);
    }
    CHECK(ok, "a pedal, the toe switch, an external footswitch, a MIDI CC: every mode, pressed (a pedal: arg 1)");
    CHECK(control_add_block(&r, CK_MOD1, 0, slot, 0) < 0 && control_add_block(&r, CK_A, 0, PRESET_SLOTS - 1, 0) < 0 &&
          !rig_slot_used(&r, PRESET_SLOTS - 1), "a modulator, an empty place: refused");

    /* an ALTERNATE key playing its second function: that function's link */
    control_set_keymode(c, CK_D, CM_STOMP, 1);
    r.alt_keys = 1u << CK_D;
    i = control_add_block(&r, CK_D, 0, slot, 1);
    CHECK(i >= 0 && c->c[i].flags == CF_ALT, "an ALTERNATE key on its second function: CF_ALT");
    preset_control_remove(c, i);
    r.alt_keys = 0;
    memset(c->keymode, 0, sizeof c->keymode);

    /* a parameter, the global links kept */
    in_global = count_key(g, CK_BANK_UP);
    CHECK(control_from_global(&r, CK_BANK_UP, CM_STOMP, 0, 0), "01A: stomp BANK + plays the global table's");
    n0 = c->count;
    CHECK(control_add_param_keep(&r, CK_BANK_UP, CM_STOMP, CW_PRESS, slot, rig_param_count(&r, slot)) < 0 &&
          c->count == n0, "no such parameter: nothing copied");
    i = control_add_param_keep(&r, CK_BANK_UP, CM_STOMP, CW_PRESS, slot, k);
    CHECK(i == c->count - 1 && c->count > n0 + 1 && c->c[i].action == CA_PARAM &&
          find(c, CK_BANK_UP, CM_STOMP, CW_PRESS, CA_FN, -2, FSF_BANK_UP) >= n0 && count_key(g, CK_BANK_UP) == in_global,
          "keep both: the bank step copied, then the parameter");
    for (int j = c->count - 1; j >= n0; j--)
        preset_control_remove(c, j);

    /* a full table: all or nothing */
    struct control fill = { .key = CK_AGAIN, .modes = CM_PRESET, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                            .arg = FSF_TAP };
    while (c->count < CONTROL_MAX - 1)
        preset_control_add(c, &fill);
    CHECK(control_add_block(&r, CK_BANK_DOWN, 0, slot, 1) < 0 && c->count == CONTROL_MAX - 1 &&
          control_add_param_keep(&r, CK_BANK_DOWN, CM_STOMP, CW_PRESS, slot, k) < 0 && c->count == CONTROL_MAX - 1,
          "room for the link, not for the global ones too: nothing written");
    CHECK(control_add_block(&r, CK_BANK_DOWN, 0, slot, 0) == CONTROL_MAX - 1 && c->count == CONTROL_MAX &&
          control_add_block(&r, CK_B, 0, slot, 0) < 0 && c->count == CONTROL_MAX, "replace fits; then full: refused");
}

/* A link that loads a preset while its key's links are run (a PRESET / BANK function, as ui/footswitch.c runs it):
   rig_load writes the new preset's links over the table being read. */
static struct rig *jump_rig;
static int jumps, jump_key, scenes;

static void jump(void *ctx, const struct control *l)
{
    (void)ctx;
    if (l->action != CA_FN || l->arg != FSF_PRESET_UP) {
        scenes += l->action == CA_SCENE;
        return;
    }
    jumps++;
    rig_load(jump_rig, jump_rig->index + 1);
    if (jump_key < 0)
        return;
    /* the preset landed on has its own link for the same key, further down its table */
    struct preset_controls *c = &jump_rig->preset.controls;
    struct control fill = { .key = CK_B, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                            .arg = FSF_TAP };
    struct control fn = { .key = (uint8_t)jump_key, .modes = CM_ALL, .when = l->when, .action = CA_FN, .slot = -1,
                          .arg = FSF_PRESET_UP };
    c->count = 0;
    for (int i = 0; i < 3; i++)
        preset_control_add(c, &fill);
    preset_control_add(c, &fn);
}

static void test_load_in_press(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    jump_rig = &r;
    struct preset_controls *c = &r.preset.controls;
    struct control fn = { .key = CK_A, .modes = CM_ALL, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                          .arg = FSF_PRESET_UP };

    /* the preset's own link: one jump, not the next preset's link for the key too */
    c->count = 0;
    preset_control_add(c, &fn);
    jumps = 0, jump_key = CK_A;
    control_press(&r, CK_A, CM_STOMP, 0, jump, 0);
    CHECK(jumps == 1 && r.index == 1, "a key that changes preset jumped %d times, to preset %d", jumps, r.index);

    /* the same for a function that runs as the key goes down (Right away: CW_MOMENT) */
    rig_load(&r, 0);
    fn.when = CW_MOMENT;
    c->count = 0;
    preset_control_add(c, &fn);
    jumps = 0;
    control_moment(&r, CK_A, CM_STOMP, 1, jump, 0);
    CHECK(jumps == 1 && r.index == 1, "a Right away function that changes preset jumped %d times, to preset %d", jumps, r.index);

    /* and from a MIDI control change */
    rig_load(&r, 0);
    fn.when = CW_PRESS;
    fn.key = CK_MIDI + 20;
    c->count = 0;
    preset_control_add(c, &fn);
    jumps = 0, jump_key = CK_MIDI + 20;
    control_midi(&r, 20, 127, jump, 0);
    CHECK(jumps == 1 && r.index == 1 && r.performing == 0, "a control change that changes preset jumped %d times, to preset %d",
          jumps, r.index);

    /* an action of every preset is not written over by the load: what comes after the preset function still runs,
       on the preset just loaded */
    rig_load(&r, 0);
    c->count = 0;
    r.global.count = 0;
    struct control gfn = { .key = CK_C, .modes = CM_ALL, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                           .arg = FSF_PRESET_UP };
    struct control gsc = { .key = CK_C, .modes = CM_ALL, .when = CW_PRESS, .action = CA_SCENE, .slot = -1, .arg = 1 };
    preset_control_add(&r.global, &gfn);
    preset_control_add(&r.global, &gsc);
    jumps = 0, scenes = 0, jump_key = -1;
    CHECK(control_press(&r, CK_C, CM_STOMP, 0, jump, 0) == 2 && jumps == 1 && scenes == 1 && r.index == 1,
          "every preset's preset + scene: %d jumps, the scene ran %d times", jumps, scenes);
}

/* A while held link on a scene key in scene mode: the key's press recalls its scene as it goes down (A-D have no long
   press there), in footswitch_input's order. */
static void recall(void *ctx, const struct control *l)
{
    if (l->action == CA_SCENE)
        rig_scene(ctx, l->arg);
    else if (l->action == CA_FN && l->arg >= FSF_SLOT1 && l->arg <= FSF_SLOT12)    /* as footswitch.c's run */
        rig_toggle(ctx, l->arg - FSF_SLOT1);
}

static void step_on(struct rig *r, int key)
{
    control_moment(r, key, CM_SCENE, 1, recall, r);
    control_press(r, key, CM_SCENE, 0, recall, r);
}

static void test_scene_moment(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    rig_init(&r, RIG_AVOID_NONE);
    rig_load(&r, 0);
    r.scene_mode = 1;
    struct preset_controls *c = &r.preset.controls;
    struct rig_param p;
    int ps = -1, k = some_param(&r, &ps, &p), a = -1;
    for (int pos = 0; pos < r.preset.count && a < 0; pos++)
        if (r.preset.order[pos] != ps && rig_slot_used(&r, r.preset.order[pos]))
            a = r.preset.order[pos];
    CHECK(k >= 0 && a >= 0, "a block and a parameter to link");
    if (k < 0 || a < 0)
        return;
    for (int n = 0; n < SCENE_COUNT; n++)               /* block a off in every scene */
        r.preset.scenes.on[n] &= (uint16_t)~(1u << a);
    rig_scene(&r, 1);
    CHECK(control_own_group(&r, CK_A, CM_SCENE, 0, 0) == 0, "A's scene link the preset's (as the editors do)");
    struct control mom = { .key = CK_A, .modes = CM_SCENE, .when = CW_MOMENT, .action = CA_BLOCK, .slot = (int8_t)a };
    preset_control_add(c, &mom);
    rig_set_dirty(&r, 0);

    /* from scene 2 */
    step_on(&r, CK_A);
    CHECK(rig_scene_active(&r) == 0 && r.preset.slot[a].on && r.chain.slot[a].enabled,
          "scene 2 -> A: scene 1 recalled and the block on while held (on %d)", r.preset.slot[a].on);
    CHECK(!(r.preset.scenes.on[0] >> a & 1u) && !(r.preset.scenes.on[1] >> a & 1u),
          "... written into neither scene (%x %x)", r.preset.scenes.on[0], r.preset.scenes.on[1]);
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    CHECK(!r.preset.slot[a].on && !r.chain.slot[a].enabled && !r.held_keys, "off when let go");
    CHECK(!r.dirty, "a while held link is not an edit");

    /* its scene already playing */
    step_on(&r, CK_A);
    CHECK(r.preset.slot[a].on, "A on scene 1: on while held");
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    CHECK(!r.preset.slot[a].on && !(r.preset.scenes.on[0] >> a & 1u), "off when let go, scene 1 as it was");

    /* a scene recalled by something else while the key is down (another key, MIDI, the editor) */
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    rig_scene(&r, 2);
    CHECK(r.preset.slot[a].on && !(r.preset.scenes.on[2] >> a & 1u), "another scene while held: still on");
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    rig_scene(&r, 1);
    CHECK(!r.preset.slot[a].on, "let go: the next scene recall leaves it alone");

    /* the scene link a Right away one, after the block link in the table */
    for (int i = c->count - 1; i >= 0; i--)
        if (c->c[i].key == CK_A && c->c[i].action == CA_SCENE)
            c->c[i].when = CW_MOMENT;
    for (int i = 0; i < c->count; i++)                  /* the scene link last */
        if (c->c[i].key == CK_A && c->c[i].action == CA_SCENE && i < c->count - 1) {
            struct control l = c->c[i];
            preset_control_remove(c, i);
            preset_control_add(c, &l);
            break;
        }
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    CHECK(rig_scene_active(&r) == 0 && r.preset.slot[a].on && !(r.preset.scenes.on[1] >> a & 1u),
          "Right away scene after the block: on while held, scene 2 untouched");
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    CHECK(!r.preset.slot[a].on, "... off when let go");

    /* a scene parameter (every scene at lo) */
    float lo = p.def.min, hi = p.def.min + 2 * (p.def.step > 0 ? p.def.step : 1);
    for (int i = c->count - 1; i >= 0; i--)
        if (c->c[i].key == CK_A && c->c[i].action == CA_BLOCK)
            preset_control_remove(c, i);
    struct control mp = { .key = CK_A, .modes = CM_SCENE, .when = CW_MOMENT, .action = CA_PARAM, .slot = (int8_t)ps,
                          .arg = (uint8_t)p.def.idx, .off = lo, .on = hi };
    preset_control_add(c, &mp);
    int i = preset_scene_param(&r.preset, ps, p.def.idx);
    if (i < 0) {
        rig_scene_param_toggle(&r, ps, k);
        i = preset_scene_param(&r.preset, ps, p.def.idx);
    }
    CHECK(i >= 0, "a scene parameter");
    if (i < 0)
        return;
    for (int n = 0; n < SCENE_COUNT; n++)
        r.preset.scenes.param[i].value[n] = lo;
    rig_scene(&r, 1);
    rig_set_dirty(&r, 0);
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    rig_param(&r, ps, k, &p);
    CHECK(rig_scene_active(&r) == 0 && p.value == hi && chain_knob(&r.chain, ps, p.def.idx) == hi,
          "scene parameter: its ON value while held (%g)", p.value);
    CHECK(r.preset.scenes.param[i].value[0] == lo && r.preset.scenes.param[i].value[1] == lo,
          "... written into neither scene (%g %g)", r.preset.scenes.param[i].value[0], r.preset.scenes.param[i].value[1]);
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    rig_param(&r, ps, k, &p);
    CHECK(p.value == lo && r.preset.scenes.param[i].value[0] == lo && !r.dirty, "OFF value when let go, not an edit");

    /* let go, the scene's value, not the link's OFF one, when they differ */
    float mid = p.def.min + (p.def.step > 0 ? p.def.step : 1);
    r.preset.scenes.param[i].value[0] = mid;
    rig_scene(&r, 1);
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    rig_param(&r, ps, k, &p);
    CHECK(rig_scene_active(&r) == 0 && p.value == mid, "scene parameter let go: scene 1's value %g (got %g)", mid, p.value);
    r.preset.scenes.on[0] |= (uint16_t)(1u << a);       /* block a on in scene 1 only */
    preset_control_add(c, &mom);
    rig_scene(&r, 1);
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    CHECK(r.preset.slot[a].on, "block on while held");
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    CHECK(r.preset.slot[a].on && r.preset.scenes.on[0] >> a & 1u, "let go: on, as scene 1 has it");
    rig_scene(&r, 1);
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    rig_scene(&r, 2);                                   /* (scene 3: off) */
    control_moment(&r, CK_A, CM_SCENE, 0, recall, &r);
    CHECK(!r.preset.slot[a].on && !r.dirty, "let go on scene 3: off, as it has it");

    /* a Right away function is a press on the way down: toggling a block stays an edit of the scene */
    struct control fn = { .key = CK_B, .modes = CM_SCENE, .when = CW_MOMENT, .action = CA_FN, .slot = -1,
                          .arg = (uint8_t)(FSF_SLOT1 + a) };
    for (int j = c->count - 1; j >= 0; j--)             /* B: the toggle alone */
        if (c->c[j].key == CK_B && (c->c[j].modes & CM_SCENE))
            preset_control_remove(c, j);
    preset_control_add(c, &fn);
    rig_scene(&r, 2);
    rig_set_dirty(&r, 0);
    control_moment(&r, CK_B, CM_SCENE, 1, recall, &r);
    CHECK(r.preset.slot[a].on && r.preset.scenes.on[2] >> a & 1u && r.dirty && !r.held_keys,
          "a Right away block toggle is an edit of the scene");
    control_moment(&r, CK_B, CM_SCENE, 0, recall, &r);
    CHECK(r.preset.slot[a].on, "... and nothing when let go");

    /* a preset loaded while the key is down: it holds nothing of the new one */
    control_moment(&r, CK_A, CM_SCENE, 1, recall, &r);
    rig_load(&r, 1);
    CHECK(!r.held_keys, "a preset load forgets the keys down");
}

/* A-D as scene switches (the footswitch map's A-D button): the global table and a preset's, and back */
static void test_map_scenes(void)
{
    static struct rig r;
    static struct preset_controls factory;
    memset(&r, 0, sizeof r);
    preset_controls_factory(&factory);
    r.global = factory;
    struct preset_controls *g = &r.global, *c = &r.preset.controls;

    CHECK(!control_scenes_mapped(g, CM_PRESET, 1), "mapped from the factory");
    CHECK(control_map_scenes(&r, g, CM_PRESET, 1) == 0 && control_scenes_mapped(g, CM_PRESET, 1), "hold not mapped");
    for (int k = CK_A; k <= CK_D; k++) {
        CHECK(find(g, k, CM_PRESET, CW_HOLD, CA_SCENE, -2, k - CK_A) >= 0, "key %d: no scene on hold", k);
        CHECK(find(g, k, CM_PRESET, CW_HOLD, CA_FN, -2, -1) < 0, "key %d: its preset still on hold", k);
        CHECK(find(g, k, CM_PRESET, CW_PRESS, CA_FN, -2, FSF_PRESET_A + k) >= 0, "key %d: the press changed", k);
        CHECK(find(g, k, CM_SCENE, CW_PRESS, CA_SCENE, -2, k) >= 0, "key %d: scene mode changed", k);
    }
    int n = g->count;
    CHECK(control_map_scenes(&r, g, CM_PRESET, 1) == 0 && g->count == n, "mapped twice: %d links, not %d", g->count, n);

    CHECK(control_unmap_scenes(g, CM_PRESET, 1) == 1 && !control_scenes_mapped(g, CM_PRESET, 1), "not taken out");
    for (int k = CK_A; k <= CK_D; k++)
        CHECK(find(g, k, CM_PRESET, CW_HOLD, CA_FN, -2, FSF_PRESET_A + k) >= 0, "key %d: factory hold not back", k);
    CHECK(control_unmap_scenes(g, CM_PRESET, 1) == 0, "taken out twice");

    /* a preset's own: what the press did is replaced, in that mode alone; an ALTERNATE key made FREE */
    struct control own = { .key = CK_B, .modes = CM_PRESET | CM_STOMP, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                           .arg = FSF_TUNER };
    preset_control_add(c, &own);
    control_set_keymode(c, CK_C, CM_STOMP, 1);
    CHECK(control_map_scenes(&r, c, CM_STOMP, 0) == 0 && control_scenes_mapped(c, CM_STOMP, 0), "press not mapped");
    CHECK(find(c, CK_B, CM_PRESET, CW_PRESS, CA_FN, -2, FSF_TUNER) >= 0, "B's link gone from preset mode too");
    CHECK(find(c, CK_B, CM_STOMP, CW_PRESS, CA_FN, -2, FSF_TUNER) < 0, "B still opens the tuner in stomp mode");
    CHECK(!control_alternate(&r, CK_C, CM_STOMP), "C still ALTERNATE");
    CHECK(control_unmap_scenes(c, CM_STOMP, 0) == 1 && find(c, CK_A, CM_STOMP, CW_PRESS, CA_SCENE, -2, -1) < 0,
          "the preset's scenes not taken out");

    /* a full table: nothing changes */
    memset(c, 0, sizeof *c);
    struct control fill = { .key = CK_BANK_UP, .modes = CM_STOMP, .when = CW_PRESS, .action = CA_FN, .slot = -1,
                            .arg = FSF_TUNER };
    while (c->count < CONTROL_MAX - 3)
        c->c[c->count++] = fill;
    CHECK(control_map_scenes(&r, c, CM_STOMP, 1) == -1 && c->count == CONTROL_MAX - 3, "%d links", c->count);
}

void test_controls(void)
{
    test_scene_moment();
    test_map_scenes();
    test_legacy();
    test_keys();
    test_pedals();
    test_editing();
    test_learn();
    test_pedal_response();
    test_block_toggle();
    test_midi_links();
    test_midi_every_value();
    test_midi_exact();
    test_global();
    test_alt();
    test_own_group();
    test_moment_ok();
    test_source();
    test_group_links();
    test_scene_colour();
    test_alt_colour();
    test_global_remove();
    test_source_more();
    test_presets_own();
    test_assign_links();
    test_load_in_press();
}
