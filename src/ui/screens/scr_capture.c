/*
 * Settings > Tone Capture: the wizard that measures a rig and stores what it measured.
 *
 * Cabinet / IR (F1): connect the cabinet, set the RETURN level, measure the sweep and save the impulse response in
 * a User IR slot. Stomp / Amp (F2): the internal drive or amp model is the source, the preset gets a SEND block in
 * front of it so the real pedal (or amp's FX loop) hears exactly what the model hears, and the difference between
 * the model's output and the FX return becomes the capture's correction, stored in the tone capture bank.
 * Guitar / Acoustic (F3): two takes at the pedal's input - the target instrument, then the player's own, the same
 * phrase both times - and the correction between the two spectra, stored in the bank and applied at the head of the
 * chain. The engine guides both takes (ten seconds each, dsp/eqmatch.h's stability gate) and pauses between them
 * (CAP_WAIT) so the player can swap the instrument.
 *
 * Pages: Mode, Source (Stomp / Amp), Monitor (the A/B of the model against the return), Wiring (Cabinet / Amp), Level,
 * Capture (the two takes for the Guitar), Result, Save, Apply and Calibrate (the loopback, every mode). The name page
 * is the same on-screen keyboard and encoder controls as the preset name screen.
 *
 * The wizard's chain is model/tonecap.h's: it walks on the preset while the wizard is open and is given back by
 * rig_load when the wizard is left without applying anything. The Guitar mode builds no chain: its takes are the
 * input and applying one inserts the capture at the chain's head. Controls: MENU press = the amber button, MENU turns
 * = the source model / the slot, SAVE = save, A = edit the name, EXIT or GLOBAL = back (a running take is
 * cancelled first). Touch: the cards, the list rows, the buttons, the slot and the name.
 */
#include "dsp/eqmatch.h"
#include "dsp/fmath.h"
#include "engine/audio_engine.h"
#include "engine/capture.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "model/rig.h"
#include "model/tonecap.h"
#include "platform/audio.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

/* the magnitude of a tap and round-to-nearest (the firmware has no C library; latency.c's fabs_, capture.c's lrint_f) */
static inline float fabs_f(float v) { return v < 0.0f ? -v : v; }

static inline long lrint_f(float x)
{
#if defined(__arm__)
    return (long)__builtin_rintf(x);        /* VRINTX + VCVT: to nearest, the FPSCR's default */
#else
    return lrintf(x);
#endif
}

#define BODY_Y       (UI_TOPBAR_H + 2)
#define TEXT_X       UI_GUTTER
#define TEXT_W       (UI_W - 2 * UI_GUTTER)
#define BUTTON_Y     222
#define BUTTON_H     38
#define BUTTON_W     224
#define PRIMARY_X    (UI_W - UI_GUTTER - BUTTON_W)
#define CARD_W       225
#define CARD_H       78
#define METER_H      22
#define GRAPH_Y      68
#define GRAPH_W      TEXT_W
#define GRAPH_H      96
#define GRAPH_POINTS 113
#define NAME_BUF         (TCAP_NAME_LEN + 1)    /* a name and its NUL: 16 for an IR, 17 for a capture */

/* the save page: the two formats (1024 in a User IR slot, 2048 in a Clone slot), the slot, the name, the hint */
#define SAVE_FMT_Y   BODY_Y
#define SAVE_FMT_H   34
#define SAVE_FMT_W   ((TEXT_W - UI_GAP) / 2)
#define SAVE_SLOT_Y  (SAVE_FMT_Y + SAVE_FMT_H + 4)
#define SAVE_SLOT_H  38
#define SAVE_NAME_Y  (SAVE_SLOT_Y + SAVE_SLOT_H + 4)
#define SAVE_NAME_H  42
#define SAVE_HINT_Y  (SAVE_NAME_Y + SAVE_NAME_H + 2)

#define FIELD_Y      BODY_Y
#define FIELD_H      36
#define FIELD_PAD    12
#define CARET_H      20
#define KEY_GAP      4
#define KEYS_X       UI_GUTTER
#define KEYS_Y       (FIELD_Y + FIELD_H + KEY_GAP)
#define KEY_H        32
#define PITCH_Y      (KEY_H + KEY_GAP)
#define KEY_W        ((UI_W - 2 * UI_GUTTER - 9 * KEY_GAP) / 10)
#define PITCH_X      (KEY_W + KEY_GAP)

#define SRC_Y        (BODY_Y + 26)
#define SRC_ROW_H    36
#define SRC_ROWS     3

enum page { P_MODE, P_SOURCE, P_MONITOR, P_WIRING, P_LEVEL, P_CAPTURE, P_RESULT, P_SAVE, P_APPLY, P_CAL, P_WARN,
            P_NAME };
enum { K_CHARS = 40, K_SHIFT = K_CHARS, K_SPACE, K_BACK, K_OK, K_COUNT };

static const char *const letters[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.'/" };
static const struct { int key, units; } bottom[] = { { K_SHIFT, 2 }, { K_SPACE, 4 }, { K_BACK, 2 }, { K_OK, 2 } };

static struct {
    lv_obj_t *title, *hint, *warning_box, *warning;
    lv_obj_t *cards[4], *card_title[4], *card_sub[4];
    lv_obj_t *primary, *primary_text, *secondary, *secondary_text;
    lv_obj_t *meter, *meter_fill, *meter_text, *meter2, *meter2_fill, *meter2_text;
    lv_obj_t *progress, *progress_fill, *progress_text;
    lv_obj_t *graph, *graph_line, *graph_stats;
    lv_point_precise_t graph_points[GRAPH_POINTS];
    lv_obj_t *slot_box, *slot_text, *slot_sub, *name_box, *name_text, *name_sub, *save_hint;
    lv_obj_t *fmt_box[2], *fmt_text[2];       /* the save page's formats: 1024 in a User IR slot, 2048 in a Clone */
    struct list_col src_list;
    lv_obj_t *mon_box, *mon_text, *mon_sub, *apply_box, *apply_text, *apply_sub;
    lv_obj_t *field, *field_text, *caret, *count;
    lv_obj_t *keys[K_COUNT], *labels[K_COUNT];
    float ir[CAP_IR2K_TAPS];                 /* the CAB result: its 1024 or 2048 taps */
    float curve[GRAPH_POINTS];               /* the EQ result: the correction |H(f)| in dB, 30 Hz-18 kHz */
    struct tcap_header hdr;                  /* the capture saved on the save page, for the apply page */
    char name[NAME_BUF];
    char src_name[24];
    enum page page;
    int mode;                                /* enum capture_mode: CAB, STOMP, AMP or GUIT */
    int src_menu, src_index, src_slot;        /* the source model: its menu, its index, its slot in the wizard's chain */
    uint32_t src_id;                          /* its library id, for the capture's header */
    int src_sel, src_top;
    int slot, selected, lower;
    int clone_slot;                          /* the Clone slot a 2048-tap IR would take */
    int ir2k;                                /* the save page's format: 0 = 1024 (User IR), 1 = 2048 (Clone) */
    int tcap_slot, tcap_saved;
    int chain_built, monitor, was_dirty;
    int calibrating, error, confirm, graph_ready;
    int del;                                 /* the save page's Delete, asked once: the second press deletes */
    float return_peak, source_peak, input_peak;  /* the meters: RETURN, the source model's output and the guitar's
                                                   input (the Guitar mode's take and its level page) */
    uint8_t seen_phase, seen_progress;
    float seen_peak, seen_in;
} s SDRAM_BSS;

/* The mode the wizard was last used in (CAP_CAB until one is picked): the Mode page opens on it, and the settings
   screen's TONE CAPTURE row shows it (capture_screen_mode, ui_internal.h). */
static int last_mode = CAP_CAB;

int capture_screen_mode(void)
{
    return last_mode;
}

/* the EQ modes' chain: the SEND in front of the source, the real pedal after it */
static int is_eq(void)
{
    return s.mode == CAP_STOMP || s.mode == CAP_AMP;
}

/* the Guitar / Acoustic mode: two sequential takes at the input, no source model and no SEND */
static int is_guit(void)
{
    return s.mode == CAP_GUIT;
}

/* the modes that store a tone capture in the bank (Stomp, Amp, Guitar): the 512-tap correction, its 50 slots and
   the Clone item; the Cabinet keeps its IR in a User IR slot instead */
static int is_tcap(void)
{
    return is_eq() || is_guit();
}

/* how long the name may be: the User IR slot's 16 characters, or the capture header's 17 */
static int name_max(void)
{
    return is_tcap() ? TCAP_NAME_LEN : IR_NAME_LEN;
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

static void set_page(struct ui_ctx *ui, enum page page)
{
    if (page != P_MONITOR && page != P_RESULT) {   /* the A/B belongs to the pages that offer it */
        engine_monitor(0);
        s.monitor = 0;
    }
    s.page = page;
    if (page != P_SAVE) {
        s.confirm = 0;
        s.del = 0;
    }
    ui->rev++;
}

static char key_char(int k)
{
    char c = letters[k / 10][k % 10];
    return s.lower && c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}

static void type_key(int k)
{
    size_t len = strlen(s.name);
    if (k < K_CHARS || k == K_SPACE) {
        if ((int)len < name_max() && !(k == K_SPACE && len == 0)) {
            s.name[len] = k == K_SPACE ? ' ' : key_char(k);
            s.name[len + 1] = 0;
        }
    } else if (k == K_BACK) {
        if (len)
            s.name[len - 1] = 0;
    } else if (k == K_SHIFT) {
        s.lower = !s.lower;
    }
    s.confirm = 0;
}

static void name_press(struct ui_ctx *ui, int k)
{
    if (k == K_OK) {
        set_page(ui, P_SAVE);
        return;
    }
    type_key(k);
    ui->rev++;
}

static void decimal(char *out, unsigned size, float v)
{
    int neg = v < 0, n = (int)((neg ? -v : v) * 10.0f + 0.5f);
    lv_snprintf(out, size, "%s%d.%d", neg ? "-" : "", n / 10, n % 10);
}

/* ---------------------------------------------------------------- the wizard's chain and source */

static int src_count(const struct ui_ctx *ui)
{
    return catalog_count(&ui->rig->cat, s.src_menu);
}

static int src_item(const struct ui_ctx *ui, int index, struct catalog_item *item)
{
    return catalog_item(&ui->rig->cat, s.src_menu, index, item);
}

/* Choose the model: the wizard's chain is built the first time, the source block replaced after (the SEND and the
   source's place stay). 0 = the chain is the wizard's, -1 = no room or no such item. */
static int use_source(struct ui_ctx *ui, int index)
{
    struct catalog_item item;
    if (index < 0 || index >= src_count(ui) || src_item(ui, index, &item) != 0)
        return -1;
    if (!s.chain_built) {
        int slot = tonecap_build_source(ui->rig, s.src_menu, index);
        if (slot < 0)
            return -1;
        s.chain_built = 1;
        s.src_slot = slot;
    } else if (rig_replace(ui->rig, s.src_slot, s.src_menu, index) != 0) {
        return -1;
    }
    int send, source;
    if (tonecap_chain(ui->rig, s.src_slot, &send, &source) != 0)
        return -1;                          /* never measure through a chain that is not the wizard's */
    s.src_index = index;
    s.src_id = item.id;
    lv_snprintf(s.src_name, sizeof s.src_name, "%s", item.name);
    return 0;
}

/* Give the preset back (the wizard's blocks are not the user's) and forget the chain. */
static void drop_chain(struct ui_ctx *ui)
{
    if (s.chain_built) {
        rig_load(ui->rig, ui->rig->index);
        s.chain_built = 0;
        s.src_slot = -1;
    }
}

/* Into the Stomp / Amp flow: the default (or last) source model, the wizard's chain and the source list. Into the
   Guitar flow: the level page directly (its takes are the input; nothing on the preset changes). */
static void enter_flow(struct ui_ctx *ui, int mode)
{
    s.mode = mode;
    last_mode = mode;
    s.error = 0;
    if (is_eq() && s.was_dirty) {            /* leaving the wizard reloads the preset: the edits go with it */
        set_page(ui, P_WARN);
        return;
    }
    drop_chain(ui);                          /* a chain from a flow that was left goes first */
    if (mode == CAP_CAB) {
        set_page(ui, P_WIRING);
        return;
    }
    if (mode == CAP_GUIT) {
        /* a finished take from another mode is not this page's: drop it, as the Calibrate page does, so the level
           page's meter is the live input and not that session's last peak */
        capture_cancel();
        set_page(ui, P_LEVEL);               /* plug the target in, set its level, then the two takes */
        return;
    }
    s.src_menu = mode == CAP_STOMP ? MENU_DRV : MENU_AMP;
    int n = src_count(ui);
    if (n <= 0) {
        ui_toast(T(MSG_CAPTURE_SCR_NO_LIBRARY));
        return;
    }
    if (s.src_index < 0 || s.src_index >= n)
        s.src_index = 0;
    s.src_sel = s.src_index;
    s.src_top = 0;
    if (use_source(ui, s.src_index) != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_NO_ROOM));
        return;                             /* stays on Mode: nothing was measured through a wrong chain */
    }
    set_page(ui, P_SOURCE);
}

