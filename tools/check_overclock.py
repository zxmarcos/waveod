"""The CPU overclock (GLOBAL > SISTEMA > CLOCK DA CPU, protocol 9 cpu_clock) in the emulator.

    python tools/check_overclock.py FIRMWARE.bin [--elf FW.elf] [--only clock|boost]

  - start-up at 600 MHz: PLL1 1200 MHz / 2, VDD_SOC 1.275 V, SysTick every 600 000 cycles, the knobs' ADC at IPG / 2;
  - cpu_clock 2 (720 MHz) through protocol 9: PLL1 720 MHz / 1, 1.35 V, SysTick 720 000, ADC at IPG / 4; the
    experimental 3 (792 MHz, 1.40 V) and 4 (816 MHz, 1.425 V) the same way; back to 600 MHz the same way;
  - a crash with 720 MHz on (an undefined instruction put in the main loop): the record keeps the clock, the
    next start-up runs at 600 MHz with cpu_clock 0 stored;
  - a reset by the chip's watchdog (no record) with 720 MHz chosen: the same;
  - the temperature: the hardware panic armed at 95 C; 86 C for 3 s turns the overclock off; a reset by the panic
    (SRC_SRSR bit 8) with 816 MHz chosen starts at 600 MHz, and a die still hot (88 C) arms the panic only once it
    reads under 80 C.
  - the presets' boost: 696 MHz only while a marked preset plays with the setting on; off after heat or a crash.
The emulator has no clock: the measured core stays 600 MHz there; what is checked is what the firmware writes.
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'studio'))
import check_editor as ce
import emu
from waveod_studio.usb import htmidi
from waveod_studio.protocol import EDIT_BOOST, EDIT_SAVE, Pedal
from waveod_studio.wvpreset import Preset
from waveod_studio.emulated import EmuTransport

ce.htmidi = htmidi
PLL_ARM, CACRR, CBCDR, DCDC_REG3 = 0x400d8000, 0x400fc010, 0x400fc014, 0x4008000c
SYST_RVR, ADC1_CFG, LPGPR3 = 0xe000e014, 0x400c4044, 0x400d410c
TS2 = 0x400d8290                                # TEMPMON TEMPSENSE2: the panic alarm's count in bits 27:16
HOT, HOT_N, ROOM_N = emu.ANA1_CAL & 0xff, emu.ANA1_CAL >> 8 & 0xfff, emu.ANA1_CAL >> 20 & 0xfff
PANIC_95 = HOT_N + (HOT * 10 - 950) * (ROOM_N - HOT_N) // ((HOT - 25) * 10)

failed = 0


def check(ok, what):
    global failed
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    failed += not ok


class Attached(ce.Waveod):
    """check_editor's pedal over a board that already exists (after a warm reset)"""

    def __init__(self, b):
        self.b = b
        b.pots.update(EXP1=220 << 4, EXP2=220 << 4)
        u = self.u = b.usb
        u.bus_reset()
        setup = lambda *a: struct.pack('<BBHHH', *a)
        assert u.control(setup(0x00, 5, 7, 0, 0)) == b''
        assert u.control(setup(0x00, 9, 1, 0, 0)) == b''
        self.stream = bytearray()
        self.rx = htmidi.Reassembler()
        self.phase = 0
        b.run_ms(800)
        self.collect()


def pedal(w):
    t = EmuTransport.__new__(EmuTransport)
    t.ce, t.w, t.stream = ce, w, bytearray()
    return Pedal(transport=t, timeout=20)


def clocks(b):
    r = b.regs
    return dict(div=r.get(PLL_ARM, 0) & 0x7f, podf=(r.get(CACRR, 0) & 7) + 1, ipg=((r.get(CBCDR, 0) >> 8) & 3) + 1,
                trg=r.get(DCDC_REG3, 0) & 0x1f, systick=r.get(SYST_RVR, 0) + 1, adiv=1 << ((r.get(ADC1_CFG, 0) >> 5) & 3))


