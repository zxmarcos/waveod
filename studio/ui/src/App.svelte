<!--
  THESIS: the chain is the screen. The pedal's own 2 x 6 grid, wired the way the signal really flows, at a size
  you can grab; not a list of slots with a form beside it.
  OWN-WORLD: the pedal's redesigned screens grown up: its theme roles (src/ui/theme.c), surfaces in steps instead
  of lines, pills, amber only for the app's own state and actions, every effect in its menu's tint with the bright
  tag and line icon; Barlow Semi Condensed throughout, tabular figures for values.
  STORY: open it, see the preset as the pedal plays it, pick a block, turn its knobs, drag models in, switch
  routing and scenes; the pedal answers every move.
  FIRST VIEWPORT: the presets as a list at the far left (160-200px, hidden from the preset bar), then search, category
  chips and the model list (300px); the preset bar on top; the
  routing row and the chain centred together, scaled to fit; the selected block's knob cards in a sunk panel.
  FORM: a grid of blocks with a side browser (user's choice), pedal identity (DESIGN.md).
-->
<script lang="ts">
  import { inMobileApp } from './lib/api';
  import TopBar from './components/TopBar.svelte';
  import StatusBar from './components/StatusBar.svelte';
  import Browser from './components/Browser.svelte';
  import PresetRail from './components/PresetRail.svelte';
  import PresetBar from './components/PresetBar.svelte';
  import Grid from './components/Grid.svelte';
  import ParamPanel from './components/ParamPanel.svelte';
  import LevelsPanel from './components/LevelsPanel.svelte';
  import { levels } from './lib/levels.svelte';
  import Toast from './components/Toast.svelte';
  import Dialog from './components/Dialog.svelte';
  import PresetsScreen from './components/PresetsScreen.svelte';
  import DrumsScreen from './components/DrumsScreen.svelte';
  import ConnectScreen from './components/ConnectScreen.svelte';
  import PedalScreen from './components/PedalScreen.svelte';
  import EffectsScreen from './components/EffectsScreen.svelte';
  import NamScreen from './components/NamScreen.svelte';
  import GlobalScreen from './components/GlobalScreen.svelte';
  import IrsScreen from './components/IrsScreen.svelte';
  import PerfScreen from './components/PerfScreen.svelte';
  import MemoryScreen from './components/MemoryScreen.svelte';
  import ThemeScreen from './components/ThemeScreen.svelte';
  import AssistantScreen from './components/AssistantScreen.svelte';
  import FirmwareSheet from './components/FirmwareSheet.svelte';
  import PackImport from './components/PackImport.svelte';
  import ControlsEditor from './components/ControlsEditor.svelte';
  import ReampPanel from './components/ReampPanel.svelte';
  import LevelDialog from './components/LevelDialog.svelte';
  import CompareSheet from './components/CompareSheet.svelte';
  import { level } from './lib/level.svelte';
  import { reamp } from './lib/reamp.svelte';
  import { ctl } from './lib/ctl.svelte';
  import { pedal } from './lib/pedal.svelte';
  import { studio } from './lib/store.svelte';
  import { look } from './lib/theme.svelte';
  import { updates } from './lib/updates.svelte';
  import UpdateSheet from './components/UpdateSheet.svelte';
  import RemoteConfirm from './components/RemoteConfirm.svelte';
  import { untrack } from 'svelte';

  // the presets list beside the chain only in a window with room for it (PresetRail.svelte, its switch in PresetBar)
  const RAIL_MQ = matchMedia('(min-width: 1240px)');
  let roomy = $state(RAIL_MQ.matches);
  $effect(() => {
    const on = () => (roomy = RAIL_MQ.matches);
    RAIL_MQ.addEventListener('change', on);
    return () => RAIL_MQ.removeEventListener('change', on);
  });

  $effect(() => {
    void studio.start().then(() => {
      updates.init();
      // the theme kept in the Studio's preferences
      look.save = (theme) => void studio.direct((b) => b.setPrefs({ theme })).catch(() => {});
      void studio.direct((b) => b.prefs()).then((p) => look.load(p)).catch(() => {});
    });
  });
  // a pedal connected (again, maybe with another firmware): the update sheet by itself when its firmware is older
  $effect(() => {
    void studio.link?.version;
    void studio.link?.phase;
    untrack(() => updates.popUp());
  });

  function key(e: KeyboardEvent) {
    const t = e.target as HTMLElement;
    if (t.tagName === 'INPUT' || studio.dialog || studio.progress || studio.pack || level.open || studio.comparing !== null || !studio.online) return;
    if (ctl.showsOn(studio.screen)) return;                  // the controls editor has its own keys
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 's') {
      e.preventDefault();
      if (studio.rig?.dirty) void studio.save();
      return;
    }
    if (studio.screen !== 'grid') return;
    const blk = studio.selectedBlock;
    // Ctrl/Cmd + C / V: the block clipboard; not over a text being typed or selected, nor under a sheet or a question
    const k = e.key.toLowerCase();
    if ((e.ctrlKey || e.metaKey) && !e.altKey && !e.shiftKey && (k === 'c' || k === 'v') && studio.canClipboard) {
      const typing = t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable;
      const sheet = t.closest?.('[role="dialog"], [role="alertdialog"], [role="menu"]') ||
                    document.querySelector('[aria-modal="true"]');
      if (typing || sheet || (window.getSelection()?.toString() ?? '') !== '') return;
      if (k === 'c' && blk) {
        e.preventDefault();
        void studio.copyBlock(blk.slot);
      } else if (k === 'v' && studio.blockClip) {
        e.preventDefault();
        void studio.pasteBlock();
      }
      return;
    }
    if (e.key === 'Delete' && blk) void studio.remove(blk.slot);
    else if (e.key === 'Escape') studio.selection = null;
  }
