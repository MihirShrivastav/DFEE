# Film Lab desktop — design language (v2)

The single source of truth for the native app's look. **Every UI element follows
this**; no default Qt Quick Controls (Basic) styling may show through. Approved
mockup (main window, crop mode, component sheet):
https://claude.ai/artifact/595M73HfHvmwkhUFEiJQpB — layout and behaviour are in
`docs/superpowers/specs/2026-09-27-ui-redesign-design.md`.

Character: **dark, quiet, structured — macOS-grade.** The photo is the only thing
allowed to be loud. Supersedes v1 "Graphite" (bevels, gradient cards, 38px
buttons), which is retired.

The inspector follows `docs/superpowers/specs/2026-12-04-tablet-inspector-design.md`:
everything in five tabs (Film first), tablet-style 30px bar sliders, a darker palette.
That supersedes the Phase 3 top block and the earlier "one scrolling column" rule.

## Principles

1. **The photo leads.** Dark graphite chrome; the only colour is the photo, the
   film tiles, one accent for the commit action and focus, and restrained washes on
   sliders whose meaning is a colour. Never blue on switches or selection rings.
2. **One place for each thing.** Films and presets in the tray, adjustments in the
   inspector, files in the sidebar. The inspector has one row of icon tabs; never
   tab rows inside tab rows.
3. **Lines between panels, wells inside them.** Panels meet at 1px hairlines.
   Inside the inspector every control is a rounded well (bars, switches, segments)
   in one 5px rhythm; a small caption separates groups. No hairline highlights or
   edge lines on controls; shadows only under what you grab.
4. **Quiet until changed.** Defaults read dim, edits read brighter, edited
   sections carry a dot.
5. **Every action, two ways.** Each command is in the menu bar with its shortcut;
   tooltips name the key.

## Color tokens (`qml/v2/Theme.qml`)

| token | value | use |
|---|---|---|
| `window` | `#111113` | window, tray |
| `panel` | `#131315` | sidebar, inspector |
| `toolbar` | `#151517` | unified title + toolbar |
| `canvas` | `#0C0C0E` | photo surround |
| `well` / `inset` | `#1A1A1D` | every inspector control well, search field, scope |
| `wellHover` | `#1E1E22` | a well under the pointer |
| `raised` / `card` | `#222226` | film and print cards, selected tab |
| `control` | `#2A2A2E` | quiet button fill |
| `selected` | `#2C2C31` | active segment, with `0 1px 2px rgba(0,0,0,.35)` |
| `rowSelected` | `rgba(255,255,255,0.08)` | selected sidebar / history row |
| `hairline` | `rgba(255,255,255,0.07)` | panel separators |
| `accent` | `#0A84FF` | the one commit button per view, keyboard focus, sidebar selection |
| `text` | `#EDEDF0` | titles, edited values |
| `labelEdited` | `#D6D6DB` | a control label once edited |
| `textSecondary` | `#9D9DA3` | control labels, direction words |
| `textCaption` | `#7F7F86` | captions |
| `textTertiary` | `#66666C` | default values, group captions, idle tabs |
| `fillMid` → `fillPeak` | white 4.5% → 9% | the slider fill, transparent at its origin |
| `handle` / `handleEdited` | `#5F5F66` / `#8A8A91` | the 2px slider handle |
| `switchOff` / `switchOn` / `switchKnob` | `#2A2A2E` / `#48484E` / `#D4D4D9` | switch |
| `lookRing` | `rgba(240,240,244,.85)` | selected Look tile |
| `danger` | `#E0655B` | errors only |

White text appears only on the accent fill (commit button, highlighted menu item).

## Type (Geist, bundled)

| role | size · weight · color |
|---|---|
| Titles, file name | 13 · 600 · `text` |
| Film card name | 12 · 600 · `text` |
| Body, sidebar rows | 13 · 400 · `text` / `textBody` |
| Control labels (inside bars) | 11 · 400 · `textSecondary`, `labelEdited` once edited |
| Values | 11 · tabular figures · `text` if edited, `textTertiary` if default |
| Direction words ("Warm 32"), tab labels, Look names | 10 · 400 |
| Captions, group captions ("Tone") | 10 · 600 for group captions · `textTertiary` |
| Empty-state title | 28 · 600 |

No capitals anywhere: sentence case for labels, group captions and tabs. US spelling
("Color").

