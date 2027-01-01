"""waveod Studio as an app that needs no Python, packed for a release: on Windows a zipped folder with
waveod-studio.exe, on macOS a zipped waveod-studio.app, on Linux an AppImage, a .deb or a .rpm (built on each system:
PyInstaller does not cross-build).

    python tools/package_studio.py OUT.zip [--clonefit PATH] [--keep-ui]
    python tools/package_studio.py OUT.AppImage OUT.deb OUT.rpm       (Linux: any of them, from one build)

1. the interface: studio/ui, npm ci + npm run build -> studio/waveod_studio/web (--keep-ui: the one built already);
2. the NAM -> Clone converter: tools/clonefit built by tools/wvbuild.py (clang++), or --clonefit an existing one;
3. PyInstaller: one folder (macOS: an .app), no console, the icon, the interface and the fonts as data, the
   converter beside the app's files (waveod_studio/clonefit.py finds it there);
4. the zip: waveod-studio/ with the app and LEIA-ME.txt (macOS: made by ditto, which keeps the bundle's links and
   permissions). Linux: the AppImage by appimagetool (APPIMAGETOOL, or on the PATH; APPIMAGE_RUNTIME, the runtime
   file, else it downloads one), the .deb by dpkg-deb and the .rpm by rpmbuild, both installed in
   /opt/waveod-studio.

Needs Node.js (npm), PyInstaller, pywebview and sounddevice (re-amping: PortAudio comes with it) in this Python, and clang++ unless --clonefit; on macOS also Pillow
(the icon goes from .ico to .icns), on Linux PySide6, qtpy and the system's PortAudio (libportaudio2). The window is
WebView2 on Windows (part of Windows 10 and 11), WebKit on macOS and Qt WebEngine, packed, on Linux; the pedal's MIDI
is winmm, CoreMIDI or ALSA (usb/htmidi.py, usb/coremidi.py, usb/rawmidi.py). A Linux build runs on systems with the
glibc of the one it was made on, or newer. Work files go to work/studio
(git-ignored); on macOS the app itself is built
in a temporary folder.
"""
import argparse
import ctypes.util
import os
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import wvbuild                                                      # noqa: E402

STUDIO = os.path.join(ROOT, 'studio')
UI = os.path.join(STUDIO, 'ui')
PKG = os.path.join(STUDIO, 'waveod_studio')
WORK = os.path.join(ROOT, 'work', 'studio')
NAME = 'waveod-studio'

MAC = sys.platform == 'darwin'
LINUX = sys.platform == 'linux'

README = """waveod Studio {version}

The PC app of waveod, the open firmware for the Sonicake Matribox II Pro (QME-200).

Open waveod-studio.exe. No installation and no Python needed (Windows 10 or 11; the window uses Microsoft
Edge WebView2, which comes with Windows). Windows may warn that the app is from an unknown publisher (it is
not signed): More info > Run anyway.

Connect the pedal by USB with the waveod firmware installed; close the stock PC editor first, it holds the
pedal's MIDI port.

Source, firmware and documentation: https://github.com/zxmarcos/waveod
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository).
"""

README_MAC = """waveod Studio {version} for macOS

The PC app of waveod, the open firmware for the Sonicake Matribox II Pro (QME-200).

Drag waveod-studio.app to Applications (or anywhere) and open it. No Python needed (macOS 11 or later, Apple
silicon). The app is not signed by a registered developer: the first time, right-click it > Open > Open (or allow
it in System Settings > Privacy & Security). If macOS says the app is damaged, it is the quarantine flag of the
download: run  xattr -dr com.apple.quarantine /path/to/waveod-studio.app  once.

Connect the pedal by USB with the waveod firmware installed; macOS sees it as a MIDI device (no driver).

Source, firmware and documentation: https://github.com/zxmarcos/waveod
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository).
"""


DESKTOP = """[Desktop Entry]
Type=Application
Name=waveod Studio
Comment=Presets, effects and firmware of a pedal running waveod
Exec=waveod-studio
Icon=waveod-studio
Categories=AudioVideo;Audio;
Terminal=false
"""

# Ubuntu 23.10 and later: the user namespaces Chromium's sandbox needs, for this program only (as Chrome's .deb does)
APPARMOR = """abi <abi/4.0>,
include <tunables/global>

profile waveod-studio /opt/waveod-studio/{waveod-studio,_internal/PySide6/Qt/libexec/QtWebEngineProcess} flags=(unconfined) {
  userns,
}
"""

# loaded only by an AppArmor that knows the rule (4.0): an older one has no such limit, and refuses the file
POSTINST = """#!/bin/sh
set -e
if [ "$1" = configure ] && [ -e /etc/apparmor.d/abi/4.0 ] && command -v apparmor_parser >/dev/null; then
    install -m 644 /opt/waveod-studio/apparmor /etc/apparmor.d/waveod-studio
    apparmor_parser -r -W -T /etc/apparmor.d/waveod-studio 2>/dev/null || true
fi
"""

