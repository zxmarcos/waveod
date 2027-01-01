# waveod for Android phones and tablets

The mobile companion to waveod Studio. It controls the pedal through a computer on the same network: the pedal stays
plugged into the computer by USB, and the phone or tablet talks to the computer. The screens are the ones the iOS app
uses (`studio/ui/src/phone/`); Android adds a small Kotlin shell and runs the shared Python client.

This is an early version (0.1.0). There is no release or store listing: you build it yourself.

## What it does

- Presets, Stomp and Scenes, with knobs or sliders, tap tempo, tuner and looper, and quick knobs.
- An Advanced tab (chain, preset, pedal settings, drums) and the Full view, which is Studio's own page.
- Finds the computer by scanning the local network, or takes a typed address; pairs with it; reconnects when you come
  back to the app.
- Links in the Full view open in the device's browser.
- Studio's themes, and the screen stays on while the app is open. Back closes an open panel or the Full view.
- With no computer paired, a demonstration pedal to try the screens.

## What it does not do yet

- **A pedal plugged into the phone or tablet.** The pieces that talk to it (`MidiBridge.kt`,
  `studio/waveod_studio/usb/androidmidi.py`) have read a real pedal, but the screens do not use them.
- **Files.** Nothing that opens or saves a file works: importing or exporting presets and packs, backup and restore,
  adding NAM captures, IRs, drums, effects or themes from a file, and choosing a firmware or memory dump file. The app
  has no file picker or share step, unlike the iOS app. The Full view says "This can only be done on the computer"
  (or that Full access is needed) instead of doing it. A backup taken from the app keeps nothing: take it on the
  computer.
- **Full access is only partly usable.** The computer can give a paired device that level (see
  [docs/remote.md](../docs/remote.md)). What needs no file, such as deleting or a firmware update that the computer
  downloads itself, has not been tried from Android.
- **AI assistant on the device**: a TODO, see `specs/007-android-app/spec.md`, story 8.
- Footswitch tiles and custom layouts.

## What has been tried

| Where | What |
|---|---|
| Emulator, Android 16 | pairing, presets and banks by touch, the volume knob, Stomp, Scenes, Tuner, Advanced, Full view, light theme, landscape, changing the port, reconnecting, forgetting the computer |
| Tablet, Android 15 | the app installs and starts; its screens and pairing are not checked yet |

With the current code, the emulator was checked again for pairing at the Full access level, the Full view, its message
for export and backup, and opening a link. The pedal behind the emulator tests was the firmware emulator, not a real
one. Sliders, the Looper, a connection
without TLS and languages other than English were not tried. The app asks for Android 7.0 or newer, but nothing
older than Android 15 has been tried. Builds have only been made on macOS with Apple silicon.

## Build it

### 1. Install the tools

| Tool | Version | Notes |
|---|---|---|
| Android Studio | 2026.2 | brings the Java the build uses, and installs the SDK |
| Android SDK | platform 36, build tools 36.0.0, platform tools | installed from Android Studio |
| Python | 3.15 | must run as `python3.15`; the build uses it to compile the app's Python |
| Node.js | 20.19 or newer on 20, or 22.12 or newer | builds the screens |
| Git | any recent one | |

Gradle 9.9.4 (through the wrapper), the Android Gradle plugin 9.5.3, Chaquopy 17.2.0 and AndroidX WebKit 1.18.0 are
downloaded by the first build. You do not install them.

### 2. Set up the Android SDK

1. Open Android Studio and finish its setup wizard. It shows Google's SDK licence: read it and accept it yourself if
   you agree. The build does not run without it.
2. In **Settings › Languages & Frameworks › Android SDK**, check that **Android 16.0 (API 36)** is installed, and
   under **SDK Tools** that **Android SDK Platform-Tools** is. Install **Android Emulator** there too if you want one.
3. Tell the shell where the SDK and Java are. On macOS, with the default places:

```bash
export ANDROID_HOME="$HOME/Library/Android/sdk"
```

```bash
export JAVA_HOME="/Applications/Android Studio.app/Contents/jbr/Contents/Home"
```

```bash
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH"
```

On Linux and Windows the SDK is elsewhere (Android Studio shows the path on the same settings page), and on Windows
you run `gradlew.bat` instead of `./gradlew`. Neither has been tried.

### 3. Get the sources and build

Clone the repository and switch to the branch with the app:

```bash
git switch android-app
```

Build the screens. Do this again whenever something under `studio/ui` changes:

```bash
(cd studio/ui && npm ci && npm run build:phone)
```

