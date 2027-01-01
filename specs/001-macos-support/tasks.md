# Tasks: Studio tests on Windows and macOS (User Story 1)

- [x] T001 `test_update.py`: run without a built firmware; record progress when the simulated pedal is asked
- [x] T002 `test_pack.py`: expect the missing module when the ARM toolchain is absent
- [x] T003 `studio/run_tests.py`: isolated runner with skip reasons
- [x] T004 `.github/workflows/studio-tests.yml`: Windows and macOS matrix, interface job
- [x] T005 `studio/README.md`: the one command
- [x] T006 Verify on a clean copy on macOS
- [ ] T007 Verify on GitHub's Windows and macOS runners (needs a push)

# Tasks: supported versions and the Mac app

- [x] T008 Python 3.11 minimum (project, launcher, docs)
- [x] T009 Current actions, Python, Node and packages in the workflows
- [x] T010 Shared settings folder, with migration and a test
- [x] T011 macOS package: version, signature, check in CI
- [ ] T012 Verify locally and on GitHub
- [x] T013 macOS: see the pedal again after it restarts (usb/coremidi.py); verify a firmware write from normal mode
- [x] T014 macOS: send with MIDISend, not MIDISendSysex, which the bootloader drops; verify a firmware write
- [x] T015 Show waveod's own version for an update file, not the stock header's V122

Verified 2026-12-26 on a Matribox II Pro from an Apple silicon Mac: a full write of waveod v0.6.0 from the stock
firmware (138 s, one packet resent).
