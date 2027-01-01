// The one place the interface talks to the pedal. In the app window the calls go to waveod_studio/webapp.py
// (pywebview's js_api); in a plain browser (npm run dev) a demonstration backend plays the part with data
// captured from the emulated pedal (demo.ts).

import type {
  CloneSlot, ControlsData, CtlTable, DumpDone, EqProfiles, FirmwareFile, IrFile, IrSlot, SettingChanges, SettingsReply, ModSettings, NamFile, UpdateDone,
  BackupInfo, CatalogItem, SoundCatalog, MemoryInfo, MemoryUsage, VaultItem, AiMode, AiOption, AiProvider, AiSounds, AiStatus, DrumPattern, DrumState, EditResult, FxLibrary, FxModule, Hello, Latency, LinkStatus, MidiPreview, ModulePick, PedalInfo, Param, PresetDetail, PresetEntry,
  PresetFile, Progress, Rig, Profile, ExportDone, PackChoice, PackItem, PackPlan, BenchModule, BenchTarget, BenchOpts, BenchResult, ReampInfo, ReampState, Meters,
  ClipModel, Favorite, LevelPlan, LevelResult, LevelUndo, Release, WvlibList, T3kKind, T3kState, CompareResult, Levels, AiAppId, AiJob, AiLocal, AiLocalJob, AiService, AiLooks, PedalTheme, PedalThemes, ThemePalettes, ThemePicture, ThemeProblem, BlockStatus,
  LiveState, RemoteAction, RemoteChanges, RemoteConfirm, RemoteLayout, RemoteLevel, RemotePairing, RemoteStatus,
} from './types';
import type { EditorFile, EditorInfo } from './editors';

