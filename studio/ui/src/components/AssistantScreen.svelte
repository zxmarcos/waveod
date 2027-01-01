<!-- Author: Matt Lalumiere -->
<!--
  THESIS: say what you want to hear, get four to try with your own hands on the pedal.
  FORM: the account at the left; the request on top, then four cards side by side; the sound being tried in a bar
  with save and undo. Nothing is stored until "save".
-->
<script lang="ts">
  import { inMobileApp } from '../lib/api';
  import { untrack } from 'svelte';
  import AssistantService from './AssistantService.svelte';
  import LocalModel from './LocalModel.svelte';
  import AssistantProgress from './AssistantProgress.svelte';
  import { assistant, PROVIDER_NAMES } from '../lib/assistant.svelte';
  import { t } from '../lib/i18n.svelte';
  import { meters } from '../lib/meters.svelte';
  import { presetLabel, studio } from '../lib/store.svelte';
  import type { AiHow, AiProvider, AiWay } from '../lib/types';

  $effect(() => { untrack(() => void assistant.enter()); });

  const account = $derived(assistant.account);
  const current = $derived(studio.rig ? presetLabel(studio.rig.index) : '');
  const load = $derived(meters.live ? Math.round(meters.dsp) : 0);
  const chain = $derived((studio.rig?.order ?? [])
    .map((s) => studio.rig?.blocks.find((b) => b.slot === s)?.name).filter(Boolean).join(', '));
  const WAYS: AiWay[] = inMobileApp ? ['online', 'app'] : ['local', 'online', 'app'];
  const nameOf = (p: AiProvider) => PROVIDER_NAMES[p] || t('ai.local_name');
  const modelName = (id: string) => assistant.models.find((m) => m.id === id)?.name ?? id.replace(/^[a-z]+:/, '');
  const made = $derived(assistant.madeBy);
  const madeLine = $derived(!made ? '' : made.where === 'app' ? t('ai.made_app')
    : made.where === 'local' ? t('ai.made_local', { model: modelName(made.model) })
    : t('ai.made_online', { name: nameOf(made.provider), model: modelName(made.model) }));
  const runs = $derived(!assistant.model || !assistant.account?.signed_in ? t('ai.runs_none')
    : assistant.way === 'local' ? t('ai.runs_local', { model: modelName(assistant.model) })
    : t('ai.runs_online', { name: nameOf(assistant.provider), model: modelName(assistant.model) }));
  let key = $state('');
  const BANKS = Array.from({ length: 60 }, (_, i) => i);
  const places = $derived((assistant.result?.options ?? []).map((_, i) => assistant.target(i)));

  /** the request as the person's own app should get it: Studio cannot send it there, so it is copied */
  async function copy() {
    try {
      await navigator.clipboard.writeText(t('ai.app_prompt', { request: assistant.request.trim() }));
      studio.say(t('ai.app_copied'));
    } catch {
      assistant.problem = t('ai.app_copy_failed');
    }
  }

  function keep() {
    void assistant.setKey(key);
    key = '';
  }
</script>

