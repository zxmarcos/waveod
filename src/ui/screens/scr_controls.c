/*
 * A key's links (a card of the footswitch map, scr_control_map.c; the EXP button; a stomp card held): what a
 * footswitch does in a footswitch mode, or what the toe switch, the expression pedals and a MIDI CC move, as the
 * preset's control table (fw/preset_format.h, model/control.c); where each link goes is chosen on the destination
 * screen (scr_target.c). The rounded style (ui/theme.h), the design's boards 2, 4, 7 and 9.
 *
 * Bar: the key ("Switch B"); at the right what the key's group is now ("Blues OD is on", "On" when the room is short),
 * on the global table Done, and left of it the mode edited: on a footswitch or a pair the three modes as segments (a
 * tap = that mode, the same key), on the preset's key, the toe switch, MIDI and EXT a line under the key ("In
 * Presets mode", "In every mode"); on a pedal the pedals as segments and the side in use.
 * A card of rows, a kind of press each, its links as chips (a dot in the block's colour, the name, what it does):
 *   Press, Hold               a FREE footswitch (A..D, BANK -/+), a pair, the preset's key, EXT FS 1 / 2; a link
 *                             while the key is down is a Press chip saying "while held"
 *   Press, Second             an ALTERNATE footswitch (two functions, held 2 s to switch: ui/footswitch.c); the
 *                             first function's long press and while-down links show grey, off (kept, removable)
 *   Side A, Side B / Moves    a pedal (EXP 1's two sides, EXP 2); Moves: a MIDI CC
 *   Press                     the toe switch
 * Each row: a round "+" (a new link on the destination screen; an empty row says "Add an action"), and on a preset
 * where its links come from (the scope pill): Every preset, This preset or Nothing here; its sheet chooses
 * (control_set_source; nothing is written until an option is taken; the preset's links of a group turned away are
 * kept while the screen stays on the key, so turning back loses none). A group the global table has nothing for
 * has a quiet pill (nothing to choose). The sheet's last row edits the global table instead: "Editing every
 * preset", with how many presets keep their own setup (counted a few presets per tick) and a way back.
 * Under the card a hint (why Press acts when the foot is lifted), then rows that open a sheet or a screen:
 * Second function (FREE / ALTERNATE, or as every preset), Name and colour (the card's name, the LED colour; scene
 * mode its own), on an ALTERNATE key Second name and colour (the second function's; no colour = the first one's), on
 * a pedal its toe switch's links and Calibrate. A MIDI CC's screen: the dock's Controller card,
 * knob 1 steps the CC, MENU press or a tap listens for the next CC received (EXIT stops).
 *
 * MENU turns = the cursor (chips, "+", the pill, the rows), MENU press = open (a chip on the destination screen),
 * MENU hold = remove the chip; EFX = the chain tab (a sheet: closes it); EXIT / CTRL / ‹ = back (out of the global
 * table or the toe switch first). Touch: tap a chip or a row to select it, again to open it; hold a chip = remove it;
 * "+" and the pill open at once; a mode's segment = that mode; drag up / down = scroll. The footswitches and pedals
 * play meanwhile.
 * Changes are part of the preset (EDITADO) and saved with it; on the global table they are stored when the
 * control screens are left. A global link opened on a preset is opened on a copy of its group that stays only if
 * something is changed there (ui_ctl_peek); removing one takes it out of this preset (the rest of its group
 * copied). The last link of a group the global table has links for leaves a CA_NOTHING link, so what was removed
 * stays removed (the pill brings the global ones back).
 */
#include "model/control.h"
#include "model/param_format.h"
#include "platform/sdram.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/sheet.h"
#include "ui/widgets/tile.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define CARD_X     UI_GUTTER
#define CARD_W     (UI_W - 2 * UI_GUTTER)
#define TOP        2                        /* the page's first card under the bar */
#define GAP        7                        /* between cards */
#define ROW_H      46                       /* a row of chips */
#define LINE_H     42                       /* a row that opens something */
#define BANNER_H   30
#define LABEL_X    12
#define LABEL_MIN  44
#define LABEL_MAX  90
#define CHIP_H     30
#define CHIP_PAD   11
#define CHIP_GAP   8
#define CHIP_MAX   240                      /* a chip's widest */
#define MORE_W     36                       /* how many chips more ("+3") */
#define DOT        8
#define DOT_GAP    6
#define RING       2                        /* the cursor's ring: a chip's border, its content inside */
#define PLUS       12                       /* the "+" drawn in the round button */
#define PLUS_S     10                       /* ... and in "Add an action" */
#define PILL_PAD   6
#define CHEVRON    12
#define HINT_H     14                       /* the labels' line as laid out (font_label_14's own: 16) */
#define LH_14      17
#define CHIPS      6                        /* chip objects a row shows at most */
#define ROWS       2
#define LINES      5
#define SCAN_STEP  4                        /* places counted per tick (Editing every preset) */
#define SCROLL_PAD 6

/* the sheets: options with a sentence, rows that open something, the colour swatches */
#define OPT_H      50
#define OPTS       4
#define RADIO      22
#define SWATCHES   8
#define SW_H       36
#define SW_AUTO_W  96
#define SW_W       44
#define SW_GAP     6
#define SH_ITEMS   (OPTS + 1 + SWATCHES)    /* the options, the row that opens something, the swatches */

/* touch tags */
#define T_CHIP     0                        /* + row * 16 + chip object */
#define T_ADD      12                       /* + row * 16 */
#define T_PILL     13
#define T_MORE     14                       /* + row * 16 */
#define T_LINE     40                       /* + line */
#define T_PAGE     50
#define T_DOCK     51
#define T_SHEET    60                       /* + sheet item */
#define T_OUTSIDE  90

/* what the cursor is on: a kind, its row (or line) and the chip's index in the row */
enum { IK_CHIP = 1, IK_ADD, IK_PILL, IK_LINE, IK_CTRL };
#define ITEM(kind, row, k) ((kind) << 12 | (row) << 8 | (k))
#define I_KIND(i)  ((i) >> 12)
#define I_ROW(i)   ((i) >> 8 & 15)
#define I_K(i)     ((i) & 255)
#define ITEMS      (1 + ROWS * (CONTROL_MAX + 2) + LINES + 1)

/* the rows that open something */
enum { L_SECOND, L_AUTO, L_NAME, L_NAME2, L_TOE, L_CAL, L_ONLY };

/* the sheets */
enum { SH_NONE, SH_SCOPE, SH_SECOND, SH_NAME, SH_NAME2 };     /* SH_NAME2: the second function's name and colour */

/* off: why a link does nothing (it stays, removable) */
enum { OFF_NO, OFF_SECOND, OFF_GATE };

struct item {
    uint8_t idx;                            /* table index (the edited table, or r->global for a global link) */
    uint8_t global;                         /* the global table's, shown on a preset */
    uint8_t off;                            /* OFF_* */
};

struct row {
    int key, hold, alt;                     /* its group (control_source) */
    uint16_t label;                         /* MSG_* */
    int n;
    struct item it[CONTROL_MAX];
};

struct chip {
    lv_obj_t *box, *dot, *name, *what;
    uint32_t name_set, what_set;
};

struct row_objs {
    lv_obj_t *label, *strip, *line;         /* line: the separator above it */
    struct chip chip[CHIPS];
    lv_obj_t *add, *add_h, *add_v;          /* the round "+" */
    lv_obj_t *empty, *empty_h, *empty_v, *empty_text;   /* "Add an action" */
    lv_obj_t *pill, *pill_text, *pill_chev;
    lv_obj_t *more, *more_text;              /* chips out of the strip */
    uint8_t empty_dash;
};

struct line_objs {
    lv_obj_t *box, *name, *value, *dot, *chev, *sep;
    uint32_t value_set;
};

struct opt_objs {
    lv_obj_t *box, *radio, *check, *title, *sub, *sep;
};

static struct {
    lv_obj_t *page, *body;
    lv_obj_t *card, *card2, *card3;         /* the rows; the rows that open something; Change it only here */
    lv_obj_t *banner, *banner_text, *banner_count;
    lv_obj_t *hint;
    uint32_t hint_set;
    struct row_objs ro[ROWS];
    struct line_objs lo[LINES];
    struct dock dock;
    int page_h, scroll, content_h, drag_base;
    /* the key */
    int key;                                /* enum control_key */
    int mode;                               /* enum control_mode bit edited */
    int alternate;                          /* the key is ALTERNATE in that mode (two functions) */
    int global;                             /* editing the global table */
    int global_entry;                       /* ... as the screen was opened (back restores it) */
    int from_sheet;                         /* the global table entered from a scope sheet: Done comes back */
    int ret_key;                            /* the toe switch opened from its pedal: back to it, else -1 */
    struct row rows[ROWS];
    int nrows;
    int lines[LINES], nlines;
    int obj_line[LINES];                    /* the line each object shows (-1: none) */
    int chip_max;                           /* the row being drawn: a chip's widest */
    /* the preset's links of a group turned to another source: back with it (per row: press, hold, second) */
    struct control kept[3][CONTROL_MAX];
    int nkept[3], kept_key, kept_mode;
    uint32_t kept_loads;
    /* the cursor */
    int order[ITEMS], norder;
    int cur;                                /* ITEM(...) */
    int follow;                             /* the cursor moved: the next refresh scrolls to it */
    int first[ROWS];                        /* a row's first chip shown */
    int item_y[ITEMS], item_h[ITEMS];       /* where each item of order[] is in the body */
    /* the sheet */
    struct sheet sh;
    struct opt_objs opt[OPTS + 1];          /* the options, then the row that opens something */
    lv_obj_t *opt_val;
    lv_obj_t *sw[SWATCHES], *sw_check[SWATCHES], *sw_auto;
    lv_obj_t *sh_note;
    int sheet, sh_row, sh_sel, sh_n;        /* SH_*, its row (SH_SCOPE), the cursor, its items */
    uint8_t sh_kind[SH_ITEMS];              /* per item: 0 option, 1 the row that opens, 2 a swatch */
    uint8_t sh_val[SH_ITEMS];               /* ... its value (an enum control_source, a keymode + 1, a colour) */
    /* Editing every preset: how many presets keep their own setup */
    int scan_at, scan_count, scan_key, scan_mode, scan_on;
    uint32_t scan_loads;
    /* MIDI: listening for a CC */
    int listening;
    float last_pos;
    uint32_t loads;
} s SDRAM_BSS;

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void pos(lv_obj_t *o, int x, int y)
{
    if (lv_obj_get_style_x(o, 0) != x)
        lv_obj_set_x(o, x);
    if (lv_obj_get_style_y(o, 0) != y)
        lv_obj_set_y(o, y);
}

static void size(lv_obj_t *o, int w, int h)
{
    if (lv_obj_get_style_width(o, 0) != w)
        lv_obj_set_width(o, w);
    if (lv_obj_get_style_height(o, 0) != h)
        lv_obj_set_height(o, h);
}

/* a label that may end in "...": set only when the text is not the one set last */
static void set_kept(lv_obj_t *l, uint32_t *set, const char *t)
{
    uint32_t h = list_col_hash(t);
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, t);
    }
}

/* a box's ground and its 2 px border the same (or white: the cursor) */
static void ring(lv_obj_t *b, uint32_t bg, int on)
{
    theme_set_bg(b, bg);
    theme_set_border(b, on ? C_PRIMARY : bg);
}

/* ---------------------------------------------------------------- the key */

static struct preset_controls *table(struct ui_ctx *ui)
{
    return ui_ctl_table(ui);
}

static int key_modes(int key)
{
    return key >= CK_TOE ? CM_ALL : s.mode;         /* the toe switch, the pedals, MIDI, EXT: every mode */
}

/* the keys this screen shows: footswitches and pairs, the active preset's key (preset mode only, not global), the
   toe switch, the pedals, the MIDI CCs, EXT; not the modulators (scr_mods.c) */
static int key_ok(int mode, int key)
{
    return key >= 0 && CK_VALID(key) && (key != CK_AGAIN || (mode == CM_PRESET && !s.global)) && !CK_IS_MOD(key);
}

static int pedal1(void)
{
    return s.key == CK_EXP1A || s.key == CK_EXP1B;
}

/* a footswitch with a card of its own: Second function, Name and colour */
static int has_card(void)
{
    return s.key < CK_KEYS;
}

/* a key with a long press (a row for it): footswitches, pairs, the preset's key, EXT */
static int has_hold(int key)
{
    return key < CK_TOE || CK_IS_EXT(key);
}

/* ---------------------------------------------------------------- links */

/* link l belongs to row w (its key, its function; a FREE key: press and while held / long press; an ALTERNATE
   key's row: all of the function's, those not pressed off) */
