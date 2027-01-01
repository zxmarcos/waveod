// The pedal's 16 effect menus as its screens show them: name, tag, colours (src/ui/theme.c) and line icon
// (tools/mkicons.py: the design's SVG paths, 24 x 24, round caps).

import { t, type MsgKey } from './i18n.svelte';
import { look } from './theme.svelte';

export const ICONS = {
  DYN: 'M12 3v6M9 6l3 3 3-3M12 21v-6M9 18l3-3 3 3M4 12h16',
  WAH: 'M5 20l3-15h8l3 15zM9.5 10h5',
  DRV: 'M3 12h2l3-6h3v12h3l3-6h4',
  AMP: 'M3 6h18v12H3zM3 10h18M7 14v.5M11 14v.5M15 14v.5',
  CAB: 'M4 4h16v16H4zM8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0',
  EQ: 'M6 4v16M12 4v16M18 4v16M4 9h4M10 15h4M16 7h4',
  FLT: 'M3 8h7c3 0 4 2 5 5s2 5 6 5',
  MOD: 'M2 12c2-5 4-5 6 0s4 5 6 0 4-5 6 0',
  DLY: 'M3 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0M14 9a3 3 0 0 1 0 6M18 10a2 2 0 0 1 0 4',
  RVB: 'M4 20A16 16 0 0 1 20 4M4 20a10 10 0 0 1 10-10M4 20a4 4 0 0 1 4-4',
  VOL: 'M4 9h4l5-4v14l-5-4H4zM17 9c1.5 1.5 1.5 4.5 0 6',
  SR: 'M4 8h14l-3-3M20 16H6l3 3',
  // the pedal draws FX Loop, Send and Return with SR; side by side in the browser they need a glyph each
  SND: 'M3 12h14M13 8l4 4-4 4M21 6v12',
  RTN: 'M21 12H7M11 8l-4 4 4 4M3 6v12',
  PLUS: 'M12 7v10M7 12h10',
  power: 'M12 4v8M7.5 7.5a6 6 0 1 0 9 0',
  trash: 'M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v6M14 11v6',
  prev: 'M15 5l-7 7 7 7',
  next: 'M9 5l7 7-7 7',
  down: 'M6 9l6 6 6-6',
  search: 'M10.5 4a6.5 6.5 0 1 0 0 13a6.5 6.5 0 1 0 0-13M15.5 15.5L20 20',
  save: 'M5 4h11l3 3v13H5zM8 4v5h7V4M8 20v-6h8v6',
  close: 'M6 6l12 12M18 6L6 18',
  scene: 'M12 4l9 5-9 5-9-5zM3 14.5l9 5 9-5',
  grid: 'M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM13 13h7v7h-7z',
  presets: 'M12 4l9 5-9 5-9-5zM3 14.5l9 5 9-5',
  chip: 'M7 7h10v10H7zM9 3v4M15 3v4M9 17v4M15 17v4M3 9h4M3 15h4M17 9h4M17 15h4',
  nam: 'M3 12h3l2-6 3 12 3-9 2 3h5',
  drum: 'M4 9c0-2 3.6-3.5 8-3.5s8 1.5 8 3.5-3.6 3.5-8 3.5S4 11 4 9zM4 9v6c0 2 3.6 3.5 8 3.5s8-1.5 8-3.5V9',
  pedal: 'M6 3h12v18H6zM9 16a3 3 0 1 0 6 0a3 3 0 1 0-6 0M9 7h6',
  play: 'M8 5.5v13l10.5-6.5z',
  stop: 'M7 7h10v10H7z',
  file: 'M6 3h8l4 4v14H6zM14 3v4h4M9 13h6M9 17h4',
  pencil: 'M4 20l1-4L16 5l3 3L8 19zM14 7l3 3',
  loop: 'M4 12a6 6 0 0 1 6-6h8l-3-3M20 12a6 6 0 0 1-6 6H6l3 3',
  once: 'M4 12h13M13 8l4 4-4 4M20 6v12',
  link: 'M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1 1M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1-1',
  plus: 'M12 5v14M5 12h14',
  // the block clipboard: two sheets (copy), a clipboard (paste)
  copy: 'M9 9h11v11H9zM15 9V4H4v11h5',
  compare: 'M4 4h6v16H4zM14 4h6v16h-6M14 9h6M14 14h6',
  // the levels: bars up and down from a line
  levels: 'M3 12h18M6 12v6M10.5 12V5M15 12V8M19.5 12v7',
  paste: 'M9 3h6v3H9zM7 4.5H5V21h14V4.5h-2M9 12h6M9 16h4',
  globe: 'M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18M3 12h18M12 3c2.5 2.5 3.5 5.5 3.5 9s-1 6.5-3.5 9c-2.5-2.5-3.5-5.5-3.5-9s1-6.5 3.5-9',
  io: 'M3 12h5M16 12h5M18.5 9.5L21 12l-2.5 2.5M8 7h8v10H8z',
  tuner: 'M4 17a8 8 0 0 1 16 0M12 17l4-6M12 6v1.5M6.3 9.3l1 1M17.7 9.3l-1 1',
  usb: 'M12 3v14M9.5 5.5L12 3l2.5 2.5M8 9v2.5l4 3M16 8v3.5l-4 3M10 17h4v4h-4z',
  fs: 'M4 19h16M6 19v-3h12v3M12 16v-5M9 7.5a3 3 0 1 0 6 0a3 3 0 1 0-6 0',
  midi: 'M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18M7.5 12.5v.01M16.5 12.5v.01M9 8.5v.01M15 8.5v.01M12 7v.01M10 17h4',
  screen: 'M4 5h16v11H4zM9 20h6M12 16v4',
  sliders: 'M4 7h9M17 7h3M4 17h3M11 17h9M13 4v6M7 14v6',
  mic: 'M9 3h6v9a3 3 0 0 1-6 0zM5 11a7 7 0 0 0 14 0M12 18v3M9 21h6',
  // favorites (the pedal's star, tools/mkicons.py)
  star: 'M12 3l2.7 5.6 6.1.8-4.5 4.2 1.1 6.1L12 16.8l-5.4 2.9 1.1-6.1-4.5-4.2 6.1-.8z',
  more: 'M5 12a1.2 1.2 0 1 0 2.4 0a1.2 1.2 0 1 0-2.4 0M10.8 12a1.2 1.2 0 1 0 2.4 0a1.2 1.2 0 1 0-2.4 0M16.6 12a1.2 1.2 0 1 0 2.4 0a1.2 1.2 0 1 0-2.4 0',
  info: 'M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18M12 11v6M12 8h.01',
  upload: 'M12 15V4M8 8l4-4 4 4M4 15v5h16v-5',
  download: 'M12 4v11M8 11l4 4 4-4M4 15v5h16v-5',
  sun: 'M12 8.5a3.5 3.5 0 1 0 0 7a3.5 3.5 0 1 0 0-7M12 3v2M12 19v2M3 12h2M19 12h2M5.6 5.6l1.4 1.4M17 17l1.4 1.4M5.6 18.4L7 17M17 7l1.4-1.4',
  moon: 'M19.5 14.5A8 8 0 0 1 9.5 4.5a8 8 0 1 0 10 10z',
} as const;

