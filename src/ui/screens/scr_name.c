/*
 * Preset or scene name (ui->name_scene): an on-screen keyboard, opened from the save screen or by holding a scene;
 * also a footswitch card's name (ui->name_key; ui->name_alt: its second function's) and a favorite's name
 * (ui->name_fav_slot: save that block as one, ui->name_fav: rename it), where a name another favorite has asks first (the counter says so: Done again replaces
 * that one, a key typed asks no more). The name in a field on top with its caret and length, the keys under it;
 * the bar says what is named.
 *
 * Touch: tap the keys; hold Delete = clear the name. Without touch: MENU turns = key (knob 1 = row), MENU
 * press = type it. SAVE or Done = keep the name, EXIT = back without changes. Either way the save screen comes
 * back; the name is written with the preset.
 *
 * Also a global EQ profile's name (ui->name_eq, from the EQ screen's profiles), stored at once.
 * Also a Clone slot's name (ui->name_clone, from the capture screen), stored at once.
 *
 * Also the overclock's confirmation (ui->name_turbo, from GLOBAL's CPU CLOCK): a warning on top first, then the
 * word TURBO typed and Done turn it on; anything else typed stays here, EXIT leaves it off.
 */
#include "engine/audio_engine.h"
#include "engine/cabir.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "model/eq_profile.h"
#include "model/favorites.h"
#include "model/settings.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define FIELD_Y   (UI_TOPBAR_H + 2)
#define FIELD_H   36
#define FIELD_PAD 12
#define CARET_H   20
#define KEY_GAP   4
#define KEYS_X    UI_GUTTER
#define KEYS_Y    (FIELD_Y + FIELD_H + KEY_GAP)
#define KEY_H     32                        /* no smaller than the outlined keys before */
#define PITCH_Y   (KEY_H + KEY_GAP)
#define KEY_W     ((UI_W - 2 * UI_GUTTER - 9 * KEY_GAP) / 10)
#define PITCH_X   (KEY_W + KEY_GAP)
#define C_PRESSED C_EDGE                    /* a key under the finger */
#define CLONE_NAME_MAX 16                   /* a Clone slot's name (its field keeps 17, the last 0 here) */