static int in_row(const struct row *w, const struct control *l, int alternate)
{
    if (l->key != w->key || !(l->modes & key_modes(w->key)))
        return 0;
    if (((l->flags & CF_ALT) != 0) != (w->alt != 0))
        return 0;
    if (alternate || !has_hold(w->key))
        return 1;
    return w->hold ? l->when == CW_HOLD : l->when != CW_HOLD;
}

/* the global links of a group (as the preset plays it) before global link `upto` (-1: all) */
static int global_links(struct ui_ctx *ui, int key, int hold, int alt, int upto)
{
    static const struct control *g[CONTROL_MAX] SDRAM_BSS;
    const struct preset_controls *gt = &ui->rig->global;
    int n = control_group_links(ui->rig, gt, key, key_modes(key), hold, alt, 0, g, CONTROL_MAX), at = 0;
    if (upto < 0)
        return n;
    for (int i = 0; i < n && i < CONTROL_MAX; i++)
        at += g[i] - gt->c < upto;
    return at;
}

static void row_init(struct row *w, int key, int hold, int alt, uint16_t label)
{
    w->key = key;
    w->hold = hold;
    w->alt = alt;
    w->label = label;
    w->n = 0;
}

/* the rows' links: the edited table's (CA_NOTHING is no chip: the pill says it), then on a preset the global ones of
   a group it has no links in */
static void collect(struct ui_ctx *ui)
{
    struct rig *r = ui->rig;
    const struct preset_controls *c = table(ui), *g = &r->global;
    s.global = ui->ctl_global;
    s.alternate = s.key < CK_KEYS && control_edit_alternate(r, c, s.key, s.mode);
    s.nrows = 0;
    if (CK_IS_PEDAL(s.key) && s.key != CK_EXP2) {
        row_init(&s.rows[s.nrows++], CK_EXP1A, 0, 0, MSG_CTLKEY_SIDE_A);
        row_init(&s.rows[s.nrows++], CK_EXP1B, 0, 0, MSG_CTLKEY_SIDE_B);
    } else if (s.key == CK_EXP2 || CK_IS_MIDI(s.key)) {
        row_init(&s.rows[s.nrows++], s.key, 0, 0, MSG_CTLKEY_MOVES);
    } else if (s.key == CK_TOE) {
        row_init(&s.rows[s.nrows++], s.key, 0, 0, MSG_CTLKEY_PRESS);
    } else {
        row_init(&s.rows[s.nrows++], s.key, 0, 0, MSG_CTLKEY_PRESS);
        if (s.alternate)
            row_init(&s.rows[s.nrows++], s.key, 0, 1, MSG_CTLKEY_SECOND);
        else
            row_init(&s.rows[s.nrows++], s.key, 1, 0, MSG_CTLKEY_HOLD);
    }
    int gate = !s.global && s.key < CK_KEYS && control_gates(r, s.key, s.mode);
    for (int k = 0; k < s.nrows; k++) {
        struct row *w = &s.rows[k];
        int alternate = s.alternate && w->key == s.key;
        for (int i = 0; i < c->count && w->n < CONTROL_MAX; i++) {
            const struct control *l = &c->c[i];
            if (!in_row(w, l, alternate) || (l->action == CA_NOTHING && !s.global))
                continue;                           /* a preset's NOTHING: its pill says it */
            struct item *it = &w->it[w->n++];
            it->idx = (uint8_t)i;
            it->global = 0;
            it->off = alternate && l->when != CW_PRESS ? OFF_SECOND
                    : gate && l->when == CW_HOLD && !alternate ? OFF_GATE : OFF_NO;
        }
        if (s.global || control_source(r, w->key, key_modes(w->key), w->hold, w->alt) != CS_GLOBAL)
            continue;
        static const struct control *gl[CONTROL_MAX] SDRAM_BSS;
        int n = control_group_links(r, g, w->key, key_modes(w->key), w->hold, w->alt, 0, gl, CONTROL_MAX);
        for (int i = 0; i < n && i < CONTROL_MAX && w->n < CONTROL_MAX; i++) {
            struct item *it = &w->it[w->n++];
            it->idx = (uint8_t)(gl[i] - g->c);
            it->global = 1;
            it->off = gate && w->hold ? OFF_GATE : OFF_NO;
        }
    }
    s.nlines = 0;
    if (has_card()) {
        s.lines[s.nlines++] = L_SECOND;
        if (s.alternate)
            s.lines[s.nlines++] = L_AUTO;
        s.lines[s.nlines++] = L_NAME;
        if (s.alternate)
            s.lines[s.nlines++] = L_NAME2;
    }
    if (pedal1())
        s.lines[s.nlines++] = L_TOE;
    if (CK_IS_PEDAL(s.key))
        s.lines[s.nlines++] = L_CAL;
    if (s.global && key_ok(s.mode, s.key) && (s.key != CK_AGAIN))
        s.lines[s.nlines++] = L_ONLY;
    if (s.kept_key != s.key || s.kept_mode != s.mode || s.kept_loads != r->loads) {
        s.nkept[0] = s.nkept[1] = s.nkept[2] = 0;   /* another key, mode or preset: not its links */
        s.kept_key = s.key;
        s.kept_mode = s.mode;
        s.kept_loads = r->loads;
    }
}

/* the kept links' place of a row: press, hold, second (a pedal's two sides: their rows) */
static int kept_of(int r)
{
    const struct row *w = &s.rows[r];
    return CK_IS_PEDAL(w->key) ? r : w->alt ? 2 : w->hold;
}

static const struct control *item_link(struct ui_ctx *ui, const struct item *it)
{
    return it->global ? &ui->rig->global.c[it->idx] : &table(ui)->c[it->idx];
}

/* the global links of a group copied into the preset, which then has that group (control_own_group: all of them or
   none); the table index of the copy of global link `which` (-1: the table is full) */
static int copy_group(struct ui_ctx *ui, int r, int which)
{
    const struct row *w = &s.rows[r];
    struct preset_controls *c = &ui->rig->preset.controls;
    int base = c->count, at = global_links(ui, w->key, w->hold, w->alt, which);
    if (control_own_group(ui->rig, w->key, key_modes(w->key), w->hold, w->alt) != 0 || c->count == base) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        return -1;
    }
    s.nkept[kept_of(r)] = 0;                /* the preset's by another way than its source: nothing to bring back */
    return base + at;
}

/* a row's group given another source (the pill's sheet): CS_GLOBAL, CS_PRESET (a copy of the global links, or the
   preset's own kept while the screen stays on the key) or CS_NOTHING */
static void set_source(struct ui_ctx *ui, int r, int to)
{
    const struct row *w = &s.rows[r];
    int k = kept_of(r);
    if (to == control_source(ui->rig, w->key, key_modes(w->key), w->hold, w->alt))
        return;                                     /* as it is: nothing written */
    int e = control_set_source(ui->rig, w->key, key_modes(w->key), w->hold, w->alt, to, s.kept[k], &s.nkept[k]);
    if (e < 0) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        return;
    }
    if (e == 0) {
        collect(ui);
        ui_ctl_edited(ui);
    }
}

/* table link i made the edited mode's own (a link shared with other modes splits), its table index */
static int own(struct ui_ctx *ui, int i)
{
    struct preset_controls *c = table(ui);
    if (c->c[i].modes != s.mode && c->c[i].key < CK_TOE) {     /* the keys of every mode are the same in all */
        if (c->count >= CONTROL_MAX) {
            ui_toast(T(MSG_COMMON_TABLE_FULL));
            return -1;
        }
        /* the copy right after it: the chips keep their order */
        memmove(&c->c[i + 2], &c->c[i + 1], (size_t)(c->count - i - 1) * sizeof c->c[0]);
        c->count++;
        c->c[i + 1] = c->c[i];
        c->c[i + 1].modes = (uint8_t)s.mode;
        c->c[i].modes &= (uint8_t)~s.mode;
        collect(ui);
        i++;
    }
    return i;
}

/* a new link of row r (pressed, held, while down) that does nothing yet: the destination screen gives it one, or
   drops it. On a preset whose group is the global one, that group is copied in first (the new link joins it), and
   a group that did nothing loses its NOTHING link; both are taken back with a link dropped (ui_ctl_peek). */
static void add_link(struct ui_ctx *ui, int r)
{
    const struct row *w = &s.rows[r];
    int key = w->key, modes = key_modes(key), when = w->hold ? CW_HOLD : CW_PRESS;
    ui_ctl_peek(ui);
    if (!s.global) {
        if (control_own_group(ui->rig, key, modes, w->hold, w->alt) != 0) {
            ui_toast(T(MSG_COMMON_TABLE_FULL));
            ui_ctl_peek_end(ui, 1);
            return;
        }
        control_group_take(ui->rig, key, modes, w->hold, w->alt, 1, 0, 0);
        ui_ctl_peek_arm(ui, 0);
    }
    struct control l = { .key = (uint8_t)key, .modes = (uint8_t)modes, .when = (uint8_t)when, .action = CA_FN,
                         .slot = -1, .arg = FSF_NONE, .flags = (uint8_t)(w->alt ? CF_ALT : 0) };
    if (preset_control_add(table(ui), &l) != 0) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        ui_ctl_peek_end(ui, 1);
        collect(ui);
        return;
    }
    s.nkept[kept_of(r)] = 0;                /* the preset's by another way than its source: nothing to bring back */
    collect(ui);
    ui_target(table(ui)->count - 1, 1);
}

/* a link just left a group of the preset: when that leaves the group without links and the global table has some
   there, a NOTHING link keeps those out (control_keep_out) */
static void keep_out(struct ui_ctx *ui, int key, int hold, int alt)
{
    control_keep_out(ui->rig, key, key_modes(key), hold, alt);
}

static void remove_item(struct ui_ctx *ui, int r, int k)
{
    const struct row *w = &s.rows[r];
    if (k < 0 || k >= w->n)
        return;
    const struct item *it = &w->it[k];
    struct preset_controls *c = table(ui);
    if (it->global) {                           /* out of this preset: its group becomes the preset's without it */
        int i = copy_group(ui, r, it->idx);
        if (i < 0)
            return;
        preset_control_remove(c, i);
        keep_out(ui, w->key, w->hold, w->alt);
        collect(ui);
        ui_toast(T(MSG_COMMON_LINK_REMOVED));
        ui_ctl_edited(ui);
        return;
    }
    int i = it->idx;
    if (s.global) {                             /* the global table: out of every mode (fw/preset_format.h) */
        int modes = preset_control_remove_alike(c, i);
        collect(ui);
        ui_toast(T(w->key < CK_TOE && (modes & (modes - 1)) ? MSG_CTL_REMOVED_ALL_MODES : MSG_COMMON_LINK_REMOVED));
        ui_ctl_edited(ui);
        return;
    }
    int hold = c->c[i].when == CW_HOLD, alt = (c->c[i].flags & CF_ALT) != 0, real = c->c[i].action != CA_NOTHING;
    int key = c->c[i].key;
    if (c->c[i].modes != s.mode && key < CK_TOE)
        c->c[i].modes &= (uint8_t)~s.mode;      /* still in the other modes */
    else
        preset_control_remove(c, i);
    if (real)
        keep_out(ui, key, hold && has_hold(key), alt);
    collect(ui);
    ui_toast(T(MSG_COMMON_LINK_REMOVED));
    ui_ctl_edited(ui);
}

/* a chip opened: its link on the destination screen; a global one on a copy of its group in the preset, which stays
   only if something is changed there (ui_ctl_peek) */
static void open_item(struct ui_ctx *ui, int r, int k)
{
    const struct row *w = &s.rows[r];
    if (k < 0 || k >= w->n)
        return;
    const struct item *it = &w->it[k];
    if (it->global) {
        ui_ctl_peek(ui);
        int i = copy_group(ui, r, it->idx);
        if (i >= 0) {
            ui_ctl_peek_arm(ui, 1);
            ui_target(i, 0);
        } else {
            ui_ctl_peek_end(ui, 1);
        }
        return;
    }
    int i = own(ui, it->idx);
    if (i >= 0)
        ui_target(i, 0);
}

/* the key's mode in the edited table: -1 as every preset, 0 FREE, 1 ALTERNATE */
static void set_keymode(struct ui_ctx *ui, int v)
{
    struct preset_controls *c = table(ui);
    if (!has_card() || control_keymode(c, s.key, s.mode, s.global) == v)
        return;
    control_set_keymode(c, s.key, s.mode, v);
    ui->rig->alt_keys &= (uint8_t)~(1u << s.key);   /* a new mode starts on the first function */
    int had = s.alternate;
    collect(ui);
    int off = 0;                                    /* its links that do nothing in ALTERNATE */
    for (int i = 0; s.alternate && !had && i < c->count; i++)
        off += c->c[i].key == s.key && (c->c[i].modes & s.mode) && !(c->c[i].flags & CF_ALT) &&
               c->c[i].when != CW_PRESS;
    if (off)
        ui_toast(T(MSG_CTL_PRESS_ONLY_NOTE));
    ui_ctl_edited(ui);
}