export type IconName = keyof typeof ICONS;

export interface MenuInfo {
  menu: number;
  tag: string;
  name: string;
  color: string;      // bright: borders, icons, arcs
  dark: string;       // the block's fill when it is selected
  icon: IconName;
}

/** tag, name, then bright / fill on the dark themes and on Light (src/ui/theme.c menu_bright / menu_dark,
    light_bright / light_dim), the icon */
const RAW: [string, MsgKey, string, string, string, string, IconName][] = [
  ['DYN', 'menu.dyn', '#17D0D8', '#002528', '#057176', '#C4F0F2', 'DYN'],
  ['FX', 'menu.fx', '#E698DF', '#2B1729', '#8E4089', '#F8DCF5', 'FLT'],
  ['WAH', 'menu.wah', '#FE93A4', '#31151A', '#A23950', '#FEDDE0', 'WAH'],
  ['DRV', 'menu.drv', '#FF958D', '#321614', '#A43B38', '#FEDDDA', 'DRV'],
  ['AMP', 'menu.amp', '#F4A25C', '#2F1A07', '#925004', '#FEE0C9', 'AMP'],
  ['CAB', 'menu.cab', '#D1B64A', '#261F03', '#756208', '#EFE7C5', 'CAB'],
  ['IR', 'menu.ir', '#D1B64A', '#261F03', '#756208', '#EFE7C5', 'CAB'],
  ['EQ', 'menu.eq', '#80CD82', '#102511', '#1F7729', '#D5EFD4', 'EQ'],
  ['MOD', 'menu.mod', '#C4A4FE', '#231A31', '#704CA6', '#EAE1FE', 'MOD'],
  ['DLY', 'menu.dly', '#73BDFF', '#0D2034', '#0967A7', '#D3E9FE', 'DLY'],
  ['RVB', 'menu.rvb', '#36D2BA', '#002620', '#0C7365', '#C7F1E7', 'RVB'],
  ['CLN', 'menu.cln', '#FD9976', '#31170E', '#A24019', '#FDDFD4', 'AMP'],
  ['LOOP', 'menu.loop', '#9FB0FF', '#191D34', '#4C59B2', '#DFE5FD', 'SR'],
  ['SND', 'menu.snd', '#9FB0FF', '#191D34', '#4C59B2', '#DFE5FD', 'SND'],
  ['RTN', 'menu.rtn', '#9FB0FF', '#191D34', '#4C59B2', '#DFE5FD', 'RTN'],
  ['VOL', 'menu.vol', '#B5C159', '#1F2206', '#626A03', '#E5EAC9', 'VOL'],
];

