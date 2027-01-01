// The app's theme: Studio's seven (lib/theme.svelte.ts and app.css), kept where Configuration keeps its preferences
// (studio-api.ts), so the two stay the same. The shell is told whether it is a light one, for the status bar.

import { look, type Theme } from '../lib/theme.svelte';
import { host } from './host';

export const PREFS = 'studio.prefs';

export const prefs = () => JSON.parse(localStorage.getItem(PREFS) ?? '{}') as Record<string, unknown>;

const tell = () => void host?.postMessage({ name: 'appearance', args: [look.light] });

export function loadTheme() {
  look.load(prefs());
  tell();
}

export function setTheme(theme: Theme) {
  look.set(theme);
  localStorage.setItem(PREFS, JSON.stringify({ ...prefs(), theme }));
  tell();
}
