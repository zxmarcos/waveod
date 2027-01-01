/*
 * Footswitches (CTRL on the PRESET / STOMP / CENAS tabs): the footswitches and the pedals laid out where they sit,
 * each with what it does in the mode shown, which the top bar's three mode pills choose (the one the footswitches
 * play now has an amber icon). The top row: EXP 1 (its two sides and its toe switch: the first link, "and N more"),
 * EXP 2 ("Not used" when it has none), BANK - and BANK +. Under it the pairs A + B, B + C, C + D (an empty one
 * dashed). A-D are the stomp home's cards (fs_card_fill: the name, on / off, what holding the key does; the global
 * table's links grey with "Every preset"; a group silenced in this preset says so and what plays elsewhere). Along
 * the bottom: the active preset's key (preset mode), MIDI (the CCs with links), Knobs (the quick knobs: scr_assign.c),
 * Modulators (their overview: scr_mods.c) and, at the right, BANK - & +. Opened from GLOBAL › Controls
 * (ui->ctl_global) it shows the global table: no preset key, knobs or modulators there.
 * A link that does nothing because what it acts on is not there (no block in its slot, an effect not installed, a
 * parameter not found, a modulator that is not an ADSR) puts an amber ring and a warning sign on its card, the
 * reason in the card and in the bar's note; on A-D "Choose" opens that link's destination screen (scr_target.c).
 *
 * The A-D button right of C + D (preset and stomp mode; the list view: the row under EXT FS 2) opens a sheet that
 * makes A-D scene switches (control_map_scenes): on their long press, which keeps what a press does, or on the press
 * itself; in this preset or in every preset (the global table's screen: every preset only). Where they are so, a card
 * takes them out again.
 *
 * The list view (the bar's view button, or CTRL held; remembered in the settings): a row per key on a card, grouped
 * (the footswitches and EXT FS 1 / 2, the pairs and the active preset's key, the pedals, the modulators, the MIDI CCs
 * that have links, the quick knobs), each with its first two links (+n for the others; grey with "Every preset" when
 * they are the global table's); a row opens the key's links screen. The only way to EXT FS 1 / 2's links.
 *
 * Controls: MENU turns = the cursor (the white ring) over the cards and the chips, or the rows; MENU press = open it
 * (a key's links: scr_controls.c; MIDI: the first CC's, or CC 1); EFX = the chain tab; EXP = EXP 1; CTRL held = the
 * other view; EXIT or CTRL (pressed and let go) = back. The footswitches play here as everywhere.
 * Touch: tap a card, a chip or a row = open it; "Choose" = the broken link's destination; swipe to the left = the
 * modulators; drag the list up / down = scroll it.
 */
#include "model/control.h"
#include "model/modulation.h"
#include "model/param_format.h"
#include "model/settings.h"
#include "platform/sdram.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/sheet.h"
#include "ui/widgets/tile.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

/* what the cursor and the taps reach: the cards, the pairs, the bottom strip */
enum {
    IT_A, IT_B, IT_C, IT_D, IT_EXP1, IT_EXP2, IT_BANK_DOWN, IT_BANK_UP,
    IT_AB, IT_BC, IT_CD, IT_BANKS, IT_AGAIN, IT_MIDI, IT_KNOBS, IT_MODS,
    IT_SCENES, IT_COUNT
};
#define CARDS      8                        /* IT_A .. IT_BANK_UP */
#define CHIPS      (IT_SCENES - IT_AB)       /* the pills: the pairs (CK_COMBO + 0..3) and the bottom strip */
#define CARD_H     (FS_KEYS_H - FS_STRIP_H - FS_ROW_GAP)    /* A-D, over the bottom strip */
#define BOTTOM_Y   (FS_KEYS_Y + CARD_H + FS_ROW_GAP)
#define PAIR_COL   ((UI_W - 2 * UI_GUTTER - 7 * FS_COL_GAP) / 8)
#define PAIR_W     (2 * PAIR_COL + FS_COL_GAP)
#define RING       2                        /* a chip's border, the cursor's ring: its content inside */
#define CHIP_PAD   8
#define CHIP_GAP   5                        /* between "A + B" and what it does */
#define BORDER     2                        /* a card's (fs_keys.c) */
#define INSET      8                        /* a card's text from its border */
#define WARN       16                       /* the warning sign */
#define CHOOSE_H   22
#define PAGE_TAG   100                      /* gestures on the page's empty space (swipes) */
#define CHOOSE_TAG 110                      /* .. + 3: A-D's Choose */
#define OPT_TAG    120                      /* .. + OPTS - 1: the A-D sheet's cards */
#define OUTSIDE_TAG 130                     /* the sheet's Close, and outside it */
#define OPT_W      ((UI_W - 3 * OPT_GAP) / 2)
#define OPT_H      40
#define OPT_GAP    6
#define NOTE_H     18
#define CARD_MAX   (2 * CONTROL_MAX)

/* the list view: a row per key (grouped), the cursor on one, scrolled to keep it in view */
#define LIST_Y     (UI_TOPBAR_H + 2)
#define ROW_H      33
#define ROWS       6
#define HINT_Y     (LIST_Y + 2 * LIST_COL_PAD + ROWS * ROW_H + 4)
#define KEY_X      8
#define KEY_W      100
#define WHAT_X     (KEY_X + KEY_W + 8)
#define ENTRIES    56
#define MIDI_ROWS  16                       /* CCs listed (the rest: on the links screen) */

enum { E_HEAD, E_KEY, E_MIDI_NONE, E_KNOBS, E_SCENES };

/* the sheet's cards: two a row (this preset, every preset) */
enum { O_HOLD_HERE, O_HOLD_EVERY, O_PRESS_HERE, O_PRESS_EVERY, O_REMOVE_HERE, O_REMOVE_EVERY, OPTS };

struct entry {
    uint8_t kind;
    uint16_t key;                           /* E_KEY: enum control_key / CK_MIDI + cc; E_HEAD: the title's message */
};

/* a pill: its keys in grey and what it does; an empty one dashed */
struct chip {
    lv_obj_t *box, *keys, *name;
    uint32_t name_set;
    uint8_t dash;
};

static struct {
    lv_obj_t *page;
    struct fs_card cards[CARDS];
    lv_obj_t *warn[CARDS], *choose[4];
    int fix[4];                             /* A-D: the broken link's table index, -1 */
    char broken[4][40];                     /* A-D: a press link's problem, the name when no press link acts */
    struct chip chips[CHIPS];
    const lv_font_t *chip_font;
    int big;                                /* A-D's names in 20 px (else 14) */
    int sel;                                /* IT_* under the cursor */
    int mode;                               /* enum control_mode bit shown */
    int opened;                             /* a card's links were opened: coming back keeps the mode */
    uint32_t tabs;                          /* ui->tabs when shown: a tab or home since then = not coming back */
    /* the list view */
    struct list_col lc;
    lv_obj_t *hint;
    lv_obj_t *what[LIST_COL_MAX], *more[LIST_COL_MAX], *every[LIST_COL_MAX];
    uint32_t what_set[LIST_COL_MAX];
    const lv_font_t *key_font;
    struct entry ent[ENTRIES];
    int nent, lsel, ltop, follow;
    int ctrl_down, ctrl_held;               /* CTRL pressed here; held (the view switched): its release does not go back */
    /* the A-D button and its sheet (on the top layer: made once) */
    lv_obj_t *scenes, *scenes_icon, *scenes_text;
    struct sheet sh;
    lv_obj_t *opt[OPTS], *opt_text[OPTS], *note[2];
    uint8_t sh_opt[OPTS];                   /* the cards shown, in cursor order */
    int sh_n, sh_sel;                       /* their count; the cursor (sh_n = Close) */
} s SDRAM_BSS;

/* cards: A-D, then EXP 1, EXP 2, BANK -, BANK + (the top row, left to right) */
static const uint8_t card_key[CARDS] = { CK_A, CK_B, CK_C, CK_D, CK_EXP1A, CK_EXP2, CK_BANK_DOWN, CK_BANK_UP };

