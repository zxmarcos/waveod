<script lang="ts">
  // The playing preset's name and place, and its scenes.
  import { EDIT } from '../lib/types';
  import { t } from '../lib/i18n.svelte';
  import { SAVE } from './backend';
  import { remote } from './store.svelte';
  import Sheet from './Sheet.svelte';

  const label = (i: number) => String(Math.floor(i / 4) + 1).padStart(2, '0') + 'ABCD'[i % 4];
  const preset = $derived(remote.state!.preset!);
  const scenes = $derived(remote.state!.scene?.names ?? []);
  const active = $derived(remote.state!.scene?.active ?? 0);

  let name = $derived(preset.name);
  let sceneName = $derived(scenes[active] ?? '');
  let target = $state(0);
  let asking = $state<'save' | 'move' | null>(null);

  const rename = () => remote.change((b) => b.edit(EDIT.NAME, 0, 0, 0, 0, name.trim().slice(0, 17)));
  const renameScene = () => {
    const n = active, text = sceneName.trim().toUpperCase().slice(0, 10);
    remote.change((b) => b.edit(EDIT.SCENE_NAME, n, 0, 0, 0, text));
  };

  function yes() {
    const kind = asking, from = preset.index, to = target, text = preset.name;
    asking = null;
    if (kind === 'save') remote.change((b) => b.edit(SAVE, to, 0, 0, 0, text));
    else remote.change((b) => b.call('move', from, to));
  }
</script>

<h3>{t('phone.name')}</h3>
<div class="line">
  <input bind:value={name} maxlength="17" aria-label={t('phone.name')} />
  <button disabled={!name.trim() || name === preset.name} onclick={rename}>{t('phone.rename')}</button>
</div>
<p class="note">{t('phone.rename_note')}</p>

<h3>{t('phone.other_place')}</h3>
<div class="line">
  <select bind:value={target} aria-label={t('phone.other_place')}>
    {#each remote.presets as p (p.index)}<option value={p.index}>{label(p.index)} {p.name}</option>{/each}
  </select>
  <button disabled={!remote.canSave || target === preset.index} onclick={() => (asking = 'save')}>{t('phone.save_here')}</button>
  <button disabled={!remote.canSave || target === preset.index || preset.modified} onclick={() => (asking = 'move')}>{t('phone.move_here')}</button>
</div>
{#if !remote.canSave}
  <p class="note">{t('phone.locked')}</p>
{:else if preset.modified}
  <p class="note">{t('phone.move_dirty')}</p>
{/if}

<h3>{t('phone.scenes')}</h3>
<div class="line">
  {#each scenes as scene, n (n)}
    <button class={{ on: active === n }} onclick={() => remote.change((b) => b.edit(EDIT.SCENE_PICK, n))}>{scene || n + 1}</button>
  {/each}
</div>
<div class="line">
  <input bind:value={sceneName} maxlength="10" aria-label={t('phone.scene_name')} />
  <button disabled={!sceneName.trim()} onclick={renameScene}>{t('phone.rename')}</button>
</div>
<p class="note">{t('phone.copy_scene')}</p>
<div class="line">
  {#each scenes as scene, n (n)}
    {#if n !== active}
      <button onclick={() => { const from = active; remote.change((b) => b.edit(EDIT.SCENE_COPY, from, n)); }}>→ {scene || n + 1}</button>
    {/if}
  {/each}
  <button onclick={() => { const n = active; remote.change((b) => b.edit(EDIT.SCENE_REVERT, n)); }}>{t('phone.revert_scene')}</button>
</div>

{#if asking}
  <Sheet title={t(asking === 'save' ? 'phone.save_here' : 'phone.move_here')} close={() => (asking = null)}>
    <p>{t(asking === 'save' ? 'phone.overwrite_text' : 'phone.move_text', { place: label(target), name: remote.presets[target]?.name ?? '' })}</p>
    <div class="line">
      <button onclick={() => (asking = null)}>{t('phone.cancel')}</button>
      <button onclick={yes}>{t(asking === 'save' ? 'phone.save' : 'phone.move')}</button>
    </div>
  </Sheet>
{/if}

<style>
  input, select { flex: 1; }
  .line + .line { margin-top: 8px; }
</style>
