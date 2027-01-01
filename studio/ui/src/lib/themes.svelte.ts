// Author: Matt Lalumiere
// The theme screen's state (webapp.Api theme_*, assistant_themes; spec 005): the theme being made, what is hard to
// read in it, the pedal's themes and the live preview. Themes are made here only: the pedal stores and shows them.

import { errorText } from './api';
import { assistant } from './assistant.svelte';
import { t } from './i18n.svelte';
import { studio } from './store.svelte';
import type { AiLooks, PedalTheme, PedalThemes, ThemeGroup, ThemePalettes, ThemePicture, ThemeProblem } from './types';

export const THEME_FIRST = 128;
export const THEME_NAME_MAX = 17;
const RESEND_MS = 400, KEEP_MS = 20000, PICTURE_MS = 700;

class Themes {
  palettes = $state<ThemePalettes | null>(null);
  theme = $state<PedalTheme | null>(null);
  problems = $state<ThemeProblem[]>([]);
  pedal = $state<PedalThemes | null>(null);
  trying = $state(false);
  picture = $state<ThemePicture | null>(null);
  looks = $state<AiLooks | null>(null);
  request = $state('');
  busy = $state(false);
  private kept = '';                        // the theme as last started, opened or saved
  private timer: ReturnType<typeof setTimeout> | undefined;
  private alive: ReturnType<typeof setInterval> | undefined;

  private guard = async (fn: () => Promise<void>) => {
    try { await fn(); } catch (e) { studio.say(errorText(e), 'error'); }
  };

  get dirty() { return !!this.theme && JSON.stringify(this.theme) !== this.kept; }
  /** the plain copy a call takes */
  private copy(): PedalTheme { return $state.snapshot(this.theme) as PedalTheme; }

  async enter() {
    await this.guard(async () => {
      if (!this.palettes) this.palettes = await studio.direct((b) => b.themePalettes());
      if (!this.theme) this.set(this.fromBase(0, t('theme.new_name')));
      await this.check();
      await this.readPedal();
    });
  }

  async leave() {
    if (this.trying) await this.stopTrying();
  }

  async readPedal() {
    await this.guard(async () => { this.pedal = await studio.call((b) => b.themePedal()); });
  }

  private fromBase(base: number, name: string): PedalTheme {
    const b = this.palettes!.themes[base];
    return { name, author: this.theme?.author ?? '', base, roles: [...b.roles], bright: [...b.bright],
             dim: [...b.dim], ink: [...b.ink], edge: [...b.edge] };
  }

  private set(theme: PedalTheme) {
    this.theme = theme;
    this.kept = JSON.stringify(theme);
    this.changed();
  }

  /** the edits are about to be replaced: true to go on */
  private async drop(): Promise<boolean> {
    if (!this.dirty) return true;
    const id = await studio.ask({
      title: t('theme.drop_title'), text: t('theme.drop_body'),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'drop', label: t('theme.drop'), kind: 'danger' }],
    });
    return id === 'drop';
  }

  async startFrom(base: number) {
    if (!this.theme || !(await this.drop())) return;
    this.set(this.fromBase(base, this.theme.name));
  }

  colour(group: ThemeGroup, i: number, value: string) {
    if (!this.theme) return;
    this.theme[group][i] = value;
    this.changed();
  }

  /** both members of a family that share their colours (CAB and IR, the loop blocks) */
  family(menus: number[], group: 'bright' | 'dim', value: string) {
    for (const i of menus) this.colour(group, i, value);
  }

  /** the position hues on or off (black = none), from the Rainbow theme's */
  hues(group: 'ink' | 'edge', on: boolean) {
    if (!this.theme || !this.palettes) return;
    const from = this.palettes.themes.find((x) => x.id === 'rainbow')!;
    this.theme[group] = on ? [...from[group]] : from[group].map(() => '#000000');
    this.changed();
  }

  /** the preview follows and the readability is checked again, once the edits pause */
  changed() {
    clearTimeout(this.timer);
    this.timer = setTimeout(() => {
      void this.check();
      if (this.trying) void this.send();
    }, RESEND_MS);
  }

  private async check() {
    if (!this.theme) return;
    await this.guard(async () => { this.problems = await studio.direct((b) => b.themeProblems(this.copy())); });
  }

  async derive() {
    await this.guard(async () => {
      this.theme = await studio.direct((b) => b.themeDerive(this.copy()));
      this.changed();
    });
  }

  async open() {
    if (!(await this.drop())) return;
    await this.guard(async () => {
      const got = await studio.direct((b) => b.themeOpen());
      if (got) this.set(got);
    });
  }

  async save() {
    await this.guard(async () => {
      const path = await studio.direct((b) => b.themeSave(this.copy()));
      if (!path) return;
      this.kept = JSON.stringify(this.theme);
      studio.say(t('theme.saved', { path }));
    });
  }

  private async send() {
    try {
      await studio.call((b) => b.themePreview(this.copy()));
    } catch (e) {
      studio.say(errorText(e), 'error');
      await this.stopTrying();
    }
  }

  async tryOnPedal() {
    this.trying = true;
    await this.send();
    if (!this.trying) return;
    clearInterval(this.alive);
    this.alive = setInterval(() => void this.send(), KEEP_MS);
    const look = async () => {
      if (!this.trying) return;
      this.picture = await studio.call((b) => b.themePicture()).catch(() => this.picture);
      setTimeout(look, PICTURE_MS);
    };
    void look();
  }

  async stopTrying() {
    this.trying = false;
    this.picture = null;
    clearInterval(this.alive);
    await this.guard(() => studio.call((b) => b.themePreviewEnd()));
  }

  async install(place: number) {
    if (!this.theme) return;
    const name = this.theme.name.trim();
    const held = this.pedal?.themes.find((x) => x.place === place);
    const id = await studio.ask({
      title: t(held ? 'theme.replace_title' : 'theme.install_title', { name, n: place + 1, old: held?.name ?? '' }),
      text: t(held ? 'theme.replace_body' : 'theme.install_body'),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'put', label: t('theme.put'), kind: 'primary' }],
    });
    if (id !== 'put') return;
    this.busy = true;
    await this.guard(async () => {
      this.pedal = await studio.call((b) => b.themeInstall(this.copy(), place));
      studio.say(t('theme.installed', { name }));
    });
    this.busy = false;
  }

  async remove(place: number, name: string) {
    const id = await studio.ask({
      title: t('theme.remove_title', { name }), text: t('mem.delete_body'),
      actions: [{ id: 'cancel', label: t('common.cancel') }, { id: 'delete', label: t('mem.delete'), kind: 'danger' }],
    });
    if (id !== 'delete') return;
    await this.guard(async () => {
      this.pedal = await studio.call((b) => b.themeRemove(place));
      studio.say(t('mem.deleted', { name }));
    });
  }

  async use(value: number) {
    await this.guard(async () => {
      if (this.trying) await this.stopTrying();
      this.pedal = await studio.call((b) => b.themeUse(value));
    });
  }

  async edit(place: number) {
    if (!(await this.drop())) return;
    await this.guard(async () => { this.set(await studio.call((b) => b.themeRead(place))); });
  }

  /** three themes from a description, by whatever the assistant runs on */
  async describe() {
    const got = await assistant.run('themes', this.request);
    if (got) this.looks = got as AiLooks;
  }

  /** a proposal into the editor, where it can be changed, tried and put on the pedal */
  async take(theme: PedalTheme) {
    if (!(await this.drop())) return;
    this.set($state.snapshot(theme) as PedalTheme);
    this.kept = '';                                     // not saved anywhere yet
  }
}

export const themes = new Themes();
