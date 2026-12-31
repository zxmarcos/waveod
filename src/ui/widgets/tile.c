#include "ui/widgets/tile.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define TRACK_H  2
#define RING     2                  /* a named tile's ring: its border, so its content starts this far in */
#define PAD_X    6                  /* the tag and the name from the edges */
#define PAD_Y    5
#define TAG_LH   14
#define LINE     16                 /* a line of the name in the high form */
#define DASH     3
#define DASH_GAP 3
#define C_DASH   TILE_DASH

void tile_create(struct tile *t, lv_obj_t *parent)
{
    t->box = theme_box(parent, 0, 0, 30, 26, C_SUNK);
    lv_obj_set_style_radius(t->box, R_TILE, 0);
    t->text = theme_label(t->box, &font_tag_15, C_QUIET, 0);
    lv_obj_center(t->text);
    t->track = theme_box(t->box, R_TILE, 0, 1, TRACK_H, C_BG);
    lv_obj_set_style_bg_opa(t->track, LV_OPA_TRANSP, 0);
}

void tile_place(struct tile *t, int x, int y, int w, int h)
{
    lv_obj_set_pos(t->box, x, y);                   /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_size(t->box, w, h);
    int inset = w > 3 * R_TILE ? R_TILE : w / 4;    /* a narrow tile: its corners are smaller */
    lv_obj_set_pos(t->track, inset, h - TRACK_H - 2);
    lv_obj_set_width(t->track, w - 2 * inset);
}

void tile_set(struct tile *t, const char *text, int menu, int on)
{
    theme_set_text(t->text, text);          /* centred since create: LVGL keeps it there as the text changes */
    theme_set_bg(t->box, on ? theme_menu_dim(menu) : C_SUNK);
    theme_set_color(t->text, on ? theme_menu_color(menu) : C_QUIET);
}

/* ---------------------------------------------------------------- the named form (the chain screen's grid) */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void tile_dashes(lv_layer_t *layer, const lv_area_t *a, int r, uint32_t color)
{
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = rgb(color);
    l.width = 1;
    l.dash_width = DASH;
    l.dash_gap = DASH_GAP;
    const int32_t edge[4][4] = {
        { a->x1 + r, a->y1, a->x2 - r, a->y1 }, { a->x1 + r, a->y2, a->x2 - r, a->y2 },
        { a->x1, a->y1 + r, a->x1, a->y2 - r }, { a->x2, a->y1 + r, a->x2, a->y2 - r },
    };
    for (int i = 0; i < 4; i++) {
        l.p1.x = edge[i][0];
        l.p1.y = edge[i][1];
        l.p2.x = edge[i][2];
        l.p2.y = edge[i][3];
        lv_draw_line(layer, &l);
    }
    lv_draw_arc_dsc_t c;                    /* the corners, solid */
    lv_draw_arc_dsc_init(&c);
    c.color = rgb(color);
    c.width = 1;
    c.radius = (uint16_t)r;
    const int32_t corner[4][3] = {
        { a->x1 + r, a->y1 + r, 180 }, { a->x2 - r, a->y1 + r, 270 },
        { a->x2 - r, a->y2 - r, 0 }, { a->x1 + r, a->y2 - r, 90 },
    };
    for (int i = 0; i < 4; i++) {
        c.center.x = corner[i][0];
        c.center.y = corner[i][1];
        c.start_angle = corner[i][2];
        c.end_angle = corner[i][2] + 90;
        lv_draw_arc(layer, &c);
    }
}

static void dash_draw(lv_event_t *e)
{
    struct tile_named *n = lv_event_get_user_data(e);
    lv_area_t a;
    if (!n->dash)
        return;
    lv_obj_get_coords(n->t.box, &a);
    tile_dashes(lv_event_get_layer(e), &a, R_TILE, n->dash);
}

