/*
 * Host unit tests.
 *
 *   build/host/waveod-tests FIRMWARE.bin [--dump modules.txt]
 *   build/host/waveod-tests --store-apply IN.bin OPS.bin OUT.bin
 *   build/host/waveod-tests --dsp-apply OPS.bin OUT.bin
 *   build/host/waveod-tests --cab-apply OPS.bin OUT.bin
 *   build/host/waveod-tests --drums-apply FIRMWARE.bin OPS.bin OUT.bin
 *   build/host/waveod-tests --irfs-apply IN.bin OPS.bin OUT.bin
 *   build/host/waveod-tests --route-apply CASES.bin OUT.bin
 *
 * FIRMWARE.bin is any QME-200 update file (its effect library, IRs and factory presets are used).
 * --dump writes one line per library module with the hash of every loaded region, for tools/check_loader.py.
 */
#include "host/host.h"
#include "test.h"
#include <string.h>

int test_failures, test_checks;

int main(int argc, char **argv)
{
    const char *fw = 0, *dump = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--store-apply") == 0 && i + 3 < argc)
            return store_apply(argv[i + 1], argv[i + 2], argv[i + 3]);
        if (strcmp(argv[i], "--drums-apply") == 0 && i + 3 < argc)
            return drums_apply(argv[i + 1], argv[i + 2], argv[i + 3]);
        if (strcmp(argv[i], "--irfs-apply") == 0 && i + 3 < argc)
            return irfs_apply(argv[i + 1], argv[i + 2], argv[i + 3]);
        if (strcmp(argv[i], "--dsp-apply") == 0 && i + 2 < argc)
            return dsp_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--cab-apply") == 0 && i + 2 < argc)
            return cab_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--route-apply") == 0 && i + 2 < argc)
            return route_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--looper") == 0) {     /* the looper's tests alone */
            test_looper();
            test_samples();
            printf("%d checks, %d failed\n", test_checks, test_failures);
            return test_failures ? 1 : 0;
        }
        if (strcmp(argv[i], "--tone-stack") == 0) { /* the amps' tone stacks alone */
            test_tone_stack();
            printf("%d checks, %d failed\n", test_checks, test_failures);
            return test_failures ? 1 : 0;
        }
        if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc)
            dump = argv[++i];
        else
            fw = argv[i];
    }
    test_store();
    test_tuner();
    test_overload();
    test_safety();
    test_globals();
    test_setting_restore();
    test_theme();
    test_looper();
    test_samples();
    test_route_insert();
    test_lanes();
    test_level_view();
    test_favorites();
    test_editor();
    test_midi();
    test_wvstore();
    test_fw_update();
    test_cabir();
    test_blocks();
    test_mods();
    test_drives();
    test_tone_stack();
    test_chorus();
    test_pro_eq();
    test_modfx();
    test_delay();
    test_reverb();
    test_plate();
    test_nam();
    test_clone_long();
    test_capture();
    test_spectrum();
    test_synth();
    test_poly_read();
    test_status();
    test_studio_comp();
    test_gate_sc();
    test_wvui();
    test_editor_image();
    test_spatial_reverb();
    test_graphic_eq();
    test_pattern_tremolo();
    test_delay_echoes();
    test_io_volume();
    test_eq_profile();
    if (fw) {
        if (host_flash_load_firmware(fw) != 0) {
            printf("cannot read %s\n", fw);
            return 1;
        }
        test_formats();
        test_clone_catalog();
        test_preset_save();
        test_wvpresets();
        test_scenes();
        test_favorites_rig();
        test_params32_rig();
        test_controls();
        test_autocab();
        test_latency();
        test_assign();
        test_route();
        test_drums();
        test_loader(dump);
        test_spill();
        test_blocks_catalog();
        test_mods_rig();
        test_cabir_rig();
    } else {
        printf("(no firmware given: library, preset and loader tests skipped)\n");
    }
    printf("%d checks, %d failed\n", test_checks, test_failures);
    return test_failures ? 1 : 0;
}
