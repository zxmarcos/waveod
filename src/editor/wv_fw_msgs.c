/*
 * Protocol 26 of group 0xF: the firmware update the application writes itself (fw/fw_update.h, docs/update.md),
 * several times faster than the bootloader's, which stays as it is and is the way back from a failure here.
 *
 *   0x1F000030 fw begin  {u32 size[4], u32 crc[4]}        -> status; the four sections of an update file (the
 *                                                            application, the effects, the IRs, the factory
 *                                                            presets). From here on the pedal shows the update's
 *                                                            screen and does nothing else: no sound, no controls,
 *                                                            no other message of the editor but info
 *   0x1F000031 fw data   {u32 section, u32 offset, bytes} -> nothing: the next bytes of a section the status
 *                                                            does not have, at most `chunk` of them. Sent one
 *                                                            after the other; the status tells how far they came
 *   0x1F000032 fw commit {}                               -> status; everything checked in RAM (CRC-32s, the
 *                                                            application's header): the writing starts and
 *                                                            needs the computer no more, or nothing was written
 *   0x1F000033 fw status {u32 what}                       -> status; what 1: give up (not while it writes)
 *
 * status: {u32 "FWU1", u32 error of this call, u32 state, u32 why it failed, u32 the bootloader's mark is there,
 *          u32 have (bit s: the flash holds section s, nothing to send), u32 section and u32 flash offset of the
 *          failure, u32 got[4] (bytes of each section so far), u32 done, u32 total (the writing, ms estimated),
 *          u32 sectors that differ, u32 block erases, u32 sector erases, u32 programs, u32 retries, u32 room (RAM
 *          for the sections), u32 chunk, u32 the flash lock (enum flash_lock)}
 * state: enum fwu_state (0 none, 1 receiving, 2 writing, 3 done, 4 failed); errors: enum fwu_error.
 *
 * How a session ends: done after writing: the pedal restarts in the new firmware. Done with nothing to write (the
 * flash already holds the file), refused, given up, or silent for SILENCE_MS before the writing: back to normal.
 * Failed while writing: the application has no mark, so the pedal stays on the update's screen and takes another
 * begin; turned off and on it waits in the bootloader's update mode.
 */
#include "editor/editor.h"
#include "editor/server.h"
#include "engine/audio_engine.h"
#include "engine/looper.h"
#include "fw/fw_update.h"
#include "platform/flash.h"
#include "platform/platform.h"
#include "platform/sdram.h"
#include "platform/time.h"
#include "ui/ui.h"
#include "ui/update_screen.h"
#include "usb/usb_device.h"
#include "usb/usb_midi.h"
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define MAGIC           0x31555746u         /* "FWU1" */
#define CHUNK           0x2000u             /* bytes of a data message (the server's work buffer holds 12 KB) */
#define SILENCE_MS      15000u              /* receiving, and the computer went quiet */
#define SLICE_MS        40u                 /* of writing between two looks at the USB and the screen */
#define RESTART_MS      1500u               /* done: time for the last status to be read */
#define SCREEN_MS       100u
#define SETTLE_MS       5u                  /* the audio block that was running when the looper lent its buffer */

static struct {
    uint8_t on;                             /* a session: this file runs the main loop */
    uint8_t wrote;                          /* the writing started: no way back to normal but a restart */
    uint8_t *ram;
    uint32_t room;
    uint32_t wanted;                        /* KB the computer has to send */
    uint32_t heard;                         /* when the computer last sent something of the update */
    uint32_t ended;                         /* when the writing was done */
    uint32_t drawn;
} ss;

static uint8_t out[96] SDRAM_BSS;

static void w32(int at, uint32_t v)
{
    memcpy(out + at, &v, 4);
}

static void status(const struct msg *m, int error)
{
    struct fwu_status st;
    fwu_status(&st);
    w32(0, MAGIC);
    w32(4, (uint32_t)error);
    w32(8, st.state);
    w32(12, st.error);
    w32(16, st.marked);
    w32(20, st.have);
    w32(24, st.section);
    w32(28, st.offset);
    for (int s = 0; s < FWU_SECTIONS; s++)
        w32(32 + 4 * s, st.got[s]);
    w32(48, st.done);
    w32(52, st.total);
    w32(56, st.sectors);
    w32(60, st.block_erases);
    w32(64, st.sector_erases);
    w32(68, st.programs);
    w32(72, st.retries);
    w32(76, ss.room);
    w32(80, CHUNK);
    w32(84, (uint32_t)flash_lock_state());
    reply(m->cmd, out, 88);
}

static void session_start(void)
{
    if (ss.on)
        return;
    memset(&ss, 0, sizeof ss);
    engine_suspend();                       /* silence, and nothing of the audio reads the flash */
    ss.ram = looper_borrow(&ss.room);
    time_delay_ms(SETTLE_MS);
    ss.on = 1;
}

/* back to normal: only before the writing started */
static void session_end(void)
{
    if (!ss.on || ss.wrote)
        return;
    fwu_reset();
    ss.on = 0;
    looper_return();
    engine_resume();
    ui_update(-1, 0);
}

