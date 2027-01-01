#include "ui/theme.h"
#include "fw/library.h"
#include "fw/wv_theme.h"
#include "platform/time.h"
#include "platform/sdram.h"
#include "src/core/lv_obj_private.h"            /* an object's local styles, for theme_recolour */
#include "src/core/lv_obj_style_private.h"
#include <string.h>

/* The colour tables, in the SDRAM: the main loop's, and the ITCM is nearly full */
#if defined(__arm__)
#define SDRAM_TABLE __attribute__((section(".sdram_const.theme")))
#else
#define SDRAM_TABLE
#endif

/* The themes, by role (enum theme_role's order). Dark is the design's. Midnight: a blue-black ground, sky blue for
   what is active. Carbon: black and white, no colour but the blocks' own. Light: white cards on a warm grey, the
   amber deep enough to carry the ground's colour as text. Dark Rainbow: a slate ground and a gold accent, with a
   hue for each position (A-D, the knobs, the cards). Rainbow: an indigo ground, those hues also round the cards.
   Warm: a brown ground, a tangerine accent, warm lines round the cards. TR_WARN stays an amber in all of them. */
SDRAM_TABLE static const uint32_t themes[THEME_COUNT][TR_COUNT] = {
    [THEME_DARK] = {
        0x0A0A09, 0x1F1E1C, 0x5E5C57, 0xEDEBE6, 0xF2AF48, 0x75DF8F, 0xFB5855, 0x1C1C1E, 0x141415,
        0x2C2C2E, 0xF5F5F7, 0xA1A1A6, 0x7C7C82, 0x33270F, 0xF2AF48, 0x48484A, 0x3A3A3C, 0x232325,
        0x8E8E93, 0x636366, 0xC7C7CC, 0x2B210E, 0xD9B77A, 0x93692C, 0x5C4520, 0x1A1204,
    },
    [THEME_MIDNIGHT] = {
        0x070A11, 0x182031, 0x56617B, 0xE4EAF5, 0x6FB8FF, 0x6FE3A0, 0xFF5C68, 0x151B28, 0x0E131D,
        0x232C3E, 0xF1F5FB, 0x9BA8BF, 0x727F98, 0x10263F, 0xF2AF48, 0x3C4960, 0x2F3A4F, 0x1B2232,
        0x8895AD, 0x5B6780, 0xC3CCDC, 0x2A220F, 0xD9B77A, 0x3B6189, 0x254465, 0x06121F,
    },
    [THEME_CARBON] = {
        0x040404, 0x1B1B1B, 0x626262, 0xEFEFEF, 0xFFFFFF, 0x75DF8F, 0xFF5A57, 0x171717, 0x0D0D0D,
        0x2B2B2B, 0xF6F6F6, 0xA9A9A9, 0x7B7B7B, 0x404040, 0xF2AF48, 0x4B4B4B, 0x383838, 0x212121,
        0x919191, 0x676767, 0xCBCBCB, 0x2B210E, 0xD9B77A, 0x808080, 0x555555, 0x101010,
    },
    [THEME_LIGHT] = {
        0xE8E6E1, 0xD3D1CB, 0x9D9B95, 0x1E1D1B, 0x9C4E00, 0x127A42, 0xD3302D, 0xFFFFFF, 0xF3F2EF,
        0xDCDAD5, 0x151517, 0x56565B, 0x6E6E74, 0xFCEBCF, 0xB86A00, 0xB4B2AC, 0xCFCDC7, 0xE5E3DE,
        0x606065, 0x8A8A8F, 0x3B3B40, 0xFAECCD, 0x6F4A00, 0xCB9B66, 0xE9C492, 0xFEFEFE,
    },
    [THEME_DARK_RAINBOW] = {
        0x0E121A, 0x252D3B, 0x627088, 0xE8EDF5, 0xFFC857, 0x6EE7A0, 0xFF5A67, 0x1F2633, 0x151A24,
        0x323C4E, 0xF5F8FC, 0xADB8CA, 0x7C879C, 0x3A2E12, 0xF2AA3C, 0x4C586E, 0x414C61, 0x232B38,
        0x939FB4, 0x6A768C, 0xCBD3E0, 0x2E2412, 0xDDBB80, 0x95763C, 0x5F4C27, 0x1B1303,
    },
    [THEME_RAINBOW] = {
        0x0D0920, 0x241D4A, 0x685F96, 0xEEEAFF, 0xFFD23F, 0x5CEB8B, 0xFF4D5E, 0x1D1740, 0x140F30,
        0x30285E, 0xFCFAFF, 0xBFB6E6, 0x837AB0, 0x3D3010, 0xF7A733, 0x4C4286, 0x41377A, 0x221B46,
        0x9C93C8, 0x70689E, 0xD8D2F2, 0x302312, 0xE5C083, 0x8F762F, 0x5E4E24, 0x1C1402,
    },
    [THEME_WARM] = {
        0x120C0A, 0x2E211B, 0x7A6355, 0xF6E7D8, 0xFF9F5C, 0x93D977, 0xFF4A5C, 0x2A1E18, 0x1C1310,
        0x3F2E25, 0xFFF5EA, 0xCFB6A3, 0x94806F, 0x40210F, 0xF4BE3F, 0x5A4438, 0x4F3B30, 0x30231D,
        0xA99282, 0x7D675A, 0xE2CFC0, 0x33270D, 0xE3C27A, 0x935C38, 0x613E28, 0x1F0E03,
    },
};

