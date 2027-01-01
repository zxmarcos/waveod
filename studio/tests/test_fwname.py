"""The name shown for an update file (usb/qmeupdate.py): waveod's own version, not the stock header it is built on.
    python tests/test_fwname.py
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
from waveod_studio.usb import qmeupdate as U  # noqa: E402

failed = 0


def check(got, want):
    global failed
    print('%s  %s' % ('ok  ' if got == want else 'FAIL', got))
    failed += got != want


check(U.Image.load(os.path.join(HERE, '..', '..', 'blobs', 'QME-200_FW_USB_V1.2.2.bin')).name, 'Sonicake V1.2.2')
check(U.product_name(b'x\0waveod\0v0.6.0\0x', 'V122'), 'waveod v0.6.0')
check(U.product_name(b'waveod\0v0.6.0+1a2b3c4.dirty\0', 'V122'), 'waveod v0.6.0+1a2b3c4.dirty')
check(U.product_name(b'waveod', 'V122'), 'waveod')
sys.exit(1 if failed else 0)
