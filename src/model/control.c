#include "model/control.h"
#include "engine/modulators.h"
#include "midi/midi.h"
#include "platform/sdram.h"

static int midi_cc(const struct control *l)
{
    return l->action == CA_MIDI && !(l->flags & CF_PC);
}

static int stateful(const struct control *l)
{
    return l->action == CA_BLOCK || l->action == CA_PARAM || midi_cc(l);
}

/* a block link that flips its block by itself, whatever the key's state */
static int toggles(const struct control *l)
{
    return l->action == CA_BLOCK && l->arg == CB_TOGGLE;
}

static int is_global(const struct rig *r, const struct control *l)
{
    return l >= r->global.c && l < r->global.c + CONTROL_MAX;
}

/* the CC value a MIDI out link sent last + 1 (0 = none yet), by table index; the global table's kept apart */
static int sent_value(const struct rig *r, const struct control *l)
{
    return is_global(r, l) ? r->global_sent[l - r->global.c] : r->midi_sent[l - r->preset.controls.c];
}

/* a MIDI out link's control change at `value` (always, or only when it differs from the last one sent) */
static void send_cc(struct rig *r, const struct control *l, float value, int always)
{
    int v = (int)(value + 0.5f);
    uint8_t *sent = is_global(r, l) ? &r->global_sent[l - r->global.c] : &r->midi_sent[l - r->preset.controls.c];
    v = v < 0 ? 0 : v > 127 ? 127 : v;
    if (!always && *sent == v + 1)
        return;
    *sent = (uint8_t)(v + 1);
    uint8_t msg[3] = { (uint8_t)(0xB0 | (l->slot & 15)), (uint8_t)(l->arg & 127), (uint8_t)v };
    midi_send(msg, 3);
}

static void send_pc(const struct control *l)
{
    uint8_t msg[2] = { (uint8_t)(0xC0 | (l->slot & 15)), (uint8_t)(l->arg & 127) };
    midi_send(msg, 2);
}

/* ---------------------------------------------------------------- footswitch modes */

int control_alternate(const struct rig *r, int key, int mode)
{
    if (key < 0 || key >= CK_KEYS)
        return 0;
    const struct preset_controls *c = r->preset.controls.keymode[key] & KM_SET(mode) ? &r->preset.controls
                                                                                    : &r->global;
    return (c->keymode[key] & mode) != 0;
}

int control_alt(const struct rig *r, int key, int mode)
{
    return key >= 0 && key < CK_KEYS && (r->alt_keys >> key & 1) && control_alternate(r, key, mode);
}

unsigned control_alt_auto(const struct rig *r, int key, int mode)
{
    if (key < 0 || key >= CK_KEYS || !control_alternate(r, key, mode))
        return 0;
    const struct preset_controls *c = r->preset.controls.keymode[key] & KM_SET(mode) ? &r->preset.controls
                                                                                    : &r->global;
    static const uint8_t secs[ALT_AUTO_COUNT] = ALT_AUTO_SECONDS;
    return c->alt_auto[key] < ALT_AUTO_COUNT ? secs[c->alt_auto[key]] : 0;
}

int control_alt_auto_due(const struct rig *r, int key, int mode, uint32_t idle_ms)
{
    unsigned secs = control_alt(r, key, mode) ? control_alt_auto(r, key, mode) : 0;
    return secs && idle_ms >= secs * 1000u;
}

int control_alt_auto_index(unsigned seconds)
{
    static const uint8_t secs[ALT_AUTO_COUNT] = ALT_AUTO_SECONDS;
    for (int i = 0; i < ALT_AUTO_COUNT; i++)
        if (secs[i] == seconds)
            return i;
    return 0;
}

void control_alt_flip(struct rig *r, int key)
{
    if (key >= 0 && key < CK_KEYS)
        r->alt_keys ^= (uint8_t)(1u << key);
}

int control_keymode(const struct preset_controls *c, int key, int mode, int global)
{
    if (key < 0 || key >= CK_KEYS)
        return 0;
    if (!global && !(c->keymode[key] & KM_SET(mode)))
        return -1;
    return (c->keymode[key] & mode) != 0;
}

int control_edit_alternate(const struct rig *r, const struct preset_controls *c, int key, int mode)
{
    int v = control_keymode(c, key, mode, c == &r->global);
    return (v < 0 ? control_keymode(&r->global, key, mode, 1) : v) == 1;
}

void control_set_keymode(struct preset_controls *c, int key, int mode, int value)
{
    if (key < 0 || key >= CK_KEYS)
        return;
    uint8_t m = (uint8_t)(c->keymode[key] & ~(mode | KM_SET(mode)));
    if (value >= 0)
        m |= (uint8_t)(KM_SET(mode) | (value ? mode : 0));
    c->keymode[key] = m;
}

/* What a key's links play as (the links that act): 0 = a FREE key's (those without CF_ALT, every kind of press),
   1 / 2 = an ALTERNATE key's first / second function (without / with CF_ALT, press links only); -1 = none (the
   second function of a FREE key). */
