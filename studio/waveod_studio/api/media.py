"""What goes into the pedal's slots: NAM and Clone captures (protocol 6) and user IRs."""
import json
import os
import struct
import time
from waveod_studio import clonecap as CC
from waveod_studio import clonefit as CF
from waveod_studio import irs as IRS
from waveod_studio import nam as NAM
from waveod_studio import protocol as P
from waveod_studio.api.base import Host
from waveod_studio.api.files import file_types
from waveod_studio.api.views import nam_arch
from waveod_studio.i18n import tr


class MediaOps(Host):
    def clones(self):
        """the Clone slots (33; 20 or 10 on earlier firmware): [dict(slot, kind, kind_text, named, name,
        sample_rate?, loudness?, crc?)]"""
        return [dict(s, kind_text=P.CLONE_KINDS.get(s['kind'], '?')) for s in self._call(lambda p: p.clones())]

    def pick_nam(self):
        """a .nam or a Clone capture file the user picks, checked: what nam_preview / capture_preview gives, or None
        when cancelled"""
        path = self._ask_path(False, file_types('nam'), 'nam')
        if not path:
            return None
        return self.capture_preview(path) if path.lower().endswith(('.tone', '.clo')) else self.nam_preview(path)

    def capture_preview(self, path):
        """what a Clone capture file (.tone, .clo) brings (nothing written; clonecap.py): dict(path, file, name,
        capture=True, ir1, ir2 (taps in the file), kept (IR 2's taps the slot keeps), levels (brought to the pedal's
        levels), cab (IR 2 holds a cabinet)) and the fields a .nam's preview has (arch: the kind in words)"""
        data = CC.load(path)
        return dict(path=path, file=os.path.basename(path), name=CC.default_name(path), capture=True,
                    arch=tr('py.clonecap_arch'), lite=False, convert=False, sample_rate=44100.0, loudness=None,
                    weights=0, bytes=CC.STORED, rate48=False, **CC.info(data))

    def write_capture(self, slot, path, name):
        """a Clone capture file stored in Clone slot `slot` under `name` for the long IR 2 Clone (clonecap.py); it
        replaces what the slot held. The slots afterwards."""
        i = int(slot)
        data = CC.slot_data(CC.load(path))
        nm = str(name).strip()[:16] or CC.default_name(path)

        def go(p):
            p.write_clone(i, nm, data)
            return p.clones()
        return [dict(s, kind_text=P.CLONE_KINDS.get(s['kind'], '?')) for s in self._call(go)]

    def nam_preview(self, path):
        """what a .nam brings (nothing written): dict(path, file, name, arch (the network, in words), sample_rate,
        loudness, lite: it holds the A2-Lite network the NAM engine runs (then weights, bytes, rate48: trained at
        48 kHz, so it may run resampled or at the pedal's 44.1 kHz), convert: it can be converted for the original's
        Clone (the converter is built), di: the reference that conversion would use ('editor' or 'builtin'))"""
        try:
            m = NAM.load(path)
        except json.JSONDecodeError:
            raise RuntimeError(tr('py.nam_not_json', file=os.path.basename(path))) from None
        except (OSError, ValueError) as e:
            raise RuntimeError(tr('py.file_unusable', file=os.path.basename(path), error=e)) from None
        if not isinstance(m, dict) or 'architecture' not in m:
            raise RuntimeError(tr('py.nam_no_arch', file=os.path.basename(path)))
        base = dict(path=path, file=os.path.basename(path), name=NAM.default_name(path), arch=nam_arch(m),
                    convert=CF.exe() is not None, di='editor' if CF.editor_di() else 'builtin')
        meta = m.get('metadata') or {}
        try:
            _, info = NAM.capture(path, m=m)
        except ValueError:
            fs = float(m.get('sample_rate') or 48000)
            return dict(base, lite=False, sample_rate=fs, loudness=meta.get('loudness'), weights=0, bytes=0,
                        rate48=False)
        return dict(base, lite=True, **info, rate48=47000 < info['sample_rate'] < 49000)

    def write_clone_fit(self, slot, path, name):
        """a .nam converted for the original's Clone (clonefit.py: the model renders the reference DI, the Clone
        model is fitted to it; progress() counts the steps) and stored in Clone slot `slot` under `name`, replacing
        what it held. The slots afterwards."""
        i = int(slot)
        nm = str(name).strip()[:NAM.NAME_MAX] or NAM.default_name(path)
        label = tr('py.task_clone_fit', file=os.path.basename(path))

        def prog(done, total):
            self._progress = dict(label=label, done=done, total=total, unit=tr('py.unit_steps'))
        prog(0, CF.STEPS)
        try:
            data = CF.convert(path, prog)                  # minutes at most; the pedal is free meanwhile
        finally:
            self._progress = None

        def go(p):
            p.write_clone(i, nm, data[:CF.STORED])
            return p.clones()
        return [dict(s, kind_text=P.CLONE_KINDS.get(s['kind'], '?')) for s in self._call(go)]

    def write_nam(self, slot, path, name, native=False):
        """a .nam's A2-Lite network stored in Clone slot `slot` under `name` (native: a 48 kHz capture runs at
        44.1 kHz); it replaces what the slot held. The slots afterwards."""
        i = int(slot)
        data, _ = NAM.capture(path, native_rate=bool(native))
        nm = str(name).strip()[:NAM.NAME_MAX] or NAM.default_name(path)

        def go(p):
            p.write_clone(i, nm, data)
            return p.clones()
        return [dict(s, kind_text=P.CLONE_KINDS.get(s['kind'], '?')) for s in self._call(go)]

    def irs(self):
        """the 20 user IR slots: dict(slot, name, used, samples (1024 floats, or None when empty)); the data comes
        from the pedal's flash"""
        def go(p):
            return p.ir_names(), p.user_irs()
        names, slots = self._call(go)
        return [dict(slot=i, name=(slots[i] or {}).get('name') or names[i], used=slots[i] is not None,
                     samples=[round(v, 6) for v in IRS.unpack(slots[i]['data'])] if slots[i] else None)
                for i in range(IRS.SLOTS)]

    def pick_ir(self):
        """a .wav the user picks, converted as the slot would hold it (ir_preview), or None when cancelled"""
        path = self._ask_path(False, file_types('ir'), 'irs')
        return self.ir_preview(path, False) if path else None

    def ir_preview(self, path, normalize=False):
        """a .wav as a slot would hold it: dict(path, file, name, samples, and what was done: irs.convert)"""
        try:
            x, info = IRS.convert(path, bool(normalize))
        except (ValueError, OSError, struct.error) as e:
            raise RuntimeError('%s: %s' % (os.path.basename(path), e)) from None
        return dict(info, path=path, file=os.path.basename(path), name=IRS.default_name(path),
                    samples=[round(v, 6) for v in x])

    def write_ir(self, slot, path, name, normalize=False):
        """a .wav into user IR slot `slot` under `name` (the slot's IR is replaced); the slots afterwards"""
        x, _ = IRS.convert(path, bool(normalize))
        data = IRS.pack(x)
        n = str(name).strip()[:IRS.NAME_MAX] or IRS.default_name(path)
        self._call(lambda p: p.write_ir(int(slot), n, data))
        return self.irs()

    def rename_ir(self, slot, name):
        """a slot under a new name; the 20 names afterwards"""
        n = str(name).strip()[:IRS.NAME_MAX]
        if not n:
            raise RuntimeError(tr('py.name_empty'))

        def go(p):
            p.rename_ir(int(slot), n)
            time.sleep(0.15)                        # no answer: the names again once it is stored
            return p.ir_names()
        return self._call(go)