export interface Backend {
  // remote control from a phone: its switch, pairing and the paired phones
  remoteStatus(): Promise<RemoteStatus>;
  remoteSet(changes: RemoteChanges): Promise<RemoteStatus>;
  remotePairStart(): Promise<void>;
  remotePairState(): Promise<RemotePairing>;
  remotePairAnswer(allow: boolean, code: string): Promise<boolean>;
  remotePairCancel(): Promise<void>;
  remoteDeviceSet(id: string, level: RemoteLevel): Promise<RemoteStatus>;
  remoteDeviceRemove(id: string): Promise<RemoteStatus>;
  remoteConfirmState(): Promise<RemoteConfirm | null>;
  remoteConfirmAnswer(id: string, allow: boolean): Promise<boolean>;
  // the page's own preferences (kept between runs) and its language, for the backend's messages
  prefs(): Promise<Record<string, unknown>>;
  aiStatus(): Promise<AiStatus>;
  aiSetKey(provider: AiProvider, key: string): Promise<AiStatus>;
  aiSignIn(provider: AiProvider): Promise<AiStatus>;
  aiCancelSignIn(): Promise<void>;
  aiDisconnect(provider: AiProvider): Promise<AiStatus>;
  aiModels(provider: AiProvider): Promise<{ models: { id: string; name: string }[]; default: string }>;
  aiStart(kind: 'patches' | 'themes', provider: AiProvider, model: string, request: string): Promise<AiJob>;
  aiProgress(): Promise<AiJob | null>;
  aiCancel(): Promise<AiJob | null>;
  aiLocalServer(server: string, port: number, key: string | null): Promise<AiLocal>;
  aiApply(option: AiOption, index: number, mode: AiMode, discard: boolean): Promise<{ index: number; skipped: string[] }>;
  aiSave(index: number): Promise<void>;
  aiLocal(): Promise<AiLocal>;
  aiLocalSetup(model: string): Promise<AiLocalJob>;
  aiLocalProgress(): Promise<AiLocalJob | null>;
  aiLocalCancel(): Promise<void>;
  aiLocalRemove(): Promise<AiLocal>;
  aiApp(on: boolean): Promise<AiStatus>;
  aiService(): Promise<AiService>;
  aiConnect(app: AiAppId, on: boolean): Promise<AiService>;
  aiOffered(since: number): Promise<(AiSounds & { serial: number }) | null>;
  aiOpen(page: 'keys' | 'usage' | 'server', provider: string): Promise<void>;
  themePalettes(): Promise<ThemePalettes>;
  themeProblems(theme: PedalTheme): Promise<ThemeProblem[]>;
  themeDerive(theme: PedalTheme): Promise<PedalTheme>;
  themeOpen(): Promise<PedalTheme | null>;
  themeSave(theme: PedalTheme): Promise<string | null>;
  themePedal(): Promise<PedalThemes>;
  themeRead(place: number): Promise<PedalTheme>;
  themeInstall(theme: PedalTheme, place: number): Promise<PedalThemes>;
  themeRemove(place: number): Promise<PedalThemes>;
  themeUse(value: number): Promise<PedalThemes>;
  themePreview(theme: PedalTheme): Promise<void>;
  themePreviewEnd(): Promise<void>;
  themePicture(): Promise<ThemePicture>;
  irDelete(slot: number): Promise<void>;
  captureDelete(slot: number): Promise<void>;
  memory(): Promise<MemoryInfo>;
  memoryUsage(): Promise<MemoryUsage>;
  vaultList(): Promise<VaultItem[]>;
  vaultRestore(id: string): Promise<{ kind: VaultItem['kind']; place: number }>;
  setPrefs(changes: Record<string, unknown>): Promise<void>;
  setLanguage(code: string): Promise<void>;
  status(): Promise<LinkStatus>;
  retry(): Promise<void>;
  meters(): Promise<Meters | null>;      // the status bar's meters; null while the pedal is busy or too old
  levels(): Promise<Levels | null>;      // what each block does to the level (protocol 29); null likewise
  /** what the block in a slot shows of itself as it runs, up to `size` bytes (protocol 32); null likewise */
  blockStatus(slot: number, size: number): Promise<BlockStatus | null>;
  /** blocks' own editors kept in the Studio's data folder (`folder`), and one's file (lib/editors.ts) */
  editors(): Promise<{ folder: string; list: EditorInfo[] }>;
  editorFile(dir: string): Promise<EditorFile>;
  hello(): Promise<Hello>;
  rig(): Promise<Rig>;
  block(slot: number): Promise<Param[]>;
  catalog(menu: number): Promise<CatalogItem[]>;
  edit(op: number, a?: number, b?: number, c?: number, value?: number, text?: string): Promise<EditResult>;
  presets(): Promise<PresetEntry[]>;
  load(index: number): Promise<void>;
  // the presets screen
  preset(index: number): Promise<PresetDetail>;
  compare(a: number, b: number): Promise<CompareResult>;   // two presets side by side, -1 = the edited one (read only)
  rename(index: number, name: string): Promise<string>;
  move(src: number, dst: number): Promise<void>;
  copy(src: number, dst: number): Promise<void>;
  /** protocol 22: the stored preset deleted (its place empty); undoErase puts it back while the place is empty */
  erase(index: number): Promise<void>;
  undoErase(index: number): Promise<void>;
  progress(): Promise<Progress | null>;
  exportPreset(index: number): Promise<ExportDone | null>;     // null when cancelled
  pickPreset(): Promise<PresetFile | null>;
  importPreset(index: number, path: string): Promise<void>;
  packPlan(index: number, path: string, choices: Record<string, PackChoice>, fresh?: boolean): Promise<PackPlan>;
  importPack(index: number, path: string, choices: Record<string, PackChoice>): Promise<{ items: PackItem[]; notes?: string[] }>;
  backup(): Promise<BackupInfo | null>;
  pickBackup(): Promise<BackupInfo | null>;
  restore(path: string): Promise<number>;
  // the control tables (a preset's and the global one)
  controls(index: number, edited?: boolean): Promise<ControlsData>;
  writeControls(index: number, table: CtlTable, mods: ModSettings[] | null): Promise<number>;
  /** protocol 23: the table and modulators played by the active preset `index`, not stored (it counts as modified) */
  liveControls(index: number, table: CtlTable, mods: ModSettings[] | null): Promise<number>;
  globalControls(): Promise<CtlTable>;
  writeGlobalControls(table: CtlTable): Promise<number>;
  // the drums screen (MEUS RITMOS)
  drums(): Promise<DrumState>;
  drumPattern(place: number): Promise<DrumPattern>;
  pickMidi(): Promise<MidiPreview | null>;
  midiPreview(path: string, kit: string, once: boolean): Promise<MidiPreview>;
  drumImport(place: number, path: string, name: string, kit: string, once: boolean): Promise<DrumState>;
  drumRename(place: number, name: string): Promise<DrumState>;
  drumEmpty(place: number): Promise<DrumState>;
  drumPlay(place: number | null, on: boolean): Promise<DrumState>;
  // favorites (protocol 17)
  favorites(): Promise<Favorite[]>;
  favoriteSave(slot: number, name: string, key: number | null): Promise<Favorite[]>;
  favoriteRename(key: number, name: string): Promise<Favorite[]>;
  favoriteDefault(key: number, on: boolean): Promise<Favorite[]>;
  favoriteDelete(key: number): Promise<Favorite[]>;
  favoriteApply(key: number, slot: number, cell: number): Promise<number>;
  favoriteExport(keys: number[]): Promise<{ file: string; count: number } | null>;
  favoriteImport(): Promise<{ file: string; added: number; favorites: Favorite[] } | null>;
  /** the block clipboard (protocol 19): a block of the edited preset copied, pasted over a block or into an empty cell */
  blockCopy(slot: number): Promise<ClipModel>;
  blockPaste(slot: number, cell: number): Promise<number>;
  // the effects screen
  library(): Promise<FxLibrary>;
  pickModules(): Promise<ModulePick[] | null>;
  installModules(paths: string[]): Promise<FxLibrary & { notes?: string[] }>;
  removeModules(ids: number[]): Promise<FxLibrary>;
  // the community's library (wvlib): list, check a module, install it
  wvlibList(q: string, menu: string): Promise<WvlibList>;
  wvlibPreview(slug: string, file: string): Promise<ModulePick>;
  wvlibInstall(slug: string): Promise<{ library: FxLibrary; module: FxModule }>;
  // the NAM screen (Clone slots)
  clones(): Promise<CloneSlot[]>;
  pickNam(): Promise<NamFile | null>;
  writeNam(slot: number, path: string, name: string, native: boolean): Promise<CloneSlot[]>;
  writeCloneFit(slot: number, path: string, name: string): Promise<CloneSlot[]>;
  writeCapture(slot: number, path: string, name: string): Promise<CloneSlot[]>;
  // the firmware
  pickFirmware(): Promise<FirmwareFile | null>;
  updateFirmware(path: string): Promise<UpdateDone>;
  cancelUpdate(): Promise<void>;
  // newer versions (updates.py): not calls to the pedal
  updateCheck(): Promise<Release>;
  updateDownloadFirmware(): Promise<FirmwareFile>;
  openUrl(url: string): Promise<void>;
  // user IRs
  irs(): Promise<IrSlot[]>;
  pickIr(): Promise<IrFile | null>;
  irPreview(path: string, normalize: boolean): Promise<IrFile>;
  writeIr(slot: number, path: string, name: string, normalize: boolean): Promise<IrSlot[]>;
  renameIr(slot: number, name: string): Promise<string[]>;
  // TONE3000's catalog (tone3000.py): not calls to the pedal
  t3kBegin(kind: T3kKind): Promise<{ window: boolean }>;
  t3kState(): Promise<T3kState>;
  t3kCancel(): Promise<void>;
  t3kShow(): Promise<void>;
  t3kFetch(modelId: number): Promise<NamFile | IrFile>;
  t3kOpen(url: string): Promise<void>;
  // the GLOBAL screen (protocol 9)
  settings(): Promise<SettingsReply>;
  setSettings(changes: SettingChanges): Promise<SettingsReply>;
  /** protocol 25: the global EQ's profiles (null: an older waveod); op 1 renames `profile`, op 2 copies the EQ
   *  playing into it */
  eqProfiles(op?: number, profile?: number, name?: string): Promise<EqProfiles | null>;
  // flash dumps (read only)
  dumpFlash(kind: 'all' | 'boot'): Promise<DumpDone | null>;
  pickDump(): Promise<DumpDone | null>;
  cancelTask(): Promise<void>;
  // the pedal screen
  pedalInfo(): Promise<PedalInfo>;
  latency(): Promise<Latency>;
  measureLatency(route: number): Promise<Latency>;
  // the Desempenho screen (protocol 11)
  perfProfile(reset: boolean, play: number): Promise<Profile>;
  pickBenchModule(): Promise<BenchModule | null>;
  benchModule(path: string): Promise<BenchModule>;
  benchStamp(path: string): Promise<number>;
  perfBench(target: BenchTarget, opts: BenchOpts): Promise<BenchResult>;
  // re-amping: a sound file looped into the chain (not calls to the pedal's port)
  reampState(): Promise<ReampState>;
  reampInfo(): Promise<ReampInfo>;
  reampBegin(name: string, frames: number): Promise<void>;
  reampChunk(data: string): Promise<void>;
  reampEnd(): Promise<ReampInfo>;
  reampPlay(on: boolean): Promise<ReampState>;
  reampSeek(pos: number): Promise<ReampState>;
  reampRegion(start: number, end: number): Promise<ReampInfo>;
  reampGain(db: number): Promise<ReampState>;
  // preset volume levelling (level.py): measured with the re-amp loop, then written
  levelPlan(count: number): Promise<LevelPlan>;
  levelMeasure(indices: number[], discard: boolean): Promise<LevelResult>;
  levelApply(changes: { index: number; volume: number }[], discard: boolean): Promise<number>;
  levelUndoInfo(): Promise<LevelUndo | null>;
  levelUndo(discard: boolean): Promise<{ restored: number; skipped: number }>;
}