static const char *const letters[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.'/" };

enum { K_CHARS = 40, K_SHIFT = K_CHARS, K_SPACE, K_BACK, K_OK, K_COUNT };

/* bottom row: key, width in key units */
static const struct { int key, units; } bottom[] = { { K_SHIFT, 2 }, { K_SPACE, 4 }, { K_BACK, 2 }, { K_OK, 2 } };

static struct {
    lv_obj_t *field, *text, *caret, *count;
    lv_obj_t *keys[K_COUNT], *labels[K_COUNT];
    char name[PRESET_NAME_LEN + 1];
    int selected, lower;
    int max;                                /* PRESET_NAME_LEN, SCENE_NAME_LEN or FAV_NAME_LEN */
    int clash;                              /* the favorite this name would replace: asked, Done again replaces */
    int wrong;                              /* TURBO: Done with another word */
} s SDRAM_BSS;

#define TURBO_WORD "TURBO"

/* TURBO typed (either case): the overclock on, as GLOBAL's CPU CLOCK sets it; 0 = another word */
static int turbo_done(struct ui_ctx *ui)
{
    static const char word[] = TURBO_WORD;
    for (int i = 0; i < (int)sizeof word; i++) {
        char c = s.name[i];
        if ((c >= 'a' && c <= 'z' ? (char)(c - 32) : c) != word[i]) {
            s.wrong = 1;
            ui->rev++;
            return 0;
        }
    }
    if (ui->name_boost) {
        ui->settings->boost = 1;
        ui_toast(T(MSG_PRESET_BOOST_NEXT));  /* where a preset is marked for it */
    } else
        ui->settings->cpu_clock = (uint8_t)ui->name_turbo;
    settings_apply(ui->settings);           /* at once; a crash with it on turns it off (app/recovery.c) */
    settings_touch();
    return 1;
}

static int naming_favorite(const struct ui_ctx *ui)
{
    return ui->name_fav_slot >= 0 || ui->name_fav >= 0;
}

static char key_char(int k)
{
    char c = letters[k / 10][k % 10];
    return s.lower && c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}

static void type(int k)
{
    size_t len = strlen(s.name);
    s.clash = -1;
    s.wrong = 0;
    if (k < K_CHARS || k == K_SPACE) {
        if ((int)len < s.max && !(k == K_SPACE && len == 0)) {
            s.name[len] = k == K_SPACE ? ' ' : key_char(k);
            s.name[len + 1] = 0;
        }
    } else if (k == K_BACK) {
        if (len)
            s.name[len - 1] = 0;
    } else if (k == K_SHIFT) {
        s.lower = !s.lower;
    }
}

/* a favorite saved or renamed; 0 = not yet (a name that clashes was asked about) */
static int favorite_done(struct ui_ctx *ui)
{
    static struct favorite f, old;
    size_t len = strlen(s.name);
    while (len && s.name[len - 1] == ' ')
        s.name[--len] = 0;
    if (!len)
        return 0;
    int clash = favorites_find(s.name);
    if (clash == ui->name_fav)
        clash = -1;                         /* its own name */
    if (clash >= 0 && s.clash != clash) {
        s.clash = clash;
        ui->rev++;
        return 0;
    }
    int err;
    char text[64];                          /* the longest toast with a 16-letter name is 48 bytes (de) */
    if (ui->name_fav >= 0) {
        if (favorites_get(ui->name_fav, &f) != 0)
            return 1;
        memset(f.name, 0, sizeof f.name);
        memcpy(f.name, s.name, len < FAV_NAME_LEN ? len : FAV_NAME_LEN);
        err = favorites_put(ui->name_fav, &f);
        if (!err && clash >= 0)
            favorites_delete(clash);
    } else {
        int k = clash >= 0 ? clash : favorites_free();
        if (k < 0) {
            ui_toast(T(MSG_FAV_FULL));
            return 1;
        }
        if (rig_favorite_of(ui->rig, ui->name_fav_slot, s.name, &f) != 0)
            return 1;
        if (clash >= 0 && favorites_get(clash, &old) == 0 && (old.flags & FAV_DEFAULT) && old.menu == f.menu &&
            old.id == f.id)
            f.flags |= FAV_DEFAULT;         /* replacing the model's default: it stays the default */
        err = favorites_put(k, &f);
    }
    lv_snprintf(text, sizeof text, T(err ? MSG_FAV_SAVE_FAILED : MSG_FAV_SAVED), f.name);
    ui_toast(text);
    return 1;
}

static void finish(struct ui_ctx *ui, int keep)
{
    if (ui->name_turbo) {
        if (keep && !turbo_done(ui))
            return;                         /* another word: the keyboard stays */
    } else if (keep && ui->name_clone >= 0) {
        char name[IR_FS_NAME_LEN + 1];
        memset(name, 0, sizeof name);
        memcpy(name, s.name, strlen(s.name) < IR_FS_NAME_LEN ? strlen(s.name) : IR_FS_NAME_LEN);
        int flash = engine_flash_begin();   /* the audio plays on: nothing in it reads the flash */
        irfs_rename(ui->name_ir ? IRFS_USER : IRFS_CLONE, ui->name_clone, name);
        engine_flash_end(flash);
        if (ui->name_ir)
            cabir_sources(&ui->rig->cat);   /* MIC B's list names the user IRs */
        ui_changed();
    } else if (keep && ui->name_eq >= 0) {
        if (eq_profile_rename(ui->name_eq, s.name))
            ui_toast(T(MSG_EQ_SAVE_FAILED));
        ui_changed();
    } else if (keep && naming_favorite(ui)) {
        if (!favorite_done(ui))
            return;                         /* asked about a clash: the keyboard stays */
        ui_changed();
    } else if (keep) {
        if (ui->name_key >= 0 && ui->name_key < CK_KEYS) {
            struct preset_controls *c = ui_ctl_table(ui);
            char *label = ui->name_alt ? c->alt_label[ui->name_key] : c->label[ui->name_key];
            if (strcmp(label, s.name) != 0) {
                memcpy(label, s.name, CONTROL_LABEL);
                label[CONTROL_LABEL] = 0;
                ui_ctl_edited(ui);
            }
        } else if (ui->name_scene >= 0) {
            rig_scene_set_name(ui->rig, ui->name_scene, s.name);
        } else {
            rig_set_name(ui->rig, s.name);
        }
        ui_changed();
    }
    ui->name_scene = -1;
    ui->name_key = -1;
    ui->name_fav_slot = ui->name_fav = -1;
    ui->name_turbo = 0;
    ui->name_eq = -1;
    ui->name_clone = -1;
    ui_back();
}

static void press(struct ui_ctx *ui, int k)
{
    if (k == K_OK) {
        finish(ui, 1);
        return;
    }
    type(k);
    ui->rev++;
}

/* ---------------------------------------------------------------- touch */

static void on_key(struct ui_ctx *ui, const struct gesture *g)
{
    s.selected = g->tag;
    if (g->kind == GESTURE_TAP) {
        press(ui, g->tag);
    } else if (g->kind == GESTURE_LONG && g->tag == K_BACK) {
        s.name[0] = 0;
        ui->rev++;
    }
}

/* ---------------------------------------------------------------- drawing */

/* a key: the characters on the raised grey, the bottom row's words on the card grey, Done in amber; the cursor is
   a white ring round it (in the gap between the keys) */
static lv_obj_t *key_box(lv_obj_t *root, int k, int x, int y, int w)
{
    int ok = k == K_OK;
    uint32_t bg = ok ? C_ACCENT : k < K_CHARS ? C_RAISED : C_SURFACE;
    lv_obj_t *b = theme_box(root, x, y, w, KEY_H, bg);
    lv_obj_set_style_radius(b, R_TILE, 0);
    lv_obj_set_style_bg_color(b, rgb(ok ? C_PRIMARY : C_PRESSED), LV_STATE_PRESSED);
    lv_obj_set_style_outline_color(b, rgb(C_PRIMARY), 0);
    lv_obj_set_style_outline_pad(b, 0, 0);
    /* a character in the biggest type its key takes, the bottom row's words smaller */
    s.labels[k] = theme_label(b, k < K_CHARS ? &font_value_20 : &font_body_16, ok ? C_BG : C_PRIMARY, 0);
    lv_obj_center(s.labels[k]);
    gesture_bind(b, on_key, k);
    return b;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.field = theme_box(root, UI_GUTTER, FIELD_Y, UI_W - 2 * UI_GUTTER, FIELD_H, C_SURFACE);
    lv_obj_set_style_radius(s.field, R_CARD, 0);
    s.text = theme_label(s.field, &font_value_20, C_PRIMARY, 0);
    theme_one_line(s.text, 1);                      /* refresh: as wide as it is, or the room the counter leaves */
    lv_obj_align(s.text, LV_ALIGN_LEFT_MID, FIELD_PAD, 0);
    s.caret = theme_box(s.field, FIELD_PAD, (FIELD_H - CARET_H) / 2, 2, CARET_H, C_ACCENT);
    s.count = theme_label(s.field, &font_label_14, C_SECOND, 0);
    for (int k = 0; k < K_CHARS; k++)
        s.keys[k] = key_box(root, k, KEYS_X + (k % 10) * PITCH_X, KEYS_Y + (k / 10) * PITCH_Y, KEY_W);
    int x = KEYS_X;
    for (unsigned i = 0; i < sizeof bottom / sizeof bottom[0]; i++) {
        int w = bottom[i].units * PITCH_X - KEY_GAP;
        s.keys[bottom[i].key] = key_box(root, bottom[i].key, x, KEYS_Y + 4 * PITCH_Y, w);
        x += bottom[i].units * PITCH_X;
    }
}

static void enter(struct ui_ctx *ui)
{
    s.clash = -1;
    s.wrong = 0;
    if (ui->name_turbo > 0 && ui->name_turbo < SETTINGS_CPU_CHOICES) {
        char text[400];
        s.name[0] = 0;
        s.max = (int)sizeof TURBO_WORD - 1;
        s.lower = 0;
        s.selected = 14;                    /* T, for MENU turns */
        lv_snprintf(text, sizeof text, T(ui->name_boost ? MSG_TURBO_BOOST_WARNING : MSG_TURBO_WARNING),
                    settings_cpu_mhz[ui->name_turbo]);
        ui_alert(T(ui->name_boost ? MSG_TURBO_BOOST_TITLE : MSG_TURBO_TITLE), text);
        return;
    }
    ui->name_turbo = 0;
    if (ui->name_clone >= 0) {
        char name[IR_FS_NAME_LEN + 1];
        memset(s.name, 0, sizeof s.name);
        if (ir_fs_name(!ui->name_ir, ui->name_clone, name) == 0)
            memcpy(s.name, name, strlen(name) < CLONE_NAME_MAX ? strlen(name) : CLONE_NAME_MAX);
        s.max = CLONE_NAME_MAX;
    } else if (ui->name_eq >= 0) {
        memset(s.name, 0, sizeof s.name);
        eq_profile_name(ui->name_eq, s.name);
        s.max = EQ_PROFILE_NAME;
    } else if (naming_favorite(ui)) {
        static struct favorite f;
        char model[32] = "";
        if (ui->name_fav >= 0 && favorites_get(ui->name_fav, &f) == 0)
            memcpy(model, f.name, sizeof f.name);
        else if (ui->name_fav_slot >= 0)
            ui_slot_name(ui, ui->name_fav_slot, model, sizeof model);   /* the model's name to start from */
        memset(s.name, 0, sizeof s.name);
        memcpy(s.name, model, FAV_NAME_LEN);
        s.max = FAV_NAME_LEN;
    } else if (ui->name_key >= 0 && ui->name_key < CK_KEYS) {
        const struct preset_controls *c = ui_ctl_table(ui);
        memcpy(s.name, ui->name_alt ? c->alt_label[ui->name_key] : c->label[ui->name_key], CONTROL_LABEL + 1);
        s.max = CONTROL_LABEL;
    } else if (ui->name_scene >= 0) {
        rig_scene_name(ui->rig, ui->name_scene, s.name);
        s.max = SCENE_NAME_LEN;
    } else {
        memcpy(s.name, ui->rig->preset.name, sizeof s.name);
        s.max = PRESET_NAME_LEN;
    }
    s.selected = K_OK;
}

/* the bar: what is named, and whose (the preset's number and name; nothing for a favorite) */
static void bar(struct ui_ctx *ui)
{
    char title[48], note[PRESET_NAME_LEN + 16], label[8];
    const char *pname = ui->rig->preset.name[0] ? ui->rig->preset.name : T(MSG_SCREENS_UNNAMED);
    preset_label(ui->rig->index, label);
    lv_snprintf(note, sizeof note, "%s %s", label, pname);
    if (ui->name_turbo) {
        lv_snprintf(note, sizeof note, T(MSG_TURBO_NOTE), settings_cpu_mhz[ui->name_turbo]);
        lv_snprintf(title, sizeof title, "%s", T(MSG_TURBO_BAR));
    } else if (ui->name_clone >= 0) {
        lv_snprintf(title, sizeof title, T(ui->name_ir ? MSG_NAME_BAR_IR : MSG_NAME_BAR_CLONE), ui->name_clone + 1);
        note[0] = 0;
    } else if (ui->name_eq >= 0) {
        lv_snprintf(title, sizeof title, T(MSG_NAME_BAR_EQ), ui->name_eq + 1);
        note[0] = 0;
    } else if (naming_favorite(ui)) {
        lv_snprintf(title, sizeof title, "%s", T(ui->name_fav >= 0 ? MSG_NAME_BAR_FAV_RENAME : MSG_NAME_BAR_FAV));
        note[0] = 0;
    } else if (ui->name_key >= 0) {
        lv_snprintf(title, sizeof title, "%s", T(MSG_NAME_BAR_FOOTSWITCH));
        if (ui->ctl_global)
            lv_snprintf(note, sizeof note, "%s", T(MSG_FSKEYS_EVERY));
    } else if (ui->name_scene >= 0) {
        lv_snprintf(title, sizeof title, T(MSG_NAME_BAR_SCENE), ui->name_scene + 1);
    } else {
        lv_snprintf(title, sizeof title, "%s", T(MSG_SAVE_ROW_NAME));
        lv_snprintf(note, sizeof note, "%s", label);   /* the name itself is in the field */
    }
    top_bar_sub_note(title, note);
}

__attribute__((minsize)) static void refresh(struct ui_ctx *ui)
{
    char count[48];
    bar(ui);
    size_t len = strlen(s.name);
    if (s.wrong)
        lv_snprintf(count, sizeof count, "%s", T(MSG_TURBO_BAR));
    else if (s.clash >= 0)
        lv_snprintf(count, sizeof count, "%s", T(MSG_NAME_EXISTS));
    else
        lv_snprintf(count, sizeof count, T(MSG_NAME_COUNT), (int)len, s.max);
    theme_set_text(s.count, count);
    theme_set_color(s.count, s.wrong ? C_CLIP : s.clash >= 0 ? C_ACCENT : C_SECOND);
    lv_obj_align(s.count, LV_ALIGN_RIGHT_MID, -FIELD_PAD, 0);
    /* the name as wide as it is; one that would reach the counter's words ends in "..." before them */
    lv_obj_update_layout(s.count);
    int room = UI_W - 2 * UI_GUTTER - 2 * FIELD_PAD - lv_obj_get_width(s.count) - 12;
    int w = lv_text_get_width(s.name, (uint32_t)len, &font_value_20, 0);
    w = w > room ? room : w;
    theme_set_text(s.text, s.name);
    lv_obj_set_width(s.text, w > 0 ? w : 1);
    lv_obj_set_x(s.caret, FIELD_PAD + (len ? w + 2 : 0));
    theme_set_bg(s.caret, (int)len < s.max ? C_ACCENT : C_QUIET);   /* full: no more letters */
    for (int k = 0; k < K_CHARS; k++) {
        char c[2] = { key_char(k), 0 };
        theme_set_text(s.labels[k], c);
        lv_obj_center(s.labels[k]);
    }
    theme_set_text(s.labels[K_SHIFT], s.lower ? "ABC" : "abc");
    theme_set_text(s.labels[K_SPACE], T(MSG_NAME_KEY_SPACE));
    theme_set_text(s.labels[K_BACK], T(MSG_NAME_KEY_DELETE));
    theme_set_text(s.labels[K_OK], T(MSG_NAME_KEY_DONE));
    for (int k = K_SHIFT; k <= K_OK; k++)
        lv_obj_center(s.labels[k]);
    for (int k = 0; k < K_COUNT; k++)
        if (lv_obj_get_style_outline_width(s.keys[k], 0) != (k == s.selected ? 2 : 0))
            lv_obj_set_style_outline_width(s.keys[k], k == s.selected ? 2 : 0, 0);
}

/* the key below / above in the encoder order: rows of 10, then the bottom row */
static int row_move(int k, int d)
{
    if (k >= K_CHARS) {
        int col = k == K_SHIFT ? 0 : k == K_SPACE ? 3 : k == K_BACK ? 6 : 8;
        return d < 0 ? 30 + col : k;
    }
    int to = k + 10 * d;
    if (to < 0)
        return k;
    if (to >= K_CHARS) {
        int col = k % 10;
        return col < 2 ? K_SHIFT : col < 6 ? K_SPACE : col < 8 ? K_BACK : K_OK;
    }
    return to;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.selected = ((s.selected + d) % K_COUNT + K_COUNT) % K_COUNT;
        ui->rev++;
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB1);
    if (d) {
        for (int i = 0; i < (d < 0 ? -d : d); i++)
            s.selected = row_move(s.selected, d < 0 ? -1 : 1);
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        press(ui, s.selected);
        return 1;
    }
    if (ui_pressed(ev, BTN_SAVE)) {
        finish(ui, 1);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        finish(ui, 0);
        return 1;
    }
    return 1;                               /* nothing else applies while typing */
}

/* left any way (EXIT held goes home): the next opening names the preset unless asked otherwise */
static void leave(struct ui_ctx *ui)
{
    ui->name_scene = -1;
    ui->name_key = -1;
    ui->name_fav_slot = ui->name_fav = -1;
    ui->name_turbo = 0;
    ui->name_eq = -1;
    ui->name_clone = -1;
}

const struct screen screen_name = { create, enter, refresh, input, leave };
