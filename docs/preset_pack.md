# Preset packs (.wvpack)

A preset pack carries one preset together with everything it needs to sound the same on another pedal: the NAM
and Clone captures of its Clone blocks, the tone captures those blocks name, the user IRs of its User IR blocks and
of their MIC B, and the effect modules of waveod's library it uses. waveod Studio writes one from
**Presets › Export…** (the save dialog offers `.wvpack` first, `.wvp` for the preset alone) and reads one from
**Import…**, which then shows where each thing goes before anything is written. The command line does the same:

```sh
python -m waveod_studio pack-export 12B lead.wvpack
python -m waveod_studio pack-import lead.wvpack 03A --dry-run          # where everything would go
python -m waveod_studio pack-import lead.wvpack 03A [--install-modules]
```

The code is `studio/waveod_studio/pack.py`; `studio/tests/test_pack.py` checks it against a pedal made of Python
and, with `--emu FW.bin`, between two emulated pedals.

## The file

A zip:

| Path | Contents |
|---|---|
| `manifest.json` | format `waveod-preset-pack`, version 1, when, the firmware it came from, its factory cab count, the preset (name, the place it came from) and one entry per Clone slot, tone capture, user IR and waveod effect the preset uses |
| `preset.wvp` | the preset in waveod's format (`src/fw/wv_preset.h`), as the pedal gave it |
| `clone/NN.bin` | a Clone slot's bytes: a NAM capture (`src/nam/capture.h`, 7620 bytes) or the original's capture (8192 bytes) |
| `tcap/NN.bin` | a tone capture's 1184-byte record (`src/fw/tcap_format.h`): the header and its 512 int16 taps, as the bank keeps them |
| `ir/NN.bin` | a user IR slot's 4096 bytes |
| `modules/XXXXXXXX.elf` | a module of waveod's library (`tools/wvfx.py build`), named by its id |

Each entry has its slot (or id), name, kind, the preset slots that use it, and the file's size and CRC-32. Factory
Clone captures, empty slots and effects the firmware has (`kind` `factory`, `empty`, `firmware`) are named, never
packed; an effect neither the pedal nor its library had is `missing`. A tone capture's entry also has its `mode`
(0 Guitar, 1 Stomp, 2 Amp). A tone capture is `missing` when the bank would not read it whole or when the pedal the
pack is made from has no bank at all (a firmware older than protocol 25), and `empty` when the list says the slot
holds nothing; a slot the bank's answer does not even mention is `missing` too (unknown, never assumed empty).
Reading a pack checks the format, every file's size and CRC, the preset's format, each module's descriptor and id
and each tone capture's own magic, version, tap count and CRC (`tcap.valid`, the check the pedal makes); only the
files the manifest names are read.

`tcaps` is a list this version adds. The format stays version 1: a waveod Studio older than it ignores the list
(its `read` only walks the groups it knows), so such a pack still carries every capture and IR — only the tone
capture would stay behind, and the block it belongs to would show as missing there. A pack without `tcaps` reads
here as one with no tone captures.

## What a preset refers to

- A Clone or User IR block stores its item's id (`fw/catalog.h`): Clone slot n is `0x0F000000 + n`, user IR n
  the IR directory's id. The pack resolves both through the pedal's catalog, not by number.
- A Clone block whose item is a **tone capture** stores the bank slot in its id, `0x1E000000 + slot`
  (`IR_TCAP_ID`, `fw/ir_store.h`), and its catalog index, `20 + slot` — the Clone menu lists the 20 file-system
  slots and then the 50 captures (`fw/catalog.c`). The pack recognises it by the id range, reads the record through
  protocol 25 (`tcap_read`) and packs it in `tcap/NN.bin`; the 20 Clone slots are packed exactly as before.
- MIC B of a Cab or User IR block is knob 12 (`engine/cabir.h`): 0 Off, 1 Same Cab, then the factory cabs, then
  the user IRs. A value past the cabs names a user IR, which the pack takes too. Scene values of that knob count
  as well; the values a control link or a modulator gives it are not followed (they keep their numbers).
- A block of waveod's (`0x57......`) is packed when the pedal's catalog lists it as a module of the flash library
  (`kind` `module`); a built-in one or one the update file brings is `firmware`.

## Import

The plan (`pack.plan`, nothing written) puts each capture, tone capture and IR:

1. where the same bytes already are (`reuse`): a NAM capture by its weights' CRC, flags, rate and loudness, an
   original capture, a tone capture or IR byte for byte (the tone capture bank list says which slots hold a record;
   only those are read, and its CRC is inside the record);
2. else in a free slot (`write`), the one it had when that is free;
3. else nowhere until the user picks a slot (`pick`, which blocks the import). A slot the user picks that holds
   something else is `replace`; one picked for two things, or written while another thing reuses it, is
   `conflict`. `skip` leaves it out: the preset keeps its reference.

A factory capture is `factory` when the receiving pedal still has it in that slot (no file system entry), else
`changed`: the preset will play what the slot holds now. A module is installed only when the user ticks it
(`install`: it is native code from whoever made the pack); one with the same id and other code stays (`keep`)
unless the user asks for the pack's (`replace`); `no_room` when the library would not fit.

The import dialog numbers a tone capture by its **bank slot** (1 to 50, what the Tone Capture screen shows too) and
says "bank slot" so it is not read as a Clone slot; the pedal's Clone menu lists the same capture 21 to 70 (after
its 20 file-system slots). The 20 Clone slots and the user IRs keep their own numbering.

A tone capture whose record does not read whole on the pedal the pack is made from (its magic, version or CRC) is
never packed: the manifest names it `missing` and the export says so; a slot that was empty there is `empty`.
An item left out that way keeps the preset's reference, as an empty Clone slot does — if the receiving pedal's bank
slot holds another capture, the block plays that one. A receiving pedal whose firmware is older than protocol 25 has
no tone capture bank: **every** tone capture the preset references is `old_firmware` and the import is **refused**
until that pedal's firmware is updated — the pack's record, an empty entry and a missing one alike, since the id alone
is what such a firmware resolves to its **first Clone capture** (the preset would play Clone 1 instead of passing the
signal). Nothing is written. The same happens to a preset with a tone capture loaded on an old firmware outside a pack:
update the pedal before using it.

`pack.apply` makes the plan again against what the pedal holds at that moment and writes nothing when it blocks.
Otherwise it writes the library once (the modules asked for), then the captures and IRs that need a slot (a tone
capture with `tcap_write`, the record unchanged, its own name included), then the preset at the chosen place with
its Clone and User IR ids, its tone captures' ids **and** catalog indexes (`0x1E000000 + slot`, `20 + slot`) and
MIC B values (scene values too) changed to the slots the plan chose. Every other chunk of the preset is kept as it
was; scenes name their blocks by preset slot, which does not move.