POSTRM = """#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
    if [ -e /etc/apparmor.d/waveod-studio ]; then
        apparmor_parser -R /etc/apparmor.d/waveod-studio 2>/dev/null || true
        rm -f /etc/apparmor.d/waveod-studio
    fi
fi
"""

CONTROL = """Package: waveod-studio
Version: {version}
Architecture: amd64
Maintainer: waveod <https://github.com/zxmarcos/waveod>
Installed-Size: {kb}
Depends: {depends}
Section: sound
Priority: optional
Homepage: https://github.com/zxmarcos/waveod
Description: PC app of waveod, the open firmware for the Matribox II Pro
 Presets, effects, captures and firmware updates of a Sonicake Matribox II Pro
 (QME-200) running waveod, over USB.
"""
# PyInstaller packs these, but the system's must be the ones used: its video driver, loaded into the app, needs a
# libstdc++ as new as itself (with an older one packed there is no OpenGL and the window aborts), and gbm, X11 and
# ALSA go with the system's own drivers and plug-ins
SYSTEM_LIBS = ('libstdc++.so.6', 'libgcc_s.so.1', 'libgbm.so.1', 'libX11.so.6', 'libX11-xcb.so.1', 'libasound.so.2')
# them and what PyInstaller leaves to the system by itself (libasound2t64 first: on Ubuntu 24.04 apt answers a plain
# libasound2 with liboss4-salsa, which lacks the sequencer Qt WebEngine links to)
DEPENDS = ('libc6 (>= {glibc}), libstdc++6, libgcc-s1, libx11-6, libasound2t64 | libasound2, libgl1, libegl1, libnss3, '
           'libxkbcommon0, libdbus-1-3, libfontconfig1, libdrm2, libgbm1, libx11-xcb1, libxcb-dri3-0, libwayland-client0, '
           'libwayland-cursor0, libwayland-server0, xdg-utils')


# the libraries by soname, which Fedora and openSUSE name alike; nothing else is searched for or changed in the files
SPEC = """Name: waveod-studio
Version: {version}
Release: 1
Summary: PC app of waveod, the open firmware for the Matribox II Pro
License: MIT
URL: https://github.com/zxmarcos/waveod
AutoReqProv: no
Requires: libc.so.6(GLIBC_{glibc})(64bit)
Requires: libstdc++.so.6()(64bit), libgcc_s.so.1()(64bit), libX11.so.6()(64bit)
Requires: libasound.so.2()(64bit), libGL.so.1()(64bit), libEGL.so.1()(64bit), libnss3.so()(64bit)
Requires: libxkbcommon.so.0()(64bit), libdbus-1.so.3()(64bit), libfontconfig.so.1()(64bit), libdrm.so.2()(64bit)
Requires: libgbm.so.1()(64bit), libX11-xcb.so.1()(64bit), libxcb-dri3.so.0()(64bit), libwayland-client.so.0()(64bit)
Requires: libwayland-cursor.so.0()(64bit), libwayland-server.so.0()(64bit), xdg-utils
%global __os_install_post %{{nil}}
%global debug_package %{{nil}}
%global _build_id_links none
%define _binary_payload w12.zstdio

%description
Presets, effects, captures and firmware updates of a Sonicake Matribox II Pro
(QME-200) running waveod, over USB.

%install
cp -a {files}/. %{{buildroot}}/

%files
%defattr(-,root,root,-)
/opt/waveod-studio
/usr/bin/waveod-studio
/usr/share/applications/waveod-studio.desktop
/usr/share/icons/hicolor/256x256/apps/waveod-studio.png
"""


def run(cmd, **kw):
    print('>', ' '.join(cmd), flush=True)
    subprocess.run(cmd, check=True, **kw)


def version():
    with open(os.path.join(ROOT, 'VERSION')) as f:
        return f.read().strip()


def build_ui():
    npm = shutil.which('npm.cmd') or shutil.which('npm')
    if not npm:
        sys.exit('npm não encontrado: instale o Node.js')
    run([npm, 'ci', '--no-audit', '--no-fund'], cwd=UI)
    run([npm, 'run', 'build'], cwd=UI)


def finish_app(app, v):
    """the version in Info.plist (PyInstaller has no option for it), then signed again (ad hoc) and verified:
    PyInstaller only warns when signing fails"""
    info = os.path.join(app, 'Contents', 'Info.plist')
    with open(info, 'rb') as f:
        plist = plistlib.load(f)
    plist.update(CFBundleShortVersionString=v, CFBundleVersion=v)
    with open(info, 'wb') as f:
        plistlib.dump(plist, f)
    run(['xattr', '-cr', app])
    run(['codesign', '-s', '-', '--force', '--deep', app])
    run(['codesign', '--verify', '--deep', '--strict', app])


