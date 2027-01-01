# Firmware update: troubleshooting

For an update from waveod Studio that fails or seems stuck. How the update works: [update.md](update.md).

**The pedal can be recovered.** The bootloader, which receives updates, is never rewritten. Switch the pedal off,
hold **BANK −**, **BANK +** and **MENU**, and switch it on: it starts in update mode, where waveod Studio (**Write
firmware…**) or the original editor can write a firmware again.

## Before writing

- Back up what you want to keep. A write through the bootloader replaces the factory presets with the file's. From
  the original firmware, export them with the original editor (`.prst`); waveod Studio can import those.
- Check the file. A release's `.bin` is listed with its SHA-256 in the release's `SHA256SUMS.txt`
  (`shasum -a 256 FILE` on macOS, `certutil -hashfile FILE SHA256` on Windows).
- The Studio names the file by what it holds: `waveod v0.6.0` is waveod, `Sonicake V1.2.2` the original firmware.
- Close the original editor and other programs that use the pedal. Use a data USB cable and leave it connected.

An update through the bootloader takes about two to three minutes. A pedal already running waveod can usually
write its own update, in seconds.

## The log

Every attempt writes `update-DATE-TIME.log`:

| System  | Folder |
|---------|--------|
| macOS   | `~/Library/Application Support/waveodStudio/` |
| Windows | `%APPDATA%\waveodStudio\` |

Its messages are partly in Portuguese:

| In the log | Meaning | What to do |
|------------|---------|------------|
| `atualização rápida não usada` | the fast update was not available; the bootloader's is used | nothing, this is expected from the original firmware |
| `sem resposta de bootloader` | the pedal is there but does not answer as in update mode | a few lines are normal during the restart; if it ends in an error, enter update mode with the three buttons and write again |
| `NAK no pacote N … reenviando` | the pedal asked for a packet again | nothing if it is occasional; the write goes on |
| `the pedal did not come back in update mode` | the restart into update mode was not seen; nothing was written | enter update mode with the three buttons and write again |
| `the pedal stopped answering` | the write broke off | switch off, enter update mode with the three buttons and write again |
| `concluído` | finished | the pedal restarts by itself |

If it still fails, try the original editor, and report the problem with the newest log, the computer's system and
the Studio's version. Logs hold the path of the firmware file, which may include your user name.

## Windows: no sound from the computer after the update

waveod 0.6.0 and earlier, like the original firmware, gave the USB volumes as 1 to 100; later versions give them in dB
(-60 to 0). The Windows audio service keeps the range it read before, also when the pedal restarts. Its values are then
above the driver's maximum and refused, and the driver can stay muted while Windows shows that it is not.

Restart Windows once. Shut down may not be enough: with fast startup on, Windows can bring the service back as it was.
Seen, and solved by the restart, on 2026-12-29 (Windows 11, Sonicake driver 5.57.1).

## macOS: what was fixed

waveod Studio 0.6.0 for macOS could not write firmware through the bootloader. Three causes, all in
`studio/waveod_studio/usb/coremidi.py`, were fixed after it:

| Symptom | Cause | Fix |
|---------|-------|-----|
| "did not come back in update mode" | CoreMIDI's device list was not refreshed, so the restarted pedal was not seen | a thread runs the run loop CoreMIDI needs |
| stopped at the first data packet | `MIDISendSysex` paces a long message, and the bootloader dropped every other one | each message goes whole, with `MIDISend` |
| messages dropped, among them the update mode query | the bootloader drops a message that follows another at once | messages are 2 ms apart |

Checked on 2026-12-26 with a Matribox II Pro and an Apple silicon Mac: a full write of waveod v0.6.0 over the
original firmware (138 s, one packet sent again). On a Mac, use a Studio newer than 0.6.0; until one is released,
[run or build it from the sources](../studio/README.md#macos).

### Fast update with another program using the pedal

Symptom, from `fastupdate.py` or in the log: `section N at X, not Y: sent again from there` again and again, then
`pedal rejected the packet at offset N (NAK)`, and the update goes through the bootloader or not at all.

Cause: macOS lets several programs use a MIDI port at once (on Windows, one program holds it). A running waveod
Studio asks the pedal for its state several times a second. A request that arrives between the packets of a long
message makes the pedal drop that message, since it has one buffer for whatever comes in.

Fix, in `studio/waveod_studio/usb/fastupdate.py`: after a loss, the update goes on in messages of one packet, which
nothing can split, and a late NAK no longer ends it. Checked on 2026-12-26 with waveod Studio open on the same pedal:
a dry run of the 2.3 MB application section arrived whole, in 42 s (nothing written). Closing the other program
keeps the sending faster. `studio/tests/test_fastupdate.py` covers it without a pedal.

The other transfers of several packets (presets, captures, IRs) can still be broken by a second program: close it
before using them.
