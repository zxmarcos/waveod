/*
 * Layout of the QME-200 QSPI flash (V1.2.2), as used by the original application.
 *
 * Everything below 0x20000 belongs to the bootloader and the application image starts at 0x20000; neither
 * is touched here. The data areas are shared with the original firmware, so they are read with exactly
 * its formats: going back to the original firmware keeps every preset, IR and capture.
 *
 * waveod's own store sits at the end of the application partition, where no update writes (the original's
 * app ends at 0x3A0004, the patched research builds at 0x3A2180; tools/mkfw.py keeps waveod's image below it).
 */
#pragma once

#if WAVEOD_QME100
/*
 * The QME-100 (Matribox II, original V1.3.0): the same 8 MB chip and bootloader area, other places for the data
 * (its update file, HTFW, writes the app at 0x20000, the factory presets at 0x4E0000, the effect library at 0x500000
 * and the cabinet IRs at 0x700000; its Clone captures live at 0x4C5000 and its record store, records of 0x54C bytes,
 * at 0x780000). waveod never writes those: its presets, settings and captures go to areas of its own between its
 * image and the original's data, so going back to the original firmware finds everything it had. tools/mkfw.py
 * --board qme100 builds the update file (docs/qme100.md).
 *
 *   0x020000  waveod's image, then (inside the same update section) the factory presets it plays
 *   0x2A0000  waveod's effect library and store, its Clone captures, its record store   up to 0x4C0000
 *   0x4C5000  the original's Clone captures, 0x4E0000 its factory presets (both left alone)
 *   0x500000  the effect library (update section 3: the stock effects on waveod's ports)
 *   0x700000  cabinet IRs (the same as the QME-200's), 0x753000 user IRs (the same file system)
 */
#define FLASH_APP             0x20000u
#define FLASH_WV_LIBRARY      0x2A0000u
#define FLASH_WV_LIBRARY_SIZE 0x103000u
#define FLASH_WV_STORE        0x3A3000u
#define FLASH_WV_STORE_SIZE   0x67000u
#define FLASH_CLONE_FS        0x40A000u   /* waveod's Clone captures (the QME-200's layout), not the original's */
#define FLASH_CLONE_FS_SIZE   0x36000u
#define FLASH_RECORD_STORE    0x440000u   /* waveod's own record store (the QME-200's format) */
#define FLASH_RECORD_STORE_SIZE 0x80000u
#define FLASH_FACTORY_BANK    0x260000u   /* the QME-200's 120 factory presets, carried in the app section */
#define FLASH_FACTORY_COUNT   120
#define FLASH_LIBRARY         0x500000u
#define FLASH_LIBRARY_MAX     0x200000u
#define FLASH_IR_LIBRARY      0x700000u
#define FLASH_USER_IR_FS      0x753000u
#define FLASH_USER_IR_FS_SIZE 0x2D000u
#define FLASH_ORIGINAL_STORE  0x780000u   /* the original's record store: read by nothing, written by nothing */
#else

#define FLASH_APP             0x20000u    /* the application section (firmware section 0) */
#define FLASH_WV_LIBRARY      0x2A0000u   /* waveod's effect library (fw/wv_library.h), past waveod's image (the
                                             original's image reaches over it: going back to it loses the library) */
#define FLASH_WV_LIBRARY_SIZE 0x103000u   /* up to the preset store */
#define FLASH_WV_STORE        0x3A3000u   /* waveod's presets (fw/wv_store.c), up to the Clone file system */
#define FLASH_WV_STORE_SIZE   0x67000u

#define FLASH_CLONE_FS        0x40A000u   /* Clone captures (own file system: the original's 10, waveod's 20 in
                                             fw/ir_store.h), 0x36000 bytes: 3 directory sectors, 25 blocks of 8 KB */
#define FLASH_CLONE_FS_SIZE   0x36000u
#define FLASH_FACTORY_BANK    0x440000u   /* 120 factory presets, 3 per 4 KB sector */
#define FLASH_FACTORY_COUNT   120
#define FLASH_LIBRARY         0x480000u   /* effect library (firmware section 1) */
#define FLASH_LIBRARY_MAX     0x280000u
#define FLASH_IR_LIBRARY      0x700000u   /* cabinet IR directory + data (firmware section 2) */
#define FLASH_USER_IR_FS      0x753000u   /* 20 user IRs (own file system), 0x2D000 bytes */
#define FLASH_USER_IR_FS_SIZE 0x2D000u
#define FLASH_RECORD_STORE    0x780000u   /* global settings, preset map and user presets */
#define FLASH_RECORD_STORE_SIZE 0x80000u
#endif
