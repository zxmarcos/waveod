<!-- Author: Matt Lalumiere -->
<!--
  A request to the assistant while it runs: its steps, how long it has been, a cancel. What goes wrong stays here, at
  the step it happened, until it is dismissed.
-->
<script lang="ts">
  import { assistant } from '../lib/assistant.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { AiJob } from '../lib/types';

  let { kind }: { kind: 'patches' | 'themes' } = $props();

  const job = $derived(assistant.job?.kind === kind ? assistant.job : null);
  const STEPS = { local: ['start', 'read', 'write', 'check'], online: ['send', 'wait', 'check'] } as const;
  const steps = $derived(STEPS[job?.where ?? 'online']);
  const AT: Record<AiJob['where'], Record<AiJob['stage'], number>> = {
    local: { connecting: 0, loading: 0, waiting: 1, reading: 1, writing: 2, checking: 3 },
    online: { connecting: 0, loading: 0, waiting: 1, reading: 1, writing: 1, checking: 2 },
  };
  const at = $derived(job ? AT[job.where][job.stage] : -1);
  const clock = $derived(job ? `${Math.floor(job.seconds / 60)}:${String(job.seconds % 60).padStart(2, '0')}` : '');
</script>

{#if job && job.state !== 'done' || assistant.problem}
  <div class={['progress', { failed: !!assistant.problem || job?.state === 'failed' }]}>
    {#if job && job.state !== 'done'}
      <ol>
        {#each steps as s, i (s)}
          <li class={i < at ? 'done' : i > at ? 'todo' : job.state === 'running' ? 'now' : 'stopped'}
              aria-current={i === at ? 'step' : undefined}>{t(`ai.step_${s}`)}</li>
        {/each}
      </ol>
      {#if job.state === 'running'}
        <progress></progress>
        <div class="row">
          <span role="status">{clock}{#if job.where === 'local' && job.chars}&nbsp;· {t('ai.written', { n: job.chars })}{/if}{#if job.attempt > 1}&nbsp;· {t('ai.again')}{/if}</span>
          <button onclick={() => assistant.cancel()}>{t('common.cancel')}</button>
        </div>
      {/if}
      {#if job.state === 'cancelled'}
        <p role="status">{t('ai.cancelled')}{#if job.where === 'online'}&nbsp;{t('ai.cancelled_online')}{/if}</p>
      {/if}
      {#if job.state === 'failed'}<p class="error" role="alert">{job.error}</p>{/if}
    {/if}
    {#if assistant.problem}<p class="error" role="alert">{assistant.problem}</p>{/if}
    {#if job?.state !== 'running'}<button onclick={() => assistant.dismiss()}>{t('ai.dismiss')}</button>{/if}
  </div>
{/if}

<style>
  .progress { display: flex; flex-direction: column; gap: 8px; padding: 10px 14px; border-radius: 12px; background: var(--sunk); }
  .progress.failed { outline: 1px solid var(--warn, var(--accent)); }
  ol { display: flex; flex-wrap: wrap; gap: 4px 18px; margin: 0; padding: 0 0 0 18px; font-size: 13px; }
  li.todo { color: var(--faint); }
  li.done { color: var(--second); }
  li.now { color: var(--primary); font-weight: 600; }
  li.stopped { color: var(--warn, var(--accent)); font-weight: 600; }
  progress { width: 100%; accent-color: var(--accent); }
  .row { display: flex; justify-content: space-between; align-items: center; gap: 10px; font-size: 13px; color: var(--quiet); }
  p { margin: 0; font-size: 13px; color: var(--quiet); }
  .error { color: var(--primary); overflow-wrap: anywhere; user-select: text; }
  button { align-self: flex-start; min-height: 28px; padding: 0 12px; border-radius: 14px; font: 600 13px/1 var(--f-display); background: var(--surface); }
</style>
