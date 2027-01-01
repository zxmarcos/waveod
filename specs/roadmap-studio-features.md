# Roadmap: Studio API, memory manager, theme manager, AI Assistant

**Status**: Accepted. Step 5 (memory spike) done: [it fits](005-theme-manager/spike.md). Step 4 (assistant for patches, MCP server) built; no provider called for real yet ([tasks](006-ai-assistant/tasks.md), T014 to T018). Step 3 (memory manager, part A) built. Step 6 (firmware, protocol 32) built on branch `custom-themes` and passing on the emulator; the pedal check is open ([tasks](005-theme-manager/tasks.md), T008). Step 7 (Theme screen, memory manager part B, theme help) built in Studio and passing on the emulator, not yet tried on a pedal or in the app window. Steps 1 and 2 done except the pedal check of the catalogue; step 1 also except the check in the app window ([tasks](003-studio-api/tasks.md), T012).

**Base**: `development` at e827d5c (v0.6.1), branch `studio-api-assistant`.

| Feature | Spec | Plan |
|---|---|---|
| Studio API and its documentation | [003](003-studio-api/spec.md) | [plan](003-studio-api/plan.md) |
| Memory manager | [004](004-memory-manager/spec.md) | [plan](004-memory-manager/plan.md) |
| Theme manager | [005](005-theme-manager/spec.md) | [plan](005-theme-manager/plan.md) |
| AI Assistant | [006](006-ai-assistant/spec.md) | [plan](006-ai-assistant/plan.md) |

## Proposed build order

| Step | What | Firmware change | Depends on |
|---|---|---|---|
| 1 | API: service layer for what the new features need, API reference, test that keeps it complete | No | drag to reorder landing, for the presets part only |
| 2 | Sound catalogue generated from the firmware (every model, parameter, range) | No | 1 |
| 3 | Memory manager, part A: see everything, add, free what the pedal can already free, with backups | No | 1 |
| 4 | AI Assistant for patches, with provider sign-in and key storage; MCP server | No | 1, 2 |
| 5 | Firmware spike: measure what themes and slot deletion cost in SDRAM | Build only | `new-themes` merged |
| 6 | One firmware release (protocol 32): custom themes, delete user IR, delete any Clone slot | Yes, real pedal check | 5 |
| 7 | Theme manager, then memory manager part B, then theme help in the assistant | No | 6 |

Steps 1 to 4 need no flashing, so the assistant does not wait for the firmware work.

## What cannot be done as asked

1. **Claude subscription login inside Studio is not permitted.** Anthropic does not let third-party apps offer
   Claude.ai login or use Free, Pro or Max plan credentials
   ([source](https://code.claude.com/docs/en/legal-and-compliance)). Studio offers an API key. To use a Claude
   subscription, the person runs Claude's own app and connects it to Studio through an MCP server (step 4).
   Anthropic's "Sign in with Claude" is identity only; its Linked billing bills a Claude Platform organization
   and needs a back end.
2. **Google AI Pro cannot be used** by a third-party app. Ultra works only in a pilot for a fixed list of apps
   ([source](https://aistudio.google.com/docs/google-ai-plan-in-other-apps)). Gemini is API key only.
3. **ChatGPT plan login is permitted** for open-source, locally run apps
   ([source](https://developers.openai.com/siwc/token-sharing-open-source)). It is a preview with limits, and the
   pages read do not list which plans qualify. A paid or hosted version of Studio would need OpenAI's approval.
4. **The memory manager manages flash, not RAM.** Built-in effects, factory presets and factory cabinets are part
   of the firmware and cannot be removed. The pedal stores no user audio samples.
5. **A theme is colours only.** No fonts, images or layout changes.
6. **Theme preview without a pedal is an approximation** drawn by Studio. An exact one needs the theme on a pedal.

## Main risks

| Risk | Detail | Answer |
|---|---|---|
| Firmware memory | `new-themes` on `development` alone is 384 bytes over. The combined test build fits, with 12 KB spare | Measured (step 5): the prototype fits; `-Os` on `src/editor/` frees 28 KB more |
| Branch combinations | Other feature branches (sleep mode, scene macro, practice source) use the same spare memory | Measure the combined build, not each branch alone |
| Protocol numbers | No branch has moved past 29 today | Claim 30 once, for one release |
| Deleting data | IR and Clone slots have no backup today (`.wvbak` holds presets and global controls only) | Studio copies every item to a local vault and checks it before deleting |
| Provider rules change | ChatGPT plan use is new; all providers can change terms | One adapter per provider; API key always available |
| Keychain on macOS | The app is signed ad hoc, so macOS may ask again after each update | Verify on the packaged app; explain it in the dialog |
| Parallel session | Drag to reorder also edits `webapp.py` and the presets screen | Do the presets part of the API after it lands |

## Memory levers, if the spike does not fit (in order of preference)

1. Shorten the looper buffer by 8 KB. It holds 179 s mono or 89 s stereo today (half of that with undo on), so it
   would lose under 0.1 s.
2. Ship Dark Rainbow, Rainbow and Warm as custom theme files instead of built into the firmware (about 2.9 KB).
3. Drop the two hue ring tables from custom themes.

## Decisions

Accepted on 2026-12-27 when step 1 was started: the recommendations below are the decisions.

| # | Question | Recommendation |
|---|---|---|
| Q1 | Is the build order right, or do you want themes before the assistant? | Order above |
| Q2 | API: only inside Studio, or also reachable by other programs on your computer? | Inside Studio, plus the MCP server over a local socket |
| Q3 | "Samples": NAM / Clone captures and drum patterns, or a new ability to store audio? | Captures and drum patterns. Audio samples would be a separate firmware feature |
| Q4 | May the looper lose about 0.1 s to make room? | Yes, if the spike needs it |
| Q5 | Assistant providers in the first release? | Claude (key), OpenAI (ChatGPT plan or key), OpenRouter (login), Gemini (key) |
| Q6 | "Add to an existing patch": add the option's blocks to the free places, or replace the chain? | Ask each time, default to replace, with the old preset backed up |
| Q7 | Should custom themes build on `new-themes` (rainbow hue rings), and when does it get merged and tried on a pedal? | Yes, merge it before step 5 |

## Not verified

- The memory figures come from the `new-themes` notes; no themes build was made for this work.
- Provider rules were read on 2026-12-27. No provider has been called for real: the ChatGPT preview pages do not
  mention structured output, so prove it with a real account before that sign-in ships.
- Studio's tests: all pass on macOS, the emulator test too against a release-style image built here. Not Windows.
