/*
 * 06 Models (browse), in the rounded style (ui/theme.h): choosing the effect of a block, or of an empty slot, in
 * three columns of rows on cards: category (its colour's dot; scrolls with the finger), type (the library's
 * subgroup) and model. Tapping a model loads it at once, so it is heard; below, a line with a hint and the page of
 * the loaded effect's parameters ("2/3 ›"), and the knob dock with those three parameters. With nothing loaded yet
 * the knobs walk category / type / model, and the dock says so. On an amp or a cab of the original's the line is the
 * real gear it is based on (ui/gear.h). The bar: "Add an effect" (a new block) or "Replace the effect", and under it
 * the place (and the effect loaded there).
 *
 * Controls: MENU turns = the model under the cursor (whole category; the white ring), MENU press = load it; knobs
 * 1-3 = the parameters shown, or with nothing loaded category / type / model; EXIT or ‹ = back (the model stays);
 * EFX = the chain tab (not while a favorite's actions are shown).
 * Touch: tap a category, a type or a model (= load); drag a column up / down = scroll; the page button = the next
 * three parameters (round to the first); drag a card of the dock sideways = turn its knob.
 * Clone: the original's captures under "Captures", NAM captures under "NAM" with their rate at the row's end
 * ("48k" and the resampler's icon when they run through it, "44.1k" otherwise).
 * Each column's names take one size: 20 px when every one of them fits its row, else 16 (then "...").
 *
 * Favorites, the first category (model/favorites.h): one list, the browsed block's category first, then by
 * category and name, in the room of the type and model columns (knob 2 jumps between its categories). "+ Save this
 * block as a favorite" first (the name screen), then the favorites, each with its model on the right ("Missing":
 * not on the pedal) and "Default" when it is its model's default. Tap = into the block (or the empty slot), like a
 * model; hold (or MENU held) = its actions in the dock's place: Rename, Update (with this block), Make default /
 * Not default, Delete (tap twice). A model with a default favorite has the star at its row's end: choosing it starts
 * from that favorite.
 *
 * A user IR or a Clone slot that holds something: hold (or MENU held) = Rename and Delete (tap twice), in the same
 * place. The slot is empty from then on; the presets that use it keep it, that block silent until it is written again.
 */
#include "engine/audio_engine.h"
#include "engine/blocks.h"
#include "fw/ir_fs.h"
#include "model/favorites.h"
#include "ui/gear.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/block_pills.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define AVAIL      (UI_W - 2 * UI_GUTTER)
#define LIST_Y     (UI_TOPBAR_H + 2)
#define ROW_H      29
#define LIST_PAD   LIST_COL_PAD
#define VIS        4                        /* rows in view */
#define CAT_X      UI_GUTTER
#define CAT_W      136
#define GRP_X      (CAT_X + CAT_W + UI_GAP)
#define GRP_W      123
#define MOD_X      (GRP_X + GRP_W + UI_GAP)
#define MOD_W      (UI_W - UI_GUTTER - MOD_X)
#define WIDE_W     (UI_W - UI_GUTTER - GRP_X)   /* the favorites: the type column's room too */
#define ROW_R      LIST_COL_END
#define RING       LIST_COL_RING
#define IN_H       (ROW_H - 2 * RING)
#define TEXT_PAD   9
#define DOT        8
#define MARK_GAP   7
#define TAG_GAP    7
#define DOCK_Y     (UI_H - UI_DOCK_H)
#define FOOT_Y     (DOCK_Y - UI_GAP - PILLS_H)
#define LH_12      14
#define ACT_H      36
#define ACT_Y      (DOCK_Y + (UI_DOCK_H - 8 - ACT_H) / 2)
#define ACT_W      ((AVAIL - 3 * UI_GAP) / 4)
#define MAX_GROUPS 24
#define MAX_MODELS 160
#define FAV_TAG_W  110                      /* a favorite's model at its row's right end */
#define ACTIONS    4

enum { ACT_RENAME, ACT_UPDATE, ACT_DEFAULT, ACT_DELETE };
enum { SLOT_RENAME, SLOT_DELETE, SLOT_ACTIONS };
enum { COL_CAT, COL_GRP, COL_MOD, COLS };

/* the favorites as listed (the browsed block's category first), read again when they change */
struct fav_row {
    int16_t key;
    int8_t menu;
    uint8_t flags, missing;
    uint32_t id;
    char name[FAV_NAME_LEN + 1];
};
static struct {
    struct fav_row row[FAVORITES];
    int n;
    int16_t keys[FAVORITES];
    int menus[LIB_MAX_MENUS], nmenus;       /* the categories in the list, in its order */
    int first[LIB_MAX_MENUS];               /* each one's first row */
} fv;                                        /* OCRAM: the SDRAM is full */

/* what a row of a column carries besides its name (widgets/list_col.h): a mark at its left (a category's dot, the
   favorites' star, "+"), at its right a tag (a NAM capture's rate, a favorite's model), the resampler's icon and the
   default favorite's star; and after a favorite's name "Default" */
struct row {
    lv_obj_t *box, *dot, *icon, *dflt, *tag, *rs, *star;
    uint32_t tag_set;                       /* a hash of the tag last given (a cut one holds the dots) */
};

struct column {
    struct list_col list;
    struct row rows[VIS];
};

static struct {
    struct column col[COLS];
    lv_obj_t *acts[ACTIONS], *act_text[ACTIONS];
    struct block_pills pills;               /* the page button alone */
    lv_obj_t *hint;
    struct dock dock;
    int menus[LIB_MAX_MENUS], nmenus;
    int cat_top, grp_top, mod_top;          /* first row shown */
    int follow;                             /* the cursor moved: the next refresh scrolls the type and model
                                               columns to it (a drag only scrolls: the cursor may leave the view) */
    int page;
    int adding;                             /* came for a new block (the title says "Add") */
    /* the category's types and the models of the current one */
    const char *groups[MAX_GROUPS];
    int ngroups, group;
    int16_t models[MAX_MODELS];             /* catalog indices */
    int nmodels;
    /* the columns' sizes (20 or 16 px): measured when their sets change */
    const lv_font_t *font[COLS];
    int font_lang;                          /* the language they were measured in */
    int mod_key;                            /* the model set measured: menu, type, count */
    int fav_font_stale;
    /* favorites */
    int fav;                                /* the favorites are shown */
    int keep_fav;                           /* back from naming one: show them again */
    int fav_cur, fav_top;                   /* cursor and first row (the save row counts) */
    int act, act_sel, act_delete;           /* favorite whose actions are shown (-1 none), the action, Delete asked */
    int slot_act;                           /* the user IR or Clone slot whose actions are shown, -1 none */
    int keep_slot;                          /* back from naming one: the list stays on it */
    int applied;                            /* the favorite last put into the block */
    int menu_down;                          /* MENU pressed, not held yet: it acts on release */
    int wide;                               /* the model column takes the type column's place */
    uint32_t hint_set;
} s SDRAM_BSS;

