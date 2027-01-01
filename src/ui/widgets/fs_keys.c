#include "ui/widgets/fs_keys.h"
#include "fw/presets.h"
#include "model/control.h"
#include "platform/sdram.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/list_col.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define PAD_X   10                  /* the text's inset from the card's outer edge */
#define BORDER  2                   /* children are placed inside it */
#define INSET   (PAD_X - BORDER)
#define DOT     10
#define NAME_Y  32                  /* FS_CARD: the name under the letter */
#define FOOT_Y  24                  /* FS_CARD: the bottom line, from the card's bottom */
#define LINES   2                   /* FS_CARD / FS_KEY: the name's lines at most */
#define SIDE_GAP 8                  /* FS_SIDE: between the letter and the words */
#define LH_12   14                  /* the labels' line as laid out (font_label_14's own: 16) */

/* ---------------------------------------------------------------- the corner */

void fs_corner_create(struct fs_corner *c, lv_obj_t *parent, int x, int y, int w, int h)
{
    c->x = (int16_t)x, c->y = (int16_t)y, c->w = (int16_t)w, c->h = (int16_t)h;
    c->number = theme_label(parent, &font_letter_26, C_ACCENT, 0);
    c->name = theme_label(parent, &font_value_20, C_PRIMARY, 0);
    theme_one_line(c->name, w);
}

void fs_corner_set(struct fs_corner *c, int index, const char *name)
{
    char label[8];
    preset_label(index, label);
    fs_corner_text(c, label, name[0] ? name : T(MSG_SCREENS_EMPTY), name[0] ? C_PRIMARY : C_QUIET);
}

void fs_corner_text(struct fs_corner *c, const char *number, const char *name, uint32_t name_col)
{
    theme_set_text(c->number, number);
    theme_set_text(c->name, name);
    theme_set_color(c->name, name_col);
    /* the number in the middle of the row by its capitals, the name after it on the same baseline */
    int y = c->y + (c->h - lv_font_get_line_height(&font_letter_26)) / 2 - 1;
    lv_obj_set_pos(c->number, c->x, y);
    lv_obj_update_layout(c->number);
    int x = c->x + lv_obj_get_width(c->number) + 8;
    int base26 = lv_font_get_line_height(&font_letter_26) - font_letter_26.base_line;
    int base20 = lv_font_get_line_height(&font_value_20) - font_value_20.base_line;
    lv_obj_set_pos(c->name, x, y + base26 - base20);
    lv_obj_set_width(c->name, c->x + c->w - x);
}

/* ---------------------------------------------------------------- the cards */

static const lv_font_t *name_font(int form)
{
    return form == FS_SIDE ? &font_label_14 : form == FS_HALF || form == FS_BANK ? &font_body_16 : &font_value_20;
}

/* FS_SIDE: the words' left edge inside the card, after its letter */
static int side_x(const struct fs_card *c)
{
    const char *k = lv_label_get_text(c->key);
    return INSET + lv_text_get_width(k, (uint32_t)strlen(k), &font_value_20, 0) + SIDE_GAP;
}

/* a half card or a BANK one with a foot (the stomp tab's CHAIN view): two lines, what a press does and, under it, what
   holding does */
static int compact(const struct fs_card *c)
{
    return c->foot && (c->form == FS_HALF || c->form == FS_BANK);
}

static int tag_y(int form)                  /* the tag beside the letter, on its capitals' middle */
{
    return form == FS_KEY ? 16 : form == FS_HALF ? 10 : form == FS_BANK ? 3 : 11;
}

