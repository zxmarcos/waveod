# waveod's sources (paths relative to src/), shared by the firmware and the PC builds.

# shared by the firmware and the simulator
set(WAVEOD_APP_SOURCES
    app/app.c
    app/capture_job.c
    app/recovery.c
    dsp/biquad.c
    dsp/global_eq.c
    dsp/io_filter.c
    dsp/pitch.c
    dsp/polytune.c
    dsp/rfft.c
    dsp/spectrum.c
    blocks/stereo_util.c
    blocks/gate_sc.c
    blocks/comp_sc.c
    blocks/auto_swell.c
    blocks/fx_loop.c
    blocks/clone/clone_fw.c
    blocks/clone/clone_fast_fw.c
    capture/capture.c
    capture/capture_run.c
    capture/fit.c
    capture/fit_dsp.c
    capture/fit_fft.c
    capture/fit_match.c
    capture/fit_math.c
    capture/fit_model.c
    capture/fit_ramp.c
    capture/fit_refine.c
    capture/fit_signal.c
    capture/fit_smooth.c
    capture/fit_spectrum.c
    capture/fit_tune.c
    editor/wv_msgs.c
    editor/wv_rig_msgs.c
    editor/wv_settings_msgs.c
    editor/wv_bench_msgs.c
    editor/wv_fav_msgs.c
    editor/wv_theme_msgs.c
    editor/wv_fw_msgs.c
    editor/wv_levels_msgs.c
    editor/wv_status_msgs.c
    editor/wv_capture_msgs.c
    editor/global_msgs.c
    editor/link.c
    editor/lzo.c
    editor/media_msgs.c
    editor/preset_msgs.c
    editor/server.c
    editor/system_msgs.c
    engine/audio_engine.c
    engine/bench.c
    engine/blocks.c
    engine/cabir.c
    engine/cabir_block.c
    engine/cabmic.c
    engine/cabmic_tables.c
    engine/chain.c
    engine/chain_tail.c
    engine/chain_prog.c
    engine/drums.c
    engine/latency.c
    engine/level_taps.c
    engine/capture_monitor.c
    engine/modulators.c
    engine/looper.c
    engine/module_loader.c
    engine/nam_block.c
    engine/overload.c
    engine/pools.c
    engine/scope.c
    nam/a2.c
    nam/rs48.c
    fw/catalog.c
    fw/globals_default.c
    fw/globals_format.c
    fw/preset_default.c
    fw/ir_fs.c
    fw/ir_store.c
    fw/library.c
    fw/preset_controls.c
    fw/preset_format.c
    fw/presets.c
    fw/record_store.c
    fw/record_store_write.c
    fw/settings_record.c
    fw/sample_store.c
    fw/wv_preset.c
    fw/wv_favorite.c
    fw/wv_theme.c
    fw/wv_store.c
    fw/wv_library.c
    fw/fw_update.c
    fw/crc32.c
    input/input.c
    input/remote.c
    midi/midi.c
    model/assign.c
    model/drum_names.c
    model/expression.c
    model/globals.c
    model/drum_user.c
    model/favorites.c
    model/param_format.c
    model/param_format_table.c
    model/control.c
    model/modulation.c
    model/rig.c
    model/setting_restore.c
    model/settings.c
    model/io_volume.c
    model/eq_profile.c
    model/sysmon.c
    model/tempo.c
    model/topology.c
    model/route.c
    model/route_prog.c
    model/levels.c
    model/levels_live.c
    model/tuner.c
    ui/screens/scr_assign.c
    ui/screens/scr_browse.c
    ui/screens/scr_chain.c
    ui/screens/scr_controls.c
    ui/screens/scr_control_map.c
    ui/screens/scr_link.c
    ui/screens/scr_target.c
    ui/screens/scr_latency.c
    ui/screens/scr_utils.c
    ui/screens/scr_capture.c
    ui/screens/scr_exp_cal.c
    ui/screens/scr_presets.c
    ui/screens/scr_bank.c
    ui/screens/scr_menu.c
    ui/screens/scr_mods.c
    ui/block_ui.c
    ui/widgets/edit_bar.c
    ui/editor_image.c
    ui/editors/mic_editor.c
    ui/editors/poly_synth_editor.c
    ui/editors/studio_comp_editor.c
    ui/editors/spatial_reverb_editor.c
    ui/editors/graphic_eq_editor.c
    ui/editors/pattern_tremolo_editor.c
    ui/editors/delay_editor.c
    ui/editors/pro_eq_editor.c ui/editors/gate_sc_editor.c
    ui/screens/scr_drum.c
    ui/screens/scr_edit.c
    ui/screens/scr_looper.c
    ui/screens/scr_eq.c
    ui/screens/scr_preset.c
    ui/screens/scr_name.c
    ui/screens/scr_save.c
    ui/screens/scr_settings.c
    ui/screens/scr_scene.c
    ui/screens/scr_stomp.c
    ui/screens/scr_tuner.c
    ui/screens/scr_volumes.c
    ui/screens/scr_levels.c
    ui/alert.c
    ui/boot.c
    ui/update_screen.c
    ui/images/logo.c
    ui/images/icons.c
    ui/diag_panel.c
    ui/footswitch.c
    ui/leds.c
    ui/gesture.c
    ui/midi_control.c
    ui/i18n.c
    ui/i18n_msgs.c
    ui/theme.c
    ui/ui.c
    ui/widgets/analyzer.c
    ui/widgets/block_pills.c
    ui/widgets/card_row.c
    ui/widgets/chain_map.c
    ui/widgets/dock.c
    ui/widgets/fs_keys.c
    ui/widgets/list_col.c
    ui/widgets/mod_graph.c
    ui/widgets/segs.c
    ui/widgets/sheet.c
    ui/widgets/strip.c
    ui/widgets/tile.c
    ui/widgets/top_bar.c
    ui/fonts/font_body_16.c
    ui/fonts/font_hero_76.c
    ui/fonts/font_label_14.c
    ui/fonts/font_letter_26.c
    ui/fonts/font_note_140.c
    ui/fonts/font_tag_15.c
    ui/fonts/font_title_40.c
    ui/fonts/font_value_20.c
    ui/fonts/font_value_26.c
    usb/usb_audio.c
    usb/usb_desc.c
    usb/usb_device.c
    usb/usb_midi.c
)