/* ---------------------------------------------------------------- the catalog by type */

static const char *group_of(int menu, const struct catalog_item *item)
{
    if (menu == MENU_CLONE)                     /* the original's captures, then NAM's (engine/nam_block.c) */
        return block_is_nam(item->block) ? "NAM" : T(MSG_BROWSE_CAPTURES);
    if (menu == MENU_IR)
        return T(MSG_BROWSE_USER);
    if (catalog_is_special(menu))
        return T(MSG_BROWSE_CABS);
    const char *g = item->engine.category;
    return g && g[0] && strcmp(g, "/") != 0 ? g : ui_menu_name(menu);   /* "/" in the library: no type of its own */
}

static int group_index(const char *g)
{
    for (int i = 0; i < s.ngroups; i++)
        if (strcmp(s.groups[i], g) == 0)
            return i;
    return -1;
}

/* the category's types, the type of the cursor, and that type's models */
static void build(struct ui_ctx *ui)
{
    const struct catalog *cat = &ui->rig->cat;
    int n = catalog_count(cat, ui->browse_menu);
    s.ngroups = 0;
    const char *cursor_group = 0;
    for (int k = 0; k < n; k++) {
        struct catalog_item item;
        if (catalog_item(cat, ui->browse_menu, k, &item) != 0)
            continue;
        const char *g = group_of(ui->browse_menu, &item);
        if (group_index(g) < 0 && s.ngroups < MAX_GROUPS)
            s.groups[s.ngroups++] = g;
        if (k == ui->browse_index)
            cursor_group = g;
    }
    if (cursor_group)
        s.group = group_index(cursor_group);
    if (s.group < 0 || s.group >= s.ngroups)
        s.group = 0;
    s.nmodels = 0;
    for (int k = 0; k < n && s.nmodels < MAX_MODELS; k++) {
        struct catalog_item item;
        if (catalog_item(cat, ui->browse_menu, k, &item) == 0 && s.ngroups &&
            strcmp(group_of(ui->browse_menu, &item), s.groups[s.group]) == 0)
            s.models[s.nmodels++] = (int16_t)k;
    }
}

static int loaded_slot(const struct ui_ctx *ui)
{
    return ui->browse_slot >= 0 && rig_slot_used(ui->rig, ui->browse_slot) ? ui->browse_slot : -1;
}

/* the model is the one in the block being browsed for */
static int loaded_here(const struct ui_ctx *ui, int menu, int k)
{
    struct catalog_item item;
    int slot = loaded_slot(ui);
    return slot >= 0 && catalog_item(&ui->rig->cat, menu, k, &item) == 0 && ui->rig->preset.slot[slot].id == item.id;
}

/* the category column: favorites at 0, then the categories */
static int menu_pos(const struct ui_ctx *ui)
{
    if (s.fav)
        return 0;
    for (int i = 0; i < s.nmenus; i++)
        if (s.menus[i] == ui->browse_menu)
            return i + 1;
    return 1;
}

static void fav_load(struct ui_ctx *ui);

static void set_menu(struct ui_ctx *ui, int i)
{
    i = i < 0 ? 0 : i > s.nmenus ? s.nmenus : i;
    s.act = s.slot_act = -1;
    if (i == 0) {
        if (!s.fav) {
            s.fav = 1;
            s.fav_cur = s.fav_top = 0;
            fav_load(ui);
        }
        s.follow = 1;
        ui->rev++;
        return;
    }
    i--;
    if (s.fav) {
        s.fav = 0;
        s.group = -1;
    }
    if (s.menus[i] != ui->browse_menu) {
        ui->browse_menu = s.menus[i];
        ui->browse_index = 0;
        s.group = 0;
        s.grp_top = s.mod_top = 0;
    }
    s.follow = 1;
    ui->rev++;
}

static void set_group(struct ui_ctx *ui, int g)
{
    g = g < 0 ? 0 : g >= s.ngroups ? s.ngroups - 1 : g;
    s.group = g;
    s.slot_act = -1;
    /* the cursor goes to the type's first model */
    int n = catalog_count(&ui->rig->cat, ui->browse_menu);
    for (int k = 0; k < n; k++) {
        struct catalog_item item;
        if (catalog_item(&ui->rig->cat, ui->browse_menu, k, &item) == 0 &&
            strcmp(group_of(ui->browse_menu, &item), s.groups[g]) == 0) {
            ui->browse_index = k;
            break;
        }
    }
    s.mod_top = 0;
    s.follow = 1;
    ui->rev++;
}

static void set_index(struct ui_ctx *ui, int i)
{
    int n = catalog_count(&ui->rig->cat, ui->browse_menu);
    i = i >= n ? n - 1 : i;
    i = i < 0 ? 0 : i;
    if (s.slot_act >= 0) {
        s.slot_act = -1;
        ui->rev++;
    }
    if (i != ui->browse_index) {
        ui->browse_index = i;
        ui->rev++;
    }
    s.follow = 1;
}

/* ---------------------------------------------------------------- favorites */

/* the browsed block, when it can be saved as a favorite */
static int fav_block(const struct ui_ctx *ui)
{
    int slot = loaded_slot(ui);
    return slot >= 0 ? slot : -1;
}

static int fav_save_row(const struct ui_ctx *ui)
{
    return fav_block(ui) >= 0;
}

static int fav_total(const struct ui_ctx *ui)
{
    return fav_save_row(ui) + fv.n;
}

static const struct fav_row *fav_at(const struct ui_ctx *ui, int i)
{
    i -= fav_save_row(ui);
    return i >= 0 && i < fv.n ? &fv.row[i] : 0;
}

static int fav_row_of(const struct ui_ctx *ui, int key)
{
    for (int i = 0; i < fv.n; i++)
        if (fv.row[i].key == key)
            return i + fav_save_row(ui);
    return -1;
}

/* read the favorites again: the browsed block's category first, then by category and name */
static void fav_load(struct ui_ctx *ui)
{
    static struct favorite f;
    int n = favorites_list(fv.keys, FAVORITES), slot = loaded_slot(ui);
    int mine = slot >= 0 ? ui->rig->preset.slot[slot].menu : -1;
    fv.n = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            if (favorites_get(fv.keys[i], &f) != 0 || (f.menu == mine) != (pass == 0))
                continue;
            struct fav_row *r = &fv.row[fv.n++];
            int menu = f.menu, index;
            r->key = fv.keys[i];
            r->menu = f.menu;
            r->flags = f.flags;
            r->id = f.id;
            r->missing = catalog_resolve(&ui->rig->cat, &menu, f.id, &index) != RESOLVE_EXACT;
            memcpy(r->name, f.name, sizeof r->name);
        }
    fv.nmenus = 0;
    for (int i = 0; i < fv.n && fv.nmenus < LIB_MAX_MENUS; i++)
        if (!fv.nmenus || fv.menus[fv.nmenus - 1] != fv.row[i].menu) {
            fv.menus[fv.nmenus] = fv.row[i].menu;
            fv.first[fv.nmenus++] = i;
        }
    s.fav_font_stale = 1;
}