static int layer(const struct rig *r, int key, int mode, int alt)
{
    if (!control_alternate(r, key, mode))
        return alt ? -1 : 0;
    return alt ? 2 : 1;
}

/* the links of a press group in a layer: press and momentary links, or the long press ones */
static int in_group(const struct control *l, int key, int mode, int hold, int layer)
{
    if (layer < 0 || l->key != key || !(l->modes & mode) || ((l->flags & CF_ALT) != 0) != (layer == 2))
        return 0;
    if (layer)
        return !hold && l->when == CW_PRESS;
    return hold ? l->when == CW_HOLD : l->when != CW_HOLD;
}

#define SCENE_KEYS 4                        /* A..D, scenes 1..4 */

/* link l is the scene of its own key, on that kind of press */
SDRAM_FUNC static int own_scene(const struct control *l, int key, int mode, int hold)
{
    return l->key == key && (l->modes & mode) && l->when == (hold ? CW_HOLD : CW_PRESS) && l->action == CA_SCENE &&
           l->arg == key - CK_A && !(l->flags & CF_ALT);
}

/* link i out of `mode`: gone when it has no other */
SDRAM_FUNC static void drop_mode(struct preset_controls *c, int i, int mode)
{
    if (c->c[i].modes & ~mode)
        c->c[i].modes &= (uint8_t)~mode;
    else
        preset_control_remove(c, i);
}

SDRAM_FUNC int control_map_scenes(const struct rig *r, struct preset_controls *c, int mode, int hold)
{
    int freed = 0;
    for (int i = 0; i < c->count; i++)
        for (int k = CK_A; k < CK_A + SCENE_KEYS; k++)
            freed += in_group(&c->c[i], k, mode, hold, 0) && !(c->c[i].modes & ~mode);
    if (c->count - freed + SCENE_KEYS > CONTROL_MAX)
        return -1;
    for (int k = CK_A; k < CK_A + SCENE_KEYS; k++) {
        if (control_edit_alternate(r, c, k, mode))
            control_set_keymode(c, k, mode, 0);
        for (int i = c->count - 1; i >= 0; i--)
            if (in_group(&c->c[i], k, mode, hold, 0))
                drop_mode(c, i, mode);
    }
    for (int k = CK_A; k < CK_A + SCENE_KEYS; k++) {
        struct control l = { .key = (uint8_t)k, .modes = (uint8_t)mode, .when = (uint8_t)(hold ? CW_HOLD : CW_PRESS),
                             .action = CA_SCENE, .slot = -1, .arg = (uint8_t)(k - CK_A) };
        preset_control_add(c, &l);
    }
    return 0;
}

SDRAM_FUNC int control_scenes_mapped(const struct preset_controls *c, int mode, int hold)
{
    for (int k = CK_A; k < CK_A + SCENE_KEYS; k++) {
        int found = 0;
        for (int i = 0; i < c->count && !found; i++)
            found = own_scene(&c->c[i], k, mode, hold);
        if (!found)
            return 0;
    }
    return 1;
}

SDRAM_FUNC int control_unmap_scenes(struct preset_controls *c, int mode, int factory)
{
    int kinds = 0;
    for (int hold = 0; hold < 2; hold++) {
        if (!control_scenes_mapped(c, mode, hold))
            continue;
        kinds++;
        for (int k = CK_A; k < CK_A + SCENE_KEYS; k++) {
            for (int i = c->count - 1; i >= 0; i--)
                if (own_scene(&c->c[i], k, mode, hold))
                    drop_mode(c, i, mode);
            int left = 0;
            for (int i = 0; i < c->count; i++)
                left += in_group(&c->c[i], k, mode, hold, 0);
            if (factory && mode == CM_PRESET && !left) {
                struct control l = { .key = (uint8_t)k, .modes = CM_PRESET, .when = (uint8_t)(hold ? CW_HOLD : CW_PRESS),
                                     .action = CA_FN, .slot = -1, .arg = (uint8_t)(FSF_PRESET_A + k - CK_A) };
                preset_control_add(c, &l);
            }
        }
    }
    return kinds;
}

static int usable(const struct rig *r, const struct control *l)
{
    if (l->action == CA_NOTHING)
        return 0;
    if (l->action == CA_MOD)                /* an ADSR to trigger */
        return l->arg < MOD_COUNT && r->preset.mods.m[l->arg].type == MOD_ADSR;
    return (l->action != CA_BLOCK && l->action != CA_PARAM) || rig_slot_used(r, l->slot);
}

static const struct preset_controls *table_of(const struct rig *r, int key, int mode, int hold, int lay)
{
    const struct preset_controls *c = &r->preset.controls;
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, hold, lay))
            return c;
    return &r->global;
}

const struct preset_controls *control_table_alt(const struct rig *r, int key, int mode, int hold, int alt)
{
    return table_of(r, key, mode, hold, layer(r, key, mode, alt));
}

