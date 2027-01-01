# Contract: the MIDI port on Android

`studio/waveod_studio/usb/androidmidi.py` offers what `usb/htmidi.py` and `usb/coremidi.py` offer:

| Member | Behaviour |
|---|---|
| `list_ports()` | `(inputs, outputs)`, lists of port names |
| `Port(want=None)` | opens the pedal's ports; raises `htmidi.PortError` when one is held or gone |
| `Port.name` | the output's name; `webapp` uses it to see the pedal is still there |
| `Port.send(bytes)` | sends one whole SysEx packet; raises `PortError` when it cannot |
| `Port.receive()` | the complete SysEx packets since the last call, in order; never blocks |
| `Port.close()` | releases both ports; safe to repeat |

The Kotlin `MidiBridge` behind it:

- picks the device by VID 0x84EF and PID 0x0282, falling back to Studio's name hints;
- appends incoming bytes to a bounded queue on the MIDI thread and does nothing else there;
- never drops silently: an overflow marks the port failed, so the caller reconnects;
- tells Python when the device is removed.

If the trial shows lost messages, keep a least time between sends, as `coremidi.py` does (2 ms).

Python, not Kotlin, splits the stream: join across callbacks on `F0 ... F7`, ignore real-time bytes (`F8`-`FF`)
inside a message, discard anything outside one.