/* the model (menu, id) has a default favorite */
static int fav_default(int menu, uint32_t id)
{
    for (int i = 0; i < fv.n; i++)
        if ((fv.row[i].flags & FAV_DEFAULT) && fv.row[i].menu == menu && fv.row[i].id == id)
            return 1;
    return 0;
}

static void say(uint16_t msg, const char *name)
{
    char text[128];                         /* the longest of the messages in any language, and a name */
    lv_snprintf(text, sizeof text, T(msg), name);
    ui_toast(text);
}

/* the browsed block is chain position pos's: the screens follow it */
static void took_slot(struct ui_ctx *ui, int slot)
{
    ui->browse_slot = slot;
    ui->browse_cell = -1;
    for (int pos = 0; pos < ui->rig->preset.count; pos++)
        if (ui->rig->preset.order[pos] == slot)
            ui->browse_pos = ui->sel = pos;
    ui->edit_row = 0;
}

/* row i: the save row names the block as a new favorite, a favorite goes into the block (or the empty slot) */
static void fav_activate(struct ui_ctx *ui, int i)
{
    static struct favorite f;
    const struct fav_row *row = fav_at(ui, i);
    if (!row) {
        if (fav_save_row(ui) && i == 0) {
            s.keep_fav = 1;
            ui_name_favorite(fav_block(ui), -1);
        }
        return;
    }
    if (favorites_get(row->key, &f) != 0)
        return;
    if (row->missing) {
        say(MSG_FAV_MISSING, f.name);
        return;
    }
    struct rig *rig = ui->rig;
    int key = row->key, slot = loaded_slot(ui), res = -1;
    if (slot >= 0) {
        res = rig_favorite_apply(rig, &f, slot, -1);
    } else if (ui->browse_cell >= 0) {
        res = rig_favorite_apply(rig, &f, -1, ui->browse_cell);
        if (res >= 0)
            took_slot(ui, res);
    } else {
        int menu = f.menu, index = 0;
        if (catalog_resolve(&rig->cat, &menu, f.id, &index) == RESOLVE_EXACT &&
            rig_insert(rig, ui->browse_pos, menu, index) == 0) {
            took_slot(ui, rig->preset.order[ui->browse_pos]);
            res = rig_favorite_apply(rig, &f, ui->browse_slot, -1);
        }
    }
    if (res >= 0) {
        slot = loaded_slot(ui);
        ui->browse_menu = rig->preset.slot[slot].menu;
        ui->browse_index = rig->preset.slot[slot].index;
        s.applied = key;
        s.page = 0;
        fav_load(ui);                       /* the block's category first now */
        s.fav_cur = fav_row_of(ui, key);
        s.follow = 1;
    }
    ui_changed();
}

static void act_open(struct ui_ctx *ui, int i)
{
    const struct fav_row *row = fav_at(ui, i);
    if (!row)
        return;
    s.act = row->key;
    s.act_sel = 0;
    s.act_delete = 0;
    s.fav_cur = i;
    ui->rev++;
}

static void act_close(struct ui_ctx *ui)
{
    s.act = -1;
    s.act_delete = 0;
    ui->rev++;
}

static void act_run(struct ui_ctx *ui, int a)
{
    static struct favorite f, g;
    int key = s.act;
    if (key < 0 || favorites_get(key, &f) != 0) {
        act_close(ui);
        return;
    }
    switch (a) {
    case ACT_RENAME:
        act_close(ui);
        s.keep_fav = 1;
        ui_name_favorite(-1, key);
        return;
    case ACT_UPDATE: {
        int slot = fav_block(ui);
        if (slot < 0 || rig_favorite_of(ui->rig, slot, f.name, &g) != 0)
            return;
        if ((f.flags & FAV_DEFAULT) && g.menu == f.menu && g.id == f.id)
            g.flags |= FAV_DEFAULT;         /* still the model's default */
        say(favorites_put(key, &g) ? MSG_FAV_SAVE_FAILED : MSG_FAV_UPDATED, f.name);
        break;
    }
    case ACT_DEFAULT:
        f.flags ^= FAV_DEFAULT;
        if (favorites_put(key, &f))
            say(MSG_FAV_SAVE_FAILED, f.name);
        else
            say((f.flags & FAV_DEFAULT) ? MSG_FAV_DEFAULT_ON : MSG_FAV_DEFAULT_OFF, f.name);
        break;
    case ACT_DELETE:
        if (!s.act_delete) {
            s.act_delete = 1;               /* asked: a second tap deletes */
            ui->rev++;
            return;
        }
        favorites_delete(key);
        say(MSG_FAV_DELETED, f.name);
        if (s.applied == key)
            s.applied = -1;
        break;
    default:
        return;
    }
    act_close(ui);
    fav_load(ui);
    int total = fav_total(ui);
    if (s.fav_cur >= total)
        s.fav_cur = total - 1;
    ui_changed();
}

/* ---------------------------------------------------------------- a user IR's or a Clone slot's actions */

static int slot_menu(const struct ui_ctx *ui)
{
    return !s.fav && (ui->browse_menu == MENU_IR || ui->browse_menu == MENU_CLONE);
}

__attribute__((noinline, minsize)) static void slot_open(struct ui_ctx *ui, int slot)
{
    char name[IR_FS_NAME_LEN + 1];
    if (!slot_menu(ui) || ir_fs_name(ui->browse_menu == MENU_CLONE, slot, name) != 0)
        return;                             /* nothing stored there */
    set_index(ui, slot);
    s.slot_act = slot;
    s.act_sel = SLOT_RENAME;
    s.act_delete = 0;
    ui->rev++;
}

static void slot_close(struct ui_ctx *ui)
{
    s.slot_act = -1;
    s.act_delete = 0;
    ui->rev++;
}

__attribute__((noinline, minsize)) static void slot_run(struct ui_ctx *ui, int a)
{
    int slot = s.slot_act, clone = ui->browse_menu == MENU_CLONE;
    if (a == SLOT_RENAME) {
        slot_close(ui);
        s.keep_slot = 1;
        if (clone)
            ui_name_clone(slot);
        else
            ui_name_ir(slot);
        return;
    }
    if (a != SLOT_DELETE)
        return;
    if (!s.act_delete) {
        s.act_delete = 1;                   /* asked: a second tap deletes */
        ui->rev++;
        return;
    }
    struct catalog_item item;
    catalog_item(&ui->rig->cat, ui->browse_menu, slot, &item);
    int flash = engine_flash_begin();       /* the audio plays on: nothing in it reads the flash */
    int err = irfs_delete(clone ? IRFS_CLONE : IRFS_USER, slot);
    engine_flash_end(flash);
    rig_rebuild(ui->rig);
    say(err ? MSG_FAV_SAVE_FAILED : MSG_FAV_DELETED, item.name);
    s.mod_key = -1;
    slot_close(ui);
    ui_changed();
}