const struct preset_controls *control_table(const struct rig *r, int key, int mode, int hold)
{
    return control_table_alt(r, key, mode, hold, control_alt(r, key, mode));
}

uint8_t *control_colours(struct preset_controls *c, int mode, int alt)
{
    if (alt)
        return mode == CM_SCENE ? c->alt_scene_colour : c->alt_colour;
    return mode == CM_SCENE ? c->scene_colour : c->colour;
}

int control_table_colour(const struct preset_controls *c, int key, int mode, int alt)
{
    if (key < 0 || key >= CK_KEYS)
        return 0;
    int own = alt ? (mode == CM_SCENE ? c->alt_scene_colour : c->alt_colour)[key] & 7 : 0;
    return own ? own : (mode == CM_SCENE ? c->scene_colour : c->colour)[key] & 7;
}

int control_colour(const struct rig *r, int key, int mode, int alt)
{
    /* the preset's own, else the global table's (whichever table plays the key's links: a factory preset's scene
       keys play the global ones) */
    int own = control_table_colour(&r->preset.controls, key, mode, alt);
    return own ? own : control_table_colour(&r->global, key, mode, alt);
}

const char *control_label(const struct rig *r, int key, int mode, int alt)
{
    if (key < 0 || key >= CK_KEYS)
        return "";
    /* a name is given in the preset also where its keys play the global links (the scene keys, from the factory); not
       in preset mode, where a key that still loads its preset would be called by its stomp mode name */
    const struct preset_controls *c = &r->preset.controls;
    if (mode == CM_PRESET || !(alt ? c->alt_label : c->label)[key][0])
        c = control_table_alt(r, key, mode, 0, alt);
    return (alt ? c->alt_label : c->label)[key];
}

int control_from_global(const struct rig *r, int key, int mode, int hold, int alt)
{
    int lay = layer(r, key, mode, alt);
    const struct preset_controls *c = table_of(r, key, mode, hold, lay);
    if (c != &r->global)
        return 0;
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, hold, lay))
            return 1;
    return 0;
}

/* the layer the key plays now */
static int playing(const struct rig *r, int key, int mode)
{
    return layer(r, key, mode, control_alt(r, key, mode));
}

int control_alt_ready(const struct rig *r, int key, int mode)
{
    if (!control_alternate(r, key, mode))
        return 0;
    int lay = control_alt(r, key, mode) ? 1 : 2;        /* the other function */
    const struct preset_controls *c = table_of(r, key, mode, 0, lay);
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, 0, lay) && usable(r, &c->c[i]))
            return 1;
    return 0;
}

/* the global links of a group copied into the preset, as links of `modes` alone; the caller checked the room */
SDRAM_FUNC static void copy_global(struct rig *r, int key, int modes, int hold, int lay)
{
    const struct preset_controls *g = &r->global;
    for (int i = 0; i < g->count; i++)
        if (in_group(&g->c[i], key, modes, hold, lay)) {
            struct control l = g->c[i];
            l.modes = (uint8_t)modes;
            preset_control_add(&r->preset.controls, &l);
        }
}

SDRAM_FUNC static int global_count(const struct rig *r, int key, int modes, int hold, int lay)
{
    int n = 0;
    for (int i = 0; i < r->global.count; i++)
        n += in_group(&r->global.c[i], key, modes, hold, lay);
    return n;
}

int control_own_group(struct rig *r, int key, int modes, int hold, int alt)
{
    int lay = layer(r, key, modes, alt);
    if (table_of(r, key, modes, hold, lay) != &r->global)
        return 0;
    if (r->preset.controls.count + global_count(r, key, modes, hold, lay) + 1 > CONTROL_MAX)
        return -1;
    copy_global(r, key, modes, hold, lay);
    return 0;
}

SDRAM_FUNC int control_source(const struct rig *r, int key, int mode, int hold, int alt)
{
    int lay = layer(r, key, mode, alt), own = 0, real = 0;
    const struct preset_controls *c = &r->preset.controls;
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, hold, lay)) {
            own++;
            real += c->c[i].action != CA_NOTHING;
        }
    return !own ? CS_GLOBAL : real ? CS_PRESET : CS_NOTHING;
}

SDRAM_FUNC int control_keep_out(struct rig *r, int key, int modes, int hold, int alt)
{
    if (!control_from_global(r, key, modes, hold, alt))
        return 0;
    struct control none = { .key = (uint8_t)key, .modes = (uint8_t)modes, .when = (uint8_t)(hold ? CW_HOLD : CW_PRESS),
                            .action = CA_NOTHING, .slot = -1, .flags = (uint8_t)(alt ? CF_ALT : 0) };
    return preset_control_add(&r->preset.controls, &none) == 0;
}

