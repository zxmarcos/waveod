# Implementation Plan: waveod service

**Branch**: `remote-service` | **Date**: 2026-12-27 | **Spec**: [spec.md](./spec.md) | **Research**:
[research.md](./research.md) | **Contract**: [contracts/remote-api.md](./contracts/remote-api.md)

## Summary

A network front for Studio's existing `Api`: TLS with one JSON object per line, paired devices, an allow list and
pushed state. Whoever has the pedal serves it: a headless `service` process, or the Studio window while open. The
phone apps reuse a shared Python client, so their screens make the same calls as over the cable.

## Technical Context

**Language/Version**: Python 3.11+ (server and client), Svelte 5 for the settings panel

**Primary Dependencies**: standard library; `cryptography` on the computer only, to make the certificate

**Storage**: JSON and PEM files in Studio's data folder

**Testing**: `studio/run_tests.py`; a fake `Api` and real TLS on loopback; optional emulator test

**Target Platform**: Windows 10+, macOS; client also iOS and Android

**Performance Goals**: SC-001 to SC-003 of the spec

**Constraints**: off by default; no administrator rights; nothing written to the pedal by tests

## Constitution Check

| Principle | Result |
|---|---|
| I. Every platform keeps working | With remote control off, the only new behaviour is the two lock files. Tests on both. |
| II. Platform code is isolated | Locks, discovery and login entry each behind one module in `remote/`. |
| III. Tests run without hardware | Fake `Api`, loopback, emulator. MIDI ports hidden by `run_tests.py`. |
| IV. User data and the pedal come first | Storing, deleting and restoring need a level set at the computer; firmware is written only after a yes there. |
| V. Small dependencies | One: `cryptography` (stdlib cannot make a certificate), in an optional `service` extra, in the packaged app, listed in `THIRD_PARTY.md`. |

## Architecture

```text
phone app (page)  ->  embedded Python: dispatch.py  ->  local Api  ->  USB      (direct, a later phone phase)
                                                    \->  remote/client.py      (service)
                                                              |  TLS, JSON lines, LAN
computer:                                                     v
  process holding pedal.lock:   remote/server.py -> remote/policy.py -> webapp.Api -> USB MIDI -> pedal
    either  `python -m waveod_studio service run`   (headless, at login)
    or      the Studio window                       (holds studio.lock, so the service stands aside)
```

## Project structure

```text
studio/waveod_studio/remote/
  __init__.py
  wire.py        framing, limits, contract number (client and server)
  client.py      RemoteApi: pairing, pinning, calls, events, reconnect; standard library only, used by the apps
  server.py      TLS listener, sessions, events
  policy.py      allow list per level, argument checks
  files.py       a session's uploads and saved files (full level)
  approval.py    the yes at the computer before a firmware write
  pairing.py     window, code, device store
  certs.py       the certificate (imports cryptography)
  live.py        poll and compare the state
  owner.py       pedal.lock and studio.lock
  discovery.py   DNS-SD register (macOS, Windows)
  autostart.py   login entry (macOS, Windows)
  service.py     the headless process: run, status, login on/off
studio/waveod_studio/dispatch.py      {id, name, args} to Api and back, given an allow check; also used by mobile/
studio/waveod_studio/api/layouts.py   live_state, layouts, layout_save, layout_delete, run_action
studio/waveod_studio/api/remote.py    the settings panel's operations (never remote)
studio/ui/src/...                     Remote control panel
i18n/*/studio-remote.json
studio/tests/test_remote_*.py, test_layouts.py
docs/remote.md                        for users
```

### Edits to shared files, kept small

| File | Change | Also touched by |
|---|---|---|
| `webapp.py` | two mixins; take `pedal.lock` in `_try`; start and stop the server | iOS (`_ask_path`), studio-api |
| `__main__.py`, `packaging/launcher.py` | the `service` command | studio-api |
| `api/registry.py`, `ui/src/lib/api.ts`, `types.ts`, `docs/studio_api.md` | new operations | studio-api; iOS allow list test must list them |
| `cli.py`, `app.py` | take `studio.lock` | |
| `pyproject.toml`, `THIRD_PARTY.md`, `tools/package_studio.py` | `service` extra | |

`usb/` is not edited, unless R7's Windows check needs `midiOutShortMsg`; `htmidi.py` is being changed by the iOS
work, so that would be agreed with it first.

### For the phone apps

- `dispatch.py` is written here, stdlib only and transport neutral; the iOS work's `mobile/` imports it for direct USB,
  with its own offered and left-out list.