void fs_card_create(struct fs_card *c, lv_obj_t *parent, int form, int parts, const char *key, int x, int y, int w,
                    int h)
{
    c->form = (uint8_t)form;
    c->w = (int16_t)w, c->h = (int16_t)h;
    c->font = 0;
    c->ring = 0;
    c->name_set = c->sub_set = c->foot_set = 0;
    c->big_fits = 1;
    c->warn = 0;
    c->pos = (int8_t)(key[0] >= 'A' && key[0] <= 'D' && !key[1] ? key[0] - 'A' : -1);
    c->broken = 0;
    c->box = theme_box(parent, x, y, w, h, C_SURFACE);
    lv_obj_set_style_radius(c->box, R_CARD, 0);
    lv_obj_set_style_border_width(c->box, BORDER, 0);
    lv_obj_set_style_border_color(c->box, rgb(C_SURFACE), 0);
    c->track = c->tag = c->dot = c->sub = c->foot = 0;
    if (parts & FS_HOLD) {
        /* children sit inside the 2 px border; the bar clears the bottom line of text */
        int ty = form == FS_KEY || form == FS_HALF || form == FS_SIDE ? h - 6 : h - 7;
        c->track = theme_box(c->box, INSET, ty, w - 2 * PAD_X, 2, C_BG);
        lv_obj_set_style_bg_opa(c->track, LV_OPA_TRANSP, 0);
    }

    const lv_font_t *kf = form == FS_KEY ? &font_title_40 : form == FS_BANK ? &font_label_14
                          : form == FS_SIDE ? &font_value_20 : &font_letter_26;
    c->key = theme_label(c->box, kf, C_SECOND, 0);
    lv_label_set_text_static(c->key, key);
    lv_obj_set_pos(c->key, INSET, form == FS_KEY ? -2 : form == FS_HALF ? 0 : form == FS_BANK ? 3
                                  : form == FS_SIDE ? (h - 2 * BORDER - lv_font_get_line_height(kf)) / 2 : 1);

    if (parts & FS_TAG) {
        c->tag = theme_label(c->box, &font_label_14, C_SECOND, 0);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -INSET, tag_y(form));
    }

    if (parts & FS_DOT) {
        c->dot = theme_box(c->box, w - BORDER - PAD_X - DOT, form == FS_BANK ? 5 : 13, DOT, DOT, C_SURFACE);
        lv_obj_set_style_radius(c->dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(c->dot, 2, 0);
        lv_obj_add_flag(c->dot, LV_OBJ_FLAG_HIDDEN);
    }

    c->name = theme_label(c->box, name_font(form), C_PRIMARY, 0);
    if (form == FS_SIDE) {                          /* the words beside the letter; fs_card_text places them */
        int x = side_x(c);
        theme_one_line(c->name, w - PAD_X - BORDER - x);
        lv_obj_set_x(c->name, x);
        c->sub = theme_label(c->box, &font_label_14, C_SECOND, 0);
        theme_one_line(c->sub, w - PAD_X - BORDER - x);
        lv_obj_set_x(c->sub, x);
        return;
    }
    if (form == FS_HALF || form == FS_BANK) {
        theme_one_line(c->name, w - 2 * PAD_X);
        lv_obj_set_pos(c->name, INSET, form == FS_BANK ? 16 : h - 6 - lv_font_get_line_height(&font_body_16));
    } else {
        lv_label_set_long_mode(c->name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(c->name, w - 2 * PAD_X);
        lv_obj_set_pos(c->name, INSET, NAME_Y);
    }
    if (parts & FS_SUB) {
        c->sub = theme_label(c->box, &font_label_14, C_SECOND, 0);
        theme_one_line(c->sub, w - 2 * PAD_X);
        if (form == FS_BANK)                        /* under the name */
            lv_obj_set_pos(c->sub, INSET, 16 + lv_font_get_line_height(&font_body_16));
    }
    if (parts & FS_FOOT) {
        c->foot = theme_label(c->box, &font_label_14, C_SECOND, 0);
        theme_one_line(c->foot, w - 2 * PAD_X);
        lv_obj_set_pos(c->foot, INSET, h - FOOT_Y);
    }
    if (compact(c) && form == FS_HALF) {            /* the name beside the letter; fs_card_text places it */
        int x = INSET + lv_text_get_width(key, (uint32_t)strlen(key), kf, 0) + SIDE_GAP;
        theme_one_line(c->name, w - BORDER - PAD_X - x);
        lv_obj_set_x(c->name, x);
    } else if (compact(c)) {                        /* FS_BANK: the name up a little, the foot under it */
        lv_obj_set_y(c->name, 14);
        lv_obj_set_y(c->foot, h - FOOT_Y + 1);
    }
}

void fs_card_paint(struct fs_card *c, uint32_t bg, uint32_t ring, uint32_t key)
{
    ring = c->ring ? c->ring : ring;
    theme_set_bg(c->box, bg);
    theme_set_border(c->box, ring ? ring : bg == C_SURFACE ? theme_edge(c->pos, bg) : bg);
    theme_set_color(c->key, key == C_SECOND || (key == C_PRIMARY && bg == C_SURFACE) ? theme_ink(c->pos, key) : key);
}

/* shown or hidden only when that changes: a refresh that changes nothing redraws nothing */
static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void fs_card_dot(struct fs_card *c, uint32_t col, int filled)
{
    if (!c->dot)
        return;
    show(c->dot, col != 0 && !c->warn);
    if (!col)
        return;
    theme_set_border(c->dot, col);
    theme_set_bg(c->dot, filled ? col : lv_color_to_u32(lv_obj_get_style_bg_color(c->box, 0)) & 0xFFFFFF);
}

/* the widest word, as LVGL breaks the lines: at a space, after a "-" ("Tap-" / "Tempo") */
static int widest_word(const char *text, const lv_font_t *f)
{
    int most = 0;
    while (*text) {
        uint32_t n = 0;
        while (text[n] && text[n] != ' ' && text[n] != '-')
            n++;
        if (text[n] == '-')
            n++;
        int w = lv_text_get_width(text, n, f, 0);
        most = w > most ? w : most;
        text += n;
        while (*text == ' ')
            text++;
    }
    return most;
}

/* a label that may end in "..." holds the dots, not the text: set only when the text is not the one set last */
static void set_kept(lv_obj_t *l, uint32_t *set, const char *t)
{
    uint32_t h = list_col_hash(t);
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, t);
    }
}