/* into the chain at once; a new block is placed the first time and replaced from then on */
static void load(struct ui_ctx *ui)
{
    if (loaded_here(ui, ui->browse_menu, ui->browse_index))
        return;                                 /* loading it again would reset its parameters */
    if (ui->browse_slot >= 0) {
        rig_replace(ui->rig, ui->browse_slot, ui->browse_menu, ui->browse_index);
    } else if (ui->browse_cell >= 0) {
        int slot = rig_place(ui->rig, ui->browse_cell, ui->browse_menu, ui->browse_index);
        if (slot >= 0) {
            ui->browse_slot = slot;
            ui->browse_cell = -1;
            for (int pos = 0; pos < ui->rig->preset.count; pos++)
                if (ui->rig->preset.order[pos] == slot)
                    ui->browse_pos = ui->sel = pos;
            ui->edit_row = 0;
        }
    } else if (rig_insert(ui->rig, ui->browse_pos, ui->browse_menu, ui->browse_index) == 0) {
        ui->browse_slot = ui->rig->preset.order[ui->browse_pos];
        ui->sel = ui->browse_pos;
        ui->edit_row = 0;
    }
    s.page = 0;
    ui_changed();
}

/* ---------------------------------------------------------------- touch */

/* a column: tap = the row under the finger, drag = scroll by rows (list_col_touch) */
static void on_cats(struct ui_ctx *ui, const struct gesture *g)
{
    int i = list_col_touch(&s.col[COL_CAT].list, g, &s.cat_top, s.nmenus + 1);
    if (i >= 0)
        set_menu(ui, i);
    else if (i == -2)
        ui->rev++;
}

static void on_groups(struct ui_ctx *ui, const struct gesture *g)
{
    int i = list_col_touch(&s.col[COL_GRP].list, g, &s.grp_top, s.ngroups);
    if (i >= 0)
        set_group(ui, i);
    else if (i == -2)
        ui->rev++;
}

static void on_models(struct ui_ctx *ui, const struct gesture *g)
{
    if (s.fav) {
        if (g->kind == GESTURE_LONG) {
            act_open(ui, s.fav_top + list_col_row_at(&s.col[COL_MOD].list, g->y));
            return;
        }
        int i = list_col_touch(&s.col[COL_MOD].list, g, &s.fav_top, fav_total(ui));
        if (i >= 0) {
            if (s.act >= 0)
                act_close(ui);
            s.fav_cur = i;
            fav_activate(ui, i);
        } else if (i == -2) {
            ui->rev++;
        }
        return;
    }
    if (g->kind == GESTURE_LONG) {
        int k = s.mod_top + list_col_row_at(&s.col[COL_MOD].list, g->y);
        if (k >= 0 && k < s.nmodels)
            slot_open(ui, s.models[k]);
        return;
    }
    int i = list_col_touch(&s.col[COL_MOD].list, g, &s.mod_top, s.nmodels);
    if (i >= 0) {
        set_index(ui, s.models[i]);
        load(ui);
    } else if (i == -2) {
        ui->rev++;
    }
}

static void on_act(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        s.act_sel = g->tag;
        if (s.slot_act >= 0)
            slot_run(ui, g->tag);
        else
            act_run(ui, g->tag);
    }
}

static int param_total(const struct ui_ctx *ui)
{
    int slot = loaded_slot(ui);
    return slot >= 0 ? rig_param_count(ui->rig, slot) : 0;
}

static int pages(const struct ui_ctx *ui)
{
    int n = param_total(ui);
    return n > 3 ? (n + 2) / 3 : 1;
}

static void on_param(struct ui_ctx *ui, const struct gesture *g)
{
    int k = s.page * 3 + g->tag;
    if (g->kind == GESTURE_DRAG && k < param_total(ui))
        ui_param_drag(ui, loaded_slot(ui), k, g);
}

/* the page button: the next three parameters, round to the first */
static void on_page(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    int n = pages(ui);
    s.page = s.page + 1 >= n ? 0 : s.page + 1;
    ui->rev++;
}

/* ---------------------------------------------------------------- drawing helpers */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

/* ---------------------------------------------------------------- creating */

enum { PART_DOT = 1, PART_ICON = 2, PART_TAGS = 4 };   /* what a column's rows carry besides the name */

static void column_create(struct column *c, lv_obj_t *root, int x, int w, gesture_handler fn, int parts)
{
    list_col_create(&c->list, root, x, LIST_Y, w, ROW_H, VIS, fn);
    for (int i = 0; i < VIS; i++) {
        struct row *r = &c->rows[i];
        r->box = c->list.rows[i].box;
        r->tag_set = 0;
        if (parts & PART_DOT) {
            r->dot = theme_box(r->box, TEXT_PAD - RING, (IN_H - DOT) / 2, DOT, DOT, C_QUIET);
            lv_obj_set_style_radius(r->dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_add_flag(r->dot, LV_OBJ_FLAG_HIDDEN);
        }
        if (parts & PART_ICON) {
            r->icon = theme_icon(r->box, &icon_star, C_SECOND);
            lv_obj_set_pos(r->icon, TEXT_PAD - RING - 1, (IN_H - 15) / 2);
            lv_obj_add_flag(r->icon, LV_OBJ_FLAG_HIDDEN);
        }
        if (!(parts & PART_TAGS))
            continue;
        r->dflt = theme_label(r->box, &font_label_14, C_ACCENT, 0);
        lv_obj_add_flag(r->dflt, LV_OBJ_FLAG_HIDDEN);
        r->tag = theme_label(r->box, &font_label_14, C_SECOND, 0);
        lv_label_set_long_mode(r->tag, LV_LABEL_LONG_DOT);
        lv_obj_add_flag(r->tag, LV_OBJ_FLAG_HIDDEN);
        r->rs = theme_icon(r->box, &icon_resample, C_SECOND);
        lv_obj_add_flag(r->rs, LV_OBJ_FLAG_HIDDEN);
        r->star = theme_icon(r->box, &icon_star, C_ACCENT);
        lv_obj_add_flag(r->star, LV_OBJ_FLAG_HIDDEN);
    }
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.wide = 0;                             /* the objects below are laid out narrow */
    column_create(&s.col[COL_CAT], root, CAT_X, CAT_W, on_cats, PART_DOT | PART_ICON);
    column_create(&s.col[COL_GRP], root, GRP_X, GRP_W, on_groups, 0);
    column_create(&s.col[COL_MOD], root, MOD_X, MOD_W, on_models, PART_ICON | PART_TAGS);
    for (int c = 0; c < COLS; c++)
        s.font[c] = 0;
    s.font_lang = -1;
    s.mod_key = -1;
    s.fav_font_stale = 1;

    /* the line over the dock: a hint, the page button at its right */
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    theme_one_line(s.hint, AVAIL - 4);
    lv_obj_set_pos(s.hint, UI_GUTTER + 2, FOOT_Y + (PILLS_H - LH_12) / 2);
    s.hint_set = 0;
    block_pills_create(&s.pills, root, FOOT_Y);
    gesture_bind(s.pills.page, on_page, 0);

    dock_create(&s.dock, root);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_param, i);

    /* a favorite's or a slot's actions, in the dock's place */
    for (int i = 0; i < ACTIONS; i++) {
        lv_obj_t *b = theme_box(root, UI_GUTTER + i * (ACT_W + UI_GAP), ACT_Y, ACT_W, ACT_H, C_SURFACE);
        lv_obj_set_style_radius(b, R_ROUND, 0);
        lv_obj_set_style_border_width(b, RING, 0);
        lv_obj_set_style_border_color(b, rgb(C_SURFACE), 0);
        s.acts[i] = b;
        s.act_text[i] = theme_label(b, &font_body_16, C_PRIMARY, 0);
        lv_obj_center(s.act_text[i]);
        gesture_bind(b, on_act, i);
        lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    }
}