def write(path, text, mode=0o644):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(text)
    os.chmod(path, mode)


def icon(path):
    """the 256 x 256 PNG inside the .ico"""
    with open(os.path.join(STUDIO, 'packaging', 'waveod-studio.ico'), 'rb') as f:
        ico = f.read()
    for i in range(struct.unpack_from('<H', ico, 4)[0]):
        size, at = struct.unpack_from('<II', ico, 6 + 16 * i + 8)
        if ico[6 + 16 * i] == 0 and ico[at:at + 4] == b'\x89PNG':
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(ico[at:at + size])
            return
    sys.exit('waveod-studio.ico sem o PNG de 256 x 256')


def portaudio():
    """the system's PortAudio: sounddevice's package has none on Linux"""
    name = ctypes.util.find_library('portaudio')
    for folder in ('/usr/lib/x86_64-linux-gnu', '/usr/lib64', '/usr/lib'):
        if name and os.path.exists(os.path.join(folder, name)):
            return os.path.join(folder, name)
    sys.exit('PortAudio não encontrado: instale o libportaudio2')


def appimage(app, out, v):
    tool = os.environ.get('APPIMAGETOOL') or shutil.which('appimagetool')
    if not tool:
        sys.exit('appimagetool não encontrado: ponha-o no PATH ou defina APPIMAGETOOL')
    root = os.path.join(WORK, 'AppDir')
    shutil.copytree(app, os.path.join(root, 'app'), symlinks=True)
    write(os.path.join(root, 'AppRun'), '#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/app/waveod-studio" "$@"\n', 0o755)
    write(os.path.join(root, NAME + '.desktop'), DESKTOP)
    icon(os.path.join(root, NAME + '.png'))
    runtime = os.environ.get('APPIMAGE_RUNTIME')
    # extracted, not mounted: a build machine or a container may have no FUSE
    run([tool, '--appimage-extract-and-run', '--no-appstream', *(['--runtime-file', runtime] if runtime else []),
         root, out], env=dict(os.environ, ARCH='x86_64', VERSION=v))


def tree(app, root):
    """the installed files, for the .deb and the .rpm; their size in KB"""
    opt = os.path.join(root, 'opt', NAME)
    shutil.copytree(app, opt, symlinks=True)
    os.makedirs(os.path.join(root, 'usr', 'bin'))
    os.symlink('/opt/waveod-studio/waveod-studio', os.path.join(root, 'usr', 'bin', NAME))
    write(os.path.join(root, 'usr', 'share', 'applications', NAME + '.desktop'), DESKTOP)
    icon(os.path.join(root, 'usr', 'share', 'icons', 'hicolor', '256x256', 'apps', NAME + '.png'))
    for name in ('LICENSE', 'THIRD_PARTY.md'):
        shutil.copy(os.path.join(ROOT, name), opt)
    return sum(os.lstat(os.path.join(b, f)).st_size for b, _, files in os.walk(root) for f in files) // 1024


def deb(app, out, v):
    root = os.path.join(WORK, 'deb')
    kb = tree(app, root)
    write(os.path.join(root, 'opt', NAME, 'apparmor'), APPARMOR)
    depends = DEPENDS.format(glibc=glibc())
    write(os.path.join(root, 'DEBIAN', 'control'), CONTROL.format(version=v, kb=kb, depends=depends))
    write(os.path.join(root, 'DEBIAN', 'postinst'), POSTINST, 0o755)
    write(os.path.join(root, 'DEBIAN', 'postrm'), POSTRM, 0o755)
    run(['dpkg-deb', '--root-owner-group', '-Zxz', '--build', root, out])


def rpm(app, out, v):
    root, top = os.path.join(WORK, 'rpm-files'), os.path.join(WORK, 'rpm')
    tree(app, root)
    spec = os.path.join(WORK, NAME + '.spec.rpm')
    write(spec, SPEC.format(version=v, files=root, glibc=glibc()))
    run(['rpmbuild', '-bb', '--target', 'x86_64', '--define', '_topdir ' + top, spec])
    shutil.move(os.path.join(top, 'RPMS', 'x86_64', '%s-%s-1.x86_64.rpm' % (NAME, v)), out)


def glibc():
    return os.confstr('CS_GNU_LIBC_VERSION').split()[1]


