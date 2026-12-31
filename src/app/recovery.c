#include "app/recovery.h"
#include "model/settings.h"
#include "model/sysmon.h"
#include "platform/platform.h"
#include "platform/time.h"
#include "platform/controls.h"
#include "platform/safety.h"
#include "platform/sdram.h"
#include "ui/i18n.h"
#include "ui/ui.h"
#include "lvgl.h"                     /* lv_snprintf: there is no printf on the pedal */
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define EARLY_S 20                  /* a crash this soon after the start-up skips that preset at once */
#define HOT_TENTHS      850         /* the overclock off at 85 C ... */
#define HOT_SAMPLES     3           /* ... read 3 times in a row (3 s) */
#define PANIC_TENTHS    950         /* the hardware panic (plat_temp_panic) */
#define ARM_TENTHS      800         /* armed once the die reads under this */

static int manual;                  /* EXIT held at power-up */
static int clock_off;               /* the overclock (settings_cpu_mhz index) turned off after a crash, 0 = none */

int recovery_avoid(void)
{
    struct controls_raw raw;
    controls_read(&raw);
    if (raw.buttons & BTN_EXIT) {
        manual = 1;
        return RIG_AVOID_ANY;
    }
    struct crash_info c;
    if (!safety_last_crash(&c) || c.preset == SAFETY_NONE)
        return RIG_AVOID_NONE;
    if (c.editor)                           /* the code of an editor, not the preset's: recovery_editor */
        return RIG_AVOID_NONE;
    /* a module of that preset failed soon after the start-up, or the pedal keeps crashing with it loaded */
    int in_module = c.slot != SAFETY_NONE;
    return (in_module && c.uptime_s < EARLY_S) || c.count >= 2 ? c.preset : RIG_AVOID_NONE;
}

void recovery_clock(struct settings *s)
{
    struct crash_info c;
    int chosen = s->cpu_clock ? s->cpu_clock : s->boost ? SETTINGS_BOOST_CPU : 0;
    if (!chosen || chosen >= SETTINGS_CPU_CHOICES)
        return;
    /* EXIT held at power-up, a crash with the overclock on, or the chip's watchdog or its temperature panic reset
       the pedal (no record: maybe with it on) */
    if (manual || (safety_last_crash(&c) &&
                   (c.clock || c.cause == CRASH_HW_WATCHDOG || c.cause == CRASH_TEMPERATURE))) {
        clock_off = chosen;
        s->cpu_clock = s->boost = 0;
        settings_touch();               /* stored after the start-up */
    }
}

SDRAM_FUNC void recovery_editor(struct settings *s)
{
    struct crash_info c;
    if (safety_last_crash(&c) && c.editor)
        settings_editor_off(s, c.editor);
}

static const char *cause_text(int cause)
{
    switch (cause) {
    case CRASH_HARDFAULT:   return T(MSG_SYS_CAUSE_HARDFAULT);
    case CRASH_MEMMANAGE:   return T(MSG_SYS_CAUSE_MEMMANAGE);
    case CRASH_BUSFAULT:    return T(MSG_SYS_CAUSE_BUSFAULT);
    case CRASH_USAGEFAULT:  return T(MSG_SYS_CAUSE_USAGEFAULT);
    case CRASH_NMI:         return T(MSG_SYS_CAUSE_NMI);
    case CRASH_IRQ:         return T(MSG_SYS_CAUSE_IRQ);
    case CRASH_WATCHDOG:    return T(MSG_SYS_CAUSE_WATCHDOG);
    case CRASH_HW_WATCHDOG: return T(MSG_SYS_CAUSE_HW_WATCHDOG);
    case CRASH_CLOCK:       return T(MSG_SYS_CAUSE_CLOCK);
    case CRASH_TEMPERATURE: return T(MSG_SYS_CAUSE_TEMP);
    default:                return T(MSG_SYS_CAUSE_UNKNOWN);
    }
}

