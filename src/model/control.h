/*
 * Footswitch controls at work (the table is fw/preset_format.h's struct preset_controls, the preset's or the
 * global one): what a key does in a footswitch mode. A key's links of one kind of press (CW_PRESS with CW_MOMENT, or CW_HOLD) form a group with one
 * state; the stateful links (blocks, parameters) follow it, the others (functions, scenes) are handed to the
 * caller, which owns the screens.
 */
#pragma once

#include "model/rig.h"

/* The table key's group (hold = the long press group; pedals and MIDI keys: CM_ALL, 0) runs from: the preset's when
   it has a link there (CA_NOTHING too), else the global one (r->global). Every function below goes by it, in the
   function the key plays now (control_alt); control_table_alt names it (alt: the second one). Only the links that
   act count: an ALTERNATE key's press links of that function (its long press and momentary ones do nothing). */
const struct preset_controls *control_table(const struct rig *r, int key, int mode, int hold);
/* A footswitch's own LED / card colour in a mode (CM_SCENE: the scene mode one): the preset's, else the global
   table's, 0 = automatic. alt: its second function's, which is the first one's where a table sets none for it. */
int control_colour(const struct rig *r, int key, int mode, int alt);
/* ... as one table has it. */
int control_table_colour(const struct preset_controls *c, int key, int mode, int alt);
/* The colour array a table keeps for a mode (scene mode its own, preset and stomp mode share one; alt: the second
   function's, where 0 = the first one's). */
uint8_t *control_colours(struct preset_controls *c, int mode, int alt);
/* A footswitch's card name in a mode (alt: its second function's; "" = from its links): in stomp and scene mode the
   preset's, whichever table plays its links; else, and in preset mode, the one of the table whose press links play. */
const char *control_label(const struct rig *r, int key, int mode, int alt);
const struct preset_controls *control_table_alt(const struct rig *r, int key, int mode, int hold, int alt);

/* Whether that group (alt: of the second function) has links and they are the global table's. */
int control_from_global(const struct rig *r, int key, int mode, int hold, int alt);

/* A footswitch's mode (keymode, fw/preset_format.h): whether it is ALTERNATE in `mode` (the preset's table where it
   set it, else the global one's): two functions, held ALT_HOLD_MS to switch (ui/footswitch.c), no long press.
   control_alt: it plays its second function now (ALTERNATE and switched to it, r->alt_keys); the switch stays
   across preset loads, a key FREE in a preset plays its links as they are there. */
int control_alternate(const struct rig *r, int key, int mode);
int control_alt(const struct rig *r, int key, int mode);
void control_alt_flip(struct rig *r, int key);
/* An ALTERNATE key's auto off: the seconds after its last press it goes back to its first function (5, 10, 15, 30
   or 60; 0 = never, or not ALTERNATE). Set where the key's second function is decided (alt_auto, preset_format.h:
   the preset's table where it has KM_SET(mode), else the global one's). control_alt_auto_index: a value of
   seconds as the index alt_auto stores (0 when it is none of them). */
unsigned control_alt_auto(const struct rig *r, int key, int mode);
int control_alt_auto_index(unsigned seconds);
/* Whether the key, playing its second function now, has been left alone (idle_ms since it was last stepped on or
   let go) for its auto off: it goes back to the first function (ui/footswitch.c flips it). */
int control_alt_auto_due(const struct rig *r, int key, int mode, uint32_t idle_ms);
/* Whether an ALTERNATE key may switch now: the function it would go to has links that act here. One without (an
   empty second function) is not switched to: the key would do nothing until held again. */
int control_alt_ready(const struct rig *r, int key, int mode);

/* The global links of key's group in `modes` (one enum control_mode bit; CM_ALL for the keys of every mode; hold:
   the long press group) copied into the preset's table, when that group runs from the global one: a link then
   added to the preset there joins them instead of taking their place. alt: the second function's group. 0, or -1
   = no room for them and the link to come (nothing copied). */
int control_own_group(struct rig *r, int key, int modes, int hold, int alt);

/* Where a group's links come from on a preset (the links screen names it and changes it): the global table (the
   preset has no link there), the preset, or nowhere (the preset has only CA_NOTHING links there: the key does
   nothing, the global links kept out). */
enum control_source { CS_GLOBAL, CS_PRESET, CS_NOTHING };
int control_source(const struct rig *r, int key, int mode, int hold, int alt);
/* That group given another source, all or nothing: 0, -1 = the table is full, 1 = CS_PRESET with nothing to make
   it of (no links kept, none in the global table). To CS_PRESET: the links in kept[] (*nkept of them, then 0) come
   back, else the global ones are copied; from CS_PRESET: its links go to kept[] (CONTROL_MAX entries, *nkept set)
   when given, so turning back loses nothing. A link of other modes too keeps those. */
int control_set_source(struct rig *r, int key, int modes, int hold, int alt, int to, struct control *kept, int *nkept);
/* A link just left that group of the preset (removed by the player): when the group has none left there and the
   global table has links for it, a CA_NOTHING link keeps those out, so what was removed stays removed (the
   group's source brings the global ones back). 1 = one was added. */