/* ---------------------------------------------------------------- the takes */

static void start_take(struct ui_ctx *ui, int calibration)
{
    if (!calibration && is_eq() && s.src_slot < 0) {
        ui_toast(T(MSG_CAPTURE_SCR_NO_ROOM));   /* the chain is not there: nothing to measure against */
        return;
    }
    capture_cancel();                       /* a READY result releases its looper scratch before the next take */
    s.return_peak = s.source_peak = s.input_peak = 0;
    s.error = 0;
    s.confirm = 0;
    s.calibrating = calibration;
    int err = calibration ? capture_calibrate()
              : s.mode == CAP_CAB ? capture_begin(CAP_CAB, -1)
              : is_guit() ? capture_begin(CAP_GUIT, -1)
                          : capture_begin(s.mode, s.src_slot);
    if (err) {
        s.calibrating = 0;
        s.error = 1;                        /* the looper holds the shared scratch: the one refusal a player meets */
        set_page(ui, calibration ? P_CAL : P_LEVEL);
        return;
    }
    s.seen_phase = CAP_IDLE;
    set_page(ui, calibration ? P_CAL : P_CAPTURE);
}

static int slot_occupied(char name[IR_FS_NAME_LEN + 1])
{
    return ir_fs_name(0, s.slot, name) == 0 && name[0];
}

/* the Clone slot a 2048-tap IR would take, and what it holds (a NAM capture, the original's, another IR2K) */
static int clone_occupied(char name[IR_FS_NAME_LEN + 1])
{
    return ir_fs_name(1, s.clone_slot, name) == 0 && name[0];
}

/* how many ticks a slot of the format in use has */
static int slot_count(void)
{
    return s.ir2k ? IR_CLONE_SLOTS : IR_USER_COUNT;
}

static int slot_index(void)
{
    return s.ir2k ? s.clone_slot : s.slot;
}

static void slot_set(int v)
{
    if (s.ir2k)
        s.clone_slot = v;
    else
        s.slot = v;
}

/* Save the ready take (Cabinet / IR): 1024 taps in a User IR slot, or 2048 in a Clone slot. A 2048 save takes one
   of the original's Clone slots, so the capture that slot held (a NAM model, the original's, another IR2K) is
   replaced: the hint says so and an occupied slot asks for a second press, as the Studio's NAM writes do. */
static void save_ir(struct ui_ctx *ui)
{
    size_t len = strlen(s.name);
    while (len && s.name[len - 1] == ' ')
        s.name[--len] = 0;
    if (!len) {
        ui_toast(T(MSG_CAPTURE_SCR_NAME_REQUIRED));
        return;
    }
    char old[IR_FS_NAME_LEN + 1];
    int occupied = s.ir2k ? clone_occupied(old) : slot_occupied(old);
    if (occupied && !s.confirm) {
        s.confirm = 1;
        ui->rev++;
        return;
    }
    int err = s.ir2k ? capture_ir2k_to_clone(s.clone_slot, s.name) : capture_ir_to_slot(s.slot, s.name);
    if (err != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_SAVE_FAILED));
        return;
    }
    rig_rebuild(ui->rig);                   /* the new IR joins the IR or Clone menu, as in editor/media_msgs.c */
    char text[64];
    lv_snprintf(text, sizeof text, T(s.ir2k ? MSG_CAPTURE_SCR_IR2K_SAVED : MSG_CAPTURE_SCR_SAVED), slot_index() + 1);
    ui_toast(text);
    s.confirm = 0;
    set_page(ui, P_RESULT);
}

/* the 160-byte header of the capture at the save page: what the take measured. The Guitar mode has no source model:
   the TCAP mode is 0 (tonecap_header_mode), source_id 0, source_on 0 (nothing internal was in the path) and the
   source name carries the instrument that was measured - the capture's own label, the only description of the target
   the record holds (fw/tcap_format.h). */
static void fill_header(struct ui_ctx *ui, struct tcap_header *h, float level)
{
    struct capture_info info;
    capture_get(&info);
    memset(h, 0, sizeof *h);
    memcpy(h->magic, TCAP_MAGIC, 4);
    h->version = TCAP_VERSION;
    h->mode = (uint8_t)tonecap_header_mode(s.mode);   /* 0, 1 or 2: save_tcap refused the -1 (the Cabinet) above */
    h->taps_log2 = TCAP_TAPS_LOG2;
    if (is_guit()) {
        for (unsigned i = 0; i < sizeof h->source_name && s.name[i]; i++)
            h->source_name[i] = s.name[i];
    } else {
        h->source_id = s.src_id;
        for (unsigned i = 0; i < sizeof h->source_name && s.src_name[i]; i++)
            h->source_name[i] = s.src_name[i];
        h->source_on = 1;
        /* the source's knobs, in knob order, as the preset holds them */
        for (int k = 0, n = rig_param_count(ui->rig, s.src_slot); k < n; k++) {
            struct rig_param p;
            if (rig_param(ui->rig, s.src_slot, k, &p) == 0 && p.def.idx >= 0 && p.def.idx < TCAP_SOURCE_KNOBS)
                h->source_knobs[p.def.idx] = p.value;
        }
    }
    memcpy(h->name, s.name, TCAP_NAME_LEN);
    h->level_db = level;
    h->max_boost_db = info.max_boost_db;
    h->max_cut_db = info.max_cut_db;
    h->sample_rate = AUDIO_RATE;
}

