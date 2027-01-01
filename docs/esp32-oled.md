# Add-on screen for the Nano ESP32 box

A small OLED for a box without a screen. It is optional: the firmware looks for it at start, and works without it.

## Part

A 0.96 inch, 128x64, I2C OLED module with an SSD1306 controller, four pins marked `GND VCC SCL SDA`. It has its own
3.3 V regulator and pull-up resistors. Address 0x3C (printed as 0x78 on the back) or 0x3D (0x7A).

## Wiring

Unplug the board first. Check the order printed on your module: some have VCC and GND the other way round, and
power the wrong way round can destroy it.

| Screen pin | Nano ESP32 pin | What it is |
|---|---|---|
| GND | GND | ground |
| VCC | 3V3 | 3.3 V power |
| SCL | A5 | I2C clock (GPIO12) |
| SDA | A4 | I2C data (GPIO11) |

Use 3V3, not VUSB: with 3.3 V power the data lines stay within what the ESP32-S3 accepts. Short wires (under 30 cm)
are enough; no other parts are needed. Restart the board after wiring.

## What it shows

| When | Screen |
|---|---|
| Playing | preset number and name |
| No pedal | "Waiting for the pedal" |
| Setup (reset pressed twice) | hotspot name, password, address of the setup page |
| Pairing open | the code a browser types, and the box's address |
| A device asks | its name and code; allow or refuse it on the setup page |

The picture moves by a few pixels every minute, so that the same ones are not lit all the time.

The code is in `esp32/core/wv_oled.c` (what is drawn) and `esp32/boards/headless/board.c` (the I2C transfer); the pins are in `esp32/boards/<name>/pins.h`.
