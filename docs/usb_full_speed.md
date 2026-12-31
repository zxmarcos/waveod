# MIDI on a full-speed host

The pedal's USB connection is high speed (480 Mbit/s), with 512 byte bulk packets for MIDI. A host that is only full
speed (12 Mbit/s) may use bulk packets of 64 bytes at most. waveod now offers 64 byte MIDI packets to such a host.
At high speed nothing changes: the pedal presents the original's descriptors byte for byte.

## Why

The goal is a small controller built on an ESP32-S3 board, plugged into the pedal by USB, serving a web page and a
JSON service. The ESP32-S3 has a full-speed USB host.

The pedal answered every host with the same configuration, 512 byte MIDI endpoints included. From ESP-IDF's host
driver (`hcd_dwc.c`, v5.4), an endpoint whose packet does not fit its FIFO is refused, and no FIFO setting takes
512 bytes in both directions, so the MIDI interface could not be opened. This is read from the source: it was not
tried with a board.

## Why the pedal answered that way

`usb/usb_desc.c` is a copy of the original firmware's descriptors (V1.2.2), byte for byte, so that the PC editor,
the audio driver and Studio see the same device. Why the original offers 512 bytes at any speed is not known. A
likely reason is that it was only ever meant for computers, which connect at high speed.

## What was considered

| Way | For | Against |
|---|---|---|
| Patch ESP-IDF on the board to open the endpoints lopsided | the pedal stays as it is, perhaps with the original firmware too | outside the USB specification, unproven, a patched SDK to maintain |
| **The pedal offers 64 bytes at full speed** (chosen) | standard USB, any full-speed host | needs this firmware on the pedal |
| A board with a high-speed host (ESP32-P4) | no change anywhere | the controller is to run on ESP32-S3 boards |

## What changes at full speed

- `usb/usb_device.c`: the "6-In 4-Out" configuration is sent with the two MIDI endpoints' packet set to 64.
- `usb/usb_midi.c`: the endpoints are opened with 64. Each transfer from the host is one packet, so a message of
  exactly 64 bytes does not wait for another. Transfers to the host are at most 60 bytes, so each ends short.

## Limits

- Only MIDI is concerned. USB audio is unchanged, and its multichannel streams are not expected to work at full
  speed.
- The bootloader is not changed: recovering a pedal still needs a computer.
- The device qualifier and the other-speed configuration are as the original had them.

## Testing

`build/host/waveod-usb-tests` (`tests/test_usb_speed.c`) plays a host at both speeds. On a pedal, a test build can
hold the port to full speed (the controller's `PFSC` bit) to check against a computer.

Checked on a QME-200 against a Mac, 2026-12-28. Held to full speed it connected at 12 Mbit/s and answered 500
requests in a row, 2.6 MB test transfers and full preset backups, with no failed request or resent data. A transfer
of that size took 14.5 s instead of 2.4 s. The normal build connected at 480 Mbit/s as before. Not checked: an
ESP32-S3 as the host, and USB audio at full speed.