/* the cursor's way: the top row, the pairs, A-D, the bottom strip */
static const uint8_t turn_order[IT_COUNT] = {
    IT_EXP1, IT_EXP2, IT_BANK_DOWN, IT_BANK_UP, IT_AB, IT_BC, IT_CD, IT_SCENES, IT_A, IT_B, IT_C, IT_D,
    IT_AGAIN, IT_MIDI, IT_KNOBS, IT_MODS, IT_BANKS,
};

/* the preset's key only in preset mode, the knobs and the modulators only on a preset */
static int visible(const struct ui_ctx *ui, int it)
{
    if (it == IT_SCENES)                            /* scene mode: A-D are the scenes already */
        return s.mode != CM_SCENE;
    if (it == IT_AGAIN)
        return !ui->ctl_global && s.mode == CM_PRESET;
    if (it == IT_KNOBS || it == IT_MODS)
        return !ui->ctl_global;
    return 1;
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

/* a label that may end in "...": set only when the text is not the one set last */
static void set_kept(lv_obj_t *l, uint32_t *set, const char *t)
{
    uint32_t h = list_col_hash(t);
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, t);
    }
}

/* ---------------------------------------------------------------- links */

/* does link l belong to key in the mode shown (whole: EXP 1's card, both sides and the toe switch) */
static int on_key(int key, const struct control *l, int whole)
{
    if (key == CK_EXP1A && whole)
        return l->key == CK_EXP1A || l->key == CK_EXP1B || l->key == CK_TOE;
    return l->key == key && (key >= CK_TOE || (l->modes & s.mode));
}

/* the table a link runs from: the edited one (global), or on a preset the preset's for the groups it has links in
   and the global one for the others; 0 when the link does nothing now (an ALTERNATE footswitch's function it does
   not play, its long press and momentary links; a FREE one's second function) */
static const struct preset_controls *runs_from(struct ui_ctx *ui, const struct control *l)
{
    int mode = l->key >= CK_TOE ? CM_ALL : s.mode;
    if (!control_acts(ui->rig, l, mode, ui->ctl_global))
        return 0;
    if (ui->ctl_global)
        return &ui->rig->global;
    return control_table(ui->rig, l->key, mode, l->when == CW_HOLD);
}

/* key's links that play, in table order (the preset's, then the global ones; *global[n] = the global table's);
   *silenced = a NOTHING link keeps the global ones out and nothing else plays */
static int key_links(struct ui_ctx *ui, int key, int whole, const struct control **out, uint8_t *global,
                     int *silenced)
{
    int n = 0, quiet = 0;
    const struct preset_controls *tabs[2] = { ui_ctl_table(ui), &ui->rig->global };
    for (int t = 0; t < (ui->ctl_global ? 1 : 2); t++)
        for (int k = 0; k < tabs[t]->count && n < CARD_MAX; k++) {
            const struct control *l = &tabs[t]->c[k];
            if (!on_key(key, l, whole) || runs_from(ui, l) != tabs[t])
                continue;
            if (l->action == CA_NOTHING) {
                quiet = 1;
                continue;
            }
            global[n] = (uint8_t)(t == 1);
            out[n++] = l;
        }
    if (silenced)
        *silenced = quiet && !n;
    return n;
}

static const struct control *links[CARD_MAX] SDRAM_BSS;
static uint8_t link_global[CARD_MAX] SDRAM_BSS;
static const struct control *group[CONTROL_MAX] SDRAM_BSS;

/* the first of key's links that does nothing for want of what it acts on (in the edited table: the one "Choose"
   repairs), its table index; -1 when none. *kind: enum control_problem; *works: how many of its links do act. */
static int problem(struct ui_ctx *ui, int key, int *kind, int *works)
{
    int n = key_links(ui, key, 1, links, link_global, 0), first = -1;
    *works = 0;
    for (int k = 0; k < n; k++) {
        int p = link_global[k] ? CP_NONE : control_link_problem(ui->rig, links[k]);
        if (p == CP_NONE) {
            (*works)++;
        } else if (first < 0) {
            *kind = p;
            first = (int)(links[k] - ui_ctl_table(ui)->c);
        }
    }
    return first;
}

/* the first of key's press links (not its long press) with a problem, as problem() */
static int press_problem(struct ui_ctx *ui, int key, int *kind)
{
    int n = key_links(ui, key, 1, links, link_global, 0);
    for (int k = 0; k < n; k++) {
        int p = link_global[k] || links[k]->when == CW_HOLD ? CP_NONE : control_link_problem(ui->rig, links[k]);
        if (p != CP_NONE) {
            *kind = p;
            return (int)(links[k] - ui_ctl_table(ui)->c);
        }
    }
    return -1;
}

/* a problem in a few words: the card's name, the reason under it, the bar's note ("EXP 1A: No block") */
static void problem_text(struct ui_ctx *ui, int key, int link, int kind, char *name, unsigned nsize, char *why,
                         unsigned wsize, char *note, unsigned notesize)
{
    const struct control *l = &ui_ctl_table(ui)->c[link];
    const char *k = ui_key_name(key == CK_EXP1A ? l->key : key);
    why[0] = 0;
    if (kind == CP_NO_BLOCK) {
        lv_snprintf(name, nsize, "%s", T(MSG_CTLMAP_NO_BLOCK));
        lv_snprintf(why, wsize, "%s", T(MSG_UI_EMPTY_SLOT));
    } else if (kind == CP_NOT_INSTALLED) {
        lv_snprintf(name, nsize, "%s", T(MSG_CTLMAP_NOT_INSTALLED));
        lv_snprintf(why, wsize, "%s", ui_menu_name(ui->rig->preset.slot[l->slot].menu));
    } else if (kind == CP_NO_PARAM) {
        lv_snprintf(name, nsize, "%s", T(MSG_CTLMAP_NO_PARAM));
        ui_slot_name(ui, l->slot, why, wsize);
    } else {
        lv_snprintf(name, nsize, "%s", T(MSG_CTLMAP_NOT_ADSR));
        lv_snprintf(why, wsize, "MOD %d", l->arg + 1);
    }
    lv_snprintf(note, notesize, "%s: %s", k, name);
}

/* what key's press group does in the mode shown, in a few words; *grey = it is the global table's (on a preset) */
static struct fs_what key_what(struct ui_ctx *ui, int key, int *grey, char *out, unsigned size)
{
    const struct rig *r = ui->rig;
    if (ui->ctl_global) {
        int n = control_group_links(r, &r->global, key, s.mode, 0, 0, 1, group, CONTROL_MAX);
        *grey = 0;
        return fs_links_words(ui, group, n > CONTROL_MAX ? CONTROL_MAX : n, FSW_PLUS | FSW_ACTING, out, size);
    }
    *grey = control_from_global(r, key, s.mode, 0, control_alt(r, key, s.mode));
    return fs_key_words(ui, key, s.mode, 0, FSW_PLUS | FSW_ACTING, out, size);
}

/* the first link MIDI CC cc runs (the edited table's; on a preset, the global one where the preset has none), or 0 */
static const struct control *midi_first(struct ui_ctx *ui, int cc, int *global)
{
    const struct preset_controls *c = ui->ctl_global ? &ui->rig->global
                                                     : control_table(ui->rig, CK_MIDI + cc, CM_ALL, 0);
    *global = !ui->ctl_global && c == &ui->rig->global;
    for (int k = 0; k < c->count; k++)
        if (c->c[k].key == CK_MIDI + cc && c->c[k].action != CA_NOTHING)
            return &c->c[k];
    return 0;
}

/* the first MIDI key with links, or 0 */
static int first_midi(struct ui_ctx *ui)
{
    int global;
    for (int cc = 1; cc < 128; cc++)
        if (CK_MIDI_CC_OK(cc) && midi_first(ui, cc, &global))
            return CK_MIDI + cc;
    return 0;
}

/* ---------------------------------------------------------------- words */