static void save_tcap(struct ui_ctx *ui)
{
    s.del = 0;                              /* the save is the other action: it drops a pending delete */
    size_t len = strlen(s.name);
    while (len && s.name[len - 1] == ' ')
        s.name[--len] = 0;
    if (!len) {
        ui_toast(T(MSG_CAPTURE_SCR_NAME_REQUIRED));
        return;
    }
    char old[TCAP_NAME_LEN + 1];
    int occupied = tcap_name(s.tcap_slot, old) == 0;
    if (occupied && !s.confirm) {
        s.confirm = 1;
        ui->rev++;
        return;
    }
    static int16_t taps[TCAP_TAPS] SDRAM_BSS;
    float level = 0;
    if (capture_result_fir(s.ir, TCAP_TAPS, &level) != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_SAVE_FAILED));
        return;
    }
    for (int i = 0; i < TCAP_TAPS; i++)
        taps[i] = (int16_t)lrint_f(s.ir[i] * 32768.0f);
    if (tonecap_header_mode(s.mode) < 0) {   /* never the Cabinet: that flow saves User IR slots, not records */
        ui_toast(T(MSG_CAPTURE_SCR_SAVE_FAILED));
        return;
    }
    fill_header(ui, &s.hdr, level);
    s.hdr.crc32 = tcap_crc(&s.hdr, taps);      /* tcap_put checks it again on its own copy */
    int flash = engine_flash_begin();       /* the audio plays on unless the chain reads the flash */
    int err = tcap_put(s.tcap_slot, &s.hdr, taps);
    engine_flash_end(flash);
    if (err != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_SAVE_FAILED));
        return;                             /* a take that did not fit, or the flash refused */
    }
    rig_rebuild(ui->rig);                   /* a preset playing this bank slot picks the record up */
    char text[64];
    lv_snprintf(text, sizeof text, T(MSG_CAPTURE_SCR_TCAP_SAVED), s.tcap_slot + 1);
    ui_toast(text);
    s.confirm = 0;
    s.tcap_saved = 1;
    set_page(ui, P_APPLY);
}

/* The save page's second button, a capture slot that holds one: Delete. The first press says what goes (the record;
   a preset that has a block of that slot keeps the block, which then passes the signal), the second deletes it and
   leaves the page on the slot, now empty - the take may still be saved there. Going back leaves the record. */
static void delete_tcap(struct ui_ctx *ui)
{
    if (tcap_get(s.tcap_slot, 0, 0) != 0) {
        s.del = 0;
        return;
    }
    if (!s.del) {
        s.del = 1;
        s.confirm = 0;                      /* one confirmation at a time */
        ui->rev++;
        return;
    }
    int flash = engine_flash_begin();       /* the audio plays on unless the chain reads the flash */
    int err = tcap_delete(s.tcap_slot);
    engine_flash_end(flash);
    if (err != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_DELETE_FAILED));
        s.del = 0;
        ui->rev++;
        return;
    }
    s.tcap_saved = 0;                       /* the record the Apply page would use is the one just deleted */
    rig_rebuild(ui->rig);                   /* a preset playing this bank slot passes the signal from there on */
    char text[64];
    lv_snprintf(text, sizeof text, T(MSG_CAPTURE_SCR_TCAP_DELETED), s.tcap_slot + 1);
    ui_toast(text);
    s.del = 0;
    ui->rev++;
}

/* Apply the saved capture to the preset the wizard walked on. Stomp / Amp: the SEND goes, the source keeps its
   place and its measured knobs, the capture follows it with Gain 100. Guitar: nothing of the preset moves, the
   capture goes in front of everything (the instrument enters it), with Gain 100 and the measured level. Either way
   the preset is the user's from then on (dirty): leaving the wizard no longer gives it back. */
static int apply_capture(struct ui_ctx *ui)
{
    if (!s.tcap_saved)
        return -1;
    int cap = is_guit() ? tonecap_apply_guit(ui->rig, s.tcap_slot, &s.hdr)
                        : tonecap_apply(ui->rig, s.src_slot, s.tcap_slot, &s.hdr);
    if (cap < 0)
        return -1;
    s.chain_built = 0;
    return 0;
}

static void apply_now(struct ui_ctx *ui)
{
    if (apply_capture(ui) != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_APPLY_FAILED));
        return;
    }
    ui_toast(T(MSG_CAPTURE_SCR_APPLIED));
    ui_back();
}

static void create_preset(struct ui_ctx *ui)
{
    int place = tonecap_free_preset(ui->rig);
    if (place < 0) {
        ui_toast(T(MSG_CAPTURE_SCR_NO_PLACE));
        return;
    }
    if (apply_capture(ui) != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_APPLY_FAILED));
        return;
    }
    rig_set_name(ui->rig, s.name);
    if (rig_save(ui->rig, place) != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_CREATE_FAILED));
        return;
    }
    char text[64], label[8];
    preset_label(place, label);
    lv_snprintf(text, sizeof text, T(MSG_CAPTURE_SCR_CREATED), label);
    ui_toast(text);
    ui_back();
}

static void save_calibration(struct ui_ctx *ui)
{
    if (capture_cal_save() != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_CAL_SAVE_FAILED));
        return;
    }
    capture_apply_calibration(1);
    capture_cancel();
    s.calibrating = 0;
    ui_toast(T(MSG_CAPTURE_SCR_CAL_SAVED));
    set_page(ui, P_MODE);
}

/* ---------------------------------------------------------------- the buttons */

static void primary(struct ui_ctx *ui)
{
    struct capture_info info;
    capture_get(&info);
    switch (s.page) {
    case P_MODE:    enter_flow(ui, s.mode); break;
    case P_SOURCE:
        if (use_source(ui, s.src_sel) != 0)
            ui_toast(T(MSG_CAPTURE_SCR_NO_ROOM));
        else
            set_page(ui, s.mode == CAP_AMP ? P_WIRING : P_MONITOR);
        break;
    case P_MONITOR: set_page(ui, P_LEVEL); break;
    case P_WIRING:  set_page(ui, is_eq() ? P_MONITOR : P_LEVEL); break;
    case P_WARN:    s.was_dirty = 0; enter_flow(ui, s.mode); break;
    case P_LEVEL:   start_take(ui, 0); break;
    case P_CAPTURE:
        if (info.phase == CAP_RUN) {
            if (is_eq() || is_guit()) {
                capture_stop();             /* the player decides when the take is over: gate it */
                ui->rev++;
            } else {
                capture_cancel();
                set_page(ui, P_LEVEL);
            }
        } else if (is_guit() && info.phase == CAP_WAIT) {
            capture_next();                 /* the player's own instrument, the same phrase */
            s.graph_ready = 0;
            ui->rev++;
        } else if (info.phase == CAP_ANALYZE) {
            capture_cancel();
            set_page(ui, P_LEVEL);
        } else {
            start_take(ui, 0);
        }
        break;
    case P_RESULT:  set_page(ui, P_SAVE); break;
    case P_SAVE:    is_tcap() ? save_tcap(ui) : save_ir(ui); break;
    case P_APPLY:   apply_now(ui); break;
    case P_CAL:
        if (s.calibrating && info.phase == CAP_READY)
            save_calibration(ui);               /* a cabinet take's result is not a calibration: see refresh() */
        else if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE) {
            capture_cancel();
            s.calibrating = 0;
            ui->rev++;
        } else {
            start_take(ui, 1);
        }
        break;
    default: break;
    }
}

static void ab_toggle(struct ui_ctx *ui)
{
    s.monitor = !s.monitor;
    engine_monitor(s.monitor);
    ui->rev++;
}

static void secondary(struct ui_ctx *ui)
{
    if (s.page == P_MODE || (s.page == P_WIRING && s.mode == CAP_CAB)) {
        capture_cancel();                       /* a finished take is not this page's: drop it rather than show it */
        s.calibrating = 0;
        s.return_peak = 0;                      /* the last level was another rig's: the loopback is not measured yet */
        set_page(ui, P_CAL);
    } else if (s.page == P_RESULT) {
        if (is_eq())
            ab_toggle(ui);                      /* the clone's curve against the real pedal, live */
        else
            start_take(ui, 0);
    } else if (s.page == P_WIRING) {
        set_page(ui, P_SOURCE);              /* the Amp's wiring: back to the model */
    } else if (s.page == P_SOURCE) {
        drop_chain(ui);
        set_page(ui, P_MODE);
    } else if (s.page == P_WARN) {
        set_page(ui, P_MODE);
    } else if (s.page == P_MONITOR) {
        ab_toggle(ui);
    } else if (s.page == P_APPLY) {
        create_preset(ui);
    } else if (s.page == P_SAVE && is_tcap()) {
        delete_tcap(ui);                    /* the capture slot's own action: Delete, asked once */
    } else if (s.page == P_CAL) {
        capture_cancel();
        s.calibrating = 0;
        set_page(ui, P_MODE);
    }
}

static void back(struct ui_ctx *ui)
{
    switch (s.page) {
    case P_NAME:    set_page(ui, P_SAVE); return;
    case P_SOURCE:  drop_chain(ui); set_page(ui, P_MODE); return;
    case P_MONITOR: set_page(ui, s.mode == CAP_AMP ? P_WIRING : P_SOURCE); return;
    case P_WIRING:  set_page(ui, s.mode == CAP_AMP ? P_SOURCE : P_MODE); return;
    case P_WARN:    set_page(ui, P_MODE); return;
    case P_LEVEL:   set_page(ui, is_eq() ? P_MONITOR : is_guit() ? P_MODE : P_WIRING); return;
    case P_CAPTURE: capture_cancel(); set_page(ui, P_LEVEL); return;
    case P_RESULT:  set_page(ui, P_LEVEL); return;
    case P_SAVE:    set_page(ui, P_RESULT); return;
    case P_APPLY:   set_page(ui, P_RESULT); return;
    case P_CAL:     capture_cancel(); s.calibrating = 0; set_page(ui, P_MODE); return;
    default:        ui_back(); return;       /* leave() cancels, gives the preset back and stops the monitor */
    }
}

/* ---------------------------------------------------------------- touch */

static void on_primary(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        primary(ui);
}

static void on_secondary(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        secondary(ui);
}

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    static const int modes[4] = { CAP_GUIT, CAP_STOMP, CAP_AMP, CAP_CAB };
    if (g->kind != GESTURE_TAP || g->tag > 3)
        return;
    s.mode = modes[g->tag];
    enter_flow(ui, s.mode);
}