SDRAM_FUNC int control_group_take(struct rig *r, int key, int modes, int hold, int alt, int nothing_only,
                                  struct control *out, int max)
{
    int lay = layer(r, key, modes, alt), n = 0;
    struct preset_controls *c = &r->preset.controls;
    for (int i = 0; i < c->count;) {
        struct control *l = &c->c[i];
        if (!in_group(l, key, modes, hold, lay) || (nothing_only && l->action != CA_NOTHING)) {
            i++;
            continue;
        }
        if (out && n < max && l->action != CA_NOTHING) {
            out[n] = *l;
            out[n++].modes = (uint8_t)(l->modes & modes);
        } else if (!out) {
            n++;
        }
        if (l->modes & ~modes) {                    /* still in the other modes */
            l->modes &= (uint8_t)~modes;
            i++;
        } else {
            preset_control_remove(c, i);
        }
    }
    return n;
}

SDRAM_FUNC int control_set_source(struct rig *r, int key, int modes, int hold, int alt, int to, struct control *kept,
                                  int *nkept)
{
    int lay = layer(r, key, modes, alt), from = control_source(r, key, modes, hold, alt);
    struct preset_controls *c = &r->preset.controls;
    if (from == to)
        return 0;
    int back = to == CS_PRESET && kept && nkept ? *nkept : 0;      /* the links it had, brought back */
    int in = to == CS_NOTHING ? 1 : to != CS_PRESET ? 0 : back ? back : global_count(r, key, modes, hold, lay);
    if (to == CS_PRESET && !in)
        return 1;                                   /* nothing to make it the preset's with */
    int freed = 0;                                  /* the group's links that leave the table (not those other modes keep) */
    for (int i = 0; i < c->count; i++)
        freed += in_group(&c->c[i], key, modes, hold, lay) && !(c->c[i].modes & ~modes);
    if (c->count - freed + in > CONTROL_MAX)
        return -1;
    if (from == CS_PRESET && kept && nkept)
        *nkept = control_group_take(r, key, modes, hold, alt, 0, kept, CONTROL_MAX);
    else
        control_group_take(r, key, modes, hold, alt, 0, 0, 0);
    if (to == CS_NOTHING) {
        struct control none = { .key = (uint8_t)key, .modes = (uint8_t)modes,
                                .when = (uint8_t)(hold ? CW_HOLD : CW_PRESS), .action = CA_NOTHING, .slot = -1,
                                .flags = (uint8_t)(lay == 2 ? CF_ALT : 0) };
        preset_control_add(c, &none);
    } else if (to == CS_PRESET && back) {
        for (int i = 0; i < back; i++)
            preset_control_add(c, &kept[i]);
        *nkept = 0;
    } else if (to == CS_PRESET) {
        copy_global(r, key, modes, hold, lay);
    }
    return 0;
}

SDRAM_FUNC int control_group_links(const struct rig *r, const struct preset_controls *c, int key, int mode, int hold,
                                   int alt, int global, const struct control **out, int max)
{
    int alternate = global ? control_keymode(&r->global, key, mode, 1) == 1 : control_alternate(r, key, mode);
    int lay = !alternate ? (alt ? -1 : 0) : alt ? 2 : 1, n = 0;
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, hold, lay)) {
            if (out && n < max)
                out[n] = &c->c[i];
            n++;
        }
    return n;
}

SDRAM_FUNC int control_table_sets(const struct preset_controls *c, const struct preset_controls *global, int key,
                                  int mode)
{
    if (c == global)
        return 0;
    for (int i = 0; i < c->count; i++)
        if (c->c[i].key == key && (c->c[i].modes & mode))
            return 1;
    return 0;
}

SDRAM_FUNC int control_preset_sets(const struct rig *r, int index, int key, int mode)
{
    static struct preset_controls c SDRAM_BSS;
    if (index == r->index)                          /* the loaded one as it is now, edits too */
        return control_table_sets(&r->preset.controls, &r->global, key, mode);
    if (presets_controls(&r->src, index, &c) != 0)
        return 0;                                   /* an empty place */
    return control_table_sets(&c, &r->global, key, mode);
}

SDRAM_FUNC int control_presets_own(const struct rig *r, int key, int mode)
{
    int n = 0;
    for (int i = 0; i < PRESET_COUNT; i++)
        n += control_preset_sets(r, i, key, mode);
    return n;
}

SDRAM_FUNC int control_link_problem(const struct rig *r, const struct control *l)
{
    if (l->action == CA_MOD)
        return l->arg < MOD_COUNT && r->preset.mods.m[l->arg].type == MOD_ADSR ? CP_NONE : CP_NOT_ADSR;
    if (l->action != CA_BLOCK && l->action != CA_PARAM)
        return CP_NONE;
    if (!rig_slot_used(r, l->slot))
        return CP_NO_BLOCK;
    if (r->preset.slot[l->slot].index == CATALOG_MISSING)
        return CP_NOT_INSTALLED;
    struct rig_param p;
    return l->action == CA_PARAM && control_param_index(r, l, &p) < 0 ? CP_NO_PARAM : CP_NONE;
}