void tile_named_create(struct tile_named *n, lv_obj_t *parent)
{
    tile_create(&n->t, parent);
    lv_obj_add_flag(n->t.track, LV_OBJ_FLAG_HIDDEN);        /* no hold bar: a held block is carried */
    lv_obj_set_style_border_width(n->t.box, RING, 0);
    lv_obj_set_style_border_opa(n->t.box, LV_OPA_TRANSP, 0);
    n->name = theme_label(n->t.box, &font_label_14, C_QUIET, 0);
    lv_label_set_long_mode(n->name, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(n->name, PAD_X - RING, PAD_Y - RING + TAG_LH);
    n->plus = theme_icon(n->t.box, icons_15[ICON_PLUS], C_SECOND);
    lv_obj_center(n->plus);
    lv_obj_add_flag(n->plus, LV_OBJ_FLAG_HIDDEN);
    n->dash = 0;
    n->name_set = 0;
    n->tall = -1;
    lv_obj_add_event_cb(n->t.box, dash_draw, LV_EVENT_DRAW_MAIN_END, n);
}

void tile_named_place(struct tile_named *n, int x, int y, int w, int h)
{
    lv_obj_set_pos(n->t.box, x, y);
    lv_obj_set_size(n->t.box, w, h);
    int tall = h >= TILE_WIDE_H ? 2 : h >= TILE_NAMED_H;
    if (tall != n->tall) {                  /* the form: only when it changes (an alignment always redraws) */
        n->tall = (int8_t)tall;
        if (tall)
            lv_obj_align(n->t.text, LV_ALIGN_TOP_LEFT, PAD_X - RING, PAD_Y - RING);
        else
            lv_obj_center(n->t.text);
    }
    lv_obj_set_pos(n->name, PAD_X - RING, PAD_Y - RING + (tall == 2 ? 18 : TAG_LH));
    lv_obj_set_size(n->name, w - PAD_X - RING - 1, TAG_LH);    /* the name may run up to the ring */
    n->name_set = 0;                        /* another width: cut anew */
}

static void ring_set(struct tile_named *n, uint32_t ring)
{
    lv_opa_t opa = ring ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (lv_obj_get_style_border_opa(n->t.box, 0) != opa)
        lv_obj_set_style_border_opa(n->t.box, opa, 0);
    if (ring)
        theme_set_border(n->t.box, ring);
}

static void dash_set(struct tile_named *n, uint32_t dash)
{
    if (n->dash == dash)
        return;
    n->dash = dash;
    lv_obj_invalidate(n->t.box);
}

/* a name on two lines: too long for one, and no word of it would be broken */
__attribute__((noinline, minsize)) static int name_lines(const char *name, int w)
{
    if (lv_text_get_width(name, (uint32_t)strlen(name), &font_label_14, 0) <= w)
        return 1;
    for (const char *c = name; *c;) {
        uint32_t len = 0;
        while (c[len] && c[len] != ' ')
            len++;
        if (lv_text_get_width(c, len, &font_label_14, 0) > w)
            return 1;
        c += len + (c[len] == ' ');
    }
    return 2;
}

static void fill(struct tile_named *n, const char *tag, const char *name, uint32_t bg, uint32_t tag_color,
                 uint32_t name_color)
{
    show(n->plus, 0);
    show(n->t.text, 1);
    show(n->name, n->tall > 0);
    theme_set_bg(n->t.box, bg);
    theme_set_text(n->t.text, tag);
    theme_set_color(n->t.text, tag_color);
    uint32_t h = 2166136261u;               /* FNV-1a */
    for (const char *c = name; *c; c++)
        h = (h ^ (uint8_t)*c) * 16777619u;
    if (h != n->name_set) {
        n->name_set = h;
        n->lines = (int8_t)(n->tall == 2 ? name_lines(name, lv_obj_get_style_width(n->name, 0)) : 1);
        lv_obj_set_height(n->name, n->lines == 2 ? 2 * LINE : n->tall == 2 ? LINE : TAG_LH);
        lv_label_set_text(n->name, name);
    }
    theme_set_color(n->name, name_color);
}

void tile_named_set(struct tile_named *n, const char *tag, const char *name, int menu, int on, uint32_t ring)
{
    fill(n, tag, name, on ? theme_menu_dim(menu) : C_SUNK, on ? theme_menu_color(menu) : C_QUIET,
         on ? C_PRIMARY : C_QUIET);
    ring_set(n, ring);
    dash_set(n, 0);
}

void tile_named_ghost(struct tile_named *n, const char *tag, const char *name, int menu, uint32_t dash)
{
    fill(n, tag, name, theme_menu_dim(menu), theme_menu_color(menu), C_PRIMARY);
    ring_set(n, 0);
    dash_set(n, dash);
}

void tile_named_empty(struct tile_named *n, uint32_t ring)
{
    show(n->t.text, 0);
    show(n->name, 0);
    show(n->plus, 1);
    theme_set_bg(n->t.box, C_BG);
    ring_set(n, ring);
    dash_set(n, ring ? 0 : C_DASH);
}
