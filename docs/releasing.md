# Versions and releases

waveod follows [semantic versioning](https://semver.org): `X.Y.Z`, written `vX.Y.Z` in tags and on the pedal.

- **X**: a change that breaks what users keep: a flash format that the previous version cannot read back, an
  effect block whose knobs change meaning, the editor protocol losing a message.
- **Y**: new features, new blocks, a new protocol version that still answers the older messages.
- **Z**: fixes.

Before 1.0.0 the Y digit carries both the features and the breaking changes.

## Where the version lives

| Place | What |
|---|---|
| `VERSION` | `X.Y.Z`, the one source (`tools/version.py`) |
| `studio/pyproject.toml`, `studio/ui/package.json` | the same `X.Y.Z`, set by `tools/version.py bump` |
| the firmware (`cmake/version.cmake`) | `vX.Y.Z` on the tagged commit; `vX.Y.Z+<hash>` on any other, `.dirty` with uncommitted changes; shown in GLOBAL › SYSTEM › VERSION and in the protocol's info (waveod Studio) |
| tags | `vX.Y.Z`, annotated |
| `CHANGELOG.md` | what each version brought |

The update file's own version field (`V122`) is the bootloader's business and never changes.

## Releasing

Everything happens in this repository (github.com/zxmarcos/waveod):

1. `python tools/version.py bump X.Y.Z`, then turn `## Unreleased` in `CHANGELOG.md` into `## vX.Y.Z` (dropping
   its "not in a release yet" line, a one-line summary of the version first), or write that section if there is
   none. Write the same section in `CHANGELOG.pt-BR.md`, with the same heading: the website's build stops when a
   version lacks its translation.
   Build the release image with `tools/portfw.py` and regenerate Studio's sound catalogue from it, so it names
   what this release plays: `python tools/gen_catalog.py FIRMWARE.bin` (needs unicorn; the ELF beside it).
2. Commit ("Release vX.Y.Z") and tag: `git tag -a vX.Y.Z -m "waveod vX.Y.Z"`.
3. Build the release from the tag, apart from the working tree:
   `python tools/buildfw.py out/waveod-vX.Y.Z-app.bin --rev vX.Y.Z --base blobs/QME-200_FW_USB_V1.2.2.bin`
   (the pedal shows `vX.Y.Z`), then the stock effects on their ports and waveod's own effects with them:
   `python tools/portfw.py blobs/QME-200_FW_USB_V1.2.2.bin out/waveod-vX.Y.Z.bin --elf out/waveod-vX.Y.Z-app.elf`
   (`python tools/check_ownfw.py out/waveod-vX.Y.Z.bin --elf out/waveod-vX.Y.Z-app.elf` plays each own effect in
   the emulator).
4. Check it on the pedal (install, play the factory presets, GLOBAL › SYSTEM shows `vX.Y.Z` and the bootloader
   PROTECTED).
5. Push the branch and the tag, then publish the GitHub release:
   `gh release create vX.Y.Z --title "waveod vX.Y.Z" --notes-file <the changelog section>`.
   The workflow `.github/workflows/release.yml` builds the release from the tag on GitHub and attaches:
   - `waveod-vX.Y.Z.bin`: the update file, with the stock effects on their ports and waveod's own effects. It is
     built with the same Arm Toolchain for Embedded, its checksum checked.
   - `waveod-studio-vX.Y.Z-windows.zip`: waveod Studio without Python (`tools/package_studio.py`, PyInstaller).
     It holds the NAM -> Clone converter, built with the static C++ runtime.
   - `waveod-studio-vX.Y.Z-macos.zip`: the same built on a macOS runner, an .app for Apple silicon with the
     pedal's MIDI on CoreMIDI.
   - `waveod-studio-vX.Y.Z-linux-x86_64.AppImage`, `-linux-amd64.deb`, `-linux-x86_64.rpm`: the same built on Ubuntu
     22.04 (glibc 2.35 or later), with Qt WebEngine for the window and the pedal's MIDI on ALSA.
   - `fwports-vX.Y.Z-windows.zip`, `fwports-vX.Y.Z-macos.zip`: fwports as an app of its own, without Python
     (`tools/package_fwports.py`, docs/fwports.md).
   - `SHA256SUMS.txt`, made by the last job over all of them.

   It refuses a tag that differs from `VERSION`, a build that would not show `vX.Y.Z`, a converter that needs the
   Visual C++ runtime DLLs, or a packaged fwports that cannot run Capstone and Unicorn
   (`fwports selftest`). To build an existing tag again: Actions › Release firmware › Run workflow.

Up to v0.2.2 the releases also carried `waveod-vX.Y.Z-stock.bin` (the application over the stock effect library)
and the application's `.elf`; from v0.3.0 they do not. `python tools/mkfw.py` still makes the former, and the
`.elf` is in `build/fw/waveod.elf` after a build.

## The website

The website (`site/`, built by `tools/site.py`, published by `.github/workflows/pages.yml` on GitHub Pages) shows
every tagged version of `CHANGELOG.md` and its translation, `CHANGELOG.pt-BR.md`, and links the latest one's files.
So with each release:

1. Write the version's section in `CHANGELOG.pt-BR.md` too (step 1 above).
2. Nothing else: once Release firmware has attached the files, the website is built again on its own and links
   them. A version shows on the website only when its tag exists and its GitHub release is published (not a draft)
   with `waveod-vX.Y.Z.bin` attached; the download page lists only the files that release has. So pushing the tag,
   a draft release or a failed Release firmware never puts dead links on the website: it keeps showing the
   previous version.

`python tools/site.py --serve` shows it at http://localhost:8000/waveod/ before anything is pushed;
`python tools/site_shots.py` takes the pedal's screens again (`site/shots.txt`) after an interface change.