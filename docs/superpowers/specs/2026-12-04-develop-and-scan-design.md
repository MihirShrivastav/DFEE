# Develop & Scan: outcome controls around a fixed film character

**Status:** approved by the user, 4 December 2026 (with top-level Exposure and White balance).
Not shipped behavior.
**Builds on:** [develop-panel-spec.md](../../film-look-development/develop-panel-spec.md),
[film characteristic curves](2026-08-07-film-characteristic-curves-design.md),
[filmlab-guide](../../filmlab-guide/README.md).

## Intent

FilmLab is for digital photographers who want iconic, beautiful film looks on their RAW files.
The same stock produces a very wide range of photographs. Eight Portra 160 references ran from
punchy and saturated (hard sun, rich lab scan), through milky and pastel (overexposed, flat scan)
and cool and muddy (overcast, underexposed), to tungsten-orange at night and clean and neutral
(large format, even scan). The stock is the constant: its dyes, curve shape, latitude, skin and
green rendering, and grain. Most of the spread comes from the **light**, the **exposure
placement**, the **development** and the **scan or print**.

FilmLab today mostly offers the stock's signature look, and its controls are scattered across
Tone, Color, Finish and Fine-tune, with overlapping meanings. This design:

1. completes the film stage, so the fixed character responds to exposure and light the way a
   negative does;
2. adds a **Develop & Scan** stage, with outcome-named controls for everything that development
   and scanning change;
3. rebuilds the inspector around that model.

## Goals

- From one RAW and one stock, a photographer can reach the whole range a real stock shows
  (punchy, airy, faded, moody, warm night, clean) using a few controls named for the outcome.
- The film's character stays fixed per stock; controls change what happens around it.
- Each control moves several engine parameters together, in proportions that read as
  photographic. One control means one outcome.
- Every control has an exact identity at its neutral value, and existing saved edits keep their
  appearance except for the documented changes below.

## Non-goals

- Scanner, lab or chemistry emulation by name (no "Frontier" or "Noritsu" controls). Users think
  in outcomes.
- A physical density-domain negative, inversion or scanner model.
- Push and pull as a separate development control in this version. Punch covers its visible
  contrast and density effect; coupling to grain is future work.
- Monochrome-specific redesign beyond keeping monochrome stocks working with the same scan
  controls (Colour, Palette and Balance are disabled for monochrome).

## Anti-goals (failure even if it technically works)

