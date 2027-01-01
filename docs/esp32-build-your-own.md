# Build your own waveod box

A small ESP32-S3 board that plugs into the pedal's USB and lets phones, browsers and apps on your Wi-Fi control it.
It works on its own; connecting an AI assistant is an optional last step.

The box is built on [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/), Espressif's
framework. Every board runs the same firmware core, so pairing, the web pages and the apps behave the same on all of
them. Only the screen and the pins differ.

## 1. Pick a board

The chip must be an **ESP32-S3**. Check the chip, not only the name: an "ESP32" board is often not an S3.

| Chip or module | Works? | Why |
|---|---|---|
| ESP32-S3 (WROOM-1, WROOM-2, MINI-1) | yes, with the memory below | has USB host, and this firmware is built for it |
| Original ESP32 (WROOM-32, WROVER, PICO), sold on many "ESP32 DevKit" boards | **no** | no USB host |
| ESP32-C2, C3, C5, C6, C61, H2 | **no** | no USB host (a USB socket on these is for flashing and logs) |
| ESP32-S2 | no | has USB host, but this firmware is not built or tested for it |
| ESP32-P4 | no | has USB host, but this firmware is not built or tested for it |

No firmware change can add USB host to a chip that lacks it.

| Board | Screen | Name for `WV_BOARD` | State |
|---|---|---|---|
| Waveshare ESP32-S3-Touch-LCD-7 | 7" touch screen | `waveshare_lcd7` (default) | tested on the board |
| Arduino Nano ESP32 | none, [add-on OLED](esp32-oled.md) optional | `nano_esp32` | partly tested |
| ESP32-S3-DevKitC-1 (N8R8) or similar | none, add-on OLED optional | `esp32s3_devkit` | builds, not tested on a board |
| Your own ESP32-S3 board | none, add-on OLED optional | see [Add a board](#add-a-board) | |

The board needs at least 8 MB of flash and, for these settings, 8 MB of octal PSRAM. Its USB host pins (the chip's
native USB, GPIO19 and GPIO20) must reach a socket: a socket wired only to a USB to serial chip will not do.

You also need a USB cable to flash it, and a way to connect the board's USB socket to the pedal (usually a USB-C to
USB-B cable or an adapter).

**Power for the pedal's USB.** The pedal expects 5 V on its USB connection, and many boards do not put it out of
their socket. The Waveshare board does. On the Nano, feed 5 V to the `VUSB` pin. On other boards, look for a "USB
OTG" jumper or feed 5 V to the socket's supply. Check your board's schematic before connecting anything.

## 2. Install the tools

Follow Espressif's [installation guide](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/get-started/index.html)
for ESP-IDF **5.4**. On macOS and Linux it comes to:

```bash
git clone -b v5.4.5 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
```

```bash
~/esp/esp-idf/install.sh esp32s3
```

Then, in each new terminal:

```bash
. ~/esp/esp-idf/export.sh
```

For a board with a screen, also fetch the graphics library, from the waveod folder:

```bash
git submodule update --init third_party/lvgl
```

## 3. Build and flash

From the waveod folder. Change `WV_BOARD` to your board; each board gets its own build folder and settings file.

```bash
idf.py -C esp32 -B build-box -D SDKCONFIG="$PWD/build-box/sdkconfig" -D WV_BOARD=nano_esp32 set-target esp32s3 build
```

```bash
idf.py -C esp32 -B build-box -D SDKCONFIG="$PWD/build-box/sdkconfig" -D WV_BOARD=nano_esp32 flash monitor
```

`monitor` shows the box's log; leave it with `Ctrl` + `]`.

**Set the setup password first** (boards without a screen): run the command below, open **waveod box**, and type a
password of at least 8 characters. Without one the box makes a random one and writes it only to the serial log.

```bash
idf.py -C esp32 -B build-box -D SDKCONFIG="$PWD/build-box/sdkconfig" -D WV_BOARD=nano_esp32 menuconfig
```

The password lives in your own build folder. Never commit it.

If flashing fails:

| Problem | Try |
|---|---|
| No port appears | another cable (some only charge); on boards with two sockets, the one marked UART |
| "Failed to connect" | hold **BOOT**, press **RESET**, release **BOOT**; on the Nano, a wire from **B1** to **GND** while plugging in |
| Stops partway | add `-b 115200` after `flash` |

## 4. First setup

**With a screen:** tap **SETUP**, then **NETWORK**, turn it on, **CHOOSE WIFI**. Then **SET PASSWORD**: a browser on your
network signs in with it, and gets **Box settings**.

**Without a screen**, set it up once on its own network:

1. Press reset twice within 3 seconds, or press the board's button (`BOOT` on a DevKitC, a button from `D2` to
   ground on the Nano). The box opens its own Wi-Fi network, `waveod-box-XXXX`, for 10 minutes. The light turns blue
   on boards that have one.
