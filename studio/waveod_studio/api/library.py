"""Effect modules: the pedal's library (protocol 5) and the community's (wvlib)."""
import io
import os
from waveod_studio import editors as ED
from waveod_studio import vault
from waveod_studio import wvfxpkg as FXP
from waveod_studio import wvlib as WL
from waveod_studio import wvstore
from waveod_studio.api.base import Host
from waveod_studio.api.files import file_types
from waveod_studio.api.views import module_view
from waveod_studio.i18n import tr


class LibraryOps(Host):
    def library(self):
        """the effect modules on the pedal: dict(capacity, used (bytes of the packed library), modules=[...])"""
        self._lib_cache = None                      # the screen asks for it: read it from the pedal
        return self._long(tr('py.task_lib_read'), lambda p, prog: self._library(p, prog), unit='KB')

    def wvlib_list(self, q='', menu=''):
        """the community library's effects (wvstore.list_effects, normalised): dict(total, menus, items). Network
        only: it never touches the pedal, so it does not wait for the port's lock."""
        try:
            return wvstore.list_effects(q=str(q or ''), menu=str(menu or ''))
        except wvstore.StoreError as e:
            raise RuntimeError(str(e)) from None

    def wvlib_preview(self, slug, file=''):
        """an effect of the library, checked the way the pedal checks it (wvlib.describe), nothing written: the
        module's view plus slug, file (its name in the library), source (the library's mark) and error (why the
        ELF is unusable, and then the rest is absent)"""
        slug = str(slug)
        name = str(file or '') or '%s.elf' % slug
        try:
            elf = wvstore.download(slug)
        except wvstore.StoreError as e:
            return dict(slug=slug, file=name, error=str(e))
        try:
            m = WL.describe(elf)
        except WL.LibraryError as e:
            return dict(slug=slug, file=name, error=str(e))
        self._remember(slug, elf)
        return dict(module_view(m), slug=slug, file=name, source='wvlib', error='', fate=self._fate(m))

    def wvlib_install(self, slug):
        """the library's effect in the pedal's library (one with the same id is replaced), from the last preview
        or downloaded again: dict(library, module)"""
        slug = str(slug)
        try:
            elf = self._wvlib.get(slug)
            if elf is None:
                elf = wvstore.download(slug)
            m = WL.describe(elf)
        except wvstore.StoreError as e:
            raise RuntimeError(str(e)) from None
        except WL.LibraryError as e:
            raise RuntimeError(str(e)) from None
        self._remember(slug, elf)
        return dict(library=self._install_elfs([elf]), module=module_view(m))

    def _remember(self, slug, elf):
        """keep the last four ELFs previewed: the one already there is refreshed, the oldest is dropped"""
        self._wvlib.pop(slug, None)
        self._wvlib[slug] = elf
        while len(self._wvlib) > 4:
            self._wvlib.pop(next(iter(self._wvlib)))

    def pick_modules(self):
        """effect packages (.wvfx) and module files (.elf) the user picks, read: [dict(path, file, ...module, error,
        fate, package)] or None when cancelled. fate: what installing it does to the pedal's module of the same id
        (wvfxpkg.fate; '' when the library was not read); package: what a package says of itself, None for an .elf"""
        paths = self._ask_path(False, file_types('module'), 'modules', many=True)
        if not paths:
            return None
        out, ids = [], {}
        self._picked = {}
        for path in paths:
            name = os.path.basename(path)
            try:
                elf, pk = self._read_module(path)
                m = pk.module if pk else WL.describe(elf)
                WL.check_protocol(m, (self._info or {}).get('protocol'))
                if m.id in ids:
                    raise RuntimeError(tr('py.fx_twice', file=ids[m.id]))
            except (OSError, RuntimeError, WL.LibraryError) as e:
                out.append(dict(path=path, file=name, error=str(e)))
                continue
            ids[m.id] = name
            self._picked[path] = (elf, pk)
            out.append(dict(module_view(m), path=path, file=name, error='', fate=self._fate(m),
                            package=self._package_view(pk) if pk else None))
        return out

    def _read_module(self, path):
        """a file to install: (its module's ELF, its package or None). RuntimeError when it is a package that does not
        read."""
        with open(path, 'rb') as f:
            data = f.read(FXP.MAX_FILE + 1)
        if data[:4] == b'\x7fELF' or not (data[:2] == b'PK' or path.lower().endswith(FXP.EXT)):
            return data, None
        try:
            pk = FXP.read(io.BytesIO(data))
        except FXP.PackageError as e:
            raise RuntimeError(tr('py.fx_package', error=str(e))) from None
        return pk.elf, pk

    def _package_view(self, pk):
        """what a package says of itself, as the confirmation shows it. editor: {kinds {kind: abi}, runs (not on
        macOS)} of its editors for the Studio, or None"""
        man, kinds = pk.manifest, self._kinds(pk)
        d = man.get('description') or {}
        return dict(author=man.get('author', ''), license=man.get('license', ''),
                    description=d if isinstance(d, dict) else {'en': d},
                    editor=dict(kinds=kinds, runs=self._package_editors()) if kinds else None)

    @staticmethod
    def _kinds(pk):
        return {e['kind']: e['abi'] for e in pk.editors}

    def _fate(self, m):
        """what installing module `m` does, against the library last read; '' when there is none"""
        if self._lib_cache is None:
            return ''
        old = self._lib_cache[1].find(m.id)
        return FXP.fate(m.elf, old.elf if old else None)

    def install_modules(self, paths):
        """packages and module files added to the pedal's library (one with the same id is replaced), as pick_modules()
        read them; then the packages' editors into the data folder. The library afterwards, with notes: [text], what
        the user should know of an editor that was not kept"""
        files = []
        for path in paths:
            files.append(self._picked.get(path) or self._read_module(path))
        lib = self._install_elfs([elf for elf, _ in files])
        self._picked = {}
        return dict(lib, notes=[n for n in (self._keep_editor(pk) for _, pk in files if pk) if n])

    def _keep_editor(self, pk):
        """the editors of a package just installed, on this computer; one an earlier release left goes when this one
        has none of its kind. A text when one was not kept: the module is on the pedal all the same."""
        root, note = os.path.join(self._log_dir(), 'editors'), ''
        info = {k: pk.manifest[k] for k in FXP.INFO if k in pk.manifest}
        try:
            ED.remove(root, pk.uid, [k for k in ED.KINDS if k not in self._kinds(pk)])
            for e in pk.editors if self._package_editors() else ():
                if not ED.install(root, pk.uid, pk.release, pk.module.id, len(pk.module.params), e, info):
                    note = tr('py.fx_editor_own', name=pk.module.name, folder=ED.place(root, pk.uid, e['kind']))
        except (OSError, ED.EditorError) as e:
            return tr('py.fx_editor_lost', name=pk.module.name, error=str(e))
        return note

    def _drop_editors(self, uids):
        """the editors packages left for modules that are not on the pedal any more"""
        for uid in uids:
            try:
                ED.remove(os.path.join(self._log_dir(), 'editors'), uid)
            except OSError:
                pass                                # it stays: a block of another uid does not get it

    def _install_elfs(self, elfs):
        """module ELFs added to the pedal's library (one with the same id is replaced); the library afterwards. Nothing
        is written when the pedal has them all."""
        gone = []

        def go(p, prog):
            lib = WL.Library(list(self._lib_now(p, prog)))      # (the one last read stays, should this fail)
            changed = False
            for elf in elfs:
                try:                                # refused before anything is written
                    m = WL.describe(elf)
                    old, new = lib.find(m.id), FXP.origin(elf)
                    if old and (old.elf == elf or new is None and FXP.body(old.elf) == FXP.body(elf)):
                        continue                    # there already, perhaps with a note of its origin this one lacks
                    WL.check_protocol(lib.add(elf), (self._info or {}).get('protocol'))
                except WL.LibraryError as e:
                    raise RuntimeError(str(e)) from None
                changed = True
                was = FXP.origin(old.elf) if old else None
                if was and (new is None or was[0] != new[0]):
                    gone.append(was[0])
            if not changed:
                return self._library(p)
            p.write_library(lib.pack(), lambda d, t: prog(d // 1024, t // 1024))
            return self._written(p, lib)
        r = self._long(tr('py.task_lib_write'), go, unit='KB')
        self._drop_editors(gone)
        return r

    def remove_modules(self, ids):
        """modules taken out of the pedal's library, and the editors their packages left here; the library
        afterwards"""
        ids = [int(i) for i in ids]
        gone = []

        def go(p, prog):
            lib = self._lib_now(p, prog)
            for m in [m for m in (lib.find(i) for i in ids) if m]:      # every copy before any removal
                vault.save('module', m.id, m.name, WL.Library([m]).pack())
            lib = WL.Library(list(lib))                 # the one last read stays as the pedal has it
            for i in ids:
                m = lib.find(i)
                was = FXP.origin(m.elf) if m else None
                if was:
                    gone.append(was[0])
                lib.remove(i)
            p.write_library(lib.pack(), lambda d, t: prog(d // 1024, t // 1024))
            return self._written(p, lib)
        r = self._long(tr('py.task_lib_write'), go, unit='KB')
        self._drop_editors(gone)
        return r

    def _lib_now(self, p, prog=None):
        """the pedal's library: the one last read while the pedal still has it (same size and crc), else read"""
        info = p.library_info()
        c = self._lib_cache
        if c and c[0] == (info['total'], info['crc']):
            return c[1]
        lib = p.library((lambda d, t: prog(d // 1024, t // 1024)) if prog else None)
        self._lib_cache = ((info['total'], info['crc']), lib)
        return lib

    def _written(self, p, lib):
        # what was just written is the library now: no need to read it back
        info = p.library_info()
        self._lib_cache = ((info['total'], info['crc']), lib)
        return self._library(p)

    def _library(self, p, prog=None):
        lib = self._lib_now(p, prog)
        info = p.library_info()
        return dict(capacity=info['capacity'], used=len(lib.pack()) if len(lib) else 0,
                    modules=[module_view(m) for m in lib])