static void on_src_touch(struct ui_ctx *ui, const struct gesture *g)
{
    int n = src_count(ui);
    int row = list_col_touch(&s.src_list, g, &s.src_top, n);
    if (row >= 0) {                          /* a tap picks the row under the finger */
        s.src_sel = row;
        ui->rev++;
    } else if (row == -2) {
        ui->rev++;
    }
}

static void on_slot(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (is_tcap())
        s.tcap_slot = (s.tcap_slot + 1) % TCAP_SLOTS;
    else
        slot_set((slot_index() + 1) % slot_count());
    s.confirm = 0;
    s.del = 0;
    ui->rev++;
}

/* the save page's format: 1024 taps in a User IR slot, 2048 in a Clone slot */
static void on_format(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (s.ir2k != g->tag) {
        s.ir2k = g->tag;
        s.graph_ready = 0;                  /* the Result page's title and plot are the other length's now */
        s.confirm = 0;
        ui->rev++;
    }
}

static void on_name(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        s.selected = K_OK;
        set_page(ui, P_NAME);
    }
}

static void on_key(struct ui_ctx *ui, const struct gesture *g)
{
    s.selected = g->tag;
    if (g->kind == GESTURE_TAP) {
        name_press(ui, g->tag);
    } else if (g->kind == GESTURE_LONG && g->tag == K_BACK) {
        s.name[0] = 0;
        s.confirm = 0;
        ui->rev++;
    }
}

/* ---------------------------------------------------------------- drawing */

static lv_obj_t *button(lv_obj_t *root, int x, gesture_handler fn, lv_obj_t **text)
{
    lv_obj_t *b = theme_box(root, x, BUTTON_Y, BUTTON_W, BUTTON_H, C_ACCENT);
    lv_obj_set_style_radius(b, R_CARD, 0);
    gesture_bind(b, fn, 0);
    *text = theme_label(b, &font_body_16, C_BG, 0);
    theme_one_line(*text, BUTTON_W - 20);
    lv_obj_set_style_text_align(*text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(*text);
    return b;
}

static lv_obj_t *key_box(lv_obj_t *root, int k, int x, int y, int w)
{
    int ok = k == K_OK;
    lv_obj_t *b = theme_box(root, x, y, w, KEY_H, ok ? C_ACCENT : k < K_CHARS ? C_RAISED : C_SURFACE);
    lv_obj_set_style_radius(b, R_TILE, 0);
    lv_obj_set_style_bg_color(b, rgb(ok ? C_PRIMARY : C_EDGE), LV_STATE_PRESSED);
    lv_obj_set_style_outline_color(b, rgb(C_PRIMARY), 0);
    lv_obj_set_style_outline_pad(b, 0, 0);
    s.labels[k] = theme_label(b, k < K_CHARS ? &font_value_20 : &font_body_16, ok ? C_BG : C_PRIMARY, 0);
    lv_obj_center(s.labels[k]);
    gesture_bind(b, on_key, k);
    return b;
}

/* a bar with a centred caption: the RETURN / SOURCE meters and the monitor and apply cards */
static void bar_box(lv_obj_t *root, lv_obj_t **box, lv_obj_t **fill, lv_obj_t **text, int y, int h)
{
    *box = theme_box(root, TEXT_X, y, TEXT_W, h, C_SURFACE);
    lv_obj_set_style_radius(*box, R_TILE, 0);
    *fill = theme_box(*box, 0, 0, 0, h, C_ACCENT);
    lv_obj_set_style_radius(*fill, R_TILE, 0);
    *text = theme_label(*box, &font_body_16, C_PRIMARY, 0);
    lv_obj_center(*text);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.title = theme_label(root, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.title, TEXT_X, BODY_Y);
    theme_one_line(s.title, TEXT_W);
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.hint, TEXT_X, BODY_Y + 26);
    lv_obj_set_size(s.hint, TEXT_W, 86);
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);

    for (int i = 0; i < 4; i++) {
        int x = UI_GUTTER + (i % 2) * (CARD_W + UI_GAP), y = BODY_Y + (i / 2) * (CARD_H + UI_GAP);
        s.cards[i] = theme_box(root, x, y, CARD_W, CARD_H, C_SURFACE);
        lv_obj_set_style_radius(s.cards[i], R_CARD, 0);
        gesture_bind(s.cards[i], on_card, i);   /* 0 Guitar, 1 Stomp, 2 Amp, 3 Cabinet / IR */
        s.card_title[i] = theme_label(s.cards[i], &font_body_16, C_PRIMARY, 0);
        lv_obj_set_pos(s.card_title[i], 10, 9);
        lv_obj_set_size(s.card_title[i], CARD_W - 20, 40);
        lv_label_set_long_mode(s.card_title[i], LV_LABEL_LONG_WRAP);
        s.card_sub[i] = theme_label(s.cards[i], &font_label_14, C_SECOND, 0);
        lv_obj_set_pos(s.card_sub[i], 10, CARD_H - 23);
        theme_one_line(s.card_sub[i], CARD_W - 20);
    }

    s.warning_box = theme_box(root, TEXT_X, 169, TEXT_W, 41, theme_rgb(TR_PROBLEM_BG));
    lv_obj_set_style_radius(s.warning_box, R_CARD, 0);
    s.warning = theme_label(s.warning_box, &font_label_14, theme_rgb(TR_PROBLEM), 0);
    lv_obj_set_pos(s.warning, 10, 4);
    lv_obj_set_size(s.warning, TEXT_W - 20, 33);
    lv_label_set_long_mode(s.warning, LV_LABEL_LONG_WRAP);

    bar_box(root, &s.meter, &s.meter_fill, &s.meter_text, 132, METER_H);
    bar_box(root, &s.meter2, &s.meter2_fill, &s.meter2_text, 158, METER_H);
    s.progress = theme_box(root, TEXT_X, 169, TEXT_W, 8, C_SURFACE);
    lv_obj_set_style_radius(s.progress, R_TILE, 0);
    s.progress_fill = theme_box(s.progress, 0, 0, 0, 8, C_ACCENT);
    lv_obj_set_style_radius(s.progress_fill, R_TILE, 0);
    s.progress_text = theme_label(root, &font_value_20, C_PRIMARY, 0);
    lv_obj_set_pos(s.progress_text, TEXT_X, 184);
    theme_one_line(s.progress_text, TEXT_W);

    s.graph = theme_box(root, TEXT_X, GRAPH_Y, GRAPH_W, GRAPH_H, C_SUNK);
    lv_obj_set_style_radius(s.graph, R_CARD, 0);
    s.graph_line = lv_line_create(s.graph);
    lv_obj_set_style_line_width(s.graph_line, 2, 0);
    lv_obj_set_style_line_color(s.graph_line, rgb(C_ACCENT), 0);
    lv_obj_set_style_line_rounded(s.graph_line, 1, 0);
    lv_line_set_points(s.graph_line, s.graph_points, GRAPH_POINTS);
    s.graph_stats = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.graph_stats, TEXT_X, 171);
    lv_obj_set_size(s.graph_stats, TEXT_W, 42);
    lv_label_set_long_mode(s.graph_stats, LV_LABEL_LONG_WRAP);

    list_col_create(&s.src_list, root, TEXT_X, SRC_Y, TEXT_W, SRC_ROW_H, SRC_ROWS, on_src_touch);

    s.mon_box = theme_box(root, TEXT_X, 156, TEXT_W, 48, C_SURFACE);
    lv_obj_set_style_radius(s.mon_box, R_CARD, 0);
    s.mon_text = theme_label(s.mon_box, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.mon_text, 10, 4);
    theme_one_line(s.mon_text, TEXT_W - 20);
    s.mon_sub = theme_label(s.mon_box, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.mon_sub, 10, 26);
    theme_one_line(s.mon_sub, TEXT_W - 20);

    s.apply_box = theme_box(root, TEXT_X, 150, TEXT_W, 52, C_SURFACE);
    lv_obj_set_style_radius(s.apply_box, R_CARD, 0);
    s.apply_text = theme_label(s.apply_box, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.apply_text, 10, 4);
    theme_one_line(s.apply_text, TEXT_W - 20);
    s.apply_sub = theme_label(s.apply_box, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.apply_sub, 10, 28);
    theme_one_line(s.apply_sub, TEXT_W - 20);

    for (int i = 0; i < 2; i++) {
        s.fmt_box[i] = theme_box(root, TEXT_X + i * (SAVE_FMT_W + UI_GAP), SAVE_FMT_Y, SAVE_FMT_W, SAVE_FMT_H, C_SURFACE);
        lv_obj_set_style_radius(s.fmt_box[i], R_CARD, 0);
        gesture_bind(s.fmt_box[i], on_format, i);   /* 0 = User IR (1024), 1 = Clone (2048) */
        s.fmt_text[i] = theme_label(s.fmt_box[i], &font_body_16, C_PRIMARY, 0);
        theme_one_line(s.fmt_text[i], SAVE_FMT_W - 16);
        lv_obj_center(s.fmt_text[i]);
    }

    s.slot_box = theme_box(root, TEXT_X, SAVE_SLOT_Y, TEXT_W, SAVE_SLOT_H, C_SURFACE);
    lv_obj_set_style_radius(s.slot_box, R_CARD, 0);
    gesture_bind(s.slot_box, on_slot, 0);
    s.slot_text = theme_label(s.slot_box, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.slot_text, 10, 1);
    s.slot_sub = theme_label(s.slot_box, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.slot_sub, 10, 19);
    theme_one_line(s.slot_sub, TEXT_W - 20);
    s.name_box = theme_box(root, TEXT_X, SAVE_NAME_Y, TEXT_W, SAVE_NAME_H, C_SURFACE);
    lv_obj_set_style_radius(s.name_box, R_CARD, 0);
    gesture_bind(s.name_box, on_name, 0);
    s.name_text = theme_label(s.name_box, &font_value_20, C_PRIMARY, 0);
    lv_obj_set_pos(s.name_text, 10, 0);
    theme_one_line(s.name_text, TEXT_W - 20);
    s.name_sub = theme_label(s.name_box, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.name_sub, 10, 24);
    theme_one_line(s.name_sub, TEXT_W - 20);
    s.save_hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.save_hint, TEXT_X, SAVE_HINT_Y);
    lv_obj_set_size(s.save_hint, TEXT_W, BUTTON_Y - SAVE_HINT_Y - 4);
    lv_label_set_long_mode(s.save_hint, LV_LABEL_LONG_WRAP);

    s.primary = button(root, PRIMARY_X, on_primary, &s.primary_text);
    lv_obj_set_style_border_width(s.primary, 2, 0);
    lv_obj_set_style_border_color(s.primary, rgb(C_PRIMARY), 0);
    s.secondary = button(root, UI_GUTTER, on_secondary, &s.secondary_text);
    theme_set_bg(s.secondary, C_SURFACE);
    theme_set_color(s.secondary_text, C_PRIMARY);

    s.field = theme_box(root, UI_GUTTER, FIELD_Y, TEXT_W, FIELD_H, C_SURFACE);
    lv_obj_set_style_radius(s.field, R_CARD, 0);
    s.field_text = theme_label(s.field, &font_value_20, C_PRIMARY, 0);
    theme_one_line(s.field_text, 1);
    lv_obj_align(s.field_text, LV_ALIGN_LEFT_MID, FIELD_PAD, 0);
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
    (void)ui;
    capture_cancel();
    engine_monitor(0);
    capture_apply_calibration(1);            /* no stored calibration: the engine proceeds uncorrected */
    s.page = P_MODE;
    s.mode = last_mode;                      /* the page opens on the mode last used */
    s.was_dirty = ui->rig->dirty;            /* the wizard builds on the preset: the flow says so if it has edits */
    s.slot = 0;
    char old[IR_FS_NAME_LEN + 1];
    while (s.slot < IR_USER_COUNT - 1 && slot_occupied(old))
        s.slot++;
    s.ir2k = 0;                              /* the save page opens on the User IR format */
    s.clone_slot = 0;
    while (s.clone_slot < IR_CLONE_SLOTS - 1 && clone_occupied(old))
        s.clone_slot++;                      /* the first Clone slot that holds nothing */
    s.tcap_slot = 0;
    while (s.tcap_slot < TCAP_SLOTS - 1 && tcap_get(s.tcap_slot, 0, 0) == 0)
        s.tcap_slot++;                       /* the first capture slot that holds nothing */
    s.tcap_saved = 0;
    s.chain_built = 0;
    s.src_slot = -1;
    s.src_menu = MENU_DRV;
    s.src_index = -1;
    s.src_sel = s.src_top = 0;
    s.monitor = 0;
    s.src_name[0] = 0;
    lv_snprintf(s.name, sizeof s.name, "CAPTURE");
    s.selected = K_OK;
    s.lower = 0;
    s.calibrating = s.error = s.confirm = s.graph_ready = 0;
    s.return_peak = s.source_peak = s.input_peak = 0;
    s.seen_phase = CAP_IDLE;
    s.seen_in = 0;
    s.seen_progress = 0;
    s.seen_peak = -1.0f;
}