/* a link in a few words, without its key (the row names it): what it acts on, "Hold: ..." for a long press */
static void link_words(struct ui_ctx *ui, const struct control *l, char *out, unsigned size)
{
    char name[40] = "?", what[48];
    const char *f2 = l->flags & CF_ALT ? "F2 " : "";  /* the footswitch's second function */
    if (l->action == CA_BLOCK) {
        ui_slot_name(ui, l->slot, name, sizeof name);
        lv_snprintf(what, sizeof what, "%s%s%s", f2, name, CK_IS_PEDAL(l->key) && l->arg ? " AUTO" : "");
    } else if (l->action == CA_PARAM) {
        struct rig_param p;
        if (control_param_index(ui->rig, l, &p) >= 0)
            lv_snprintf(name, sizeof name, "%s", p.def.name);
        lv_snprintf(what, sizeof what, "%s%s %s", f2, ui_slot_tag(ui, l->slot), name);
    } else if (l->action == CA_SCENE) {
        if (l->arg < SCENE_COUNT)
            rig_scene_name(ui->rig, l->arg, name);
        else
            lv_snprintf(name, sizeof name, "%s", T(l->arg == SCENE_NEXT ? MSG_FSKEYS_SCENE_NEXT : MSG_FSKEYS_SCENE_PREV));
        lv_snprintf(what, sizeof what, "%s%s", f2, name);
    } else if (l->action == CA_MIDI) {
        lv_snprintf(what, sizeof what, "%sMIDI %s %d", f2, l->flags & CF_PC ? "PC" : "CC", l->arg);
    } else if (l->action == CA_MOD) {
        lv_snprintf(what, sizeof what, "%sMOD %d", f2, l->arg + 1);
    } else {
        lv_snprintf(what, sizeof what, "%s%s", f2, fs_fn_name(l->arg));
    }
    if (l->when == CW_HOLD && !CK_SWEEPS(l->key))
        lv_snprintf(out, size, T(MSG_CTLMAP_HOLD), what);
    else if (CONTROL_EXACT(l))                          /* a CC's link for one value */
        lv_snprintf(out, size, "= %d \xC2\xB7 %s", l->curve, what);
    else
        lv_snprintf(out, size, "%s", what);
}

/* a modulator's type and rate ("Sine · 1/4", "Envelope · +6 dB", "Off") */
static void mod_info(struct ui_ctx *ui, int i, char *out, unsigned size)
{
    static const uint16_t forms[MS_SHAPES] = {
        MSG_MODS_FORM_SINE, MSG_MODS_FORM_TRIANGLE, MSG_MODS_FORM_SQUARE, MSG_MODS_FORM_SAW_UP, MSG_MODS_FORM_SAW_DOWN,
        MSG_MODS_FORM_RANDOM, MSG_MODS_FORM_SMOOTH,
    };
    const struct preset_mod *m = &ui->rig->preset.mods.m[i];
    char rate[16];
    int cr = (int)(m->rate * 100.0f + 0.5f);
    if (m->sync)
        lv_snprintf(rate, sizeof rate, "%s", param_sync_divisions[(m->sync - 1) % 11]);
    else
        lv_snprintf(rate, sizeof rate, "%d.%02d Hz", cr / 100, cr % 100);
    if (m->type == MOD_LFO)
        lv_snprintf(out, size, "%s \xC2\xB7 %s", T(forms[m->shape % MS_SHAPES]), rate);
    else if (m->type == MOD_ENV)
        lv_snprintf(out, size, "%s \xC2\xB7 %+d dB", T(MSG_MODS_KIND_ENV), m->sens);
    else if (m->type == MOD_SEQ)
        lv_snprintf(out, size, "%s %d \xC2\xB7 %s", T(MSG_MODS_KIND_SEQ), m->steps, rate);
    else if (m->type == MOD_ADSR)
        lv_snprintf(out, size, "ADSR \xC2\xB7 %d/%d/%d%%/%d", m->attack, m->decay, m->sustain, m->release);
    else
        lv_snprintf(out, size, "%s", T(MSG_MODS_KIND_OFF));
}

/* what the three quick knobs turn: "Gain · Mix · VOL" */
static void knobs_text(struct ui_ctx *ui, char *out, unsigned size)
{
    out[0] = 0;
    for (int i = 0; i < QUICK_COUNT; i++) {
        const struct quick_knob *q = &ui->assign.quick[i];
        char name[24] = "\xE2\x80\x93";
        struct rig_param p;
        if (q->slot == QUICK_VOLUME)
            lv_snprintf(name, sizeof name, "VOL");
        else if (q->slot == QUICK_BPM)
            lv_snprintf(name, sizeof name, "BPM");
        else if (q->slot >= 0 && rig_param(ui->rig, q->slot, q->k, &p) == 0)
            lv_snprintf(name, sizeof name, "%s", p.def.name);
        unsigned at = (unsigned)strlen(out);
        lv_snprintf(out + at, size - at, "%s%s", i ? " \xC2\xB7 " : "", name);
    }
}

/* ---------------------------------------------------------------- A-D to scenes */

static struct preset_controls *scope_table(struct ui_ctx *ui, int every)
{
    return every ? &ui->rig->global : &ui->rig->preset.controls;
}

static int scenes_here(struct ui_ctx *ui, int every)
{
    const struct preset_controls *c = scope_table(ui, every);
    return control_scenes_mapped(c, s.mode, 0) || control_scenes_mapped(c, s.mode, 1);
}

/* the cards as they are now; the sheet's height */
static void sheet_fill(struct ui_ctx *ui)
{
    static const uint16_t names[OPTS] = {
        MSG_CTLMAP_HOLD_HERE, MSG_CTLMAP_HOLD_EVERY, MSG_CTLMAP_PRESS_HERE, MSG_CTLMAP_PRESS_EVERY,
        MSG_CTLMAP_REMOVE_HERE, MSG_CTLMAP_REMOVE_EVERY,
    };
    int y = SHEET_BODY_Y, col = 0;
    s.sh_n = 0;
    for (int o = 0; o < OPTS; o++) {
        int every = o & 1, hold = o < O_PRESS_HERE, remove = o >= O_REMOVE_HERE;
        int on = !(ui->ctl_global && !every) && (!remove || scenes_here(ui, every));
        show(s.opt[o], on);
        if (!on)
            continue;
        if (col == 2 || (remove && col && s.sh_opt[s.sh_n - 1] < O_REMOVE_HERE))
            col = 0, y += OPT_H + OPT_GAP;
        lv_obj_set_pos(s.opt[o], OPT_GAP + col * (OPT_W + OPT_GAP), y);
        lv_obj_set_width(s.opt[o], ui->ctl_global ? UI_W - 2 * OPT_GAP : OPT_W);
        theme_set_text(s.opt_text[o], T(names[o]));
        lv_obj_center(s.opt_text[o]);
        int lit = !remove && control_scenes_mapped(scope_table(ui, every), s.mode, hold);
        sheet_card_paint(s.opt[o], lit ? C_ACCENT_BG : C_RAISED, s.sh_sel == s.sh_n);
        s.sh_opt[s.sh_n++] = (uint8_t)o;
        col += ui->ctl_global ? 2 : 1;
    }
    y += OPT_H + OPT_GAP;
    theme_set_text(s.note[0], T(MSG_CTLMAP_SCENES_NOTE));
    lv_obj_set_y(s.note[0], y);
    show(s.note[1], !ui->ctl_global);
    theme_set_text(s.note[1], T(MSG_CTLMAP_SCENES_OWN));
    lv_obj_set_y(s.note[1], y + NOTE_H);
    y += NOTE_H * (ui->ctl_global ? 1 : 2);
    sheet_set(&s.sh, y + SHEET_BOTTOM, T(MSG_CTLMAP_SCENES_TITLE), T(MSG_TOP_CLOSE), s.sh_sel == s.sh_n);
}

static void sheet_done(struct ui_ctx *ui)
{
    sheet_close(&s.sh);
    ui->rev++;
}