/* FS_CARD in a set font (the map): the foot along the bottom on one line or two, the sub under the name, the name
   on the lines left between them */
static void card_set(struct fs_card *c, const char *name, const char *sub, uint32_t sub_col, const char *foot)
{
    int tw = c->w - 2 * PAD_X, inner = c->h - 2 * BORDER, feet = 0;
    sub = sub ? sub : "";
    foot = foot ? foot : "";
    if (c->foot && foot[0]) {
        lv_point_t fs;
        lv_text_get_size(&fs, foot, &font_label_14, 0, 0, tw, LV_TEXT_FLAG_NONE);
        feet = fs.y > LH_12 ? 2 : 1;
    }
    int under = c->sub && sub[0] ? LH_12 - 2 : 0;
    /* the foot 6 px over the bottom (two lines: the name, and with it the set, may drop to the smaller type) */
    int foot_y = !feet ? inner : inner - 6 - feet * LH_12;
    int room = foot_y - NAME_Y - under + 1;
    const lv_font_t *big = name_font(c->form);
    int big_lines = room / lv_font_get_line_height(big);
    lv_point_t size;
    lv_text_get_size(&size, name, big, 0, 0, tw, LV_TEXT_FLAG_NONE);
    c->big_fits = (uint8_t)(big_lines > 0 && size.y <= big_lines * lv_font_get_line_height(big) &&
                            widest_word(name, big) <= tw);
    const lv_font_t *f = c->font;
    if (lv_obj_get_style_text_font(c->name, 0) != f)
        lv_obj_set_style_text_font(c->name, f, 0);
    int lh = lv_font_get_line_height(f), lines = room / lh;
    lines = lines < 1 ? 1 : lines < LINES ? lines : LINES;
    lv_text_get_size(&size, name, f, 0, 0, tw, LV_TEXT_FLAG_NONE);
    int h = size.y > lines * lh ? lines * lh : size.y < lh ? lh : size.y;
    lv_obj_set_height(c->name, h);
    if (c->sub) {
        lv_obj_set_pos(c->sub, INSET, NAME_Y + h - 2);
        set_kept(c->sub, &c->sub_set, sub);
        theme_set_color(c->sub, sub_col);
    }
    if (c->foot) {
        lv_obj_set_y(c->foot, feet ? foot_y : inner - 6 - LH_12);
        lv_obj_set_height(c->foot, (feet > 1 ? 2 : 1) * LH_12);
        set_kept(c->foot, &c->foot_set, foot);
    }
}