interface PyApi {
  remote_status(): Promise<RemoteStatus>;
  remote_set(changes: RemoteChanges): Promise<RemoteStatus>;
  remote_pair_start(): Promise<null>;
  remote_pair_state(): Promise<RemotePairing>;
  remote_pair_answer(allow: boolean, code: string): Promise<boolean>;
  remote_pair_cancel(): Promise<null>;
  remote_device_set(device_id: string, level: RemoteLevel): Promise<RemoteStatus>;
  remote_device_remove(device_id: string): Promise<RemoteStatus>;
  remote_confirm_state(): Promise<RemoteConfirm | null>;
  remote_confirm_answer(id: string, allow: boolean): Promise<boolean>;
  live_state(): Promise<LiveState>;
  layouts(): Promise<{ layouts: RemoteLayout[] }>;
  layout_save(layout: RemoteLayout): Promise<RemoteLayout>;
  layout_delete(id: string): Promise<null>;
  run_action(action: RemoteAction): Promise<null>;
  prefs(): Promise<Record<string, unknown>>;
  set_prefs(changes: Record<string, unknown>): Promise<null>;
  sound_catalog(): Promise<SoundCatalog>;
  assistant_status(): Promise<AiStatus>;
  assistant_local(): Promise<AiLocal>;
  assistant_local_setup(model_id: string): Promise<AiLocalJob>;
  assistant_local_progress(): Promise<AiLocalJob | null>;
  assistant_local_cancel(): Promise<null>;
  assistant_local_remove(): Promise<AiLocal>;
  assistant_set_key(provider: AiProvider, key: string): Promise<AiStatus>;
  assistant_sign_in(provider: AiProvider): Promise<AiStatus>;
  assistant_cancel_sign_in(): Promise<null>;
  assistant_disconnect(provider: AiProvider): Promise<AiStatus>;
  assistant_models(provider: AiProvider): Promise<{ models: { id: string; name: string }[]; default: string }>;
  assistant_patches(provider: AiProvider, model: string, request: string): Promise<AiSounds>;
  assistant_start(kind: 'patches' | 'themes', provider: AiProvider, model: string, request: string): Promise<AiJob>;
  assistant_progress(): Promise<AiJob | null>;
  assistant_cancel(): Promise<AiJob | null>;
  assistant_local_server(server: string, port: number, key: string | null): Promise<AiLocal>;
  assistant_apply(option: AiOption, index: number, mode: AiMode, discard: boolean): Promise<{ index: number; skipped: string[] }>;
  assistant_save(index: number): Promise<null>;
  assistant_app(on: boolean): Promise<AiStatus>;
  assistant_service(): Promise<AiService>;
  assistant_connect(app: AiAppId, on: boolean): Promise<AiService>;
  assistant_offered(since: number): Promise<(AiSounds & { serial: number }) | null>;
  assistant_open(page: 'keys' | 'usage' | 'server', provider: string): Promise<null>;
  theme_palettes(): Promise<ThemePalettes>;
  theme_problems(theme: PedalTheme): Promise<ThemeProblem[]>;
  theme_derive(theme: PedalTheme): Promise<PedalTheme>;
  theme_open(): Promise<PedalTheme | null>;
  theme_save(theme: PedalTheme): Promise<string | null>;
  theme_pedal(): Promise<PedalThemes>;
  theme_read(place: number): Promise<PedalTheme>;
  theme_install(theme: PedalTheme, place: number): Promise<PedalThemes>;
  theme_remove(place: number): Promise<PedalThemes>;
  theme_use(value: number): Promise<PedalThemes>;
  theme_preview(theme: PedalTheme): Promise<null>;
  theme_preview_end(): Promise<null>;
  theme_picture(): Promise<ThemePicture>;
  assistant_themes(provider: AiProvider, model: string, request: string): Promise<AiLooks>;
  ir_delete(slot: number): Promise<null>;
  capture_delete(slot: number): Promise<null>;
  memory(): Promise<MemoryInfo>;
  memory_usage(): Promise<MemoryUsage>;
  vault_list(): Promise<VaultItem[]>;
  vault_restore(id: string): Promise<{ kind: VaultItem['kind']; place: number }>;
  set_language(code: string): Promise<null>;
  status(): Promise<LinkStatus>;
  retry(): Promise<null>;
  meters(): Promise<Meters | null>;
  levels(): Promise<Levels | null>;
  block_status(slot: number, size: number): Promise<BlockStatus | null>;
  editors(): Promise<{ folder: string; list: EditorInfo[] }>;
  editor_file(name: string): Promise<EditorFile>;
  hello(): Promise<Hello>;
  rig(): Promise<Rig>;
  block(slot: number): Promise<Param[]>;
  catalog(menu: number): Promise<CatalogItem[]>;
  edit(op: number, a: number, b: number, c: number, value: number, text: string | null): Promise<EditResult>;
  presets(): Promise<PresetEntry[]>;
  load(index: number): Promise<null>;
  preset(index: number): Promise<PresetDetail>;
  compare(a: number, b: number): Promise<CompareResult>;   // two presets side by side, -1 = the edited one (read only)
  rename(index: number, name: string): Promise<string>;
  move(src: number, dst: number): Promise<null>;
  copy(src: number, dst: number): Promise<null>;
  erase(index: number): Promise<null>;
  undo_erase(index: number): Promise<null>;
  progress(): Promise<Progress | null>;
  export_preset(index: number): Promise<ExportDone | null>;
  pick_preset(): Promise<PresetFile | null>;
  import_preset(index: number, path: string): Promise<null>;
  pack_plan(index: number, path: string, choices: Record<string, PackChoice>, fresh: boolean): Promise<PackPlan>;
  import_pack(index: number, path: string, choices: Record<string, PackChoice>): Promise<{ items: PackItem[]; notes?: string[] }>;
  backup(): Promise<BackupInfo | null>;
  pick_backup(): Promise<BackupInfo | null>;
  restore(path: string): Promise<number>;
  controls(index: number, edited?: boolean): Promise<ControlsData>;
  write_controls(index: number, table: CtlTable, mods: ModSettings[] | null): Promise<number>;
  live_controls(index: number, table: CtlTable, mods: ModSettings[] | null): Promise<number>;
  global_controls(): Promise<CtlTable>;
  write_global_controls(table: CtlTable): Promise<number>;
  drums(): Promise<DrumState>;
  drum_pattern(place: number): Promise<DrumPattern>;
  pick_midi(): Promise<MidiPreview | null>;
  midi_preview(path: string, kit: string, once: boolean): Promise<MidiPreview>;
  drum_import(place: number, path: string, name: string, kit: string, once: boolean): Promise<DrumState>;
  drum_rename(place: number, name: string): Promise<DrumState>;
  drum_empty(place: number): Promise<DrumState>;
  drum_play(place: number | null, on: boolean): Promise<DrumState>;
  favorites(): Promise<Favorite[]>;
  favorite_save(slot: number, name: string, key: number | null): Promise<Favorite[]>;
  favorite_rename(key: number, name: string): Promise<Favorite[]>;
  favorite_default(key: number, on: boolean): Promise<Favorite[]>;
  favorite_delete(key: number): Promise<Favorite[]>;
  favorite_apply(key: number, slot: number, cell: number): Promise<number>;
  favorite_export(keys: number[]): Promise<{ file: string; count: number } | null>;
  favorite_import(): Promise<{ file: string; added: number; favorites: Favorite[] } | null>;
  block_copy(slot: number): Promise<ClipModel>;
  block_paste(slot: number, cell: number): Promise<number>;
  library(): Promise<FxLibrary>;
  pick_modules(): Promise<ModulePick[] | null>;
  install_modules(paths: string[]): Promise<FxLibrary & { notes?: string[] }>;
  remove_modules(ids: number[]): Promise<FxLibrary>;
  wvlib_list(q: string, menu: string): Promise<WvlibList>;
  wvlib_preview(slug: string, file: string): Promise<ModulePick>;
  wvlib_install(slug: string): Promise<{ library: FxLibrary; module: FxModule }>;
  clones(): Promise<CloneSlot[]>;
  pick_nam(): Promise<NamFile | null>;
  write_nam(slot: number, path: string, name: string, native: boolean): Promise<CloneSlot[]>;
  write_clone_fit(slot: number, path: string, name: string): Promise<CloneSlot[]>;
  write_capture(slot: number, path: string, name: string): Promise<CloneSlot[]>;
  pick_firmware(): Promise<FirmwareFile | null>;
  update_firmware(path: string): Promise<UpdateDone>;
  cancel_update(): Promise<null>;
  update_check(): Promise<Release>;
  update_download_firmware(): Promise<FirmwareFile>;
  open_url(url: string): Promise<null>;
  irs(): Promise<IrSlot[]>;
  pick_ir(): Promise<IrFile | null>;
  ir_preview(path: string, normalize: boolean): Promise<IrFile>;
  write_ir(slot: number, path: string, name: string, normalize: boolean): Promise<IrSlot[]>;
  rename_ir(slot: number, name: string): Promise<string[]>;
  t3k_begin(kind: T3kKind): Promise<{ window: boolean }>;
  t3k_state(): Promise<T3kState>;
  t3k_cancel(): Promise<void>;
  t3k_show(): Promise<void>;
  t3k_fetch(model_id: number): Promise<NamFile | IrFile>;
  t3k_open(url: string): Promise<void>;
  settings(): Promise<SettingsReply>;
  set_settings(changes: SettingChanges): Promise<SettingsReply>;
  eq_profiles(op: number, profile: number, name: string | null): Promise<EqProfiles | null>;
  dump_flash(kind: string): Promise<DumpDone | null>;
  pick_dump(): Promise<DumpDone | null>;
  cancel_task(): Promise<null>;
  pedal_info(): Promise<PedalInfo>;
  latency(): Promise<Latency>;
  measure_latency(route: number): Promise<Latency>;
  perf_profile(reset: boolean, play: number): Promise<Profile>;
  pick_bench_module(): Promise<BenchModule | null>;
  bench_module(path: string): Promise<BenchModule>;
  bench_stamp(path: string): Promise<number>;
  perf_bench(target: BenchTarget, opts: BenchOpts): Promise<BenchResult>;
  reamp_state(): Promise<ReampState>;
  reamp_info(): Promise<ReampInfo>;
  reamp_begin(name: string, frames: number): Promise<null>;
  reamp_chunk(data: string): Promise<null>;
  reamp_end(): Promise<ReampInfo>;
  reamp_play(on: boolean): Promise<ReampState>;
  reamp_seek(pos: number): Promise<ReampState>;
  reamp_region(start: number, end: number): Promise<ReampInfo>;
  reamp_gain(db: number): Promise<ReampState>;
  level_plan(count: number): Promise<LevelPlan>;
  level_measure(indices: number[], discard: boolean): Promise<LevelResult>;
  level_apply(changes: { index: number; volume: number }[], discard: boolean): Promise<number>;
  level_undo_info(): Promise<LevelUndo | null>;
  level_undo(discard: boolean): Promise<{ restored: number; skipped: number }>;
}