int control_acts(const struct rig *r, const struct control *l, int mode, int global)
{
    int key = l->key;
    int alternate = global ? control_keymode(&r->global, key, mode, 1) == 1 : control_alternate(r, key, mode);
    int lay = !alternate ? 0 : r->alt_keys >> key & 1 ? 2 : 1;
    if (!global && l->when == CW_HOLD && key < CK_KEYS && control_gates(r, key, mode))
        return 0;                           /* a key holding an ADSR's gate has no long press */
    return in_group(l, key, mode, l->when == CW_HOLD, lay);
}

/* the state a stateful link shows: the block's switch, the parameter (or the CC value sent last; none = off)
   nearer its `on` value */
static int link_state(const struct rig *r, const struct control *l)
{
    if (l->action == CA_BLOCK)
        return (r->preset.slot[l->slot].on != 0) != (l->arg == CB_REVERSED);
    int sent = l->action == CA_MIDI ? sent_value(r, l) : 0;
    if (l->action == CA_MIDI && !sent)
        return 0;
    float v = l->action == CA_MIDI ? (float)(sent - 1) : r->preset.slot[l->slot].knobs[l->arg];
    float d_on = v - l->on, d_off = v - l->off;
    return d_on * d_on <= d_off * d_off;
}

static void apply(struct rig *r, const struct control *l, int state)
{
    if (l->action == CA_BLOCK)
        rig_set_on(r, l->slot, state != (l->arg == CB_REVERSED));
    else if (l->action == CA_MIDI)
        send_cc(r, l, state ? l->on : l->off, 1);
    else {
        r->preset_wide++;                   /* a link's values: never captured into a scene */
        rig_knob_set(r, l->slot, l->arg, state ? l->on : l->off);
        r->preset_wide--;
    }
}

/* a link that just runs: a program change, a modulator's tap, or a function / scene for the caller */
static void run_link(const struct control *l, control_run_fn run, void *ctx)
{
    if (l->action == CA_MIDI)
        send_pc(l);
    else if (l->action == CA_MOD)
        mods_tap(l->arg);
    else if (run)
        run(ctx, l);
}

/* press: the state a press flips, which the toggles have no part in */
static int state_of(const struct rig *r, int key, int mode, int hold, int lay, int press)
{
    const struct preset_controls *c = table_of(r, key, mode, hold, lay);
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, hold, lay) && stateful(&c->c[i]) && usable(r, &c->c[i]) &&
            !(press && toggles(&c->c[i])))
            return link_state(r, &c->c[i]);
    return -1;
}

int control_state(const struct rig *r, int key, int mode, int hold)
{
    return state_of(r, key, mode, hold, playing(r, key, mode), 0);
}

/* A link that ran loaded a preset (a PRESET / BANK function): rig_load wrote the new preset's links over
   r->preset.controls. A loop reading that table stops there, or it would run the new preset's links for the same key
   as if they were this press's (a second jump). The global table is not written: its remaining links still run, on
   the preset just loaded (a scene of it, a program change). */
static int table_gone(const struct rig *r, const struct preset_controls *c, uint32_t loads)
{
    return c == &r->preset.controls && r->loads != loads;
}

int control_press(struct rig *r, int key, int mode, int hold, control_run_fn run, void *ctx)
{
    int lay = playing(r, key, mode);
    const struct preset_controls *c = table_of(r, key, mode, hold, lay);
    int state = state_of(r, key, mode, hold, lay, 1), n = 0;
    uint32_t loads = r->loads;
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (!in_group(l, key, mode, hold, lay) || l->when == CW_MOMENT || !usable(r, l))
            continue;
        if (stateful(l))
            apply(r, l, toggles(l) ? !link_state(r, l) : !state);
        else
            run_link(l, run, ctx);
        n++;
        if (table_gone(r, c, loads))
            break;
    }
    return n;
}

/* a while held link that holds a state the scenes keep too: a block or a parameter */
static int scene_held(const struct control *l)
{
    return l->action == CA_BLOCK || l->action == CA_PARAM;
}

/* a while held link on (down) / off, as a performance, not an edit (rig.performing): not written into the scene
   playing, the preset not made modified. Let go while the scenes are in play, a block or a scene parameter goes back
   to the active scene's (whatever the link's OFF value: the scenes may have it otherwise). */
static void hold(struct rig *r, const struct control *l, int down)
{
    const struct preset_scenes *sc = &r->preset.scenes;
    int knob = l->action == CA_PARAM ? control_knob(r, l) : -1;
    int i = !down && knob >= 0 ? preset_scene_param(&r->preset, l->slot, knob) : -1;
    r->performing++;
    if (down || !rig_scene_editing(r) || (l->action != CA_BLOCK && i < 0)) {
        apply(r, l, down);
    } else if (l->action == CA_BLOCK) {
        rig_set_on(r, l->slot, sc->on[sc->active] >> l->slot & 1u);
    } else {
        r->preset_wide++;
        rig_knob_set(r, l->slot, knob, sc->param[i].value[sc->active]);
        r->preset_wide--;
    }
    r->performing--;
}

