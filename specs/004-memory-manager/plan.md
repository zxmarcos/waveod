# Implementation Plan: Memory manager

**Spec**: [spec.md](spec.md)

## Part A, no firmware change

- `api/storage.py`: an inventory built from `info()` (preset store sectors), `presets()`, `library_info()` /
  `library()`, `user_irs()`, `clones()`, `drums()`, `favorites()`. Slow reads (IR data) are loaded on demand.
- "Used by": read each preset once and cache by content; reuse `pack.py`'s knowledge of Clone ids, user IR ids
  and the MIC B knob.
- Vault: `<data_dir>/vault/<kind>/<time>-<name>` with a JSON record (kind, place, name, CRC). IR and Clone bytes
  come from flash reads; modules from the library image; drums and favorites from their records.
- UI: `MemoryScreen.svelte`. Existing screens keep their own add and delete, moved onto the same operations.

## Part B, protocol 32 (with spec 005, one release)

- Delete a user IR: new `irfs_delete_user`. Today only `irfs_delete_clone` exists (`src/fw/ir_fs.h`).
- Delete any Clone slot: `irfs_delete_clone` already handles all of them, slots 25 to 33 included; the pedal's
  message path (`media_delete_clone`) accepts slots 0 to 9 only, so the new message calls the former.
- Both must leave the file system readable by the original firmware (`tools/check_irfs.py`).

## Found while reading

`src/editor/media_msgs.c` `store()` answers "ok" without looking at what `irfs_write` returned. Studio reads every
slot back (FR-005); the firmware fix belongs in part B.

## Tests

Pretend pedal holding every kind; delete refused when the backup cannot be written or does not match; restore
round trip; file system checks on the emulator for part B. Real pedal check before release (constitution IV).

## Constitution check

Backup and confirmation before deleting (IV). Standard library only (V). No platform code (I, II).