void fs_card_text(struct fs_card *c, const char *tag, uint32_t tag_col, const char *name, uint32_t name_col,
                  const char *sub, uint32_t sub_col, const char *foot)
{
    if (c->tag) {
        theme_set_text(c->tag, tag);
        theme_set_color(c->tag, tag_col);
        /* the tag left of the dot (aligned top right since create: only its offset, and only when it changes) */
        int dot = c->dot && (c->warn || !lv_obj_has_flag(c->dot, LV_OBJ_FLAG_HIDDEN));
        lv_obj_set_x(c->tag, dot ? -INSET - DOT - 6 : -INSET);
    }
    if (compact(c) && c->form == FS_HALF) {
        /* the name's room ends before the dot; one too wide for it takes the smaller type; on the letter's baseline
           (the card has no line under the name but the foot: LVGL leaves values that are the same alone) */
        int room = c->w - BORDER - PAD_X - (c->dot ? DOT + 6 : 0) - lv_obj_get_style_x(c->name, 0);
        const lv_font_t *f = lv_text_get_width(name, (uint32_t)strlen(name), &font_body_16, 0) > room ?
                             &font_label_14 : &font_body_16;
        const lv_font_t *kf = lv_obj_get_style_text_font(c->key, 0);
        if (lv_obj_get_style_text_font(c->name, 0) != f)
            lv_obj_set_style_text_font(c->name, f, 0);
        lv_obj_set_size(c->name, room, lv_font_get_line_height(f));
        lv_obj_set_y(c->name, lv_font_get_line_height(kf) - kf->base_line - (lv_font_get_line_height(f) - f->base_line));
    }
    set_kept(c->name, &c->name_set, name);
    theme_set_color(c->name, name_col);
    if (c->form == FS_CARD && c->font) {
        card_set(c, name, sub, sub_col, foot);
        return;
    }
    c->big_fits = (uint8_t)(lv_text_get_width(name, (uint32_t)strlen(name), name_font(c->form), 0) <= c->w - 2 * PAD_X);
    if (c->form == FS_SIDE) {                       /* one line or two, in the card's middle */
        int inner = c->h - 2 * BORDER, two = sub && sub[0];
        int y = (inner - (two ? 2 : 1) * LH_12) / 2;
        lv_obj_set_y(c->name, y);                   /* (LVGL leaves a value that is the same alone) */
        lv_obj_set_y(c->sub, y + LH_12);
    }
    if (c->form == FS_CARD || c->form == FS_KEY) {
        /* up to two lines, "..." after that; FS_KEY: on the card's bottom, FS_CARD: under the letter. A word too
           wide for the card takes the smaller type rather than being cut in two (unless the caller set the font of
           a set of cards). A low FS_CARD takes the lines that fit above the sub and the foot. */
        const lv_font_t *f = c->font ? c->font : widest_word(name, name_font(c->form)) > c->w - 2 * PAD_X ?
                             &font_body_16 : name_font(c->form);
        if (lv_obj_get_style_text_font(c->name, 0) != f)
            lv_obj_set_style_text_font(c->name, f, 0);
        int lh = lv_font_get_line_height(f), lines = LINES;
        if (c->form == FS_CARD) {
            int fit = (c->h - FOOT_Y - NAME_Y - LH_12 + 2) / lh;
            lines = fit < 1 ? 1 : fit < LINES ? fit : LINES;
        }
        lv_point_t size;
        lv_text_get_size(&size, name, f, 0, 0, c->w - 2 * PAD_X, LV_TEXT_FLAG_NONE);
        int h = size.y > lines * lh ? lines * lh : size.y < lh ? lh : size.y;
        lv_obj_set_height(c->name, h);
        if (c->form == FS_KEY)                     /* on the bottom, over the foot where there is one */
            lv_obj_set_y(c->name, c->h - (c->foot ? FOOT_Y + 2 : 4) - h);
        if (c->sub)
            lv_obj_set_pos(c->sub, INSET, NAME_Y + h - 2);
    }
    if (c->sub) {
        set_kept(c->sub, &c->sub_set, sub);
        theme_set_color(c->sub, sub_col);
    }
    if (c->foot)
        set_kept(c->foot, &c->foot_set, foot);
}

int fs_card_fits(const struct fs_card *c)
{
    return c->big_fits;
}

uint32_t fs_dim(uint32_t col)
{
    return lv_color_to_u32(lv_color_mix(rgb(col), rgb(C_BG), 44)) & 0xFFFFFF;
}

/* ---------------------------------------------------------------- what a key does */