# the QME-200 only
set(WAVEOD_BOARD_SOURCES
    app/main.c
    board/qme200/board.c
    board/qme200/startup.c
    board/qme200/system.c
    board/qme200/clock.c
    board/qme200/clocktree.c
    board/qme200/safety.c
    board/qme200/tempmon.c
    board/qme200/time.c
    board/qme200/pins.c
    board/qme200/shift_reg.c
    board/qme200/leds.c
    board/qme200/lcd.c
    board/qme200/controls.c
    board/qme200/i2c_soft.c
    board/qme200/touch_gt911.c
    board/qme200/audio.c
    board/qme200/flash.c
    board/qme200/flexspi.c
    board/qme200/fmt.c
    board/qme200/libc.c
    board/qme200/libm.c
    board/qme200/usb_dcd.c
    board/qme200/midi_hw.c
)

# the simulator only
set(WAVEOD_HOST_SOURCES
    host/host_audio.c
    host/host_controls.c
    host/host_leds.c
    host/host_display.c
    host/host_flash.c
    host/host_midi.c
    host/host_safety.c
    host/host_system.c
    host/host_touch.c
    host/host_usb.c
    host/host_window.c
    host/png.c
    host/main_host.c
)

# what the unit tests link from src/
set(WAVEOD_TESTED_SOURCES
    fw/library.c fw/record_store.c fw/record_store_write.c fw/settings_record.c dsp/pitch.c dsp/polytune.c fw/preset_format.c
    fw/presets.c fw/wv_preset.c fw/wv_store.c fw/wv_library.c fw/fw_update.c fw/crc32.c fw/ir_store.c fw/catalog.c
    fw/globals_default.c fw/globals_format.c fw/preset_default.c dsp/biquad.c dsp/global_eq.c dsp/io_filter.c
    engine/looper.c fw/sample_store.c engine/latency.c engine/cabir.c engine/cabir_block.c engine/blocks.c engine/nam_block.c nam/a2.c
    nam/rs48.c blocks/stereo_util.c blocks/gate_sc.c blocks/comp_sc.c blocks/auto_swell.c blocks/fx_loop.c blocks/clone/clone.c blocks/clone/clone_fast_fw.c blocks/dark_muff.c
    blocks/dark_muff_lite.c blocks/green_drive.c blocks/rodent_dist.c blocks/round_fuzz.c blocks/treble_boost.c
    blocks/amps/supero_od.c blocks/amps/supero_cl.c blocks/amps/calif_bass.c
    blocks/chorus.c blocks/flanger.c blocks/phaser.c blocks/rotary.c blocks/vibe.c blocks/tremolo.c blocks/delay.c
    blocks/reverb.c blocks/plate.c blocks/spring.c blocks/synth.c blocks/pro_eq.c engine/cabmic.c engine/cabmic_tables.c dsp/rfft.c dsp/spectrum.c
    engine/scope.c engine/level_taps.c model/levels.c model/levels_live.c engine/drums.c model/drum_names.c model/drum_user.c model/favorites.c fw/wv_favorite.c fw/wv_theme.c engine/pools.c engine/chain_tail.c engine/chain_prog.c
    engine/module_loader.c engine/overload.c model/param_format.c model/param_format_table.c model/route.c model/route_prog.c model/rig.c
    model/control.c model/modulation.c engine/modulators.c model/expression.c fw/preset_controls.c host/host_flash.c
    editor/lzo.c fw/ir_fs.c midi/midi.c ui/i18n.c ui/i18n_msgs.c model/tuner.c model/io_volume.c model/eq_profile.c
    capture/capture.c capture/fit.c capture/fit_dsp.c capture/fit_fft.c capture/fit_match.c capture/fit_math.c
    capture/fit_model.c capture/fit_ramp.c capture/fit_refine.c capture/fit_signal.c capture/fit_smooth.c
    capture/fit_spectrum.c
    capture/fit_tune.c capture/capture_run.c model/setting_restore.c ui/editor_image.c
)