static void leave(struct ui_ctx *ui)
{
    capture_cancel();
    engine_monitor(0);
    drop_chain(ui);                          /* the wizard's blocks were never the user's */
    s.page = P_MODE;
    s.calibrating = s.error = s.confirm = 0;
}

static void load_graph(void)
{
    int direct = -1;
    float peak = 0;
    int n = is_tcap() ? TCAP_TAPS : s.ir2k ? CAP_IR2K_TAPS : CAP_IR_TAPS;
    int ok;
    if (is_tcap()) {
        /* |H(f)| in dB over the page's columns: the curve minphase turned into the taps (the design's plot) */
        ok = capture_result_curve(s.curve, GRAPH_POINTS) == 0;
        if (ok) {
            for (int p = 0; p < GRAPH_POINTS; p++) {
                float db = s.curve[p];
                db = db > 24.0f ? 24.0f : db < -24.0f ? -24.0f : db;
                s.graph_points[p].x = p * (GRAPH_W - 4) / (GRAPH_POINTS - 1) + 2;
                s.graph_points[p].y = GRAPH_H / 2 - (int)(db * (float)(GRAPH_H / 2 - 5) / 24.0f + (db >= 0 ? 0.5f : -0.5f));
            }
            lv_line_set_points(s.graph_line, s.graph_points, GRAPH_POINTS);
            s.graph_ready = 1;
            return;
        }
    } else {
        ok = capture_result_ir(s.ir, n, &direct) == 0;      /* 1024, or 2048 for a Clone · 2048 save */
    }
    if (ok) {
        for (int i = 0; i < n; i++) {
            float a = fabs_f(s.ir[i]);
            if (a > peak)
                peak = a;
        }
    } else {
        memset(s.ir, 0, sizeof s.ir);
    }
    if (peak < 1e-6f)
        peak = 1.0f;
    for (int p = 0; p < GRAPH_POINTS; p++) {
        int from = p * n / GRAPH_POINTS;
        int to = (p + 1) * n / GRAPH_POINTS;
        float v = 0;
        for (int i = from; i < to; i++)
            if (fabs_f(s.ir[i]) > fabs_f(v))
                v = s.ir[i];
        s.graph_points[p].x = p * (GRAPH_W - 4) / (GRAPH_POINTS - 1) + 2;
        s.graph_points[p].y = GRAPH_H / 2 - (int)(v * (GRAPH_H / 2 - 5) / peak);
    }
    lv_line_set_points(s.graph_line, s.graph_points, GRAPH_POINTS);
    s.graph_ready = 1;
}

static void tick(struct ui_ctx *ui)
{
    struct capture_info info;                /* the poll runs in the main loop (app/app.c), before ui_tick */
    capture_get(&info);
    if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE || info.phase == CAP_READY || info.phase == CAP_FAIL ||
        info.phase == CAP_WAIT) {
        s.return_peak = info.ret_peak;
        s.source_peak = info.in_peak;
        s.input_peak = info.in_peak;         /* the Guitar take's own peak, since it began */
    }
    /* the Guitar level page comes before any take: with no session its meter follows the live input the top bar
       reads (engine_stats, every 50 ms), so the player can set the instrument's level first */
    if (is_guit() && s.page == P_LEVEL && info.phase == CAP_IDLE) {
        s.input_peak = ui->stats.in_peak;
        float moved = s.input_peak - s.seen_in;
        if (moved > 0.002f || moved < -0.002f) {
            s.seen_in = s.input_peak;
            ui->rev++;
        }
    }
    if (info.phase != s.seen_phase) {
        if (!s.calibrating && info.phase == CAP_READY && s.page == P_CAPTURE) {
            s.page = P_RESULT;
            s.graph_ready = 0;
        }
        ui->rev++;
    }
    float moved = info.ret_peak - s.seen_peak;
    if (info.progress != s.seen_progress || moved > 0.002f || moved < -0.002f)
        ui->rev++;
    s.seen_phase = info.phase;
    s.seen_progress = info.progress;
    s.seen_peak = info.ret_peak;
}

static void visibility(void)
{
    int mode = s.page == P_MODE, name = s.page == P_NAME, save = s.page == P_SAVE;
    struct capture_info info;
    capture_get(&info);
    int running = info.phase == CAP_RUN || info.phase == CAP_ANALYZE;   /* the bar and the percentage have a take */
    show(s.title, !mode && !name && !save);
    show(s.hint, s.page != P_MODE && !name && !save);
    for (int i = 0; i < 4; i++)
        show(s.cards[i], mode);
    show(s.warning_box, s.page == P_WIRING || s.page == P_LEVEL);
    show(s.meter, s.page == P_LEVEL || s.page == P_CAPTURE || s.page == P_CAL);
    show(s.meter2, is_eq() && (s.page == P_LEVEL || s.page == P_CAPTURE));
    show(s.progress, running);
    show(s.progress_text, running);
    show(s.graph, s.page == P_RESULT);
    show(s.graph_stats, s.page == P_RESULT);
    show(s.src_list.card, s.page == P_SOURCE);
    show(s.mon_box, s.page == P_MONITOR);
    show(s.apply_box, s.page == P_APPLY);
    show(s.slot_box, save);
    show(s.name_box, save);
    show(s.save_hint, save);
    for (int i = 0; i < 2; i++)
        show(s.fmt_box[i], save && !is_tcap());   /* the two formats are the cabinet flow's */
    show(s.primary, !name);
    show(s.secondary, s.page == P_MODE || s.page == P_SOURCE || s.page == P_MONITOR || s.page == P_WIRING ||
                      s.page == P_RESULT || s.page == P_APPLY || s.page == P_CAL || s.page == P_WARN);
    show(s.field, name);
    for (int k = 0; k < K_COUNT; k++)
        show(s.keys[k], name);
}