/* the table the key's auto off is kept in: the one that decides its second function (the global table, or the
   preset's where it has its own); NULL = the preset follows every preset's, which is changed there */
static struct preset_controls *auto_table(struct ui_ctx *ui)
{
    if (s.global)
        return &ui->rig->global;
    struct preset_controls *c = &ui->rig->preset.controls;
    return c->keymode[s.key] & KM_SET(s.mode) ? c : NULL;
}

/* the next of Off, 5, 10, 15, 30, 60 s (a tap on its line) */
static void step_auto(struct ui_ctx *ui)
{
    if (!has_card())
        return;
    struct preset_controls *c = auto_table(ui);
    if (!c) {
        ui_toast(T(MSG_CTLKEY_AUTO_SAME));
        return;
    }
    c->alt_auto[s.key] = (uint8_t)((c->alt_auto[s.key] + 1) % ALT_AUTO_COUNT);
    ui_ctl_edited(ui);
}

static void set_colour(struct ui_ctx *ui, int v)
{
    uint8_t *colours = control_colours(table(ui), s.mode, s.sheet == SH_NAME2);  /* scene mode has its own */
    if (!has_card() || colours[s.key] == v)
        return;
    colours[s.key] = (uint8_t)v;
    ui_ctl_edited(ui);
}

/* ---------------------------------------------------------------- words */

static const char *every_or_this(int src)
{
    return T(src == CS_GLOBAL ? MSG_FSKEYS_EVERY : src == CS_PRESET ? MSG_CTLKEY_THIS_PRESET : MSG_CTLKEY_NOTHING_HERE);
}

/* a curve after the values, in small letters as the modulators' screen writes it (linear is not written) */
static const uint16_t curve_names[CC_COUNT] = { MSG_TARGET_CURVE_LINEAR, MSG_MODS_CURVE_SLOW, MSG_MODS_CURVE_FAST };

/* a chip's words: the dot's colour (0 none), the name and what it does ("on / off", "20 » 80", "while held") */
static uint32_t chip_words(struct ui_ctx *ui, const struct control *l, char *name, unsigned ns, char *what,
                           unsigned ws)
{
    static const uint16_t types[MOD_TYPES] = { MSG_MOD_SHORT_OFF, MSG_MOD_SHORT_LFO, MSG_MOD_SHORT_ENV,
                                               MSG_MOD_SHORT_SEQ, MSG_MOD_SHORT_ADSR };
    struct rig *r = ui->rig;
    uint32_t dot = 0;
    name[0] = what[0] = 0;
    if ((l->action == CA_BLOCK || l->action == CA_PARAM) && rig_slot_used(r, l->slot))
        dot = theme_menu_color(r->preset.slot[l->slot].menu);
    if (l->action == CA_BLOCK) {
        ui_slot_name(ui, l->slot, name, ns);
        lv_snprintf(what, ws, "%s", T(CK_IS_PEDAL(l->key) ? (l->arg ? MSG_CTLKEY_ON_MOVE : MSG_CTLKEY_WITH_GROUP)
                                                         : l->arg == CB_TOGGLE ? MSG_CTLKEY_FLIP
                                                         : l->arg ? MSG_CTLKEY_OFF_ON : MSG_CTLKEY_ON_OFF));
    } else if (l->action == CA_PARAM) {
        struct rig_param p;
        if (control_param_index(r, l, &p) >= 0) {
            char lo[16], hi[16];
            lv_snprintf(name, ns, "%s", p.def.name);
            param_format(&p.def, l->off, 0, lo, sizeof lo);
            param_format(&p.def, l->on, 0, hi, sizeof hi);
            if (CK_SWEEPS(l->key) && l->curve != CC_LINEAR)     /* a pedal's or a CC's curve */
                lv_snprintf(what, ws, "%s \xC2\xBB %s \xC2\xB7 %s", lo, hi, T(curve_names[l->curve % CC_COUNT]));
            else
                lv_snprintf(what, ws, "%s \xC2\xBB %s", lo, hi);
        } else {
            ui_slot_name(ui, l->slot, name, ns);
        }
    } else if (l->action == CA_SCENE) {
        if (l->arg < SCENE_COUNT && r->preset.scenes.name[l->arg][0])     /* as the footswitch cards name it */
            lv_snprintf(name, ns, "%s", r->preset.scenes.name[l->arg]);
        else if (l->arg < SCENE_COUNT)
            lv_snprintf(name, ns, T(MSG_FSKEYS_SCENE), l->arg + 1);
        else
            lv_snprintf(name, ns, "%s", T(l->arg == SCENE_NEXT ? MSG_FSKEYS_SCENE_NEXT : MSG_FSKEYS_SCENE_PREV));
    } else if (l->action == CA_MIDI) {
        lv_snprintf(name, ns, "MIDI %s %d", l->flags & CF_PC ? "PC" : "CC", l->arg);
        char ch[16];
        lv_snprintf(ch, sizeof ch, T(MSG_CTLKEY_CHANNEL), (l->slot & 15) + 1);
        if (l->flags & CF_PC)
            lv_snprintf(what, ws, "%s", ch);
        else                                        /* a CC: its two values, as the destination screen sets them */
            lv_snprintf(what, ws, "%d \xC2\xBB %d \xC2\xB7 %s", (int)l->off, (int)l->on, ch);
    } else if (l->action == CA_MOD) {
        lv_snprintf(name, ns, "MOD %d", l->arg % MOD_COUNT + 1);
        lv_snprintf(what, ws, "%s", T(types[r->preset.mods.m[l->arg % MOD_COUNT].type % MOD_TYPES]));
    } else if (l->action == CA_NOTHING) {
        lv_snprintf(name, ns, "%s", T(MSG_PRESET_NOTHING));
    } else {
        lv_snprintf(name, ns, "%s", fs_fn_name(l->arg));
    }
    if (l->when == CW_MOMENT && !CK_SWEEPS(l->key))     /* a function, a scene, a PC: once on the way down */
        lv_snprintf(what, ws, "%s", T(control_holds(l) ? MSG_MODS_WHEN_MOMENT : MSG_CTLKEY_RIGHT_AWAY));
    return dot;
}

static const char *problem_words(int p)
{
    return T(p == CP_NO_BLOCK ? MSG_CTLMAP_NO_BLOCK : p == CP_NOT_INSTALLED ? MSG_CTLMAP_NOT_INSTALLED
             : p == CP_NO_PARAM ? MSG_CTLMAP_NO_PARAM : MSG_CTLMAP_NOT_ADSR);
}

/* a link in one line (the modulators' screen, the footswitch cards) */

void ui_link_text(struct ui_ctx *ui, const struct control *l, char *out, unsigned size)
{
    char name[24] = "?";
    if (l->action == CA_NOTHING) {
        lv_snprintf(out, size, "%s", T(MSG_CTL_NOTHING));
    } else if (l->action == CA_MIDI) {
        if (l->flags & CF_PC)
            lv_snprintf(out, size, T(MSG_CTL_MIDI_PC), l->arg, (l->slot & 15) + 1);
        else
            lv_snprintf(out, size, T(MSG_CTL_MIDI_CC), l->arg, (int)l->off, (int)l->on,
                        (l->slot & 15) + 1);
    } else if (CK_IS_PEDAL(l->key) && l->action == CA_BLOCK) {
        ui_slot_name(ui, l->slot, name, sizeof name);
        lv_snprintf(out, size, "%s %s \xC2\xB7 %s", ui_slot_tag(ui, l->slot), name,
                    T(l->arg ? MSG_CTL_ON_MOVE : MSG_CTL_WITH_GROUP));
    } else if (l->action == CA_BLOCK) {
        ui_slot_name(ui, l->slot, name, sizeof name);
        lv_snprintf(out, size, "%s %s \xC2\xB7 %s", ui_slot_tag(ui, l->slot), name,
                    T(l->arg == CB_TOGGLE ? MSG_CTL_BLOCK_FLIP : l->arg ? MSG_CTL_BLOCK_OFF : MSG_CTL_BLOCK_ON));
    } else if (l->action == CA_PARAM) {
        struct rig_param p;
        char lo[16], hi[16];
        if (control_param_index(ui->rig, l, &p) < 0) {
            lv_snprintf(out, size, "%s ?", ui_slot_tag(ui, l->slot));
            return;
        }
        ui_param_label(&p, name, sizeof name);
        param_format(&p.def, l->off, 0, lo, sizeof lo);
        param_format(&p.def, l->on, 0, hi, sizeof hi);
        if (CK_SWEEPS(l->key) && l->curve != CC_LINEAR)
            lv_snprintf(out, size, "%s %s %s \xC2\xBB %s \xC2\xB7 %s", ui_slot_tag(ui, l->slot), name, lo, hi,
                        T(curve_names[l->curve % CC_COUNT]));
        else
            lv_snprintf(out, size, "%s %s %s \xC2\xBB %s", ui_slot_tag(ui, l->slot), name, lo, hi);
    } else if (l->action == CA_MOD) {
        static const uint16_t types[MOD_TYPES] = { MSG_MOD_SHORT_OFF, MSG_MOD_SHORT_LFO, MSG_MOD_SHORT_ENV,
                                                   MSG_MOD_SHORT_SEQ, MSG_MOD_SHORT_ADSR };
        lv_snprintf(out, size, "MOD %d \xC2\xB7 %s", l->arg % MOD_COUNT + 1,
                    T(types[ui->rig->preset.mods.m[l->arg % MOD_COUNT].type % MOD_TYPES]));
    } else if (l->action == CA_SCENE) {
        if (l->arg < SCENE_COUNT && ui->rig->preset.scenes.name[l->arg][0])
            lv_snprintf(out, size, T(MSG_CTL_SCENE), l->arg + 1, ui->rig->preset.scenes.name[l->arg]);
        else if (l->arg < SCENE_COUNT)                  /* no name: "Scene 2" once */
            lv_snprintf(out, size, T(MSG_FSKEYS_SCENE), l->arg + 1);
        else
            lv_snprintf(out, size, "%s", T(l->arg == SCENE_NEXT ? MSG_FSKEYS_SCENE_NEXT : MSG_FSKEYS_SCENE_PREV));
    } else {
        lv_snprintf(out, size, "%s", l->arg == FSF_NONE ? "-" : fs_fn_name(l->arg));
    }
}

/* ---------------------------------------------------------------- the cursor */

static void order_build(void)
{
    s.norder = 0;
    if (CK_IS_MIDI(s.key))
        s.order[s.norder++] = ITEM(IK_CTRL, 0, 0);
    for (int r = 0; r < s.nrows; r++) {
        for (int k = 0; k < s.rows[r].n; k++)
            s.order[s.norder++] = ITEM(IK_CHIP, r, k);
        s.order[s.norder++] = ITEM(IK_ADD, r, 0);
        if (!s.global && global_links(ui_context(), s.rows[r].key, s.rows[r].hold, s.rows[r].alt, -1))
            s.order[s.norder++] = ITEM(IK_PILL, r, 0);
    }
    for (int i = 0; i < s.nlines; i++)
        s.order[s.norder++] = ITEM(IK_LINE, i, 0);
}

static int order_at(int item)
{
    for (int i = 0; i < s.norder; i++)
        if (s.order[i] == item)
            return i;
    return -1;
}

/* the cursor on an item still there, else the nearest one of its row, else the first */
static void cursor_fix(void)
{
    if (order_at(s.cur) >= 0)
        return;
    int r = I_ROW(s.cur);
    if (I_KIND(s.cur) == IK_CHIP && r < s.nrows) {
        s.cur = s.rows[r].n ? ITEM(IK_CHIP, r, s.rows[r].n - 1) : ITEM(IK_ADD, r, 0);
        return;
    }
    if (I_KIND(s.cur) == IK_LINE && s.nlines) {
        s.cur = ITEM(IK_LINE, s.nlines - 1, 0);
        return;
    }
    s.cur = s.norder ? s.order[0] : 0;
}

/* the cursor's first place: the first chip of the row of `key` (else its "+") */
static void cursor_home(int key)
{
    if (CK_IS_MIDI(s.key)) {                        /* a CC's screen: on its Controller */
        s.cur = ITEM(IK_CTRL, 0, 0);
        return;
    }
    s.cur = ITEM(IK_ADD, 0, 0);
    for (int r = 0; r < s.nrows; r++)
        if (s.rows[r].key == key) {
            s.cur = s.rows[r].n ? ITEM(IK_CHIP, r, 0) : ITEM(IK_ADD, r, 0);
            return;
        }
}

/* ---------------------------------------------------------------- the sheet */

/* the sheet with a card name and the colour swatches (a function's) */
static int name_sheet(void)
{
    return s.sheet == SH_NAME || s.sheet == SH_NAME2;
}

