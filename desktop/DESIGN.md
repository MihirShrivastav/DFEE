# Film Lab desktop — design language (v2)

The single source of truth for the native app's look. **Every UI element follows
this**; no default Qt Quick Controls (Basic) styling may show through. Approved
mockup (main window, crop mode, component sheet):
https://claude.ai/artifact/595M73HfHvmwkhUFEiJQpB — layout and behaviour are in
`docs/superpowers/specs/2026-09-27-ui-redesign-design.md`.

Character: **dark, quiet, structured — macOS-grade.** The photo is the only thing
allowed to be loud. Supersedes v1 "Graphite" (bevels, gradient cards, 38px
buttons), which is retired.

The inspector follows `docs/superpowers/specs/2026-12-04-develop-and-scan-design.md`
("Inspector UI"): a top block, then one row of icon tabs. That supersedes the earlier
"one scrolling column, no tab rows" rule.

## Principles

1. **The photo leads.** Neutral graphite chrome; the only color is the photo, the
   film tiles and one accent.
2. **One place for each thing.** Films and presets in the tray, adjustments in the
   inspector, files in the sidebar. The inspector has one row of icon tabs; never
   tab rows inside tab rows.
3. **Lines, not boxes.** Panels meet at 1px hairlines. Inside the inspector,
   spacing alone separates groups. Rounded cards only for things you pick up:
   tiles, the film and print cards, popovers.
4. **Quiet until changed.** Defaults read dim, edits read brighter, edited
   sections carry a dot.
5. **Every action, two ways.** Each command is in the menu bar with its shortcut;
   tooltips name the key.

## Color tokens (`theme/Theme.qml`)

| token | value | use |
|---|---|---|
| `window` | `#1C1C1E` | window, tray |
| `panel` | `#202022` | sidebar, inspector |
| `toolbar` | `#242426` | unified title + toolbar |
| `canvas` | `#131314` | photo surround |
| `inset` | `#161618` | recessed: segmented track, search field, scopes |
| `control` | `#3A3A3C` | quiet button fill, slider track |
| `selected` | `#4A4A4E` | active segment |
| `rowSelected` | `rgba(255,255,255,0.08)` | selected sidebar / history row |
| `hairline` | `rgba(255,255,255,0.07)` | every panel/section separator |
| `accent` | `#0A84FF` | selection ring, focus ring, the one commit button per view, edited dot |
| `text` | `#D4D4D8` | titles, edited values, primary text (never pure white) |
| `textSecondary` | `#949499` | control labels |
| `textCaption` | `#8E8E93` | captions, group headers, default values |
| `textTertiary` | `#6E6E73` | counts, hints, ISO lines |
| `sliderFill` | `#636368` | slider amount (tempered, never bright) |
| `knob` | `#CFCFD4` | switch knob |
| `sliderKnob` | `#E6E6EA` | slider knob (14px), with `0 1px 3px rgba(0,0,0,.5)` shadow |
| `tabSelected` | `#48484C` | selected inspector tab pill, with `0 1px 2px rgba(0,0,0,.35)` |
| `danger` | `#E0655B` | errors only |

White text appears only on the accent fill (commit button, highlighted menu item).

## Type (Geist, bundled)

| role | size · weight · color |
|---|---|
| Titles, section headers, film name | 13 · 600 · `text` |
| Body, sidebar rows | 13 · 400 · `text` / `#B8B8BD` |
| Control labels | 12 · 400 · `textSecondary` |
| Values | 12 · tabular figures · `text` if edited, `textCaption` if default |
| Captions, camera line | 11 · 400 · `textCaption` |
| Group headers (Library, History) | 11 · 600 · `textCaption`, sentence case |
| Empty-state title | 28 · 600 |

Never below 11px, except slider end labels and Look names under thumbnails
(10 · `textTertiary` / `textCaption`). Sentence case for labels; US spelling ("Color").

## Space, shape, motion

- 4px grid. Control height 26; segment height 24; tab pill 28; section header
  row 40; slider row = 12px label line + 7px gap + 5px track (+ 10px end labels).
- Radii: controls 6, segmented track 7 (segments 5), tab track 10 (pills 7),
  cards/tiles 6–8, Balance pad 9, popovers and window 10.
- Panel widths: sidebar 232, inspector 300; tray 176; toolbar 52.
- Motion 120–160ms ease-out, opacity and position only. No bounce.
- Icons: Phosphor, 16px, ~1.6 stroke, tinted `textSecondary`; every icon-only
  button has a tooltip naming its shortcut.

## Components

- **Toolbar (unified):** sidebar toggle + "Film Lab"; file name (13/600) over a
  camera line (11, `textCaption`, tabular); centred compare segmented control;
  zoom; Crop, Export (accent), help; window controls.
- **Segmented control:** `inset` track with 1px inner hairline, active segment
  `selected` fill + `0 1px 2px rgba(0,0,0,.4)`. Only for switching views of the
  same thing; never stacked; one per region.
- **Buttons:** accent filled (one per view, the commit), quiet (`control` fill),
  text-only (`textSecondary`), icon (transparent, hover `rowSelected`).