static void enter(struct ui_ctx *ui)
{
    s.nmenus = ui_menus(ui, s.menus);
    s.fav = s.keep_fav;                     /* back from naming a favorite: the favorites again */
    s.keep_fav = 0;
    int keep_slot = s.keep_slot;            /* back from naming a slot: the list as it was */
    s.keep_slot = 0;
    s.act = s.slot_act = -1;
    s.menu_down = 0;
    s.mod_key = -1;
    if (!s.fav && !keep_slot) {
        s.applied = -1;
        s.adding = ui->browse_slot < 0;
    }
    fav_load(ui);
    if (s.fav && s.fav_cur >= fav_total(ui))
        s.fav_cur = fav_total(ui) - 1;
    int slot = loaded_slot(ui);
    if (keep_slot) {
        /* browse_menu and browse_index stay */
    } else if (slot >= 0) {
        ui->browse_menu = ui->rig->preset.slot[slot].menu;
        ui->browse_index = ui->rig->preset.slot[slot].index;
        if (ui->browse_index < 0)                   /* an effect of waveod's not installed */
            ui->browse_index = 0;
    } else if (catalog_count(&ui->rig->cat, ui->browse_menu) < 1) {
        ui->browse_menu = MENU_DRV;
        ui->browse_index = 0;
    }
    s.page = 0;
    s.group = -1;
    s.cat_top = menu_pos(ui) - 1;                   /* the category near the top of its column */
    list_col_keep(&s.cat_top, menu_pos(ui), VIS, s.nmenus + 1);
    s.grp_top = s.mod_top = 0;
    s.follow = 1;                                   /* the loaded model in view */
}

/* ---------------------------------------------------------------- refreshing */

/* the columns' sizes: each the biggest in which all its names fit their rows (measured when the set changes) */
static void fonts(struct ui_ctx *ui)
{
    int lang = i18n_lang;
    if (lang != s.font_lang) {
        s.font_lang = lang;
        s.mod_key = -1;
        s.fav_font_stale = 1;
        int ok = list_col_fits(T(MSG_BROWSE_FAVORITES), CAT_W - LIST_PAD - ROW_R - 2 * TEXT_PAD - 15 - MARK_GAP);
        for (int i = 0; i < s.nmenus && ok; i++)
            ok = list_col_fits(ui_menu_name(s.menus[i]), CAT_W - LIST_PAD - ROW_R - 2 * TEXT_PAD - DOT - MARK_GAP);
        s.font[COL_CAT] = list_col_font(ok);
    }
    /* the types: each category its own set */
    int ok = 1;
    for (int i = 0; i < s.ngroups && ok; i++)
        ok = list_col_fits(s.groups[i], GRP_W - LIST_PAD - ROW_R - 2 * TEXT_PAD);
    s.font[COL_GRP] = list_col_font(ok);
    if (s.fav) {
        if (!s.fav_font_stale)
            return;
        s.fav_font_stale = 0;
        int room = WIDE_W - LIST_PAD - ROW_R - 2 * TEXT_PAD - FAV_TAG_W - TAG_GAP;
        ok = list_col_fits(T(MSG_BROWSE_FAV_SAVE), room + FAV_TAG_W - 15 - MARK_GAP);
        for (int i = 0; i < fv.n && ok; i++) {
            int dflt = fv.row[i].flags & FAV_DEFAULT ? text_w(T(MSG_BROWSE_FAV_DEFAULT_TAG), &font_label_14) + TAG_GAP : 0;
            ok = list_col_fits(fv.row[i].name, room - dflt);
        }
        s.font[COL_MOD] = list_col_font(ok);
        s.mod_key = -1;
        return;
    }
    int key = ui->browse_menu << 16 | s.group << 8 | s.nmodels;
    if (key == s.mod_key)
        return;
    s.mod_key = key;
    ok = 1;
    for (int i = 0; i < s.nmodels && ok; i++) {
        struct catalog_item item;
        int tag = ui->browse_menu == MENU_CLONE ? 48 : 0;       /* room for a capture's rate */
        if (catalog_item(&ui->rig->cat, ui->browse_menu, s.models[i], &item) == 0)
            ok = list_col_fits(item.name, MOD_W - LIST_PAD - ROW_R - 2 * TEXT_PAD - tag - 20);
    }
    s.font[COL_MOD] = list_col_font(ok);
    s.fav_font_stale = 1;
}

static void refresh_cats(struct ui_ctx *ui)
{
    struct column *c = &s.col[COL_CAT];
    int w = CAT_W - LIST_PAD - ROW_R - 2 * RING;
    list_col_clamp(&s.cat_top, VIS, s.nmenus + 1);
    for (int i = 0; i < VIS; i++) {
        struct row *r = &c->rows[i];
        int k = s.cat_top + i;
        show(r->box, k <= s.nmenus);
        if (k > s.nmenus)
            continue;
        int m = k ? s.menus[k - 1] : -1, act = k ? !s.fav && m == ui->browse_menu : s.fav;
        uint32_t col = k ? theme_menu_color(m) : C_ACCENT;
        list_col_paint(&c->list, i, act ? (k ? theme_menu_dim(m) : C_ACCENT_BG) : 0, 0);
        show(r->dot, k != 0);
        show(r->icon, k == 0);
        if (k)
            theme_set_bg(r->dot, col);
        else
            theme_set_icon(r->icon, &icon_star, act ? C_ACCENT : C_SECOND);
        int x = TEXT_PAD - RING + (k ? DOT : 15) + MARK_GAP;
        list_col_name(&c->list, i, s.font[COL_CAT], x, w - x - TEXT_PAD + RING,
                  k ? ui_menu_name(m) : T(MSG_BROWSE_FAVORITES));
        theme_set_color(c->list.rows[i].name, act ? col : C_PRIMARY);
    }
    list_col_thumb(&c->list, s.cat_top, s.nmenus + 1);
}