static void scenes_apply(struct ui_ctx *ui, int o)
{
    struct rig *r = ui->rig;
    int every = o & 1, hold = o < O_PRESS_HERE, remove = o >= O_REMOVE_HERE;
    struct preset_controls *c = scope_table(ui, every);
    if (remove) {
        control_unmap_scenes(c, s.mode, every);
    } else if (control_map_scenes(r, c, s.mode, hold) != 0) {
        ui_toast(T(MSG_CTLMAP_SCENES_FULL));
        return;
    }
    if (every && !ui->ctl_global) {                 /* the global table edited from a preset: stored at once */
        if (rig_store_global(r) != 0)
            ui_toast(T(MSG_UI_GLOBAL_SAVE_FAILED));
        modulation_update(r, 0);
        ui_changed();
    } else {
        ui_ctl_edited(ui);
    }
    if (remove) {
        ui_toast(T(MSG_CTLMAP_SCENES_REMOVED));
        return;
    }
    /* "every preset" does not reach a preset's own actions on A-D: say so when this preset has some */
    int own = 0;
    for (int k = CK_A; every && !ui->ctl_global && k < CK_A + 4; k++)
        own |= control_source(r, k, s.mode, hold, 0) != CS_GLOBAL;
    ui_toast(T(own ? MSG_CTLMAP_SCENES_KEPT : hold ? MSG_CTLMAP_SCENES_ON_HOLD : MSG_CTLMAP_SCENES_ON_PRESS));
}

static void sheet_pick(struct ui_ctx *ui, int i)
{
    sheet_done(ui);
    if (i >= 0 && i < s.sh_n)                       /* else Close */
        scenes_apply(ui, s.sh_opt[i]);
}

static void on_sheet(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    for (int i = 0; i < s.sh_n; i++)
        if (g->tag == OPT_TAG + s.sh_opt[i]) {
            sheet_pick(ui, i);
            return;
        }
    if (g->tag == OUTSIDE_TAG)
        sheet_done(ui);
}

static void sheet_create_once(void)
{
    if (s.sh.dim)
        return;                                     /* on the top layer: made once (a new language keeps it) */
    sheet_create(&s.sh, on_sheet, OUTSIDE_TAG);
    for (int o = 0; o < OPTS; o++) {
        s.opt[o] = sheet_card(s.sh.box, 0, 0, OPT_W, OPT_H, R_TILE);
        gesture_bind(s.opt[o], on_sheet, OPT_TAG + o);
        s.opt_text[o] = theme_label(s.opt[o], &font_body_16, C_PRIMARY, 0);
    }
    for (int i = 0; i < 2; i++) {
        s.note[i] = theme_label(s.sh.box, &font_label_14, C_SECOND, 0);
        theme_one_line(s.note[i], UI_W - 2 * OPT_GAP);
        lv_obj_set_x(s.note[i], OPT_GAP + 2);
    }
}

static void scenes_open(struct ui_ctx *ui)
{
    s.sh_sel = 0;
    sheet_fill(ui);
    sheet_open(&s.sh);
}

static int sheet_input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        int n = s.sh_n + 1;                         /* the cards, then Close */
        s.sh_sel = ((s.sh_sel + d) % n + n) % n;
        sheet_fill(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        sheet_pick(ui, s.sh_sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_CTRL) || ui_pressed(ev, BTN_EFX)) {
        sheet_done(ui);
        return 1;
    }
    return ev->type == IN_TURN;                     /* the footswitches act as always */
}

/* ---------------------------------------------------------------- doors */

static void open(struct ui_ctx *ui, int it)
{
    if (it == IT_SCENES) {
        scenes_open(ui);
        return;
    }
    s.opened = 1;
    if (it == IT_KNOBS) {
        ui->assign_row = -1;
        ui_go(SCR_ASSIGN);
    } else if (it == IT_MODS) {                     /* their overview */
        ui_mods(-1, -1);
    } else if (it == IT_MIDI) {
        int key = first_midi(ui);
        ui_controls(key ? key : CK_MIDI + 1, s.mode, -1);
    } else if (it == IT_AGAIN) {
        ui_controls(CK_AGAIN, s.mode, -1);
    } else if (it >= IT_AB && it <= IT_BANKS) {
        ui_controls(CK_COMBO + it - IT_AB, s.mode, -1);
    } else {
        int key = card_key[it];
        if (key == CK_EXP1A && ui->rig->preset.exp_group)
            key = CK_EXP1B;
        ui_controls(key, s.mode, -1);
    }
}

static void on_tap(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG_END && gesture_swipe_x(g)) {   /* finger to the left = the modulators */
        if (!ui->ctl_global && gesture_swipe_x(g) < 0)
            open(ui, IT_MODS);
        return;
    }
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag >= CHOOSE_TAG) {                     /* the broken link's destination */
        int i = s.fix[g->tag - CHOOSE_TAG];
        if (i >= 0 && i < ui_ctl_table(ui)->count) {
            s.opened = 1;
            ui_target(i, 0);
        }
    } else if (g->tag < IT_COUNT) {
        s.sel = g->tag;
        open(ui, g->tag);
    }
}

/* ---------------------------------------------------------------- the chips */

static void chip_dash(lv_event_t *e)
{
    struct chip *c = lv_event_get_user_data(e);
    lv_area_t a;
    if (!c->dash)
        return;
    lv_obj_get_coords(c->box, &a);
    tile_dashes(lv_event_get_layer(e), &a, R_TILE, TILE_DASH);
}

static void chip_create(struct chip *c, int it, int x, int y, int w, const char *keys)
{
    int lh = lv_font_get_line_height(s.chip_font);
    c->box = theme_box(s.page, x, y, w, FS_STRIP_H, C_SURFACE);
    lv_obj_set_style_radius(c->box, R_TILE, 0);
    lv_obj_set_style_border_width(c->box, RING, 0);
    lv_obj_set_style_border_color(c->box, rgb(C_PRIMARY), 0);
    lv_obj_set_style_border_opa(c->box, LV_OPA_TRANSP, 0);
    gesture_bind(c->box, on_tap, it);
    lv_obj_add_event_cb(c->box, chip_dash, LV_EVENT_DRAW_MAIN_END, c);
    c->keys = theme_label(c->box, s.chip_font, C_SECOND, 0);
    lv_label_set_text_static(c->keys, keys);
    c->name = theme_label(c->box, s.chip_font, C_PRIMARY, 0);
    theme_one_line(c->name, 1);
    c->name_set = 0;
    c->dash = 0;
    lv_obj_set_y(c->keys, (FS_STRIP_H - 2 * RING - lh) / 2);
    lv_obj_set_y(c->name, (FS_STRIP_H - 2 * RING - lh) / 2);
}

static int text_w(const char *t)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), s.chip_font, 0);
}

/* the room a chip w wide leaves for the words after its keys */
static int chip_room(const struct chip *c, int w)
{
    return w - 2 * RING - 2 * CHIP_PAD - text_w(lv_label_get_text(c->keys)) - CHIP_GAP;
}

/* t as much of it as fits room whole: all of it, else its first items (" · " between them), else nothing */
static int fit_items(char *t, int room)
{
    for (;;) {
        int w = text_w(t);
        if (w <= room)
            return w;
        char *cut = 0;
        for (char *p = t; *p; p++)
            if (p[0] == ' ' && p[1] == '\xC2' && p[2] == '\xB7' && p[3] == ' ')
                cut = p;
        if (!cut) {
            t[0] = 0;
            return 0;
        }
        *cut = 0;
    }
}

/* its keys and what it does, in the middle: the words whole (else short: the next shorter of them, else none);
   ring: the cursor's (or a problem's) colour, 0 none; empty: a dashed frame, no ground */
static void chip_set(struct chip *c, const char *text, const char *shorter, uint32_t col, int empty, uint32_t ring)
{
    int w = (int)lv_obj_get_style_width(c->box, 0);
    lv_opa_t opa = empty ? LV_OPA_TRANSP : LV_OPA_COVER;
    if (lv_obj_get_style_bg_opa(c->box, 0) != opa)
        lv_obj_set_style_bg_opa(c->box, opa, 0);
    lv_opa_t ro = ring ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (ring)
        theme_set_border(c->box, ring);
    if (lv_obj_get_style_border_opa(c->box, 0) != ro)
        lv_obj_set_style_border_opa(c->box, ro, 0);
    uint8_t dash = (uint8_t)(empty && !ring);
    if (dash != c->dash) {
        c->dash = dash;
        lv_obj_invalidate(c->box);
    }
    char t[96];
    int room = chip_room(c, w);
    lv_snprintf(t, sizeof t, "%s", empty ? "" : shorter && text_w(text) > room ? shorter : text);
    int nw = fit_items(t, room);
    set_kept(c->name, &c->name_set, t);
    theme_set_color(c->name, col);
    w -= 2 * RING;
    int kw = text_w(lv_label_get_text(c->keys));
    int x = (w - kw - (nw ? CHIP_GAP + nw : 0)) / 2;
    lv_obj_set_x(c->keys, x);
    lv_obj_set_x(c->name, x + kw + CHIP_GAP);
    lv_obj_set_width(c->name, nw > 0 ? nw : 1);
    show(c->name, nw > 0);
}

