/**
 * The Studio's theme: the pedal's seven (src/ui/theme.c, GLOBAL › DISPLAY › THEME). The roles are CSS variables per
 * theme in app.css (html[data-theme]); the blocks' colours, which the pages draw from code, come from here. Kept in
 * the Studio's own preferences, not the pedal's: the pedal's screen and the computer's may well differ.
 */
export const THEMES = ['dark', 'midnight', 'carbon', 'light', 'dark-rainbow', 'rainbow', 'warm'] as const;
export type Theme = (typeof THEMES)[number];

// ?theme= (design reviews, screenshots)
const q = new URLSearchParams(location.search).get('theme');
const asked = THEMES.includes(q as Theme) ? (q as Theme) : null;

class Look {
  theme = $state<Theme>('dark');
  /** where the choice is stored (set by the store once a backend is there) */
  save: (theme: Theme) => void = () => {};

  /** the stored choice, from the preferences */
  load(prefs: Record<string, unknown>) {
    if (asked) return;                                   // the URL's wins (screenshots)
    const th = prefs.theme;
    this.apply(THEMES.includes(th as Theme) ? (th as Theme) : 'dark');
  }
  set(theme: Theme) {
    this.apply(theme);
    this.save(theme);
  }
  private apply(theme: Theme) {
    this.theme = theme;
    document.documentElement.dataset.theme = theme;
  }
  get light() { return this.theme === 'light'; }
}
export const look = new Look();
if (asked) { look.theme = asked; document.documentElement.dataset.theme = asked; }
