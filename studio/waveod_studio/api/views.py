"""How the page sees things that more than one subject shows."""
from waveod_studio import wvfxpkg as FXP
from waveod_studio.i18n import tr


def module_view(m):
    """an effect module (wvlib.Module) as the effects screen shows it; uid and release '' when it does not say them"""
    uid, release = FXP.origin(m.elf) or ('', '')
    return dict(uid=uid, release=release, id=m.id, hex='%08X' % m.id, menu=m.menu, name=m.name, category=m.category, flags=m.flags,
                state=m.state, buffer=m.buffer, size=len(m.elf), problem=m.problem, abi=m.abi, screen=FXP.has_screen(m.elf),
                params=[dict(name=q['name'] or '', min=q['min'], max=q['max'], step=q['step'], default=q['default'],
                             unit=q['unit'] or '', options=q['options'] or [], knob=q['knob'], sync=bool(q['sync']))
                        for q in m.params])


def nam_arch(m):
    """a .nam's network in words: 'WaveNet A1 (16 / 8 channels)', 'A2 (SlimmableContainer)', 'LSTM', ..."""
    arch = str(m.get('architecture', '?'))
    cfg = m.get('config') or {}
    if arch == 'SlimmableContainer':
        return 'A2 (SlimmableContainer)'
    if arch == 'WaveNet':
        layers = cfg.get('layers') or []
        ch = [l.get('channels') for l in layers if isinstance(l, dict)]
        if ch:
            kind = 'A1' if ch == [16, 8] else 'A2' if len(ch) == 1 else ''
            return tr('py.nam_wavenet', kind=kind, channels=' / '.join(str(c) for c in ch)).replace('  ', ' ')
    return arch
