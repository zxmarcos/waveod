# Feature Specification: Studio API and its reference

**Feature Branch**: `studio-api-assistant`

**Created**: 2026-12-27

**Status**: Draft

**Input**: "Give Studio a proper API that the UI and the features below use, with a complete API doc."

## User Scenarios & Testing

### User Story 1 - One documented way into Studio (Priority: P1)

Someone adding a feature finds every operation Studio can do on the pedal in one reference: what it takes, what it
returns, what it changes and how it fails. The screens use those same operations.

**Independent Test**: pick any operation in the reference, call it against the emulated or a pretend pedal, and get
the documented result.

**Acceptance Scenarios**:

1. **Given** a new public operation without a reference entry, **When** the tests run, **Then** they fail and name it.
2. **Given** an operation that writes to the pedal, **When** its entry is read, **Then** it says what is replaced,
   whether a backup is made and which confirmation the screen shows.
3. **Given** the existing screens, **When** the change is in, **Then** they behave as before on Windows and macOS.

### User Story 2 - Other tools drive Studio (Priority: P3, depends on open question Q2)

A person's assistant app asks Studio for the current preset or proposes a change, and Studio asks the person before
anything is written.

**Independent Test**: connect a test client to the running Studio and read the preset list.

**Acceptance Scenarios**:

1. **Given** outside access is off (the default), **When** a program tries to connect, **Then** nothing answers.
2. **Given** it is on, **When** a client asks for a write, **Then** Studio shows its own confirmation first.

### Edge Cases

- No pedal, or one with an older protocol: each operation says which it needs and fails with a stable code.
- Two callers at once: calls to the pedal still happen one at a time.
- A long operation (backup, firmware update): progress and cancel are part of the contract.

## Requirements

- **FR-001**: Every operation the screens or the new features use MUST be part of one API, grouped by subject.
- **FR-002**: The reference MUST cover 100% of public operations: parameters, results, errors, effect on the pedal,
  lowest pedal protocol.
- **FR-003**: A test MUST fail when the reference and the API disagree.
- **FR-004**: Errors MUST carry a stable code as well as a translated message.
- **FR-005**: No operation may return or log a secret.
- **FR-006**: Existing behavior, file formats and command line MUST stay the same.
- **FR-007**: Access from outside Studio, if built, MUST be off by default, limited to the same computer and the
  same user, and MUST NOT allow firmware updates or bulk restores.

## Success Criteria

- **SC-001**: Every public operation has a reference entry, checked on every change.
- **SC-002**: All tests that pass today still pass, with no change in what the screens do.
- **SC-003**: The memory, theme and assistant features reach the pedal only through the API.

## Assumptions

- The reference is written in English only; screen texts stay translated as today.
- The classic Tkinter window is not moved onto the API in this work.