static void refresh_meter(const struct capture_info *info)
{
    char text[64], db[16];
    /* the Calibrate page is a cabinet take even while the Guitar mode is the one on the Mode page: its meter is the
       RETURN, as the loopback cable is what it measures */
    int input = is_guit() && s.page != P_CAL;
    float peak = input ? s.input_peak : s.return_peak;
    int w = peak > 0 ? (int)(top_bar_meter_pos(peak) * TEXT_W + 0.5f) : 0;
    lv_obj_set_width(s.meter_fill, w);
    theme_set_bg(s.meter_fill, info->clipped || peak >= 1.0f ? C_CLIP : C_ACCENT);
    if (peak > 1e-6f) {
        decimal(db, sizeof db, 8.685889638f * logf(peak));
        lv_snprintf(text, sizeof text, T(input ? MSG_CAPTURE_SCR_INPUT_DB : MSG_CAPTURE_SCR_LEVEL_DB), db);
    } else {
        lv_snprintf(text, sizeof text, "%s",
                    T(input ? MSG_CAPTURE_SCR_INPUT_EMPTY : MSG_CAPTURE_SCR_LEVEL_EMPTY));
    }
    theme_set_text(s.meter_text, text);
    if (!is_eq())
        return;
    peak = s.source_peak;                    /* the source model's output */
    w = peak > 0 ? (int)(top_bar_meter_pos(peak) * TEXT_W + 0.5f) : 0;
    lv_obj_set_width(s.meter2_fill, w);
    theme_set_bg(s.meter2_fill, peak >= 1.0f ? C_CLIP : C_ACCENT);
    if (peak > 1e-6f) {
        decimal(db, sizeof db, 8.685889638f * logf(peak));
        lv_snprintf(text, sizeof text, T(MSG_CAPTURE_SCR_SOURCE_DB), db);
    } else {
        lv_snprintf(text, sizeof text, "%s", T(MSG_CAPTURE_SCR_SOURCE_EMPTY));
    }
    theme_set_text(s.meter2_text, text);
}