/* Key's while held links on (down) / off (hold). The key is told down first (r->held_keys): a scene recalled
   meanwhile (by one of its own links, its press, another key, MIDI) puts back what it holds. */
int control_moment(struct rig *r, int key, int mode, int down, control_run_fn run, void *ctx)
{
    int lay = playing(r, key, mode);
    const struct preset_controls *c = table_of(r, key, mode, 0, lay);
    int n = 0, holds = 0;
    uint32_t loads = r->loads, bit = key >= 0 && key < CK_COUNT ? 1u << key : 0;
    if (!down) {                            /* the gates it holds, links or not (the preset or mode may have changed) */
        mods_key_up(key);
        r->held_keys &= ~bit;
    } else if (bit) {
        r->held_keys |= bit;
        r->held_mode[key] = (uint8_t)mode;
    }
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (!in_group(l, key, mode, 0, lay) || l->when != CW_MOMENT || !usable(r, l))
            continue;
        if (l->action == CA_MOD) {
            if (down)
                mods_key(l->arg, key, 1);
        } else if (stateful(l))
            hold(r, l, down);
        else if (down)
            run_link(l, run, ctx);          /* (a function or a scene: as a press would, an edit when it is one) */
        holds |= scene_held(l);
        n++;
        if (table_gone(r, c, loads))
            break;
    }
    if (down && !holds)                     /* nothing a scene could undo (or a preset loaded: rig_load forgot it) */
        r->held_keys &= ~bit;
    return n;
}

void control_moment_held(struct rig *r)
{
    uint32_t keys = r->held_keys;
    if (!keys)
        return;
    r->performing++;
    for (int key = 0; key < CK_COUNT; key++) {
        if (!(keys >> key & 1u))
            continue;
        int mode = r->held_mode[key], lay = playing(r, key, mode);
        const struct preset_controls *c = table_of(r, key, mode, 0, lay);
        for (int i = 0; i < c->count; i++) {
            const struct control *l = &c->c[i];
            if (in_group(l, key, mode, 0, lay) && l->when == CW_MOMENT && scene_held(l) && usable(r, l))
                apply(r, l, 1);
        }
    }
    r->performing--;
}

const struct control *control_first(const struct rig *r, int key, int mode, int hold, int action)
{
    int lay = playing(r, key, mode);
    const struct preset_controls *c = table_of(r, key, mode, hold, lay);
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, hold, lay) && (action == CA_NONE || c->c[i].action == action) &&
            usable(r, &c->c[i]))
            return &c->c[i];
    return 0;
}

int control_count(const struct rig *r, int key, int mode, int hold, int action)
{
    int lay = playing(r, key, mode);
    const struct preset_controls *c = table_of(r, key, mode, hold, lay);
    int n = 0;
    for (int i = 0; i < c->count; i++)
        n += in_group(&c->c[i], key, mode, hold, lay) && (action == CA_NONE || c->c[i].action == action) &&
             usable(r, &c->c[i]);
    return n;
}

int control_gates(const struct rig *r, int key, int mode)
{
    int lay = playing(r, key, mode);
    const struct preset_controls *c = table_of(r, key, mode, 0, lay);
    for (int i = 0; i < c->count; i++)
        if (in_group(&c->c[i], key, mode, 0, lay) && c->c[i].action == CA_MOD && c->c[i].when == CW_MOMENT &&
            usable(r, &c->c[i]))
            return 1;
    return 0;
}

/* ---------------------------------------------------------------- pedals */

#define HEEL 0.02f                          /* below this the pedal is at the heel */

float control_curve(int curve, float x)
{
    x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
    if (curve == CC_SLOW)
        return x * x;
    if (curve == CC_FAST)
        return 1.0f - (1.0f - x) * (1.0f - x);
    return x;
}

int control_knob(const struct rig *r, const struct control *l);

/* a parameter or MIDI out CC link of a pedal / MIDI key at pos 0..1, along its curve: 1 when it is one */
static int sweep(struct rig *r, const struct control *l, float pos)
{
    float v = l->off + (l->on - l->off) * control_curve(l->curve, pos);
    if (midi_cc(l)) {
        send_cc(r, l, v, 0);
        return 1;
    }
    if (l->action != CA_PARAM)
        return 0;
    int knob = control_knob(r, l);
    if (knob >= 0)
        rig_knob_glide(r, l->slot, knob, v);
    return 1;
}

int control_knob(const struct rig *r, const struct control *l)
{
    if (!rig_slot_used(r, l->slot))
        return -1;
    if (l->flags & CF_ORDER)
        return rig_param_knob(r, l->slot, l->arg);
    return l->arg < PRESET_KNOBS ? l->arg : -1;
}