/* pair p's chip under the keys it joins; A + B and C + D wider when their words need it (outwards: B + C keeps
   its place) */
static void pair_place(struct chip *c, int p, const char *text)
{
    int x = UI_GUTTER + (1 + 2 * p) * (PAIR_COL + FS_COL_GAP), w = PAIR_W;
    int need = PAIR_W - chip_room(c, PAIR_W) + (text[0] ? text_w(text) : -CHIP_GAP);
    if (p != 1 && need > w) {
        int most = p == 0 ? x + PAIR_W - UI_GUTTER : UI_W - UI_GUTTER - x;
        w = need < most ? need : most;
        x = p == 0 ? x + PAIR_W - w : x;
    }
    lv_obj_set_x(c->box, x);
    lv_obj_set_width(c->box, w);
}

/* the bottom strip's chips left of BANK - & +: as many as show share the room */
static void strip_place(struct ui_ctx *ui)
{
    int n = 0, x0 = UI_GUTTER, x1 = UI_W - UI_GUTTER - PAIR_W - FS_COL_GAP;
    for (int it = IT_AGAIN; it <= IT_MODS; it++)
        n += visible(ui, it);
    int w = (x1 - x0 - (n - 1) * FS_COL_GAP) / n, x = x0;
    for (int it = IT_AGAIN; it <= IT_MODS; it++) {
        struct chip *c = &s.chips[it - IT_AB];
        show(c->box, visible(ui, it));
        if (!visible(ui, it))
            continue;
        lv_obj_set_x(c->box, x);
        lv_obj_set_width(c->box, w);
        x += w + FS_COL_GAP;
    }
}

/* the chips' words, one size for all of them: 16 px when every chip's keys fit its narrowest place, else 14 */
static const lv_font_t *chip_font(void)
{
    static const char *const fixed[] = { "A + B", "B + C", "C + D", "\xE2\x88\x92 & +", "MIDI" };
    const char *named[] = { T(MSG_CTLMAP_PRESET_KEY), T(MSG_CTLMAP_KNOBS), T(MSG_MODS_OVERVIEW) };
    int narrow = (UI_W - 2 * UI_GUTTER - PAIR_W - 4 * FS_COL_GAP) / 4 - 2 * RING - 2 * CHIP_PAD;
    int fit = 1;
    for (unsigned i = 0; i < sizeof fixed / sizeof fixed[0]; i++)
        fit &= lv_text_get_width(fixed[i], (uint32_t)strlen(fixed[i]), &font_body_16, 0) <= narrow;
    for (unsigned i = 0; i < sizeof named / sizeof named[0]; i++)
        fit &= lv_text_get_width(named[i], (uint32_t)strlen(named[i]), &font_body_16, 0) <= narrow;
    return fit ? &font_body_16 : &font_label_14;
}

/* ---------------------------------------------------------------- the list view */

static int list_view(const struct ui_ctx *ui)
{
    return ui->settings->ctl_list;
}

static void scenes_open(struct ui_ctx *ui);

static void add_entry(int kind, int key)
{
    if (s.nent < ENTRIES)
        s.ent[s.nent++] = (struct entry){ (uint8_t)kind, (uint16_t)key };
}

/* the rows in the mode shown: the footswitches, the pairs (and the active preset's key), the pedals, the modulators,
   the MIDI CCs that have links, the quick knobs (modulators and knobs: on a preset) */
static void build_entries(struct ui_ctx *ui)
{
    int was = s.lsel >= 0 && s.lsel < s.nent ? s.ent[s.lsel].kind * 0x10000 + s.ent[s.lsel].key : -1;
    s.nent = 0;
    add_entry(E_HEAD, MSG_CTLMAP_GROUP_FS);
    for (int k = CK_A; k <= CK_BANK_UP; k++)
        add_entry(E_KEY, k);
    add_entry(E_KEY, CK_EXT1);                      /* the EXP 2 jack's footswitches (every mode) */
    add_entry(E_KEY, CK_EXT2);
    if (s.mode != CM_SCENE)
        add_entry(E_SCENES, 0);
    add_entry(E_HEAD, MSG_CTLMAP_GROUP_PAIRS);
    for (int k = CK_COMBO; k < CK_COMBO + 4; k++)
        add_entry(E_KEY, k);
    if (!ui->ctl_global && s.mode == CM_PRESET)
        add_entry(E_KEY, CK_AGAIN);
    add_entry(E_HEAD, MSG_CTLMAP_GROUP_PEDALS);
    for (int k = CK_TOE; k <= CK_EXP2; k++)
        add_entry(E_KEY, k);
    if (!ui->ctl_global) {
        add_entry(E_HEAD, MSG_CTLMAP_GROUP_MODS);
        for (int k = CK_MOD1; k < CK_MOD1 + MOD_COUNT; k++)
            add_entry(E_KEY, k);
    }
    add_entry(E_HEAD, 0);                           /* MIDI */
    int ccs = 0;
    for (int cc = 1; cc < 128 && ccs < MIDI_ROWS; cc++) {
        int global;
        if (CK_MIDI_CC_OK(cc) && midi_first(ui, cc, &global)) {
            add_entry(E_KEY, CK_MIDI + cc);
            ccs++;
        }
    }
    if (!ccs)
        add_entry(E_MIDI_NONE, 0);
    if (!ui->ctl_global)
        add_entry(E_KNOBS, 0);
    /* the cursor stays on its row when that is still there, else the nearest one */
    int at = -1;
    for (int i = 0; i < s.nent && was >= 0; i++)
        if (s.ent[i].kind * 0x10000 + s.ent[i].key == was)
            at = i;
    if (at < 0)
        at = s.lsel < s.nent ? s.lsel : s.nent - 1;
    while (at > 0 && s.ent[at].kind == E_HEAD)
        at--;
    if (s.ent[at].kind == E_HEAD)
        at++;
    s.lsel = at;
}

static void open_entry(struct ui_ctx *ui, int i)
{
    if (i < 0 || i >= s.nent || s.ent[i].kind == E_HEAD)
        return;
    s.lsel = i;
    if (s.ent[i].kind == E_SCENES) {
        scenes_open(ui);
        return;
    }
    s.opened = 1;
    if (s.ent[i].kind == E_KNOBS) {
        ui->assign_row = -1;
        ui_go(SCR_ASSIGN);
    } else {
        ui_controls(s.ent[i].kind == E_MIDI_NONE ? CK_MIDI + 1 : s.ent[i].key, s.mode, -1);
    }
}

/* the cursor in view, its group's title above it when that fits too */
static void keep_visible(void)
{
    list_col_keep(&s.ltop, s.lsel, ROWS, s.nent);
    if (s.ltop == s.lsel && s.ltop > 0 && s.ent[s.ltop - 1].kind == E_HEAD)
        s.ltop--;
}

static void list_step(struct ui_ctx *ui, int d)
{
    int i = s.lsel;
    while (d) {
        int dir = d > 0 ? 1 : -1, j = i + dir;
        while (j >= 0 && j < s.nent && s.ent[j].kind == E_HEAD)
            j += dir;
        if (j < 0 || j >= s.nent)
            break;
        i = j;
        d -= dir;
    }
    s.lsel = i;
    s.follow = 1;
    ui->rev++;
}

