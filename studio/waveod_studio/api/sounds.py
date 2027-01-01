# Author: Matt Lalumiere
"""What the pedal can sound like: every model and parameter (catalog.py)."""
from waveod_studio import catalog as C
from waveod_studio.api.base import Host
from waveod_studio.api.errors import error_code
from waveod_studio.api.views import module_view
from waveod_studio.i18n import tr


class SoundOps(Host):
    def sound_catalog(self):
        """every model a block can be and its parameters (catalog.load). With a pedal connected, as that pedal has
        it (catalog.for_pedal: installed modules included, `pedal` True, `version` its firmware); without one, as
        shipped with Studio (`pedal` False). `firmware` is the version the shipped parameters come from."""
        cat = C.load()

        def go(p, prog):
            info = p.info()
            items = {m['menu']: p.catalog(m['menu']) for m in cat['menus']}
            modules = [module_view(m) for m in self._lib_now(p, prog)] if info['protocol'] >= 5 else []
            return dict(C.for_pedal(cat, items, modules), pedal=True, version=info['version'])
        try:
            return self._long(tr('py.task_lib_read'), go, unit='KB')
        except RuntimeError as e:
            if error_code(e) != 'py.pedal_disconnected':
                raise
            return dict(cat, pedal=False, version='', unknown=[])