void control_exp(struct rig *r, int key, float pos, uint32_t now)
{
    if (!CK_IS_PEDAL(key))
        return;
    const struct preset_controls *c = control_table(r, key, CM_ALL, 0);
    uint32_t *heel = &r->heel_at[key - CK_EXP1A];
    int at_heel = pos < HEEL;
    if (!at_heel)
        *heel = 0;
    else if (!*heel)
        *heel = now ? now : 1;
    r->performing++;
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (l->key != key || !usable(r, l) || sweep(r, l, pos))
            continue;
        if (l->action == CA_BLOCK && l->arg == 1 && !at_heel)
            rig_set_on(r, l->slot, 1);
    }
    r->performing--;
}

/* a link for one value of its CC, that value received */
SDRAM_FUNC static void exact(struct rig *r, const struct control *l, control_run_fn run, void *ctx)
{
    int knob;
    if (l->action == CA_BLOCK)
        apply(r, l, toggles(l) ? !link_state(r, l) : 1);
    else if (midi_cc(l))
        send_cc(r, l, l->on, 1);
    else if (l->action != CA_PARAM)
        run_link(l, run, ctx);
    else if ((knob = control_knob(r, l)) >= 0)
        rig_knob_glide(r, l->slot, knob, l->on);
}

/* called by the main loop only (ui/midi_control.c) */
SDRAM_FUNC int control_midi(struct rig *r, int cc, int value, control_run_fn run, void *ctx)
{
    int key = CK_MIDI + cc, high = value >= 64, n = 0;
    if (!CK_MIDI_CC_OK(cc))
        return 0;
    const struct preset_controls *c = control_table(r, key, CM_ALL, 0);
    uint32_t loads = r->loads;
    r->performing++;
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (l->key != key || !usable(r, l) || (CONTROL_EXACT(l) && l->curve != value))
            continue;
        if (CONTROL_EXACT(l))
            exact(r, l, run, ctx);
        else if (l->action == CA_MOD)       /* the gate open from 64 up */
            mods_key(l->arg, key, high);
        else if (!sweep(r, l, (float)value / 127.0f)) {
            if (l->action == CA_BLOCK && !(toggles(l) && !high))    /* a toggle: flipped from 64 up, else nothing */
                apply(r, l, toggles(l) ? !link_state(r, l) : high);
            else if (high)
                run_link(l, run, ctx);
            else
                continue;
        }
        n++;
        if (table_gone(r, c, loads))
            break;
    }
    r->performing--;
    return n;
}

int control_exp_tick(struct rig *r, uint32_t now)
{
    const struct preset_controls *c = &r->preset.controls;
    int changed = 0;
    for (int p = 0; p < 3; p++) {
        uint32_t *heel = &r->heel_at[p];
        if (!*heel || now - *heel < AUTO_OFF_MS)
            continue;
        *heel = 0;
        r->performing++;
        for (int i = 0; i < c->count; i++) {
            const struct control *l = &c->c[i];
            if (l->key == CK_EXP1A + p && l->action == CA_BLOCK && l->arg == 1 && rig_slot_used(r, l->slot) &&
                r->preset.slot[l->slot].on) {
                rig_set_on(r, l->slot, 0);
                changed = 1;
            }
        }
        r->performing--;
    }
    return changed;
}

/* the blocks that follow EXP 1's group `key` */
static void group_blocks(struct rig *r, int key, int on)
{
    const struct preset_controls *c = &r->preset.controls;
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (l->key != key || !rig_slot_used(r, l->slot))
            continue;
        int menu = r->preset.slot[l->slot].menu;
        if ((l->action == CA_BLOCK && l->arg == 0) ||
            (l->action == CA_PARAM && (menu == MENU_VOL || menu == MENU_WAH)))
            rig_set_on(r, l->slot, on);
    }
}

void control_exp_group(struct rig *r, int from_key, int to_key)
{
    group_blocks(r, from_key, 0);
    group_blocks(r, to_key, 1);
}

/* ---------------------------------------------------------------- editing */

int control_set_param(const struct rig *r, struct control *l, int k)
{
    struct rig_param p;
    if (rig_param(r, l->slot, k, &p) != 0 || p.def.idx >= PRESET_KNOBS)
        return -1;
    l->action = CA_PARAM;
    l->arg = (uint8_t)p.def.idx;
    l->flags &= (uint8_t)~(CF_ORDER | CF_PC);
    if (CK_SWEEPS(l->key)) {
        l->off = p.def.min;
        l->on = p.def.max;
    } else {
        l->off = p.value;
        l->on = p.value < p.def.max ? p.def.max : p.def.min;
    }
    return 0;
}

int control_add_param(struct rig *r, int key, int modes, int when, int slot, int k)
{
    /* the toe switch, the pedals, MIDI: every mode, pressed; the external footswitches every mode, any press */
    struct control l = { .key = (uint8_t)key, .modes = (uint8_t)(CK_EVERY_MODE(key) ? CM_ALL : modes),
                         .when = (uint8_t)(CK_PRESS_ONLY(key) ? CW_PRESS : when), .action = CA_PARAM, .slot = (int8_t)slot,
                         .curve = CC_LINEAR };
    struct preset_controls *c = &r->preset.controls;
    if (key < 0 || !CK_VALID(key) || control_set_param(r, &l, k) != 0 || preset_control_add(c, &l) != 0)
        return -1;
    return c->count - 1;
}

