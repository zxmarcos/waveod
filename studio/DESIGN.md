---
name: waveod Studio
description: The PC editor of the waveod firmware, in the pedal's own visual identity
colors:
  bg: "#0A0A09"
  sunk: "#141415"
  surface: "#1C1C1E"
  deep: "#232325"
  raised: "#2C2C2E"
  picked: "#3A3A3C"
  edge: "#48484A"
  faint: "#636366"
  quiet: "#7C7C82"
  mid: "#8E8E93"
  second: "#A1A1A6"
  primary: "#F5F5F7"
  accent: "#F2AF48"
  accent-bg: "#33270F"
  accent-low: "#5C4520"
  on-fill: "#1A1204"
  ok: "#75DF8F"
  error: "#FB5855"
  problem: "#D9B77A"
  problem-bg: "#2B210E"
  menu-dyn: "#17D0D8"
  menu-fx: "#E698DF"
  menu-wah: "#FE93A4"
  menu-drv: "#FF958D"
  menu-amp: "#F4A25C"
  menu-cab: "#D1B64A"
  menu-eq: "#80CD82"
  menu-mod: "#C4A4FE"
  menu-dly: "#73BDFF"
  menu-rvb: "#36D2BA"
  menu-clone: "#FD9976"
  menu-loop: "#9FB0FF"
  menu-vol: "#B5C159"
typography:
  title:
    fontFamily: "Barlow Semi Condensed, sans-serif"
    fontSize: "26px"
    fontWeight: 600
    lineHeight: "30px"
  panel-title:
    fontFamily: "Barlow Semi Condensed, sans-serif"
    fontSize: "22px"
    fontWeight: 600
    lineHeight: "28px"
  body:
    fontFamily: "Barlow Semi Condensed, sans-serif"
    fontSize: "15px"
    fontWeight: 500
    lineHeight: 1.45
  label:
    fontFamily: "Barlow Semi Condensed, sans-serif"
    fontSize: "13px"
    fontWeight: 500
  value:
    fontFamily: "Barlow Semi Condensed, sans-serif"
    fontSize: "17px"
    fontWeight: 600
    fontFeature: "tnum"
rounded:
  field: "10px"
  card: "12px"
  panel: "16px"
  pill: "999px"
spacing:
  xs: "4px"
  sm: "8px"
  md: "12px"
  lg: "16px"
  xl: "20px"
  panel: "20px 24px 24px"
components:
  pill:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.primary}"
    rounded: "{rounded.pill}"
    height: "32px"
  pill-primary:
    backgroundColor: "{colors.accent}"
    textColor: "{colors.on-fill}"
    rounded: "{rounded.pill}"
    height: "36px"
  panel:
    backgroundColor: "{colors.sunk}"
    rounded: "{rounded.panel}"
    padding: "{spacing.panel}"
  card:
    backgroundColor: "{colors.surface}"
    rounded: "{rounded.card}"
  sheet:
    backgroundColor: "{colors.deep}"
    rounded: "{rounded.panel}"
  block:
    rounded: "{rounded.card}"
    size: "128px x 80px"
---

## Overview

The pedal's screen, grown up for a computer. The Studio is drawn with the same roles, typeface and words as the
QME-200's own interface (src/ui/theme.c, the fw-* catalogs): a near-black ground, surfaces in small steps of grey,
one accent for what is active, and every effect in its menu colour. Colour belongs to the effects; the chrome stays
grey so the chain reads first. The layout: the chain in the middle, the model browser on the left, the knobs of the
picked block at the bottom; the other tabs share one page pattern (below).

## Colors

The colours are **roles**, CSS variables in `ui/src/app.css`, never hex values in a component:

- Grounds, darkest to lightest: `bg` (the window), `sunk` (panels), `surface` (cards, pills, the picked row of a
  list), `deep` (sheets, rules inside cards), `raised` (tracks, the picked button of a segment), `picked`, `edge`.
- Text: `primary` for content, `second` for labels and running text, `quiet` for units, captions and what is off,
  `faint` for what is empty.
- `accent` (amber on Dark) only for what is active or the app's own main action: the Save pill, a picked stage,
  the filled part of a track. `accent-bg` behind accent text (a tag, the picked pill of a set); `on-fill` for text on
  an accent fill.