- **Section header:** 40px row, title 13/600, chevron (down = open, right =
  closed), edited dot (accent, 5px), Reset on hover, optional one-word state
  ("Off", "Auto grain") when collapsed; hairline below. Never boxed.
- **Slider row:** label left, value right; 5px track. Where the direction has a
  visible meaning the track is a gradient of the effect (`Theme.colorTrackPalette`:
  Exposure dark→light, Temperature blue→amber, Tint green→magenta, Palette
  gold→blue…), otherwise `control` with a `sliderFill` amount. Two-way sliders
  have a 1×11 centre tick (`rgba(255,255,255,.18)`). Optional end labels under
  the track name what each direction does ("Soft · Punchy"). 14px `sliderKnob`.
  Double-click resets; keyboard focus shows an accent ring around the knob.
- **Tab bar (inspector only):** an `inset` track (radius 10, padding 3, gap 4)
  of equal pills, 28 tall, radius 7; each pill a 15px Phosphor icon and a 12px
  label. Selected pill `tabSelected` with a soft shadow; no borders or
  underlines. One row, never nested. Sticks to the top of the inspector once
  scrolled past.
- **Switch:** label left (12, `textSecondary`), 26×16 track right — `control`
  off, `accent` on, 12px `knob`. For on/off film behaviours (Adaptive scene tone,
  Match grain to film speed).
- **Inspector:** scope pinned at the top; then the top block (film card,
  Strength, Exposure, scene placement, Temperature, Tint, Light character),
  never inside a tab; then the tab bar and the open tab, in one scrolling
  column padded 16, rows 14 apart. Groups inside a tab get an 11/600 caption
  ("Tone", "Halation"), never a nested header.
- **Disclosure row (Tune):** 32px row: title 12 `text`, a one-line hint in
  caption, edited dot, caret right/down; opens its tools below. Used for the
  deeper tools (Tone, Detail, Color mixer, Color grading, Film color detail,
  Earlier adjustments). Earlier adjustments shows only on photos that use a
  retired control.
- **Look strip (Develop):** five thumbnails of the current photo (36 tall,
  radius 7) with short names below; current Look ringed in accent (2px gap +
  2px ring); "Custom" in the caption once any Look slider is edited.
- **Fade dots:** 18px circles (film base, neutral, warm, cool), current one
  ringed in accent, the name beside them.
- **Balance pad:** 96 tall, radius 9; warm↔cool across, green↔magenta up and
  down (50% overlays), centre lines, a 14px light ring as the knob. Drag moves,
  double-click centres.
- **Picker popover:** popover surface, rows 28 (40 with box art), group captions
  11/600, current row bold with an accent check; hover `rowSelected`.
- **Scope:** `inset` well, radius 6, pinned above the inspector sections;
  histogram 64 tall (R/G/B fills at ~0.3 alpha), click switches to the
  vectorscope (152 tall).
- **Color wheel:** hue ring fading to `inset` at the centre, 13px handle with a
  `knob` ring; drag from the centre to tint, double-click clears.
- **Film card:** 8px-radius raised row (`#2A2A2D`, inner hairline): box art 40,
  film name, "type · ISO", chevron; opens the stock picker. The stock's blurb is
  its tooltip. The print card (Print tab) has the same shape.
- **Tiles (Films/Looks/Roll):** radius 6; hover = 1px light ring and a live
  preview on the canvas; selected = 2px gap + 2px accent ring. Box-art badge
  18px bottom-left on film tiles; edited badge on roll tiles.
- **Sidebar rows:** 28px, radius 6, selected `rowSelected`; folder icon tinted
  accent when selected; counts in `textTertiary`.
- **Floating mode toolbar (crop):** 44px, radius 12, `rgba(36,36,38,.92)` with
  shadow and inner hairline, centred at the canvas bottom; inspector dims to ~0.4.
- **Menu bar:** File · Edit · Photo · View · Help; every command with its
  shortcut; highlighted item = accent fill, white text.
- **Tooltips, popovers:** `#2A2A2D`, radius 8 (tooltip) / 10 (popover), inner
  hairline, wrap at 260px.
- **Export sheet (520 wide, labels in a 112px column):** *Save to* — inset folder
  box (folder icon, path elided in the middle, caret) opening a picker grouped
  Favourites / Recent / Folders (Film Lab Exports, Next to the original, Choose
  folder…), plus a star to pin the folder. *File name* — template field, token
  chips `{name} {film} {date} {seq} {camera}` that insert at the cursor, the
  resulting name in caption below, and a note when the name is taken (danger colour
  for Replace/Skip). *If the name exists* — Add number / Replace / Skip. A hairline,
  then Format, Quality or Resolution. Every choice is remembered (`exportPrefs`).
  After an export the canvas status line offers **Show in folder**.

## Behaviour rules (kept from v1)

- Controls that do not apply are dimmed (~0.4), not hidden.
- Lightroom Edit-In mode: no sidebar library, tray shows Films | Looks only,
  the commit button reads "Save & Return".
