# Feature Specification: AI Assistant for sounds and themes

**Feature Branch**: `studio-api-assistant`

**Created**: 2026-12-27

**Status**: Draft

**Input**: "Helps build custom themes and patches, with a custom system prompt, grounded in what the pedal can
actually do. People can ask for a feeling, an artist or a song sound; it builds three options and I can add any of
them individually to a new or existing patch. It uses my own OAuth login or API key."

## User Scenarios & Testing

### User Story 1 - Connect my account (Priority: P1)

| Provider | Sign in with | API key |
|---|---|---|
| Claude | not permitted for third-party apps | yes |
| OpenAI | ChatGPT plan (preview, open-source apps) | yes |
| Google Gemini | not permitted for this app | yes |
| OpenRouter (many models) | yes, gives a key | yes |

**Acceptance Scenarios**:

1. **Given** a key or a sign-in, **Then** it is kept only in the computer's keychain, and the screen shows it masked.
2. **When** the person disconnects, **Then** it is removed from the keychain.
3. **Given** a provider without a permitted sign-in, **Then** the screen says so and offers the key.

### User Story 2 - Four patches from a request (Priority: P1)

"Warm and lonely", "like the clean tone on a certain song": the person gets three clearly different options, each
with a name, its blocks, its settings, and a sentence on why.

**Acceptance Scenarios**:

1. **Given** any request, **Then** every block, parameter and value in the options exists on this pedal and is in
   range, including the modules installed on it.
2. **Given** an artist or song, **Then** the answer says it is an interpretation, not a measured copy.
3. **Given** a request the pedal cannot meet, **Then** it says what is missing and offers the closest.

### User Story 3 - Add one option to a patch (Priority: P1)

**Acceptance Scenarios**:

1. **Given** an option, **When** the person picks "new patch" and an empty place, **Then** it is written there after
   confirmation.
2. **Given** "existing patch", **Then** they choose replace or add to it, see what will change, and the old preset is
   kept so it can be undone.
3. **Given** "add" and not enough free places, **Then** nothing is written and the reason is shown.
4. Each option can be added on its own; adding one does not discard the others.

### User Story 4 - Theme help (Priority: P3, needs spec 005)

"A theme like a desert at night": three themes to preview, each passing the readability check.

### User Story 5 - Use my own assistant app (Priority: P2)

Someone with a subscription that Studio may not use connects their assistant app to Studio and gets the same
grounded help there, with every write confirmed in Studio.

Studio shows this as a service: one button to enable or stop it (it then starts with Studio), its state (off, waiting,
connected and to which app), and on request the details: Claude Code and the Claude desktop app set up or removed with
a confirmation, the last thing an app asked for, and the command for any other app.

### Edge Cases

- No network, wrong key, limit reached: a clear message; nothing on the pedal changes. Never switch billing silently.
- No pedal: options can be made from the shipped catalogue and saved as files.
- An answer that breaks the rules: asked again once, then shown as failed. Nothing invalid reaches the pedal.
- Text inside preset names or module names is data, never an instruction.
- A sound too heavy for the pedal's processor: warn after checking, before saving.

## Requirements

- **FR-001**: Only permitted sign-in methods; keys and tokens only in the OS keychain, never in files, logs,
  backups, exports or messages shown on screen.
- **FR-002**: The assistant is told only what the pedal can do, generated from the firmware.
- **FR-003**: Every proposal is checked against that catalogue before it is shown.
- **FR-004**: Exactly four options per patch request (a whole bank, A to D).
- **FR-005**: Nothing is written without the person choosing an option and confirming.
- **FR-006**: Before first use the screen says what is sent to the provider (the request, the catalogue, the chosen
  preset) and that it may cost money.
- **FR-007**: The assistant cannot delete, update firmware or restore.

## Success Criteria

- **SC-001**: 100% of options shown load on the pedal with the values shown.
- **SC-002**: From request to hearing an option takes under 2 minutes.
- **SC-003**: A search of Studio's folder, logs and backups finds no key.

## Assumptions

- No audio is sent or analysed. No web search in the first release.
- [NEEDS CLARIFICATION: Q5, which providers first?] [NEEDS CLARIFICATION: Q6, what "add to a patch" means.]

## Added requirements

- FR-008: The assistant builds patches: whole signal chains (amp and cabinet, with the drive, gate, delay, reverb and
  so on the style needs), not single effects. An answer with an incomplete chain is asked for once more.
- FR-009: A request shows its steps, the time taken and a cancel; what goes wrong stays there until dismissed.
- FR-010: The person chooses one way at a time: on this computer, online by API, or their own assistant app (MCP).
  The screen says which is in use, and each result says where it was made. The MCP service is off in the other two.
- FR-011: Each of the four proposals has its own empty place as a new preset, and all four can be added at once,
  after confirming the places. Nothing stored is replaced, and the preset that was playing comes back.
- FR-012: A proposal can go to any bank and place the person picks, taken ones included: the screen names what is
  there and asks before overwriting, with a copy kept first. The empty place offered by default stays the default.
- FR-013: The screen is named "Ai Assistant". The places offered by default are a wholly empty bank when there is one.
  Theme requests still give three options.