int control_keep_out(struct rig *r, int key, int modes, int hold, int alt);
/* The preset's links of that group taken out of `modes` (nothing_only: its CA_NOTHING links alone), the real ones
   copied to out[] (at most max) when given: how many were copied, or taken when out is 0. */
int control_group_take(struct rig *r, int key, int modes, int hold, int alt, int nothing_only, struct control *out,
                       int max);

/*
 * A-D as scene switches (CTRL › the footswitch map's A-D button): footswitch A..D's press (or, hold, long press) in
 * `mode` (one enum control_mode bit) in table c (the preset's or r->global) is scene 1..4 and nothing else; what that
 * kind of press did in c is taken out of that mode, the other kind stays. A key ALTERNATE there is made FREE (an
 * ALTERNATE one has no long press). control_map_scenes: all or nothing, -1 = the table has no room.
 * control_scenes_mapped: all four keys have their scene there. control_unmap_scenes: the scene links of both kinds
 * taken out again; factory (the global table): preset mode's A-D get their preset back, as from the factory, where
 * that leaves a press with nothing. How many kinds of press were mapped.
 */
int control_map_scenes(const struct rig *r, struct preset_controls *c, int mode, int hold);
int control_scenes_mapped(const struct preset_controls *c, int mode, int hold);
int control_unmap_scenes(struct preset_controls *c, int mode, int factory);

/* The links of key's group in table c (the preset's or r->global; hold: the long press group; alt: the second
   function's), CA_NOTHING and links that do nothing included, in table order: how many, the first `max` in out[].
   The key's mode (FREE / ALTERNATE) as r plays it, or (global) as the global table has it (editing it). */
int control_group_links(const struct rig *r, const struct preset_controls *c, int key, int mode, int hold, int alt,
                        int global, const struct control **out, int max);

/* Whether table c sets anything of its own for key in `mode` (an enum control_mode bit; CM_ALL for the keys of
   every mode): any link of the key there, whatever it does, CA_NOTHING and links that do nothing now included
   (a FREE key's CF_ALT links, an ALTERNATE key's long press ones). The global table itself sets nothing of its own
   (c == global: 0). control_preset_sets: the same for preset place `index` (the loaded one as edited, the others
   as stored; an empty place 0); control_presets_own: how many places do (scanning all of them). */
int control_table_sets(const struct preset_controls *c, const struct preset_controls *global, int key, int mode);
int control_preset_sets(const struct rig *r, int index, int key, int mode);
int control_presets_own(const struct rig *r, int key, int mode);

/* Why link l does nothing (control_link_problem): its block's slot is empty (CP_NO_BLOCK), its block's effect is
   not installed (CP_NOT_INSTALLED), its parameter is not found in the block (CP_NO_PARAM), its modulator is not an
   ADSR (CP_NOT_ADSR); CP_NONE when nothing is wrong (CA_NOTHING too: chosen silence). */
enum control_problem { CP_NONE, CP_NO_BLOCK, CP_NOT_INSTALLED, CP_NO_PARAM, CP_NOT_ADSR };
int control_link_problem(const struct rig *r, const struct control *l);

/* Whether link l acts now in `mode`: of the function its key plays (FREE: the links without CF_ALT; ALTERNATE:
   the function switched to, press links only; not a long press link of a key holding an ADSR's gate,
   control_gates). global: the key's mode as the global table has it (editing it). */
int control_acts(const struct rig *r, const struct control *l, int mode, int global);

/* Editing a key's mode in table c (mode = one enum control_mode bit): 1 ALTERNATE, 0 FREE, -1 the global
   table's (a preset that did not set it; global = c is the global table: never -1). */
int control_keymode(const struct preset_controls *c, int key, int mode, int global);
void control_set_keymode(struct preset_controls *c, int key, int mode, int value);

/* Whether key is ALTERNATE in `mode` as edited table c (the preset's or r->global) has it: c's own mode, else the
   global table's. */
int control_edit_alternate(const struct rig *r, const struct preset_controls *c, int key, int mode);

/* functions and scenes of a pressed key, for the UI (footswitch.c) */
typedef void (*control_run_fn)(void *ctx, const struct control *link);

/* The state of key's group (mode = enum control_mode bit, hold = the long press group): 1 / 0, -1 = no
   stateful link. */
int control_state(const struct rig *r, int key, int mode, int hold);

/* A press (hold = the long press group): the group's state flips (a CB_TOGGLE link's block by itself), then the
   functions and scenes run. Returns how
   many links acted. */
int control_press(struct rig *r, int key, int mode, int hold, control_run_fn run, void *ctx);

/* A key going down / up: its momentary links on / off (the functions and scenes among them run on the way
   down). What they hold is not an edit: not written into the scene playing, the preset not made modified; let go
   while the scenes are in play, a block or a scene parameter goes back to the active scene's. Returns how many
   acted. */
int control_moment(struct rig *r, int key, int mode, int down, control_run_fn run, void *ctx);