declare global {
  interface Window {
    pywebview?: { api: PyApi };
    __waveodKey?: string;
  }
}

/** pywebview injects window.pywebview.api a moment after the page loads */
function waitForPywebview(ms: number): Promise<PyApi | null> {
  return new Promise((resolve) => {
    if (window.pywebview?.api) return resolve(window.pywebview.api);
    const done = () => resolve(window.pywebview?.api ?? null);
    window.addEventListener('pywebviewready', done, { once: true });
    setTimeout(done, ms);
  });
}

class PyBackend implements Backend {
  constructor(private api: PyApi) {}
  remoteStatus() { return this.api.remote_status(); }
  remoteSet(changes: RemoteChanges) { return this.api.remote_set(changes); }
  async remotePairStart() { await this.api.remote_pair_start(); }
  remotePairState() { return this.api.remote_pair_state(); }
  remotePairAnswer(allow: boolean, code: string) { return this.api.remote_pair_answer(allow, code); }
  async remotePairCancel() { await this.api.remote_pair_cancel(); }
  remoteDeviceSet(id: string, level: RemoteLevel) { return this.api.remote_device_set(id, level); }
  remoteDeviceRemove(id: string) { return this.api.remote_device_remove(id); }
  remoteConfirmState() { return this.api.remote_confirm_state(); }
  remoteConfirmAnswer(id: string, allow: boolean) { return this.api.remote_confirm_answer(id, allow); }
  prefs() { return this.api.prefs(); }
  aiStatus() { return this.api.assistant_status(); }
  aiSetKey(provider: AiProvider, key: string) { return this.api.assistant_set_key(provider, key); }
  aiSignIn(provider: AiProvider) { return this.api.assistant_sign_in(provider); }
  async aiCancelSignIn() { await this.api.assistant_cancel_sign_in(); }
  aiDisconnect(provider: AiProvider) { return this.api.assistant_disconnect(provider); }
  aiModels(provider: AiProvider) { return this.api.assistant_models(provider); }
  aiStart(kind: 'patches' | 'themes', provider: AiProvider, model: string, request: string) { return this.api.assistant_start(kind, provider, model, request); }
  aiProgress() { return this.api.assistant_progress(); }
  aiCancel() { return this.api.assistant_cancel(); }
  aiLocalServer(server: string, port: number, key: string | null) { return this.api.assistant_local_server(server, port, key); }
  aiApply(option: AiOption, index: number, mode: AiMode, discard: boolean) { return this.api.assistant_apply(option, index, mode, discard); }
  async aiSave(index: number) { await this.api.assistant_save(index); }
  aiLocal() { return this.api.assistant_local(); }
  aiLocalSetup(model: string) { return this.api.assistant_local_setup(model); }
  aiLocalProgress() { return this.api.assistant_local_progress(); }
  async aiLocalCancel() { await this.api.assistant_local_cancel(); }
  aiLocalRemove() { return this.api.assistant_local_remove(); }
  aiApp(on: boolean) { return this.api.assistant_app(on); }
  aiService() { return this.api.assistant_service(); }
  aiConnect(app: AiAppId, on: boolean) { return this.api.assistant_connect(app, on); }
  aiOffered(since: number) { return this.api.assistant_offered(since); }
  async aiOpen(page: 'keys' | 'usage' | 'server', provider: string) { await this.api.assistant_open(page, provider); }
  themePalettes() { return this.api.theme_palettes(); }
  themeProblems(theme: PedalTheme) { return this.api.theme_problems(theme); }
  themeDerive(theme: PedalTheme) { return this.api.theme_derive(theme); }
  themeOpen() { return this.api.theme_open(); }
  themeSave(theme: PedalTheme) { return this.api.theme_save(theme); }
  themePedal() { return this.api.theme_pedal(); }
  themeRead(place: number) { return this.api.theme_read(place); }
  themeInstall(theme: PedalTheme, place: number) { return this.api.theme_install(theme, place); }
  themeRemove(place: number) { return this.api.theme_remove(place); }
  themeUse(value: number) { return this.api.theme_use(value); }
  async themePreview(theme: PedalTheme) { await this.api.theme_preview(theme); }
  async themePreviewEnd() { await this.api.theme_preview_end(); }
  themePicture() { return this.api.theme_picture(); }
  async irDelete(slot: number) { await this.api.ir_delete(slot); }
  async captureDelete(slot: number) { await this.api.capture_delete(slot); }
  memory() { return this.api.memory(); }
  memoryUsage() { return this.api.memory_usage(); }
  vaultList() { return this.api.vault_list(); }
  vaultRestore(id: string) { return this.api.vault_restore(id); }
  async setPrefs(changes: Record<string, unknown>) { await this.api.set_prefs(changes); }
  async setLanguage(code: string) { await this.api.set_language(code); }
  status() { return this.api.status(); }
  async retry() { await this.api.retry(); }
  meters() { return this.api.meters(); }
  levels() { return this.api.levels(); }
  blockStatus(slot: number, size: number) { return this.api.block_status(slot, size); }
  editors() { return this.api.editors(); }
  editorFile(dir: string) { return this.api.editor_file(dir); }
  hello() { return this.api.hello(); }
  rig() { return this.api.rig(); }
  block(slot: number) { return this.api.block(slot); }
  catalog(menu: number) { return this.api.catalog(menu); }
  edit(op: number, a = 0, b = 0, c = 0, value = 0, text?: string) { return this.api.edit(op, a, b, c, value, text ?? null); }
  presets() { return this.api.presets(); }
  async load(index: number) { await this.api.load(index); }
  preset(index: number) { return this.api.preset(index); }
  compare(a: number, b: number) { return this.api.compare(a, b); }
  rename(index: number, name: string) { return this.api.rename(index, name); }
  async move(src: number, dst: number) { await this.api.move(src, dst); }
  async copy(src: number, dst: number) { await this.api.copy(src, dst); }
  async erase(index: number) { await this.api.erase(index); }
  async undoErase(index: number) { await this.api.undo_erase(index); }
  progress() { return this.api.progress(); }
  exportPreset(index: number) { return this.api.export_preset(index); }
  pickPreset() { return this.api.pick_preset(); }
  async importPreset(index: number, path: string) { await this.api.import_preset(index, path); }
  packPlan(index: number, path: string, choices: Record<string, PackChoice>, fresh = false) {
    return this.api.pack_plan(index, path, choices, fresh);
  }
  importPack(index: number, path: string, choices: Record<string, PackChoice>) { return this.api.import_pack(index, path, choices); }
  backup() { return this.api.backup(); }
  pickBackup() { return this.api.pick_backup(); }
  restore(path: string) { return this.api.restore(path); }
  controls(index: number, edited = false) { return this.api.controls(index, edited); }
  writeControls(index: number, table: CtlTable, mods: ModSettings[] | null) { return this.api.write_controls(index, table, mods); }
  liveControls(index: number, table: CtlTable, mods: ModSettings[] | null) { return this.api.live_controls(index, table, mods); }
  globalControls() { return this.api.global_controls(); }
  writeGlobalControls(table: CtlTable) { return this.api.write_global_controls(table); }
  drums() { return this.api.drums(); }
  drumPattern(place: number) { return this.api.drum_pattern(place); }
  pickMidi() { return this.api.pick_midi(); }
  midiPreview(path: string, kit: string, once: boolean) { return this.api.midi_preview(path, kit, once); }
  drumImport(place: number, path: string, name: string, kit: string, once: boolean) {
    return this.api.drum_import(place, path, name, kit, once);
  }
  drumRename(place: number, name: string) { return this.api.drum_rename(place, name); }
  drumEmpty(place: number) { return this.api.drum_empty(place); }
  drumPlay(place: number | null, on: boolean) { return this.api.drum_play(place, on); }
  favorites() { return this.api.favorites(); }
  favoriteSave(slot: number, name: string, key: number | null) { return this.api.favorite_save(slot, name, key); }
  favoriteRename(key: number, name: string) { return this.api.favorite_rename(key, name); }
  favoriteDefault(key: number, on: boolean) { return this.api.favorite_default(key, on); }
  favoriteDelete(key: number) { return this.api.favorite_delete(key); }
  favoriteApply(key: number, slot: number, cell: number) { return this.api.favorite_apply(key, slot, cell); }
  favoriteExport(keys: number[]) { return this.api.favorite_export(keys); }
  favoriteImport() { return this.api.favorite_import(); }
  blockCopy(slot: number) { return this.api.block_copy(slot); }
  blockPaste(slot: number, cell: number) { return this.api.block_paste(slot, cell); }
  library() { return this.api.library(); }
  pickModules() { return this.api.pick_modules(); }
  installModules(paths: string[]) { return this.api.install_modules(paths); }
  removeModules(ids: number[]) { return this.api.remove_modules(ids); }
  wvlibList(q: string, menu: string) { return this.api.wvlib_list(q, menu); }
  wvlibPreview(slug: string, file: string) { return this.api.wvlib_preview(slug, file); }
  wvlibInstall(slug: string) { return this.api.wvlib_install(slug); }
  clones() { return this.api.clones(); }
  pickNam() { return this.api.pick_nam(); }
  writeNam(slot: number, path: string, name: string, native: boolean) { return this.api.write_nam(slot, path, name, native); }
  writeCloneFit(slot: number, path: string, name: string) { return this.api.write_clone_fit(slot, path, name); }
  writeCapture(slot: number, path: string, name: string) { return this.api.write_capture(slot, path, name); }
  pickFirmware() { return this.api.pick_firmware(); }
  updateFirmware(path: string) { return this.api.update_firmware(path); }
  async cancelUpdate() { await this.api.cancel_update(); }
  updateCheck() { return this.api.update_check(); }
  updateDownloadFirmware() { return this.api.update_download_firmware(); }
  async openUrl(url: string) { await this.api.open_url(url); }
  irs() { return this.api.irs(); }
  pickIr() { return this.api.pick_ir(); }
  irPreview(path: string, normalize: boolean) { return this.api.ir_preview(path, normalize); }
  writeIr(slot: number, path: string, name: string, normalize: boolean) { return this.api.write_ir(slot, path, name, normalize); }
  renameIr(slot: number, name: string) { return this.api.rename_ir(slot, name); }
  t3kBegin(kind: T3kKind) { return this.api.t3k_begin(kind); }
  t3kState() { return this.api.t3k_state(); }
  async t3kCancel() { await this.api.t3k_cancel(); }
  async t3kShow() { await this.api.t3k_show(); }
  t3kFetch(modelId: number) { return this.api.t3k_fetch(modelId); }
  async t3kOpen(url: string) { await this.api.t3k_open(url); }
  settings() { return this.api.settings(); }
  setSettings(changes: SettingChanges) { return this.api.set_settings(changes); }
  eqProfiles(op = 0, profile = 0, name?: string) { return this.api.eq_profiles(op, profile, name ?? null); }
  dumpFlash(kind: 'all' | 'boot') { return this.api.dump_flash(kind); }
  pickDump() { return this.api.pick_dump(); }
  async cancelTask() { await this.api.cancel_task(); }
  pedalInfo() { return this.api.pedal_info(); }
  latency() { return this.api.latency(); }
  measureLatency(route: number) { return this.api.measure_latency(route); }
  perfProfile(reset: boolean, play: number) { return this.api.perf_profile(reset, play); }
  pickBenchModule() { return this.api.pick_bench_module(); }
  benchModule(path: string) { return this.api.bench_module(path); }
  benchStamp(path: string) { return this.api.bench_stamp(path); }
  perfBench(target: BenchTarget, opts: BenchOpts) { return this.api.perf_bench(target, opts); }
  reampState() { return this.api.reamp_state(); }
  reampInfo() { return this.api.reamp_info(); }
  async reampBegin(name: string, frames: number) { await this.api.reamp_begin(name, frames); }
  async reampChunk(data: string) { await this.api.reamp_chunk(data); }
  reampEnd() { return this.api.reamp_end(); }
  reampPlay(on: boolean) { return this.api.reamp_play(on); }
  reampSeek(pos: number) { return this.api.reamp_seek(pos); }
  reampRegion(start: number, end: number) { return this.api.reamp_region(start, end); }
  reampGain(db: number) { return this.api.reamp_gain(db); }
  levelPlan(count: number) { return this.api.level_plan(count); }
  levelMeasure(indices: number[], discard: boolean) { return this.api.level_measure(indices, discard); }
  levelApply(changes: { index: number; volume: number }[], discard: boolean) { return this.api.level_apply(changes, discard); }
  levelUndoInfo() { return this.api.level_undo_info(); }
  levelUndo(discard: boolean) { return this.api.level_undo(discard); }
}