static void on_list(struct ui_ctx *ui, const struct gesture *g)
{
    int i = list_col_touch(&s.lc, g, &s.ltop, s.nent);
    if (i == -2)                                    /* dragged: scrolled, the cursor stays */
        ui->rev++;
    else if (i >= 0)
        open_entry(ui, i);
}

static void switch_view(void)
{
    struct ui_ctx *ui = ui_context();
    ui->settings->ctl_list = !ui->settings->ctl_list;
    settings_touch();                               /* written after a pause */
    s.follow = 1;
}

/* a row's key: "A", "A + B", "Toe switch", "MOD 1", "CC 7", "Knobs" */
static void row_key(const struct entry *e, char *out, unsigned size)
{
    if (e->kind == E_SCENES)
        lv_snprintf(out, size, "A\xE2\x80\x93" "D");
    else if (e->kind == E_KNOBS)
        lv_snprintf(out, size, "%s", T(MSG_CTLMAP_KNOBS));
    else if (e->kind == E_MIDI_NONE)
        lv_snprintf(out, size, "CC");
    else if (CK_IS_MIDI(e->key))
        lv_snprintf(out, size, "CC %d", e->key - CK_MIDI);
    else if (e->key == CK_TOE)
        lv_snprintf(out, size, "%s", T(MSG_CTLMAP_TOE));
    else if (e->key == CK_AGAIN)
        lv_snprintf(out, size, "%s", T(MSG_CTLMAP_PRESET_KEY));
    else
        lv_snprintf(out, size, "%s", ui_key_name(e->key));
}

/* the keys' size, one for the column: measured over every key a row can name */
static const lv_font_t *key_font(void)
{
    struct entry e = { E_KEY, 0 };
    char t[32];
    int fit = 1;
    for (int k = 0; k < CK_COUNT; k++) {
        e.key = (uint16_t)k;
        row_key(&e, t, sizeof t);
        fit &= list_col_fits(t, KEY_W);
    }
    fit &= list_col_fits("CC 127", KEY_W) && list_col_fits(T(MSG_CTLMAP_KNOBS), KEY_W);
    return list_col_font(fit);
}

static void list_create(lv_obj_t *root)
{
    list_col_create(&s.lc, root, UI_GUTTER, LIST_Y, UI_W - 2 * UI_GUTTER, ROW_H, ROWS, on_list);
    int lh = lv_font_get_line_height(&font_body_16), in = list_col_in_h(&s.lc);
    for (int i = 0; i < LIST_COL_MAX; i++) {
        lv_obj_t *row = s.lc.rows[i].box;
        s.what[i] = theme_label(row, &font_body_16, C_PRIMARY, 0);
        theme_one_line(s.what[i], 1);
        lv_obj_set_pos(s.what[i], WHAT_X, (in - lh) / 2);
        s.more[i] = theme_label(row, &font_label_14, C_SECOND, 0);
        lv_obj_set_y(s.more[i], (in - lv_font_get_line_height(&font_label_14)) / 2);
        s.every[i] = theme_label(row, &font_label_14, C_SECOND, 0);
        lv_label_set_text_static(s.every[i], T(MSG_FSKEYS_EVERY));
        lv_obj_set_y(s.every[i], (in - lv_font_get_line_height(&font_label_14)) / 2);
        s.what_set[i] = 0;
    }
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    theme_one_line(s.hint, UI_W - 2 * UI_GUTTER - 8);
    lv_obj_set_pos(s.hint, UI_GUTTER + 8, HINT_Y);
    lv_label_set_text(s.hint, T(MSG_CTLMAP_HINT_LIST));    /* (a copy: a cut label writes its dots in it) */
    s.key_font = key_font();
}

/* row n shows entry e: a group's title small and grey, or the key, its first two links, +n, "Every preset" */
static void row_fill(struct ui_ctx *ui, int n, const struct entry *e, int cur)
{
    lv_obj_t *name = s.lc.rows[n].name;
    char key[32], what[112] = "", more[8] = "";
    int head = e->kind == E_HEAD, any_global = 0, all_global = 0;
    uint32_t col = C_PRIMARY;
    list_col_paint(&s.lc, n, 0, cur);
    if (head) {
        list_col_name(&s.lc, n, &font_label_14, KEY_X, 300, e->key ? T(e->key) : "MIDI");
        theme_set_color(name, C_SECOND);
        show(s.what[n], 0);
        show(s.more[n], 0);
        show(s.every[n], 0);
        return;
    }
    row_key(e, key, sizeof key);
    list_col_name(&s.lc, n, s.key_font, KEY_X, KEY_W, key);
    theme_set_color(name, C_PRIMARY);
    if (e->kind == E_SCENES) {
        lv_snprintf(what, sizeof what, "%s", T(MSG_CTLMAP_SCENES_TITLE));
    } else if (e->kind == E_KNOBS) {
        knobs_text(ui, what, sizeof what);
    } else if (e->kind == E_MIDI_NONE) {
        lv_snprintf(what, sizeof what, "\xE2\x80\x93");     /* none: a quiet dash */
        col = C_QUIET;
    } else {
        int silenced, k = e->key;
        int nl = key_links(ui, k, 0, links, link_global, &silenced);
        all_global = nl > 0;
        for (int i = 0; i < nl && i < 2; i++) {
            char one[64];
            link_words(ui, links[i], one, sizeof one);
            unsigned at = (unsigned)strlen(what);
            lv_snprintf(what + at, sizeof what - at, "%s%s", i ? " \xC2\xB7 " : "", one);
        }
        for (int i = 0; i < nl; i++) {
            any_global |= link_global[i];
            all_global &= link_global[i];
        }
        if (nl > 2)
            lv_snprintf(more, sizeof more, "+%d", nl - 2);
        if (CK_IS_MOD(k)) {                         /* the modulator's type and rate first */
            char info[48], rest[112];
            mod_info(ui, k - CK_MOD1, info, sizeof info);
            lv_snprintf(rest, sizeof rest, "%s", what);
            lv_snprintf(what, sizeof what, "%s%s%s", info, nl ? " \xC2\xB7 " : "", rest);
            if (ui->rig->preset.mods.m[k - CK_MOD1].type == MOD_OFF)
                col = C_QUIET;
        } else if (silenced) {
            lv_snprintf(what, sizeof what, "%s", T(MSG_PRESET_NOTHING));
            col = C_QUIET;
        } else if (!nl) {
            lv_snprintf(what, sizeof what, "\xE2\x80\x93");
            col = C_QUIET;
        } else if (all_global) {
            col = C_SECOND;                         /* the global table's: grey */
        }
    }
    /* at the right: "Every preset", then +n; what it does takes the room left */
    int right = UI_W - 2 * UI_GUTTER - LIST_COL_PAD - LIST_COL_END - 2 * LIST_COL_RING - 8;
    show(s.more[n], more[0] != 0);
    if (more[0]) {
        theme_set_text(s.more[n], more);
        right -= lv_text_get_width(more, (uint32_t)strlen(more), &font_label_14, 0);
        lv_obj_set_x(s.more[n], right);
        right -= 6;
    }
    show(s.every[n], any_global);
    if (any_global) {
        const char *ev = T(MSG_FSKEYS_EVERY);
        right -= lv_text_get_width(ev, (uint32_t)strlen(ev), &font_label_14, 0);
        lv_obj_set_x(s.every[n], right);
        right -= 8;
    }
    show(s.what[n], 1);
    lv_obj_set_width(s.what[n], right - WHAT_X);
    set_kept(s.what[n], &s.what_set[n], what);
    theme_set_color(s.what[n], col);
}

static void refresh_list(struct ui_ctx *ui)
{
    build_entries(ui);
    if (s.follow)
        keep_visible();
    s.follow = 0;
    list_col_clamp(&s.ltop, ROWS, s.nent);
    for (int n = 0; n < ROWS; n++) {
        int i = s.ltop + n;
        show(s.lc.rows[n].box, i < s.nent);
        if (i < s.nent)
            row_fill(ui, n, &s.ent[i], i == s.lsel);
    }
    list_col_thumb(&s.lc, s.ltop, s.nent);
}