/* the favorites take the type column's room too (knob 2 still steps through their categories) */
static void layout(int wide)
{
    if (wide == s.wide)
        return;
    s.wide = wide;
    show(s.col[COL_GRP].list.card, !wide);
    list_col_place(&s.col[COL_MOD].list, wide ? GRP_X : MOD_X, wide ? WIDE_W : MOD_W);
}

/* the tag at the row's right end (w = the row's inner width), its text and colour; returns its width */
static int row_tag(struct row *r, int w, int max, const char *text, uint32_t color)
{
    int tw = text_w(text, &font_label_14);
    tw = tw > max ? max : tw;
    show(r->tag, 1);
    lv_obj_set_size(r->tag, tw, LH_12);
    lv_obj_set_pos(r->tag, w - TEXT_PAD + RING - tw, (IN_H - LH_12) / 2);
    uint32_t h = list_col_hash(text);
    if (h != r->tag_set) {
        r->tag_set = h;
        lv_label_set_text(r->tag, text);
    }
    theme_set_color(r->tag, color);
    return tw;
}

/* the model column lists the favorites */
static void refresh_favs(struct ui_ctx *ui)
{
    struct column *c = &s.col[COL_MOD];
    int total = fav_total(ui), slot = loaded_slot(ui), w = WIDE_W - LIST_PAD - ROW_R - 2 * RING;
    if (s.fav_cur >= total)
        s.fav_cur = total - 1;
    if (s.fav_cur < 0)
        s.fav_cur = 0;
    if (s.follow)
        list_col_keep(&s.fav_top, s.fav_cur, VIS, total);
    else
        list_col_clamp(&s.fav_top, VIS, total);
    s.follow = 0;
    const lv_font_t *f = s.font[COL_MOD];
    for (int i = 0; i < VIS; i++) {
        struct row *r = &c->rows[i];
        int j = s.fav_top + i;
        show(r->box, j < total);
        show(r->rs, 0);
        show(r->star, 0);
        if (j >= total)
            continue;
        const struct fav_row *row = fav_at(ui, j);
        int cursor = j == s.fav_cur, acting = row && row->key == s.act;
        if (!row) {                         /* + Save this block as a favorite */
            list_col_paint(&c->list, i, 0, cursor);
            show(r->icon, 1);
            theme_set_icon(r->icon, icons_15[ICON_PLUS], C_ACCENT);
            show(r->dflt, 0);
            show(r->tag, 0);
            int x = TEXT_PAD - RING + 15 + MARK_GAP;
            list_col_name(&c->list, i, f, x, w - x - TEXT_PAD + RING, T(MSG_BROWSE_FAV_SAVE));
            theme_set_color(c->list.rows[i].name, C_ACCENT);
            continue;
        }
        show(r->icon, 0);
        uint32_t col = theme_menu_color(row->menu);
        int on = slot >= 0 && row->key == s.applied;
        list_col_paint(&c->list, i, on ? theme_menu_dim(row->menu) : acting ? C_RAISED : 0, cursor);
        /* its model at the right ("Missing" when it is not on the pedal) */
        char model[32] = "";
        if (row->missing) {
            lv_snprintf(model, sizeof model, "%s", T(MSG_BROWSE_FAV_MISSING));
        } else {
            struct catalog_item item;
            int menu = row->menu, index;
            if (catalog_resolve(&ui->rig->cat, &menu, row->id, &index) == RESOLVE_EXACT &&
                catalog_item(&ui->rig->cat, menu, index, &item) == 0)
                lv_snprintf(model, sizeof model, "%s", item.name);
        }
        int tw = row_tag(r, w, FAV_TAG_W, model, row->missing ? C_ACCENT : on ? col : C_SECOND);
        /* the name, and "Default" after it */
        int x = TEXT_PAD - RING, room = w - x - TEXT_PAD + RING - tw - TAG_GAP;
        int dflt = (row->flags & FAV_DEFAULT) != 0;
        int dw = dflt ? text_w(T(MSG_BROWSE_FAV_DEFAULT_TAG), &font_label_14) : 0;
        int nw = text_w(row->name, f), name_room = room - (dflt ? dw + TAG_GAP : 0);
        nw = nw > name_room ? name_room : nw;
        list_col_name(&c->list, i, f, x, nw, row->name);
        theme_set_color(c->list.rows[i].name, row->missing ? C_QUIET : on ? col : C_PRIMARY);
        show(r->dflt, dflt);
        if (dflt) {
            theme_set_text(r->dflt, T(MSG_BROWSE_FAV_DEFAULT_TAG));
            lv_obj_set_pos(r->dflt, x + nw + TAG_GAP, (IN_H - LH_12) / 2);
        }
    }
    list_col_thumb(&c->list, s.fav_top, total);
}

static void refresh_groups(void)
{
    struct column *c = &s.col[COL_GRP];
    int w = GRP_W - LIST_PAD - ROW_R - 2 * RING;
    if (s.follow)
        list_col_keep(&s.grp_top, s.group, VIS, s.ngroups);
    else
        list_col_clamp(&s.grp_top, VIS, s.ngroups);
    for (int i = 0; i < VIS; i++) {
        struct row *r = &c->rows[i];
        int g = s.grp_top + i;
        show(r->box, g < s.ngroups);
        if (g >= s.ngroups)
            continue;
        int act = g == s.group;
        list_col_paint(&c->list, i, act ? theme_menu_dim(ui_context()->browse_menu) : 0, 0);
        list_col_name(&c->list, i, s.font[COL_GRP], TEXT_PAD - RING, w - 2 * TEXT_PAD + 2 * RING, s.groups[g]);
        theme_set_color(c->list.rows[i].name, act ? theme_menu_color(ui_context()->browse_menu) : C_PRIMARY);
    }
    list_col_thumb(&c->list, s.grp_top, s.ngroups);
}

