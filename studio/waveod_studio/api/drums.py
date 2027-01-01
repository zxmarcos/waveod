"""The pedal's own drum patterns (MEUS RITMOS, protocol 7)."""
import os
from waveod_studio import drums as D
from waveod_studio import vault
from waveod_studio.api.base import Host
from waveod_studio.api.files import file_types
from waveod_studio.i18n import tr


class DrumOps(Host):
    def drums(self):
        """the 20 places: dict(places, sounds, max_events, playing_place, playing, slots=[None or dict])"""
        return self._call(lambda p: p.drums())

    def drum_pattern(self, place):
        """what a stored place plays, for its roll: dict(name, once, bpm, events, hits, length)"""
        i = int(place)
        r = D.parse_record(self._call(lambda p: p.drum_get(i)))
        if r is None:
            raise RuntimeError(tr('py.drum_unreadable', n=i + 1))
        out = D.roll(r['events'])
        out.update(name=r['name'], once=r['once'], bpm=r['bpm'], events=len(r['events']))
        return out

    def pick_midi(self):
        """a MIDI file the user picks, converted with the defaults: dict(path, file, ...summary) or None"""
        path = self._ask_path(False, file_types('midi'), 'midi')
        if not path:
            return None
        return self.midi_preview(path)

    def midi_preview(self, path, kit='acustico', once=False):
        """the pattern a MIDI file gives with that kit and ending (drums.summary), nothing written"""
        try:
            with open(path, 'rb') as f:
                data = f.read()
            pat = D.convert(data, kit=kit, once=bool(once), name=D.name_from_path(path))
        except (OSError, D.MidiError) as e:
            raise RuntimeError(tr('py.file_unusable', file=os.path.basename(path), error=e)) from None
        return dict(path=path, file=os.path.basename(path), **D.summary(pat))

    def drum_import(self, place, path, name, kit='acustico', once=False):
        """a MIDI file converted and stored in place; the places afterwards"""
        i = int(place)
        with open(path, 'rb') as f:
            data = f.read()
        try:
            pat = D.convert(data, kit=kit, once=bool(once), name=name)
        except D.MidiError as e:
            raise RuntimeError(str(e)) from None
        rec = D.record(pat, name)

        def go(p):
            p.drum_put(i, rec)
            return p.drums()
        return self._call(go)

    def drum_rename(self, place, name):
        """the pattern of `place` under a new name; the places afterwards"""
        i = int(place)

        def go(p):
            p.drum_put(i, D.renamed(p.drum_get(i), name))
            return p.drums()
        return self._call(go)

    def drum_empty(self, place):
        """the pattern of `place` removed; the places afterwards"""
        i = int(place)

        def go(p):
            rec = p.drum_get(i)
            if rec:
                vault.save('drum', i, (D.parse_record(rec) or {}).get('name', ''), rec)
            p.drum_put(i, b'')
            return p.drums()
        return self._call(go)

    def drum_play(self, place, on=True):
        """place (None: the bank's pattern) chosen, the drum machine started or stopped; the places afterwards"""
        i = None if place is None else int(place)

        def go(p):
            p.drum_play(i, bool(on))
            return p.drums()
        return self._call(go)
