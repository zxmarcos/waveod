<!-- Author: Matt Lalumiere -->
<!--
  A model on this computer: what the computer can run, the models that fit with one recommended, and the four steps of
  the setup (runtime, download, start, test) as they happen. Nothing is fetched before the confirm.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import { assistant } from '../lib/assistant.svelte';
  import { t } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';

  const STEPS = ['runtime', 'download', 'start', 'test'] as const;
  const info = $derived(assistant.local);
  const job = $derived(info?.setup);
  const running = $derived(job?.state === 'running');
  const at = $derived(job ? STEPS.indexOf(job.step) : -1);
  let chosen = $state('');
  const model = $derived(info?.models.find((m) => m.id === chosen) ?? info?.models.find((m) => m.recommended));
  const gb = (bytes: number) => (bytes / 1e9).toFixed(1);
  const server = $derived(info?.servers.find((s) => s.id === info?.server) ?? null);
  const nameOf = (s: { id: string; name: string }) => s.name || t('ai.server_custom');
  const stateOf = (s: { running: boolean; locked: boolean }) =>
    t(s.locked ? 'ai.server_locked' : s.running ? 'ai.server_running' : 'ai.server_off');
  let port = $state('');
  let key = $state('');

  function check() {
    if (!server) return;
    void assistant.useServer(server.id, Number(port || server.port) || 0, key || null);
    key = '';
  }

  $effect(() => { untrack(() => void assistant.readLocal()); });
</script>

<div class="local">
  <p>{t('ai.local_about')}</p>
  {#if info}
    <p>{t('ai.local_computer', { chip: info.chip, memory: info.memory, disk: info.disk })}</p>
    <label>{t('ai.server')}
      <select value={info.server} disabled={running}
              onchange={(e) => { port = ''; key = ''; void assistant.useServer(e.currentTarget.value); }}>
        {#if info.kind}<option value="studio">{t('ai.server_studio')}</option>{/if}
        {#each info.servers as s (s.id)}<option value={s.id}>{nameOf(s)} · {stateOf(s)}</option>{/each}
      </select>
    </label>
    {#if server}
      {#if server.running && !server.locked && !server.models.length}<p>{t('ai.server_empty')}</p>{/if}
      {#if !server.running}<p>{t('ai.server_start', { name: nameOf(server) })}</p>{/if}
      {#if server.locked}<p>{t('ai.server_needs_key')}</p>{/if}
      {#if server.id === 'lmstudio' || server.id === 'koboldcpp'}<p>{t('ai.server_context')}</p>{/if}
      <label>{t('ai.server_port')}
        <input type="number" min="1" max="65535" placeholder={server.port ? `${server.port}` : ''} bind:value={port}
               onkeydown={(e) => e.key === 'Enter' && check()} />
      </label>
      <label>{t('ai.server_key')}
        <input type="password" autocomplete="off" placeholder={server.has_key ? t('ai.server_key_kept') : ''} bind:value={key}
               onkeydown={(e) => e.key === 'Enter' && check()} />
      </label>
      <div class="row">
        <button class="quiet" onclick={check}>{t('ai.server_check')}</button>
        {#if server.has_key}<button class="link" onclick={() => assistant.useServer(server.id, server.port, '')}>{t('ai.server_forget')}</button>{/if}
        {#if server.url}<button class="link" onclick={() => studio.direct((b) => b.aiOpen('server', server.id))}>{t('ai.server_get', { name: nameOf(server) })}</button>{/if}
      </div>
    {:else}
    {#if !info.kind}
      <p>{t('ai.local_unsupported')}</p>
    {:else}
      <label>{t('ai.local_choose')}
        <select value={model?.id ?? ''} disabled={running} onchange={(e) => (chosen = e.currentTarget.value)}>
          {#each info.models as m (m.id)}
            <option value={m.id} disabled={!m.fits}>
              {m.name} · {gb(m.size)} GB{m.downloaded ? ` · ${t('ai.local_downloaded')}` : ''}{m.recommended ? ` · ${t('ai.local_recommended')}` : ''}{m.fits ? '' : ` · ${t('ai.local_needs', { memory: m.memory })}`}
            </option>
          {/each}
        </select>
      </label>
      {#if model}<p>{t('ai.local_source', { repo: model.repo, licence: model.licence })}</p>{:else}<p>{t('ai.local_too_small')}</p>{/if}
      {#if running}
        <button class="quiet" onclick={() => assistant.cancelLocal()}>{t('common.cancel')}</button>
      {:else}
        <button class="primary" disabled={!model} onclick={() => model && assistant.setUpLocal(model)}>
          {model?.downloaded ? t('ai.local_test') : t('ai.local_setup')}
        </button>
      {/if}
      {#if job}
        <ol>
          {#each STEPS as s, i (s)}
            <li class={job.state === 'done' || i < at ? 'done' : i > at ? 'todo' : job.state === 'running' ? 'now' : 'bad'}>
              {t(`ai.local_step_${s}`)}
              {#if running && i === at}
                <progress max={job.total || 1} value={job.total ? job.done : undefined}></progress>
                {#if job.total}<small>{gb(job.done)} / {gb(job.total)} GB</small>{/if}
              {/if}
            </li>
          {/each}
        </ol>
        {#if job.state === 'done'}<p class="ok" role="status">{t('ai.local_ready', { seconds: job.seconds })}</p>{/if}
        {#if job.state === 'cancelled'}<p role="status">{t('ai.local_cancelled')}</p>{/if}
        {#if job.state === 'failed'}<p class="bad" role="alert">{job.error}</p>{/if}
      {/if}
      {#if !running && info.models.some((m) => m.downloaded)}
        <button class="link" onclick={() => assistant.removeLocal()}>{t('ai.local_remove')}</button>
      {/if}
    {/if}
    {/if}
  {/if}
</div>

<style>
  .local { display: flex; flex-direction: column; gap: 8px; }
  p { margin: 0; font-size: 13px; color: var(--quiet); }
  label { display: flex; flex-direction: column; gap: 4px; font-size: 13px; color: var(--quiet); }
  input { background: var(--surface); color: var(--primary); border: 0; border-radius: 8px; padding: 7px 10px; font: inherit; font-size: 14px; min-width: 0; }
  .row { display: flex; flex-wrap: wrap; gap: 10px; align-items: center; }
  select { background: var(--surface); color: var(--primary); border: 0; border-radius: 8px; padding: 7px 10px; font: inherit; font-size: 14px; min-width: 0; }
  .quiet, .primary { align-self: flex-start; min-height: 32px; padding: 0 14px; border-radius: 16px; font: 600 14px/1 var(--f-display); }
  .quiet { background: var(--surface); }
  .primary { background: var(--accent); color: var(--on-fill); }
  .primary:disabled { background: var(--surface); color: var(--faint); }
  .link { align-self: flex-start; padding: 0; font-size: 13px; text-decoration: underline; color: var(--second); }
  ol { margin: 0; padding: 0 0 0 18px; font-size: 13px; display: flex; flex-direction: column; gap: 4px; }
  li.todo { color: var(--faint); }
  li.done { color: var(--second); }
  li.done::after { content: ' ✓'; }
  li.bad, p.bad { color: var(--warn, var(--accent)); }
  progress { display: block; width: 100%; accent-color: var(--accent); }
  p.ok { color: var(--primary); }
</style>