/** what Dark Rainbow (fills of its own), Rainbow (colours and fills) and Warm (Rainbow's fills) change, in the order
    above (src/ui/theme.c slate_dim, rainbow_bright, rainbow_dim) */
const SLATE_DARK = [
  '#003336', '#3A2138', '#421F25', '#431F1D', '#3F240C', '#342B04', '#342B04', '#183219', '#302543', '#122D45', '#00342C', '#422115', '#232947', '#232947', '#232947', '#2B2E0A',
];
const RAINBOW_COLOR = [
  '#00D9E2', '#F29AEA', '#FF94A8', '#FF968E', '#FFA554', '#DBBC3C', '#DBBC3C', '#7ED681', '#CCA7FF', '#68C5FF', '#04DBC1', '#FF9B74', '#A1B5FF', '#A1B5FF', '#A1B5FF', '#BBC84F',
];
const RAINBOW_DARK = [
  '#003C41', '#471E44', '#521A26', '#531B19', '#4E2300', '#3E2F00', '#3E2F00', '#0C3B11', '#372454', '#003258', '#003D32', '#521D09', '#242B5B', '#242B5B', '#242B5B', '#303400',
];

/** name: in the language now; colours: in the theme now (getters, so a page reading them follows both) */
export const MENUS: MenuInfo[] = RAW.map(([tag, key, color, dark, lcolor, ldark, icon], menu) =>
  ({ menu, tag, get name() { return t(key); }, get color() {
       return look.light ? lcolor : look.theme === 'rainbow' ? RAINBOW_COLOR[menu] : color;
     },
     get dark() {
       return look.light ? ldark : look.theme === 'rainbow' || look.theme === 'warm' ? RAINBOW_DARK[menu]
         : look.theme === 'dark-rainbow' ? SLATE_DARK[menu] : dark;
     }, icon }));
/** the menus the browser offers: all of them, FX Loop, Send and Return included (ui_menus, since waveod runs them) */
export const BROWSABLE = MENUS;

/** groups the pedal sends as fixed Portuguese words, whatever the language: show the menu's name instead */
export const UNTRANSLATED_TYPES = ['Gabinetes', 'Capturas', 'Usuário'];

export function menuInfo(menu: number): MenuInfo {
  return MENUS[menu] ?? { menu, tag: '?', name: '?', color: 'var(--quiet)', dark: 'var(--surface)', icon: 'PLUS' };
}
