"""Favorites (protocol 17, favorites.py) and the block clipboard (protocol 19)."""
import os
from waveod_studio import favorites as FV
from waveod_studio import protocol as P
from waveod_studio import vault
from waveod_studio.api.base import Host
from waveod_studio.api.files import file_types
from waveod_studio.i18n import tr


class FavoriteOps(Host):
    def favorites(self):
        """the pedal's favorites in its order: [dict(key, name, default, menu, index, id, missing)]"""
        return self._call(lambda p: p.favorites())

    def favorite_save(self, slot, name, key=None):
        """the edited preset's block in `slot` as a favorite named `name`: a new one, or over favorite `key` (its
        default mark kept when it is the same model); the favorites afterwards"""
        s, k = int(slot), None if key is None or int(key) < 0 else int(key)

        def go(p):
            rec = p.favorite_of(s, name)
            if k is not None:
                old = p.favorite_get(k)
                if old:
                    o, n = FV.decode(old), FV.decode(rec)
                    if o['default'] and (o['menu'], o['id']) == (n['menu'], n['id']):
                        n['default'] = True
                        rec = FV.encode(n)
            p.favorite_put(P.FAV_NEW if k is None else k, rec)
            return p.favorites()
        return self._call(go)

    def _favorite_edit(self, key, change):
        k = int(key)

        def go(p):
            rec = p.favorite_get(k)
            if not rec:
                raise RuntimeError(tr('py.fav_gone'))
            f = FV.decode(rec)
            change(f)
            p.favorite_put(k, FV.encode(f))
            return p.favorites()
        return self._call(go)

    def favorite_rename(self, key, name):
        """favorite `key` named `name`; the favorites afterwards"""
        return self._favorite_edit(key, lambda f: f.update(name=str(name).strip()))

    def favorite_default(self, key, on):
        """favorite `key` its model's default (the model's other one loses the mark) or not; the favorites"""
        return self._favorite_edit(key, lambda f: f.update(default=bool(on)))

    def favorite_delete(self, key):
        """favorite `key` removed; the favorites afterwards"""
        k = int(key)

        def go(p):
            rec = p.favorite_get(k)
            if rec:
                vault.save('favorite', k, FV.decode(rec)['name'], rec)
            p.favorite_put(k, b'')
            return p.favorites()
        return self._call(go)

    def favorite_apply(self, key, slot=-1, cell=-1):
        """favorite `key` into the block in `slot`, or a new block in the empty `cell`; the block's slot"""
        k, s, c = int(key), int(slot), int(cell)
        return self._call(lambda p: p.favorite_apply(k, s, c))

    def block_copy(self, slot):
        """the edited preset's block in `slot` onto the clipboard, as the pedal writes a favorite of it (its model and
        every knob word, by parameter name) but not stored; dict(menu, index, id) of the model"""
        s = int(slot)

        def go(p):
            rec = p.favorite_of(s, 'CLIPBOARD')
            f = FV.decode(rec)
            self._clip = rec
            return dict(menu=f['menu'], index=f['index'], id=f['id'])
        return self._call(go)

    def block_paste(self, slot=-1, cell=-1):
        """the clipboard's block over the block in `slot`, or as a new block in the empty `cell`: the pedal finds the
        model by its id and puts the values back as the block's (never a scene's); the block's slot"""
        if not self._clip:
            raise RuntimeError(tr('py.clip_empty'))
        rec, s, c = self._clip, int(slot), int(cell)
        return self._call(lambda p: p.apply_record(rec, s, c))

    def favorite_export(self, keys):
        """favorites `keys` into a .wvfav file the user picks: dict(file, count) or None"""
        ks = [int(k) for k in keys]
        if not ks:
            return None
        favs = self._call(lambda p: [FV.decode(r) for r in (p.favorite_get(k) for k in ks) if r])
        name = favs[0]['name'] if len(favs) == 1 else 'favoritos'
        path = self._ask_path(True, file_types('favorites'), 'favorites', name=name + FV.EXT)
        if not path:
            return None
        if not path.lower().endswith(FV.EXT):
            path += FV.EXT
        with open(path, 'wb') as f:
            f.write(FV.file_bytes(favs))
        return dict(file=os.path.basename(path), count=len(favs))

    def favorite_import(self):
        """the favorites of a .wvfav file the user picks, added to the pedal's (a name already used gets a number
        after it): dict(file, added, favorites) or None"""
        path = self._ask_path(False, file_types('favorites'), 'favorites')
        if not path:
            return None
        try:
            with open(path, 'rb') as f:
                favs = FV.read_file(f.read())
        except (OSError, FV.FavoriteError) as e:
            raise RuntimeError(tr('py.file_unusable', file=os.path.basename(path), error=e)) from None

        def go(p):
            names = {f['name'] for f in p.favorites()}
            for f in favs:
                base, n = f['name'].strip()[:FV.NAME_LEN], 2
                while f['name'] in names:
                    tail = ' %d' % n
                    f['name'] = base[:FV.NAME_LEN - len(tail)] + tail
                    n += 1
                names.add(f['name'])
                p.favorite_put(P.FAV_NEW, FV.encode(f))
            return p.favorites()
        got = self._call(go)
        return dict(file=os.path.basename(path), added=len(favs), favorites=got)
