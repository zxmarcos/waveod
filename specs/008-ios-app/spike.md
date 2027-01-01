# Trial (phase 1): can Studio's Python core run on iOS?

**State**: simulator part done, device part not started. This trial is about **direct USB**, which now comes after
remote (tasks.md phase 5, T037 to T041).

**Setup**: Xcode 27.3, iOS 27.3 simulator (iPhone 17), python.org `python-3.15.3-iOS-XCframework.tar.gz`
(SHA-256 pinned in `ios/Scripts/fetch_python.sh`; computed from the first download, not checked against a
published value). Script: `ios/Spike/spike.py`.

## Results in the simulator

| Question | Result |
|---|---|
| Embedded Python starts in a Swift app | yes, 3.15.3 |
| `sys.platform`, `platform.system()`, `machine()` | `ios`, `iOS`, `arm64` (a device may name its model) |
| `ctypes` loads CoreMIDI, with callbacks from its thread | yes |
| Studio's `htmidi` picks `coremidi`; `webapp` imports | yes |
| `coremidi.Port` sends and receives Studio's packets | yes: 60 messages, 303 packets, intact, three runs out of three |
| The simulator sees the Mac's MIDI devices | no, with the pedal plugged into the Mac: it saw only its own virtual ports |
| App size, Debug, unused parts of Python removed | 83 MB (276 MB before trimming) |

The loopback uses two virtual ports of the app's own. iOS allows those only with the `audio` background mode,
which `ios/Spike/Trial-Info.plist` adds to Debug builds only. No device's port was opened.

## Unexplained: virtual ports stop delivering

Beyond a few hundred packets, what a virtual source sends stops arriving at the input port. It happened in the
simulator, in Python on macOS, and in a C program with no Python (`MIDIReceived` to `MIDIInputPortCreate`: after
about 110 to 170 KB with 382 byte packets, about 84 KB with 54 byte packets). So it is not Python or
`ctypes`. Whether a USB device's source behaves the same is unknown. Studio on macOS uses this receive path with
the real pedal, but long transfers on iOS are exactly what T041 has to show. If it appears there, try
`MIDIInputPortCreateWithProtocol`.

## Still to show on the device

`platform.machine()` and packet alignment; `ctypes` callbacks outside the simulator; CoreMIDI timing at 2 ms;
power; `info()` and 1,000 reads from the pedal; unplug, background and foreground.
