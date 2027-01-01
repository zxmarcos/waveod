"""The file dialogs' filters."""
from waveod_studio.i18n import tr

# the file dialogs' filters: (label's key, patterns) per kind; pywebview takes only letters, digits and spaces
# before '(' (file_types() makes the texts, in the language of the moment)
FILES = dict(
    preset=(('py.file_preset', '*.wvp'),),
    export=(('py.file_pack', '*.wvpack'), ('py.file_preset', '*.wvp')),
    import_=(('py.file_import_any', '*.wvpack;*.wvp;*.prst'), ('py.file_pack', '*.wvpack'), ('py.file_preset', '*.wvp'),
             ('py.file_native', '*.prst')),
    backup=(('py.file_backup', '*.wvbak'),),
    firmware=(('py.file_firmware', '*.bin'),),
    nam=(('py.file_nam_any', '*.nam;*.tone;*.clo'), ('py.file_nam', '*.nam'), ('py.file_clone', '*.tone;*.clo')),
    module=(('py.file_module', '*.wvfx;*.elf'), ('py.file_fx_package', '*.wvfx'), ('py.file_module_elf', '*.elf')),
    bench=(('py.file_bench_any', '*.elf;*.c'), ('py.file_bench_elf', '*.elf'), ('py.file_bench_c', '*.c')),
    dump=(('py.file_dump', '*.bin'),),
    ir=(('py.file_ir', '*.wav'),),
    midi=(('py.file_midi', '*.mid;*.midi'), ('py.file_all', '*.*')),
    favorites=(('py.file_favorites', '*.wvfav'),),
    theme=(('py.file_theme', '*.wvtheme'),),
)


def file_types(kind):
    """a file dialog's filters for pywebview: ('waveod preset (*.wvp)', ...)"""
    return tuple('%s (%s)' % (tr(key), pattern) for key, pattern in FILES[kind])
