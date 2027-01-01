# What the app's embedded Python runs: the phone side of the connection (studio/waveod_studio/mobile/host.py).
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from waveod_studio.mobile import host  # noqa: E402

host.main()
