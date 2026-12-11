# Application Control Reference

The complete photographer-facing descriptions and worked examples are in the
[FilmLab Controls Guide](../film-look-development/controls-guide.md). It covers
the current desktop inspector, including individual slider meanings, selection,
reset, the color picker, grain loupe and practical portrait workflow. That guide
is linked rather than duplicated so its details have one maintained source.

## Quick reference

The inspector has five tabs: Film, Develop, Texture, Print, Tune (spec
[2026-12-04 tablet inspector](../superpowers/specs/2026-12-04-tablet-inspector-design.md);
controls from [2026-12-04 Develop & Scan](../superpowers/specs/2026-12-04-develop-and-scan-design.md),
redesigned in [2026-12-04 Develop controls](../superpowers/specs/2026-12-04-develop-controls-design.md)).
The Film tab holds everything that acts **before** the film, so it changes how the
stock responds. Every slider is a bar with its name and value inside; colour sliders
read with a direction ("Warm 32"), and hovering a slider's name explains each
direction.

| Place | Controls |
| --- | --- |
| Film | Film card and stock picker, Strength, **Tonal cast** (`crossover`), **Exposure** (`film_exposure_ev`), scene placement (As shot / Auto balanced), Compare, **Scene light** (RAW only: Neutralize sets Temperature and Tint to 0; Keep sets them so the film sees the recorded light against the stock's design light, e.g. tungsten on daylight film goes warm), **Temperature**, **Tint**. |
| Develop | Looks and Auto scan, with its print-back caption and **Black point** / **White point** (`scan_black` / `scan_white`: the manual offset on Auto scan's levels; the bar shows Auto + offset, a tick marks Auto; 100 = 0.06 OKLab L; never lifts black or dulls white past the film's own); Development: **Push / Pull** (`develop_push`); Tone: **Contrast** (`scan_punch`), Highlights, Shadows, Fade (its base colour row appears once Fade is above 0); Color: Color, Scan color (a square pad; `scan_balance_*`, a ring marks Auto scan's balance); **Color mixer**: Color character (`scan_palette`), then Hue / Saturation / Depth for seven colour families, for all tones or one tonal range (`film_character`). Needs a film; colour controls rest on B&W stocks. |
| Texture | Grain loupe, grain Model, Match film speed, Amount, Size, Character; Halation Strength, **Reach**, Color intensity, Color; **Glow**. |
| Print | Print stock picker (None by default), Strength, Contrast, Paper black, C/M/Y colour head. |
| Tune | Brightness, Contrast, Saturation, Vibrance; rows for Tone, Detail, Color grading; Earlier adjustments. |

UI names that differ from the edit key: Exposure = `film_exposure_ev`, Brightness =
`exposure`, Reach = `halation_threshold` (shown as 100 − threshold, so right reaches
further), Glow = `bloom`, Amount/Size/Character = `grain_strength`/`grain_size`/
`grain_roughness`.

### Looks

A Look sets Push / Pull and the Develop tone and colour sliders. It never sets Tonal
cast, which belongs to the film, and leaves the Color mixer's families alone. Any later
edit to one of its sliders makes the Look "Custom": no Look tile is ringed. Each tile's
tooltip says what it imitates. Values are starting points for photographic review, not
claims about a lab.

| Look | Imitates | Sets | Exposure (negative / slide) |
| --- | --- | --- | --- |
| Neutral scan | A straight scan with Auto scan's levels and balance | all neutral | 0 / 0 |
| Lab rich | A careful pro-lab scan: dense color, clean whites | Contrast +15, Highlights −10, Shadows −5, Color +20, Color character −10 | 0 / 0 |
| Airy | Overexposed and scanned bright | Pull ⅓, Contrast −20, Highlights +35, Shadows +15, Color −15, Color character −15 | +1.0 / +0.4 |
| Pushed | Pushed one stop | Push 1, Shadows −10, Contrast +5 | 0 / 0 |
| Faded print | An aging print | Fade 40 (warm), Contrast −15, Highlights +10, Color −20, Color character −10 | 0 / 0 |
| Moody | Underexposed and printed dense | Push ⅔, Contrast +10, Highlights −15, Shadows −30, Color +20, Color character +25 | −0.7 / −0.5 |

A Look's exposure is an offset, smaller on slide film because it clips sooner. Picking
Airy on a negative after setting Exposure to +0.3 gives +1.3, and going back to Neutral
scan returns to +0.3 (clamped to ±3). Changing Exposure by hand never turns a Look into
"Custom". One undo step reverses a Look.

### Develop & Scan edit keys

- `scan_auto` (on for new edits; edits saved before it existed load with it off)
- `develop_push` (−2..2 stops in thirds; 0 = Normal). A film-stage control: push raises
  the characteristic curve's contrast, hardens its shoulder, drops shadows into the toe
  sooner, coarsens grain and widens the dye layers' mismatch (Tonal cast and channel
  divergence, slightly yellower highlights); pull does the opposite with finer grain.
  Mid-grey output does not move. B&W stocks get tone and grain only.
- `scan_punch` (Contrast), `scan_highlights`, `scan_shadows` (−100..100). Their colour
  follows the tone as on film and paper: Contrast enriches colour where it steepens the
  tones and thins it where it compresses them; opened highlights thin toward white and
  held ones regain a little density; deepened shadows keep their purity and opened
  shadows gain colour more slowly than tone. Neutrals stay neutral; black stays black.
- `scan_fade` (0..100) and `scan_fade_color` (stock, neutral, warm or cool)
- `scan_color` (−100..100): dye density both ways, richer colours darken and thinner ones
  lighten.
- `scan_palette` (Color character), `scan_balance_warmth`, `scan_balance_tint` (−100..100).
  The balance keys store the manual offset from Auto scan's balance, which the pad marks.
- `crossover` (Tonal cast, 0..200, 100 = the stock's own amount), on the Film tab. It
  scales the stock's authored shadow/highlight colour split; the direction comes from
  the profile (most colour negatives are authored cool shadows / warm highlights, slides
  near zero). These values are hand-authored, not measured. Since 2026-12-04 it is
  applied in the film stage, before halation and Develop, so Auto scan sees it.

Auto scan neutralizes a cast in the scan but keeps the chosen Temperature / Tint and
the kept scene light, so a deliberate white balance is not undone.
The engine's `light_character` field remains for older callers; the app no longer
sets it (Scene light replaced it on 2026-12-04).

Scene light's tint axis (fixed 2026-12-11). The RAW's DNG tint is the white-balance
setting for the light, and raising Tint adds magenta, so a green light (fluorescent,
mercury vapour) records a positive tint. Keep now turns that into a green film cast;
before the fix it went magenta. The tint is also weighted like the warm/cool axis per
unit of chromaticity: 10 tint units ≈ 0.0028 OKLab a, so fluorescent (+21) is about
Tint −7. The old scale was 7× weaker. Stocks with a fourth colour layer declare
`adaptation.green_light_rejection` (0–1), the share of a green light's cast they
suppress. Natura 1600 has 0.70, so under fluorescent or mercury light it keeps 30% of
the green that other stocks show. Magenta light is not affected.

See the [pipeline page](emulation-pipeline.md#develop--scan-stage).

### Earlier adjustments

These controls left the main panel: `film_contrast`, `highlight_rolloff`, `shadow_lift`,
`film_color_density`, `emulsion_color_density`, `highlight_color_hold`,
`shadow_color_retention`, Split toning (`cg_crossbalance`), the HSL mixer (`hsl_*`) and
Film color detail's per-zone neutral cast (`film_character.crossover.neutral`). Old edits
keep and apply them. Tune shows them under **Earlier adjustments** only when the photo
has a non-default value: Split toning and HSL bands appear only when used, and a neutral
cast has its own Reset. The
Balanced/Rich/Soft starting points are gone; they only ever set Contrast (now in Tune)
and Color boost (`emulsion_color_density`, now in Earlier adjustments).

The [FilmLab Controls Guide](../film-look-development/controls-guide.md) still
describes the section layout before the tabs. Its slider meanings still apply.

The current implementation is defined by the QML under
[`desktop/qml/v2/inspector`](../../desktop/qml/v2/inspector) and the
controller/solver. Proposed expanded response graphs and physical scanning are not
current controls.
