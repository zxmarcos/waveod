# Implementation Plan: AI Assistant

**Spec**: [spec.md](spec.md). Draft prompt: [system-prompt.md](system-prompt.md).

## Catalogue (grounding)

`tools/gen_catalog.py` runs the built firmware in the emulator, puts every model of every menu into a slot and
records what the pedal reports for it (`Pedal.block()`: parameter names, min, max, step, default, named values,
displayed text). Output: `waveod_studio/catalog.json`, shipped with Studio, stamped with the firmware version.
Installed modules are added at run time from their descriptors (`wvlib.describe`). No firmware change. If the
pedal's version differs from the stamp, Studio checks names against `Pedal.catalog()` and drops what is missing.

## As built (roadmap step 4)

- **Providers** (`assistant/providers.py`, `urllib`): each asks for JSON matching one schema (structured output), not
  a tool call. Claude: Messages API, default model from the account's list, server-side fallback to another Claude
  model when a request is declined. OpenAI: Responses API. ChatGPT plan: the same, streamed, `store: false`.
  OpenRouter: chat completions, only models that list structured outputs. Gemini: `generateContent`.
- **Secrets** (`keychain.py`): macOS Keychain and Windows Credential Manager through `ctypes`; tokens too long for
  one Windows entry are split.
- **Answer**: a note and exactly three options `{name, why, tempo, blocks: [{menu, model, on, params}]}`, or no
  option and a note. `assistant/sounds.py` checks every name, range and step; a bad answer is asked for once more.
- **Try, then save**: a sound is built on the edited preset with the pedal's live edit messages (protocol 18), so it
  is heard before anything is stored; a failure reloads the preset. Save keeps a copy of the replaced preset in the
  vault. "Add" appends after the last block, series only.
- **Own assistant app** (spec 003, story 5): `python -m waveod_studio mcp` talks to the running Studio over
  127.0.0.1 with a token in a file only this user can read, and only while the person has it switched on. Tools:
  read the catalogue, read the preset, propose sounds. There is no apply tool: the person applies on the screen.
- **Tests**: `tests/test_assistant.py`; `assistant_sounds` in `tests/test_emulator.py`.

## Risks

- No provider has been called for real yet: the adapters follow the documentation read on 2026-12-27 and recorded
  answers. Least certain: structured output on the ChatGPT plan route and Gemini's `responseJsonSchema`.
- Sound quality depends on the model's knowledge; the catalogue says nothing about the models' character. A short
  note per model, from `docs/`, would help.
- The whole catalogue (about 28,000 characters) goes with every request and costs tokens.