const char *fs_fn_name(int fn)
{
    static const uint16_t names[] = {
        [FSF_LOOPER] = MSG_FSKEYS_FN_LOOPER, [FSF_DRUM] = MSG_FSKEYS_FN_DRUM, [FSF_TUNER] = MSG_FSKEYS_FN_TUNER,
        [FSF_TAP] = MSG_FSKEYS_FN_TAP, [FSF_BANK_UP] = MSG_FSKEYS_FN_BANK_UP, [FSF_BANK_DOWN] = MSG_FSKEYS_FN_BANK_DOWN,
        [FSF_PRESET_UP] = MSG_FSKEYS_FN_PRESET_UP, [FSF_PRESET_DOWN] = MSG_FSKEYS_FN_PRESET_DOWN,
        [FSF_BANK_MENU] = MSG_FSKEYS_FN_BANK_MENU, [FSF_DRUM_NEXT] = MSG_FSKEYS_FN_DRUM_NEXT,
        [FSF_DRUM_PREV] = MSG_FSKEYS_FN_DRUM_PREV, [FSF_EXP_AB] = MSG_FSKEYS_FN_EXP_AB, [FSF_MODE] = MSG_FSKEYS_FN_MODE,
        [FSF_STANDBY] = MSG_FSKEYS_FN_STANDBY,
    };
    static char text[24];
    if (fn >= FSF_CTRL1 && fn <= FSF_CTRL4) {
        lv_snprintf(text, sizeof text, "CTRL %d", fn - FSF_CTRL1 + 1);
        return text;
    }
    if (fn >= FSF_PRESET_A && fn <= FSF_PRESET_D) {
        char letter[2] = { (char)('A' + fn - FSF_PRESET_A), 0 };
        lv_snprintf(text, sizeof text, T(MSG_FSKEYS_FN_PRESET_N), letter);
        return text;
    }
    if (fn >= FSF_SLOT1 && fn <= FSF_SLOT12)
        return T(MSG_FSKEYS_FN_BLOCK);
    if (fn >= FSF_EQ_1 && fn <= FSF_EQ_10) {
        lv_snprintf(text, sizeof text, T(MSG_FSKEYS_FN_EQ_N), fn - FSF_EQ_1 + 1);
        return text;
    }
    if (fn == FSF_EQ_NEXT || fn == FSF_EQ_PREV)
        return T(fn == FSF_EQ_NEXT ? MSG_FSKEYS_FN_EQ_NEXT : MSG_FSKEYS_FN_EQ_PREV);
    if (fn > 0 && fn < (int)(sizeof names / sizeof names[0]) && names[fn])
        return T(names[fn]);
    return T(MSG_PRESET_NOTHING);
}

/* a function's words: bank and preset steps say where they go */
static void fn_text(const struct rig *r, int fn, char *out, unsigned size)
{
    int d = fn == FSF_BANK_UP || fn == FSF_PRESET_UP ? 1 : -1;
    if (fn == FSF_BANK_UP || fn == FSF_BANK_DOWN) {
        int banks = PRESET_COUNT / 4;
        lv_snprintf(out, size, T(MSG_FSKEYS_BANK), ((r->index / 4 + d) % banks + banks) % banks + 1);
    } else if (fn == FSF_PRESET_UP || fn == FSF_PRESET_DOWN) {
        int index = ((r->index + d) % PRESET_COUNT + PRESET_COUNT) % PRESET_COUNT;
        char label[8], name[PRESET_NAME_LEN + 1];
        presets_name(&r->src, index, name);
        preset_label(index, label);
        lv_snprintf(out, size, "%s %s", label, name[0] ? name : T(MSG_SCREENS_EMPTY));
    } else {
        lv_snprintf(out, size, "%s", fs_fn_name(fn));
    }
}

int fs_link_usable(const struct rig *r, const struct control *l)
{
    int p = l->action == CA_NOTHING ? CP_NO_BLOCK : control_link_problem(r, l);
    return p != CP_NO_BLOCK && p != CP_NOT_ADSR;
}

/* a group's links, gathered for the texts (one group at a time) */
static const struct control *group[CONTROL_MAX] SDRAM_BSS;

struct fs_what fs_key_words(struct ui_ctx *ui, int key, int mode, int hold, int words, char *out, unsigned size)
{
    const struct rig *r = ui->rig;
    int alt = control_alt(r, key, mode);
    int n = control_group_links(r, control_table_alt(r, key, mode, hold, alt), key, mode, hold, alt, 0, group,
                                CONTROL_MAX);
    return fs_links_words(ui, group, n > CONTROL_MAX ? CONTROL_MAX : n, words, out, size);
}

struct fs_what fs_key_text(struct ui_ctx *ui, int key, int mode, int hold, char *out, unsigned size)
{
    return fs_key_words(ui, key, mode, hold, FSW_PLUS, out, size);
}

struct fs_what fs_links_text(struct ui_ctx *ui, const struct control *const *links, int n, char *out, unsigned size)
{
    return fs_links_words(ui, links, n, FSW_PLUS, out, size);
}