static void refresh_models(struct ui_ctx *ui)
{
    struct column *c = &s.col[COL_MOD];
    uint32_t col = theme_menu_color(ui->browse_menu), dim = theme_menu_dim(ui->browse_menu);
    int w = MOD_W - LIST_PAD - ROW_R - 2 * RING, cur = 0;
    for (int i = 0; i < s.nmodels; i++)
        if (s.models[i] == ui->browse_index)
            cur = i;
    if (s.follow)
        list_col_keep(&s.mod_top, cur, VIS, s.nmodels);
    else
        list_col_clamp(&s.mod_top, VIS, s.nmodels);
    s.follow = 0;
    for (int i = 0; i < VIS; i++) {
        struct row *r = &c->rows[i];
        int j = s.mod_top + i;
        struct catalog_item item;
        int has = j < s.nmodels && catalog_item(&ui->rig->cat, ui->browse_menu, s.models[j], &item) == 0;
        show(r->box, has);
        show(r->icon, 0);
        show(r->dflt, 0);
        if (!has)
            continue;
        int on = loaded_here(ui, ui->browse_menu, s.models[j]), cursor = s.models[j] == ui->browse_index;
        list_col_paint(&c->list, i, on ? dim : s.models[j] == s.slot_act ? C_RAISED : 0, cursor);
        /* from the right: a NAM capture's rate (with the resampler's icon at 48 kHz), the default's star */
        int right = w - TEXT_PAD + RING;
        enum clone_kind kind = ui->browse_menu == MENU_CLONE ? catalog_clone_kind(&ui->rig->cat, s.models[j])
                                                             : CLONE_ORIGINAL;
        uint32_t ink = on ? col : C_SECOND;
        show(r->rs, kind == CLONE_NAM_48K);
        if (kind == CLONE_ORIGINAL || kind == CLONE_LONG) {
            show(r->tag, 0);
        } else {
            int tw = row_tag(r, w, 40, kind == CLONE_NAM_48K ? "48k" : "44.1k", ink);
            right -= tw + 3;
            if (kind == CLONE_NAM_48K) {
                theme_set_icon(r->rs, &icon_resample, ink);
                lv_obj_set_pos(r->rs, right - 14, (IN_H - 14) / 2);
                right -= 14 + 3;
            }
            right -= TAG_GAP - 3;
        }
        int star = fav_default(ui->browse_menu, item.id);
        show(r->star, star);
        if (star) {
            lv_obj_set_pos(r->star, right - 15, (IN_H - 15) / 2);
            right -= 15 + TAG_GAP;
        }
        list_col_name(&c->list, i, s.font[COL_MOD], TEXT_PAD - RING, right - TEXT_PAD + RING, item.name);
        theme_set_color(c->list.rows[i].name, on ? col : C_PRIMARY);
    }
    list_col_thumb(&c->list, s.mod_top, s.nmodels);
}

__attribute__((noinline, minsize)) static void action(int i, uint16_t text, int on, int delete)
{
    uint32_t bg = delete && s.act_delete ? C_CLIP : C_SURFACE;
    theme_set_bg(s.acts[i], bg);
    theme_set_border(s.acts[i], i == s.act_sel ? C_PRIMARY : bg);
    theme_set_text(s.act_text[i], T(text));
    theme_set_color(s.act_text[i], !on ? C_QUIET : !delete ? C_PRIMARY : s.act_delete ? C_BG : C_CLIP);
}

/* a favorite's or a slot's actions in the dock's place; returns 1 when they show */
static int refresh_actions(struct ui_ctx *ui)
{
    int favs = s.fav && s.act >= 0, slots = !s.fav && s.slot_act >= 0;
    uint16_t del = s.act_delete ? MSG_BROWSE_FAV_DELETE_SURE : MSG_BROWSE_FAV_DELETE;
    for (int i = 0; i < ACTIONS; i++) {
        show(s.acts[i], favs || (slots && i < SLOT_ACTIONS));
        if (slots && i < SLOT_ACTIONS)
            action(i, i == SLOT_DELETE ? del : MSG_BROWSE_FAV_RENAME, 1, i == SLOT_DELETE);
        if (!favs)
            continue;
        int k = fav_row_of(ui, s.act), on = 1;
        const struct fav_row *row = k >= 0 ? fav_at(ui, k) : 0;
        uint16_t text = i == ACT_RENAME ? MSG_BROWSE_FAV_RENAME : i == ACT_UPDATE ? MSG_BROWSE_FAV_UPDATE
                        : i == ACT_DELETE ? del
                        : row && (row->flags & FAV_DEFAULT) ? MSG_BROWSE_FAV_NOT_DEFAULT : MSG_BROWSE_FAV_DEFAULT;
        if (i == ACT_UPDATE && fav_block(ui) < 0)
            on = 0;                         /* no block to take the values from */
        action(i, text, on, i == ACT_DELETE);
    }
    return favs || slots;
}

static void hint_set(const char *text)
{
    uint32_t h = list_col_hash(text);
    if (h != s.hint_set) {
        s.hint_set = h;
        lv_label_set_text(s.hint, text);
    }
}

/* the real gear of the model under the cursor, in the hint's place; returns 1 when it has one */
__attribute__((noinline, minsize)) static int refresh_gear(const struct ui_ctx *ui)
{
    struct catalog_item item;
    char line[80];
    if (s.fav || catalog_item(&ui->rig->cat, ui->browse_menu, ui->browse_index, &item) != 0)
        return 0;
    const char *gear = gear_of(item.id);
    if (!gear)
        return 0;
    lv_snprintf(line, sizeof line, T(MSG_BROWSE_GEAR), gear);
    hint_set(line);
    return 1;
}

/* the line over the dock (a hint, the page button) and the dock: the loaded effect's parameters, or what the knobs
   walk while nothing is loaded */
static void refresh_foot(struct ui_ctx *ui)
{
    int slot = loaded_slot(ui), total = param_total(ui), n = pages(ui);
    int acting = refresh_actions(ui);
    for (int i = 0; i < DOCK_CELLS; i++)
        show(s.dock.cell[i].box, !acting);
    if (s.page >= n)
        s.page = n - 1;
    int right = block_pills_page(&s.pills, s.page, acting ? 1 : n, UI_W - UI_GUTTER);
    show(s.hint, !acting);
    lv_obj_set_width(s.hint, right - UI_GUTTER - 2);
    if (acting)
        return;
    char held[IR_FS_NAME_LEN + 1];
    int holds = slot_menu(ui) && ir_fs_name(ui->browse_menu == MENU_CLONE, ui->browse_index, held) == 0;
    if (!refresh_gear(ui))
        hint_set(s.fav && !fv.n ? "" : T(s.fav ? MSG_BROWSE_HINT_FAVS : holds ? MSG_BROWSE_HINT_SLOTS
                                         : slot < 0 ? MSG_BROWSE_TAP_HINT : MSG_BROWSE_HINT_MODELS));
    if (slot < 0) {                         /* the knobs walk category / type / model */
        uint32_t c = s.fav ? C_ACCENT : theme_menu_color(ui->browse_menu);
        const char *cat = s.fav ? T(MSG_BROWSE_FAVORITES) : ui_menu_name(ui->browse_menu), *grp = "", *mod = "";
        struct catalog_item item;
        if (s.fav) {
            const struct fav_row *row = fav_at(ui, s.fav_cur);
            grp = row ? ui_menu_name(row->menu) : "";
            mod = row ? row->name : "";
        } else {
            grp = s.ngroups ? s.groups[s.group] : "";
            if (catalog_item(&ui->rig->cat, ui->browse_menu, ui->browse_index, &item) == 0)
                mod = item.name;
        }
        dock_set(&s.dock, 0, T(MSG_BROWSE_K_CATEGORY), "", cat, -1, c, 0);
        dock_set(&s.dock, 1, T(MSG_BROWSE_K_TYPE), "", grp, -1, c, 0);
        dock_set(&s.dock, 2, T(MSG_BROWSE_K_MODEL), "", mod, -1, c, 0);
        return;
    }
    uint32_t col = theme_menu_color(ui->rig->preset.slot[slot].menu);
    for (int i = 0; i < DOCK_CELLS; i++) {
        int k = s.page * 3 + i;
        struct rig_param p;
        if (k >= total || rig_param(ui->rig, slot, k, &p) != 0) {
            dock_empty(&s.dock, i);
            continue;
        }
        dock_set(&s.dock, i, p.def.name, "", p.text, ui_param_frac(&p), col, 0);
    }
}

