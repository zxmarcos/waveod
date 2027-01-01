# Feature Specification: Theme manager

**Feature Branch**: `studio-api-assistant`

**Created**: 2026-12-27

**Status**: Draft

**Input**: "Let artists build custom themes, preview them and put them on the pedal."

## User Scenarios & Testing

### User Story 1 - Make and preview a theme (Priority: P1)

An artist starts from a built-in theme, changes colours by meaning (ground, text, accent, warnings, one pair per
effect family, optionally the six position hues of the rainbow themes) and sees pictures of the pedal's main screens
change at once. The theme is saved as a file that can be shared.

**Independent Test**: create, save, reopen and get the same colours, with no pedal.

**Acceptance Scenarios**:

1. **Given** a colour pair that is hard to read, **Then** Studio marks it and says which text is affected.
2. **Given** a damaged or newer theme file, **Then** it is refused with a reason, and nothing changes.

### User Story 2 - Put it on the pedal (Priority: P1)

**Acceptance Scenarios**:

1. **Given** a pedal that supports custom themes, **When** the person previews on the pedal, **Then** the screen
   changes without storing anything, and leaving the preview puts the previous theme back.
2. **When** they install it and confirm, **Then** it is stored, can be chosen on the pedal under
   GLOBAL › DISPLAY › THEME by its name, and stays after a restart.
3. **Given** the chosen custom theme is removed, **Then** the pedal shows Dark.
4. **Given** an older firmware, **Then** Studio offers editing and saving and says an update is needed to install.

### Edge Cases

- All stored theme places taken: ask which to replace.
- Older waveod or the original firmware after an install: stored themes are ignored and the pedal shows Dark.
- Two colours made equal by the artist: switching theme on the pedal must still recolour correctly.
- The red of clipping and the amber of warnings must stay distinguishable from the ground.

## Requirements

- **FR-001**: A theme defines every colour role and menu colour the pedal draws with; missing ones come from its
  base theme.
- **FR-002**: Preview of at least the preset, chain, block and settings screens, without a pedal.
- **FR-003**: A theme file that is portable between Windows and macOS, versioned, holding only name, author and
  colours.
- **FR-004**: At least 8 custom themes can be stored on the pedal.
- **FR-005**: Nothing is stored without confirmation; replacing or removing keeps a copy on the computer.
- **FR-006**: A theme can never stop the pedal from starting or make it unrecoverable.
- **FR-007**: Built-in themes keep working and cannot be removed.
- **FR-008**: Themes are created and edited only in waveod Studio. The pedal has no theme editor: it stores, lists,
  shows and selects installed themes, and nothing else.

## Success Criteria

- **SC-001**: An artist goes from a built-in theme to their own on the pedal in under 15 minutes.
- **SC-002**: The colours measured on the pedal's screen equal those of the file.
- **SC-003**: Installing themes costs no preset places.

## Assumptions

- Colours only. Studio's own look is separate and unchanged.
- Previews without a pedal are close drawings, not pixel copies.