2. Join that network with its password and open `https://192.168.4.1/setup`.
3. Your browser warns about the certificate: the box made it itself. Continue.
4. **Choose a box password** (8 characters or more). This is what you sign in with from now on.
5. **Choose your Wi-Fi:** tap your network, enter its password, **JOIN**.
6. Put your phone or computer back on your home Wi-Fi, tap **OPEN MY BOX** and sign in with the box password.
   Bookmark the page.

From then on, on your home Wi-Fi, open the box's address and sign in. **Box settings** below the pedal's controls
has everything: Wi-Fi, the password, devices, pairing a phone app and updates. You do not need the box's own network
again unless the box leaves your Wi-Fi or you forget the password: press reset twice and choose a new one.

Anyone on your Wi-Fi who knows the box password can do all of this too, including installing firmware. Choose one
you do not use elsewhere. After five wrong tries a device waits a minute.

## 5. Other devices

Nothing can control the pedal before you allow it.

- **Another browser:** without a screen, open the box's address and sign in. With a screen, choose
  **PAIR A DEVICE** on it and type the code it shows.
- **Phone app:** choose **PAIR A DEVICE** (on the screen, or under **Box settings**), add the box's address in the
  app, compare the two codes, **ALLOW**.

An app or a browser paired by code may play: change presets, scenes and sounds, but not store a preset on the pedal.
A browser signed in with the box password may also store. Change or remove any device at any time.

## 6. Update without a cable

Choose **UPDATE** on the box (the network screen, or **Box settings**). Open `https://<box address>/update`, type the
code, and pick `build-box/waveod_box_<board>.bin`. Every page shows the version the box runs, and the update page
shows the version of the file you picked. A version that stops within 5 seconds is rolled back at the next restart. The files are not signed: whoever can open this window at the box can install what they like.

## 7. Connect an AI assistant (optional)

The connector lets an assistant app that speaks the
[Model Context Protocol](https://modelcontextprotocol.io) (MCP) play and shape the pedal through the box: "switch
to the clean preset", "turn the delay off", "tempo 96". It runs on your computer and needs Python 3.11 or newer,
with no extra packages.

**Pair it once.** Choose **PAIR A DEVICE** on the box, then, from the `studio` folder of waveod:

```bash
python3 -m waveod_studio box-pair 192.168.1.50
```

Compare the code with the box's and choose **ALLOW**. Leave the device at **PLAY ONLY**.

**Tell your assistant app about it.** Most apps take an entry like this in their MCP settings, with your own path:

```json
{
  "mcpServers": {
    "waveod-box": {
      "command": "python3",
      "args": ["-m", "waveod_studio", "mcp", "--box"],
      "env": { "PYTHONPATH": "/path/to/waveod/studio" }
    }
  }
}
```

| Tool | Does |
|---|---|
| `get_state`, `list_presets`, `get_block`, `get_catalog` | reads |
| `load_preset`, `set_scene` | changes what plays; unsaved changes are lost |
| `set_block`, `set_parameter`, `set_tempo`, `set_volume` | changes the sound while it plays; nothing is stored |

There is no tool that stores a preset. Ask for volume changes with care: an assistant can make the pedal loud.

To unpair, remove the device on the box and delete `box.json` from Studio's data folder.

Without a box, the same program's `mcp` command (no `--box`) connects an assistant to waveod Studio instead.

## Add a board

A board **without a screen** is three small files. Copy `esp32/boards/esp32s3_devkit` to `esp32/boards/<name>` and
edit:

| File | What to set |
|---|---|
| `pins.h` | the light, button and screen pins; `-1` for anything you do not have |
| `sdkconfig.defaults` | flash size, and PSRAM mode if yours is not octal |
| `CMakeLists.txt` | nothing: leave it as it is |

Then build with `-D WV_BOARD=<name>`. Do not use GPIO19 or GPIO20: they are the USB to the pedal.

A board **with a screen** is more work: copy `esp32/boards/waveshare_lcd7` and provide the functions in its
`board.h` for your display and touch controller. `esp32/main/app_main.c` expects an 800x480 screen, so another size
also needs layout changes in `esp32/ui`.

If you use a coding assistant to port a board, give it this page, your board's schematic and the folder you copied,
and ask it to change only the files in your board's folder.

## Test without hardware

The core runs on a computer against an emulated pedal; see `esp32/tests/CMakeLists.txt`.

## Safety

- Keep the box on your own network. Do not forward its ports from the internet.
- The setup network and pairing close by themselves; open them only when you need them.
- The box never writes firmware to the pedal.

## Power saving

The box keeps its Wi-Fi fully awake while you use it, so the pages answer quickly. After a time with no touch, browser
action or footswitch press, the Wi-Fi may doze, which makes the first answers slow. Set the time (or **never**) with
**WI-FI POWER SAVING**: on a screen under **SETUP**, **NETWORK**; otherwise in **Box settings**. The default is 5
minutes. The screen saver has its own time.
