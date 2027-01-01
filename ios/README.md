# waveod for iPhone and iPad

A companion to waveod Studio: play and set up the pedal from an iPad or iPhone, over your network. The pedal stays
plugged into a computer by USB; the app talks to Studio on that computer. Without a computer it shows a
demonstration pedal.

It is for people who build it themselves: it is not in the App Store or TestFlight.

## What it does

- **Simple view**: presets, stomp switches and scenes; knobs or sliders for volume, tempo and block settings; tap
  tempo; three quick knobs per preset; tuner and looper; marks on what differs from the stored preset, and revert;
  Studio's themes; five languages.
- **Advanced** (a switch in Settings): a tab for the chain, preset names and copies, scenes, the pedal's global
  settings and drums.
- **Full view** (the Full button): Studio's own screens, with what the computer allows this device to do. Files are
  picked and saved on the device.
- **Connection**: scans the local network for the computer (TCP 47815 unless changed) or takes an address; TLS on by
  default; pairing with a six digit code.
- **More than one computer**: pair with several and choose which one is in use; forget any of them.

## What it does not do

- No direct USB connection to the pedal.
- No custom layouts, footswitch tiles or MIDI tiles.
- No AI model runs on the device. The Full view can use an online assistant already set up on the computer.
- Keys, sign-ins, TONE3000 and remote control itself are set up on the computer only.
- The computer is found by scanning. If its address changes, find it and pair again.
- No tuner pitch or looper state: the pedal shows them.

The list shared with the Android app, with more detail, is
[specs/008-ios-app/features.md](../specs/008-ios-app/features.md).

## What you need

| | Version used to write this | Notes |
|---|---|---|
| Mac with Xcode | Xcode 27.3 | with an iOS platform and simulator installed (Xcode, Settings, Components) |
| Node.js | 22.23.2 | 20.19 or later, or 22.12 or later |
| Python | 3.15 | on the Mac, for the tests and translation tools; 3.11 or later |
| iPhone or iPad | iPadOS 26.7 | iOS 17 or later; the simulator is enough to try the app |

An Apple ID is enough to run it on your own device. A paid developer membership is not needed.

## Build

All commands run from the repository root.