struct fs_what fs_links_words(struct ui_ctx *ui, const struct control *const *links, int n, int words, char *out,
                              unsigned size)
{
    const struct rig *r = ui->rig;
    struct fs_what w = { FSK_NOTHING, -1, 0, 0 };
    const struct control *any = 0, *blk = 0, *prm = 0, *sc = 0, *mid = 0, *fn = 0;
    int members = 0, plus = words & FSW_PLUS;
    for (int i = 0; i < n; i++) {               /* the first of each kind among those that act */
        const struct control *l = links[i];
        if (!fs_link_usable(r, l) || ((words & FSW_ACTING) && control_link_problem(r, l) != CP_NONE))
            continue;
        any = any ? any : l;
        blk = blk || l->action != CA_BLOCK ? blk : l;
        prm = prm || l->action != CA_PARAM ? prm : l;
        sc = sc || l->action != CA_SCENE ? sc : l;
        mid = mid || l->action != CA_MIDI ? mid : l;
        fn = fn || l->action != CA_FN ? fn : l;
        members += l->action == CA_BLOCK || l->action == CA_PARAM;
    }
    char first[24];
    if (!any || any->action == CA_NOTHING) {
        lv_snprintf(out, size, "%s", T(MSG_PRESET_NOTHING));
    } else if (blk && rig_slot_used(r, blk->slot)) {    /* a block, and how many more blocks and parameters */
        w.kind = FSK_BLOCK, w.slot = blk->slot, w.more = members - 1;
        ui_slot_name(ui, blk->slot, first, sizeof first);
        if (members > 1 && plus)
            lv_snprintf(out, size, "%s +%d", first, members - 1);
        else
            lv_snprintf(out, size, "%s", first);
    } else if (prm && rig_slot_used(r, prm->slot)) {    /* a parameter: its name */
        struct rig_param p;
        w.kind = FSK_PARAM, w.slot = prm->slot, w.more = members - 1;
        lv_snprintf(first, sizeof first, "%s",
                    control_param_index(r, prm, &p) >= 0 ? p.def.name : ui_slot_tag(ui, prm->slot));
        if (members > 1 && plus)
            lv_snprintf(out, size, "%s +%d", first, members - 1);
        else
            lv_snprintf(out, size, "%s", first);
    } else if (sc) {
        w.kind = FSK_SCENE, w.arg = sc->arg;
        if (sc->arg < SCENE_COUNT && r->preset.scenes.name[sc->arg][0])
            lv_snprintf(out, size, "%s", r->preset.scenes.name[sc->arg]);
        else if (sc->arg < SCENE_COUNT)
            lv_snprintf(out, size, T(MSG_FSKEYS_SCENE), sc->arg + 1);
        else
            lv_snprintf(out, size, "%s", T(sc->arg == SCENE_NEXT ? MSG_FSKEYS_SCENE_NEXT : MSG_FSKEYS_SCENE_PREV));
    } else if (mid) {
        w.kind = FSK_MIDI;
        lv_snprintf(out, size, "%s %d", mid->flags & CF_PC ? "PC" : "CC", mid->arg);
    } else if (fn) {
        w.kind = FSK_FN, w.arg = fn->arg;
        fn_text(r, fn->arg, out, size);
    } else {                                            /* a modulator's trigger, a link to a block gone */
        w.kind = FSK_OTHER;
        ui_link_text(ui, any, out, size);
    }
    return w;
}

/* ---------------------------------------------------------------- a footswitch's card */