</script>

<svelte:window onkeydown={key} />

<div class="app">
  <TopBar />
  <div class="body">
    {#if !studio.everConnected}
      <ConnectScreen />
    {:else if ctl.showsOn(studio.screen)}
      <ControlsEditor />
    {:else if studio.screen === 'presets'}
      <PresetsScreen />
    {:else if studio.screen === 'drums'}
      <DrumsScreen />
    {:else if studio.screen === 'pedal'}
      <PedalScreen />
    {:else if studio.screen === 'effects'}
      <EffectsScreen />
    {:else if studio.screen === 'nam'}
      <NamScreen />
    {:else if studio.screen === 'global'}
      <GlobalScreen />
    {:else if studio.screen === 'irs'}
      <IrsScreen />
    {:else if studio.screen === 'perf'}
      <PerfScreen />
    {:else if studio.screen === 'themes'}
      <ThemeScreen />
    {:else if studio.screen === 'memory'}
      <MemoryScreen />
    {:else if studio.screen === 'assistant'}
      <AssistantScreen />
    {:else}
      {#if studio.rail && roomy}<PresetRail />{/if}
      <Browser />
      <main>
        <PresetBar />
        <Grid />
        {#if levels.open && studio.canLevels}<LevelsPanel />{:else}<ParamPanel />{/if}
      </main>
    {/if}
  </div>
  <StatusBar />
  {#if level.open}<LevelDialog />{/if}
  {#if studio.comparing !== null}<CompareSheet />{/if}
  {#if reamp.open}<ReampPanel />{/if}
  {#if studio.everConnected && !studio.online && studio.link?.phase !== 'updating'}<ConnectScreen overlay />{/if}
  {#if updates.open && updates.release}<UpdateSheet />{/if}
  {#if pedal.fw}<FirmwareSheet />{/if}
  {#if studio.pack}<PackImport />{/if}
  <Toast />
  <Dialog />
  {#if !inMobileApp}<RemoteConfirm />{/if}
</div>

<style>
  .app { display: flex; flex-direction: column; height: 100%; min-width: 1100px; }
  .body { flex: 1; display: flex; min-height: 0; }
  main { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  /* the presets list in a narrower window: the model list gives up some of its width too, for the preset bar */
  @media (max-width: 1439px) { .body :global(.rail + .browser) { width: 232px; } }
</style>
