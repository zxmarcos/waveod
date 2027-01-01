/*
 * The footswitch homes' pieces (the stomp and scene tabs, the rounded style, ui/theme.h): the preset's number and
 * name in the corner, cards laid like the footswitches, and what a key does in a few words.
 */
#pragma once

#include "lvgl.h"

struct ui_ctx;

/* the homes' grid, top to bottom: the corner and BANK - / +, a strip (the pairs, the chain), A-D */
#define FS_COL_GAP  8
#define FS_ROW_GAP  6
#define FS_COL_W    ((UI_W - 2 * UI_GUTTER - 3 * FS_COL_GAP) / 4)
#define FS_COL_X(i) (UI_GUTTER + (i) * (FS_COL_W + FS_COL_GAP))
#define FS_HEAD_Y   (UI_TOPBAR_H + 2)
#define FS_HEAD_H   54
#define FS_STRIP_Y  (FS_HEAD_Y + FS_HEAD_H + FS_ROW_GAP)
#define FS_STRIP_H  22
#define FS_KEYS_Y   (FS_STRIP_Y + FS_STRIP_H + FS_ROW_GAP)
#define FS_KEYS_H   (UI_H - 8 - FS_KEYS_Y)

/* the preset's number and name on one line, over A and B */
struct fs_corner {
    lv_obj_t *number, *name;
    int16_t x, y, w, h;
};

void fs_corner_create(struct fs_corner *c, lv_obj_t *parent, int x, int y, int w, int h);
void fs_corner_set(struct fs_corner *c, int index, const char *name);
/* The same with a number and a name of one's own (the BANK screen: the bank's number and the word "Bank"). */
void fs_corner_text(struct fs_corner *c, const char *number, const char *name, uint32_t name_col);

enum fs_form {
    FS_CARD,        /* A-D: the letter (and a dot), the name on up to two lines, a line under it, one along the bottom */
    FS_KEY,         /* a scene key under the chain: a big letter, the name along the bottom */
    FS_HALF,        /* half a key: the letter, the name along the bottom on one line */
    FS_BANK,        /* BANK - / +: the key's name small (and a dot), what it does under it */
    FS_SIDE,        /* a low card (the looper's): the letter at the left, the name and the sub beside it, small */
};

enum fs_part { FS_TAG = 1, FS_DOT = 2, FS_SUB = 4, FS_FOOT = 8, FS_HOLD = 16 };

struct fs_card {
    lv_obj_t *box;                  /* the card: bind the touches here */
    lv_obj_t *track;                /* FS_HOLD: where a hold bar grows (gesture_bind_hold), inside the rounded corners */
    lv_obj_t *key, *name;
    lv_obj_t *tag, *dot, *sub, *foot;   /* when asked for (enum fs_part), else 0; tag: top right */
    const lv_font_t *font;          /* FS_CARD / FS_KEY: the name's font for a set of cards, 0 = each card its own */
    uint32_t ring;                  /* a ring the caller keeps over any other (the MENU cursor's), 0 = none */
    uint32_t name_set, sub_set, foot_set;   /* hashes of the texts set last (a cut label holds the dots) */
    int16_t w, h;
    uint8_t form;
    uint8_t big_fits;               /* the name set last fits in the form's own font (fs_card_fits) */
    uint8_t warn;                   /* the caller's sign sits where the dot is: the dot stays hidden */
    int8_t pos;                     /* A-D: 0..3 (the theme's hue for it), else -1 */
    const char *broken;             /* fs_card_fill on the map: the name (grey) when no press link acts for a
                                       problem (else "Nothing" would read as chosen silence); 0 = none */
};

/* key: its letter (FS_BANK: its name); parts: enum fs_part */
void fs_card_create(struct fs_card *c, lv_obj_t *parent, int form, int parts, const char *key, int x, int y, int w,
                    int h);
/* The ground, a ring round it (0 = none) and the letter's colour. */
void fs_card_paint(struct fs_card *c, uint32_t bg, uint32_t ring, uint32_t key);
/* The dot: col 0 = none, else filled or a ring of that colour. */
void fs_card_dot(struct fs_card *c, uint32_t col, int filled);
/* The texts with their colours (those of parts the card has not are left out), then everything placed. */
void fs_card_text(struct fs_card *c, const char *tag, uint32_t tag_col, const char *name, uint32_t name_col,
                  const char *sub, uint32_t sub_col, const char *foot);

/* Whether the name set last fits in the form's own font (measuring a set of cards for theirs): one line; a card
   with a set font (FS_CARD), the lines it has above its other texts, each word whole (a line may end after "-"). */
int fs_card_fits(const struct fs_card *c);

/* The ground of a lit card in a colour of its own (a footswitch's LED colour): that colour's dark tint. */
uint32_t fs_dim(uint32_t col);

enum fs_fill_flag {
    FSC_GLOBAL = 1,                 /* the global table's links as written, not the loaded preset as played */
    FSC_MAP = 2,                    /* the controls map: the global table's links grey, a group silenced in the
                                       preset says so and what plays elsewhere */
};
/* On the map (either flag) the name has no "+N": the state line says "and N more"; a foot wider than the card
   breaks after its colon. */

/* Footswitch key's card (A-D: FS_CARD, BANK - / +: FS_BANK) as the homes show it: what it does in mode (an enum
   control_mode bit) as the loaded preset plays it, on / off, what holding it does; flags: enum fs_fill_flag. */
void fs_card_fill(struct ui_ctx *ui, struct fs_card *c, int key, int mode, int flags);

enum fs_kind { FSK_NOTHING, FSK_BLOCK, FSK_PARAM, FSK_SCENE, FSK_MIDI, FSK_FN, FSK_OTHER };

struct fs_what {
    int kind;                       /* enum fs_kind */
    int slot;                       /* FSK_BLOCK / FSK_PARAM: the block shown (the first one), else -1 */
    int arg;                        /* FSK_FN: the function; FSK_SCENE: the scene, SCENE_NEXT / SCENE_PREV */
    int more;                       /* FSK_BLOCK / FSK_PARAM: the blocks and parameters after the first ("+N") */
};

/* What key's press group (hold: its long press group) does in mode (an enum control_mode bit), in a few words:
   a block's name and how many more, a parameter's, a scene's, a MIDI message, a function (bank and preset steps:
   where they go), "Nothing". */
struct fs_what fs_key_text(struct ui_ctx *ui, int key, int mode, int hold, char *out, unsigned size);

struct rig;
struct control;

/* The same for a group's links (control_group_links: in table order), those that act. */
struct fs_what fs_links_text(struct ui_ctx *ui, const struct control *const *links, int n, char *out, unsigned size);

enum fs_words {
    FSW_PLUS = 1,                   /* "+N" after a block's or a parameter's name that has company */
    FSW_ACTING = 2,                 /* only links without a problem (control_link_problem), not fs_link_usable's */
};
/* fs_key_text / fs_links_text with words: enum fs_words (those two: FSW_PLUS) */
struct fs_what fs_key_words(struct ui_ctx *ui, int key, int mode, int hold, int words, char *out, unsigned size);
struct fs_what fs_links_words(struct ui_ctx *ui, const struct control *const *links, int n, int words, char *out,
                              unsigned size);

/* Whether link l acts: not a NOTHING link, nor one whose block or modulator is not there (control_link_problem). */
int fs_link_usable(const struct rig *r, const struct control *l);

/* A footswitch function (enum fs_function) as the cards name it. */
const char *fs_fn_name(int fn);
