# Remote control from a phone or tablet

waveod Studio can let the waveod app on an iPhone, iPad or Android device control the pedal over your network. The
pedal stays plugged into the computer by USB, and the phone talks to the computer.

Remote control is **off until you turn it on**, it answers only on your local network, and only devices you paired
can use it.

This is not in a Studio release yet. Until it is, run Studio [from the sources](#run-studio-with-remote-control), or
[build the app](../studio/README.md) yourself. It has been tried on macOS; the Windows parts have not been run yet.

The apps are being developed separately, each with its own build guide:

- iPhone and iPad: [ios/README.md](https://github.com/mattlalumiere/waveod/blob/ios-app/ios/README.md) (on the
  `ios-app` branch until merged)
- Android: [android/README.md](https://github.com/mattlalumiere/waveod/blob/android-app/android/README.md) (on the
  `android-app` branch until merged)

## What you need

- A pedal running waveod, plugged into the computer.
- A Windows or macOS computer with waveod Studio.
- The phone and the computer on the same network. Guest Wi-Fi usually keeps devices apart.

## Run Studio with remote control

From the sources you need Python 3.11 or newer and Node 20 or newer. From the repository root, on **macOS**:

```sh
python3 -m venv .venv && source .venv/bin/activate
pip install -e "studio[web,service]"
(cd studio/ui && npm install && npm run build)
cd studio && python -m waveod_studio --web
```

On **Windows**, in PowerShell:

```powershell
py -m venv .venv
.venv\Scripts\Activate.ps1
pip install -e "studio[web,service]"
cd studio\ui
npm install
npm run build
cd ..
python -m waveod_studio --web
```

## Turn it on

1. Connect the pedal and wait for Studio to show it. The **Pedal** tab is available once a pedal has connected.
2. Open **Pedal › Remote control** and switch on **Allow remote control**.
3. If macOS or Windows asks whether to accept incoming connections, allow it (on Windows, for private networks).

The card then shows the computer's name, addresses and port.

## Pair a phone or tablet

1. On the computer, press **Pair a mobile device**. You have two minutes.
2. In the app, open **Settings** and press **Find servers**. If the computer is not listed, type the address shown in
   Studio's card and check it.
3. Press **Pair**. Both screens show six digits.
4. On the computer, press **Allow** only if the digits are the same.

A new device starts at **Play**. If pairing fails or is refused, press **Pair a mobile device** again. Up to 16
devices can be paired.

**Remove** disconnects a device at once. It has to pair again to come back.

## Access levels

You choose the level of each paired device in Studio, under **Paired devices**. The change applies at once.

| Level | The device may |
|---|---|
| **Play** | choose presets and scenes, switch blocks, turn knobs, press footswitches, send MIDI, edit the remote's layouts. No preset or file on the pedal is changed. |
| **Edit** | also save, rename, copy and move presets, change controls and settings. |
| **Full** | also delete and restore, export and import presets and backups, install effects, captures, IRs and themes, copy the flash, use the assistant with the providers set up on the computer, and update the firmware. |

A few things the pedal remembers by itself, such as looper levels and the drum pattern and volume, can change at
Play, as with any MIDI controller.

The exact list of operations is in the [contract](../specs/010-remote-service/contracts/remote-api.md). What a
particular app offers depends on the app and its version.

### Full access

Studio warns you before giving **Full**. Give it only to a device that is yours: whoever holds it can erase what is
on the pedal. It needs the secure connection, so the button is unavailable while that is off, or for a device paired
while it was off.

A **firmware update** started from a device also waits for you on the computer. Studio's window shows the device,
the file and its version; press **Write it** within 60 seconds. With no Studio window open the update is refused.
Keep the pedal connected and powered until it finishes.

### What stays on the computer

These cannot be done from a device at any level:

- entering API keys, signing in to providers, and setting up assistant apps or local models;
- the computer's preferences and language;
- remote control itself: the switch, port, secure connection, pairing and access levels;
- TONE3000 and other pages that open in a window or browser on the computer;
- the tools that build and measure your own effect modules;
- changing the pedal's USB mode.

A device cannot open files on the computer. What it imports or exports goes through a temporary folder made for that
connection, which is removed when it disconnects.

## Layouts

A device starts with three layouts: **Presets**, **Stomp** and **Scenes**. They can be changed, and more added. The
computer keeps them, so every paired device sees the same ones.

A button can also press the pedal's footswitches or send a MIDI control or program change. MIDI goes through the
pedal's USB MIDI input, so **Settings › MIDI** on the pedal has to take MIDI from USB. The pedal does not say which
footswitch mode it is in, so a footswitch button does what that footswitch does at that moment.

## Port

The port is **47815** unless you change it in the card (1024 to 65535). After changing it, a device that does not
find the computer needs the new number: set **Port** in the app's **Settings**.

## Secure connection

**Secure connection** is on, and should stay on. It encrypts everything with a certificate made on your computer,
and the app refuses a computer whose certificate is not the one it paired with.

You can turn it off, for example to diagnose a connection problem. Then:

- anyone on the same network can read everything sent, including a device's secret key, and use it to control the
  pedal;
- the six digits no longer show that nobody is in the middle during pairing;
- **Full** access is not available;
- devices paired with it on stop connecting. To connect, turn off **Secure connection (TLS)** in the app's Settings
  too (choose **Forget this computer** first if it is paired) and pair again. The app never drops to an unencrypted
  connection by itself.

Turning it back on restores the earlier secure pairings. Remove the devices paired without it: their keys travelled
unprotected.

## Without the window

The service can run with no Studio window. Turn remote control on and pair your devices first.

Switch on **Run at login, without the window** to start it each time you log in (it takes effect at the next login,
and needs no administrator rights). Or run it by hand, from the environment you installed Studio in:

```sh
python -m waveod_studio service run          # serve until stopped with Ctrl+C
python -m waveod_studio service run --pair   # also let one device pair, confirmed in the terminal
python -m waveod_studio service status       # the settings and the paired devices
python -m waveod_studio service login on     # or off
```

It serves only while remote control is on. When you open Studio, the service hands the pedal over, Studio serves the
devices, and the service takes the pedal back when the window closes. Firmware updates from a device need the window.

With a packaged app, the same words follow the program: `waveod-studio.exe service run` on Windows, or
`waveod-studio.app/Contents/MacOS/waveod-studio service run` on macOS. On Windows the packaged program has no
console, so it prints nothing: use the card in Studio, or read `service.log`.

## Files on the computer

Settings, certificate, key and `service.log` are in waveod Studio's data folder:

- macOS: `~/Library/Application Support/waveodStudio`
- Windows: `%APPDATA%\waveodStudio`

Each device has its own secret, and the computer keeps only its SHA-256. The key and `remote.json` are readable by
your user only; anyone who can read your files can read them.

## Troubleshooting

| Problem | What to try |
|---|---|
| There is no **Remote control** card | Connect the pedal and open the **Pedal** tab. If the card is still missing, you are running a Studio without this feature. From the sources on macOS, a cached page can show the old one: quit Studio, delete `~/Library/Caches/org.python.python/WebKit` and start it again. |
| Studio will not start: "Address already in use" | Another Studio is still running. Close it. |
| Remote control could not start | Another program may hold the port: choose another. If it names the `cryptography` package, install the `service` extra. |
| The app does not find the computer | Check that both are on the same network and that remote control is on. Type the address by hand, and check the port and the computer's firewall. |
| It connects at home but not over a VPN | Only private and local network addresses are answered. Some VPNs use other ranges. Access over the internet is not supported. |
| "Pairing is not open" | Press **Pair a mobile device** on the computer, then pair from the app within two minutes. |
| Attempts are ignored after several failures | Wait a minute and try again. |
| "This is not the computer this mobile device was paired with" | The computer's certificate changed (its data folder was cleared), or another computer has that address. If it is yours, forget it in the app and pair again. |
| The device says it is not paired | It was removed, or it was paired with the other secure connection setting. Forget the computer in the app and pair again. |
| Something cannot be done from the device | Check its access level. Some things [stay on the computer](#what-stays-on-the-computer). |
| A firmware update is refused | Open Studio's window on the computer and press **Write it** when asked. |
| The pedal is busy | A long task such as a backup or update is running, or another program (for example the original editor) has the pedal. |
| The connection drops | The computer went to sleep, or the app went to the background. It reconnects by itself. |

## For developers

No pedal is needed: the service also runs against the emulated firmware, whether or not remote control is switched
on, and `--pair` lets one device pair, confirmed in the terminal.

```sh
python -m waveod_studio service run --emu out/QME-200_waveod.bin --pair
```

The network protocol is in the [contract](../specs/010-remote-service/contracts/remote-api.md), and the design in
[specs/010-remote-service](../specs/010-remote-service/spec.md).