/** The window hands this page (its top frame, and nothing else) the key that every call must bring
 *  (waveod_studio/door.py): it comes as the page finishes loading, before or after this asks. */
function waitForKey(ms: number): Promise<string | null> {
  const take = () => {
    const k = window.__waveodKey ?? null;
    delete window.__waveodKey;
    return k;
  };
  return new Promise((resolve) => {
    if (window.__waveodKey) return resolve(take());
    const done = () => resolve(take());
    window.addEventListener('waveodkey', done, { once: true });
    setTimeout(done, ms);
  });
}

/** the window's calls with the key put first in each */
function keyed(py: PyApi, key: string): PyApi {
  const calls = py as unknown as Record<string, (...args: unknown[]) => unknown>;
  return new Proxy({} as PyApi, {
    get: (_, name) => (typeof name === 'string' ? (...args: unknown[]) => calls[name](key, ...args) : undefined),
  });
}

export const inMobileApp = /[?&](computer|mobile)\b/.test(location.search);

export async function connectBackend(): Promise<Backend> {
  // inside the mobile app's frame (phone/Studio.svelte) the parent page hands over the paired computer
  const framed = location.search.includes('computer')
    ? (window.parent as unknown as { studioApi?: PyApi }).studioApi : undefined;
  if (framed) return new PyBackend(framed);
  const py = await waitForPywebview(4000);
  if (py) {
    const key = await waitForKey(15000);
    if (key === null) throw new Error('the window gave this page no key');
    return new PyBackend(keyed(py, key));
  }
  const { DemoBackend } = await import('./demo');
  return new DemoBackend();
}

/** a message for the user out of whatever a call threw */
export function errorText(e: unknown): string {
  if (e instanceof Error) return e.message;
  if (typeof e === 'object' && e && 'message' in e) return String((e as { message: unknown }).message);
  return String(e);
}