/* under the name: On / Off (and whose: a parameter's block, MIDI), the tempo of a tap key, a named scene's number */
static void state_text(struct ui_ctx *ui, struct fs_what w, int state, char *sub, unsigned size)
{
    int on = state == 1;
    if (state >= 0 && (w.kind == FSK_PARAM || w.kind == FSK_MIDI))
        lv_snprintf(sub, size, "%s \xC2\xB7 %s", w.kind == FSK_MIDI ? "MIDI" : ui_slot_tag(ui, w.slot),
                    T(on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
    else if (state >= 0)
        lv_snprintf(sub, size, "%s", T(on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
    else if (w.kind == FSK_FN && w.arg == FSF_TAP)
        lv_snprintf(sub, size, "%d BPM", rig_tempo(ui->rig));
    else if (w.kind == FSK_SCENE && w.arg < SCENE_COUNT && ui->rig->preset.scenes.name[w.arg][0])
        lv_snprintf(sub, size, T(MSG_FSKEYS_SCENE), w.arg + 1);
    else if (w.kind == FSK_MIDI)
        lv_snprintf(sub, size, "MIDI");
}

/* the texts set; a card with a sub line and no foot (BANK - / + on the map) says the foot there when it has no state */
static void card_texts(struct fs_card *c, const char *tag, const char *name, uint32_t name_col, const char *sub,
                       uint32_t sub_col, const char *foot)
{
    if (!c->foot && !sub[0])
        sub = foot, sub_col = C_SECOND;
    fs_card_text(c, tag, C_ACCENT, name, name_col, sub, sub_col, foot);
}

/* the map's state line: the blocks and parameters after the first one counted there ("Off · and 2 more") */
static void more_text(struct fs_what w, int state, char *sub, unsigned size)
{
    char more[32];
    if (w.more <= 0)
        return;
    lv_snprintf(more, sizeof more, T(MSG_CTLMAP_AND_MORE), w.more);
    if (state >= 0)
        lv_snprintf(sub, size, "%s \xC2\xB7 %s", T(state == 1 ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF), more);
    else
        lv_snprintf(sub, size, "%s", more);
}

/* a foot line ("Hold: %s"); on the map in its own words, and when wider than the card on two lines, the words after
   the colon on the second */
static void foot_text(const struct fs_card *c, int flags, uint16_t msg, const char *what, char *out, unsigned size)
{
    const char *fmt = T(flags && msg == MSG_FSKEYS_HOLD ? MSG_CTLMAP_HOLD : msg);
    lv_snprintf(out, size, fmt, what);
    if (!flags || !c->foot || lv_text_get_width(out, (uint32_t)strlen(out), &font_label_14, 0) <= c->w - 2 * PAD_X)
        return;
    char head[32];
    lv_snprintf(head, sizeof head, fmt, "");
    unsigned n = (unsigned)strlen(head);
    while (n && head[n - 1] == ' ')
        head[--n] = 0;
    lv_snprintf(out, size, "%s\n%s", head, what);
}

/* the global table's card: its links as written (the first function); a state only while they are what plays */
static void fill_global(struct ui_ctx *ui, struct fs_card *c, int key, int mode)
{
    const struct rig *r = ui->rig;
    struct preset_controls *g = &ui->rig->global;
    char name[40], sub[48] = "", foot[48] = "", what[40];
    int n = control_group_links(r, g, key, mode, 0, 0, 1, group, CONTROL_MAX);
    struct fs_what w = fs_links_words(ui, group, n > CONTROL_MAX ? CONTROL_MAX : n, FSW_ACTING, name, sizeof name);
    if (g->label[key][0])
        lv_snprintf(name, sizeof name, "%s", g->label[key]);
    int live = control_table(r, key, mode, 0) == g && !control_alt(r, key, mode);
    int state = live ? control_state(r, key, mode, 0) : -1, on = state == 1;
    int own = control_table_colour(g, key, mode, 0);
    uint32_t col = own ? theme_led_colour(own) : C_ACCENT;
    fs_card_paint(c, !on ? C_SURFACE : own ? fs_dim(col) : C_ACCENT_BG, 0, on ? C_PRIMARY : C_SECOND);
    fs_card_dot(c, w.kind != FSK_NOTHING && (key < CK_BANK_DOWN || state >= 0 || own) ? col : 0, state >= 0 ? on : 1);
    state_text(ui, w, state, sub, sizeof sub);
    more_text(w, state, sub, sizeof sub);
    if (control_keymode(g, key, mode, 1) == 1) {
        foot_text(c, FSC_GLOBAL, MSG_FSKEYS_HOLD, "F2", foot, sizeof foot);
    } else {
        n = control_group_links(r, g, key, mode, 1, 0, 1, group, CONTROL_MAX);
        n = n > CONTROL_MAX ? CONTROL_MAX : n;
        if (fs_links_words(ui, group, n, FSW_PLUS | FSW_ACTING, what, sizeof what).kind != FSK_NOTHING)
            foot_text(c, FSC_GLOBAL, MSG_FSKEYS_HOLD, what, foot, sizeof foot);
    }
    uint32_t name_col = w.kind == FSK_NOTHING ? C_QUIET : C_PRIMARY;
    if (w.kind == FSK_NOTHING && c->broken) {       /* no press link acts: what is wrong, not "Nothing" */
        lv_snprintf(name, sizeof name, "%s", c->broken);
        name_col = C_SECOND;
    }
    card_texts(c, "", name, name_col, sub, on ? col : C_SECOND, foot);
}

void fs_card_fill(struct ui_ctx *ui, struct fs_card *c, int key, int mode, int flags)
{
    if (flags & FSC_GLOBAL) {
        fill_global(ui, c, key, mode);
        return;
    }
    const struct rig *r = ui->rig;
    char name[40], sub[48] = "", foot[48] = "", what[40];
    const struct preset_controls *tab = control_table(r, key, mode, 0);
    int alt = control_alt(r, key, mode);            /* its second function: a name and a colour of its own */
    struct fs_what w = fs_key_words(ui, key, mode, 0, flags ? FSW_ACTING : FSW_PLUS, name, sizeof name);
    const char *label = control_label(r, key, mode, alt);
    if (label[0])
        lv_snprintf(name, sizeof name, "%s", label);
    int state = control_state(r, key, mode, 0), on = state == 1;
    int menu = w.slot >= 0 ? r->preset.slot[w.slot].menu : -1;
    int own = control_table_colour(tab, key, mode, alt);
    uint32_t col = own ? theme_led_colour(own) : menu >= 0 ? theme_menu_color(menu) : C_ACCENT;
    uint32_t bg = !on ? C_SURFACE : own ? fs_dim(col) : menu >= 0 ? theme_menu_dim(menu) : C_ACCENT_BG;
    fs_card_paint(c, bg, on ? theme_lit_ring(col) : 0, on ? C_PRIMARY : C_SECOND);
    /* the dot: filled while on (or when the key runs something without a state), a ring while off; BANK - / + only
       with a state or a colour of their own (the bank steps are their usual job) */
    int dot = w.kind != FSK_NOTHING && (key < CK_BANK_DOWN || state >= 0 || own);
    fs_card_dot(c, dot ? col : 0, state >= 0 ? on : 1);
    state_text(ui, w, state, sub, sizeof sub);
    if (flags)
        more_text(w, state, sub, sizeof sub);

    /* holding it: an ALTERNATE key switches to its other function; else its long press, or where its links are */
    int from = control_from_global(r, key, mode, 0, alt);
    if (control_alternate(r, key, mode)) {
        foot_text(c, flags, MSG_FSKEYS_HOLD, alt ? "F1" : "F2", foot, sizeof foot);
    } else if (control_gates(r, key, mode)) {
        foot[0] = 0;                                /* held: a modulator's gate open, no long press */
    } else if (control_count(r, key, mode, 1, CA_NONE)) {
        int words = flags ? FSW_PLUS | FSW_ACTING : FSW_PLUS;
        if (fs_key_words(ui, key, mode, 1, words, what, sizeof what).kind != FSK_NOTHING)
            foot_text(c, flags, MSG_FSKEYS_HOLD, what, foot, sizeof foot);
    } else if (from && !compact(c)) {               /* two lines only: the second is for what holding does */
        lv_snprintf(foot, sizeof foot, "%s", T(MSG_FSKEYS_EVERY));
    }                                               /* else quiet: holding it does nothing */
    uint32_t name_col = w.kind == FSK_NOTHING ? C_QUIET : C_PRIMARY;
    if (flags & FSC_MAP) {
        if (from && w.kind != FSK_NOTHING)
            name_col = C_SECOND;                    /* grey: the global table's links */
        if (w.kind == FSK_NOTHING && c->broken) {   /* no press link acts: what is wrong, not "Nothing" */
            lv_snprintf(name, sizeof name, "%s", c->broken);
            name_col = C_SECOND;
        }
        if (control_source(r, key, mode, 0, alt) == CS_NOTHING) {   /* silenced here: what plays elsewhere */
            int n = control_group_links(r, &r->global, key, mode, 0, alt, 0, group, CONTROL_MAX);
            if (fs_links_text(ui, group, n > CONTROL_MAX ? CONTROL_MAX : n, what, sizeof what).kind != FSK_NOTHING) {
                lv_snprintf(sub, sizeof sub, "%s", T(MSG_FSKEYS_IN_PRESET));
                if (!foot[0])
                    foot_text(c, flags, MSG_FSKEYS_ELSEWHERE, what, foot, sizeof foot);
            }
        }
    }
    const char *tag = alt ? "F2" : "";
    if (alt && compact(c) && c->form == FS_HALF) {  /* a half card's top line is the name's: F2 said under it */
        char hold[48];
        lv_snprintf(hold, sizeof hold, "%s", foot);
        lv_snprintf(foot, sizeof foot, "F2 \xC2\xB7 %s", hold);
        tag = "";
    }
    card_texts(c, tag, name, name_col, sub, on ? col : C_SECOND, foot);
}
