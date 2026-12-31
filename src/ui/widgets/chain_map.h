/*
 * The chain as a map that only shows (it takes no touch), laid like the CHAIN tab's grid: its rows (1 to 3), the
 * split and merge diamonds, each row's ends (a pill for an end of its own: IN, RTN, AUX, OUT, SND; a ring on the
 * wire for an end the mode links), every block lit in its colour while it is on. The footswitch homes show it over
 * their keys (the SCENES tab's CHAIN views, the STOMP tab's CHAIN view).
 *
 *   CHAIN_MAP_SMALL  a block as its category's icon and tag (the SCENES tab's map)
 *   CHAIN_MAP_NAMED  a block as the CHAIN tab's tile: its tag over its effect's name (three rows: the tag alone);
 *                    the STOMP tab's; a chain in one row has the CHAIN tab's larger tiles
 */
#pragma once

#include "lvgl.h"
#include "model/route.h"
#include "ui/widgets/tile.h"

struct ui_ctx;

#define CHAIN_MAP_H 88                      /* three rows fill it, one or two sit in its middle */
#define CHAIN_MAP_JOINTS 4                  /* the mode's split and merge, the third row's */
#define CHAIN_MAP_PTS 10

enum chain_map_style { CHAIN_MAP_SMALL, CHAIN_MAP_NAMED };

struct chain_map_cell {                     /* CHAIN_MAP_SMALL's block */
    lv_obj_t *box, *icon, *text;
};

struct chain_map {
    int style;                              /* enum chain_map_style */
    int rows;                               /* the rows drawn */
    int laid;                               /* what the cells are laid for (0: not yet) */
    struct route_ends e[ROUTE_ROWS];
    lv_obj_t *box;
    lv_obj_t *wire[ROUTE_ROWS];
    lv_point_precise_t pts[ROUTE_ROWS][CHAIN_MAP_PTS];
    uint8_t npts[ROUTE_ROWS];               /* the points each wire was given (0: none yet) */
    lv_obj_t *end[2 * ROUTE_ROWS], *end_text[2 * ROUTE_ROWS];
    union {
        struct chain_map_cell small;
        struct tile_named named;
    } cell[ROUTE_CELLS];
    lv_obj_t *joint[CHAIN_MAP_JOINTS];
    int jx[CHAIN_MAP_JOINTS];
};

/* The map's box at y, UI_W wide and CHAIN_MAP_H high; style: enum chain_map_style. */
void chain_map_create(struct chain_map *m, lv_obj_t *parent, int y, int style);

/* The routing and the blocks as the loaded preset plays them (only what changed is redrawn). */
void chain_map_refresh(struct chain_map *m, struct ui_ctx *ui);
