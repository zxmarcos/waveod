# Author: Matt Lalumiere
"""Custom themes (spec 005): made and edited in Studio, kept as files, put on the pedal and taken off it (protocol
32). The pedal stores, lists, shows and selects them and has no editor of its own (FR-008)."""
import base64

from waveod_studio import protocol as P
from waveod_studio import themes as T
from waveod_studio import vault
from waveod_studio.api.base import Host
from waveod_studio.api.files import file_types
from waveod_studio.i18n import tr

PROTOCOL = 34
FILE_MAX = 100_000


def _need(p):
    if p.info()['protocol'] < PROTOCOL:
        raise P.PedalError(tr('py.theme_old'))


def _place(place):
    place = int(place)
    if not 0 <= place < T.PLACES:
        raise P.PedalError(tr('py.theme_failed', error=place))
    return place


class ThemeOps(Host):
    def theme_palettes(self):
        """what a theme is made of: dict(roles=[names], menus=[names], themes=[the built-ins: dict(id, roles,
        bright, dim, ink, edge)]), the colours as '#rrggbb'; needs no pedal"""
        return T.builtin()

    def theme_problems(self, theme):
        """the colour pairs of `theme` that are hard to read: [dict(what, group, ratio, need)]"""
        return T.problems(dict(theme, name='x'))        # a name is asked for when it is kept

    def theme_derive(self, theme):
        """`theme` rebuilt from its own ground, surface, text and accent colours (and hues): every other colour mixed
        from them, text kept readable"""
        t = T.check(dict(theme, name=str(theme.get('name') or '').strip() or 'x'))
        c = {r: int(t['roles'][i][1:], 16) for i, r in enumerate(T.builtin()['roles'])}
        hues = [int(v[1:], 16) for v in t['ink']]
        out = T.derive(t['name'], c['bg'], c['surface'], c['primary'], c['accent'],
                       hues=hues if hues[0] else (), outline=int(t['edge'][0][1:], 16) != 0, author=t['author'])
        return dict(out, name=str(theme.get('name') or ''))

    def theme_open(self):
        """a .wvtheme file chosen in a dialog; the theme, None when cancelled"""
        path = self._ask_path(False, file_types('theme'), 'theme')
        if not path:
            return None
        try:
            with open(path, 'rb') as f:
                return T.from_file(f.read(FILE_MAX).decode('utf-8'))
        except (OSError, UnicodeDecodeError):
            raise T.ThemeError(tr('py.theme_bad')) from None

    def theme_save(self, theme):
        """`theme` into a .wvtheme file chosen in a dialog; the path, None when cancelled"""
        text = T.to_file(theme)
        name = ''.join(c for c in T.check(theme)['name'] if c not in '\\/:*?"<>|').strip() or 'theme'
        path = self._ask_path(True, file_types('theme'), 'theme', name + '.wvtheme')
        if not path:
            return None
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        return path

    def theme_pedal(self):
        """the pedal's themes: dict(supported, places=8, chosen (its Theme setting: 0..6, or 128 + place),
        themes=[dict(place, base, name)]); supported False (the rest empty) on a firmware without them"""
        def go(p):
            if p.info()['protocol'] < PROTOCOL:
                return dict(supported=False, places=T.PLACES, chosen=0, themes=[])
            return self._themes_of(p)
        return self._call(go)

    def _themes_of(self, p):
        return dict(supported=True, places=T.PLACES, chosen=int(p.settings()['theme']['value']), themes=p.themes())

    def theme_read(self, place):
        """the theme stored in `place`, to be edited"""
        place = _place(place)

        def go(p):
            _need(p)
            data = p.theme(place)
            if data is None:
                raise P.PedalError(tr('py.theme_gone'))
            return T.from_record(data)
        return self._call(go)

    def theme_install(self, theme, place):
        """store `theme` in place 0..7 of the pedal and read it back; what the place held is saved in the vault
        first. theme_pedal() afterwards."""
        data, name, place = T.record(theme), T.check(theme)['name'], _place(place)

        def go(p):
            _need(p)
            old = p.theme(place)
            if old is not None and old != data:
                vault.save('theme', place, T.unpack(old)[0], old)
            p.put_theme(place, data)
            if p.theme(place) != data:
                raise P.PedalError(tr('py.vault_verify', name=name))
            return self._themes_of(p)
        return self._call(go)

    def theme_remove(self, place):
        """take the theme of `place` off the pedal (a copy goes to the vault first); if it was the one in use the
        pedal shows Dark. theme_pedal() afterwards."""
        place = _place(place)

        def go(p):
            _need(p)
            old = p.theme(place)
            if old is not None:
                chosen = int(p.settings()['theme']['value'])
                vault.save('theme', place, T.unpack(old)[0], old)
                p.put_theme(place, b'')
                if chosen == T.FIRST + place:
                    p.set_settings(dict(theme=0))
            return self._themes_of(p)
        return self._call(go)

    def theme_use(self, value):
        """set the pedal's Theme setting: 0..6 a built-in, 128 + place a stored one. theme_pedal() afterwards."""
        value = int(value)

        def go(p):
            _need(p)
            p.set_settings(dict(theme=value))
            return self._themes_of(p)
        return self._call(go)

    def theme_preview(self, theme):
        """show `theme` on the pedal's screen without storing it; it lasts 30 s unless sent again"""
        data = T.record(dict(theme, name=str(theme.get('name') or '').strip() or 'Preview'))

        def go(p):
            _need(p)
            p.show_theme(data)
        self._call(go)

    def theme_picture(self):
        """the pedal's screen as it is now (protocol 15): dict(width=480, height=272, data=base64 of the pixels, 4
        bytes each: blue, green, red, 0)"""
        def go(p):
            return dict(width=P.SCREEN_W, height=P.SCREEN_H, data=base64.b64encode(p.screen()).decode('ascii'))
        return self._call(go)

    def theme_preview_end(self):
        """the pedal's screen back to its own theme"""
        def go(p):
            if p.info()['protocol'] >= PROTOCOL:
                p.show_theme()
        self._call(go)