void control_set_midi(struct control *l, int program)
{
    int channel = l->action == CA_MIDI ? l->slot & 15 : 0;
    l->action = CA_MIDI;
    l->slot = (int8_t)channel;
    l->arg = (uint8_t)(program ? 0 : CK_IS_MIDI(l->key) ? l->key - CK_MIDI : 80);
    l->flags = (uint8_t)((l->flags & CF_ALT) | (program ? CF_PC : 0));
    l->off = 0.0f;
    l->on = 127.0f;
}

SDRAM_FUNC void control_set_exact(struct control *l, int value)
{
    if (!CK_IS_MIDI(l->key))
        return;
    l->when = value < 0 ? CW_PRESS : CW_VALUE;
    l->curve = (uint8_t)(value < 0 ? CC_LINEAR : value > 127 ? 127 : value);
}

int control_param_index(const struct rig *r, const struct control *l, struct rig_param *out)
{
    int knob = l->action == CA_PARAM ? control_knob(r, l) : -1;
    for (int k = 0; knob >= 0 && k < rig_param_count(r, l->slot); k++)
        if (rig_param(r, l->slot, k, out) == 0 && out->def.idx == knob)
            return k;
    return -1;
}

SDRAM_FUNC int control_moment_ok(const struct rig *r, const struct preset_controls *c, const struct control *l)
{
    int key = l->key;
    if (l->when == CW_HOLD || CK_SWEEPS(key) || key == CK_TOE || !CK_VALID(key) || toggles(l))
        return 0;
    if (key >= CK_KEYS)                         /* a pair, the preset's key, an external footswitch */
        return 1;
    if (l->flags & CF_ALT)
        return 0;
    for (int m = CM_PRESET; m <= CM_SCENE; m <<= 1)
        if ((l->modes & m) && !control_edit_alternate(r, c, key, m))
            return 1;
    return 0;
}

SDRAM_FUNC int control_holds(const struct control *l)
{
    return stateful(l) || l->action == CA_MOD;
}

SDRAM_FUNC int control_find_block(const struct rig *r, int key, int slot, int hold, int value)
{
    const struct preset_controls *c = &r->preset.controls;
    int every = CK_EVERY_MODE(key);
    for (int i = 0; i < c->count; i++) {
        const struct control *l = &c->c[i];
        if (l->key == key && l->action == CA_BLOCK && l->slot == slot && !(CONTROL_EXACT(l) && l->curve != value) &&
            (every || ((l->modes & CM_STOMP) && (l->when == CW_HOLD) == (hold != 0))))
            return i;
    }
    return -1;
}

SDRAM_FUNC int control_add_block(struct rig *r, int key, int hold, int slot, int keep)
{
    int every = CK_EVERY_MODE(key), modes = every ? CM_ALL : CM_STOMP;
    int alt = !every && control_alt(r, key, CM_STOMP);
    hold = !every && hold;
    if (key < 0 || !CK_VALID(key) || CK_IS_MOD(key) || !rig_slot_used(r, slot))
        return -1;
    if (keep && control_own_group(r, key, modes, hold, alt) != 0)
        return -1;
    struct control l = { .key = (uint8_t)key, .modes = (uint8_t)modes, .when = (uint8_t)(hold ? CW_HOLD : CW_PRESS),
                         .action = CA_BLOCK, .slot = (int8_t)slot,
                         .arg = (uint8_t)(CK_IS_PEDAL(key) ? 1 : 0),        /* a pedal: on when it moves */
                         .flags = (uint8_t)(alt ? CF_ALT : 0) };
    struct preset_controls *c = &r->preset.controls;
    return preset_control_add(c, &l) == 0 ? c->count - 1 : -1;
}

SDRAM_FUNC int control_add_param_keep(struct rig *r, int key, int modes, int when, int slot, int k)
{
    struct rig_param p;
    if (key < 0 || !CK_VALID(key) || rig_param(r, slot, k, &p) != 0 || p.def.idx >= PRESET_KNOBS)
        return -1;                                  /* what control_add_param would refuse: nothing copied */
    int every = CK_EVERY_MODE(key), hold = !CK_PRESS_ONLY(key) && when == CW_HOLD;
    if (control_own_group(r, key, every ? CM_ALL : modes, hold, 0) != 0)
        return -1;
    return control_add_param(r, key, modes, when, slot, k);
}

int control_find_param(const struct rig *r, int slot, int knob, int from)
{
    const struct preset_controls *c = &r->preset.controls;
    for (int i = from < 0 ? 0 : from; i < c->count; i++)
        if (c->c[i].action == CA_PARAM && c->c[i].slot == slot && control_knob(r, &c->c[i]) == knob)
            return i;
    return -1;
}