/* The hues by position (theme_ink, theme_edge): cyan, pink, lime, violet, blue, orange, or their warm kin; A-D
   take the first four, away from the accent, clip red and in-tune green. A theme without a row has none (0). */
#define HUES 6
SDRAM_TABLE static const uint32_t inks[THEME_COUNT][HUES] = {
    [THEME_DARK_RAINBOW] = { 0x52D4E6, 0xF394CC, 0xBCD45C, 0xB8A2FA, 0x82B1FA, 0xF9A06C },
    [THEME_RAINBOW]      = { 0x3BE0F0, 0xFF82CC, 0xC4E648, 0xBC9CFF, 0x72A9FF, 0xFF955E },
};
SDRAM_TABLE static const uint32_t edges[THEME_COUNT][HUES] = {
    [THEME_RAINBOW] = { 0x2F90AA, 0xA55794, 0x819345, 0x7C67B3, 0x506FB3, 0xA56352 },
    [THEME_WARM]    = { 0xC8743E, 0xA98730, 0xC4607A, 0xA46CA0, 0xBC5848, 0xAC825A },
};

static uint8_t theme_id;
const uint32_t *theme_now = themes[THEME_DARK];

/* the blocks' colours on a light ground: oklch(0.50 0.14 h) / oklch(0.925 0.045 h), the hues below */
SDRAM_TABLE static const uint32_t light_bright[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x057176, [MENU_FX] = 0x8E4089, [MENU_WAH] = 0xA23950, [MENU_DRV] = 0xA43B38,
    [MENU_AMP] = 0x925004, [MENU_CAB] = 0x756208, [MENU_IR] = 0x756208, [MENU_EQ] = 0x1F7729,
    [MENU_MOD] = 0x704CA6, [MENU_DLY] = 0x0967A7, [MENU_RVB] = 0x0C7365, [MENU_CLONE] = 0xA24019,
    [MENU_LOOP] = 0x4C59B2, [MENU_SND] = 0x4C59B2, [MENU_RTN] = 0x4C59B2, [MENU_VOL] = 0x626A03,
};
SDRAM_TABLE static const uint32_t light_dim[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0xC4F0F2, [MENU_FX] = 0xF8DCF5, [MENU_WAH] = 0xFEDDE0, [MENU_DRV] = 0xFEDDDA,
    [MENU_AMP] = 0xFEE0C9, [MENU_CAB] = 0xEFE7C5, [MENU_IR] = 0xEFE7C5, [MENU_EQ] = 0xD5EFD4,
    [MENU_MOD] = 0xEAE1FE, [MENU_DLY] = 0xD3E9FE, [MENU_RVB] = 0xC7F1E7, [MENU_CLONE] = 0xFDDFD4,
    [MENU_LOOP] = 0xDFE5FD, [MENU_SND] = 0xDFE5FD, [MENU_RTN] = 0xDFE5FD, [MENU_VOL] = 0xE5EAC9,
};

