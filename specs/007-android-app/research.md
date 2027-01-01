# Research: waveod for Android

Date: 2026-12-27. "Read" means read in this repository on `integration` (e93dc97); "web" means a public page;
"unverified" means nobody has tried it.

## Python on the phone

- **Decision**: Chaquopy.
- **Rationale**: MIT licensed, keeps Studio's files as they are, has Kotlin to Python calls. Web: minimum API 24;
  `tkinter` is not available on Android; latest release seen 17.2.0.
  [Chaquopy docs](https://chaquo.com/chaquopy/doc/current/android.html),
  [license](https://chaquo.com/chaquopy/license/),
  [news](https://chaquo.com/chaquopy/news/).
- **Alternatives**: BeeWare/Briefcase (wants to own the app), CPython's own Android package (more glue to write).
- **Unverified**: that `ctypes`, `ssl` and `zlib` behave as Studio needs; APK size; start time.
- `sys.platform` is `android` from Python 3.13, which is what `htmidi.py` would test.

## MIDI

- **Decision**: `android.media.midi`, bytes queued in Kotlin and drained by Python's `receive()`.
- **Rationale**: the system already drives USB MIDI beside USB audio; no permission dialog or driver of our own.
  [API](https://developer.android.com/reference/android/media/midi/package-summary).
- **Alternatives**: raw USB through `UsbManager` (must take the interface from the kernel, asks permission, more
  code); a third-party MIDI library (a dependency for little gain). Raw USB is the fallback if the trial shows
  lost messages.
- Read: packets to the pedal are at most 382 bytes; the pedal sends one packet per 3 ms, up to 0xB9 bytes of data
  (`src/editor/link.c`). The pedal stops queuing notifications when nobody reads for 1 s.
- Android may deliver a message in pieces; the reader must join on F0 ... F7
  ([MidiReceiver](https://developer.android.com/reference/android/media/midi/MidiReceiver)). One report of a note
  sent during a long SysEx breaking the transfer
  ([KiteAudio issue](https://github.com/yuroyami/KiteAudio/issues/225)): sends must be serialized, which Studio's
  one-call-at-a-time lock already does. No confirmed framework bug found.

## The pedal's USB

- Read (`src/usb/usb_desc.c`): VID 0x84EF, PID 0x0282; 6 in / 4 out has audio and MIDI interfaces, 2 in / 2 out
  has audio only; declared bus powered, 100 mA.
- Web: the maker's material says it connects to Android by OTG
  ([manual](https://www.manualslib.com/manual/3591179/Sonicake-Matribox-Ii-Pro.html)); 9 V adapter.
- **Unverified**: C to C cable; audio routing; behaviour when the phone suspends the port.

## The interface

- Read: `api.ts` takes any object at `window.pywebview.api`; `demo.ts` already plays a pedal in a browser.
- Read: the desktop window is at least 1100 x 720 and relies on hover, right-click and double-click in the grid
  and knobs. So phone screens are new; `lib/` (store, API, translations, theme, knob maths) is reused.
- **Decision**: separate Vite entry and output; assets served by AndroidX `WebViewAssetLoader` (module scripts do
  not load from `file://`); bridge by `addWebMessageListener`, limited to that origin.

## Local network (for the computer connection)

- Web: apps targeting Android 17 (API 37) are blocked from the local network unless they hold
  `ACCESS_LOCAL_NETWORK` or the user picks the device in the system picker
  ([Android Developers](https://developer.android.com/privacy-and-security/local-network-permission)).
- The service contract uses TLS on a plain socket with no HTTP, so Android's block on unencrypted web traffic does
  not apply.

## Trial on the emulator (2026-12-27)

Debug build on an Android 16 (API 36) arm64 emulator on this Mac, no pedal. A real phone has not been tried (T006).

- Versions: Android Gradle plugin 9.5.3, Gradle 9.9.4, Chaquopy 17.2.0, Python 3.15.0, OpenSSL 3.5.9.
- Python starts in about 1.8 s; the app's first screen is up in about 2.5 s from a cold start. Importing
  `waveod_studio.webapp` then takes 0.35 to 0.7 s.
- `waveod_studio.protocol` and `webapp` import unchanged (`sys.platform` is `android`).
- TLS 1.3 to a self-signed server on the Mac worked, and the certificate's SHA-256 matched: pinning as the service
  contract describes is possible from Python.
- Debug APK with `arm64-v8a` and `x86_64`: 41 MB.
- The emulator runs on the Mac's processor, so a phone is likely slower to start. Its network reaches the Mac
  through `adb reverse`, so discovery and the local network permission were not tried.

## Trial on a real tablet (2026-12-27)

The same debug build on an arm64 tablet (Android 15, API 35). No pedal.

- Python starts in 0.58 to 0.72 s; the app is up in 0.42 to 0.66 s from a cold start (three starts). Importing
  `waveod_studio.webapp` takes about 0.25 s. This is faster than the emulator.
- TLS 1.3 worked and the certificate's SHA-256 matched, to a server on the Mac reached through `adb reverse`.
- The tablet reports `android.software.midi` and `android.hardware.usb.host`, so the cable trial can run on it.
- Not tried: discovery over Wi-Fi, a phone, and Android 17's local network permission.

## Cable trial with the pedal (2026-12-27): go

**Decided by the owner:** the direct cable stays in the app, built on Python.

The same tablet (Android 15) on a cable to the Matribox II Pro, firmware v0.6.1+f74e291,
protocol 31. Read only.

- 5000 reads (preset list and rig in turn) in 258 s, none failed.
- Preset list: median 81 ms, 95% under 95 ms, longest 112 ms.
- Rig: median 20 ms, 95% under 31 ms, longest 44 ms.
- No least time between sends was needed. Studio's `protocol.py` ran unchanged over `usb/androidmidi.py`.
- Not recorded: which cable and adapter. Not tried: writes, unplugging during a read, the screen off or the app
  in the background, other phones and tablets.

Found on the way: Python reads Kotlin members as Java methods, not properties, and a port left open makes Android
refuse the next one ("Bad file descriptor" in the system's log).

## Distribution

- Web: Google's developer verification began on 30 September 2026 in four countries for store installs and is to
  widen in 2027, including sideloaded apps; `adb` and an "advanced flow" remain
  ([Android Developers Blog](https://android-developers.googleblog.com/2026/06/android-developer-verification.html)).
- **Decision**: none yet (spec Q6). Signing keys are the owner's and never go in the repository.

## This Mac

No Java runtime, Android SDK, Gradle or `adb` was found at first. Android Studio was installed the same day
with its SDK
(`quickstart.md`).

## The app with the shared screens (2026-12-27)

On the emulator (Android 16, phone size), against the computer service with the firmware emulator as its pedal:
pairing, preset and bank changes by touch, the volume knob, Stomp, Scenes, Tuner, Advanced, the full
Configuration screen, the light theme, landscape, changing the port, reconnecting after the background and
forgetting the computer all worked. The scan of 254 addresses took 14 s. After merging the service's Full access, the app built from a clean clone, paired
at the Edit level and switched a preset.

On the tablet (Android 15) the app installs and starts. It was locked, so its screens and pairing are not
checked yet.
