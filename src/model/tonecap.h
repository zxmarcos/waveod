/*
 * The tone capture wizard's chain (Settings > Tone Capture, the Stomp and Amp modes): what it builds on the preset
 * while it measures, and what it leaves there when the capture is applied. The Guitar mode (F3) builds no chain: its
 * two takes are the pedal's input, so applying one only inserts the capture at the head of the preset
 * (tonecap_apply_guit below).
 *
 * The measurement compares the source model's output with the FX return, which carries the real pedal's answer to
 * the same input. For that the SEND must carry exactly what enters the source:
 *
 *   guitar -> ... -> [SND] -> [source] -> ... -> outputs          SEND -> real pedal -> RETURN
 *
 * so a SND block goes at the HEAD of the chain and the source model right after it, the preset's own blocks
 * shifting along: the SEND then carries the guitar itself, not what an effect before it made of it. The blocks
 * after the source cannot reach the SEND (it is behind them), and a chain without room for the two of them is
 * refused before anything is placed (the player frees two blocks, the manual's way).
 *
 * Applying a finished capture turns that chain into the one a preset plays: the SND goes away, the source keeps its
 * place and its measured knobs, and the capture's Clone item follows it with its Gain at 100 (the Clone entry's
 * default of 50 would leave the block half dry, so the clone would never be heard alone) and its Volume at the
 * header's measured level trim (the block's LEVEL curve inverse, within the LEVEL knob's −24..+12 dB), so the
 * clone's loudness is the real rig's. The
 * tone bands start neutral at 50: the capture is the correction, not a taste.
 *
 * Everything here goes through the rig's own edits (rig_place / rig_insert / rig_remove / rig_param_set), so the
 * running chain follows, the preset counts as edited and the PC editor hears about it.
 */
#pragma once

#include "fw/tcap_format.h"
#include "model/rig.h"

/* The chain position (in preset.order) of `slot`, or -1. */
int tonecap_position(const struct rig *r, int slot);

/* The wizard's chain, as tonecap_build_source leaves it: `source_slot` is right after the SND block. 0 = it is,
   -1 = that block is not there (or not after a SND). Either output may be 0. */
int tonecap_chain(const struct rig *r, int source_slot, int *send_pos, int *source_pos);

/* Build the wizard's chain for the source (`menu` MENU_DRV or MENU_AMP, `index` in it): the SND first and the
   source right after it, the preset's blocks shifted along. Returns the source's slot (0..PRESET_SLOTS-1), or -1
   with the preset untouched (no such item, no room for two more blocks, a placement that came out wrong). */
int tonecap_build_source(struct rig *r, int menu, int index);

/* Turn the wizard's chain into the capture's own: the SND removed, the source at `source_slot` taking the header's
   knobs, and the Clone item of bank slot `slot` inserted right after it with Gain 100. Returns the capture block's
   slot, or -1 (nothing changed) when the chain is not the wizard's or the Clone item cannot be placed (the bank slot
   has no record). */
int tonecap_apply(struct rig *r, int source_slot, int slot, const struct tcap_header *h);

/* The Guitar mode's apply: the capture's Clone item of bank slot `slot` at the HEAD of the chain (position 0), the
   first thing the instrument meets, because the capture corrects the instrument at the input - there is no source
   model and no SEND in this mode, and the wizard's temporary chain is never built. The item is set as in
   tonecap_apply: Gain 100 (the clone alone), Volume from the header's level trim (the block's LEVEL curve, clamped
   to its -24..+12 dB) and the three tone bands neutral. Every block the preset had shifts one place along; the
   preset counts as edited (rig_insert does that), so SAVE keeps it and leaving the wizard does not give it back.
   Returns the capture block's slot, or -1 with the preset untouched (no such bank slot, no room for one more
   block). */
int tonecap_apply_guit(struct rig *r, int slot, const struct tcap_header *h);

/* The TCAP record's mode for a capture mode (engine/capture.h's CAP_GUIT / CAP_STOMP / CAP_AMP), or -1 for the
   Cabinet / IR, which has no tone-capture mode (its result is an IR, not a 512-tap correction). */
int tonecap_header_mode(int capture_mode);

/* The first preset place that holds nothing (PRESET_EMPTY), or -1 when every place is taken. */
int tonecap_free_preset(const struct rig *r);