/* oklch(0.78 0.13 h) / oklch(0.24 0.045 h) of the design, converted to sRGB: the dark themes' */
SDRAM_TABLE static const uint32_t menu_bright[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x17D0D8, [MENU_FX] = 0xE698DF,  [MENU_WAH] = 0xFE93A4,  [MENU_DRV] = 0xFF958D,
    [MENU_AMP] = 0xF4A25C, [MENU_CAB] = 0xD1B64A, [MENU_IR] = 0xD1B64A,   [MENU_EQ] = 0x80CD82,
    [MENU_MOD] = 0xC4A4FE, [MENU_DLY] = 0x73BDFF, [MENU_RVB] = 0x36D2BA,  [MENU_CLONE] = 0xFD9976,
    [MENU_LOOP] = 0x9FB0FF, [MENU_SND] = 0x9FB0FF, [MENU_RTN] = 0x9FB0FF, [MENU_VOL] = 0xB5C159,
};
SDRAM_TABLE static const uint32_t menu_dark[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x002528, [MENU_FX] = 0x2B1729,  [MENU_WAH] = 0x31151A,  [MENU_DRV] = 0x321614,
    [MENU_AMP] = 0x2F1A07, [MENU_CAB] = 0x261F03, [MENU_IR] = 0x261F03,   [MENU_EQ] = 0x102511,
    [MENU_MOD] = 0x231A31, [MENU_DLY] = 0x0D2034, [MENU_RVB] = 0x002620,  [MENU_CLONE] = 0x31170E,
    [MENU_LOOP] = 0x191D34, [MENU_SND] = 0x191D34, [MENU_RTN] = 0x191D34, [MENU_VOL] = 0x1F2206,
};

/* Dark Rainbow keeps the bright colours, on dims lifted off its slate; Rainbow has stronger ones of its own */
SDRAM_TABLE static const uint32_t slate_dim[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x003336, [MENU_FX] = 0x3A2138,  [MENU_WAH] = 0x421F25,  [MENU_DRV] = 0x431F1D,
    [MENU_AMP] = 0x3F240C, [MENU_CAB] = 0x342B04, [MENU_IR] = 0x342B04,   [MENU_EQ] = 0x183219,
    [MENU_MOD] = 0x302543, [MENU_DLY] = 0x122D45, [MENU_RVB] = 0x00342C,  [MENU_CLONE] = 0x422115,
    [MENU_LOOP] = 0x232947, [MENU_SND] = 0x232947, [MENU_RTN] = 0x232947, [MENU_VOL] = 0x2B2E0A,
};
SDRAM_TABLE static const uint32_t rainbow_bright[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x00D9E2, [MENU_FX] = 0xF29AEA,  [MENU_WAH] = 0xFF94A8,  [MENU_DRV] = 0xFF968E,
    [MENU_AMP] = 0xFFA554, [MENU_CAB] = 0xDBBC3C, [MENU_IR] = 0xDBBC3C,   [MENU_EQ] = 0x7ED681,
    [MENU_MOD] = 0xCCA7FF, [MENU_DLY] = 0x68C5FF, [MENU_RVB] = 0x04DBC1,  [MENU_CLONE] = 0xFF9B74,
    [MENU_LOOP] = 0xA1B5FF, [MENU_SND] = 0xA1B5FF, [MENU_RTN] = 0xA1B5FF, [MENU_VOL] = 0xBBC84F,
};
SDRAM_TABLE static const uint32_t rainbow_dim[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x003C41, [MENU_FX] = 0x471E44,  [MENU_WAH] = 0x521A26,  [MENU_DRV] = 0x531B19,
    [MENU_AMP] = 0x4E2300, [MENU_CAB] = 0x3E2F00, [MENU_IR] = 0x3E2F00,   [MENU_EQ] = 0x0C3B11,
    [MENU_MOD] = 0x372454, [MENU_DLY] = 0x003258, [MENU_RVB] = 0x003D32,  [MENU_CLONE] = 0x521D09,
    [MENU_LOOP] = 0x242B5B, [MENU_SND] = 0x242B5B, [MENU_RTN] = 0x242B5B, [MENU_VOL] = 0x303400,
};

static const uint32_t *bright_of(int theme)
{
    return theme == THEME_LIGHT ? light_bright : theme == THEME_RAINBOW ? rainbow_bright : menu_bright;
}

static const uint32_t *dim_of(int theme)
{
    return theme == THEME_LIGHT ? light_dim : theme == THEME_DARK_RAINBOW ? slate_dim
           : theme == THEME_RAINBOW || theme == THEME_WARM ? rainbow_dim : menu_dark;    /* warm: brown hides menu_dark */
}

_Static_assert(WV_THEME_ROLES == TR_COUNT && WV_THEME_MENUS == LIB_MAX_MENUS && WV_THEME_HUES == HUES &&
               WV_THEME_BASES == THEME_COUNT, "fw/wv_theme.h's record holds this palette");

/* The colours in use and the ones before (theme_recolour). A custom theme is expanded into one of two tables, so
   the one before stays whole. */
struct look {
    const uint32_t *roles, *bright, *dim, *ink, *edge;
};
static struct look look, was;
static uint32_t custom[2][WV_THEME_COLOURS];
static uint8_t custom_at, asked;
static uint32_t stamp;
static uint8_t preview[WV_THEME_RECORD], previewing, changed;
static uint32_t preview_until;