/* ---------------------------------------------------------------- screen */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const char *const keys[CARDS] = { "A", "B", "C", "D", "EXP 1", "EXP 2" };
    s.page = theme_box(root, 0, 0, UI_W, UI_H, C_BG);
    gesture_bind(s.page, on_tap, PAGE_TAG);
    for (int i = 0; i < CARDS; i++) {
        struct fs_card *c = &s.cards[i];
        if (i < 4) {
            fs_card_create(c, s.page, FS_CARD, FS_TAG | FS_DOT | FS_SUB | FS_FOOT, keys[i], FS_COL_X(i), FS_KEYS_Y,
                           FS_COL_W, CARD_H);
        } else {
            const char *k = i < IT_BANK_DOWN ? keys[i] : ui_key_name(card_key[i]);
            fs_card_create(c, s.page, FS_BANK, FS_SUB | (i >= IT_BANK_DOWN ? FS_DOT : 0), k, FS_COL_X(i - 4),
                           FS_HEAD_Y, FS_COL_W, FS_HEAD_H);
        }
        gesture_bind(c->box, on_tap, i);
        /* a problem: the warning sign where the dot is, and on A-D "Choose" along the bottom */
        s.warn[i] = theme_icon(c->box, &icon_warn_16, C_ACCENT);
        lv_obj_set_pos(s.warn[i], FS_COL_W - 2 * BORDER - INSET - WARN, i < 4 ? 10 : 2);
        lv_obj_add_flag(s.warn[i], LV_OBJ_FLAG_HIDDEN);
        if (i < 4) {
            lv_obj_t *b = theme_box(c->box, INSET, CARD_H - 2 * BORDER - CHOOSE_H - 3, FS_COL_W - 2 * BORDER - 2 * INSET,
                                    CHOOSE_H, C_ACCENT);
            lv_obj_set_style_radius(b, R_TILE, 0);
            gesture_bind(b, on_tap, CHOOSE_TAG + i);
            lv_obj_t *t = theme_label(b, &font_label_14, C_BG, 0);
            lv_label_set_text_static(t, T(MSG_CTLMAP_CHOOSE));
            lv_obj_center(t);
            lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
            s.choose[i] = b;
        }
    }
    s.chip_font = chip_font();
    for (int p = 0; p < 3; p++)                     /* A + B, B + C, C + D: under the two keys they join */
        chip_create(&s.chips[p], IT_AB + p, UI_GUTTER + (1 + 2 * p) * (PAIR_COL + FS_COL_GAP), FS_STRIP_Y, PAIR_W,
                    ui_key_name(CK_COMBO + p));
    chip_create(&s.chips[IT_BANKS - IT_AB], IT_BANKS, UI_W - UI_GUTTER - PAIR_W, BOTTOM_Y, PAIR_W, "\xE2\x88\x92 & +");
    chip_create(&s.chips[IT_AGAIN - IT_AB], IT_AGAIN, UI_GUTTER, BOTTOM_Y, PAIR_W, T(MSG_CTLMAP_PRESET_KEY));
    chip_create(&s.chips[IT_MIDI - IT_AB], IT_MIDI, UI_GUTTER, BOTTOM_Y, PAIR_W, "MIDI");
    chip_create(&s.chips[IT_KNOBS - IT_AB], IT_KNOBS, UI_GUTTER, BOTTOM_Y, PAIR_W, T(MSG_CTLMAP_KNOBS));
    chip_create(&s.chips[IT_MODS - IT_AB], IT_MODS, UI_GUTTER, BOTTOM_Y, PAIR_W, T(MSG_MODS_OVERVIEW));
    s.scenes = theme_box(s.page, UI_W - UI_GUTTER - PAIR_COL, FS_STRIP_Y, PAIR_COL, FS_STRIP_H, C_SURFACE);
    lv_obj_set_style_radius(s.scenes, R_TILE, 0);
    lv_obj_set_style_border_width(s.scenes, RING, 0);
    lv_obj_set_style_border_color(s.scenes, rgb(C_PRIMARY), 0);
    gesture_bind(s.scenes, on_tap, IT_SCENES);
    s.scenes_icon = theme_icon(s.scenes, &icon_tab_scene, C_SECOND);
    lv_obj_align(s.scenes_icon, LV_ALIGN_LEFT_MID, 3, 0);
    s.scenes_text = theme_label(s.scenes, &font_label_14, C_PRIMARY, 0);
    lv_label_set_text_static(s.scenes_text, "A\xE2\x80\x93" "D");
    lv_obj_align(s.scenes_text, LV_ALIGN_RIGHT_MID, -3, 0);
    s.big = 1;
    list_create(root);
    sheet_create_once();
}

static void enter(struct ui_ctx *ui)
{
    if (!s.opened || !s.mode || s.tabs != ui->tabs)   /* left for the chain (EFX) or home (held EXIT) */
        s.mode = footswitch_mode_bit(ui);
    s.tabs = ui->tabs;
    s.opened = 0;
    s.follow = 1;
    s.ctrl_down = s.ctrl_held = 0;
}

/* the mode shown as the top bar's index (enum fs_mode order) and back */
static int mode_index(void)
{
    return s.mode == CM_PRESET ? 0 : s.mode == CM_STOMP ? 1 : 2;
}

static void pick_mode(int m)
{
    s.mode = m == 0 ? CM_PRESET : m == 1 ? CM_STOMP : CM_SCENE;
}

/* a key none of whose links acts: what is wrong in its place */
static void card_problem(int i, const char *name, char *why)
{
    struct fs_card *c = &s.cards[i];
    if (i < 4 && c->font && lv_text_get_width(name, (uint32_t)strlen(name), c->font, 0) > FS_COL_W - 2 * 10)
        why[0] = 0;                                 /* two lines: no room above "Choose" */
    fs_card_paint(c, C_ACCENT_BG, C_ACCENT, C_ACCENT);
    fs_card_dot(c, 0, 0);
    fs_card_text(c, "", C_ACCENT, name, C_PRIMARY, why, C_ACCENT, "");
    if (i < 4)                                      /* "Choose" along the bottom: in 20 px, one line */
        c->big_fits = (uint8_t)(lv_text_get_width(name, (uint32_t)strlen(name), &font_value_20, 0) <= FS_COL_W - 20);
}

/* EXP 1 / EXP 2: the first link that plays (EXP 1: either side or the toe switch) and how many more */
static void pedal_fill(struct ui_ctx *ui, int i)
{
    struct fs_card *c = &s.cards[i];
    char name[40], sub[40] = "";
    int n = key_links(ui, card_key[i], 1, links, link_global, 0), u = 0, first = -1;
    for (int k = 0; k < n; k++)
        if (control_link_problem(ui->rig, links[k]) == CP_NONE) {   /* (the broken ones: the warning sign) */
            first = first < 0 ? k : first;
            u++;
        }
    if (!u) {                                       /* free: quiet */
        fs_card_paint(c, C_SUNK, 0, C_SECOND);
        fs_card_text(c, "", C_ACCENT, T(MSG_CTLMAP_NOT_USED), C_QUIET, "", C_SECOND, "");
        return;
    }
    fs_links_text(ui, &links[first], 1, name, sizeof name);
    if (u > 1)
        lv_snprintf(sub, sizeof sub, T(MSG_CTLMAP_AND_MORE), u - 1);
    else if (link_global[first])
        lv_snprintf(sub, sizeof sub, "%s", T(MSG_FSKEYS_EVERY));
    fs_card_paint(c, C_SURFACE, 0, C_SECOND);
    fs_card_text(c, "", C_ACCENT, name, link_global[first] ? C_SECOND : C_PRIMARY, sub, C_SECOND, "");
}

