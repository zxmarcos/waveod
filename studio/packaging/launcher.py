"""waveod Studio as an app (tools/package_studio.py): the interface in its own window, no console, no Python needed on
the machine (Windows: waveod-studio.exe, macOS: waveod-studio.app). `python -m waveod_studio --web` is the same app
from the sources. `--version` answers the version and exits (the release workflow starts the packed app with it)."""
import sys

from waveod_studio import __version__, webapp

if __name__ == '__main__':
    if '--version' in sys.argv[1:]:
        if sys.stdout is not None:          # a windowed app has no console on Windows
            print('waveod Studio %s' % __version__)
        sys.exit(0)
    sys.exit(webapp.main(sys.argv[1:]))