static void refresh_name(void)
{
    char count[32];
    size_t len = strlen(s.name);
    lv_snprintf(count, sizeof count, T(MSG_NAME_COUNT), (int)len, name_max());
    theme_set_text(s.count, count);
    lv_obj_align(s.count, LV_ALIGN_RIGHT_MID, -FIELD_PAD, 0);
    lv_obj_update_layout(s.count);
    int room = TEXT_W - 2 * FIELD_PAD - lv_obj_get_width(s.count) - 12;
    int w = lv_text_get_width(s.name, (uint32_t)len, &font_value_20, 0);
    w = w > room ? room : w;
    theme_set_text(s.field_text, s.name);
    lv_obj_set_width(s.field_text, w > 0 ? w : 1);
    lv_obj_set_x(s.caret, FIELD_PAD + (len ? w + 2 : 0));
    theme_set_bg(s.caret, (int)len < name_max() ? C_ACCENT : C_QUIET);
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

/* the source list: the rows in view, the chosen one ringed and on the accent ground */
static void refresh_source(struct ui_ctx *ui)
{
    int n = src_count(ui);
    list_col_clamp(&s.src_top, s.src_sel, n);
    for (int i = 0; i < s.src_list.vis; i++) {
        int k = s.src_top + i;
        struct catalog_item item;
        if (k >= 0 && k < n && src_item(ui, k, &item) == 0) {
            list_col_name(&s.src_list, i, k == s.src_sel ? &font_body_16 : &font_label_14, 10, TEXT_W - 40,
                          item.name);
            list_col_paint(&s.src_list, i, k == s.src_sel ? C_ACCENT_BG : C_SURFACE, k == s.src_sel);
        } else {
            list_col_name(&s.src_list, i, &font_label_14, 10, TEXT_W - 40, "");
            list_col_paint(&s.src_list, i, C_SURFACE, 0);
        }
    }
    list_col_thumb(&s.src_list, s.src_top, n);
}

static void refresh(struct ui_ctx *ui)
{
    visibility();
    static const uint16_t notes[] = {
        [P_MODE] = MSG_CAPTURE_SCR_PAGE_MODE, [P_SOURCE] = MSG_CAPTURE_SCR_PAGE_SOURCE,
        [P_MONITOR] = MSG_CAPTURE_SCR_PAGE_MONITOR, [P_WIRING] = MSG_CAPTURE_SCR_PAGE_WIRING,
        [P_LEVEL] = MSG_CAPTURE_SCR_PAGE_LEVEL, [P_CAPTURE] = MSG_CAPTURE_SCR_PAGE_CAPTURE,
        [P_RESULT] = MSG_CAPTURE_SCR_PAGE_RESULT, [P_SAVE] = MSG_CAPTURE_SCR_PAGE_SAVE,
        [P_APPLY] = MSG_CAPTURE_SCR_PAGE_APPLY, [P_CAL] = MSG_CAPTURE_SCR_PAGE_CAL,
        [P_WARN] = MSG_CAPTURE_SCR_PAGE_WARN, [P_NAME] = MSG_CAPTURE_SCR_PAGE_NAME,
    };
    top_bar_sub_note(T(MSG_CAPTURE_SCR_TITLE),
                     T(s.page == P_NAME && is_tcap() ? MSG_CAPTURE_SCR_PAGE_NAME_TCAP : notes[s.page]));
    if (s.page == P_NAME) {
        refresh_name();
        return;
    }

    struct capture_info info;
    capture_get(&info);
    const char *title = "", *hint = "", *primary_text = "", *secondary_text = "";
    uint32_t hint_col = C_SECOND;
    switch (s.page) {
    case P_MODE:
        primary_text = T(MSG_CAPTURE_SCR_CONTINUE);
        secondary_text = T(MSG_CAPTURE_SCR_CALIBRATE);
        break;
    case P_SOURCE:
        title = T(MSG_CAPTURE_SCR_SOURCE_TITLE);
        hint = T(s.mode == CAP_STOMP ? MSG_CAPTURE_SCR_SOURCE_HINT_STOMP : MSG_CAPTURE_SCR_SOURCE_HINT_AMP);
        primary_text = T(MSG_CAPTURE_SCR_CHOOSE);
        secondary_text = T(MSG_CAPTURE_SCR_BACK);
        refresh_source(ui);
        break;
    case P_MONITOR:
        title = T(MSG_CAPTURE_SCR_MONITOR_TITLE);
        hint = T(MSG_CAPTURE_SCR_MONITOR_HINT);
        primary_text = T(MSG_CAPTURE_SCR_NEXT_LEVEL);
        secondary_text = T(MSG_CAPTURE_SCR_AB_TOGGLE);
        theme_set_text(s.mon_text, s.monitor ? T(MSG_CAPTURE_SCR_LISTEN_TARGET) : T(MSG_CAPTURE_SCR_LISTEN_SOURCE));
        theme_set_color(s.mon_text, s.monitor ? C_ACCENT : C_PRIMARY);
        theme_set_text(s.mon_sub, s.monitor ? T(MSG_CAPTURE_SCR_LISTEN_TARGET_SUB) : s.src_name);
        break;
    case P_WIRING:
        title = T(s.mode == CAP_AMP ? MSG_CAPTURE_SCR_WIRING_AMP_TITLE : MSG_CAPTURE_SCR_WIRING_TITLE);
        hint = T(s.mode == CAP_AMP ? MSG_CAPTURE_SCR_WIRING_AMP : MSG_CAPTURE_SCR_WIRING_CAB);
        primary_text = T(s.mode == CAP_AMP ? MSG_CAPTURE_SCR_NEXT_MONITOR : MSG_CAPTURE_SCR_NEXT_LEVEL);
        secondary_text = T(s.mode == CAP_AMP ? MSG_CAPTURE_SCR_BACK : MSG_CAPTURE_SCR_CALIBRATE);
        break;
    case P_WARN:
        title = T(MSG_CAPTURE_SCR_WARN_TITLE);
        hint = T(MSG_CAPTURE_SCR_WARN_HINT);
        hint_col = C_ACCENT;
        primary_text = T(MSG_CAPTURE_SCR_WARN_CONTINUE);
        secondary_text = T(MSG_CAPTURE_SCR_CANCEL);
        break;
    case P_LEVEL:
        title = T(is_eq() ? MSG_CAPTURE_SCR_LEVEL_TITLE_EQ
                          : is_guit() ? MSG_CAPTURE_SCR_LEVEL_TITLE_GUIT : MSG_CAPTURE_SCR_LEVEL_TITLE);
        hint = T(s.error ? MSG_CAPTURE_SCR_LOOPER_BUSY
                         : is_eq() ? MSG_CAPTURE_SCR_LEVEL_HINT_EQ
                         : is_guit() ? MSG_CAPTURE_SCR_LEVEL_HINT_GUIT : MSG_CAPTURE_SCR_LEVEL_HINT);
        hint_col = s.error ? C_CLIP : C_SECOND;
        primary_text = T(MSG_CAPTURE_SCR_MEASURE);
        break;
    case P_CAPTURE:
        title = T(info.phase == CAP_FAIL ? MSG_CAPTURE_SCR_FAILED
                  : s.mode == CAP_STOMP ? MSG_CAPTURE_SCR_CAPTURING_STOMP
                  : s.mode == CAP_AMP ? MSG_CAPTURE_SCR_CAPTURING_AMP
                  : is_guit() ? (info.phase == CAP_WAIT ? MSG_CAPTURE_SCR_TAKE_WAIT
                                                       : info.take == 0 ? MSG_CAPTURE_SCR_TAKE_TARGET
                                                                        : MSG_CAPTURE_SCR_TAKE_SOURCE)
                              : MSG_CAPTURE_SCR_CAPTURING);
        if (is_guit() && info.phase == CAP_FAIL) {
            /* the Guitar take's four refusals, each with the action it needs: a clipped input, no signal at all, a
               half with no sound (the stability sits at EQMATCH_SILENT_DB), or a take that drifted (the number is the
               worst 1/3-octave difference the halves showed). A failure on the second take repeats both, so the last
               sentence says to plug the target back in. */
            static char failbuf[192] SDRAM_BSS, again[224] SDRAM_BSS;
            const char *why;
            char db[16];
            if (info.clipped)
                why = T(MSG_CAPTURE_SCR_FAILED_GUIT_CLIP);
            else if (info.silent)
                why = T(MSG_CAPTURE_SCR_FAILED_GUIT_SILENT);
            else if (info.stability >= EQMATCH_SILENT_DB)
                why = T(MSG_CAPTURE_SCR_FAILED_GUIT_SHORT);
            else {
                decimal(db, sizeof db, info.stability);
                lv_snprintf(failbuf, sizeof failbuf, T(MSG_CAPTURE_SCR_FAILED_GUIT_UNSTEADY), db);
                why = failbuf;
            }
            if (info.take == 0) {
                hint = why;
            } else {
                lv_snprintf(again, sizeof again, T(MSG_CAPTURE_SCR_FAILED_GUIT_AGAIN), why);
                hint = again;
            }
        } else {
            hint = T(info.phase == CAP_FAIL ? (info.clipped ? MSG_CAPTURE_SCR_FAILED_CLIP
                                                           : is_eq() ? MSG_CAPTURE_SCR_FAILED_EQ
                                                                     : MSG_CAPTURE_SCR_FAILED_GENERIC)
                      : is_guit() ? (info.phase == CAP_WAIT ? MSG_CAPTURE_SCR_TAKE_WAIT_HINT
                                                            : info.take == 0 ? MSG_CAPTURE_SCR_TAKE_TARGET_HINT
                                                                             : MSG_CAPTURE_SCR_TAKE_SOURCE_HINT)
                      : is_eq() ? MSG_CAPTURE_SCR_CAPTURE_HINT_EQ
                                : MSG_CAPTURE_SCR_CAPTURE_HINT);
        }
        hint_col = info.phase == CAP_FAIL ? C_CLIP : C_SECOND;
        primary_text = T(info.phase == CAP_FAIL ? MSG_CAPTURE_SCR_RETRY
                        : (is_eq() || is_guit()) && info.phase == CAP_RUN ? MSG_CAPTURE_SCR_STOP
                        : is_guit() && info.phase == CAP_WAIT ? MSG_CAPTURE_SCR_TAKE_START
                                                              : MSG_CAPTURE_SCR_CANCEL);
        break;
    case P_RESULT: {
        primary_text = T(is_tcap() ? MSG_CAPTURE_SCR_SAVE_CAPTURE : MSG_CAPTURE_SCR_SAVE_IR);
        secondary_text = T(is_eq() ? MSG_CAPTURE_SCR_AB_TOGGLE : MSG_CAPTURE_SCR_NEW_CAPTURE);
        if (!s.graph_ready)
            load_graph();
        static char curve[96] SDRAM_BSS;
        char stats[160], peak[16], lag[16];
        if (is_tcap()) {
            int ms10 = TCAP_TAPS * 10000 / AUDIO_RATE;
            lv_snprintf(curve, sizeof curve, T(MSG_CAPTURE_SCR_RESULT_EQ_CURVE), TCAP_TAPS, ms10 / 10, ms10 % 10);
            char boost[16], cut[16], coh[16], steady[16];
            decimal(peak, sizeof peak, info.level_db);
            decimal(boost, sizeof boost, info.max_boost_db);
            decimal(cut, sizeof cut, info.max_cut_db);
            if (is_guit()) {
                decimal(steady, sizeof steady, info.stability);
                lv_snprintf(stats, sizeof stats, T(MSG_CAPTURE_SCR_RESULT_GUIT_STATS), peak, boost, cut, steady);
            } else {
                lv_snprintf(coh, sizeof coh, "%d", (int)(info.xcoherence * 100.0f + 0.5f));
                lv_snprintf(stats, sizeof stats, T(MSG_CAPTURE_SCR_RESULT_EQ_STATS), peak, boost, cut, coh);
            }
        } else {
            int ms10 = (s.ir2k ? CAP_IR2K_TAPS : CAP_IR_TAPS) * 10000 / AUDIO_RATE;
            lv_snprintf(curve, sizeof curve, T(MSG_CAPTURE_SCR_RESULT_CURVE), s.ir2k ? CAP_IR2K_TAPS : CAP_IR_TAPS,
                        ms10 / 10, ms10 % 10);
            decimal(peak, sizeof peak, info.level_db);
            int lag10 = (info.peak >= 0 ? info.peak : 0) * 10000 / AUDIO_RATE;
            lv_snprintf(lag, sizeof lag, "%d.%d", lag10 / 10, lag10 % 10);
            lv_snprintf(stats, sizeof stats, T(MSG_CAPTURE_SCR_RESULT_STATS), peak, info.peak, lag);
        }
        title = curve;
        theme_set_text(s.graph_stats, stats);
        break;
    }
    case P_SAVE: {
        char slot[48], sub[96], name[TCAP_NAME_LEN + 1];
        int occupied, present = 0;
        int top = is_tcap() ? SAVE_FMT_H + 4 : 0;   /* a capture page has no format row: its slot starts at the top */
        lv_obj_set_y(s.slot_box, SAVE_SLOT_Y - top);
        lv_obj_set_y(s.name_box, SAVE_NAME_Y - top);
        lv_obj_set_y(s.save_hint, SAVE_HINT_Y - top);
        lv_obj_set_height(s.save_hint, BUTTON_Y - (SAVE_HINT_Y - top) - 4);
        if (is_tcap()) {
            present = tcap_get(s.tcap_slot, 0, 0) == 0;   /* a record, whether or not it has a name to show */
            occupied = present && tcap_name(s.tcap_slot, name) == 0 && name[0];
            lv_snprintf(slot, sizeof slot, T(MSG_CAPTURE_SCR_SLOT_TCAP), s.tcap_slot + 1, TCAP_SLOTS);
            if (occupied)
                lv_snprintf(sub, sizeof sub, T(MSG_CAPTURE_SCR_SLOT_REPLACE), name);
            else
                lv_snprintf(sub, sizeof sub, "%s", T(MSG_CAPTURE_SCR_SLOT_EMPTY));
        } else if (s.ir2k) {                    /* the 2048-tap IR: one of the original's Clone slots */
            occupied = clone_occupied(name);
            lv_snprintf(slot, sizeof slot, T(MSG_CAPTURE_SCR_SLOT_CLONE), s.clone_slot + 1, IR_CLONE_SLOTS);
            if (occupied)
                lv_snprintf(sub, sizeof sub, T(MSG_CAPTURE_SCR_SLOT_REPLACE), name);
            else
                lv_snprintf(sub, sizeof sub, "%s", T(MSG_CAPTURE_SCR_SLOT_EMPTY));
        } else {
            occupied = slot_occupied(name);
            lv_snprintf(slot, sizeof slot, T(MSG_CAPTURE_SCR_SLOT), s.slot + 1, IR_USER_COUNT);
            if (occupied)
                lv_snprintf(sub, sizeof sub, T(MSG_CAPTURE_SCR_SLOT_REPLACE), name);
            else
                lv_snprintf(sub, sizeof sub, "%s", T(MSG_CAPTURE_SCR_SLOT_EMPTY));
        }
        theme_set_text(s.slot_text, slot);
        theme_set_text(s.slot_sub, sub);
        if (!is_tcap()) {                       /* the two formats: the one chosen has the accent ground */
            theme_set_text(s.fmt_text[0], T(MSG_CAPTURE_SCR_IR_1024));
            theme_set_text(s.fmt_text[1], T(MSG_CAPTURE_SCR_IR_2048));
            for (int i = 0; i < 2; i++) {
                int on = s.ir2k == i;
                theme_set_bg(s.fmt_box[i], on ? C_ACCENT_BG : C_SURFACE);
                theme_set_color(s.fmt_text[i], on ? C_ACCENT : C_PRIMARY);
            }
        }
        theme_set_text(s.name_text, s.name);
        theme_set_text(s.name_sub, T(is_tcap() ? MSG_CAPTURE_SCR_NAME_HINT_TCAP : MSG_CAPTURE_SCR_NAME_HINT));
        /* the Guitar's record has no source model: its hint says what the file holds, not what travelled with it;
           the 2048 path says what the Clone slot loses, and asks once more when it holds a capture; the capture
           slot's Delete asks once too, and says what the preset that holds the slot keeps */
        hint = T(s.del ? MSG_CAPTURE_SCR_DELETE_WARNING_TCAP
                       : s.confirm ? (is_tcap() ? MSG_CAPTURE_SCR_OVERWRITE_CONFIRM_TCAP
                                                : s.ir2k ? MSG_CAPTURE_SCR_IR2K_CONFIRM : MSG_CAPTURE_SCR_OVERWRITE_CONFIRM)
                                   : occupied ? (is_tcap() ? MSG_CAPTURE_SCR_OVERWRITE_WARNING_TCAP
                                                           : s.ir2k ? MSG_CAPTURE_SCR_IR2K_WARNING
                                                                    : MSG_CAPTURE_SCR_OVERWRITE_WARNING)
                                              : is_guit() ? MSG_CAPTURE_SCR_SAVE_HINT_GUIT
                                              : is_eq() ? MSG_CAPTURE_SCR_SAVE_HINT_TCAP
                                              : s.ir2k ? MSG_CAPTURE_SCR_IR2K_HINT : MSG_CAPTURE_SCR_SAVE_HINT);
        theme_set_text(s.save_hint, hint);
        theme_set_color(s.save_hint, occupied || s.del ? C_ACCENT : C_SECOND);
        primary_text = T(s.confirm ? MSG_CAPTURE_SCR_CONFIRM_REPLACE
                                   : occupied ? MSG_CAPTURE_SCR_REPLACE
                                   : is_tcap() ? MSG_CAPTURE_SCR_SAVE_CAPTURE
                                   : s.ir2k ? MSG_CAPTURE_SCR_SAVE_IR2K : MSG_CAPTURE_SCR_SAVE_IR);
        /* the capture bank's slot has a second action; the User IR and Clone slots have none (nothing to delete
           there beyond the overwrite they already ask for) */
        secondary_text = T(s.del ? MSG_CAPTURE_SCR_CONFIRM_DELETE : MSG_CAPTURE_SCR_DELETE_TCAP);
        show(s.secondary, is_tcap() && present);    /* Delete: only where there is a record to delete */
        break;
    }
    case P_APPLY:
        title = T(MSG_CAPTURE_SCR_APPLY_TITLE);
        hint = T(MSG_CAPTURE_SCR_APPLY_HINT);
        primary_text = T(MSG_CAPTURE_SCR_APPLY_TO_PRESET);
        secondary_text = T(MSG_CAPTURE_SCR_CREATE_PRESET);
        theme_set_text(s.apply_text, s.name);
        if (is_guit()) {
            theme_set_text(s.apply_sub, T(MSG_CAPTURE_SCR_APPLY_GUIT));   /* no source model: at the input */
        } else {
            char sub[96];
            lv_snprintf(sub, sizeof sub, T(MSG_CAPTURE_SCR_APPLY_CHAIN),
                        s.mode == CAP_AMP ? T(MSG_CAPTURE_SCR_MODE_AMP) : T(MSG_CAPTURE_SCR_MODE_STOMP));
            theme_set_text(s.apply_sub, sub);
        }
        break;
    case P_CAL:
        title = T(MSG_CAPTURE_SCR_CAL_TITLE);
        if (s.calibrating && info.phase == CAP_READY) {
            hint = T(MSG_CAPTURE_SCR_CAL_READY);
            primary_text = T(MSG_CAPTURE_SCR_CAL_SAVE);
        } else if (info.phase == CAP_FAIL) {
            hint = T(info.clipped ? MSG_CAPTURE_SCR_FAILED_CLIP : MSG_CAPTURE_SCR_FAILED_GENERIC);
            hint_col = C_CLIP;
            primary_text = T(MSG_CAPTURE_SCR_RETRY);
        } else if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE) {
            hint = T(MSG_CAPTURE_SCR_CAPTURE_HINT);
            primary_text = T(MSG_CAPTURE_SCR_CANCEL);
        } else {
            hint = T(s.error ? MSG_CAPTURE_SCR_LOOPER_BUSY : MSG_CAPTURE_SCR_CAL_HINT);
            hint_col = s.error ? C_CLIP : C_SECOND;
            primary_text = T(MSG_CAPTURE_SCR_CAL_START);
        }
        secondary_text = T(MSG_CAPTURE_SCR_BACK);
        break;
    default: break;
    }
    theme_set_text(s.title, title);
    theme_set_text(s.hint, hint);
    theme_set_color(s.hint, hint_col);
    theme_set_text(s.primary_text, primary_text);
    theme_set_text(s.secondary_text, secondary_text);
    theme_set_bg(s.primary, s.page == P_CAPTURE && info.phase != CAP_FAIL ? C_SURFACE : C_ACCENT);
    theme_set_color(s.primary_text, s.page == P_CAPTURE && info.phase != CAP_FAIL ? C_PRIMARY : C_BG);

    if (s.page == P_MODE) {
        static const uint16_t mode_names[4] = { MSG_CAPTURE_SCR_MODE_GUITAR, MSG_CAPTURE_SCR_MODE_STOMP,
                                                MSG_CAPTURE_SCR_MODE_AMP, MSG_CAPTURE_SCR_MODE_CAB };
        static const uint16_t mode_subs[4] = { MSG_CAPTURE_SCR_MODE_GUIT_SUB, MSG_CAPTURE_SCR_MODE_STOMP_SUB,
                                               MSG_CAPTURE_SCR_MODE_AMP_SUB, MSG_CAPTURE_SCR_MODE_CAB_SUB };
        static const int modes[4] = { CAP_GUIT, CAP_STOMP, CAP_AMP, CAP_CAB };
        for (int i = 0; i < 4; i++) {
            int on = s.mode == modes[i];
            theme_set_text(s.card_title[i], T(mode_names[i]));
            theme_set_text(s.card_sub[i], T(mode_subs[i]));
            theme_set_color(s.card_title[i], on ? C_ACCENT : C_PRIMARY);
            theme_set_color(s.card_sub[i], C_SECOND);
            theme_set_bg(s.cards[i], on ? C_ACCENT_BG : C_SURFACE);
        }
    }
    if (s.page == P_WIRING) {
        theme_set_text(s.warning, T(MSG_CAPTURE_SCR_SAFETY));
        lv_obj_set_y(s.warning_box, 169);
    } else if (s.page == P_LEVEL) {
        int clipped = info.clipped || (is_eq() ? s.return_peak >= 1.0f || s.source_peak >= 1.0f
                                          : is_guit() ? s.input_peak >= 1.0f
                                                      : s.return_peak >= 1.0f);
        theme_set_text(s.warning, T(clipped ? (is_eq() ? MSG_CAPTURE_SCR_LEVEL_CLIP_EQ
                                                     : is_guit() ? MSG_CAPTURE_SCR_LEVEL_CLIP_GUIT
                                                                 : MSG_CAPTURE_SCR_LEVEL_CLIP)
                                            : is_eq() ? MSG_CAPTURE_SCR_LEVEL_OK_EQ
                                            : is_guit() ? MSG_CAPTURE_SCR_LEVEL_OK_GUIT
                                                        : MSG_CAPTURE_SCR_LEVEL_OK));
        lv_obj_set_y(s.warning_box, is_eq() ? 182 : 169);
        lv_obj_set_height(s.warning_box, is_eq() ? 32 : 41);
    }
    /* the source list fills the page: its line goes under the card */
    lv_obj_set_pos(s.hint, TEXT_X, s.page == P_SOURCE ? SRC_Y + SRC_ROWS * SRC_ROW_H + 2 * LIST_COL_PAD + 2
                                                      : BODY_Y + 26);
    /* the EQ modes' two meters and the take's bar, each on a line of its own */
    int eq = is_eq(), cap = s.page == P_CAPTURE;
    if (s.page == P_LEVEL || s.page == P_CAPTURE || s.page == P_CAL) {
        lv_obj_set_y(s.meter, eq && cap ? 118 : eq ? 122 : 132);
        lv_obj_set_y(s.meter2, eq && cap ? 144 : 150);
        refresh_meter(&info);
    }
    if (s.page == P_CAPTURE || s.page == P_CAL) {
        lv_obj_set_y(s.progress, eq && cap ? 176 : 169);
        lv_obj_set_y(s.progress_text, eq && cap ? 190 : 184);
        lv_obj_set_width(s.progress_fill, TEXT_W * info.progress / 100);
        char progress[64];
        if (info.phase == CAP_ANALYZE)
            lv_snprintf(progress, sizeof progress, "%s", T(MSG_CAPTURE_SCR_ANALYZING));
        else if (is_guit())
            lv_snprintf(progress, sizeof progress, T(MSG_CAPTURE_SCR_PROGRESS_TAKE), info.take + 1, info.progress);
        else
            lv_snprintf(progress, sizeof progress, T(MSG_CAPTURE_SCR_PROGRESS), info.progress);
        theme_set_text(s.progress_text, progress);
    }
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

static int name_input(struct ui_ctx *ui, const struct input_event *ev)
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
        name_press(ui, s.selected);
        return 1;
    }
    if (ui_pressed(ev, BTN_SAVE)) {
        set_page(ui, P_SAVE);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        set_page(ui, P_SAVE);
        return 1;
    }
    return 1;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (s.page == P_NAME)
        return name_input(ui, ev);
    if (s.page == P_SOURCE) {
        int d = ui_turned(ev, ENC_MENU);
        if (!d)
            d = ui_turned(ev, ENC_KNOB1);
        if (d) {
            int n = src_count(ui);
            if (n > 0) {
                s.src_sel = (s.src_sel + d) % n;
                if (s.src_sel < 0)
                    s.src_sel += n;
                ui->rev++;
            }
            return 1;
        }
    }
    if (s.page == P_SAVE) {
        int d = ui_turned(ev, ENC_MENU);
        if (!d)
            d = ui_turned(ev, ENC_KNOB1);
        if (d) {
            if (is_tcap()) {
                s.tcap_slot = (s.tcap_slot + d) % TCAP_SLOTS;
                if (s.tcap_slot < 0)
                    s.tcap_slot += TCAP_SLOTS;
            } else {
                int n = slot_count();
                int v = (slot_index() + d) % n;
                slot_set(v < 0 ? v + n : v);
            }
            s.confirm = 0;
            s.del = 0;
            ui->rev++;
            return 1;
        }
        if (ui_pressed(ev, BTN_FS_A)) {
            s.selected = K_OK;
            set_page(ui, P_NAME);
            return 1;
        }
        if (ui_pressed(ev, BTN_SAVE)) {
            is_tcap() ? save_tcap(ui) : save_ir(ui);
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_MENU)) {
        primary(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        back(ui);
        return 1;
    }
    return 1;                               /* no footswitch, preset save, drum or links while a take owns the audio */
}

const struct screen screen_capture = { create, enter, refresh, input, leave, tick };
