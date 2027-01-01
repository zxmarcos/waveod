# Tasks: Memory manager

## Part A, no firmware change (roadmap step 3)

- [x] T001 `vault.py`: verified copies of what is deleted
- [x] T002 `api/storage.py`: `memory`, `memory_usage`, `vault_list`, `vault_restore`
- [x] T003 Every delete in Studio (preset, effect module, drum pattern, favorite) saves a copy first
- [x] T004 Memory screen, demonstration backend, texts in the five languages
- [x] T005 `tests/test_memory.py`; delete and restore checked against the firmware in the emulator
- [ ] T006 Delete and restore on the real pedal (constitution IV)
- [ ] T007 User Story 3: drop a file on the Memory screen

## Part B (with spec 005, protocol 32, roadmap step 7)

- [x] T008 `ir_delete`, `capture_delete`: copy first, slot read back; restore only to the same, empty slot
- [x] T009 Themes listed, removed and put back; delete buttons on the Memory screen
- [x] T010 `tests/test_memory.py` and `test_emulator.py`
- [ ] T011 Delete and restore an IR and a capture on the real pedal