/* theme_recolour goes by value: two roles of one value could not be told apart, so the later one moves a step of
   blue */
static SDRAM_FUNC void expand(uint32_t *to, const uint8_t *rec)
{
    for (int i = 0; i < WV_THEME_COLOURS; i++) {
        to[i] = wv_theme_colour(rec, i);
        for (int j = 0; i < WV_THEME_ROLES && j < i; j++)
            if (to[j] == to[i]) {
                to[i] = (to[i] & 0xFFFF00) | ((to[i] + 1) & 0xFF);
                j = -1;                             /* against every one again */
            }
    }
}

static SDRAM_FUNC void builtin(int t)
{
    theme_id = (uint8_t)t;
    look = (struct look){ themes[t], bright_of(t), dim_of(t), inks[t], edges[t] };
}

static SDRAM_FUNC void show(const uint8_t *rec)
{
    custom_at ^= 1;
    uint32_t *c = custom[custom_at];
    expand(c, rec);
    theme_id = rec[1];                              /* what goes by the built-in follows the base */
    const uint32_t *bright = c + WV_THEME_ROLES, *dim = bright + WV_THEME_MENUS, *ink = dim + WV_THEME_MENUS;
    look = (struct look){ c, bright, dim, ink, ink + WV_THEME_HUES };
}

SDRAM_FUNC void theme_set(int theme)
{
    was = look;
    if (!was.roles) {
        builtin(THEME_DARK);
        was = look;
    }
    if (previewing && theme != asked)
        previewing = 0;                             /* the setting was changed: the preview is over */
    asked = (uint8_t)theme;
    changed = 0;
    stamp++;
    const uint8_t *rec = previewing ? preview
                         : theme >= WV_THEME_FIRST ? wv_theme_get(theme - WV_THEME_FIRST) : 0;
    if (rec)
        show(rec);
    else
        builtin(theme >= 0 && theme < THEME_COUNT ? theme : THEME_DARK);
    theme_now = look.roles;
}

int theme_current(void)
{
    return theme_id;
}

uint32_t theme_stamp(void)
{
    return stamp;
}

SDRAM_FUNC int theme_preview(const uint8_t *rec, unsigned len)
{
    if (!len) {
        changed |= previewing;
        previewing = 0;
        return 0;
    }
    if (!wv_theme_ok(rec, len))
        return -1;
    preview_until = time_ms() + THEME_PREVIEW_MS;
    if (previewing && memcmp(preview, rec, len) == 0)
        return 0;                                   /* sent again to keep it: nothing to redraw */
    memcpy(preview, rec, len);
    previewing = changed = 1;
    return 0;
}

void theme_reload(void)
{
    changed = 1;
}

SDRAM_FUNC int theme_changed(int setting)
{
    if (previewing && (int32_t)(time_ms() - preview_until) >= 0) {
        previewing = 0;
        changed = 1;
    }
    return changed || setting != asked;
}

uint32_t theme_menu_color(int menu)
{
    return menu >= 0 && menu < LIB_MAX_MENUS ? (look.bright ? look.bright : menu_bright)[menu] : C_TEXT;
}

uint32_t theme_menu_dim(int menu)
{
    return menu >= 0 && menu < LIB_MAX_MENUS ? (look.dim ? look.dim : menu_dark)[menu] : C_LINE;
}

uint32_t theme_led_colour(int led)
{
    /* enum led_colour: red, green, yellow, blue, magenta, cyan, white */
    static const uint32_t fixed[8] = { 0, 0, 0, 0, 0x5B8DEF, 0xD86BE0, 0x4FD1D9, 0 };
    static const uint8_t role[8] = { TR_OFF, TR_CLIP, TR_TUNED, TR_WARN, 0, 0, 0, TR_TEXT };
    if (led <= 0 || led >= 8)
        return C_OFF;
    return fixed[led] ? fixed[led] : theme_rgb(role[led]);
}

SDRAM_FUNC uint32_t theme_ink(int pos, uint32_t def)
{
    return pos >= 0 && look.ink && look.ink[0] ? look.ink[pos % HUES] : def;
}

SDRAM_FUNC uint32_t theme_edge(int pos, uint32_t def)
{
    return pos >= 0 && look.edge && look.edge[0] ? look.edge[pos % HUES] : def;
}

SDRAM_FUNC uint32_t theme_lit_ring(uint32_t col)
{
    return look.edge && look.edge[0] ? col : 0;
}