# the audio path through the real engine (tests/test_engine_io.c; the unit tests fake the engine)
set(WAVEOD_ENGINE_TESTED_SOURCES
    engine/audio_engine.c engine/capture_monitor.c blocks/clone/clone.c blocks/clone/clone_fast.c model/io_volume.c model/settings.c dsp/biquad.c dsp/global_eq.c dsp/io_filter.c
    fw/globals_default.c engine/looper.c engine/latency.c engine/scope.c engine/level_taps.c engine/drums.c engine/modulators.c engine/overload.c
    ui/i18n.c ui/i18n_msgs.c engine/chain_tail.c
)

# the unit tests (paths relative to tests/)
set(WAVEOD_TEST_SOURCES
    test_main.c test_formats.c test_loader.c test_store.c test_tuner.c test_overload.c test_globals.c test_assign.c
    test_route.c test_looper.c test_drums.c test_editor.c test_midi.c test_wvstore.c test_scenes.c test_controls.c
    test_latency.c test_cabir.c test_spill.c test_blocks.c test_mods.c test_drives.c test_chorus.c test_pro_eq.c test_modfx.c
    test_delay.c test_reverb.c test_plate.c test_nam.c test_clone.c test_spectrum.c test_synth.c test_favorites.c test_params32.c test_lanes.c
    test_levels.c test_safety.c test_autocab.c test_io_volume.c test_eq_profile.c test_fw_update.c test_capture.c test_tone_stack.c test_poly_read.c test_status.c test_studio_comp.c test_gate_sc.c test_wvui.c test_editor_image.c test_spatial_reverb.c test_graphic_eq.c test_pattern_tremolo.c
    test_delay_echoes.c
    test_setting_restore.c test_theme.c test_samples.c
)

# the files that show the version (cmake/version.cmake)
set(WAVEOD_VERSION_SOURCES editor/wv_msgs.c ui/screens/scr_menu.c ui/screens/scr_settings.c)