def boost(fw, elf):
    """the presets' boost (settings.boost, struct preset boost): 696 MHz while a preset marked for it plays"""
    w = ce.Waveod(fw, elf)
    b, p = w.b, pedal(w)
    div = lambda: clocks(b)['div']              # noqa: E731  100 = 600 MHz, 58 = 696, 60 = 720
    r = p.rig()
    check(p.settings()['boost']['value'] == 0 and not r['boost'] and not r['boost_allowed'], 'boost: off, no preset marked')
    p.load(5)
    p.edit(EDIT_BOOST, 1)
    r = p.rig()
    check(r['boost'] and r['dirty'] and r['clock'] == 0 and div() == 100, 'a preset marked, the setting off: 600 MHz')
    p.edit(EDIT_SAVE, 5)
    data = p.get(5)[1]
    check(data[3] == 1 and Preset.decode(data).encode() == data, 'stored in the preset, kept by the Studio\'s codec')
    p.set_settings({'boost': 1})
    r = p.rig()
    check(div() == 58 and r['clock'] == 1 and r['boost_allowed'], 'the setting on: 696 MHz')
    p.load(6)
    r = p.rig()
    check(div() == 100 and r['clock'] == 0, 'a preset without it: 600 MHz')
    p.set_settings({'boost': 0})
    off = p.rig()
    check(off['gen'] != r['gen'] and not off['boost_allowed'], 'the setting alone moves the gen: the Studio sees it')
    p.set_settings({'boost': 1})
    p.load(5)
    check(div() == 58, 'the marked one again: 696 MHz')
    out = max(abs(v) for i in range(60) for v in b.audio_block(i)[1])
    check(out > 0, 'the chain plays after the change')
    p.edit(EDIT_BOOST, 0)
    check(div() == 100, 'the mark off while it plays: 600 MHz')
    p.edit(EDIT_BOOST, 1)
    check(div() == 58, 'and on: 696 MHz')
    p.set_settings({'cpu_clock': 2})
    p.load(6)
    check(div() == 60, 'the overclock chosen: 720 MHz on every preset')
    p.set_settings({'cpu_clock': 0})
    p.load(5)
    b.cpu_temp = 86.0
    b.run_ms(4500)
    check(div() == 100 and p.settings()['boost']['value'] == 0, 'at 86 C: 600 MHz, the boost off')
    b.cpu_temp = 45.0
    b.run_ms(1500)
    p.set_settings({'boost': 1})
    b.run_ms(2600)
    check(div() == 58, 'on again once cool')
    w = reboot(w, fw, elf, 'RTWDOG')
    p = pedal(w)
    check(clocks(w.b)['div'] == 100 and p.settings()['boost']['value'] == 0, 'after the chip\'s watchdog: 600 MHz, off')
    check(not w.b.faults, 'no emulator faults %s' % (w.b.faults or ''))