## Space, shape, motion

- Inspector rhythm: bars 30 tall, 5 apart (`barGap`); segmented controls 28; switch
  rows 30; group captions add 12 above. Inspector content padded 12.
- Radii: bars, switches, segments 9 (segments inside 7), cards 11, tabs 9,
  Look tiles 7, popovers and window 10, other controls 6.
- Panel widths: sidebar 232, inspector 300; tray 176; toolbar 52.
- Motion 120–160ms ease-out, opacity and position only. No bounce.
- Icons: Phosphor, 16px (15 in tabs), tinted; every icon-only button has a tooltip
  naming its shortcut.

## Components

- **Toolbar (unified):** sidebar toggle + "Film Lab"; file name (13/600) over a
  camera line (11, `textCaption`, tabular); centred compare segmented control;
  zoom; Crop, Export (accent), help; window controls.
- **Segmented control:** a 28px well, 2px padding, active segment `selected` with a
  small shadow, 11px
  text. `stretch` shares the width equally (all
  inspector segments). Only for switching views of the same thing; never stacked.
- **Buttons:** accent filled (one per view, the commit), quiet (`control` fill),
  text-only (`textSecondary`), well (an inspector well, 28 tall: Compare, Show
  detail), icon (transparent, hover `rowSelected`).
- **Section header (legacy, unused in v2 inspector):** 40px row, title 13/600, chevron (down = open, right =
  closed), edited dot (accent, 5px), Reset on hover, optional one-word state
  ("Off", "Auto grain") when collapsed; hairline below. Never boxed.
- **Bar slider (every inspector and export slider):** a 30px `well`, radius 9, with
  the label inside at the left and the value at the right. Colour sliders (temperature,
  tint, Color, Color character, halation colour and intensity,
  print C/M/Y, colour mixer; `Theme.washFor`) carry a wash at ~19% alpha that fades
  to nothing at the neutral point, each side in its own hue; tone sliders stay
  graphite. The amount is a soft band of light across the full bar height, from the
  neutral point (the start on one-way sliders) to the handle: transparent at its
  origin, brightest at the handle, no edges or outline; only corners that meet the
  bar's ends are rounded. The handle is a 2×12 capsule at the value, kept 6px from
  the ends. Two-way sliders have a
  faint centre tick. A slider that only takes steps shows them as a ruler on the
  bar's bottom edge, below the text (`notchStep`, `majorNotchStep`): 2×6 marks at
  the main steps, 1×3 marks between, and no typed value. Push/Pull marks whole stops
  and thirds and reads as a fraction ("Push 1⅔"), in History too. Colour values read with a direction word ("Warm 32",
  `Theme.directionWords`); tone values are signed ("+25"). No end labels under the
  bar; the tooltip (hover the label) says what each direction does. Click or drag
  sets the value at the pointer, modifiers give precision, double-click resets;
  keyboard focus draws a thin accent ring round the bar. The crop toolbar keeps the
  thin track with a 14px knob.
- **Tab bar (inspector only):** five equal tabs — Film, Develop, Texture, Print,
  Tune — each a 15px Phosphor icon over a 10px label, 40 tall, no track. The selected
  tab is a `raised` tile (radius 9); idle tabs `textTertiary`.
  One row, never nested. Sticks to the top of the inspector once scrolled past.
- **Switch:** a 30px well row: label left, a 26×15 grey switch right (`switchOff`,
  `switchOn`, 11px `switchKnob`). Never accent. Inspector only; dialogs use checkboxes.
