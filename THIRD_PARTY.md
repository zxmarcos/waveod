# Third-party code, data and tools

waveod itself is MIT licensed (`LICENSE`). These parts come from others, under their own terms.

## In this repository

| Part | Where | Author | Licence |
|---|---|---|---|
| LVGL 9.2.2 | `third_party/lvgl` (git submodule) | LVGL LLC and contributors | MIT |
| NeuralAmpModelerCore | `third_party/nam` (the Clone converter, `tools/clonefit`) | Steven Atkinson and contributors | MIT (`third_party/nam/LICENSE`) |
| Eigen | `third_party/nam/Dependencies/eigen` | the Eigen authors | MPL-2.0 (`COPYING.MPL2`, with the files under the other `COPYING.*`) |
| nlohmann/json | `third_party/nam/Dependencies/nlohmann` | Niels Lohmann | MIT |
| musl's single-precision sinf, cosf, expf, logf | `src/board/qme200/libm.c` (ported) | the musl authors (derived from FreeBSD's msun, Sun Microsystems) | MIT |
| CMSIS-DSP's real FFT, as the stock Harmony D module runs it | `src/blocks/fx/fft512.h`, `fft_tables.h` | Arm Limited | Apache-2.0 |
| Barlow Semi Condensed | `assets/fonts`, `studio/ui/src/assets/fonts` | Jeremy Tribby | SIL Open Font License 1.1 (`assets/fonts/src/OFL.txt`) |
| IBM Plex Sans and Mono | `studio/waveod_studio/fonts` | IBM | SIL Open Font License 1.1 (`studio/waveod_studio/fonts/OFL.txt`) |
| Practice loops, cut and assembled from Guitar-TECHS (not in the firmware) | `assets/practice` (changes listed in its README) | Hegel Pedroza, Termeh Taheri, Wallace Abreu, Ryan M. Corey, Iran R. Roman | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| The stock firmware update V1.2.2 | `blobs/` | Sonicake | Sonicake's (see `blobs/README.md`) |

The ports of the stock effects (`src/blocks/amps`, `drives`, `mods`, `delays`, `reverbs`, `dyn`, `fx`, `wah`,
`eq`, `clone`) and the tables generated from the stock firmware (`src/fw/globals_default.c`,
`src/fw/preset_default.c`, `src/board/qme200/board_v122.h`, the USB descriptors) are waveod's C written from the
stock firmware's machine code, so that both play and store the same; see `docs/stock_port.md`.

## In waveod Studio's download

`tools/package_studio.py` puts these in the app (`waveod-studio-vX.Y.Z-windows.zip`, `-macos.zip` and the Linux packages), each under its
own terms:

| Part | For | Licence |
|---|---|---|
| Python | the app's interpreter (PyInstaller) | PSF License |
| pywebview | the window | BSD-3-Clause |
| PySide6 with Qt and Qt WebEngine (Linux only) | the window's engine | LGPL-3.0; Chromium's parts under their own; source: https://download.qt.io/official_releases/QtForPython/ |
| QtPy (Linux only) | pywebview's way to Qt | MIT |
| sounddevice, with PortAudio | Reamp and the preset levelling | MIT, MIT |
| cryptography (with OpenSSL, cffi and pycparser) | remote control from a phone: the computer's certificate, which Python's standard library cannot make | Apache-2.0 or BSD-3-Clause (Apache-2.0; MIT; BSD-3-Clause) |
| the NAM -> Clone converter | `tools/clonefit` (with the NAM, Eigen and nlohmann parts above) | as above |

## In fwports' download

`tools/package_fwports.py` puts these in the app (`fwports-vX.Y.Z-windows.zip`, `-macos.zip`), each under its own
terms:

| Part | For | Licence |
|---|---|---|
| Python | the app's interpreter (PyInstaller) | PSF License |
| pywebview | the window | BSD-3-Clause |
| Unicorn Engine 2.1.4 | the emulator (the bit-for-bit check) | GPL-2.0; source: https://github.com/unicorn-engine/unicorn/tree/2.1.4 |
| Capstone 5.0.9 | the disassembler (the delinker) | BSD-3-Clause |

## In waveod for Android

Built from `android/`; nothing is released yet.

| Part | For | Licence |
|---|---|---|
| Chaquopy | Python inside the app | MIT |
| AndroidX WebKit | the bridge between the app's screens and the app | Apache-2.0 |
| Python, with OpenSSL and SQLite | the app's interpreter | PSF License; Apache-2.0; public domain |

## Used, not included

| Tool | For | Licence |
|---|---|---|
| Arm Toolchain for Embedded | the firmware and the modules | Apache-2.0 with LLVM exceptions |
| CMake, Ninja | the builds | BSD-3-Clause, Apache-2.0 |
| Unicorn Engine, Capstone | the ARM emulator (`tools/emu.py`) and the checks | GPL-2.0, BSD-3-Clause |
| NumPy | the checks | BSD-3-Clause |
| Svelte, Vite, TypeScript | waveod Studio's interface (`studio/ui`) | MIT, MIT, Apache-2.0 |
| pywebview | waveod Studio's window (`--web`) | BSD-3-Clause |
| Ghidra | reading the stock firmware | Apache-2.0 |