def expect(b, mhz, what, measured=None):
    c = clocks(b)
    if measured:                                # at start-up SysTick follows the measured core (595 MHz here)
        c['systick'] = 600000 if abs(c['systick'] - measured // 1000) <= 1 else c['systick']
    want = {600: dict(div=100, podf=2, ipg=4, trg=0x13, systick=600000, adiv=2),
            720: dict(div=60, podf=1, ipg=4, trg=0x16, systick=720000, adiv=4),
            792: dict(div=66, podf=1, ipg=4, trg=0x18, systick=792000, adiv=4),
            816: dict(div=68, podf=1, ipg=4, trg=0x19, systick=816000, adiv=4)}[mhz]
    check(c == want, '%s: %d MHz %s' % (what, mhz, '' if c == want else 'got %s, want %s' % (c, want)))


def reboot(w, fw, elf, why, temp=None):
    b = w.b
    if temp is not None:                        # the die as hot from the start-up on
        return Attached(hot_reset(b, fw, elf, temp))
    if why == 'RTWDOG':                         # the chip's watchdog: no record, only the reset status
        b.regs[emu.SRC_SRSR] = b.regs.get(emu.SRC_SRSR, 0) | 0x80
        b.reset_req = 'RTWDOG'
    nb = emu.warm_reset(b, fw, elf, 400)
    return Attached(nb)


def hot_reset(b, fw, elf, temp):
    """emu.warm_reset with the die at 	emp from the first instruction"""
    kept = {a: b.regs[a] for a in emu.WARM_KEPT if a in b.regs}
    areas = [(lo, bytes(b.uc.mem_read(emu.FLASH + lo, hi - lo))) for lo, hi in emu.WRITE_AREAS]
    nb = emu.Board(fw, elf)
    nb.cpu_temp = temp
    for lo, data in areas:
        nb.uc.mem_write(emu.FLASH + lo, data)
    nb.regs.update(kept)
    nb.flash_log = b.flash_log
    print('restart at %.0f C: %s' % (temp, 'ok' if nb.run_ms(400) else 'FAULT ' + '; '.join(nb.faults)))
    return nb


def panic_count(b):
    return (b.regs.get(TS2, 0) >> 16) & 0xfff


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('fw')
    ap.add_argument('--elf')
    ap.add_argument('--only', choices=('clock', 'boost'), help='half of the checks (both: two runs at once)')
    a = ap.parse_args()
    elf = a.elf or os.path.splitext(a.fw)[0] + '.elf'
    if a.only != 'clock':
        boost(a.fw, elf)
    if a.only == 'boost':
        print('%d failed' % failed)
        sys.exit(1 if failed else 0)
    w = ce.Waveod(a.fw, elf)
    p = pedal(w)
    s = p.settings()
    check('cpu_clock' in s and s['cpu_clock']['value'] == 0 and s['cpu_clock']['max'] == 4,
          'protocol 9 offers cpu_clock 0..4, at 0')
    expect(w.b, 600, 'start-up', p.clocks()['core_hz'])

    p.set_settings({'cpu_clock': 2})
    expect(w.b, 720, 'cpu_clock 2')
    p.set_settings({'cpu_clock': 3})
    expect(w.b, 792, 'cpu_clock 3')
    p.set_settings({'cpu_clock': 4})
    expect(w.b, 816, 'cpu_clock 4')
    p.set_settings({'cpu_clock': 0})
    expect(w.b, 600, 'cpu_clock 0 again')

    # a crash at 720 MHz
    p.set_settings({'cpu_clock': 2})
    w.b.run_ms(2600)                            # stored 2 s after the change (settings_poll)
    step = w.b.sym('ui_tick') & ~1             # the main loop's (app_step is inlined)
    w.b.uc.mem_write(step, b'\xfe\xde')         # UDF: the main loop faults
    w.b.uc.ctl_flush_tb()
    w.b.run_ms(50)
    rec = w.b.regs.get(LPGPR3, 0)
    check(w.b.reset_req == 'AIRCR' and (rec >> 8) & 7 == 2,
          'the crash record keeps the clock (reset %s, record word 3 %08X)' % (w.b.reset_req, rec))
    w = reboot(w, a.fw, elf, 'AIRCR')
    p = pedal(w)
    expect(w.b, 600, 'after the crash', p.clocks()['core_hz'])
    check(p.settings()['cpu_clock']['value'] == 0, 'after the crash: cpu_clock 0')
    w.b.run_ms(2600)

    # the chip's watchdog with 720 MHz chosen
    p.set_settings({'cpu_clock': 2})
    w.b.run_ms(2600)
    w = reboot(w, a.fw, elf, 'RTWDOG')
    p = pedal(w)
    expect(w.b, 600, 'after the chip\'s watchdog', p.clocks()['core_hz'])
    check(p.settings()['cpu_clock']['value'] == 0, 'after the chip\'s watchdog: cpu_clock 0')

    # a clean warm start with 720 MHz chosen keeps it
    p.set_settings({'cpu_clock': 2})
    w.b.run_ms(2600)
    w.b.reset_req = 'AIRCR'
    w = reboot(w, a.fw, elf, 'AIRCR')
    p = pedal(w)
    expect(w.b, 720, 'a restart without a crash')
    check(p.settings()['cpu_clock']['value'] == 2, 'a restart without a crash: cpu_clock 2 kept')

    # the temperature (app/recovery.c recovery_thermal, board/qme200/tempmon.c plat_temp_panic)
    check(panic_count(w.b) == PANIC_95, 'the hardware panic armed at 95 C (count %d, want %d)' % (panic_count(w.b), PANIC_95))
    w.b.cpu_temp = 86.0
    w.b.run_ms(1500)
    expect(w.b, 720, 'at 86 C for 1.5 s: still on')
    w.b.run_ms(3000)
    expect(w.b, 600, 'at 86 C for 4.5 s: the overclock off')
    check(p.settings()['cpu_clock']['value'] == 0, 'at 86 C: cpu_clock 0')
    w.b.run_ms(2600)
    w.b.cpu_temp = 45.0
    p.set_settings({'cpu_clock': 4})
    w.b.run_ms(1500)
    expect(w.b, 816, 'chosen again once cool')
    w.b.run_ms(1200)

    # the panic reset the chip with 816 MHz chosen: SRC_SRSR TEMPSENSE_RST_B, no record; the die still hot
    w.b.regs[emu.SRC_SRSR] = w.b.regs.get(emu.SRC_SRSR, 0) | 0x100
    w = reboot(w, a.fw, elf, 'TEMP', temp=88.0)
    p = pedal(w)
    expect(w.b, 600, 'after the temperature panic', p.clocks()['core_hz'])
    check(p.settings()['cpu_clock']['value'] == 0, 'after the temperature panic: cpu_clock 0')
    check('cause 10' in p.clocks()['diag'], 'after the temperature panic: reported (cause 10)')
    w.b.run_ms(3000)
    check(panic_count(w.b) == 0, 'started at 88 C: the panic not armed yet (count %d)' % panic_count(w.b))
    w.b.cpu_temp = 79.0
    w.b.run_ms(2500)
    check(panic_count(w.b) == PANIC_95, 'cooled to 79 C: armed (count %d)' % panic_count(w.b))
    w.b.cpu_temp = 45.0
    check(not w.b.faults, 'no emulator faults %s' % (w.b.faults or ''))
    print('%d failed' % failed)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