- `remote/client.py` is written here. The app gives it host and port; pairing hands back the 6-digit code before
  Allow; it returns the credentials to the caller (the app keeps them in the Keychain or Keystore, the client writes
  no file); events arrive through a callback.
- `mobile/`, browsing, secure storage, the pairing screen and the surfaces are the apps' (iOS first,
  `specs/008-ios-app`, then Android).
- The service does not serve the phone page to a browser: direct USB needs the page inside the app anyway, a browser
  cannot pin a self-signed certificate, and it would add an HTTP surface.
- Developing without a pedal: `python -m waveod_studio service run --emu FW.bin`.

## Testing without hardware

| What | How |
|---|---|
| Locks and handover | two processes, temporary data folder, one killed |
| TLS, pairing, auth, limits, off by default | server and client on loopback with a fake `Api` |
| Policy | every name in `api/registry.py` is in `play`, `edit` or refused; a new one fails the test |
| State and events | fake `Api` whose state changes |
| Layouts and actions | fake pedal calls and captured MIDI bytes |
| Discovery, login entry | the generated records and files; real registration by hand on each platform |
| End to end | the emulator, skipped without a built firmware |

By hand on real hardware, only with a go-ahead: MIDI actions and latency (they change what the pedal plays; a save
test writes one preset the owner names).

## Phases

| Phase | Delivers | Story |
|---|---|---|
| 1 Foundation | wire, certificate, pairing, server, client, policy, tests | |
| 2 Control | live state, events, `service run`, settings panel | US1 |
| 3 Surfaces | layouts and actions, footswitches, the three defaults; the `edit` level (the phone's first release saves) | US2, US4 |
| 4 Always there | ownership handover, discovery, login | US3 |
| 5 Custom | custom layouts, MIDI actions | US5 |
| 6 Finish | packaging, `docs/remote.md`, real pedal and phone checks | |

The phone side of US1 and US2 needs the iOS app's shell (008, phases 1 and 2). The service and client can be built
and tested before it exists.

## Risks

| Risk | Answer |
|---|---|
| Firewall or guest network blocks the phone | the panel says what to allow; manual address; documented |
| Windows DNS-SD through ctypes is fragile | spike early; `zeroconf` fallback |
| Handover races leave nobody serving | OS-held locks, retries, a test that kills processes |
| A flaw in a network service that can change the pedal | off by default, LAN only, small pre-auth surface, allow list, no destructive operations; security review before release |
| The computer sleeps during a set | say so in the panel; see question 6 |

## Open questions

Each has the answer the documents assume. (Settled with the iOS plan: it builds the phone screens,
and layouts are kept by whoever has the pedal.)

1. **One owner**: the owner serves, with a reconnect of about 2 s when Studio opens or closes (research R2, option
   A)? Or must phones never notice (option B, a much larger change to Studio)?
2. **Destructive operations from a phone**: not at all in the first release (assumed), or allowed with a
   confirmation on the computer's screen?
3. **What a new phone may do**: play and tweak but not save until you raise it at the computer (assumed), or save
   from the start?
4. **Footswitch states**: enough to show preset, scene and block on/off (assumed)? Lit states for tuner, looper,
   MIDI and ALT switches, and the pedal's footswitch mode, need a firmware message and a real pedal test: later, as
   its own task?
5. **MIDI**: through the pedal only, which also reaches its TRS output (assumed)? Or also to gear or software
   connected to the computer (a second port picker)?
6. **Sleep**: should the computer be kept awake while a phone is connected? Assumed: no, documented.
7. **Stomp tiles**: one per block of the preset, lit when on (assumed)? Or what the footswitches A to D do (the iOS
   plan recommends this)? A footswitch press follows the mode the pedal is in, which it does not report: the app
   would have to switch the pedal to stomp mode, or wait for the firmware message of question 4. Both tile kinds
   exist either way; this is about the default.
8. **Dependency**: is `cryptography` acceptable (about 10 MB in the packaged app, an estimate)?
9. **VPN use** (Tailscale and the like use addresses outside the private ranges): refused (assumed), or a switch to
   allow them?

## Recommendation

Accept the assumed answers to 1 to 3 and 8, and build phases 1 to 3 first against the emulator: that gives the
phone apps a working service to develop against, with Presets, Stomp and Scenes, before any handover, discovery or
login work. Leave the firmware message (question 4) until the surfaces have been used at a rehearsal and you know
which missing light actually bothers you.