static void begin(const struct msg *m)
{
    uint32_t size[FWU_SECTIONS], crc[FWU_SECTIONS];
    for (int s = 0; s < FWU_SECTIONS; s++) {
        size[s] = msg_word(m, 2 + s);
        crc[s] = msg_word(m, 2 + FWU_SECTIONS + s);
    }
    int err = FWU_E_SIZE;
    if (m->len >= 8 + 8 * FWU_SECTIONS) {
        session_start();
        err = fwu_begin(ss.ram, ss.room, size, crc);
    }
    ss.heard = time_ms();
    status(m, err);
    if (err) {
        session_end();
        return;
    }
    struct fwu_status st;
    fwu_status(&st);
    ss.wanted = 0;
    for (int s = 0; s < FWU_SECTIONS; s++)
        ss.wanted += st.have >> s & 1 ? 0 : size[s] >> 10;
}

static void data(const struct msg *m)
{
    if (m->len < 16 || !ss.on)
        return;
    fwu_data((int)msg_word(m, 2), msg_word(m, 3), m->data + 16, m->len - 16);
    ss.heard = time_ms();
}

static void commit(const struct msg *m)
{
    if (ss.on)
        engine_suspend();                   /* still: see editor_update_step */
    int err = ss.on ? fwu_commit() : FWU_E_STATE;
    struct fwu_status st;
    fwu_status(&st);
    if (st.state == FWU_WRITING)
        ss.wrote = 1;
    ss.heard = time_ms();
    status(m, err);
    if (st.state != FWU_WRITING && st.state != FWU_RECEIVING)   /* nothing to write, or not what was announced */
        session_end();
}

void msg_waveod_fw(const struct msg *m)
{
    switch (m->cmd) {
    case CMD_WV_FW_BEGIN: begin(m); break;
    case CMD_WV_FW_DATA: data(m); break;
    case CMD_WV_FW_COMMIT: commit(m); break;
    default:
        if (msg_word(m, 2) == 1 && ss.on && !ss.wrote) {
            status(m, 0);
            session_end();
        } else {
            status(m, 0);
        }
        break;
    }
}

int editor_update_on(void)
{
    return ss.on;
}

/* What the editor may still ask during a session: the update itself, who the pedal is, and (not while it writes)
   the bootloader's own update, the way out of a failure. */
int editor_update_allows(uint32_t cmd)
{
    if (!ss.on)
        return 1;
    if ((cmd >= CMD_WV_FW_BEGIN && cmd <= CMD_WV_FW_STATUS) || cmd == CMD_WV_INFO)
        return 1;
    struct fwu_status st;
    fwu_status(&st);
    return (cmd & 0x0f00000fu) == 0x0500000eu && st.state != FWU_WRITING;
}

int editor_update_step(void)
{
    if (!ss.on)
        return 0;
    static uint8_t buf[1024];
    /* the turn of the main loop the begin came in went on after it, and a setting stored there starts the audio
       again when its flash write is over (engine_flash_end): suspended it stays, whatever asked for it back */
    engine_suspend();
    usb_device_poll();
    for (int k = 0; k < 64; k++) {          /* all that came: up to 64 KB a turn */
        int n = usb_midi_read(buf, sizeof buf);
        if (n <= 0)
            break;
        editor_feed(buf, n);
    }
    editor_poll();
    if (!ss.on)                             /* a message ended it */
        return 0;

    struct fwu_status st;
    fwu_status(&st);
    uint32_t now = time_ms();
    if (st.state == FWU_WRITING) {
        while (fwu_step() == FWU_WRITING && time_ms() - now < SLICE_MS) {}
        fwu_status(&st);
        now = time_ms();
    }
    if (!ss.wrote) {
        if (now - ss.heard > SILENCE_MS) {  /* the computer is gone: nothing was written, back to normal */
            session_end();
            return 0;
        }
    } else if (st.state == FWU_DONE) {
        if (!ss.ended)
            ss.ended = now | 1;
        else if (now - ss.ended > RESTART_MS)
            plat_restart(100);
    }

    if (now - ss.drawn >= SCREEN_MS || st.state >= FWU_DONE) {
        ss.drawn = now;
        int phase = UPDATE_RECEIVING, percent = 0;
        if (st.state == FWU_RECEIVING || st.state == FWU_IDLE) {
            uint32_t got = 0;
            for (int s = 0; s < FWU_SECTIONS; s++)
                got += st.have >> s & 1 ? 0 : st.got[s] >> 10;
            percent = ss.wanted ? (int)(got * 100u / ss.wanted) : 100;
        } else {
            phase = st.state == FWU_WRITING ? UPDATE_WRITING : st.state == FWU_DONE ? UPDATE_DONE : UPDATE_FAILED;
            percent = st.total ? (int)((uint64_t)st.done * 100u / st.total) : 100;
        }
        ui_update(phase, percent);
    }
    return 1;
}
