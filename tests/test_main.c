/*
 * Host unit tests.
 *
 *   build/host/waveod-tests FIRMWARE.bin [--dump modules.txt]
 *   build/host/waveod-tests --store-apply IN.bin OPS.bin OUT.bin
 *   build/host/waveod-tests --dsp-apply OPS.bin OUT.bin
 *   build/host/waveod-tests --cab-apply OPS.bin OUT.bin
 *   build/host/waveod-tests --psd-apply IN.bin OUT.bin
 *   build/host/waveod-tests --minphase-apply MAG.bin TAPS.bin
 *   build/host/waveod-tests --ir-apply IN.bin IR.bin
 *   build/host/waveod-tests --eq-apply TARGET.bin SOURCE.bin CURVE.bin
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
        if (strcmp(argv[i], "--psd-apply") == 0 && i + 2 < argc)
            return psd_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--minphase-apply") == 0 && i + 2 < argc)
            return minphase_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--ir-apply") == 0 && i + 2 < argc)
            return ir_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--eq-apply") == 0 && i + 3 < argc)
            return eq_apply(argv[i + 1], argv[i + 2], argv[i + 3]);
        if (strcmp(argv[i], "--route-apply") == 0 && i + 2 < argc)
            return route_apply(argv[i + 1], argv[i + 2]);
        if (strcmp(argv[i], "--looper") == 0) {     /* the looper's tests alone */
            test_looper();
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
    test_looper();
    test_route_insert();
    test_lanes();
    test_favorites();
    test_editor();
    test_midi();
    test_wvstore();
    test_tcap_store();
    test_fw_update();
    test_cabir();
    test_blocks();
    test_mods();
    test_drives();
    test_chorus();
    test_pro_eq();
    test_modfx();
    test_delay();
    test_reverb();
    test_plate();
    test_nam();
    test_tonecap();
    test_spectrum();
    test_capture_math();
    test_capture_flow();
    test_synth();
    test_io_volume();
    test_eq_profile();
    if (fw) {
        if (host_flash_load_firmware(fw) != 0) {
            printf("cannot read %s\n", fw);
            return 1;
        }
        test_formats();
        test_clone_catalog();
        test_tcap_commands();
        test_preset_save();
        test_wvpresets();
        test_scenes();
        test_favorites_rig();
        test_tonecap_wizard();
        test_tonecap_chain();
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
        test_ir2k();
    } else {
        printf("(no firmware given: library, preset and loader tests skipped)\n");
    }
    printf("%d checks, %d failed\n", test_checks, test_failures);
    return test_failures ? 1 : 0;
}