static void refresh(struct ui_ctx *ui)
{
    /* the bar: adding or replacing, and the place (with the effect there) */
    char place[32], note[80], name[32];
    int slot = loaded_slot(ui), cell = slot >= 0 ? ui->rig->preset.route.cell[slot] : ui->browse_cell;
    place[0] = 0;
    if (cell >= 0)
        ui_place_text(ui, cell, place, sizeof place);
    if (!place[0])
        lv_snprintf(place, sizeof place, T(MSG_BROWSE_PLACE), ui->browse_pos + 1);
    if (slot >= 0) {
        ui_slot_name(ui, slot, name, sizeof name);
        lv_snprintf(note, sizeof note, "%s \xC2\xB7 %s", place, name);
    } else {
        lv_snprintf(note, sizeof note, "%s", place);
    }
    top_bar_sub_note(T(s.adding ? MSG_BROWSE_ADD : MSG_BROWSE_REPLACE), note);

    build(ui);
    fonts(ui);
    refresh_cats(ui);
    layout(s.fav);
    if (s.fav)
        refresh_favs(ui);
    else {
        refresh_groups();
        refresh_models(ui);
    }
    refresh_foot(ui);
}

/* ---------------------------------------------------------------- controls */

/* the model cursor through the whole category (the type follows) */
static void step_model(struct ui_ctx *ui, int d)
{
    set_index(ui, ui->browse_index + d);
    s.group = -1;                               /* build() takes the cursor's */
}

/* favorites: MENU turns = the row (the action while they are shown), press = it, held = the row's actions,
   EXIT = close them; knobs as elsewhere (no block: category / the list's category / row) */
static int input_favs(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        if (s.act >= 0) {
            s.act_sel = ((s.act_sel + d) % ACTIONS + ACTIONS) % ACTIONS;
            s.act_delete = 0;
        } else {
            int t = fav_total(ui);
            s.fav_cur = s.fav_cur + d < 0 ? 0 : s.fav_cur + d >= t ? t - 1 : s.fav_cur + d;
            s.follow = 1;
        }
        ui->rev++;
        return 1;
    }
    if ((1u << ev->id) == BTN_MENU && ev->type != IN_TURN) {   /* acts on release: held = the actions instead */
        if (ev->type == IN_PRESS) {
            s.menu_down = 1;
        } else if (ev->type == IN_HOLD) {
            s.menu_down = 0;
            if (s.act < 0)
                act_open(ui, s.fav_cur);
        } else if (ev->type == IN_RELEASE && s.menu_down) {
            s.menu_down = 0;
            if (s.act >= 0)
                act_run(ui, s.act_sel);
            else
                fav_activate(ui, s.fav_cur);
        }
        return 1;
    }
    if (s.act >= 0 && ui_pressed(ev, BTN_EXIT)) {
        act_close(ui);
        return 1;
    }
    if (s.act >= 0 && ui_pressed(ev, BTN_EFX))     /* the actions stay up: not the chain under them */
        return 1;
    if (loaded_slot(ui) < 0) {
        for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
            d = ui_turned(ev, k);
            if (!d)
                continue;
            if (k == ENC_KNOB1) {
                set_menu(ui, menu_pos(ui) + d);
                list_col_keep(&s.cat_top, menu_pos(ui), VIS, s.nmenus + 1);
            } else {
                int t = fav_total(ui), step = d;
                if (k == ENC_KNOB2 && fv.nmenus) {   /* the next / previous category of the list */
                    const struct fav_row *row = fav_at(ui, s.fav_cur);
                    int g = 0;
                    for (int i = 0; i < fv.nmenus; i++)
                        if (row && fv.menus[i] == row->menu)
                            g = i;
                    g = g + d < 0 ? 0 : g + d >= fv.nmenus ? fv.nmenus - 1 : g + d;
                    s.fav_cur = fv.first[g] + fav_save_row(ui);
                    step = 0;
                }
                s.fav_cur = s.fav_cur + step < 0 ? 0 : s.fav_cur + step >= t ? t - 1 : s.fav_cur + step;
                s.follow = 1;
                ui->rev++;
            }
            return 1;
        }
    }
    return 0;
}

/* the user IRs and the Clone slots: MENU acts on release, held = the slot's actions; while they show, MENU turns =
   the action, EXIT closes them */
__attribute__((noinline, minsize)) static int input_slots(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d && s.slot_act >= 0) {
        s.act_sel = ((s.act_sel + d) % SLOT_ACTIONS + SLOT_ACTIONS) % SLOT_ACTIONS;
        s.act_delete = 0;
        ui->rev++;
        return 1;
    }
    if ((1u << ev->id) == BTN_MENU && ev->type != IN_TURN) {
        if (ev->type == IN_PRESS) {
            s.menu_down = 1;
        } else if (ev->type == IN_HOLD) {
            s.menu_down = 0;
            if (s.slot_act < 0)
                slot_open(ui, ui->browse_index);
        } else if (ev->type == IN_RELEASE && s.menu_down) {
            s.menu_down = 0;
            if (s.slot_act >= 0)
                slot_run(ui, s.act_sel);
            else
                load(ui);
        }
        return 1;
    }
    if (s.slot_act >= 0 && ui_pressed(ev, BTN_EXIT)) {
        slot_close(ui);
        return 1;
    }
    return s.slot_act >= 0 && ui_pressed(ev, BTN_EFX);  /* the actions stay up: not the chain under them */
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (s.fav && input_favs(ui, ev))
        return 1;
    if (slot_menu(ui) && input_slots(ui, ev))
        return 1;
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        if (s.fav)
            return 1;
        step_model(ui, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (!s.fav)
            load(ui);
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (!d)
            continue;
        int i = k - ENC_KNOB1, slot = loaded_slot(ui);
        if (slot >= 0) {
            if (s.page * 3 + i < param_total(ui)) {
                rig_param_nudge(ui->rig, slot, s.page * 3 + i, ev->fast);
                ui_changed();
            }
        } else if (i == 0) {
            set_menu(ui, menu_pos(ui) + d);
            list_col_keep(&s.cat_top, menu_pos(ui), VIS, s.nmenus + 1);
        } else if (i == 1) {
            set_group(ui, s.group + d);
        } else {
            int cur = 0;
            for (int j = 0; j < s.nmodels; j++)
                if (s.models[j] == ui->browse_index)
                    cur = j;
            cur += d;
            cur = cur < 0 ? 0 : cur >= s.nmodels ? s.nmodels - 1 : cur;
            if (s.nmodels)
                set_index(ui, s.models[cur]);
        }
        return 1;
    }
    return 0;
}

const struct screen screen_browse = { create, enter, refresh, input, 0, 0 };