static void sheet_close_all(void)
{
    sheet_close(&s.sh);
    s.sheet = SH_NONE;
}

static const char *row_title(const struct row *w, char *out, unsigned size)
{
    const char *k = ui_key_name(s.key);
    if (CK_SWEEPS(w->key))
        lv_snprintf(out, size, T(MSG_CTLKEY_SH_MOVE), ui_key_name(w->key));
    else if (w->alt)
        lv_snprintf(out, size, T(MSG_CTLKEY_SH_SECOND), k);
    else
        lv_snprintf(out, size, T(w->hold ? MSG_CTLKEY_SH_HOLD : MSG_CTLKEY_SH_PRESS), k);
    return out;
}

static void opt_set(int i, int kind, int val, const char *title, const char *sub, int chosen)
{
    struct opt_objs *o = &s.opt[i];
    s.sh_kind[s.sh_n] = (uint8_t)kind;
    s.sh_val[s.sh_n] = (uint8_t)val;
    s.sh_n++;
    show(o->box, 1);
    theme_set_text(o->title, title);
    theme_set_text(o->sub, sub ? sub : "");
    show(o->sub, sub && sub[0]);
    show(o->radio, kind == 0);
    show(o->check, kind == 0 && chosen);
    if (kind == 0) {
        theme_set_bg(o->radio, chosen ? C_ACCENT : C_SURFACE);
        lv_opa_t opa = chosen ? LV_OPA_COVER : LV_OPA_TRANSP;
        if (lv_obj_get_style_bg_opa(o->radio, 0) != opa)
            lv_obj_set_style_bg_opa(o->radio, opa, 0);
        theme_set_border(o->radio, chosen ? C_ACCENT : C_QUIET);
    }
}

/* the sheet's items and texts as they are now, laid from the top; its height */
static int sheet_fill(struct ui_ctx *ui)
{
    struct rig *r = ui->rig;
    char title[64], sub[96], t2[64];
    int y = SHEET_BODY_Y, h_opt[OPTS + 1] = { 0 };
    s.sh_n = 0;
    for (int i = 0; i <= OPTS; i++)
        show(s.opt[i].box, 0);
    for (int i = 0; i < SWATCHES; i++)
        show(s.sw[i], 0);
    show(s.sh_note, 0);
    show(s.opt_val, 0);
    if (s.sheet == SH_SCOPE) {
        const struct row *w = &s.rows[s.sh_row];
        int src = control_source(r, w->key, key_modes(w->key), w->hold, w->alt);
        static const struct control *gl[CONTROL_MAX] SDRAM_BSS;
        char words[48];
        int n = control_group_links(r, &r->global, w->key, key_modes(w->key), w->hold, w->alt, 0, gl, CONTROL_MAX);
        fs_links_words(ui, gl, n > CONTROL_MAX ? CONTROL_MAX : n, FSW_PLUS, words, sizeof words);
        lv_snprintf(sub, sizeof sub, T(MSG_CTLKEY_SAME_SUB), words);
        opt_set(0, 0, CS_GLOBAL, T(MSG_CTLKEY_SAME), sub, src == CS_GLOBAL);
        opt_set(1, 0, CS_PRESET, T(MSG_CTLKEY_OWN), T(MSG_CTLKEY_OWN_SUB), src == CS_PRESET);
        opt_set(2, 0, CS_NOTHING, T(MSG_CTLKEY_NOTHING), T(MSG_CTLKEY_NOTHING_SUB), src == CS_NOTHING);
        for (int i = 0; i < 3; i++)
            h_opt[i] = OPT_H;
        if (s.key != CK_AGAIN) {
            opt_set(OPTS, 1, 0, T(MSG_CTLKEY_EVERY_ROW), 0, 0);
            h_opt[OPTS] = LINE_H;
        }
        row_title(w, title, sizeof title);
    } else if (s.sheet == SH_SECOND) {
        const struct preset_controls *c = table(ui);
        int v = control_keymode(c, s.key, s.mode, s.global);
        if (s.global) {
            opt_set(0, 0, 1, T(MSG_FSKEYS_OFF), T(MSG_CTLKEY_SECOND_OFF_SUB), v == 0);
            opt_set(1, 0, 2, T(MSG_FSKEYS_ON), T(MSG_CTLKEY_SECOND_HINT), v == 1);
        } else {
            int gv = control_keymode(&r->global, s.key, s.mode, 1);
            lv_snprintf(t2, sizeof t2, T(MSG_CTLKEY_SECOND_SAME), T(gv == 1 ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
            opt_set(0, 0, 0, t2, T(MSG_CTLKEY_SECOND_SAME_SUB), v < 0);
            opt_set(1, 0, 1, T(MSG_CTLKEY_SECOND_OFF), T(MSG_CTLKEY_SECOND_OFF_SUB), v == 0);
            opt_set(2, 0, 2, T(MSG_CTLKEY_SECOND_ON), T(MSG_CTLKEY_SECOND_HINT), v == 1);
            h_opt[2] = OPT_H;
        }
        h_opt[0] = h_opt[1] = OPT_H;
        lv_snprintf(title, sizeof title, T(MSG_CTLKEY_SH_SECOND), ui_key_name(s.key));
    } else {
        const struct preset_controls *c = table(ui);
        opt_set(OPTS, 1, 0, T(MSG_CTLKEY_NAME_ROW), 0, 0);
        h_opt[OPTS] = LINE_H;
        show(s.opt_val, 1);
        const char *label = s.sheet == SH_NAME2 ? c->alt_label[s.key] : c->label[s.key];
        theme_set_text(s.opt_val, label[0] ? label : T(MSG_CTLKEY_AUTOMATIC));
        lv_snprintf(title, sizeof title, T(s.sheet == SH_NAME2 ? MSG_CTLKEY_NAME_TITLE2 : MSG_CTLKEY_NAME_TITLE),
                    ui_key_name(s.key));
    }
    /* lay the options, then the row that opens something */
    for (int i = 0; i <= OPTS; i++) {
        struct opt_objs *o = &s.opt[i];
        if (!h_opt[i])
            continue;
        pos(o->box, 6, y);
        size(o->box, UI_W - 12, h_opt[i]);
        int lh = lv_obj_has_flag(o->sub, LV_OBJ_FLAG_HIDDEN) ? LH_14 : LH_14 + 2 + HINT_H;
        int ty = (h_opt[i] - lh) / 2 - RING;
        pos(o->title, i == OPTS ? SHEET_PAD - 6 + 2 - RING : 46 - 6 - RING, ty);
        pos(o->sub, 46 - 6 - RING, ty + LH_14 + 2);
        y += h_opt[i];
        int next = 0;                               /* another option under it: a line between */
        for (int j = i + 1; j <= OPTS; j++)
            next |= h_opt[j] != 0;
        show(o->sep, i < OPTS && next);
    }
    if (name_sheet()) {         /* the swatches: automatic (the second function: as the first), the seven LED colours */
        const uint8_t *colours = control_colours(table(ui), s.mode, s.sheet == SH_NAME2);
        int have = colours[s.key] & 7, x = (UI_W - (SW_AUTO_W + 7 * SW_W + 7 * SW_GAP)) / 2;
        y += 6;
        for (int i = 0; i < SWATCHES; i++) {
            int w = i ? SW_W : SW_AUTO_W;
            s.sh_kind[s.sh_n] = 2;
            s.sh_val[s.sh_n] = (uint8_t)i;
            s.sh_n++;
            show(s.sw[i], 1);
            pos(s.sw[i], x, y);
            show(s.sw_check[i], i == have && i > 0);
            x += w + SW_GAP;
        }
        theme_set_text(s.sw_auto, T(s.sheet == SH_NAME2 ? MSG_CTLKEY_AS_FIRST : MSG_CTLKEY_AUTOMATIC));
        theme_set_color(s.sw_auto, have == 0 ? C_ACCENT : C_PRIMARY);
        y += SW_H;
        if (s.mode == CM_SCENE) {
            y += 8;
            show(s.sh_note, 1);
            theme_set_text(s.sh_note, T(MSG_CTLKEY_SCENE_COLOURS));
            pos(s.sh_note, SHEET_PAD + 2, y);
            y += HINT_H;
        }
    }
    sheet_set(&s.sh, y + SHEET_BOTTOM, title, T(MSG_CTLKEY_DONE), s.sh_sel == s.sh_n);
    /* the cursor's ring */
    for (int i = 0, n = 0; i <= OPTS; i++) {
        if (!h_opt[i])
            continue;
        ring(s.opt[i].box, C_SURFACE, s.sh_sel == n);
        n++;
    }
    for (int i = 0; i < SWATCHES; i++) {
        int at = s.sh_n - SWATCHES + i;
        uint32_t bg = i ? theme_led_colour(i) : C_RAISED;
        if (name_sheet())
            ring(s.sw[i], bg, s.sh_sel == at);
    }
    return y;
}

static void sheet_show(struct ui_ctx *ui, int which, int r)
{
    s.sheet = which;
    s.sh_row = r;
    s.sh_sel = 0;
    sheet_fill(ui);
    /* the cursor on the option chosen now */
    for (int i = 0; i < s.sh_n; i++)
        if (s.sh_kind[i] == 0 && !lv_obj_has_flag(s.opt[i].check, LV_OBJ_FLAG_HIDDEN))
            s.sh_sel = i;
    sheet_fill(ui);
    sheet_open(&s.sh);
}

static void global_enter(struct ui_ctx *ui);

static void sheet_pick(struct ui_ctx *ui, int i)
{
    if (i < 0 || i >= s.sh_n) {                     /* Done, or outside */
        sheet_close_all();
        ui->rev++;
        return;
    }
    int kind = s.sh_kind[i], v = s.sh_val[i];
    if (s.sheet == SH_SCOPE && kind == 0) {
        sheet_close_all();
        set_source(ui, s.sh_row, v);
    } else if (s.sheet == SH_SCOPE) {
        sheet_close_all();
        global_enter(ui);
    } else if (s.sheet == SH_SECOND) {
        sheet_close_all();
        set_keymode(ui, v - 1);                     /* the option's value: the keymode + 1 (0: as every preset) */
    } else if (kind == 1) {
        int alt = s.sheet == SH_NAME2;
        sheet_close_all();
        ui_name_key(s.key, alt);
    } else {
        set_colour(ui, v);
        sheet_fill(ui);
    }
    ui->rev++;
}

static void on_sheet(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag == T_OUTSIDE) {
        sheet_close_all();
        ui->rev++;
        return;
    }
    int i = g->tag - T_SHEET;
    /* the options' objects (0..OPTS) and the swatches (OPTS + 1 ..) to the items they are now */
    int n = 0;
    for (int o = 0; o <= OPTS; o++) {
        if (lv_obj_has_flag(s.opt[o].box, LV_OBJ_FLAG_HIDDEN))
            continue;
        if (o == i) {
            sheet_pick(ui, n);
            return;
        }
        n++;
    }
    if (i > OPTS && name_sheet())
        sheet_pick(ui, s.sh_n - SWATCHES + (i - OPTS - 1));
}

static int sheet_input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        int n = s.sh_n + 1;                         /* the items, then Done */
        s.sh_sel = ((s.sh_sel + d) % n + n) % n;
        sheet_fill(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        sheet_pick(ui, s.sh_sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_CTRL) || ui_pressed(ev, BTN_EFX)) {
        sheet_close_all();
        ui->rev++;
        return 1;
    }
    return ev->type == IN_TURN;                     /* the footswitches act as always */
}