- **Inspector:** scope pinned at the top, then the tab bar, then the open tab;
  everything is in a tab. Film: film card, Strength, Tonal cast; Exposure (Exposure, scene
  placement + Compare); White balance (Scene light: a labelled row with a Neutralize / Keep
  segmented control, always shown, dimmed with a reason unless a RAW with a recorded
  light and a colour film; Temperature; Tint).
  Develop: Look strip, Auto scan (a caption "Prints back 2.0 stops of overexposure" when
  the film is exposed over or under; Black point and White point 0..100 bars showing Auto's
  level plus the manual offset, an accent tick at Auto's level, double-click back to it);
  Development (Push / Pull, reading "Pull 0.7 /
  Normal / Push 1.3", graphite); Tone (Contrast, Highlights, Shadows, Fade + fade
  colour); Color (Color, Scan color pad); Color mixer.
- **Disclosure section (Tune):** a header directly on the panel, not a well or card:
  title 11/600 (`textSecondary`, `text` when open or hovered), a small light dot when
  edited, caret right/down; its tools appear below with no frame. No hint text. Used
  for the deeper tools (Tone, Detail, Color grading, Earlier adjustments). Earlier adjustments shows only on photos that use a retired
  control.
- **Look strip (Develop):** six thumbnails of the current photo sharing the width
  (36 tall, radius 7) with short names below; the current Look ringed in soft white
  (1.5px gap + 1px `lookRing`). No tile is ringed once any Look control is edited. A
  tile's tooltip is the Look's one-line intent.
- **Color mixer (Develop):** Color character bar (golden↔blue wash), then a
  Hue / Saturation / Depth segmented row, then a full-width tonal range row (All,
  Shadows, Mid, Highlights), then seven family bars (Red …
  Magenta), all visible. Each bar's wash says what its ends do (`Theme.mixerWash`):
  Hue fades toward the neighbouring families, Saturation from graphite to the
  family's colour, Depth from a light tint to a deep shade. The picked family gets a
  2px accent mark at the bar's left edge.
- **Fade colour:** a 24px segmented row under the Fade bar (Film base, Neutral,
  Warm, Cool, each with a 6px dot), shown only while Fade is above 0.
- **Scan color pad:** a square the width of the inspector, radius 9, with a fine
  grid edge to edge (lines every 20 units, `balanceGridLine`) and thicker zero axes
  (2px, `balanceGridAxis`), like a camera's white-balance grid; cool↔warm across and magenta↔green down,
  each edge in its own hue fading to nothing at the middle, a dark pool at the
  centre so neutral reads as neutral; "Scan color" and the caption (the manual
  offset: "Warm 6", or "Auto" / "Neutral" at zero) inside at the top; a 7px light
  knob with a soft shadow. With Auto scan, a 13px ring (`balanceAutoRing`) marks Auto
  scan's balance and the knob sits at Auto plus the offset. Drag moves, double-click
  returns to the Auto point (the centre without Auto scan).
- **Picker popover:** popover surface, rows 28 (40 with box art), group captions
  10/600, current row bold with an accent check; hover `rowSelected`.
- **Scope:** `inset` well, radius 10, pinned above the inspector tabs;
  histogram 64 tall (R/G/B fills at ~0.3 alpha), click switches to the
  vectorscope (152 tall).
- **Color wheel:** hue ring fading to `inset` at the centre, 13px handle with a
  `knob` ring; drag from the centre to tint, double-click clears.
- **Film card:** a 50px `raised` row, radius 11: box art 34 (radius 7),
  film name 12/600, type and ISO as pills (18 tall, `control` fill,
  `textSecondary` 10), chevron; opens the stock picker. The stock's
  blurb is its tooltip. The print card (Print tab) has the same surface, 40 tall; its
  picker lists None first (the default), so there is no separate on/off switch.
- **Print tab:** card, Strength, then the stock's own controls.
  - **Density-model stocks** (Kodak 2383):
    - an Auto timing switch, off by default;
    - Density (±24 pt);
    - Contrast;
    - Paper black (Deep–Softer);
    - Color head lights C/M/Y (±12 pt).
    Choosing the stock sets Density and the lights to its default timing, and a
    double-click resets them there.
  - **Other print stocks:** Contrast, Paper black, and the ±100 colour head.
  - **Slide, B&W or no film:** the card and controls are disabled, with the caption
    "Print films print from colour negatives."
- **Texture tab, Paper finish:** a None/Matte segmented control at the end of the tab.
  Matte softens the blacks and the colour, and works with or without a print stock.
  Edits saved with the old Editorial Matte print stock reopen as no print stock with
  the Matte finish.
- **Tiles (Films/Looks/Roll):** radius 6; hover = 1px light ring and a live
  preview on the canvas; selected = 2px gap + 2px accent ring. Box-art badge
  18px bottom-left on film tiles; edited badge on roll tiles.
- **Sidebar rows:** 28px, radius 6, selected `rowSelected`; folder icon tinted
  accent when selected; counts in `textTertiary`.
- **Floating mode toolbar (crop):** 44px, radius 12, `rgba(36,36,38,.92)` with
  shadow and inner hairline, centred at the canvas bottom; inspector dims to ~0.4.
- **Spot tool (`Q`, Photo > Spot Removal):** the same floating strip in the crop
  strip's place, two rows (88px). Top: Spot | Brush segments, then Size, Feather and
  Opacity (`FlSliderRow`), then Heal | Clone. Bottom: Undo and Redo icons, Find dust
  (text button), the Visualize eye with its Threshold bar, and at the right Clear,
  Cancel (quiet) and Done (accent). Size, Feather, Opacity and Heal | Clone edit the
  selected spot, or the next one when none is selected. Spot: a click finds the
  speck under the brush and fits the spot to it, so the brush only sets how far to
  look. Brush: a drag paints a stroke (hairs, floaters) healed from one source; the
  stroke shows as a translucent band with a dark edge, accent when selected, its
  source as a dashed band. Find dust adds a spot for each speck found in plain
  areas, as one undo step. The engine's internal methods (repair, heal, small-spot inpaint) are never
  shown. On the photo each spot is a white 1.5px ring with a dark outer stroke, at
  least 6px on screen; the selected one is accent and shows its source as a dashed
  ring joined by a line. No badges. Rings scale with zoom, strokes do not.
  The tool is a session: edits inside it are not History steps; Done (or Enter, or
  `Q`) records one "Spot removal" step, Cancel (or Esc) puts back the photo's spots.
  Inside it Ctrl+Z / Ctrl+Shift+Z undo and redo spot edits; `/` tries another source for the
  selected spot; Space+drag (or a right/middle drag) pans; `[`/`]` size the selected
  spot or the brush; Delete removes the selected spot. Spot mode is never on together
  with crop mode; moving to another photo commits this photo's spots and carries on.
- **Menu bar:** File · Edit · Photo · View · Help; every command with its
  shortcut; highlighted item = accent fill, white text.
- **Tooltips, popovers:** `popover`, radius 8 (tooltip) / 10 (popover), inner
  hairline, wrap at 260px, centred under the control. Tooltip copy is one short,
  plain line: what the control does and which way each side goes ("Grain size.
  Larger is coarser."). No background or story.
- **Dialogs.** A dialog has one size, set from the window, and never resizes with its
  content: what is longer scrolls inside it. Sections get a 13/600 heading with its fold
  caret and a hairline above it (none above the first), never filled bands. Every piece
  of text is a label or a value: results are labelled rows ("Output 1080 × 1621 px"),
  never captions joined with "·" or "→". The footer holds only its buttons. Mock a new
  dialog up in HTML first and agree it before building it.
- **Export window (820 × 720 at most).** Two panes, as in Lightroom. Left, 216 wide: an
  inset preset list (Film Lab built-ins, then Your presets, with a hint while empty; a
  dot on the current one when it has been changed; double-click your own to rename),
  Add and Remove under it. Right: the settings, the only part that scrolls, in sections
  that start open: *Export location* (Save to, a 360 folder box with the favourite star
  beside it; If it exists), *File naming* (Name; token chips under it that insert at the
  cursor; Example, with "Name taken…" beside it, danger for Replace/Skip), *File
  settings* (JPEG / PNG / TIFF and 8-bit / 16-bit; Quality, a 220 slider and its
  number; File size, "Limit to [ KB]"; Compression for TIFF; Colour space sRGB), *Image
  sizing* (Resize to, then Don't enlarge on the same row; Size: W [ ] chain H [ ] and px
  / in / cm on one row, the chain a grey button while linked and bare when not: locked
  follows the photo's ratio from the side typed last, unlocked is an exact box the photo
  fills with the edges cropped, never stretched; Resolution; then Output "from …",
  Prints at, Note as values), *Output sharpening* (Sharpen for; Amount), *Metadata*
  (checkboxes, Artist, Copyright). The form: labels right-aligned in 104px, every control
  from one left edge 14px after them; three widths only, 360 for text, 180 for menus,
  56–96 for numbers with the unit inside; segmented controls as wide as their words,
  outlined, radius 7; checkboxes, never switch wells. After an export the canvas status
  line offers **Show in folder**.

## Behaviour rules (kept from v1)

- Controls that do not apply are dimmed (~0.35), not hidden. (Exception: the Fade
  colour row hides while Fade is 0, since it has no effect there.)
- Lightroom Edit-In mode: no sidebar library, tray shows Films | Looks only,
  the commit button reads "Save & Return".
