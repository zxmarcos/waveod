# Feature Specification: Local model for the AI Assistant

**Input**: "Add a local model option. It launches a series of installers so a local model can be installed and tested.
Use Hugging Face and only reputable models; on macOS, MLX accelerated models that work on the computer."

## User scenarios

1. **Guided setup**: Studio checks the computer (processor, memory, free disk), offers the models that fit with one
   recommended, and runs the steps: install the runtime, download the model, start it, test it.
2. **A server already running** (LM Studio, Ollama, mlx_lm, llama.cpp on this computer) is found and can be used
   with no download.
3. **Use it**: "Local model" is a service on the Assistant screen like the others; no account, key or cost, and
   nothing leaves the computer. It works for sounds and themes.

## Requirements

- FR-001: Nothing is downloaded or installed before the person confirms, having seen from where and how large.
- FR-002: Models come only from a fixed list (publisher, revision and file checksums pinned; open licences); every
  downloaded file is checked against it. Runtimes are pinned releases from their publishers, checked the same way.
- FR-003: A download can be cancelled and resumes where it stopped. Models already on the computer are reused.
- FR-004: The server Studio starts listens on this computer only and stops when Studio closes.
- FR-005: Answers pass the same checks as any provider's (spec 006, FR-003); an invalid one is never applied.
- FR-006: Removing the local model deletes only what Studio downloaded.

## Platforms

Apple silicon: MLX (mlx-lm). Windows x64: llama.cpp. Elsewhere: a server already running.

## Model servers (added)

- FR-007: Besides the model Studio sets up, the person can pick a server they run: Ollama, LM Studio, oMLX,
  mlx-serve, llama.cpp / mlx_lm, Jan, KoboldCpp, GPT4All, or any OpenAI-compatible one by its port. Each is shown as
  running, not running or wanting a key; the port can be changed; a key is kept in the keychain and sent only to this
  computer.
- FR-008: A server's models are listed as it offers them, its cloud models included (Ollama's are meant to be
  used this way). No request follows a redirect, here or to an online provider.