/* After a scene recall (rig_scene): the blocks and parameters the keys still down hold (r->held_keys) put back over
   the scene's. */
void control_moment_held(struct rig *r);

/* The first link of key's press group (hold: its long press group) in `mode` with this action (CA_NONE = any),
   or 0. */
const struct control *control_first(const struct rig *r, int key, int mode, int hold, int action);

/* How many links of that group have this action (CA_NONE = any). */
int control_count(const struct rig *r, int key, int mode, int hold, int action);

/* Whether key holds an ADSR's gate in `mode` (a momentary CA_MOD link it plays now): such a key has no long press
   (its long press group, the preset's or the global one, is left alone, ui/footswitch.c). */
int control_gates(const struct rig *r, int key, int mode);

/* ---------------------------------------------------------------- pedals */

/* A pedal (CK_EXP1A..CK_EXP2) at position 0..1 (heel..toe), `now` in ms: its parameter links glide to their
   values along their curves; its auto blocks go on when it leaves the heel. */
void control_exp(struct rig *r, int key, float pos, uint32_t now);

/* MIDI control change cc (CK_MIDI_CC_OK) at value 0..127 received: its links act (CK_MIDI in preset_format.h); the
   functions and scenes among them go to run. A link for one value (CONTROL_EXACT) acts each time that value arrives
   and at no other. Returns how many acted. */
int control_midi(struct rig *r, int cc, int value, control_run_fn run, void *ctx);

/* MIDI key link l acts only at `value` of its CC, or (value < 0) at every value again, along a straight curve. */
void control_set_exact(struct control *l, int value);

/* Auto blocks of pedals left at the heel for AUTO_OFF_MS go off. Returns 1 when one did. */
int control_exp_tick(struct rig *r, uint32_t now);

/* EXP 1 changes group: the blocks of the group left that follow it (block links with arg 0, and the wah /
   volume blocks of its parameter links, like the original) go off, those of the new group on. */
void control_exp_group(struct rig *r, int from_key, int to_key);

/* A curve at x in 0..1. */
float control_curve(int curve, float x);

/* The knob position a parameter link moves (CF_ORDER: converted from library order), or -1. */
int control_knob(const struct rig *r, const struct control *link);

/* ---------------------------------------------------------------- editing */

/* Make link (its key and slot set) a parameter link to parameter k (rig_param order) of its block, with the
   default values: a pedal sweeps the whole range heel to toe, a key goes from the value now (OFF) to the other end
   of the range (ON). -1 when the block has no such parameter. */
int control_set_param(const struct rig *r, struct control *link, int k);

/* A new parameter link at the end of the table: key (pedals and the toe switch: every mode, pressed; otherwise in
   `modes`, on `when`) moves parameter k of slot, with the default values. Its index, or -1 (full table, no such
   parameter). */
int control_add_param(struct rig *r, int key, int modes, int when, int slot, int k);

/* Make link a MIDI out link with the default values: a control change (the key's own number for a MIDI key, else
   CC 80) 0 / 127, or program change 0; on channel 1 unless it was a MIDI out link already. */
void control_set_midi(struct control *link, int program);

/* The parameter (rig_param order) a parameter link moves, its definition in *out; -1 = none. */
int control_param_index(const struct rig *r, const struct control *link, struct rig_param *out);

/* The first parameter link from table index `from` on that moves knob position `knob` of slot, or -1. */
int control_find_param(const struct rig *r, int slot, int knob, int from);

/* Whether link l of table c (the preset's or r->global) may be a momentary one (CW_MOMENT, or CW_PRESS again): a
   press link of a key with a long press that plays it, i.e. a FREE footswitch, a pair, the preset's key or an
   external footswitch; not a long press link, the toe switch, a pedal, a MIDI CC, a modulator, a CB_TOGGLE
   one, nor a link of an ALTERNATE key's functions (they play press links only). */
int control_moment_ok(const struct rig *r, const struct preset_controls *c, const struct control *l);

/* Whether a momentary link holds something while the key is down (a block, a parameter, a MIDI CC out, a
   modulator's gate) rather than acting once on the way down (a function, a scene, a program change). */
int control_holds(const struct control *l);

/* The assign screen's block links (a footswitch: its press group, or held its long press, in stomp mode; the toe
   switch, the pedals, the external footswitches and MIDI: every mode, pressed). control_find_block: the preset's
   first link of key switching slot there (hold: the long press one; a MIDI key's link for one value of its CC only when
   that is `value`), or -1. control_add_block: a new one at the end
   of the table (a pedal: on when it moves; a key playing its second function: that function's), keep = the group's
   global links copied in first (control_own_group) so the key goes on doing them too; its index, or -1 (a full
   table, no block there: nothing written). */
int control_find_block(const struct rig *r, int key, int slot, int hold, int value);
int control_add_block(struct rig *r, int key, int hold, int slot, int keep);

/* control_add_param with the group's global links copied in first (control_own_group, the first function's), all or
   nothing: its index, or -1 (a full table, no such parameter: nothing written). */
int control_add_param_keep(struct rig *r, int key, int modes, int when, int slot, int k);
