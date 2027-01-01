# Feature Specification: Dependable macOS support for waveod Studio

**Feature Branch**: `development`

**Created**: 2026-12-26

**Status**: Draft

**Input**: "Port the PC Configuration tool to Mac OSX, using SpecKit so others can contribute without breaking
other parts of the working code."

## Starting point (measured on macOS 27, Apple silicon, at v0.6.0)

A macOS port already exists: CoreMIDI transport, packaging script, and a release job that publishes a macOS zip.
From the source tree on this Mac: the app builds and opens, and CoreMIDI finds the connected pedal. The pedal did
not answer waveod's protocol, so no pedal feature has been exercised. Of 16 test files, 13 passed, `test_pack.py`
failed (no ARM toolchain), `test_update.py` could not run as intended (no built firmware), and
`test_emulator.py` was not run.

## Found with a pedal (2026-12-26)

Firmware writes from macOS failed for three reasons, now fixed; see
[`docs/update_troubleshooting.md`](../../docs/update_troubleshooting.md#macos-what-was-fixed). The other pedal
features of User Story 3 still need their checklist.

## User Scenarios & Testing

### User Story 1 - A contributor learns at once that a change broke something (Priority: P1)
**Independent Test**: open a pull request that breaks a macOS-only or Windows-only path; it is reported as failing.

1. **Given** a pull request, **When** it is opened or updated, **Then** the tests run on Windows and macOS.
2. **Given** a machine without the ARM toolchain or a built firmware, **When** the tests run, **Then** those
   cases are reported as skipped and nothing fails because of their absence.

### User Story 2 - A Mac user installs and opens the app cleanly (Priority: P2)
**Independent Test**: build from a clean clone, open the app, check its version and data folder.

1. **Given** a clone in a cloud-synced folder, **When** the app is packaged, **Then** its signature verifies.
   (Today it fails on Finder metadata.)
2. **Given** a packaged app, **When** its information is viewed, **Then** it shows the release version
   (today `0.0.0`).
3. **Given** macOS, **When** either interface saves settings, **Then** they go to
   `~/Library/Application Support/waveodStudio` (today the Tk interface uses `~/waveodStudio`).

### User Story 3 - Pedal features behave on macOS as on Windows (Priority: P2)
**Independent Test**: a written checklist run on a Mac with a pedal on waveod firmware.

1. **Given** a connected pedal, **When** each Studio tab is used, **Then** the result matches Windows, including
   backup and restore, re-amping, and firmware update.

### Edge Cases
- Pedal on stock firmware, in update mode, or held by another application.
- Pedal unplugged during an operation.

## Requirements

- **FR-001**: Studio's tests MUST run automatically on Windows and macOS for every pull request.
- **FR-002**: One documented command MUST run the same tests locally.
- **FR-003**: Tests MUST skip, with the reason, when an optional prerequisite is missing.
- **FR-004**: The macOS app MUST carry the project version and a verifiable signature.
- **FR-005**: An existing user's settings MUST survive the move to the standard macOS folder.
- **FR-006**: A contributor guide MUST explain setup, tests, and the spec workflow.
- **FR-007**: [NEEDS CLARIFICATION: are Intel Macs required? Releases are Apple silicon only.]
- **FR-008**: [NEEDS CLARIFICATION: is Developer ID signing and notarization wanted? It needs a paid Apple
  developer account.]

- **FR-009**: Studio's tooling MUST use currently supported releases: Python 3.11 (oldest) to 3.15, the newest
  Node LTS, and current GitHub actions and packages. The firmware toolchain and LVGL are out of scope, since
  they can change what the pedal does.

## Success Criteria

- **SC-001**: A clean Mac clone reaches a passing test run by following the contributor guide alone.
- **SC-002**: No pull request can be merged to `main` with a failing test on either platform.
- **SC-003**: Every item of the pedal checklist is recorded as passing before a macOS release.

## Assumptions

- "PC Configuration tool" means waveod Studio (`studio/`).
- Enforcing SC-002 needs branch protection, set by the repository owner (`zxmarcos/waveod`).