- `ok` green: playing, in tune, a measurement that went well. `error` red: a destructive action, a failure.
  `problem` / `problem-bg`: a notice that something needs care.
- Derived roles: `accent-hover`, `error-hover`, `ok-hover`, `on-error`, `on-ok`, `error-bg`, `ok-bg`, `veil`
  (behind a sheet), `thumb` (a slider's knob).
- Menu colours (`lib/menus.ts`): a block's icon, tag and knob arcs in the bright one, its fill in the dark one.
  A block that is off loses its colour.

## Themes

The pedal's seven themes, with the same roles: Dark (above), Midnight (blue-black, sky-blue accent), Carbon (black
and white, colour only in the blocks) and Light (white cards on a warm grey, a deep amber accent, the blocks from the
firmware's light tables), Dark Rainbow
(slate, gold accent), Rainbow (indigo, brighter blocks) and Warm (brown, tangerine accent). The pedal's hues by
position and its warm lines are the pedal's screens only. `html[data-theme]` picks one; `lib/theme.svelte.ts` keeps the choice in the Studio's
preferences, and `?theme=` sets it for screenshots. A component that uses only roles works in all seven.

## Typography

One typeface, Barlow Semi Condensed (the pedal's), in 500 and 600; tabular figures everywhere. Sizes:

- page title 26/30 600; panel title 22–26 600; a sheet's title 26–28 600;
- big readouts (a percentage, a latency) 52–60 600;
- values 17 600, with the unit 13–14 in `quiet` beside them;
- body 15 in `second`; labels and captions 13–14 in `quiet` or `second`.

Sentence case for labels and buttons ("Back up first", not "BACK UP FIRST"); the pedal's own capitals only where the
pedal shows them (GLOBAL › LATENCY, preset names).

## Layout

- Top bar 52px: the brand, the tabs as pills (the current one on `picked`), the theme and language pills at the right.
  Status bar 32px along the bottom: the link, the meters, Reamp.
- A tab's header: the title and a one-line subtitle on one baseline, `padding: 8px 20px 14px`, no rule under it;
  the tab's own actions as pills at its right.
- The body under it: `gap: 16px; padding: 0 20px 16px`. Lists (presets, slots, rhythms, settings' sections) sit
  on the ground; the picked row is raised to `surface`. The detail of what is picked sits in a `sunk` panel.
- Facts as a row of label-over-value pairs (label 13 `quiet`, value 17 600).
- Minimum window 1100 x 700; under ~1240px the two-column pages fold or narrow.

## Elevation & Depth

Flat: no borders, depth from the steps of grey. Only floating layers (sheets, dialogs, toasts, menus) cast the
`float-shadow`; a sheet dims the page behind it with `veil`. No glows, no gradients but the tracks' fill.

## Shapes

- Pills: 32px (36px for a main action), fully round. Segmented controls: a `surface` or `sunk` track with 3px
  padding, the picked button on `raised` with `primary` text (an amber fill only where the pedal has one, such as
  the EQ's On).
- Cards 12px radius; panels and sheets 16px; fields 10px.
- Graphs (EQ, IR, histories, the drum roll) in a `bg` card, 12px radius, grid lines in `surface`.

## Components

- Block: 128 x 80, 12px radius, fill in the menu's dark colour with its tag and icon in the bright one; picked =
  a 2px ring in its colour. Double-click toggles on/off, drag moves, Delete removes.
- Knob card: `surface` card, 88px dial, value under it; a modulated knob shows its range on the arc.
- Value card (EQ, microphone, settings): label, a big value with a small unit, a 4px track filled in `accent` up to
  the value; the thumb shows on hover or focus.
- Dialog: a `deep` sheet, title 26, body 15 `second`, pill buttons with the main action at the right (callers list
  it first), a destructive one filled `error` with `on-error` text.
- Toast: a pill on `raised` with a green check; a refusal or a failure is `accent` on `accent-bg` with a cross.
- Switch: 36 x 22 track, `accent` when on.

## Do's and Don'ts

- Do use the pedal's words (Every preset, Only while held, Output EQ, My rhythms) and its icons.
- Do show every refusal from the pedal as a toast that says why.
- Do write colours as roles, so the themes keep working.
- Don't add colour to chrome; don't glow; don't use gradient text or glass.
- Don't copy another editor's icons or exact look.
