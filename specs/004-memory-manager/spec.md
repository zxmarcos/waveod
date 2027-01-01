# Feature Specification: Memory manager

**Feature Branch**: `studio-api-assistant`

**Created**: 2026-12-27

**Status**: Draft

**Input**: "Show the pedal's memory and let me easily add and free optional things on the pedal (themes, IRs,
samples, patches and similar)."

## User Scenarios & Testing

### User Story 1 - See what the pedal holds (Priority: P1)

One screen shows each kind of optional content, how much room it has, what is used and what uses it.

| Kind | Room | Add today | Free today |
|---|---|---|---|
| Presets | 240 places | yes | yes (protocol 22) |
| Effect modules | about 1 MB | yes | yes |
| User IRs | 20 slots | yes | **no** (needs firmware) |
| NAM / Clone captures | 33 slots | yes | **no** from Studio (needs firmware) |
| Drum patterns | 20 places | yes | yes |
| Favorites | 128 | yes | yes |
| Custom themes | new (spec 005) | with spec 005 | with spec 005 |

**Independent Test**: on a pedal with known content, every count and size matches.

**Acceptance Scenarios**:

1. **Given** a connected pedal, **When** the screen opens, **Then** each kind shows used and free.
2. **Given** an item used by presets, **When** it is selected, **Then** those presets are named.
3. **Given** content that belongs to the firmware, **Then** it is shown as not removable.

### User Story 2 - Free something safely (Priority: P1)

**Acceptance Scenarios**:

1. **Given** an item to delete, **When** the person asks, **Then** a confirmation names it and the presets that use it.
2. **Given** the confirmation, **When** Studio deletes, **Then** a copy is first saved on the computer and read back.
   If the copy fails, nothing is deleted.
3. **Given** a deleted item, **When** the person restores it, **Then** it returns to the same place, or to a free one
   with the presets that pointed at it updated.

### User Story 3 - Add from one place (Priority: P2)

A file is dropped on the screen; Studio recognises it (IR, NAM, module, preset, preset pack, MIDI pattern, theme),
shows where it will go and what room it takes, and writes it after confirmation.

### Edge Cases

- Pedal unplugged during a delete: the vault copy stays and the screen says the state is unknown until read again.
- No free slot: offer to free one; never overwrite without asking.
- A freed Clone block is reusable only after the pedal restarts.
- A firmware update or a return to the original firmware can lose modules; the vault keeps them.

## Requirements

- **FR-001**: Show every kind above with used, free and, where it has one, size.
- **FR-002**: Show which presets (including scenes and the second mic) and favorites use an item.
- **FR-003**: Delete only after confirmation and a verified backup on the computer.
- **FR-004**: Restore any vault item.
- **FR-005**: Verify every write by reading it back, and report failure.
- **FR-006**: Where the pedal's firmware cannot free an item, say so instead of offering the button.
- **FR-007**: Vault copies MUST NOT contain keys or tokens.

## Success Criteria

- **SC-001**: A person finds why there is no room and frees space in under two minutes.
- **SC-002**: Every deleted item can be restored byte for byte.
- **SC-003**: No write or delete happens without a confirmation.

## Assumptions

- "Samples" means NAM / Clone captures and drum patterns. [NEEDS CLARIFICATION: Q3, is storing audio wanted?]
- RAM and processor use per preset stay on the Performance screen.
- Part A (no firmware change) leaves out: dropping a file on the Memory screen (User Story 3; each kind links to the
  screen that adds it), deleting user IRs and captures (part B), and deleting presets from this screen (the Presets
  screen does it, and each one now goes to the vault too).
