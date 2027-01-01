"""waveod Studio as an app (tools/package_studio.py): the interface in its own window, no console, no
Python needed on the machine. `python -m waveod_studio --web` is the same app from the sources."""
import os
import sys
import traceback

# A zip downloaded from the internet carries the Mark of the Web (the NTFS stream Zone.Identifier) and Windows'
# own extractor copies it onto every file. .NET Framework then refuses to load the managed DLLs the window needs
# (pythonnet's Python.Runtime.dll, WebView2's): pythonnet reports it only as "Failed to resolve
# Python.Runtime.Loader.Initialize". The marks sit on the user's own files, so removing them needs no rights.
MARKS = ('python.runtime', 'pythonnet', 'clr_loader', '0x80131515')     # 0x80131515: the zone refusal's HRESULT


def unblock(root):
    for folder, _dirs, files in os.walk(root):
        for f in files:
            if f.lower().endswith('.dll'):
                try:
                    os.remove(os.path.join(folder, f) + ':Zone.Identifier')
                except OSError:                     # no mark, or a folder the user cannot write
                    pass


def windows_language():
    """the Windows display language as a tag like pt-BR (the locale module gives names like Portuguese_Brazil)"""
    import ctypes
    k = ctypes.windll.kernel32
    buf = ctypes.create_unicode_buffer(85)
    return buf.value if k.LCIDToLocaleName(k.GetUserDefaultUILanguage(), buf, 85, 0) else None


def linux_window():
    """Qt for the window (the one packed), and Chromium's sandbox off only where the system refuses it: Ubuntu 23.10
    and later keep unprivileged programs from the user namespaces it needs, and the window would not open"""
    os.environ.setdefault('PYWEBVIEW_GUI', 'qt')
    pid = os.fork()
    if not pid:
        try:
            os.unshare(os.CLONE_NEWUSER)
            os.unshare(os.CLONE_NEWNET)         # refused when the first gave no rights
            os._exit(0)
        except OSError:
            os._exit(1)
    if os.waitpid(pid, 0)[1]:
        os.environ.setdefault('QTWEBENGINE_DISABLE_SANDBOX', '1')


def dotnet_failed(e):
    text = ''.join(traceback.format_exception(type(e), e, e.__traceback__)).lower()
    return any(m in text for m in MARKS)


def report(e):
    from waveod_studio import i18n as I18N
    I18N.set_language(I18N.match(windows_language()) or I18N.language())
    folder = os.path.dirname(os.path.abspath(sys.executable))
    text = I18N.tr('py.netfx_blocked', folder=folder, error=str(e).strip().splitlines()[-1] if str(e) else type(e).__name__)
    import ctypes
    ctypes.windll.user32.MessageBoxW(None, text, 'waveod Studio', 0x10)     # MB_OK | MB_ICONERROR


if __name__ == '__main__':
    windows = sys.platform == 'win32' and getattr(sys, 'frozen', False)
    if windows:
        unblock(getattr(sys, '_MEIPASS', os.path.dirname(sys.executable)))
    if sys.argv[1:2] == ['mcp']:                    # the assistant apps start the MCP server with this (assistant/apps.py)
        from waveod_studio.assistant import mcp
        sys.exit(mcp.main())
    if sys.argv[1:2] == ['service']:                # the login entry starts the remote service (remote/autostart.py)
        from waveod_studio.remote import service
        sys.exit(service.main(sys.argv[2:]))
    if sys.platform == 'linux':
        linux_window()
    from waveod_studio import webapp
    try:
        code = webapp.main(sys.argv[1:])
    except Exception as e:                          # noqa: BLE001 - anything else goes to PyInstaller's dialog
        if not (windows and dotnet_failed(e)):
            raise
        report(e)
        code = 1
    sys.exit(code)