- Milky haze anywhere except **Fade**. Shadows, Exposure, Highlights and Punch must keep true
  black ([[shadow-lift-no-milky-haze]] in the team's notes).
- An Instagram-filter feel: casts or fades laid flat over the image, independent of tone.
- Silent per-image retuning of a stock's palette. Automatic help must be visible and switchable
  (existing spec principle).
- Claims of measured accuracy to a stock, lab or scanner.

## Constraints

- Desktop pipeline: `filmic_v4` with scene analysis v2 (`session.cpp`, `solver.cpp`,
  `renderer.cpp`). The order of grain, halation and print relative to the new stage must be
  identical for preview and export.
- Saved edits: old keys keep their meaning and effect (develop-panel-spec "Edit Contract And
  Migration"). Unknown data is never dropped.
- The UI cannot claim to infer an illuminant spectrum. The light response uses only the camera's
  recorded white balance, expressed as a correlated colour temperature (CCT) and tint.
- Research before reinvention (AGENTS.md): every new stage reuses an existing engine evaluator or
  an established technique (see Sources).

## Approaches considered

| Approach | Trade-off | Decision |
|---|---|---|
| A. Remap new sliders onto existing controls | Fast. Inherits the dead per-channel curve fields and overlapping semantics, and cannot represent fade, scan balance or light. | Rejected |
| **B. Complete the film stage plus a dedicated Develop & Scan stage after grain** | One clear place for each outcome. Matches the physical order (grain and halation live in the negative; the scan decides how they read). Needs new engine work and a UI rebuild. | **Chosen** (the user handed over the how) |
| C. Physical negative density, inversion and scanner simulation | Most physical, but heavy and slow to tune, and it pushes toward the scanner-specific controls the user does not want. | Rejected |

## Current gaps this design closes (verified 2026-12-04)

1. **Per-channel tone does not run on desktop.** All 33 stocks define `characteristic_curve`. In
   that path the renderer applies one brightness-only curve, preserving chroma, and returns
   before the per-channel logistic code (`renderer.cpp` ~1482-1585). `tone_response.channel_*_mult`
   are not applied, and `characteristic_curve.channel_gamma_mult` is set by the solver
   (`solver.cpp:728`) and never read. So the tone stage carries no crossover, and the Crossover
   control only scales the shadow and highlight Lab casts.
2. **No light response.** White balance is fully neutralized before the film stage, and
   `adaptation.camera_cast_compensation_sensitivity` removes casts. A tungsten scene on daylight
   film cannot go warm the way film does.
3. **No scan stage.** Black and white points, scan contrast, fade, scan colour rendering and
   per-frame balance do not exist as such. Approximations are spread across output Contrast,
   Saturation, Color boost, the Balanced/Rich/Soft presets and the print stage.

## Design

### Pipeline

```text
decode/develop -> analysis -> [LIGHT: white balance, then light response]
-> FILM (fixed character): exposure placement -> per-channel characteristic curve -> dye/colour/
   crossover/compression stages -> character edits -> acutance -> halation/bloom -> grain
-> [NEW] DEVELOP & SCAN: auto scan baseline -> Fade/Punch/Highlights/Shadows -> Colour/Palette -> Balance
-> print (optional) -> FINE-TUNE (digital output layer) -> encode
```

### 1. Film stage completion

**Per-channel characteristic curve.** Each stock's curve gains per-channel divergence
(`channel_gamma_mult`, plus optional per-channel toe and shoulder onset offsets), evaluated in
log exposure. Constraint for the builder: keep the current chroma-preserving brightness curve
as the base, and add only the *divergence* between channels as an exposure-dependent ratio. A
neutral ramp then picks up the stock's curve crossover, saturated colours are not scaled twice,
and identical channel parameters reproduce today's output exactly.

The `crossover` control (same key, 0-200%) scales this divergence and the existing Lab casts
together, so it finally acts fully on desktop. Each V2 stock needs authored divergence values,
reviewed per stock against references. Today they are `[1,1,1]`.

**Light response.** For RAW input, the engine converts the selected camera neutral (already
available as `selected_camera_neutral` in `dcp_developer.cpp`) to a CCT and tint, using the DNG
specification's neutral-to-xy method that the DCP developer already relies on. The stock gains a
`design_illuminant_k` (default 5500; 3200 for tungsten-balanced stocks such as CineStill 800T and
Vision3 500T).

**Light response** (0-100) controls how much of the mismatch between the shooting light and the
stock's design light reaches the film as a cast, applied in linear RGB before the film curve so
the film's response shapes it. 0 means lab-neutral, as today. 100 means what the film recorded.
The default is a stock-authored value (around 35 to start, to be tuned in review). TIFF input
has no reliable shooting-light data, so the control is disabled there with a stated reason.
Manual Temp/Tint stays the input white balance, applied first.

### 2. Develop & Scan stage (new renderer stage after grain, before print)

All controls are stored as new edit keys with neutral value 0, where 0 is an exact bypass.
They work on perceptual tone (OKLab L) and OKLab chroma and hue, except Balance, which is an
OKLab a/b offset.

**Auto scan** (toggle, on by default for new edits). Like a lab operator setting each frame, it
computes a per-photo black point, white point and neutral balance from the **film-stage output**
(robust percentiles of L, and a balance estimate from near-neutral mid-exposure pixels). It is
visible, explicit and switchable, satisfying the existing spec's "explicit assistance" rule. The
balance estimate is made on the light-neutral path, so Light response and crossover survive it.
Off means a fixed, identity baseline. Every slider below is relative to this baseline.

*Designer's call:* Auto scan applies its neutral balance in full but moves black and white
points only partway (an authored strength of about 0.35). Full auto-levels would stretch every
stock toward the same contrast and erase the soft toe and long latitude that distinguish, say,
Portra from Ektar. Grain is applied before this stage, so Punch and Shadows naturally change how
visible the grain is, as a harder scan does on real film.

| Control | Range | Outcome | What it moves |
|---|---|---|---|
| **Punch** | soft ↔ punchy | flat lab scan ↔ hard, rich scan | Scan contrast slope around the midpoint, with black and white held; gentle coupling into colour density (+) or flatness (−); firmer shoulder when punchy. Never lifts black. |
| **Fade** | none → heavy | milky, faded print | Raises the black point toward a tinted base, lowers the white point slightly, softens shadow chroma. The only control allowed to haze. **Fade colour** sub-control: stock base (default: a warm-orange residue for negatives, neutral-cool for reversal), neutral, warm, cool. |
| **Highlights** | held ↔ open | dense, detailed highlights ↔ bright, airy, softly blown | Scan white-point placement plus shoulder shape. "Open" reaches white with a soft roll-off, never a hard clip edge. |
| **Shadows** | deep ↔ open | inky ↔ open shadow detail | A black-preserving toe (0 maps to 0); reuses the renderer's existing shadow-lift curve shape. |
| **Colour** | muted ↔ dense | pastel ↔ rich, deep colour | OKLab chroma gain coupled with subtractive density (dense colours darken as they saturate rather than go neon); neutrals protected. |
| **Palette** | golden ↔ cool | warm, golden skin and lush yellow-greens ↔ neutral-pink skin, truer greens and deeper blues | Small authored hue shifts per family (about 8° at most), run through the existing `film_character` 12-node evaluator. Neutrals untouched. |
| **Balance** | warm/cool, green/magenta | the operator's colour balance | Uniform OKLab a/b offset after the film stage, relative to Auto scan. |
| **Crossover** | 0-200% | how strongly the stock's shadow/highlight colour split shows | Same key as today (see Film stage completion); shown in this section because the scan determines how strongly it reads. |

*Designer's call:* the Fade "stock base" colour is a per-stock-type default, with an optional
per-stock YAML override (`scan.fade_base_oklab`), traced through loader → solver → renderer →
tests like any new field. Monochrome defaults to neutral.

**Interactions (by design):**
- Fade and Shadows are independent: Fade lifts the black, Shadows shapes the gradation above it.
- Punch and Highlights share the shoulder; Highlights wins on placement, Punch on firmness.
- Colour runs after tone, so its density coupling sees the final tone.
- Palette never changes neutrals; Balance never changes the relationships between hues.

### 3. Looks (starting points)

A **Look** menu at the top of Develop & Scan sets visible sliders only. Nothing is hidden, and
any edit afterwards shows "Custom". Looks may set Film exposure, because the airy look is
fundamentally overexposure. Initial set:

| Look | Sets |
|---|---|
| **Neutral scan** | all zero |
| **Lab rich** | Punch +25, Colour +20, Palette slightly golden |
| **Airy** | Film exposure +1.3, Highlights open, Punch −20, Colour −10, Palette slightly golden |
| **Faded print** | Fade 45 (stock base), Punch −15, Colour −20 |
| **Moody** | Film exposure −0.7, Shadows deep, Punch +15, Colour dense, Palette cool, Crossover 130 |

Values are starting points to be tuned in photographic review. They are not stock-specific in
this version and are not claims about any lab. They build on the existing preset system
([2026-08-11-preset-system-design.md](2026-08-11-preset-system-design.md)).

### 4. Inspector

Exposure and white balance are **top-level controls**, directly under the film picker, always
visible and not collapsible. Both act before the film stage, so they change how the stock
responds, not just the final colour:

- **Exposure** is film exposure (`film_exposure_ev`). Moving it moves the scene along the stock's
  curve, so contrast, colour and crossover change as they would on a real negative.
- **White balance** (Temp/Tint, plus Light character) sets the light the film sees. The stock's
  colour response, crossover and halation all react to it.
- Output **Brightness** stays in Fine-tune and is labelled as a finishing adjustment, so it is
  never confused with exposure.
- In the UI, Light response is named **Light character** (how much of the shooting light's colour
  the film keeps) and sits with Temp/Tint. The engine semantics above are unchanged.

```text
FILM            [Portra 160 ▾]  Strength          fixed character
EXPOSURE        Film exposure −3 … +3   Scene: As shot | Auto balanced   Compare exposures
WHITE BALANCE   Temp · Tint · Light character  neutral ··●···· as the film saw it
DEVELOP & SCAN  Look [Lab rich ▾]   Auto scan ☑
  Punch · Fade (+colour) · Highlights · Shadows · Colour · Palette · Balance · Crossover
GRAIN & LIGHT   grain · halation · bloom            (unchanged)
PRINT           optional print stock and its controls (unchanged)
FINE-TUNE       Brightness · digital tone · HSL · colour grading · detail ·
                Film color detail (existing 7-family + neutral crossover editors)
```

#### Inspector UI (approved with mockups, 2026-12-04)

This **supersedes** the "one scrolling column, no tab rows" rule in `desktop/DESIGN.md` and the
2026-09-27 UI redesign. Update `DESIGN.md` in phase 3. All other `DESIGN.md` tokens, type, motion
and Phosphor icons still apply. Mockups are in `.superpowers/brainstorm/1581-1796326432/content/`
(`inspector-layout.html` option C, `develop-controls.html`, `other-tabs.html`).

- **Layout C:** a fixed top block (film card, Exposure, Temperature, Tint, Light character),
  then **one** row of icon tabs: **Develop · Texture · Print · Tune**. Tabs are never nested.
- **Clean macOS style:** tabs are fully rounded dark pills inside one `inset` track (radius 10,
  pills radius 7, 28 tall). The selected pill gets a lighter fill and a soft shadow, with no
  borders or underlines. Each tab has a Phosphor icon and a label. There are fewer hairlines
  overall, and spacing alone separates groups.
- **Sliders:** 5px track whose gradient shows the effect (Exposure dark→light, Temperature
  blue→amber, Tint green→magenta, Light character grey→amber, Palette gold→blue, Crossover
  teal→orange, Shadows black→grey, Highlights grey→white). Two-way sliders have a centre tick.
  Small end labels (e.g. "Soft · Punchy") sit under the track. The value is dim at default and
  bright when edited. Double-click resets.
- **Develop tab:** Look thumbnails (the current photo rendered, current Look ringed in accent)
  with an Auto scan switch; then a Tone group (Punch, Highlights, Shadows, Fade + tint dots: film
  base / neutral / warm / cool); then a Color group (Color, Palette, Crossover, and Balance as a
  2D pad with warm↔cool across and green↔magenta up and down).
- **Texture tab:** a live 100% grain loupe; grain Model as a small segmented control
  (Stock / Classic / Correlated); Amount, Size and Character (Clean↔Gritty, Fine↔Coarse,
  Smooth↔Rough) with "Match film speed"; Halation Strength, **Reach** (UI name for
  `halation_threshold`) and colour dots; **Glow** (UI name for `bloom`).
- **Print tab:** an on/off switch and a print stock card (like the film card); Strength,
  Contrast, Paper black; the C/M/Y colour head as three short sliders side by side.
- **Tune tab:** Brightness, Contrast and Saturation are always visible; Tone, Detail, Color mixer,
  Color grading and Film color detail open as rows, with a blue dot when edited; **Earlier
  adjustments** appears only when a photo uses legacy controls.
- UI renames do not change edit keys.

### 5. Existing controls and migration

| Existing | New home |
|---|---|
| `film_contrast`, `highlight_rolloff`, `shadow_lift`, `film_color_density`, `emulsion_color_density`, `highlight_color_hold`, `shadow_color_retention`, Balanced/Rich/Soft | Removed from the main panel. Values are kept and applied. Shown in a collapsed **Earlier adjustments** group only when a photo has a non-default value, with reset. New edits leave them neutral. |
| `crossover` | Develop & Scan; same key. Effect widens with per-channel curves (documented appearance change). |
| `contrast`, `highlights`, `shadows`, `whites`, `blacks`, `midtones`, `saturation`, `vibrance`, `exposure` (brightness), grading, HSL, detail | Fine-tune, unchanged. The "shared" duplicates in Tone and Finish go away. |
| `temp`, `tint` | Top-level White balance (applied before the film), unchanged behavior. |
| `film_exposure_ev`, `exposure_placement` | Top-level Exposure, unchanged behavior. |
| 7-family palette and neutral crossover editors | Fine-tune > Film color detail, unchanged backend. |
| Print controls; grain, halation and bloom | Unchanged. |

**Documented appearance changes for old edits:** per-channel curve crossover (all V2 stocks),
and Light response only where a new edit sets it (old edits default to 0). Auto scan defaults
**off** for old edits so they render as before.

## Phases (each gets its own plan)

1. Film stage completion: per-channel curve and crossover, light response, authored divergence
   for the V2 stocks (Portra 160/800, Gold, Superia, CineStill 800T, Kodachrome 64).
2. Develop & Scan backend: the stage, Auto scan, edit keys and persistence, and parity of preview
   and export.
3. Inspector rebuild, Looks, and migration UI.
4. Photographic tuning of defaults, Looks and per-stock values with the user.

## Validation

- **Identity:** every new control at 0 (Auto scan off, Light response 0, crossover at 100 with
  `[1,1,1]` divergence) is pixel-identical to the current renderer.
- **Invariants:** true black is preserved by every control except Fade (tested on a neutral
  ramp). Colour and Palette never shift neutrals. Balance does not change hue relationships.
  Controls are monotonic, with no folding at extremes. Stock switching keeps Develop & Scan
  values.
- **Preview/export:** same-size parity checks, extended to the new stage. Auto scan computes the
  same baseline at preview and export scale, within a stated tolerance.
- **Persistence:** catalog, history, presets, copy/paste and export round trips for the new keys.
  Old edits render unchanged apart from the documented changes.
- **Photographic acceptance (the user's eyes decide):** using representative RAWs with Portra 160,
  the user can reach recognisably the families in the reference set (sunny punchy, airy pastel,
  milky faded, cool moody underexposed, tungsten-warm night, clean neutral), each with a Look plus
  no more than about three slider moves.

## Left to the builder

The exact curve maths and constants for each control, within the stated invariants; the Auto scan
estimator details (percentiles, the neutral-pixel mask); the per-channel divergence formula
satisfying the stated constraint; the inspector's visual design (following the existing v2 QML
components and Phosphor icons); and the per-stock values (proposed, then reviewed with the user).

## Sources and reuse decisions

- Film character hue evaluator (`cpp_engine/src/film_character.cpp`) is reused for Palette rather
  than writing a new hue warp.
- Shadow toe shape: the existing renderer shadow-lift curve (`renderer.cpp` ~1518-1547).
- Light response: Adobe DNG Specification, "Mapping Camera Color Space to CIE XYZ Space"
  (neutral-to-xy iteration and CCT interpolation), already implemented in `dcp_developer.cpp`.
- Scan black/white point and balance: the standard per-frame levels and grey-balance practice
  used by lab scanners. Percentile levels are an established technique, so no novel solver is
  needed.
- OKLab for chroma and hue operations (Björn Ottosson, "A perceptual color space for image
  processing", 2020), already used across the engine.
