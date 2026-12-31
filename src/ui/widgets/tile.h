/*
 * A block of the chain as a small rounded tile (the rounded style, ui/theme.h): its category tag in the category's
 * colour on that colour's dark tint while it is on, grey on a sunk ground while it is off.
 *
 * The chain screen's grid uses the named form: the tag over the effect's name when the tile is tall enough (else the
 * tag alone, as on the strip), a ring round a selected one, an empty place as "+" in a dashed frame, and a dashed
 * frame where a carried block would land.
 */
#pragma once

#include "lvgl.h"

#define TILE_NAMED_H 34             /* a named tile this high shows the name under the tag */
#define TILE_WIDE_H  80             /* this high: the name on two lines, and room for a line of the screen's own */
#define TILE_INFO_Y  41             /* that line's top under a name on one line (16 px more under two) */

/* A chain in one row of n places: from one tile to the next, in the width six take (pitch: theirs). */
static inline int tile_wide_pitch(int n, int pitch)
{
    return n > 3 ? 6 * pitch / n : 2 * pitch;
}

struct tile {
    lv_obj_t *box, *text;
    lv_obj_t *track;                /* where a hold bar grows (gesture_bind_hold): inside the rounded corners */
};

void tile_create(struct tile *t, lv_obj_t *parent);

/* Place and size (the tag and the hold track follow). */
void tile_place(struct tile *t, int x, int y, int w, int h);

void tile_set(struct tile *t, const char *text, int menu, int on);

struct tile_named {
    struct tile t;
    lv_obj_t *name, *plus;
    uint32_t dash;                  /* the dashed frame's colour, 0 = none */
    uint32_t name_set;              /* a hash of the name last given (a cut one has the dots in the label's text) */
    int8_t lines;                   /* the lines the name takes (2 in the high form when its words fit) */
    int8_t tall;                    /* the form laid out: 2 the name on two lines, 1 on one, 0 the tag alone, -1 none yet */
};

void tile_named_create(struct tile_named *n, lv_obj_t *parent);
void tile_named_place(struct tile_named *n, int x, int y, int w, int h);

/* A block; ring: a 2 px ring inside its edge in that colour (a selected block), 0 = none. */
void tile_named_set(struct tile_named *n, const char *tag, const char *name, int menu, int on, uint32_t ring);

/* An empty place: "+" in a dashed frame, or with ring (the cursor's) a ring instead of the dashes. */
void tile_named_empty(struct tile_named *n, uint32_t ring);

/* Where a carried block would land: the block as it would be on, in a dashed frame of colour dash. */
void tile_named_ghost(struct tile_named *n, const char *tag, const char *name, int menu, uint32_t dash);

#define TILE_DASH C_EDGE            /* an empty place's dashed frame */

/* A 1 px dashed frame inside a with rounded corners, as the empty tiles have it (other drop targets). */
void tile_dashes(lv_layer_t *layer, const lv_area_t *a, int radius, uint32_t color);