Build the app:

```bash
(cd android && ./gradlew :app:assembleDebug)
```

The result is `android/app/build/outputs/apk/debug/app-debug.apk`, about 42 MB, for `arm64-v8a` devices and
`x86_64` emulators. You can also open the `android/` folder in Android Studio and press Run, after building the
screens.

The build needs nothing from other branches: the computer service's client is already in this one.

## Run it

### On an emulator

Create a virtual device in Android Studio under **Device Manager** (a phone or tablet with an API 36 image). Then
list the names:

```bash
emulator -list-avds
```

Start one, with its name in place of `NAME`:

```bash
emulator -avd NAME
```

Install and open the app:

```bash
(cd android && ./gradlew :app:installDebug)
```

```bash
adb -e shell am start -n io.github.mattlalumiere.waveod/.MainActivity
```

`installDebug` installs on every connected device and emulator. To choose one, set `ANDROID_SERIAL` to its name from
`adb devices`.

### On a phone or tablet

1. In the device's settings, open **About**, tap **Build number** seven times, then turn on **USB debugging** under
   **Developer options**. The menus differ a little between makers.
2. Plug it into the computer and accept the debugging question on its screen.
3. Check that it is listed:

```bash
adb devices
```

4. Install:

```bash
(cd android && ./gradlew :app:installDebug)
```

A debug build is signed with your computer's debug key. To replace a copy built on another computer, uninstall it
first; that also removes its pairing.

### Pair it with a computer

Set up remote control on the computer as [docs/remote.md](../docs/remote.md) says (from the sources, it needs
Studio's `service` extra). Then, in the app, open Settings, press **Find servers**, press **Pair**, check that the
device and the computer show the same six digits, and press **Allow** on the computer.

On an emulator, type the address `10.0.2.2` to reach the computer it runs on.

What you pair with controls that computer's pedal for real. A newly paired device has the Play level, which stores
nothing on the pedal.

## Test

From the repository root, the app's Python and the shared phone client, without a pedal or a phone:

```bash
python3 studio/run_tests.py androidmidi android_host mobile
```

The computer service's tests also need the `cryptography` package; without it they skip:

```bash
python3 -m venv /tmp/waveod-venv
```

```bash
/tmp/waveod-venv/bin/pip install cryptography
```

```bash
/tmp/waveod-venv/bin/python studio/run_tests.py remote_server remote_policy remote_owner
```

The screens' type check:

```bash
(cd studio/ui && npm run check)
```

The Kotlin code has no unit or instrumented tests yet.

## How it fits together

| File | What it does |
|---|---|
| `app/src/main/kotlin/.../MainActivity.kt` | the web view with the bundled screens, the system bars, Back |
| `app/src/main/kotlin/.../Shell.kt` | answers the screens' calls: pairing, the connection, the server scan, links; refuses file actions |
| `app/src/main/kotlin/.../Credentials.kt` | keeps the pairing, encrypted with an Android Keystore key |
| `app/src/main/python/android_host.py` | runs `studio/waveod_studio/mobile/host.py` and the scan |
| `app/build.gradle.kts` | takes the screens and the Python straight from `studio/`, with no copy |

The calls between the screens and the app are in
[contracts/bridge.md](../specs/007-android-app/contracts/bridge.md), and the protocol with the computer in
[the service's contract](../specs/010-remote-service/contracts/remote-api.md). The rest of the design is in
[specs/007-android-app](../specs/007-android-app/).

## Troubleshooting

| What you see | What to do |
|---|---|
| "Build the screens first" | run the `npm` command of step 3 |
| "SDK location not found" | set `ANDROID_HOME`, or write `sdk.dir=/path/to/sdk` in `android/local.properties` |
| Gradle finds no Java, or an old one | set `JAVA_HOME` as in step 2 |
| The build cannot find Python 3.15 | install it, and check that `python3.15 --version` works |
| A licence has not been accepted | accept it in Android Studio's SDK settings |
| Files named like "name 2" in build folders, builds that fail or stall | the checkout is in a folder a cloud service syncs (iCloud Drive's Documents does this): move it elsewhere |
| `adb devices` says `unauthorized` | accept the question on the device's screen |
| `INSTALL_FAILED_UPDATE_INCOMPATIBLE` | uninstall the copy on the device, then install again |
| "Update Android System WebView" | update it in the Play Store, then open the app again |
| Find servers finds nothing | check that remote control is on, that both are on the same network (guest networks often keep devices apart), the port, and the computer's firewall. A scan takes about 15 seconds. Or type the address |