/* the cards; *note: the first problem's words for the bar ("" none) */
static void refresh_cards(struct ui_ctx *ui, char *note, unsigned notesize)
{
    static const uint8_t look[CARDS] = { IT_EXP1, IT_EXP2, IT_BANK_DOWN, IT_BANK_UP, IT_A, IT_B, IT_C, IT_D };
    int flags = ui->ctl_global ? FSC_GLOBAL : FSC_MAP;
    for (int pass = 0; pass < 2; pass++) {          /* again when A-D's names change size */
        for (int j = 0; j < CARDS; j++) {
            int i = look[j], kind = 0, works, link = problem(ui, card_key[i], &kind, &works);
            int whole = link >= 0 && !works;        /* nothing on it acts: the problem in its place */
            struct fs_card *c = &s.cards[i];
            c->ring = s.sel == i ? C_PRIMARY : link >= 0 ? C_ACCENT : 0;
            c->font = i < 4 ? (s.big ? &font_value_20 : &font_body_16) : 0;
            c->warn = (uint8_t)(link >= 0);
            show(s.warn[i], link >= 0);
            if (i < 4) {
                show(s.choose[i], whole);
                s.fix[i] = whole ? link : -1;
            }
            if (link >= 0) {
                char name[40], why[40], n[96];
                problem_text(ui, card_key[i], link, kind, name, sizeof name, why, sizeof why, n, sizeof n);
                if (!note[0])
                    lv_snprintf(note, notesize, "%s", n);
                if (whole) {
                    card_problem(i, name, why);
                    continue;
                }
            }
            c->broken = 0;
            if (i < 4 && link >= 0) {                /* fs_card_fill names it when no press link acts */
                int pk, pl = press_problem(ui, card_key[i], &pk);
                char why[40], n[96];
                if (pl >= 0) {
                    problem_text(ui, card_key[i], pl, pk, s.broken[i], sizeof s.broken[i], why, sizeof why, n,
                                 sizeof n);
                    c->broken = s.broken[i];
                }
            }
            if (i == IT_EXP1 || i == IT_EXP2) {
                pedal_fill(ui, i);
            } else {
                fs_card_fill(ui, c, card_key[i], s.mode, flags);
            }
        }
        int fit = 1;
        for (int i = 0; i < 4; i++)
            fit &= fs_card_fits(&s.cards[i]);
        if (fit == s.big)
            break;
        s.big = fit;
    }
}

/* the chips: the pairs, the active preset's key, MIDI, the knobs, the modulators, BANK - & + */
static void refresh_chips(struct ui_ctx *ui, char *note, unsigned notesize)
{
    char text[96];
    strip_place(ui);
    for (int it = IT_AB; it < IT_SCENES; it++) {
        struct chip *c = &s.chips[it - IT_AB];
        int empty = 0, grey = 0, kind, works;
        uint32_t col = C_PRIMARY, ring = s.sel == it ? C_PRIMARY : 0;
        const char *shorter = 0;
        if (!visible(ui, it))
            continue;
        if (it <= IT_AGAIN) {                       /* a key: what it does, or what is wrong with it */
            int key = it == IT_AGAIN ? CK_AGAIN : CK_COMBO + it - IT_AB;
            int link = problem(ui, key, &kind, &works);
            if (link >= 0) {
                char why[40], n[96];
                problem_text(ui, key, link, kind, text, sizeof text, why, sizeof why, n, sizeof n);
                ring = ring ? ring : C_ACCENT;
                if (!note[0])
                    lv_snprintf(note, notesize, "%s", n);
            }
            if (link >= 0 && !works) {              /* nothing on it acts: what is wrong, in amber */
                col = C_ACCENT;
            } else {
                struct fs_what w = key_what(ui, key, &grey, text, sizeof text);
                empty = w.kind == FSK_NOTHING;
                col = grey ? C_SECOND : C_PRIMARY;
                if (w.kind == FSK_FN && w.arg == FSF_MODE)
                    shorter = T(MSG_CTLMAP_MODE_SHORT);
            }
            if (it < IT_BANKS)
                pair_place(c, it - IT_AB, empty ? "" : text);
        } else if (it == IT_MIDI) {                 /* the CCs with links: "7 · 80" */
            int own = 0, at = 0, global;
            text[0] = 0;
            for (int cc = 1; cc < 128; cc++) {
                if (!CK_MIDI_CC_OK(cc) || !midi_first(ui, cc, &global))
                    continue;
                own |= !global;
                if (at + 12 < (int)sizeof text) {
                    lv_snprintf(text + at, sizeof text - at, "%s%d", at ? " \xC2\xB7 " : "", cc);
                    at = (int)strlen(text);
                }
            }
            empty = !text[0];
            col = own ? C_PRIMARY : C_SECOND;
        } else if (it == IT_KNOBS) {
            knobs_text(ui, text, sizeof text);
        } else {                                    /* the modulators that run: their kinds */
            static const uint16_t kinds[MOD_TYPES] = { MSG_MODS_KIND_OFF, MSG_MODS_KIND_LFO, MSG_MODS_KIND_ENV,
                                                       MSG_MODS_KIND_SEQ, MSG_MODS_KIND_ADSR };
            text[0] = 0;
            for (int m = 0; m < MOD_COUNT; m++) {
                int t = ui->rig->preset.mods.m[m].type;
                unsigned at = (unsigned)strlen(text);
                if (t != MOD_OFF && t < MOD_TYPES)
                    lv_snprintf(text + at, sizeof text - at, "%s%s", at ? " \xC2\xB7 " : "", T(kinds[t]));
            }
            empty = !text[0];
        }
        chip_set(c, text, shorter, col, empty, ring);
    }
}

static void refresh(struct ui_ctx *ui)
{
    int list = list_view(ui);
    if (!visible(ui, s.sel))                        /* the preset's key left with preset mode */
        s.sel = IT_MIDI;
    show(s.page, !list);
    show(s.lc.card, list);
    show(s.hint, list);
    show(s.scenes, visible(ui, IT_SCENES));
    lv_obj_set_style_border_opa(s.scenes, s.sel == IT_SCENES ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    if (sheet_shown(&s.sh))                         /* a footswitch changed what the cards say */
        sheet_fill(ui);
    if (list) {
        top_bar_sub_note(T(MSG_CTLMAP_TITLE), ui->ctl_global ? T(MSG_FSKEYS_EVERY) : "");
        top_bar_modes(mode_index(), pick_mode);
        top_bar_view(1, switch_view);
        refresh_list(ui);
        return;
    }
    char note[96] = "";
    refresh_cards(ui, note, sizeof note);
    refresh_chips(ui, note, sizeof note);
    int problem_note = note[0] != 0;
    if (!problem_note)
        lv_snprintf(note, sizeof note, "%s", T(ui->ctl_global ? MSG_FSKEYS_EVERY : MSG_CTLMAP_NOTE));
    top_bar_sub_note_col(T(MSG_CTLMAP_TITLE), note, problem_note ? C_ACCENT : C_SECOND);
    top_bar_modes(mode_index(), pick_mode);
    top_bar_view(0, switch_view);
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    sheet_close(&s.sh);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (sheet_shown(&s.sh))
        return sheet_input(ui, ev);
    /* CTRL: held = the other view; pressed and let go = back (its press here: the one that opened the screen is
       still down when it shows) */
    if (ev->id == input_button_id(BTN_CTRL) && ev->type != IN_TURN) {
        if (ev->type == IN_PRESS) {
            s.ctrl_down = 1;
            s.ctrl_held = 0;
        } else if (ev->type == IN_HOLD && s.ctrl_down) {
            s.ctrl_held = 1;
            switch_view();
            ui->rev++;
        } else if (ev->type == IN_RELEASE) {
            int back = s.ctrl_down && !s.ctrl_held;
            s.ctrl_down = s.ctrl_held = 0;
            if (back)
                ui_back();
        }
        return 1;
    }
    int d = ui_turned(ev, ENC_MENU);
    if (d && list_view(ui)) {
        list_step(ui, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU) && list_view(ui)) {
        open_entry(ui, s.lsel);
        return 1;
    }
    if (d) {                                        /* the next one shown on the cursor's way */
        int at = 0, n = 0;
        uint8_t way[IT_COUNT];
        for (int k = 0; k < IT_COUNT; k++)
            if (visible(ui, turn_order[k])) {
                at = turn_order[k] == s.sel ? n : at;
                way[n++] = turn_order[k];
            }
        s.sel = way[((at + d) % n + n) % n];
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        open(ui, s.sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        ui_tab(SCR_CHAIN);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXP)) {
        open(ui, IT_EXP1);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_control_map = { create, enter, refresh, input, leave, 0 };
