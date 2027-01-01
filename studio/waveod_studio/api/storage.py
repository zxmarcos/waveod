# Author: Matt Lalumiere
"""The pedal's memory: what it holds, what uses it, and what was deleted and can be put back (spec 004). The delete
operations of each kind keep their own names (erase, remove_modules, drum_empty, favorite_delete, theme_remove,
ir_delete, capture_delete); each saves a copy in the vault first."""
from waveod_studio import drums as D
from waveod_studio import favorites as F
from waveod_studio import irs
from waveod_studio import nam
from waveod_studio import pack
from waveod_studio import protocol as P
from waveod_studio import themes
from waveod_studio import vault
from waveod_studio import wvlib
from waveod_studio import wvpreset as WP
from waveod_studio.api.base import Host
from waveod_studio.api.errors import error_code
from waveod_studio.i18n import tr

PRESET_EMPTY = 2            # a place's origin when nothing is stored there
FAVORITES = 128


def _back(ok, name):
    """a write read back (FR-005)"""
    if not ok:
        raise P.PedalError(tr('py.vault_verify', name=name))


def _need(p):
    if p.info()['protocol'] < 34:
        raise P.PedalError(tr('py.theme_old'))


def _capture(p, slot):
    """(name, bytes) of what Clone slot `slot` holds of its own, None for an empty one or a factory capture"""
    got = pack._clone_data(p, [slot]).get(slot)
    if not got:
        return None
    data = got['data']
    return got['name'], data[:pack.NAM_BYTES] if nam.is_capture(data) else data


