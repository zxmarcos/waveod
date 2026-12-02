"""The pedals waveod Studio knows and how it tells them apart.

A connected pedal's model is a suggestion the user may correct (the status bar's model menu): the strongest hint is
what a waveod firmware reports about itself (protocol 16: the info answer carries the board, src/editor/wv_msgs.c);
before that, or with another firmware, the USB MIDI port's name, which comes from the pedal's USB descriptors:

    QME-200  Matribox II Pro   USB 84EF:0282, ports "Matribox II PRO" / "Matribox II PRO MIDI"
    QME-100  Matribox II       USB 84EF:0280, ports "Matribox II" / "Matribox II MIDI"

(the original firmwares' descriptors: QME-200 V1.2.2 and QME-100 V1.3.0). Windows may put a number in front of a
port's name ("2- Matribox II") when two devices have the same one; the names are compared without it.
"""
import re

QME100, QME200 = 'QME-100', 'QME-200'
MODELS = {
    QME200: dict(name='Matribox II Pro', usb_pid=0x0282, firmware='FRMW', updates=True),
    QME100: dict(name='Matribox II', usb_pid=0x0280, firmware='HTFW', updates=False),
}
ORDER = (QME200, QME100)

# where a model came from, weakest first: the user's choice overrides both
SOURCE_PORT, SOURCE_FIRMWARE, SOURCE_USER = 'port', 'firmware', 'user'


def clean(port_name):
    """a port's name without the number Windows may put in front of it, in lower case"""
    return re.sub(r'^\s*\d+\s*-\s*', '', str(port_name or '')).strip().lower()


def from_port(port_name):
    """the model a MIDI port's name suggests, or None when it says nothing about it"""
    n = clean(port_name)
    if re.search(r'qme[\s_-]*200', n) or re.search(r'matribox\s*ii\s*pro', n) or re.search(r'matribox\s*2\s*pro', n):
        return QME200
    if re.search(r'qme[\s_-]*100', n) or re.search(r'matribox\s*(ii|2)\b', n):
        return QME100
    return None


def from_firmware(board):
    """the model of a board name the firmware reported ('QME-100', 'QME-200'), or None"""
    b = str(board or '').upper().replace('_', '-')
    return b if b in MODELS else None


def resolve(port_name, board=None, chosen=None):
    """(model, source, suggested): the model to use for a port, where it comes from, and what the pedal itself
    suggests (firmware, else port name); chosen = the user's choice for this port, if any"""
    suggested = from_firmware(board) or from_port(port_name)
    source = SOURCE_FIRMWARE if from_firmware(board) else SOURCE_PORT
    if chosen in MODELS:
        return chosen, SOURCE_USER, suggested
    return suggested, (source if suggested else None), suggested


def is_pedal_port(port_name, hints=('matribox', 'qme', 'sonicake')):
    n = clean(port_name)
    return any(h in n for h in hints)
