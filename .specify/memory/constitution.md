# waveod Studio Constitution

Scope: `studio/` and the tools that package it. Firmware changes follow `docs/verification.md`.

## Core Principles

### I. Every platform keeps working (NON-NEGOTIABLE)
Windows and macOS are both supported. A change for one platform MUST NOT change behavior on the other, and
MUST pass the automated tests on both before it is merged.

### II. Platform code is isolated
Operating-system specifics live behind one shared interface (as `usb/htmidi.py` does for winmm and CoreMIDI).
Features MUST NOT scatter platform checks through unrelated code.

### III. Tests run without hardware
Tests MUST NOT need a pedal and MUST NOT write to one that happens to be connected. A test that needs an
optional tool or file (ARM toolchain, built firmware) MUST skip with a message, never fail.

### IV. User data and the pedal come first
Preset, backup and firmware formats stay readable across versions and platforms. Anything that writes to the
pedal keeps its confirmation, and a flashing change MUST be verified on a real pedal before release.

### V. Small dependencies
The core stays on the Python standard library. A new dependency needs a stated reason, a license entry in
`THIRD_PARTY.md`, and availability on every supported platform.

## Development Workflow

- Work lands on `development` first; `main` receives it only when tests pass on both platforms.
- A feature or behavior change starts with a spec under `specs/`. A bug fix needs a test that reproduces it.
- User-visible text goes through the translation catalog (`python tools/i18n.py check --strict`).

## Governance

Reviews check changes against this constitution. Amendments are made by pull request and bump the version.

**Version**: 1.0.0 | **Ratified**: 2026-12-26 | **Last Amended**: 2026-12-26