static void opt_create(struct opt_objs *o, int tag, int chevron)
{
    static const lv_point_precise_t check[3] = { { 6, 11 }, { 9, 14 }, { 16, 7 } };
    o->box = theme_box(s.sh.box, 6, SHEET_BODY_Y, UI_W - 12, OPT_H, C_SURFACE);
    lv_obj_set_style_radius(o->box, R_TILE, 0);
    lv_obj_set_style_border_width(o->box, RING, 0);
    lv_obj_set_style_border_color(o->box, rgb(C_SURFACE), 0);
    gesture_bind(o->box, on_sheet, tag);
    o->radio = theme_box(o->box, SHEET_PAD - 6 + 2 - RING, (OPT_H - RADIO) / 2 - RING, RADIO, RADIO, C_SURFACE);
    lv_obj_set_style_radius(o->radio, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(o->radio, 2, 0);
    lv_obj_set_style_border_color(o->radio, rgb(C_QUIET), 0);
    o->check = lv_line_create(o->radio);
    lv_line_set_points(o->check, check, 3);
    lv_obj_set_style_line_width(o->check, 2, 0);
    lv_obj_set_style_line_rounded(o->check, 1, 0);
    lv_obj_set_style_line_color(o->check, rgb(C_BG), 0);
    lv_obj_set_pos(o->check, -2, -2);
    lv_obj_clear_flag(o->check, LV_OBJ_FLAG_CLICKABLE);
    o->title = theme_label(o->box, &font_body_16, C_PRIMARY, 0);
    theme_one_line(o->title, UI_W - 12 - 46 - 40);
    o->sub = theme_label(o->box, &font_label_14, C_SECOND, 0);
    theme_one_line(o->sub, UI_W - 12 - 46 - 12);
    o->sep = theme_box(o->box, 46 - 6 - RING, OPT_H - 1 - RING, UI_W - 12 - 46, 1, C_RAISED);
    if (chevron) {
        lv_obj_t *c = theme_icon(o->box, &icon_next_12, C_SECOND);
        lv_obj_align(c, LV_ALIGN_RIGHT_MID, -(SHEET_PAD - 6), 0);
    }
}

static void sheet_create_once(void)
{
    if (s.sh.dim)
        return;                                     /* on the top layer: made once (a new language keeps it) */
    sheet_create(&s.sh, on_sheet, T_OUTSIDE);
    for (int i = 0; i <= OPTS; i++)
        opt_create(&s.opt[i], T_SHEET + i, i == OPTS);
    s.opt_val = theme_label(s.opt[OPTS].box, &font_body_16, C_SECOND, 0);
    lv_obj_align(s.opt_val, LV_ALIGN_RIGHT_MID, -(SHEET_PAD - 6) - CHEVRON - 6, 0);
    static const lv_point_precise_t check[3] = { { 15, 17 }, { 19, 21 }, { 27, 13 } };
    for (int i = 0; i < SWATCHES; i++) {
        s.sw[i] = sheet_card(s.sh.box, 0, 0, i ? SW_W : SW_AUTO_W, SW_H, R_TILE);
        theme_set_bg(s.sw[i], i ? theme_led_colour(i) : C_RAISED);
        gesture_bind(s.sw[i], on_sheet, T_SHEET + OPTS + 1 + i);
        s.sw_check[i] = lv_line_create(s.sw[i]);
        lv_line_set_points(s.sw_check[i], check, 3);
        lv_obj_set_style_line_width(s.sw_check[i], 2, 0);
        lv_obj_set_style_line_rounded(s.sw_check[i], 1, 0);
        lv_obj_set_style_line_color(s.sw_check[i], rgb(C_BG), 0);
        lv_obj_set_pos(s.sw_check[i], (SW_W - 42) / 2 - RING, (SW_H - 34) / 2 - RING);
        lv_obj_clear_flag(s.sw_check[i], LV_OBJ_FLAG_CLICKABLE);
        show(s.sw[i], 0);
    }
    s.sw_auto = theme_label(s.sw[0], &font_label_14, C_PRIMARY, 0);
    lv_obj_center(s.sw_auto);
    s.sh_note = theme_label(s.sh.box, &font_label_14, C_SECOND, 0);
    theme_one_line(s.sh_note, UI_W - 2 * SHEET_PAD - 4);
}

/* ---------------------------------------------------------------- the global table, the toe switch */

/* "Change it for every preset": the global table for this key, Done (or EXIT) comes back */
static void global_enter(struct ui_ctx *ui)
{
    if (s.global || s.key == CK_AGAIN)
        return;
    s.from_sheet = 1;
    ui_ctl_global_set(1);
    collect(ui);
    cursor_home(s.key);
    s.follow = 1;
}

/* back to the loaded preset's table (writes nothing) */
static void global_leave_to_preset(struct ui_ctx *ui)
{
    s.from_sheet = 0;
    ui_ctl_global_set(0);
    collect(ui);
    cursor_home(s.key);
    s.follow = 1;
}

/* EXIT, CTRL, ‹ and Done: out of the inner states first, then back with the table the screen was opened on */
static void go_back(struct ui_ctx *ui)
{
    if (s.listening) {
        s.listening = 0;
        ui_learn_cc(0);
        return;
    }
    if (s.from_sheet) {
        global_leave_to_preset(ui);
        return;
    }
    if (s.ret_key >= 0) {                           /* the toe switch: back to its pedal */
        s.key = s.ret_key;
        s.ret_key = -1;
        collect(ui);
        order_build();
        s.cur = ITEM(IK_LINE, 0, 0);
        for (int i = 0; i < s.nlines; i++)
            if (s.lines[i] == L_TOE)
                s.cur = ITEM(IK_LINE, i, 0);
        s.follow = 1;
        ui->rev++;
        return;
    }
    if (ui->ctl_global != s.global_entry)
        ui_ctl_global_set(s.global_entry);
    ui_back();
}

static void open_line(struct ui_ctx *ui, int i)
{
    switch (s.lines[i]) {
    case L_SECOND:
        sheet_show(ui, SH_SECOND, 0);
        break;
    case L_AUTO:
        step_auto(ui);
        ui->rev++;
        break;
    case L_NAME:
        sheet_show(ui, SH_NAME, 0);
        break;
    case L_NAME2:
        sheet_show(ui, SH_NAME2, 0);
        break;
    case L_TOE:
        s.ret_key = s.key;
        s.key = CK_TOE;
        collect(ui);
        cursor_home(CK_TOE);
        s.scroll = 0;
        s.follow = 1;
        break;
    case L_CAL:
        ui->exp_cal = s.key == CK_EXP2;
        ui_go(SCR_EXP_CAL);
        return;
    default:
        global_leave_to_preset(ui);
        break;
    }
    ui->rev++;
}

/* ---------------------------------------------------------------- MIDI: the controller */

static void cc_heard(struct ui_ctx *ui, int key, int hold)
{
    (void)hold;
    s.listening = 0;
    if (!CK_IS_MIDI(key))
        return;
    s.key = key;
    collect(ui);
    cursor_home(key);
    ui->rev++;
}

static void listen(struct ui_ctx *ui)
{
    s.listening = !s.listening;
    ui_learn_cc(s.listening ? cc_heard : 0);
    ui->rev++;
}

/* the next CC with a meaning of its own here (1..127, not 68 / 69), d steps, round */
static void step_cc(struct ui_ctx *ui, int d)
{
    int cc = s.key - CK_MIDI;
    for (int dir = d > 0 ? 1 : -1; d; d -= dir)
        do
            cc = cc + dir > 127 ? 1 : cc + dir < 1 ? 127 : cc + dir;
        while (!CK_MIDI_CC_OK(cc));
    s.key = CK_MIDI + cc;
    if (s.listening) {
        s.listening = 0;
        ui_learn_cc(0);
    }
    collect(ui);
    ui->rev++;
}

/* ---------------------------------------------------------------- activating */

static void activate(struct ui_ctx *ui, int item)
{
    int r = I_ROW(item), k = I_K(item);
    switch (I_KIND(item)) {
    case IK_CHIP:
        open_item(ui, r, k);
        break;
    case IK_ADD:
        add_link(ui, r);
        break;
    case IK_PILL:
        sheet_show(ui, SH_SCOPE, r);
        break;
    case IK_LINE:
        open_line(ui, r);
        break;
    case IK_CTRL:
        listen(ui);
        break;
    }
    ui->rev++;
}

static void remove_at(struct ui_ctx *ui, int item)
{
    if (I_KIND(item) == IK_CHIP)
        remove_item(ui, I_ROW(item), I_K(item));
}

/* ---------------------------------------------------------------- touch */

static void on_page(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG && g->vertical) {
        if (g->first)
            s.drag_base = s.scroll;
        s.scroll = s.drag_base - g->dy;
        ui->rev++;
    }
}

/* a chip (tag: row * 16 + its object): tap selects, again opens, hold removes */
static void on_chip(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG || g->kind == GESTURE_DRAG_END) {
        on_page(ui, g);
        return;
    }
    int r = g->tag / 16, k = s.first[r] + g->tag % 16;
    if (r >= s.nrows || k >= s.rows[r].n)
        return;
    int item = ITEM(IK_CHIP, r, k);
    if (g->kind == GESTURE_TAP) {
        if (s.cur == item)
            activate(ui, item);
        s.cur = item;
    } else if (g->kind == GESTURE_LONG) {
        s.cur = item;
        remove_at(ui, item);
    }
    ui->rev++;
}

/* "+", "Add an action" and the pill: at once */
static void on_row_button(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG || g->kind == GESTURE_DRAG_END) {
        on_page(ui, g);
        return;
    }
    if (g->kind != GESTURE_TAP)
        return;
    int r = g->tag / 16, which = g->tag % 16;
    if (r >= s.nrows)
        return;
    if (which == T_MORE) {                          /* the next chips, round */
        int shown = 0;
        for (int j = 0; j < CHIPS; j++)
            shown += !lv_obj_has_flag(s.ro[r].chip[j].box, LV_OBJ_FLAG_HIDDEN);
        s.first[r] = s.first[r] + shown >= s.rows[r].n ? 0 : s.first[r] + shown;
        if (I_ROW(s.cur) == r && (I_KIND(s.cur) == IK_CHIP || I_KIND(s.cur) == IK_ADD))
            s.cur = ITEM(IK_CHIP, r, s.first[r]);   /* the cursor along, else the window goes back to it */
        ui->rev++;
        return;
    }
    int item = which == T_PILL ? ITEM(IK_PILL, r, 0) : ITEM(IK_ADD, r, 0);
    if (order_at(item) < 0)
        return;                                     /* a quiet pill: nothing to choose */
    s.cur = item;
    activate(ui, item);
}

/* a row that opens something: tap selects, again opens */
static void on_line(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG || g->kind == GESTURE_DRAG_END) {
        on_page(ui, g);
        return;
    }
    int line = s.obj_line[(g->tag - T_LINE) % LINES];
    if (g->kind != GESTURE_TAP || line < 0)
        return;
    int item = ITEM(IK_LINE, line, 0);
    if (s.cur == item)
        activate(ui, item);
    s.cur = item;
    ui->rev++;
}

static void on_dock(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && CK_IS_MIDI(s.key)) {
        s.cur = ITEM(IK_CTRL, 0, 0);
        listen(ui);
    }
}

/* ---------------------------------------------------------------- creating */

static void dash_draw(lv_event_t *e)
{
    struct row_objs *o = lv_event_get_user_data(e);
    lv_area_t a;
    if (!o->empty_dash)
        return;
    lv_obj_get_coords(o->empty, &a);
    tile_dashes(lv_event_get_layer(e), &a, R_ROUND, TILE_DASH);
}

