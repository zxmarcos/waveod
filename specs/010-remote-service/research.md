# Research: waveod service

Facts are from this repository unless marked **to verify**.

## R1. What Studio has today

- `webapp.Api` is the whole functionality: about 140 operations in `docs/studio_api.md`, one pedal call at a time
  behind a lock, plain JSON arguments and results.
- There is no web API. `python -m waveod_studio --web` is a pywebview window; the page calls `Api` in the same
  process. pywebview's internal HTTP server only serves the page's files.
- `assistant/bridge.py` (the MCP bridge) is a loopback listener with a token in a user-only file, one JSON line per
  request. It can read and offer sounds, never write. It is for programs on the same computer.

So the service is new: a network front for the same `Api`, with the bridge's line-JSON style, plus TLS, pairing and
an allow list. The bridge stays as it is: different peer (a local program), different rights.

## R2. Who owns the pedal

Windows MIDI ports are exclusive; CoreMIDI ports are not, so on macOS two processes can both talk to the pedal and
read each other's answers. A lock of our own is needed on both.

| Option | How | For | Against |
|---|---|---|---|
| **A. The owner serves (proposed)** | Whoever holds the pedal runs the remote server: the headless service, or Studio while it is open | No forwarding; Studio's code paths unchanged; small | Phones reconnect (about 2 s) when Studio opens or closes |
| B. The service always owns; Studio is its client | Studio's page calls go to the service over loopback | No handover | Every operation with a file dialog, the capture audio and the TONE3000 window must be split across two processes; Studio depends on the service |
| C. Studio wins, service stops | The service drops phones while Studio is open | Smallest | Remote control, the primary use, dies when Studio is open |

For A, two advisory lock files in the data folder (`fcntl.flock` / `msvcrt.locking`): `studio.lock`, held by Studio
(and the CLI and classic app) for as long as they run, and `pedal.lock`, held by whoever has the port. The service
looks at `studio.lock` every second and gives the pedal up while it is held. The system drops a lock when a process
dies, so there is no heartbeat, control socket or stale state.

## R3. Protocol between phone and computer

| Option | Dependencies on the computer | Client on the phone | Notes |
|---|---|---|---|
| **TLS socket, one JSON object per line (proposed)** | stdlib `ssl`, `socketserver` | stdlib Python, shared by both apps; native clients easy too | Not usable from a browser page |
| WebSocket | `websockets`, or own framing | a library or native | Needed only for a browser client |
| HTTP + server-sent events | stdlib | any | Two channels, more parsing surface |
| gRPC, MQTT | heavy | libraries | No benefit here |

A web page inside the app could not be the client: it cannot pin a self-signed certificate. The client is Python in
the app, which also means the page keeps calling `window.pywebview.api.NAME` and does not know whether the pedal is
local or remote. The message shape is the mobile bridge's (`specs/008-ios-app/contracts/bridge.md`).

## R4. Encryption, certificate, pairing

- TLS needs a certificate and the standard library cannot make one. Options: the `cryptography` package
  (Apache-2.0 or BSD-3, wheels for Windows and macOS, x64 and arm64) **(proposed)**; the `openssl` program (not on
  Windows); our own certificate writer (own cryptography code: rejected); TLS with pre-shared keys (Python 3.13+,
  awkward on iOS and Android). Only the computer needs `cryptography`; the phone only compares a fingerprint.
- Pairing, without a camera or QR code: both sides derive a 6-digit number from the certificate fingerprint and two
  random values, one of them committed before the other is revealed. A machine in the middle shows a different
  number with probability 999,999 in a million. The user compares and clicks Allow.
- After pairing the phone keeps the certificate fingerprint and a random 256-bit credential (Keychain / Keystore);
  the computer keeps only its SHA-256.
- A QR code that carries the fingerprint and a one-time secret is a later convenience (needs a QR encoder, for
  example `segno`, BSD, and a camera screen in each app).

## R5. Discovery

DNS-SD service `_waveod._tcp`, so the phone finds the computer and finds it again after an address change. Typing
`address:port` always works.

- **Proposed**: the system's own responder through `ctypes`: `DNSServiceRegister` on macOS (libSystem),
  `DnsServiceRegister` on Windows 10 and later (dnsapi). No dependency. The Windows call is **to verify** with a
  spike.
- Fallback: the `zeroconf` package (LGPL-2.1), if the Windows call proves unreliable.
- Phones browse with their own API (Bonjour on iOS, needing `NSBonjourServices` and the local network permission;
  `NsdManager` on Android). That is in the apps, not in shared code.

## R6. Live state

The pedal sends no notifications. Studio's page polls `rig` every 450 ms; `gen` and `loads` in the answer move when
anything changes. The service polls the same way (300 ms, only while someone is subscribed, skipped when another
call holds the lock) and sends the state only when it changed. Meters are polled only for a remote that asks.

The pedal does **not** report: its footswitch mode (preset, stomp, scenes), the toggle state of control links (MIDI
out, parameter, ALT), or whether the tuner, looper or drums are running. So the phone's buttons for those are
momentary, without a lit state. Showing them needs a new firmware message (a protocol number after 31) and memory
that several branches are competing for.

## R7. Making the pedal do things

- The chain, scenes, volume and tempo: the existing `edit` operation. Presets: `load`.
- The pedal reads program and control changes on its USB MIDI port (`src/midi/midi.c`) when GLOBAL, MIDI, INPUT
  includes USB and the channel matches. Its chart (`src/ui/midi_control.c`) has tap tempo (CC 70), tuner (58),
  looper (60 to 64), drums (93), CTRL 1 to 4 (71 to 74). A preset's own MIDI links override the chart.
- The pedal passes every channel message it receives to both its outputs, TRS included. A MIDI button therefore
  also reaches gear on the pedal's TRS output, with no extra hardware on the computer.
- The pedal's echo of these messages comes back to the computer; the SysEx reader must ignore it (**test**).
- `htmidi.Port.send` uses `midiOutLongMsg` on Windows. Whether short channel messages pass through it with the
  pedal's driver is **to verify** on hardware; if not, `midiOutShortMsg` is added.

## R8. Starting at login

| | Windows | macOS |
|---|---|---|
| Mechanism | value under `HKCU\...\CurrentVersion\Run` (`winreg`) | LaunchAgent plist in `~/Library/LaunchAgents` |
| Command | `waveod-studio.exe service run` (from sources: `pythonw -m waveod_studio service run`) | the app's binary with the same arguments |
| Rights | user | user |

Moving the downloaded app breaks the entry; Studio checks and repairs it on start. **To verify**: Windows firewall
and macOS firewall prompts for the packaged app, and whether macOS asks for local network permission to advertise.