<div class="screen">
  <aside>
    <h2>{t('ai.where')}</h2>
    <div class="ways" role="radiogroup" aria-label={t('ai.where')}>
      {#each WAYS as w (w)}
        <button role="radio" aria-checked={assistant.way === w} onclick={() => assistant.setWay(w)}>
          <b>{t(`ai.way_${w}`)}</b><span>{t(`ai.way_${w}_about`)}</span>
        </button>
      {/each}
    </div>
    <hr />
    {#if assistant.way === 'app'}
      <AssistantService />
    {:else}
    {#if assistant.way === 'online'}
    <label>{t('ai.provider')}
      <select value={assistant.provider} onchange={(e) => assistant.choose(e.currentTarget.value as AiProvider)}>
        {#each (assistant.status?.providers ?? []).filter((p) => p.id !== 'local') as p (p.id)}
          <option value={p.id}>{PROVIDER_NAMES[p.id]}{p.signed_in ? ' ✓' : ''}</option>
        {/each}
      </select>
    </label>
    {/if}
    {#if assistant.provider === 'claude'}<p>{t('ai.no_claude_login')}</p>{/if}
    {#if assistant.provider === 'chatgpt'}
      <h3>{t('ai.use_plan')}</h3>
      <p>{t('ai.use_plan_note')}</p>
    {/if}
    {#if assistant.provider === 'local'}
      <LocalModel />
    {:else if inMobileApp}
      <!-- keys and sign-ins are never sent to or set from a phone or tablet -->
      <p>{account?.signed_in && account.key ? t('ai.kept', { key: account.key }) : t('phone.ai_on_computer')}</p>
    {:else if account?.signed_in}
      {#if account.key}<p>{t('ai.kept', { key: account.key })}</p>{/if}
      <button class="quiet" onclick={() => assistant.disconnect()}>{t('ai.disconnect')}</button>
    {:else if account}
      {#if account.sign_in}
        {#if assistant.signing}
          <p>{t('ai.waiting')}</p>
          <button class="quiet" onclick={() => studio.direct((b) => b.aiCancelSignIn())}>{t('common.cancel')}</button>
        {:else}
          <button class="primary" onclick={() => assistant.signIn()}>
            {assistant.provider === 'chatgpt' ? t('ai.continue_chatgpt') : t('ai.openrouter_signin')}
          </button>
        {/if}
      {/if}
      {#if assistant.provider !== 'chatgpt'}
        <label>{t('ai.key')}
          <input type="password" autocomplete="off" spellcheck="false" bind:value={key}
                 onkeydown={(e) => e.key === 'Enter' && key && keep()} />
        </label>
        <div class="row">
          <button class="quiet" disabled={!key} onclick={keep}>{t('ai.save_key')}</button>
          <button class="link" onclick={() => studio.direct((b) => b.aiOpen('keys', assistant.provider))}>{t('ai.get_key')}</button>
        </div>
      {/if}
    {/if}
    {#if assistant.models.length}
      <label>{t('ai.model')}
        <select bind:value={assistant.model}>
          {#each assistant.models as m (m.id)}<option value={m.id}>{m.name}</option>{/each}
        </select>
      </label>
    {/if}
    {#if assistant.provider === 'chatgpt' && account?.signed_in}
      <p class="using">{t('ai.using_plan')} ·
        <button class="link" onclick={() => studio.direct((b) => b.aiOpen('usage', 'chatgpt'))}>{t('ai.manage_usage')}</button></p>
    {/if}
    {/if}
  </aside>

  <div class="main">
    <header>
      <h1>{t('tab.assistant')}</h1>
      <span class="sub">{t('ai.sub')}</span>
    </header>
    {#if assistant.way === 'app'}
      <p class="runs">{t('ai.runs_app')}</p>
      {#if !assistant.status?.app}<p class="runs">{t('ai.app_enable_first')}</p>{/if}
      <div class="ask">
        <textarea rows="2" maxlength="2000" placeholder={t('ai.ask')} aria-label={t('ai.ask')}
                  bind:value={assistant.request}></textarea>
        <button class="primary" disabled={!assistant.request.trim()} onclick={copy}>{t('ai.app_copy')}</button>
      </div>
      <p>{t('ai.app_paste')}</p>
    {:else}
      <p class="runs">{runs}</p>
      <div class="ask">
        <textarea rows="2" maxlength="2000" placeholder={t('ai.ask')} aria-label={t('ai.ask')}
                  bind:value={assistant.request}></textarea>
        <button class="primary" disabled={assistant.busy || !assistant.model || !assistant.request.trim()}
                onclick={() => assistant.make()}>{t('ai.make')}</button>
      </div>
    {/if}
    <AssistantProgress kind="patches" />
    {#if assistant.trying}
      <div class="trying" role="status">
        <span>{t('ai.trying', { name: assistant.trying.name, label: presetLabel(assistant.trying.index) })}
          {#if assistant.trying.skipped.length}<small>{t('ai.skipped', { list: assistant.trying.skipped.join(', ') })}</small>{/if}
          {#if load >= 90}<small class="heavy">{t('ai.heavy', { pct: load })}</small>{/if}</span>
        <button class="quiet" onclick={() => assistant.undo()}>{t('ai.undo')}</button>
        <button class="primary" onclick={() => assistant.save()}>{t(assistant.occupant(assistant.trying.index) === null ? 'ai.save' : 'ai.overwrite', { label: presetLabel(assistant.trying.index) })}</button>
      </div>
    {/if}
    {#if assistant.result}
      {#if madeLine}<h3>{madeLine}</h3>{/if}
      {#if assistant.result.note}<p class="note">{assistant.result.note}</p>{/if}
      {#if assistant.result.options.length > 1}
        {const full = $derived(places.some((p) => p < 0))}
        {const same = $derived(!full && new Set(places).size < places.length)}
        <div class="row all">
          <button class="primary" disabled={!studio.online || full || same || assistant.adding || !!assistant.added}
                  onclick={() => assistant.addAll()}>{t('ai.add_all')}</button>
          {#if assistant.added}<p role="status">{t('ai.add_all_done', { list: assistant.added })}</p>
          {:else if !studio.online}<p>{t('ai.need_pedal')}</p>
          {:else if full}<p>{t('ai.add_all_room')}</p>
          {:else if same}<p>{t('ai.add_all_same')}</p>{/if}
        </div>
      {/if}
      <div class="cards">
        {#each assistant.result.options as o, i (i)}
          <section>
            <h2>{o.name} {#if o.tempo}<span>{o.tempo} BPM</span>{/if}</h2>
            <p>{o.why}</p>
            <ol>
              {#each o.blocks as b, k (k)}
                <li><b>{b.tag} {b.model}</b>{#if !b.on}&nbsp;({t('ai.off')}){/if}
                  <span>{b.params.map((p) => `${p.name} ${p.text}`).join(' · ')}</span></li>
              {/each}
            </ol>
            {#if (assistant.how[i] === 'replace' || assistant.how[i] === 'add') && chain && !assistant.trying}<p>{t('ai.now_there', { label: current, list: chain })}</p>{/if}
            <div class="row target">
              <select value={assistant.how[i]} aria-label={t('ai.target')}
                      onchange={(e) => assistant.choose_how(i, e.currentTarget.value as AiHow)}>
                <option value="new" disabled={assistant.placeFor(i) < 0}>{t('ai.new', { label: assistant.placeFor(i) < 0 ? '?' : presetLabel(assistant.placeFor(i)) })}</option>
                <option value="pick">{t('ai.pick')}</option>
                <option value="replace">{t('ai.replace', { label: current })}</option>
                <option value="add">{t('ai.add', { label: current })}</option>
              </select>
              {#if assistant.how[i] === 'pick'}
                {const at = $derived(assistant.picked[i])}
                {const bank = $derived(Math.floor(at / 4))}
                <label class="bank">{t('ai.bank')}
                  <select value={bank} onchange={(e) => assistant.pick(i, Number(e.currentTarget.value) * 4 + (at % 4))}>
                    {#each BANKS as b (b)}<option value={b}>{String(b + 1).padStart(2, '0')}</option>{/each}
                  </select>
                </label>
                <label class="place">{t('ai.place')}
                  <select value={at} onchange={(e) => assistant.pick(i, Number(e.currentTarget.value))}>
                    {#each [0, 1, 2, 3] as k (k)}
                      <option value={bank * 4 + k}>{'ABCD'[k]} · {assistant.occupant(bank * 4 + k) ?? t('ai.empty_place')}</option>
                    {/each}
                  </select>
                </label>
                {#if assistant.occupant(at) !== null}<p class="over">{t('ai.will_overwrite', { label: presetLabel(at), name: assistant.occupant(at) ?? '' })}</p>{/if}
              {/if}
              <button class="quiet" disabled={!studio.online || assistant.adding || (assistant.how[i] === 'new' && assistant.placeFor(i) < 0)}
                      title={studio.online ? '' : t('ai.need_pedal')}
                      onclick={() => assistant.tryOption(o, i)}>{t('ai.try')}</button>
            </div>
          </section>
        {/each}
      </div>
    {/if}
  </div>
</div>

<style>
  .screen { flex: 1; min-width: 0; display: flex; min-height: 0; }
  aside {
    flex: none; width: 280px; display: flex; flex-direction: column; gap: 10px; padding: 12px 16px; overflow-y: auto;
    background: var(--sunk);
  }
  .main { flex: 1; min-width: 0; overflow-y: auto; padding: 8px 20px 20px; display: flex; flex-direction: column; gap: 12px; }
  header { display: flex; align-items: baseline; gap: 14px; }
  h1 { margin: 0; font: 600 26px/30px var(--f-display); }
  h2 { display: flex; justify-content: space-between; margin: 0; font: 600 18px/22px var(--f-display); }
  h2 span { font-size: 14px; color: var(--quiet); }
  h3 { margin: 0; font: 600 15px var(--f-display); }
  .sub { font-size: 14px; color: var(--quiet); }
  .runs { color: var(--second); }
  .ways { display: flex; flex-direction: column; gap: 6px; }
  .ways button { display: flex; flex-direction: column; gap: 2px; padding: 8px 10px; border-radius: 10px; background: var(--surface); text-align: left; }
  .ways button[aria-checked='true'] { outline: 2px solid var(--accent); outline-offset: -2px; }
  .ways b { font: 600 14px var(--f-display); }
  .ways span { font-size: 12px; color: var(--quiet); }
  p { margin: 0; font-size: 13px; color: var(--quiet); }
  .note { font-size: 14px; color: var(--second); }
  label { display: flex; flex-direction: column; gap: 4px; font-size: 13px; color: var(--quiet); }
  select, input[type='password'], textarea {
    background: var(--surface); color: var(--primary); border: 0; border-radius: 8px; padding: 7px 10px; font: inherit;
    font-size: 14px; min-width: 0;
  }
  textarea { flex: 1; resize: vertical; }
  hr { width: 100%; border: 0; border-top: 1px solid var(--surface); }
  .ask, .row { display: flex; gap: 8px; align-items: center; }
  .row select { flex: 1; }
  .row.target { flex-wrap: wrap; }
  .row.target select { flex-basis: 100%; }
  .row.target label.bank { flex: none; }
  .row.target label.place { flex: 1; min-width: 0; }
  .row.target label select { width: 100%; }
  .row.target .over { flex-basis: 100%; color: var(--second); }
  button.quiet, button.primary {
    align-self: flex-start; min-height: 32px; padding: 0 14px; border-radius: 16px; font: 600 14px/1 var(--f-display);
    white-space: nowrap; background: var(--surface);
  }
  .row button, .ask button, .trying button { align-self: center; }
  button.primary { background: var(--accent); color: var(--on-fill); }
  button:disabled { background: var(--surface); color: var(--faint); cursor: default; }
  button.link { padding: 0; font-size: 13px; text-decoration: underline; color: var(--second); }
  .trying { display: flex; align-items: center; gap: 10px; padding: 8px 14px; border-radius: 12px; background: var(--ok-bg); }
  .trying span { flex: 1; display: flex; flex-direction: column; }
  .trying .heavy { color: var(--warn, var(--accent)); }
  .cards { display: grid; gap: 14px; grid-template-columns: repeat(auto-fit, minmax(240px, 1fr)); align-items: start; }
  section { display: flex; flex-direction: column; gap: 10px; padding: 14px 16px; border-radius: 14px; background: var(--sunk); }
  ol { margin: 0; padding: 0 0 0 18px; display: flex; flex-direction: column; gap: 6px; font-size: 14px; }
  li span { display: block; font-size: 12px; color: var(--second); }
</style>