LINUX_KINDS = {'.AppImage': appimage, '.deb': deb, '.rpm': rpm}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('out', nargs='+', help='the zip to write; on Linux any of .AppImage, .deb and .rpm')
    ap.add_argument('--clonefit', help='a converter already built (default: build it with tools/wvbuild.py)')
    ap.add_argument('--keep-ui', action='store_true', help='use the interface built already')
    a = ap.parse_args()
    if os.name != 'nt' and not MAC and not LINUX:
        sys.exit('o app é para Windows, macOS ou Linux')
    if LINUX and not all(os.path.splitext(o)[1] in LINUX_KINDS for o in a.out):
        sys.exit('no Linux a saída é um .AppImage, um .deb ou um .rpm')
    if not LINUX and len(a.out) > 1:
        sys.exit('uma saída só: o zip')
    v = version()

    if not a.keep_ui:
        build_ui()
    if not os.path.exists(os.path.join(PKG, 'web', 'index.html')):
        sys.exit('a interface não está gerada (studio/waveod_studio/web)')
    clonefit = os.path.abspath(a.clonefit) if a.clonefit else wvbuild.clonefit(quiet=False)

    shutil.rmtree(WORK, ignore_errors=True)
    os.makedirs(WORK)
    # macOS: the app is built outside the checkout, which may be a synced folder (iCloud and others add Finder
    # metadata, and codesign then refuses the bundle)
    tmp = tempfile.TemporaryDirectory(prefix='waveod-studio-') if MAC else None
    dist = os.path.join(tmp.name if tmp else WORK, 'dist')
    sep = os.pathsep
    extra = ['--osx-bundle-identifier', 'waveod.studio'] if MAC else []
    if LINUX:
        extra = ['--add-binary', '%s%s.' % (portaudio(), sep), '--hidden-import', 'webview.platforms.qt']
        for m in ('QtNetwork', 'QtWebChannel', 'QtWebEngineCore', 'QtWebEngineWidgets'):
            extra += ['--hidden-import', 'PySide6.' + m]
    try:                                        # PyInstaller would leave it out without a word
        import cryptography                     # noqa: F401 - remote control (waveod_studio/remote)
    except ImportError:
        sys.exit('pip install cryptography')
    run([sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean', '--windowed', '--name', NAME, *extra,
         '--icon', os.path.join(STUDIO, 'packaging', 'waveod-studio.ico'),
         '--paths', STUDIO,
         '--add-data', '%s%swaveod_studio/web' % (os.path.join(PKG, 'web'), sep),
         '--add-data', '%s%swaveod_studio/fonts' % (os.path.join(PKG, 'fonts'), sep),
         '--add-data', '%s%swaveod_studio' % (os.path.join(PKG, 'catalog.json'), sep),
         '--add-data', '%s%swaveod_studio' % (os.path.join(PKG, 'themes_builtin.json'), sep),
         '--add-data', '%s%swaveod_studio/assistant' % (os.path.join(PKG, 'assistant', 'local.json'), sep),
         '--add-binary', '%s%s.' % (clonefit, sep),
         '--exclude-module', 'numpy',          # sounddevice (re-amping) needs it only for its NumPy streams
         '--distpath', dist, '--workpath', os.path.join(WORK, 'build'),
         '--specpath', WORK,
         os.path.join(STUDIO, 'packaging', 'launcher.py')])

    if LINUX:
        # PyInstaller only warns when Qt does not load here (a library missing) and leaves the window's engine out
        if not any('QtWebEngineProcess' in files for _, _, files in os.walk(os.path.join(WORK, 'dist', NAME))):
            sys.exit('o Qt WebEngine ficou de fora: veja os avisos do PyInstaller')
        for name in SYSTEM_LIBS:
            path = os.path.join(WORK, 'dist', NAME, '_internal', name)
            if os.path.lexists(path):
                os.remove(path)
        for out in map(os.path.abspath, a.out):
            os.makedirs(os.path.dirname(out), exist_ok=True)
            LINUX_KINDS[os.path.splitext(out)[1]](os.path.join(WORK, 'dist', NAME), out, v)
            print('%s: waveod Studio v%s for Linux, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))
        return
    out = os.path.abspath(a.out[0])
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if MAC:                                     # waveod-studio/{waveod-studio.app, LEIA-ME.txt}
        stage = os.path.join(tmp.name, 'zip', NAME)
        os.makedirs(stage)
        app = os.path.join(stage, NAME + '.app')
        os.rename(os.path.join(dist, NAME + '.app'), app)
        finish_app(app, v)
        with open(os.path.join(stage, 'LEIA-ME.txt'), 'w', encoding='utf-8') as f:
            f.write(README_MAC.format(version='v' + v))
        if os.path.exists(out):
            os.remove(out)
        run(['ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', stage, out])
        print('%s: waveod Studio v%s for macOS, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))
        return
    app = os.path.join(dist, NAME)
    with open(os.path.join(app, 'LEIA-ME.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write(README.format(version='v' + v))
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for base, _, files in os.walk(app):
            for name in files:
                full = os.path.join(base, name)
                z.write(full, os.path.join(NAME, os.path.relpath(full, app)))
    print('%s: waveod Studio v%s, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))


if __name__ == '__main__':
    main()
