# Implementation Plan: Studio tests on Windows and macOS

**Spec**: [spec.md](spec.md), User Story 1 (FR-001, FR-002, FR-003). Stories 2 and 3 are not planned yet.

## Approach

- **One runner**, `studio/run_tests.py` (standard library), used both locally and in CI. It runs each
  `studio/tests/test_*.py` in its own process, with a temporary home folder and the real MIDI ports hidden, so a
  run cannot touch the user's settings or a connected pedal.
- **No build needed**: `test_update.py` uses the built `out/QME-200_waveod.bin` when there is one, else the stock
  image in `blobs/`. `test_pack.py` expects the module to be missing when it cannot be built.
- **Skipped**: `test_emulator.py` needs a built firmware and an ELF; the runner says so.
- **Workflow**, `.github/workflows/studio-tests.yml`: Windows and macOS, Python 3.10 (the declared minimum) and
  3.13. Also loads the system MIDI API, checks the version and the translations, and type-checks and builds the
  interface.

## Constitution check

No product code changes (I, II). Tests need no pedal (III). No new runtime dependency (V).

## Not covered

Firmware tests, packaging the app, and branch protection (the repository owner's setting).

---

# Implementation Plan: supported versions and the Mac app (User Story 2, FR-004, FR-005, FR-009)

- Versions: Python minimum 3.11, CI on 3.11 and 3.15, builds on 3.15, Node 26, current actions and packages.
- Settings: one `waveod_studio/paths.py` for both interfaces (Principle II). On macOS an existing
  `~/waveodStudio/session.json` is copied to the new folder, and the old one is left in place.
- Packaging: on macOS, build in a temporary folder (outside synced folders), write the version into
  `Info.plist`, sign again (ad hoc) and fail the build if the signature does not verify.
- CI packages the macOS app and checks it, so these stay fixed.
