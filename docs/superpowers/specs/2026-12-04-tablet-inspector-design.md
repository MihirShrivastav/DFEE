# Tablet-style inspector — design

Date: 2026-12-04. Branch `film-stage-completion`. Follows the Phase 3 inspector rebuild
(`2026-12-04-develop-and-scan-design.md`); this replaces its layout and control styling,
not its controls or engine wiring.

## Why

After using the Phase 3 build the user found the inspector cluttered and bloated: the fixed
top block took about two thirds of the height, the tab pills overlapped, and slider rows
(label line, thin track, end-label line) were tall and busy. They asked for something
"minimal, clean and macOS coded", designed "like a tablet interface", darker, more premium
and more compact, with everything in tabs.

## Goals

- Everything below the scope lives in a tab; nothing is pinned above the tabs.
- One compact slider form everywhere: a 30px bar with the label and value inside it.
- Colour appears only where a control's meaning is a colour, and always restrained.
- A darker surface palette with one light source (hairline top highlights, shadows only
  on things you grab).

## Non-goals

- No change to controls, engine keys, ranges, history or Looks (Phase 3 stands).
- No new photographic behaviour; Phase 4 tuning is separate.
- The crop toolbar's straighten slider keeps its thin track form (toolbar, not inspector).

## Anti-goals (named by the user)

- "AI slop" accents: thin coloured lines on control edges, especially ones tapering round
  corners.
- Blue accents that carry no meaning about the photo (switches, selection rings).
- Bright white handles or glassy effects that compete with the photo for attention.
- All-caps text anywhere.

## Approaches considered

1. **Everything in tabs, Film first (chosen, "option A").** Tabs: Film, Develop, Texture,
   Print, Tune. Film holds the film card, Strength, Exposure, scene placement + compare,
   Temperature, Tint, Light character.
2. Keep a slimmer pinned top block (film card + Exposure) above four tabs. Rejected: still
   spends fixed height on every tab.
3. A collapsible top block. Rejected: one more control to manage; the user asked for tabs.

Colour, three options were mocked: A colour only in the fill, B a faint wash across the
bar, C no colour. **The user chose B**, "designed with utmost care".

## The design (as approved in mockups v3–v11)

### Surfaces (Theme)
Darker family: canvas `#0c0c0e`, panel `#131315`, control well `#1a1a1d`, raised `#222226`,
selected segment `#2c2c31`. Text: primary `#ededf0`, secondary `#9d9da3`, tertiary
`#66666c`. Surfaces carry a faint inset top highlight (white ~4–6%). These tokens apply app-wide
so the sidebar, toolbar and tray stay in one family.

### Tabs
Five equal tabs in one row, no track: icon (15px) over a 9.5px label. The selected tab is a
`#222226` rounded tile with a hairline top highlight; others are tertiary text. Sticky at the
top of the inspector's scroll area. Order Film, Develop, Texture, Print, Tune; the open tab
persists (a stored index from the old four-tab order is mapped forward).

### Bar slider (every inspector and export slider)
- 30px tall, radius 9, control-well colour, hairline top highlight. Lightens slightly on hover.
- Label inside at left (11px, secondary; brighter once edited). Value inside at right
  (11px, tertiary; primary once edited). On colour sliders the value carries a direction
  word ("Warm 32", "Green 16", "Golden 15") in a 10px secondary tone; tone sliders show
  signed numbers ("+25").
- **Wash** (colour-meaning sliders only: Temperature, Tint, Light character, Color,
  Palette, Crossover, halation colour/intensity, print C/M/Y, colour mixer): a horizontal
  gradient at ~18% alpha that fades to fully transparent at the neutral point, each side
  fading in its own hue (no grey midpoint). Tone sliders (Strength, Exposure, Punch,
  Highlights, Shadows, Fade, grain, Glow…) stay graphite.
- **Fill**: a restrained frosted pill inset 2px, radius 7, from the neutral point to the
  value (from the start on one-way sliders), white ~7.5%→4.5% top to bottom with a ~11%
  hairline along its top edge. No sheen line, no drop shadow.
- **Handle**: a 2px × 12px capsule sitting 6px inside the fill's moving end; `#5f5f66`,
  `#8a8a91` once edited. On centre when the value is neutral.
- A faint centre tick on two-way sliders. Keyboard focus draws a thin accent ring round
  the bar (keyboard only).
- Behaviour unchanged: click/drag sets the value at the pointer, modifier keys give
  precision drag, double-click resets, Left/Right nudge, Esc returns the arrows.
- End labels under the bar are removed (their words live in the value and the tooltip).

### Switch
26×15. Off: `#2a2a2e` track. On: `#48484e` track. Knob `#d4d4d9`. No accent colour. Shown as
a 30px well row: label left, switch right.

### Segmented control
28px well, 2px padding, selected segment `#2c2c31` with a small shadow and hairline highlight;
11px text.

### Look tiles
36px thumbnails, the selected one ringed in soft white (1.5px gap, 1px ring, ~85%), not blue.
Names 9.5px.

### Fade colour
Out of the bar: a 24px segmented row under the Fade slider (Film base, Neutral, Warm, Cool,
each with a 6px dot). Shown only while Fade > 0.

### Balance pad
72px tall. Fuller colour: blue and amber from the sides, magenta and green from top and
bottom (~40–55%), a small dark pool at the centre so neutral reads as neutral. Label and
caption inside at the top. 7px light knob with a soft shadow.

### Type
No capitals. Labels 11px, group headings 10.5px, tabs and Look names 9.5px, film card title
12px with a 10px caption.

## Revision (same day, after using the build)

The user rejected the top hairline highlights ("hate that bright line on top of slider
bars") and the inset frosted pill fill ("looks really bad and off putting"). Now: no
hairline highlights on any control; the fill is a full-height band of light from the
neutral point to the handle, transparent at its origin and brightest at the handle,
with no outline; the handle sits at the value. Tooltips were rewritten to one plain
pattern: what the control changes, what left and right do, what 0 or 100 means.

## Constraints

- Qt 6.8 Quick; MultiEffect draws nothing offscreen, so the glass, wash and shadows are
  plain gradients and rectangles (they must show in UI-script screenshots).
- All colours via `Theme.qml`; no hex in components.
- Existing objectNames that UI scripts use stay (`ctl_<key>`, `slider_<key>`, `filmCard`,
  `placementSegmented`, `exposureCompareButton`, `scanAutoSwitch`, `fade_<value>`,
  `balancePad`, `inspectorTabs`, `inspectorTab_<id>`). New: `inspectorTab_film`, `filmTab`.
- Phosphor icons only. Film tab icon: `film-strip`.

## Left to the builder

Exact hover tints, focus-ring alpha, the stored-tab migration mechanics, and how the
direction-word list is expressed in Theme.