/* a "+" of two bars, n px, centred in its parent */
static void plus(lv_obj_t *parent, int n, lv_obj_t **h, lv_obj_t **v)
{
    *h = theme_box(parent, 0, 0, n, 2, C_ACCENT);
    *v = theme_box(parent, 0, 0, 2, n, C_ACCENT);
    lv_obj_set_style_radius(*h, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_radius(*v, LV_RADIUS_CIRCLE, 0);
}

static lv_obj_t *round_box(lv_obj_t *parent, int w, uint32_t bg)
{
    lv_obj_t *b = theme_box(parent, 0, (ROW_H - CHIP_H) / 2, w, CHIP_H, bg);
    lv_obj_set_style_radius(b, R_ROUND, 0);
    lv_obj_set_style_border_width(b, RING, 0);
    lv_obj_set_style_border_color(b, rgb(bg), 0);
    return b;
}

static void row_create(struct row_objs *o, int r)
{
    o->line = theme_box(s.card, LABEL_X, 0, CARD_W - LABEL_X, 1, C_RAISED);
    o->label = theme_label(s.card, &font_body_16, C_PRIMARY, 0);
    theme_one_line(o->label, LABEL_MAX);
    o->strip = theme_box(s.card, 0, 0, 10, ROW_H, C_SURFACE);
    lv_obj_set_style_bg_opa(o->strip, LV_OPA_TRANSP, 0);
    for (int j = 0; j < CHIPS; j++) {
        struct chip *c = &o->chip[j];
        c->box = round_box(o->strip, 60, C_RAISED);
        gesture_bind_hold(c->box, on_chip, r * 16 + j, 0);
        c->dot = theme_box(c->box, CHIP_PAD - RING, (CHIP_H - DOT) / 2 - RING, DOT, DOT, C_SECOND);
        lv_obj_set_style_radius(c->dot, LV_RADIUS_CIRCLE, 0);
        c->name = theme_label(c->box, &font_body_16, C_PRIMARY, 0);
        theme_one_line(c->name, 10);
        c->what = theme_label(c->box, &font_body_16, C_SECOND, 0);
        theme_one_line(c->what, 10);
        lv_obj_set_y(c->name, (CHIP_H - LH_14) / 2 - RING);
        lv_obj_set_y(c->what, (CHIP_H - LH_14) / 2 - RING);
        c->name_set = c->what_set = 0;
    }
    o->add = round_box(o->strip, CHIP_H, C_RAISED);
    gesture_bind(o->add, on_row_button, r * 16 + T_ADD);
    plus(o->add, PLUS, &o->add_h, &o->add_v);
    lv_obj_align(o->add_h, LV_ALIGN_CENTER, 0, 0);
    lv_obj_align(o->add_v, LV_ALIGN_CENTER, 0, 0);
    o->empty = round_box(o->strip, 60, C_SURFACE);
    lv_obj_set_style_bg_opa(o->empty, LV_OPA_TRANSP, 0);
    gesture_bind(o->empty, on_row_button, r * 16 + T_ADD);
    lv_obj_add_event_cb(o->empty, dash_draw, LV_EVENT_DRAW_MAIN_END, o);
    plus(o->empty, PLUS_S, &o->empty_h, &o->empty_v);
    lv_obj_set_pos(o->empty_h, CHIP_PAD - RING, (CHIP_H - 2) / 2 - RING);
    lv_obj_set_pos(o->empty_v, CHIP_PAD - RING + (PLUS_S - 2) / 2, (CHIP_H - PLUS_S) / 2 - RING);
    o->empty_text = theme_label(o->empty, &font_body_16, C_ACCENT, 0);
    lv_obj_set_pos(o->empty_text, CHIP_PAD - RING + PLUS_S + 6, (CHIP_H - LH_14) / 2 - RING);
    o->empty_dash = 0;
    o->more = round_box(o->strip, MORE_W, C_RAISED);
    gesture_bind(o->more, on_row_button, r * 16 + T_MORE);
    o->more_text = theme_label(o->more, &font_label_14, C_SECOND, 0);
    lv_obj_center(o->more_text);
    o->pill =theme_box(s.card, 0, 1, 60, ROW_H - 2, C_SURFACE);
    lv_obj_set_style_radius(o->pill, R_TILE, 0);
    lv_obj_set_style_border_width(o->pill, RING, 0);
    lv_obj_set_style_border_color(o->pill, rgb(C_SURFACE), 0);
    gesture_bind(o->pill, on_row_button, r * 16 + T_PILL);
    o->pill_text = theme_label(o->pill, &font_label_14, C_SECOND, 0);
    lv_obj_align(o->pill_text, LV_ALIGN_LEFT_MID, PILL_PAD - RING, 0);
    o->pill_chev = theme_icon(o->pill, &icon_next_12, C_SECOND);
    lv_obj_align(o->pill_chev, LV_ALIGN_RIGHT_MID, -(PILL_PAD - RING), 0);
}

static void line_create(struct line_objs *o, lv_obj_t *card, int i)
{
    o->sep = theme_box(card, LABEL_X, 0, CARD_W - LABEL_X, 1, C_RAISED);
    o->box = theme_box(card, 2, 0, CARD_W - 4, LINE_H - 2, C_SURFACE);
    lv_obj_set_style_radius(o->box, R_TILE, 0);
    lv_obj_set_style_border_width(o->box, RING, 0);
    lv_obj_set_style_border_color(o->box, rgb(C_SURFACE), 0);
    gesture_bind(o->box, on_line, T_LINE + i);
    o->name = theme_label(o->box, &font_body_16, C_PRIMARY, 0);
    lv_obj_align(o->name, LV_ALIGN_LEFT_MID, LABEL_X - 2 - RING, 0);
    o->chev = theme_icon(o->box, &icon_next_12, C_SECOND);
    lv_obj_align(o->chev, LV_ALIGN_RIGHT_MID, -(LABEL_X - 2 - RING), 0);
    o->value = theme_label(o->box, &font_body_16, C_SECOND, 0);
    theme_one_line(o->value, 200);
    lv_obj_set_style_text_align(o->value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(o->value, LV_ALIGN_RIGHT_MID, -(LABEL_X - 2 - RING) - CHEVRON - 6, 0);
    o->dot = theme_box(o->box, 0, (LINE_H - 2 - 10) / 2 - RING, 10, 10, C_SECOND);
    lv_obj_set_style_radius(o->dot, LV_RADIUS_CIRCLE, 0);
    o->value_set = 0;
}

static lv_obj_t *card_create(lv_obj_t *parent)
{
    lv_obj_t *c = theme_box(parent, CARD_X, 0, CARD_W, ROW_H, C_SURFACE);
    lv_obj_set_style_radius(c, R_CARD, 0);
    gesture_bind(c, on_page, T_PAGE);
    return c;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.page = theme_box(root, 0, UI_TOPBAR_H, UI_W, UI_H - UI_TOPBAR_H, C_BG);
    gesture_bind(s.page, on_page, T_PAGE);
    s.body = theme_box(s.page, 0, 0, UI_W, UI_H, C_BG);
    lv_obj_set_style_bg_opa(s.body, LV_OPA_TRANSP, 0);
    gesture_bind(s.body, on_page, T_PAGE);
    s.banner = theme_box(s.body, CARD_X, TOP, CARD_W, BANNER_H, C_ACCENT_BG);
    lv_obj_set_style_radius(s.banner, R_TILE, 0);
    s.banner_text = theme_label(s.banner, &font_label_14, C_ACCENT, 0);
    lv_obj_align(s.banner_text, LV_ALIGN_LEFT_MID, LABEL_X, 0);
    s.banner_count = theme_label(s.banner, &font_label_14, C_SECOND, 0);
    lv_obj_align(s.banner_count, LV_ALIGN_RIGHT_MID, -LABEL_X, 0);
    s.card = card_create(s.body);
    for (int r = 0; r < ROWS; r++)
        row_create(&s.ro[r], r);
    s.hint = theme_label(s.body, &font_label_14, C_SECOND, 0);
    theme_one_line(s.hint, CARD_W - 2 * LABEL_X);
    s.hint_set = 0;
    s.card2 = card_create(s.body);
    s.card3 = card_create(s.body);
    for (int i = 0; i < LINES; i++)
        line_create(&s.lo[i], i < LINES - 1 ? s.card2 : s.card3, i);
    dock_create(&s.dock, root);
    dock_ringed(&s.dock);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_dock, T_DOCK);
    sheet_create_once();
}

/* ---------------------------------------------------------------- refreshing */

/* a chip as drawn: its words, colours and widths (the name's, what it does' after it, 0 = not shown) */
struct chip_look {
    char name[40], what[48];
    uint32_t dot, nc, wc;
    int nw, ww, w;
};

static void chip_measure(struct ui_ctx *ui, const struct item *it, struct chip_look *k)
{
    const struct control *l = item_link(ui, it);
    k->dot = chip_words(ui, l, k->name, sizeof k->name, k->what, sizeof k->what);
    k->nc = C_PRIMARY;
    k->wc = C_SECOND;
    int p = it->global ? CP_NONE : control_link_problem(ui->rig, l);
    if (it->off) {                                  /* kept, does nothing: grey, "off" (the hint says why) */
        lv_snprintf(k->what, sizeof k->what, "%s", T(MSG_CTLKEY_OFF));
        k->nc = k->wc = C_QUIET;
        k->dot = k->dot ? C_QUIET : 0;
    } else if (p != CP_NONE) {                      /* broken: what is wrong, in amber */
        if (!k->name[0] || p == CP_NO_BLOCK)
            lv_snprintf(k->name, sizeof k->name, "%s", problem_words(p));
        else
            lv_snprintf(k->what, sizeof k->what, "%s", problem_words(p));
        if (p == CP_NO_BLOCK)
            k->what[0] = 0;
        k->nc = C_SECOND;
        k->wc = C_ACCENT;
        k->dot = 0;
    } else if (it->global) {                        /* every preset's: grey */
        k->nc = C_SECOND;
        k->dot = k->dot ? C_QUIET : 0;
    }
    k->nw = text_w(k->name, &font_body_16);
    k->ww = k->what[0] ? text_w(k->what, &font_body_16) : 0;
    int in = k->dot ? DOT + DOT_GAP : 0, room = (s.chip_max > 0 ? s.chip_max : CHIP_MAX) - 2 * CHIP_PAD - in;
    if (k->nw + (k->ww ? DOT_GAP + k->ww : 0) > room) {   /* too wide: what it does goes whole, the name is cut last */
        k->ww = 0;
        k->nw = k->nw > room ? room : k->nw;
    }
    k->w = 2 * CHIP_PAD + in + k->nw + (k->ww ? DOT_GAP + k->ww : 0);
}

/* chip object c showing item `it` at x */
static void chip_fill(struct ui_ctx *ui, struct chip *c, const struct item *it, int x, int cursor)
{
    struct chip_look k;
    chip_measure(ui, it, &k);
    int in = k.dot ? DOT + DOT_GAP : 0;
    pos(c->box, x, (ROW_H - CHIP_H) / 2);
    size(c->box, k.w, CHIP_H);
    ring(c->box, C_RAISED, cursor);
    show(c->dot, k.dot != 0);
    if (k.dot)
        theme_set_bg(c->dot, k.dot);
    set_kept(c->name, &c->name_set, k.name);
    theme_set_color(c->name, k.nc);
    pos(c->name, CHIP_PAD - RING + in, (CHIP_H - LH_14) / 2 - RING);
    size(c->name, k.nw > 0 ? k.nw : 1, LH_14);
    show(c->what, k.ww > 0);
    if (k.ww) {
        set_kept(c->what, &c->what_set, k.what);
        theme_set_color(c->what, k.wc);
        pos(c->what, CHIP_PAD - RING + in + k.nw + DOT_GAP, (CHIP_H - LH_14) / 2 - RING);
        size(c->what, k.ww, LH_14);
    }
}

/* the width of row r's item k: a chip, or after them the "+" ("Add an action" on an empty row) */
static int item_w(struct ui_ctx *ui, int r, int k)
{
    const struct row *w = &s.rows[r];
    if (k >= w->n)
        return w->n ? CHIP_H : 2 * CHIP_PAD + PLUS_S + 6 + text_w(T(MSG_CTLKEY_ADD), &font_body_16);
    struct chip_look look;
    chip_measure(ui, &w->it[k], &look);
    return look.w;
}
static void row_refresh(struct ui_ctx *ui, int r, int y, int lw)
{
    struct row_objs *o = &s.ro[r];
    const struct row *w = &s.rows[r];
    struct rig *rig = ui->rig;
    show(o->label, 1);
    show(o->strip, 1);
    show(o->line, r > 0);
    pos(o->line, LABEL_X, y);
    theme_set_text(o->label, T(w->label));
    pos(o->label, LABEL_X, y + (ROW_H - LH_14) / 2);
    /* the pill at the right (a preset): where the links come from */
    int quiet = !global_links(ui, w->key, w->hold, w->alt, -1), pill = !s.global;
    int right = CARD_W - 6;
    show(o->pill, pill);
    if (pill) {
        int src = control_source(rig, w->key, key_modes(w->key), w->hold, w->alt);
        const char *t = quiet && src == CS_GLOBAL ? T(MSG_CTLKEY_THIS_PRESET) : every_or_this(src);
        int pw = PILL_PAD + text_w(t, &font_label_14) + (quiet ? 0 : 5 + CHEVRON) + PILL_PAD;
        right -= pw;
        pos(o->pill, right, y + 1);
        size(o->pill, pw, ROW_H - 2);
        theme_set_text(o->pill_text, t);
        theme_set_color(o->pill_text, quiet ? C_QUIET : C_SECOND);
        show(o->pill_chev, !quiet);
        ring(o->pill, C_SURFACE, s.cur == ITEM(IK_PILL, r, 0));
        right -= 8;
    }
    /* the chips and the "+" in the strip, from the first shown; the cursor's in view */
    int sx = LABEL_X + lw + 8, sw = right - sx;
    pos(o->strip, sx, y);
    size(o->strip, sw > 10 ? sw : 10, ROW_H);
    int cur = I_ROW(s.cur) == r && (I_KIND(s.cur) == IK_CHIP || I_KIND(s.cur) == IK_ADD)
              ? (I_KIND(s.cur) == IK_ADD ? w->n : I_K(s.cur)) : -1;
    /* a chip at most as wide as leaves the "+" beside it (and, with chips out of the strip, their count) */
    int addw = item_w(ui, r, w->n), all = addw;
    s.chip_max = CHIP_MAX < sw - CHIP_GAP - CHIP_H ? CHIP_MAX : sw - CHIP_GAP - CHIP_H;
    for (int k = 0; k < w->n; k++)
        all += item_w(ui, r, k) + CHIP_GAP;
    int room = all <= sw ? sw : sw - MORE_W - CHIP_GAP;   /* too many: room for how many more at the right */
    if (room < sw && s.chip_max > room - CHIP_GAP - CHIP_H)
        s.chip_max = room - CHIP_GAP - CHIP_H;
    if (s.first[r] >= w->n)
        s.first[r] = 0;
    if (cur >= 0 && cur < s.first[r])
        s.first[r] = cur;
    if (cur >= 0)
        for (;;) {
            int x = 0;
            for (int k = s.first[r]; k <= cur; k++)
                x += item_w(ui, r, k) + CHIP_GAP;
            if (x - CHIP_GAP <= room || s.first[r] >= cur)
                break;
            s.first[r]++;
        }
    int x = 0, j = 0, k = s.first[r];
    for (; k < w->n && j < CHIPS; k++) {
        int iw = item_w(ui, r, k);
        if (x + iw > room && k > s.first[r])
            break;
        show(o->chip[j].box, 1);
        chip_fill(ui, &o->chip[j], &w->it[k], x, cur == k);
        x += iw + CHIP_GAP;
        j++;
    }
    int hidden = w->n - j;
    for (; j < CHIPS; j++)
        show(o->chip[j].box, 0);
    int fits = k == w->n && x + addw <= room;       /* the "+" after the last chip only */
    show(o->add, w->n > 0 && fits);
    /* chips out of the strip: how many, a tap shows the next ones */
    show(o->more, hidden > 0);
    if (hidden > 0) {
        char t[8];
        lv_snprintf(t, sizeof t, "+%d", hidden);
        theme_set_text(o->more_text, t);
        pos(o->more, sw - MORE_W, (ROW_H - CHIP_H) / 2);
    }
    show(o->empty, w->n == 0 && fits);
    if (w->n) {
        pos(o->add, x, (ROW_H - CHIP_H) / 2);
        ring(o->add, C_RAISED, cur == w->n);
    } else {
        int ew = item_w(ui, r, 0);
        pos(o->empty, 0, (ROW_H - CHIP_H) / 2);
        size(o->empty, ew, CHIP_H);
        theme_set_text(o->empty_text, T(MSG_CTLKEY_ADD));
        lv_opa_t ro = cur == 0 ? LV_OPA_COVER : LV_OPA_TRANSP;
        theme_set_border(o->empty, C_PRIMARY);
        if (lv_obj_get_style_border_opa(o->empty, 0) != ro)
            lv_obj_set_style_border_opa(o->empty, ro, 0);
        uint8_t dash = cur != 0;
        if (dash != o->empty_dash) {
            o->empty_dash = dash;
            lv_obj_invalidate(o->empty);
        }
    }
}

/* a chip shown as off for reason `why` */
static int any_off(int why)
{
    for (int r = 0; r < s.nrows; r++)
        for (int i = 0; i < s.rows[r].n; i++)
            if (s.rows[r].it[i].off == why)
                return 1;
    return 0;
}

/* the second function's hint, and why its off chips are off when there are some */
static void second_hint(char *out, unsigned size)
{
    if (any_off(OFF_SECOND))
        lv_snprintf(out, size, "%s %s", T(MSG_CTLKEY_SECOND_HINT), T(MSG_CTLKEY_HOLD_OFF));
    else
        lv_snprintf(out, size, "%s", T(MSG_CTLKEY_SECOND_HINT));
}

/* the hint under the rows: why chips are off, why Press acts late, the toe switch, listening for a CC, the global
   table */
static void hint_text(struct ui_ctx *ui, char *out, unsigned size)
{
    out[0] = 0;
    if (s.listening) {
        lv_snprintf(out, size, "%s", T(MSG_CTLKEY_LISTEN_HINT));
    } else if (s.global) {
        if (any_off(OFF_SECOND))
            second_hint(out, size);
        else
            lv_snprintf(out, size, T(MSG_CTLKEY_GLOBAL_HINT), ui_key_name(s.key));
    } else if (s.key == CK_TOE || pedal1()) {
        const struct control *l = control_first(ui->rig, CK_TOE, CM_ALL, 0, CA_FN);
        if (l && l->arg == FSF_EXP_AB)
            lv_snprintf(out, size, "%s", T(MSG_CTLKEY_TOE_HINT));
    } else if (s.key < CK_KEYS) {
        int late = footswitch_acts_late(ui, s.key, s.mode);
        if (any_off(OFF_GATE))
            lv_snprintf(out, size, "%s", T(MSG_CTLKEY_GATE_HINT));
        else if (s.alternate)
            second_hint(out, size);
        else if (late == FS_LATE_SECOND)
            lv_snprintf(out, size, "%s", T(MSG_CTLKEY_SECOND_HINT));
        else if (late == FS_LATE_HOLD)
            lv_snprintf(out, size, "%s", T(MSG_CTLKEY_LATE_HOLD));
        else if (late == FS_LATE_PAIR)
            lv_snprintf(out, size, "%s", T(MSG_CTLKEY_LATE_PAIR));
    }
}

/* object `obj` showing line i */
static void line_refresh(struct ui_ctx *ui, int obj, int i)
{
    struct line_objs *o = &s.lo[obj];
    struct rig *r = ui->rig;
    const struct preset_controls *c = table(ui);
    char value[64] = "";
    uint32_t dot = 0;
    const char *name = "";
    switch (s.lines[i]) {
    case L_SECOND: {
        int v = control_keymode(c, s.key, s.mode, s.global);
        v = v < 0 ? control_keymode(&r->global, s.key, s.mode, 1) : v;
        name = T(MSG_CTLKEY_SECOND_FN);
        lv_snprintf(value, sizeof value, "%s", T(v == 1 ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
        break;
    }
    case L_AUTO: {                                  /* where the second function is decided */
        const struct preset_controls *a = auto_table(ui);
        static const uint8_t secs[ALT_AUTO_COUNT] = ALT_AUTO_SECONDS;
        int v = (a ? a : &r->global)->alt_auto[s.key] % ALT_AUTO_COUNT;
        name = T(MSG_CTLKEY_AUTO_FN);
        if (v)
            lv_snprintf(value, sizeof value, T(MSG_CTLKEY_AUTO_SECS), secs[v]);
        else
            lv_snprintf(value, sizeof value, "%s", T(MSG_FSKEYS_OFF));
        break;
    }
    case L_NAME:
    case L_NAME2: {                                 /* the second function's: its own colour, if it has one */
        int alt = s.lines[i] == L_NAME2;
        int col = control_colours((struct preset_controls *)c, s.mode, alt)[s.key] & 7;
        const char *label = alt ? c->alt_label[s.key] : c->label[s.key];
        name = T(alt ? MSG_CTLKEY_NAME_COLOUR2 : MSG_CTLKEY_NAME_COLOUR);
        lv_snprintf(value, sizeof value, "%s", label[0] ? label : T(MSG_CTLKEY_AUTOMATIC));
        dot = col ? theme_led_colour(col) : 0;
        break;
    }
    case L_TOE: {
        const struct control *l = control_first(r, CK_TOE, CM_ALL, 0, CA_FN);
        name = T(MSG_CTLMAP_TOE);
        if (l && l->arg == FSF_EXP_AB)                  /* what it does to this screen's pedal */
            lv_snprintf(value, sizeof value, "%s", T(MSG_CTLKEY_FLIPS));
        else
            fs_key_words(ui, CK_TOE, CM_PRESET, 0, FSW_PLUS, value, sizeof value);
        break;
    }
    case L_CAL: {
        int n = s.key == CK_EXP2;
        name = T(MSG_CTLKEY_CALIBRATE);
        lv_snprintf(value, sizeof value, T(MSG_CTLKEY_CAL_VALUE), ui->globals->exp_min[n], ui->globals->exp_max[n]);
        break;
    }
    default: {
        static char t[64] SDRAM_BSS;
        char pn[8];
        lv_snprintf(t, sizeof t, T(MSG_CTLKEY_ONLY_THIS), ui_key_name(s.key));
        name = t;
        preset_label(r->index, pn);
        lv_snprintf(value, sizeof value, "%s %s", pn, r->preset.name);
        break;
    }
    }
    theme_set_text(o->name, name);
    set_kept(o->value, &o->value_set, value);
    ring(o->box, C_SURFACE, s.cur == ITEM(IK_LINE, i, 0));
    /* the value's width: what the name leaves */
    lv_obj_update_layout(o->name);
    int room = CARD_W - 4 - 2 * (LABEL_X - 2) - lv_obj_get_width(o->name) - 16 - CHEVRON - 6 - (dot ? 16 : 0);
    int vw = text_w(value, &font_body_16);
    vw = vw > room ? room : vw;
    size(o->value, vw > 1 ? vw : 1, LH_14);
    show(o->dot, dot != 0);
    if (dot) {
        theme_set_bg(o->dot, dot);
        pos(o->dot, CARD_W - 4 - (LABEL_X - 2) - CHEVRON - 6 - vw - 6 - 10 - RING, (LINE_H - 2 - 10) / 2 - RING);
    }
}

static void done_pill(int i, int held);
static void pick_pedal(int i);
static void pick_mode(int i);

/* a key of one mode at a time (the footswitches, BANK - / +, the pairs): the modes as segments in the bar; not the
   preset's key, which is preset mode only */
static int has_modes(void)
{
    return s.key < CK_AGAIN;
}

/* the modes' names, as the footswitch map's */
static const char *const *mode_names(void)
{
    static const char *names[3] SDRAM_BSS;
    names[0] = T(MSG_TOP_PILL_PRESET);
    names[1] = T(MSG_TOP_PILL_STOMP);
    names[2] = T(MSG_TOP_PILL_SCENES);
    return names;
}

/* the modes' segments, left of the state or Done at the right end */
static void bar_modes(void)
{
    if (has_modes())
        top_bar_segments(mode_names(), 3, s.mode == CM_PRESET ? 0 : s.mode == CM_STOMP ? 1 : 2, pick_mode);
}

/* the bar: the key, the mode (or the pedal's side and position; the segments when the key has them), what the key's
   group is now */
static void bar_refresh(struct ui_ctx *ui)
{
    static const uint16_t in_mode[] = { 0, MSG_CTLKEY_IN_PRESET, MSG_CTLKEY_IN_STOMP, 0, MSG_CTLKEY_IN_SCENES };
    struct rig *r = ui->rig;
    char title[48], note[64];
    if (s.key < CK_KEYS)
        lv_snprintf(title, sizeof title, T(MSG_CTLKEY_SWITCH), ui_key_name(s.key));
    else if (s.key >= CK_COMBO && s.key < CK_AGAIN)
        lv_snprintf(title, sizeof title, T(MSG_CTLKEY_PAIR), ui_key_name(s.key));
    else if (s.key == CK_TOE)
        lv_snprintf(title, sizeof title, "%s", T(MSG_CTLMAP_TOE));
    else if (CK_IS_PEDAL(s.key))
        lv_snprintf(title, sizeof title, T(MSG_CTLKEY_EXP), s.key == CK_EXP2 ? 2 : 1);
    else if (CK_IS_MIDI(s.key))
        lv_snprintf(title, sizeof title, "MIDI CC %d", s.key - CK_MIDI);
    else
        lv_snprintf(title, sizeof title, "%s", ui_key_name(s.key));
    if (CK_IS_PEDAL(s.key)) {                       /* where the pedal is: only this line follows it */
        float p = ui->pedals->pos[s.key == CK_EXP2];
        int pct = (int)(p * 100.0f + 0.5f);
        s.last_pos = p;
        if (pedal1()) {
            char side[40];
            lv_snprintf(side, sizeof side, T(MSG_CTLKEY_SIDE_ACTIVE), r->preset.exp_group ? "B" : "A");
            lv_snprintf(note, sizeof note, "%s \xC2\xB7 %d %%", side, pct);
        } else {
            lv_snprintf(note, sizeof note, "%s \xC2\xB7 %d %%", T(MSG_CTLKEY_IN_EVERY), pct);
        }
    } else {
        lv_snprintf(note, sizeof note, "%s", T(s.key >= CK_TOE ? MSG_CTLKEY_IN_EVERY : in_mode[s.mode]));
    }
    top_bar_sub_note(title, has_modes() ? 0 : note);   /* the segments say the mode */
    if (s.global) {
        static struct top_pill done SDRAM_BSS;
        done.text = T(MSG_CTLKEY_DONE);
        done.icon = 0;
        done.look = TOP_PILL_LIT;
        top_bar_pills(&done, 1, done_pill);
        bar_modes();
        return;
    }
    if (CK_IS_PEDAL(s.key)) {
        static char names[2][16] SDRAM_BSS;
        static const char *pedals[2] SDRAM_BSS;
        for (int i = 0; i < 2; i++) {
            lv_snprintf(names[i], sizeof names[i], T(MSG_SETTINGS_EXP_PEDAL), i + 1);
            pedals[i] = names[i];
        }
        top_bar_segments(pedals, 2, s.key == CK_EXP2, pick_pedal);
        return;
    }
    if (s.key < CK_TOE || CK_IS_EXT(s.key)) {      /* the key's group on or off now */
        int mode = key_modes(s.key) == CM_ALL ? footswitch_mode_bit(ui) : s.mode;
        int st = control_state(r, s.key, mode, 0);
        const struct control *b = control_first(r, s.key, mode, 0, CA_BLOCK);
        if (st >= 0) {
            char name[24], text[48];
            const char *bare = T(st ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF);
            if (b && rig_slot_used(r, b->slot)) {   /* "Blues OD is on", or "On" when the segments need the room */
                ui_slot_name(ui, b->slot, name, sizeof name);
                lv_snprintf(text, sizeof text, T(st ? MSG_CTLKEY_IS_ON : MSG_CTLKEY_IS_OFF), name);
                top_bar_status_or(text, bare, st ? theme_menu_color(r->preset.slot[b->slot].menu) : C_QUIET,
                                  has_modes() ? top_bar_segments_width(mode_names(), 3) + UI_GAP : 0);
            } else {
                top_bar_status(bare, st ? C_ACCENT : C_QUIET);
            }
        }
    }
    bar_modes();
}

/* the order's places: item i's top and height in the body (scrolling to the cursor) */
static void place_item(int item, int y, int h)
{
    int i = order_at(item);
    if (i >= 0) {
        s.item_y[i] = y;
        s.item_h[i] = h;
    }
}

static void refresh(struct ui_ctx *ui)
{
    struct rig *r = ui->rig;
    if (r->loads != s.loads) {                      /* another preset under the screen */
        s.loads = r->loads;
        sheet_close_all();
        if (s.listening) {
            s.listening = 0;
            ui_learn_cc(0);
        }
        s.scan_on = 0;
    }
    if (s.listening && ui->learned_cc != cc_heard)
        s.listening = 0;                            /* stopped elsewhere */
    collect(ui);
    order_build();
    cursor_fix();
    bar_refresh(ui);
    int midi = CK_IS_MIDI(s.key);
    s.page_h = UI_H - UI_TOPBAR_H - (midi ? UI_DOCK_H : 0);
    size(s.page, UI_W, s.page_h);
    int y = TOP;
    /* Editing every preset */
    show(s.banner, s.global);
    if (s.global) {
        pos(s.banner, CARD_X, y);
        theme_set_text(s.banner_text, T(MSG_CTLKEY_BANNER));
        char count[64] = "";
        if (s.scan_on && s.scan_at >= PRESET_COUNT && s.scan_count)     /* counted: how many keep their own */
            lv_snprintf(count, sizeof count, T(s.scan_count == 1 ? MSG_CTLKEY_COUNT1 : MSG_CTLKEY_COUNT),
                        s.scan_count);
        theme_set_text(s.banner_count, count);
        y += BANNER_H + GAP;
    }
    /* the rows */
    int lw = LABEL_MIN;
    for (int k = 0; k < s.nrows; k++) {
        int t = text_w(T(s.rows[k].label), &font_body_16);
        lw = t > lw ? t : lw;
    }
    lw = lw > LABEL_MAX ? LABEL_MAX : lw;
    pos(s.card, CARD_X, y);
    size(s.card, CARD_W, s.nrows * ROW_H);
    for (int k = 0; k < ROWS; k++) {
        struct row_objs *o = &s.ro[k];
        if (k >= s.nrows) {
            show(o->label, 0);
            show(o->strip, 0);
            show(o->line, 0);
            show(o->pill, 0);
            continue;
        }
        row_refresh(ui, k, k * ROW_H, lw);
        for (int j = 0; j < s.rows[k].n; j++)
            place_item(ITEM(IK_CHIP, k, j), y + k * ROW_H, ROW_H);
        place_item(ITEM(IK_ADD, k, 0), y + k * ROW_H, ROW_H);
        place_item(ITEM(IK_PILL, k, 0), y + k * ROW_H, ROW_H);
    }
    y += s.nrows * ROW_H;
    /* the hint */
    char hint[160];
    hint_text(ui, hint, sizeof hint);
    show(s.hint, hint[0] != 0);
    if (hint[0]) {
        set_kept(s.hint, &s.hint_set, hint);
        pos(s.hint, CARD_X + LABEL_X, y + 4);
        y += 4 + HINT_H + 5 + GAP;
    } else {
        y += GAP;
    }
    /* the rows that open something: the key's, then (the global table) Change it only here */
    int n2 = 0, only = 0;
    for (int i = 0; i < s.nlines; i++)
        if (s.lines[i] == L_ONLY)
            only = 1;
        else
            n2++;
    show(s.card2, n2 > 0);
    show(s.card3, only);
    if (n2) {
        pos(s.card2, CARD_X, y);
        size(s.card2, CARD_W, n2 * LINE_H);
    }
    /* objects 0.. in the key's card, the last one in Change it only here's */
    for (int i = 0; i < LINES; i++)
        s.obj_line[i] = -1;
    for (int l = 0, k2 = 0; l < s.nlines; l++)
        s.obj_line[s.lines[l] == L_ONLY ? LINES - 1 : k2++] = l;
    for (int i = 0; i < LINES; i++) {
        struct line_objs *o = &s.lo[i];
        int idx = s.obj_line[i];
        show(o->box, idx >= 0);
        show(o->sep, idx >= 0 && i < LINES - 1 && i > 0);
        if (idx < 0)
            continue;
        int ly = i < LINES - 1 ? i * LINE_H : 0;
        pos(o->sep, LABEL_X, ly);
        pos(o->box, 2, ly + 1);
        line_refresh(ui, i, idx);
        place_item(ITEM(IK_LINE, idx, 0), (i < LINES - 1 ? y : y + n2 * LINE_H + (n2 ? GAP : 0)) + ly, LINE_H);
    }
    if (n2)
        y += n2 * LINE_H + GAP;
    if (only) {
        pos(s.card3, CARD_X, y);
        size(s.card3, CARD_W, LINE_H);
        y += LINE_H + GAP;
    }
    s.content_h = y - GAP + 10;
    size(s.body, UI_W, s.content_h > s.page_h ? s.content_h : s.page_h);
    /* scrolling: the cursor in view after a move, else where the finger left it */
    int at = order_at(s.cur);
    if (s.follow && at >= 0) {
        if (s.item_y[at] - SCROLL_PAD < s.scroll)
            s.scroll = s.item_y[at] - SCROLL_PAD;
        if (s.item_y[at] + s.item_h[at] + SCROLL_PAD > s.scroll + s.page_h)
            s.scroll = s.item_y[at] + s.item_h[at] + SCROLL_PAD - s.page_h;
    }
    s.follow = 0;
    int most = s.content_h - s.page_h;
    s.scroll = s.scroll > most ? most : s.scroll;
    s.scroll = s.scroll < 0 ? 0 : s.scroll;
    pos(s.body, 0, -s.scroll);
    /* MIDI: the controller on knob 1 */
    for (int i = 0; i < DOCK_CELLS; i++)
        show(s.dock.cell[i].box, midi);
    if (midi) {
        char cc[24];
        lv_snprintf(cc, sizeof cc, "CC %d", s.key - CK_MIDI);
        dock_set(&s.dock, 0, T(MSG_CTLKEY_CONTROLLER), "", s.listening ? T(MSG_CTLKEY_LISTENING) : cc, -1,
                 C_ACCENT, 0);
        dock_empty(&s.dock, 1);
        dock_empty(&s.dock, 2);
        dock_ring(&s.dock, 0, s.cur == ITEM(IK_CTRL, 0, 0));
    }
    /* an open sheet is filled by what changes it (playing changes nothing there; another preset closes it) */
}

/* ---------------------------------------------------------------- the screen */

static void done_pill(int i, int held)
{
    (void)i;
    (void)held;
    go_back(ui_context());
    ui_context()->rev++;
}

/* the mode edited (the bar's segments): the same key, or A when the key is not one of that mode */
static void set_mode(struct ui_ctx *ui, int mode)
{
    if (mode == s.mode)
        return;
    s.mode = mode;
    if (!key_ok(s.mode, s.key))
        s.key = 0;
    collect(ui);
    s.follow = 1;
    ui->rev++;
}

static void pick_mode(int i)
{
    static const uint8_t bit[3] = { CM_PRESET, CM_STOMP, CM_SCENE };
    set_mode(ui_context(), bit[i % 3]);
}

static void pick_pedal(int i)
{
    struct ui_ctx *ui = ui_context();
    int key = i ? CK_EXP2 : ui->rig->preset.exp_group ? CK_EXP1B : CK_EXP1A;
    if (key == s.key || (i == 0 && pedal1()))
        return;
    s.key = key;
    collect(ui);
    cursor_home(key);
    s.scroll = 0;
    s.follow = 1;
    ui->rev++;
}

/* the count of Editing every preset: a few places per tick from the state's start; dropped on leaving it */
static void scan_tick(struct ui_ctx *ui)
{
    if (!s.global) {
        s.scan_on = 0;
        return;
    }
    if (!s.scan_on || s.scan_key != s.key || s.scan_mode != s.mode || s.scan_loads != ui->rig->loads) {
        s.scan_on = 1;
        s.scan_at = s.scan_count = 0;
        s.scan_key = s.key;
        s.scan_mode = s.mode;
        s.scan_loads = ui->rig->loads;
    }
    if (s.scan_at >= PRESET_COUNT)
        return;
    for (int n = 0; n < SCAN_STEP && s.scan_at < PRESET_COUNT; n++, s.scan_at++) {
        int any = 0;
        for (int r = 0; r < s.nrows && !any; r++)   /* a key once (Press and Hold are the same key) */
            if (!r || s.rows[r].key != s.rows[r - 1].key)
                any = control_preset_sets(ui->rig, s.scan_at, s.rows[r].key, key_modes(s.rows[r].key));
        s.scan_count += any;
    }
    if (s.scan_at >= PRESET_COUNT)
        ui->rev++;                                  /* the number shows */
}

static void tick(struct ui_ctx *ui)
{
    if (CK_IS_PEDAL(s.key)) {                       /* the pedal moved: its position in the bar's note */
        float d = ui->pedals->pos[s.key == CK_EXP2] - s.last_pos;
        if (d > 0.004f || d < -0.004f)
            ui->rev++;
    }
    scan_tick(ui);
}

/* opened on ui_controls' key, mode and link when given; back from the destination screen as it was */
static void enter(struct ui_ctx *ui)
{
    s.global = ui->ctl_global;
    if (!ui->ctl_global)
        s.from_sheet = 0;                           /* the global table left meanwhile (GLOBAL, SAVE...) */
    if (ui->controls_key >= 0 || ui->controls_mode) {
        s.mode = ui->controls_mode ? ui->controls_mode : footswitch_mode_bit(ui);
        if (ui->controls_key >= 0)
            s.key = ui->controls_key;
        s.global_entry = ui->ctl_global;
        s.from_sheet = 0;
        s.ret_key = -1;
        s.scroll = 0;
        s.first[0] = s.first[1] = 0;
        s.nkept[0] = s.nkept[1] = s.nkept[2] = 0;   /* opened anew: no links kept from a source turned */
        s.listening = 0;
        s.scan_on = 0;
        sheet_close_all();
        if (!key_ok(s.mode, s.key))
            s.key = 0;
        collect(ui);
        cursor_home(s.key);
    } else if (!s.mode) {
        s.mode = footswitch_mode_bit(ui);
        s.ret_key = -1;
    }
    if (!key_ok(s.mode, s.key))
        s.key = 0;
    s.loads = ui->rig->loads;
    collect(ui);
    for (int r = 0; r < s.nrows; r++)               /* back with a new link: the cursor on its chip */
        for (int k = 0; k < s.rows[r].n; k++)
            if (!s.rows[r].it[k].global && s.rows[r].it[k].idx == ui->controls_link)
                s.cur = ITEM(IK_CHIP, r, k);
    ui->controls_key = -1;
    ui->controls_mode = 0;
    ui->controls_link = -1;
    s.follow = 1;
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    sheet_close_all();
    s.listening = 0;
    s.scan_on = 0;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (s.sheet != SH_NONE && sheet_shown(&s.sh))
        return sheet_input(ui, ev);
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        int at = order_at(s.cur);
        if (s.norder) {
            at = ((at + d) % s.norder + s.norder) % s.norder;
            s.cur = s.order[at];
        }
        s.follow = 1;
        ui->rev++;
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB1);
    if (d) {
        if (CK_IS_MIDI(s.key))                      /* the controller: the CC */
            step_cc(ui, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {                 /* acts on release: held = remove */
        ui_menu_down();
        return 1;
    }
    if (ui_menu_held(ev)) {
        remove_at(ui, s.cur);
        ui->rev++;
        return 1;
    }
    if (ui_menu_click(ev)) {
        activate(ui, s.cur);
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        ui_tab(SCR_CHAIN);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_CTRL)) {
        go_back(ui);
        ui->rev++;
        return 1;
    }
    return 0;
}

const struct screen screen_controls = { create, enter, refresh, input, leave, tick };