SDRAM_FUNC void theme_outline(lv_obj_t *o, uint32_t col)
{
    if (!look.edge || !look.edge[0])
        return;
    lv_opa_t opa = col ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (lv_obj_get_style_outline_width(o, 0) != 2) {
        lv_obj_set_style_outline_width(o, 2, 0);
        lv_obj_set_style_outline_pad(o, -2, 0);        /* inside the card: nothing moves */
    }
    if (lv_obj_get_style_outline_opa(o, 0) != opa)
        lv_obj_set_style_outline_opa(o, opa, 0);
    if (col && lv_color_to_u32(lv_obj_get_style_outline_color(o, 0)) != lv_color_to_u32(rgb(col)))
        lv_obj_set_style_outline_color(o, rgb(col), 0);
}

/* colour c of the theme before as the theme of now has it (a role's, a block's), or c itself */
static uint32_t recoloured(uint32_t c)
{
    for (int r = 0; r < TR_COUNT; r++)
        if (was.roles[r] == c)
            return look.roles[r];
    for (int m = 0; m < LIB_MAX_MENUS; m++) {
        if (was.bright[m] && was.bright[m] == c)
            return look.bright[m];
        if (was.dim[m] && was.dim[m] == c)
            return look.dim[m];
    }
    return c;
}

SDRAM_FUNC void theme_recolour(lv_obj_t *obj)    /* main loop: SDRAM (the ITCM is the audio path's) */
{
    static const lv_style_prop_t props[] = {
        LV_STYLE_BG_COLOR, LV_STYLE_BG_GRAD_COLOR, LV_STYLE_BORDER_COLOR, LV_STYLE_OUTLINE_COLOR,
        LV_STYLE_SHADOW_COLOR, LV_STYLE_TEXT_COLOR, LV_STYLE_LINE_COLOR, LV_STYLE_ARC_COLOR,
        LV_STYLE_IMAGE_RECOLOR, LV_STYLE_BG_IMAGE_RECOLOR,
    };
    if (!was.roles || was.roles == look.roles)
        return;
    for (uint32_t i = 0; i < obj->style_cnt; i++) {
        if (!obj->styles[i].is_local)
            continue;
        lv_style_selector_t sel = obj->styles[i].selector;
        for (unsigned p = 0; p < sizeof props / sizeof props[0]; p++) {
            lv_style_value_t v;
            if (lv_obj_get_local_style_prop(obj, props[p], &v, sel) != LV_STYLE_RES_FOUND)
                continue;
            uint32_t old = lv_color_to_u32(v.color) & 0xFFFFFF, now = recoloured(old);
            if (now != old) {
                v.color = rgb(now);
                lv_obj_set_local_style_prop(obj, props[p], v, sel);
            }
        }
    }
    uint32_t n = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < n; i++)
        theme_recolour(lv_obj_get_child(obj, (int32_t)i));
}

lv_obj_t *theme_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o, rgb(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

lv_obj_t *theme_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int letter_space)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, rgb(color), 0);
    lv_obj_set_style_text_letter_space(l, letter_space, 0);
    lv_label_set_text(l, "");
    return l;
}

void theme_one_line(lv_obj_t *label, int w)
{
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_size(label, w, lv_font_get_line_height(lv_obj_get_style_text_font(label, 0)));
}

lv_obj_t *theme_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, uint32_t color)
{
    lv_obj_t *o = lv_image_create(parent);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(o, rgb(color), 0);
    if (icon)
        lv_image_set_src(o, icon);
    return o;
}

void theme_set_icon(lv_obj_t *obj, const lv_image_dsc_t *icon, uint32_t color)
{
    if (lv_image_get_src(obj) != icon)
        lv_image_set_src(obj, icon);
    if (lv_color_to_u32(lv_obj_get_style_image_recolor(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_image_recolor(obj, rgb(color), 0);
}

void theme_set_text(lv_obj_t *label, const char *text)
{
    const char *cur = lv_label_get_text(label);
    if (!cur || strcmp(cur, text) != 0)
        lv_label_set_text(label, text);
}

void theme_set_color(lv_obj_t *obj, uint32_t color)
{
    if (lv_color_to_u32(lv_obj_get_style_text_color(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_text_color(obj, rgb(color), 0);
}

void theme_set_bg(lv_obj_t *obj, uint32_t color)
{
    if (lv_color_to_u32(lv_obj_get_style_bg_color(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_bg_color(obj, rgb(color), 0);
}

void theme_set_border(lv_obj_t *obj, uint32_t color)
{
    if (lv_color_to_u32(lv_obj_get_style_border_color(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_border_color(obj, rgb(color), 0);
}