class StorageOps(Host):
    def memory(self):
        """what the pedal holds, by kind, each None when its firmware does not have it: dict(presets=dict(used, total),
        modules=dict(used, capacity (bytes), items=[dict(id, name, menu, size)]), irs=dict(total, items=[dict(slot,
        name, size)]), captures=dict(total, items=[dict(slot, name, kind)]), drums=dict(total, items=[dict(place,
        name, bpm)]), favorites=dict(total, items=[dict(key, name, menu)]), themes=dict(total, items=[dict(place,
        name)]), can_free: IRs and captures can be deleted (protocol 34)). Only what can be listed: a module that
        came with the update file is not one of them."""
        def go(p, prog):
            proto = p.info()['protocol']
            stored = p.presets()
            out = dict(presets=dict(used=sum(e['origin'] != PRESET_EMPTY for e in stored), total=len(stored)),
                       modules=None, irs=None, captures=None, drums=None, favorites=None, themes=None,
                       can_free=proto >= 32)
            if proto >= 5:
                lib = self._lib_now(p, prog)
                out['modules'] = dict(used=len(lib.pack()) if len(lib) else 0, capacity=p.library_info()['capacity'],
                                      items=[dict(id=m.id, name=m.name, menu=m.menu, size=len(m.elf)) for m in lib])
            out['irs'] = dict(total=irs.SLOTS, items=[dict(slot=i, name=s['name'], size=len(s['data']))
                                                      for i, s in enumerate(p.user_irs()) if s])
            if proto >= 6:
                clones = p.clones()
                out['captures'] = dict(total=len(clones), items=[
                    dict(slot=c['slot'], name=c['name'], kind=c['kind'])
                    for c in clones if c['kind'] != P.CLONE_EMPTY and (c['named'] or c['kind'] != P.CLONE_ORIGINAL)])
            if proto >= 7:
                d = p.drums()
                out['drums'] = dict(total=d['places'], items=[dict(place=s['place'], name=s['name'], bpm=s['bpm'])
                                                              for s in d['slots'] if s])
            if proto >= 17:
                out['favorites'] = dict(total=FAVORITES, items=[dict(key=f['key'], name=f['name'], menu=f['menu'])
                                                                for f in p.favorites()])
            if proto >= 32:
                out['themes'] = dict(total=themes.PLACES, items=[dict(place=t['place'], name=t['name'])
                                                                 for t in p.themes()])
            return out
        return self._long(tr('py.task_memory'), go, unit='KB')

    def memory_usage(self):
        """which presets and favorites use each item (scenes and the second mic included): dict(modules={id: who},
        irs={slot: who}, captures={slot: who}), who = dict(presets=[dict(index, label, name)], favorites=[name]).
        Reads every stored preset, so it takes a while."""
        def go(p, prog):
            ids = lambda menu: {e['id']: e['index'] for e in p.catalog(menu)}
            clone_ids, ir_ids, cabs = ids(pack.MENU_CLONE), ids(pack.MENU_IR), len(p.catalog(pack.MENU_CAB))
            out = dict(modules={}, irs={}, captures={})

            def who(group, key):
                return out[group].setdefault(key, dict(presets=[], favorites=[]))
            used = [e for e in p.presets() if e['origin'] != PRESET_EMPTY]
            for n, e in enumerate(used):
                prog(n, len(used))
                need = pack.needs(WP.Preset.decode(p.get(e['index'])[1]), ir_ids, clone_ids, cabs)
                at = dict(index=e['index'], label=WP.preset_label(e['index']), name=e['name'])
                for group, keys in (('modules', need['modules']), ('irs', need['irs']), ('captures', need['clones'])):
                    for key in keys:
                        who(group, key)['presets'].append(at)
            if p.info()['protocol'] >= 17:
                for f in p.favorites():
                    if f['menu'] == pack.MENU_CLONE and f['id'] in clone_ids:
                        who('captures', clone_ids[f['id']])['favorites'].append(f['name'])
                    elif f['menu'] == pack.MENU_IR and f['id'] in ir_ids:
                        who('irs', ir_ids[f['id']])['favorites'].append(f['name'])
                    elif pack.is_wv_id(f['id']):
                        who('modules', f['id'])['favorites'].append(f['name'])
            return out
        return self._long(tr('py.task_memory_use'), go)

    def ir_delete(self, slot):
        """empty user IR slot 0..19 (protocol 34), its content saved in the vault first and the slot read back"""
        slot = int(slot)

        def go(p):
            _need(p)
            held = p.user_irs()[slot] if 0 <= slot < irs.SLOTS else None
            if held is None:
                raise P.PedalError(tr('py.slot_empty', n=slot + 1))
            vault.save('ir', slot, held['name'], held['data'])
            p.delete_media(False, slot)
            _back(p.user_irs()[slot] is None, held['name'])
        self._call(go)

    def capture_delete(self, slot):
        """empty Clone slot 0..32 (protocol 34), its capture saved in the vault first and the slot read back. A
        factory capture has nothing of its own to delete."""
        slot = int(slot)

        def go(p):
            _need(p)
            held = _capture(p, slot) if 0 <= slot < irs.CLONE_SLOTS else None
            if held is None:
                raise P.PedalError(tr('py.slot_empty', n=slot + 1))
            name, data = held
            vault.save('capture', slot, name, data)
            p.delete_media(True, slot)
            _back(_capture(p, slot) is None, name)
        self._call(go)

    def vault_list(self):
        """the copies of what was deleted, newest first: [dict(id, kind: 'preset'|'module'|'drum'|'favorite'|'theme'|
        'ir'|'capture', place, name, size, created)]; needs no pedal"""
        return vault.items()

    def vault_restore(self, id):
        """a copy (vault_list) written back to the pedal and read back: to its old place, or to a free one when that is
        taken (nothing is overwritten); an IR or a capture only to its own slot, which presets name, and it is refused
        while that is taken. dict(kind, place). The copy stays."""
        meta, data = vault.load(str(id))
        kind, place, name = meta['kind'], meta['place'], meta['name']

        def go(p, prog):
            if kind == 'preset':
                return self._restore_preset(p, place, name, data)
            if kind == 'drum':
                return self._restore_drum(p, place, name, data)
            if kind == 'favorite':
                return self._restore_favorite(p, place, name, data)
            if kind == 'theme':
                return self._restore_theme(p, place, name, data)
            if kind in ('ir', 'capture'):
                return self._restore_media(p, kind, place, name, data)
            return self._restore_module(p, prog, name, data)
        try:
            return dict(kind=kind, place=self._long(tr('py.task_vault_restore'), go, unit='KB'))
        except wvlib.LibraryError as e:
            raise P.PedalError(tr('py.vault_module', name=name, error=error_code(e))) from None

    def _restore_preset(self, p, place, name, data):
        free = [e['index'] for e in p.presets() if e['origin'] == PRESET_EMPTY]
        if place not in free:
            if not free:
                raise P.PedalError(tr('py.vault_no_room', name=name))
            place = free[0]
        p.put(place, data)
        _back(p.get(place)[0] != PRESET_EMPTY, name)
        return place

    def _restore_drum(self, p, place, name, data):
        slots = p.drums()['slots']
        if slots[place] is not None:
            free = [i for i, s in enumerate(slots) if s is None]
            if not free:
                raise P.PedalError(tr('py.vault_no_room', name=name))
            place = free[0]
        if D.parse_record(data) is None:
            raise vault.VaultError(tr('py.vault_damaged', name=name))
        p.drum_put(place, data)
        _back(p.drum_get(place) == data, name)
        return place

    def _restore_favorite(self, p, place, name, data):
        F.decode(data)
        key = p.favorite_put(P.FAV_NEW if p.favorite_get(place) else place, data)
        _back(p.favorite_get(key) == data, name)
        return key

    def _restore_theme(self, p, place, name, data):
        _need(p)
        themes.unpack(data)
        taken = {t['place'] for t in p.themes()}
        if place in taken and p.theme(place) != data:
            free = [i for i in range(themes.PLACES) if i not in taken]
            if not free:
                raise P.PedalError(tr('py.vault_no_room', name=name))
            place = free[0]
        p.put_theme(place, data)
        _back(p.theme(place) == data, name)
        return place

    def _restore_media(self, p, kind, slot, name, data):
        if kind == 'ir':
            if p.user_irs()[slot] is not None:
                raise P.PedalError(tr('py.vault_slot_taken', n=slot + 1, name=name))
            p.write_ir(slot, name, data)
            got = p.user_irs()[slot]
            _back(got is not None and got['data'] == data, name)
        else:
            if _capture(p, slot) is not None:
                raise P.PedalError(tr('py.vault_slot_taken', n=slot + 1, name=name))
            p.write_clone(slot, name, data)
            got = _capture(p, slot)
            _back(got is not None and got[1][:len(data)] == data, name)
        return slot

    def _restore_module(self, p, prog, name, data):
        saved = next(iter(wvlib.Library.parse(data)))
        lib = self._lib_now(p, prog)
        if lib.find(saved.id):
            raise P.PedalError(tr('py.vault_installed', name=name))
        new = wvlib.Library(list(lib) + [saved])
        p.write_library(new.pack(), lambda d, t: prog(d // 1024, t // 1024))
        self._lib_cache = None
        _back(self._lib_now(p, prog).find(saved.id) is not None, name)
        return saved.id