The Python runtime the app embeds (python.org's iOS framework, about 86 MB, checked against a pinned SHA-256; once):

```bash
ios/Scripts/fetch_python.sh
```

The app's screens (again after changing anything under `studio/ui`):

```bash
cd studio/ui && npm ci && npm run build:phone && cd ../..
```

### On the simulator

In Xcode: open `ios/Waveod.xcodeproj`, choose the `Waveod` scheme and a simulator, press Run.

From the command line:

```bash
xcodebuild -project ios/Waveod.xcodeproj -scheme Waveod -destination 'generic/platform=iOS Simulator' -derivedDataPath "$TMPDIR/waveod-ios" ARCHS=arm64 build
```

`ARCHS=arm64` is for a Mac with Apple silicon: the Python install step handles one architecture at a time. On an
Intel Mac use `x86_64` (not tried).

List the simulators and start one (use a name from the list):

```bash
xcrun simctl list devices available
```

```bash
xcrun simctl boot "iPad Air 11-inch (M4)"
```

```bash
open -a Simulator
```

Install and start the app. `booted` means the running simulator; with several running, use its identifier instead.

```bash
xcrun simctl install booted "$TMPDIR/waveod-ios/Build/Products/Debug-iphonesimulator/Waveod.app"
```

```bash
xcrun simctl launch booted org.waveod.ios
```

### On your own iPhone or iPad, with a free Apple ID

1. In Xcode, Settings, Apple Accounts: add your Apple ID. It gets a "Personal Team".
2. Connect the device by cable, unlock it and accept "Trust This Computer".
3. On the device, Settings, Privacy & Security, Developer Mode: turn it on and restart. The entry appears once the
   device has been connected to a Mac with Xcode.
4. Put your team identifier in `ios/Local.xcconfig`, a file git ignores:

   ```
   DEVELOPMENT_TEAM = <your team identifier>
   ```

   To find the identifier: in Xcode select the `Waveod` target, Signing & Capabilities, and choose your team. Then
   run the command below, copy the value into `ios/Local.xcconfig`, and undo the change to the project file, so that
   your team is not committed.

   ```bash
   grep DEVELOPMENT_TEAM ios/Waveod.xcodeproj/project.pbxproj
   ```

   ```bash
   git checkout -- ios/Waveod.xcodeproj/project.pbxproj
   ```

5. Choose your device in Xcode and press Run. The first time, the device refuses to open the app: on it, go to
   Settings, General, VPN & Device Management, and trust your developer certificate.

The bundle identifier is `org.waveod.ios`. If Xcode says it is not available to your team, use your own: change it in
Signing & Capabilities, or add `PRODUCT_BUNDLE_IDENTIFIER=com.example.waveod` to the `xcodebuild` command.

From the command line instead of step 5:

```bash
xcodebuild -project ios/Waveod.xcodeproj -scheme Waveod -destination 'generic/platform=iOS' -derivedDataPath "$TMPDIR/waveod-ios" -allowProvisioningUpdates build
```

```bash
xcrun devicectl list devices
```

```bash
xcrun devicectl device install app --device <identifier> "$TMPDIR/waveod-ios/Build/Products/Debug-iphoneos/Waveod.app"
```

```bash
xcrun devicectl device process launch --device <identifier> org.waveod.ios
```

With a free Apple ID the app stops opening after 7 days. Build and install it again; its settings and pairing stay.

## Connect it to your computer

On the computer, turn on remote control and press "Pair a mobile device": see
[docs/remote.md](../docs/remote.md). The computer needs a Studio with remote control, such as the one in this
checkout. In the app, open Settings, press "Find servers" or
type the address, press Pair, check that both screens show the same number and press Allow on the computer. Allow the
app to find devices on the local network when iOS asks.

A new device may only play: nothing is stored on the pedal. Saving needs **Edit**, and files, deletes, restores and
firmware need **Full**, both given on the computer. Full needs the secure connection, and a firmware update still
waits for a yes on the computer. Make a backup before the first change you want to be able to undo.

## Working on it

The screens run in a desktop browser with the demonstration pedal:

```bash
cd studio/ui && npm run dev:phone
```

Then open `http://127.0.0.1:5174/phone.html?demo`.

| Part | Where |
|---|---|
| Screens (shared with Android) | `studio/ui/src/phone/` |
| Python on the device: connection and calls | `studio/waveod_studio/mobile/host.py` |
| Swift: web view, bridge, scan, pairing secret, files | `ios/Waveod/` |
| What the page and the app say to each other | [contracts/bridge.md](../specs/008-ios-app/contracts/bridge.md) |

## Tests

None of these needs a pedal.

```bash
python3 studio/tests/test_mobile.py
```

```bash
cd studio && python3 run_tests.py coremidi link update && cd ..
```

```bash
cd studio/ui && npm run check && cd ../..
```

```bash
python3 tools/i18n.py check --strict
```

After changing texts under `i18n/`, run `python3 tools/i18n.py gen` and commit what it writes. There are no Swift
tests yet.

The app can also check that Studio's Python core runs on iOS, without opening any device. Its report is `trial.txt`
in the app's Documents folder, and it is shown on screen:

```bash
xcrun simctl launch --terminate-running-process booted org.waveod.ios -trial
```

## Troubleshooting

- **"run ios/Scripts/fetch_python.sh first"** or **"run 'npm run build:phone' in studio/ui first"**: do that step.
- **"lib-arm64 x86_64: No such file or directory"**: the build asked for two architectures. Add `ARCHS=arm64`.
- **The screens do not change after editing them**: run `npm run build:phone` before building the app.
- **Odd build or signing errors in a folder synced by iCloud** (files named like `name 2`, or "resource fork, Finder
  information, or similar detritus not allowed"): remove the copies, keep build output outside the synced folder as
  the commands above do, or move the checkout.
- **Signing fails**: check `ios/Local.xcconfig`, and that the Apple ID is still signed in to Xcode.
- **The app does not open on the device**: trust the certificate (step 5), or install it again after 7 days.
- **The computer is not found**: same network (guest Wi-Fi often separates devices), local network access allowed for
  waveod in the device's settings, the same port and TLS choice on both, and the computer's firewall. Type the
  address by hand.
- **The computer's address changed**: forget it in Settings and pair again.
- **"This needs Full access"**: set the device to Full on the computer, then close and reopen the app.