/* " in preset 12A, block 3 (TS808), processing audio" */
static void where_text(const struct rig *r, const struct crash_info *c, char *out, unsigned size)
{
    out[0] = 0;
    if (c->preset == SAFETY_NONE)
        return;
    char label[8], name[40];
    preset_label(c->preset, label);
    int pos = -1;
    if (c->slot != SAFETY_NONE && rig_slot_name_in(r, c->preset, c->slot, &pos, name, sizeof name) == 0) {
        if (pos >= 0)
            lv_snprintf(out, size, T(MSG_SYS_WHERE_BLOCK), label, pos + 1, name,
                        c->in_audio ? T(MSG_SYS_WHERE_AUDIO) : T(MSG_SYS_WHERE_LOADING));
        else
            lv_snprintf(out, size, T(MSG_SYS_WHERE_ITEM), label, name);
    } else {
        lv_snprintf(out, size, T(MSG_SYS_WHERE_PRESET), label);
    }
}

/* " The 720 MHz overclock was turned off: ..." after the text, when recovery_clock turned it off */
static void append_clock_off(char *text, unsigned size)
{
    unsigned n = 0;
    while (n < size && text[n])
        n++;
    if (clock_off && n + 1 < size)
        lv_snprintf(text + n, size - n, T(MSG_SYS_CLOCK_OFF), settings_cpu_mhz[clock_off]);
}

/* (once, in the start-up: not worth the fast memory) */
SDRAM_FUNC void recovery_report(const struct rig *r, int started_safe)
{
    char text[420], where[96], label[8];
    preset_label(r->index, label);
    if (manual) {
        lv_snprintf(text, sizeof text, T(MSG_SYS_SAFE_MANUAL), label);
        append_clock_off(text, sizeof text);
        ui_alert(T(MSG_SYS_SAFE_HEAD), text);         /* asked for: a note */
        return;
    }
    struct crash_info c;
    if (!safety_last_crash(&c))
        return;
    if (c.editor) {
        struct catalog_item item;
        int menu = (int)(c.editor >> 16 & 0xffu), index;
        const int found = catalog_resolve(&r->cat, &menu, c.editor, &index) == RESOLVE_EXACT &&
                          catalog_item(&r->cat, menu, index, &item) == 0;
        lv_snprintf(text, sizeof text, T(MSG_SYS_EDITOR_CRASH), found ? item.name : "?", cause_text(c.cause));
        append_clock_off(text, sizeof text);
        ui_problem(T(clock_off ? MSG_SYS_CLOCK_OFF_HEAD : MSG_SYS_RESTARTED_HEAD), text);
        return;
    }
    where_text(r, &c, where, sizeof where);
    if (started_safe) {
        lv_snprintf(text, sizeof text, T(MSG_SYS_SAFE_CRASH), where, cause_text(c.cause));
        append_clock_off(text, sizeof text);
        ui_problem(T(MSG_SYS_SAFE_HEAD), text);
    } else {
        lv_snprintf(text, sizeof text, T(MSG_SYS_CRASH), where, cause_text(c.cause),
                    c.preset != SAFETY_NONE && !clock_off ? T(MSG_SYS_CRASH_AGAIN) : "");
        append_clock_off(text, sizeof text);
        ui_problem(T(clock_off ? MSG_SYS_CLOCK_OFF_HEAD : MSG_SYS_RESTARTED_HEAD), text);
    }
}

void recovery_thermal(struct settings *s)
{
    static uint32_t last_ms;
    static int hot, armed;
    uint32_t now = time_ms();
    if (now - last_ms < 1000u)
        return;
    last_ms = now;
    int t = sysmon_get()->temp;
    if (t == PLAT_TEMP_NONE)
        return;
    if (!armed && t < ARM_TENTHS)
        armed = plat_temp_panic(PANIC_TENTHS);
    if (t < HOT_TENTHS || !settings_clock()) {
        hot = 0;
        return;
    }
    if (++hot < HOT_SAMPLES)
        return;
    hot = 0;
    int was = settings_clock();
    s->cpu_clock = s->boost = 0;
    settings_apply(s);                      /* 600 MHz at once */
    settings_touch();                       /* and stored: back on only when chosen again */
    char text[300], deg[16];
    sysmon_temp_text(t, deg, sizeof deg);
    lv_snprintf(text, sizeof text, T(MSG_SYS_HOT_CLOCK_OFF), deg, settings_cpu_mhz[was]);
    ui_problem(T(MSG_SYS_HOT_HEAD), text);
}
