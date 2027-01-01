# Research: waveod on iOS

Facts below are from this repository, from the SDK headers on the development Mac, from the pages linked, or
marked **to verify** (a task in [tasks.md](./tasks.md) checks it).

## R1. Reaching the pedal

- Everything Studio does, firmware update included, is SysEx over USB MIDI. Core MIDI on iOS handles USB
  class-compliant MIDI devices; no entitlement or MFi program is involved.
- `MIDISend`, `MIDIInputPortCreate` (both marked deprecated "in a future version") and `MIDISendSysex` exist on
  iOS in the SDK headers. `usb/coremidi.py` uses the first two. `MIDISendEventList` (iOS 14+) is the successor.
- macOS measurements that shaped `coremidi.py`: `MIDISendSysex` loses data with the pedal's bootloader;
  `MIDISend` with 2 ms between messages works. **To verify on an iPhone and an iPad**: the same may not hold.
- The pedal is a composite USB device (audio and MIDI). Its descriptors are the original's: it declares itself
  bus powered at 100 mA (`src/usb/usb_desc.c`), within what an iPhone port gives. **To verify** on a Lightning
  iPhone, which is the strictest.
- The MIDI port is only in the "6-In 4-Out" configuration (`src/usb/usb_desc.c`). In "2-In 2-Out" there is
  none.

### Cables and adapters

| Device | Needs | Charging while connected |
|---|---|---|
| iPhone 15 or later, iPad with USB-C | a USB data cable from the pedal to USB-C (**to verify** whether a plain C to C cable is enough or an adapter is needed, it depends on the pedal's port) | only through a powered USB-C hub |
| iPhone 14 or earlier, iPad with Lightning | Apple [Lightning to USB 3 Camera Adapter](https://support.apple.com/111811) and the pedal's USB cable | yes, through the adapter |

While the pedal is in the phone's port, a Mac cannot be: debugging a connected app uses Xcode's wireless
debugging.

### What iOS does not allow

- No raw USB access on iPhone (DriverKit exists only on some iPads). Not needed here.
- No second program: `subprocess`, `fork` and `spawn` fail ([PEP 730](https://peps.python.org/pep-0730/)).
- No running code downloaded after review (App Review [2.5.2](https://developer.apple.com/app-store/review/guidelines/)).
- A backgrounded app is suspended after a short time. There is no background mode meant for a USB editor, so
  long writes must be done in the foreground.

## R2. Technology choice

Studio today: a Python core on the standard library (protocol, formats, vault, the `Api` class of about 100
operations in `docs/studio_api.md`) and a Svelte 5 page that calls it through `window.pywebview.api`. CoreMIDI
is reached with `ctypes`. `webapp.py` already imports with no third party package installed.

| | A. Native SwiftUI, protocol rewritten | **B. Embedded CPython + Studio's page in a web view** | C. Kotlin Multiplatform, Flutter or TypeScript (Capacitor) shared with Android |
|---|---|---|---|
| Protocol and formats | rewritten in Swift (`protocol.py` 876 lines, `controls.py` 528, plus LZO, presets, packs, themes, IRs, firmware update) | **the same files, unchanged** | rewritten once for both phones |
| Keeping in step with protocol changes | by hand, every time | automatic, same commit | by hand, every time (two copies instead of three) |
| Interface | written for iOS, best feel | new phone screens in Studio's Svelte project | written again |
| Shared with Android | nothing | core and page ([Chaquopy](https://chaquo.com/chaquopy/) embeds CPython on Android, **to verify** by the Android work) | most |
| App size, start-up | small, instant | about 80 MB installed (measured in the trial), start-up cost not yet measured | small to medium |
| Accessibility, system look | native | web view: needs care | mixed |
| App Review | ordinary | interpreter with bundled scripts: allowed in practice by others, judged by the reviewer | ordinary |
| Main risk | drifting from the pedal's protocol | `ctypes` and Core MIDI behaving on iOS; memory and speed | size of the rewrite |

**Decision (proposed): B**, behind a spike that must pass before anything else is built (tasks T005 to T012).
The protocol went from 25 to 31 in days; a second implementation would be behind most of the time, and a wrong
byte on this path writes to someone's pedal. If the spike fails, fall back to A with recorded test vectors (C is
not recommended: a rewrite plus a framework).

### What B needs to know

- CPython has supported iOS since 3.13; [python.org ships iOS XCframeworks](https://www.python.org/downloads/ios/)
  for 3.15. Binary modules must be packaged as frameworks
  ([docs](https://docs.python.org/3.14/using/ios.html)).
- `sys.platform` is `"ios"`, not `"darwin"`. `usb/htmidi.py` picks CoreMIDI by `== 'darwin'` and would take the
  Windows path: it needs a change.
- `platform.machine()` may report something other than `arm64` on a device. `coremidi.py` uses it to decide the
  packet alignment (`_ARM`): a wrong answer damages received data. **To verify**, and test.
- `ctypes` is not mentioned by the iOS documentation or PEP 730. **To verify** first in the spike.
- The page must be served by a custom URL scheme (`WKURLSchemeHandler`): module scripts from `file://` are
  unreliable. No local web server, which other apps on the device could reach.
- Studio's page has no phone layout: the desktop window is at least 1100 x 720. New phone screens are the largest
  part of the work, and Android needs the same ones.

## R3. Signing and distribution

| Route | Cost | Limits |
|---|---|---|
| Free personal team ([comparison](https://developer.apple.com/support/compare-memberships/)) | 0 | app expires after 7 days; 3 devices; 3 apps per device; no TestFlight |
| Apple Developer Program | 99 USD a year | TestFlight (builds last 90 days), ad hoc, App Store |

- App Store needs: privacy label and privacy manifest (no data collected), license notices (MIT, PSF, fonts'
  OFL), review notes explaining the hardware, and a demo mode (reviewers have no pedal).
- Names: "Matribox" and "Sonicake" are others' trademarks; use them only to say what the app works with
  (guideline 5.2). Sonicake's firmware in `blobs/` must not be bundled.
- waveod is MIT, by its upstream author. Publishing under another account is allowed by the license; agreeing
  with the author first is the decent thing.

## R4. State of the development machine (2026-12-27)

macOS 27. Xcode 27.3 installed, license accepted, iOS 27.3 simulator present. The Python runtime is downloaded to
`ios/Vendor/` and the trial app runs in the simulator: results in [spike.md](./spike.md). Not yet confirmed: an
Apple ID in Xcode and the iPhone 15 connected with Developer Mode on.

## R5. Remote use

- Finding a service uses Bonjour; iOS asks the player to allow local network access, and the app must declare
  `NSLocalNetworkUsageDescription` and `NSBonjourServices` ([Apple TN3179](https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy),
  **to verify** the details when built). No paid account is assumed to be needed (**to verify**).
- A suspended app loses its connection: reconnect on return, and never replay old taps.
- The pedal itself accepts CC and program change over USB and its jack (`docs/manual/07-controls.md`), so MIDI tiles
  work through the service, or directly over USB.
- Studio's `Api` has no operation that sends MIDI today; the service's draft adds `run_action` for that
  (`specs/010-remote-service`).
